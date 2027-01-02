/*
 * ST ENTRY POINT
 *
 * Stefan Wong 2020
 */

#include <algorithm>
#include <iostream>
#include <string>
#include <chrono>
#include <map>
// GL stuff
#include <GL/glew.h>
#include <SDL2/SDL.h>
// input args
#include <getopt.h>

#include "Image.hpp"
#include "Mouse.hpp"
#include "Pass.hpp"
#include "Shader.hpp"
#include "Util.hpp"
#include "VertexArt.hpp"


// Passes in draw order (A-D, then Image). A buffer is in use if it is offscreen.
Pass buffers[NUM_BUFFERS];
Pass image;

// Image files used as channel inputs keyed by path. Reloaded by reload_shaders().
std::map<std::string, ImageTexture> images;


/*
 * render()
 */
void render(float time_now, float time_diff, const Mouse& mouse, int frame, int width, int height)
{
    // A buffer added by a reload that failed has no targets yet and so reads as black
    for(int b = 0; b < NUM_BUFFERS; ++b)
    {
        if(buffers[b].offscreen && buffers[b].target[0].fbo)
            draw_pass(buffers[b], time_now, time_diff, mouse, frame, width, height);
    }
    draw_pass(image, time_now, time_diff, mouse, frame, width, height);
}

/*
 * get_image()
 * Loads an image the first time it is asked for and returns an ImageTexture pointer. 
 * Flipping happens at load time so a flipped and an unflipped copy are separate 
 * entries. Return nullptr if an image cannot be loaded.
 */
const ImageTexture* get_image(const std::string& fname, bool vflip)
{
    const std::string key = (vflip) ? fname : fname + " (vflip=false)";

    auto it = images.find(key);
    if(it == images.end())
    {
        ImageTexture img;
        if(!load_image_texture(img, fname, vflip))
            return nullptr;

        std::cout << "Loaded image [" << key << "] " << img.width << "x" << img.height << std::endl;
        it = images.emplace(key, img).first;
    }

    return &it->second;
}

/*
 * clear_images()
 * Every pass must have its channels reassigned afterwards, as this invalidates
 * the pointers in Pass::image.
 */
void clear_images(void)
{
    for(auto& entry : images)
        destroy_image_texture(entry.second);
    images.clear();
}

/*
 * assign_channels()
 * By default iChannel<i> reads Buffer <i> if it is in use. "// @iChannel<i> = X"
 * lines in the shader file override that, where X is A-D, none, or an image file,
 * optionally followed by sampler options. Options not given take Shadertoy's
 * defaults for that kind of input.
 */
void assign_channels(Pass& pass, const std::string& frag_fname)
{
    ChannelDirective directives[NUM_CHANNELS];
    read_channel_directives(frag_fname, directives);

    for(int i = 0; i < NUM_CHANNELS; ++i)
    {
        const ChannelDirective& d = directives[i];
        int src = d.source;
        if(src == CHANNEL_UNSET)
            src = (i < NUM_BUFFERS && buffers[i].offscreen) ? i : CHANNEL_NONE;

        if(src >= 0 && !buffers[src].offscreen)
        {
            std::cerr << "[" << __func__ << "] " << frag_fname << " wants Buffer "
                << (char) ('A' + src) << " on iChannel" << i << " but it isn't loaded" << std::endl;
            src = CHANNEL_NONE;
        }

        SamplerOptions opts = (src == CHANNEL_IMAGE) ? default_image_options() : default_buffer_options();
        if(d.has_filter)
            opts.filter = d.options.filter;
        if(d.has_wrap)
            opts.wrap = d.options.wrap;
        if(d.has_vflip && src == CHANNEL_IMAGE)
            opts.vflip = d.options.vflip;

        pass.channel[i] = (src >= 0) ? &buffers[src] : nullptr;
        pass.image[i]   = (src == CHANNEL_IMAGE) ? get_image(d.image_fname, opts.vflip) : nullptr;
        pass.sampler[i] = opts;
    }
}

/*
 * pipeline_files()
 * The files to load: the command line, with "// @bufferA = ..." and "// @common = ..."
 * lines in the Image pass's file filling in whatever the command line didn't give.
 * Buffer sizes only come from the directives, and still apply when -a etc. replace
 * the buffer's file.
 */
Args pipeline_files(const Args& args)
{
    Args files = args;
    PipelineDirectives directives;
    read_pipeline_directives(args.frag_shader_fname, directives);

    for(int b = 0; b < NUM_BUFFERS; ++b)
    {
        if(files.buf_fname[b].empty())
            files.buf_fname[b] = directives.buf_fname[b];
        files.buf_width[b]   = directives.buf_width[b];
        files.buf_height[b]  = directives.buf_height[b];
        files.buf_options[b] = directives.buf_options[b];
    }
    if(files.common_fname.empty())
        files.common_fname = directives.common_fname;

    return files;
}

/*
 * make_pass_desc()
 * The PassDesc for one pass file. A .vert file is a vertex pass: it starts from
 * vertex_pass_defaults(), then takes the file's own "// @mode = ..." settings, then
 * line_options (from an @buffer line). Anything else is a fragment pass with the
 * stock full screen triangle.
 */
PassDesc make_pass_desc(const std::string& fname, const std::string& common_fname, const PassOptions& line_options)
{
    PassDesc desc;
    if(is_vertex_file(fname))
    {
        desc = vertex_pass_defaults();
        desc.vert_fname = fname;

        PassOptions file_options;
        read_pass_options(fname, file_options);
        apply_pass_options(desc, file_options);
    }
    else
        desc.frag_fname = fname;

    apply_pass_options(desc, line_options);
    desc.common_fname = common_fname;

    return desc;
}

/*
 * pass_descs()
 * Create a PassDesc for each slot by reading the corresponding fragment or vertex
 * shader files in `files`. A .vert file makes a vertex pass. Anything else is a fragment
 * pass using the stock full screen triangle (see make_pass_desc()).
 *
 * A buffer that isn't in use gets an empty PassDesc.
 */
void pass_descs(const Args& files, PassDesc buffer_desc[NUM_BUFFERS], PassDesc& image_desc)
{
    for(int b = 0; b < NUM_BUFFERS; ++b)
    {
        buffer_desc[b] = PassDesc();
        if(files.buf_fname[b].empty())
            continue;

        buffer_desc[b] = make_pass_desc(files.buf_fname[b], files.common_fname, files.buf_options[b]);
        buffer_desc[b].width  = files.buf_width[b];
        buffer_desc[b].height = files.buf_height[b];
    }

    image_desc = make_pass_desc(files.frag_shader_fname, files.common_fname, PassOptions());
}

/*
 * describe_pass()
 * e.g. " (vertex pass: lines x 20000, ...)", or "" for a fragment pass
 */
std::string describe_pass(const PassDesc& desc)
{
    if(desc.vert_fname.empty())
        return "";

    static const char* modes[]  = {"points", "lines", "line_strip", "line_loop", "triangles", "triangle_strip", "triangle_fan"};
    static const char* blends[] = {"none", "premultiplied", "additive"};
    std::string s = std::string(" (vertex pass: ") + modes[(int) desc.mode] + " x " + std::to_string(desc.count)
        + ", blend " + blends[(int) desc.blend] + ", depth " + (desc.depth ? "on" : "off")
        + ", " + (desc.clear ? "cleared each frame" : "not cleared");
    if(!desc.frag_fname.empty())
        s += ", fragment [" + desc.frag_fname + "]";

    return s + ")";
}

/*
 * reload_shaders()
 * If a shader inside a pass fails to load then we keep the previous program. Buffers
 * are only cleared if every pass loaded. The directives are read again each time so 
 * buffers can be added or removed while running.
 */
int reload_shaders(const Args& args)
{
    int status = 0;
    const Args files = pipeline_files(args);

    PassDesc buffer_desc[NUM_BUFFERS];
    PassDesc image_desc;
    pass_descs(files, buffer_desc, image_desc);

    // reloaded as the passes ask for them, so edited images are picked up too
    clear_images();

    if(!files.common_fname.empty())
        std::cout << "Using common code [" << files.common_fname << "]" << std::endl;

    // Set which buffers are in use before assigning any channels, as the defaults
    // and the checks in assign_channels() depend on it
    for(int b = 0; b < NUM_BUFFERS; ++b)
    {
        buffers[b].offscreen = !files.buf_fname[b].empty();
        if(!buffers[b].offscreen)
            destroy_pass_targets(buffers[b]);
    }

    for(int b = 0; b < NUM_BUFFERS; ++b)
    {
        if(!buffers[b].offscreen)
            continue;

        // checked first, so the description shows what will actually be drawn
        const std::string name = std::string("Buffer ") + (char) ('A' + b);
        bool ok = check_pass_desc(buffer_desc[b], name);
        std::cout << "Using " << name << " shader [" << files.buf_fname[b] << "]";
        if(buffer_desc[b].width > 0)
            std::cout << " at " << buffer_desc[b].width << "x" << buffer_desc[b].height;
        std::cout << describe_pass(buffer_desc[b]) << std::endl;
        if(!ok || load_pass(buffers[b], buffer_desc[b]) < 0)
            status = -1;
        assign_channels(buffers[b], files.buf_fname[b]);
    }

    bool image_ok = check_pass_desc(image_desc, "Image");
    std::cout << "Using Image shader [" << files.frag_shader_fname << "]" << describe_pass(image_desc) << std::endl;
    if(!image_ok || load_pass(image, image_desc) < 0)
        status = -1;
    assign_channels(image, files.frag_shader_fname);

    if(status < 0)
        return status;

    // Check every size first, so a bad one leaves all the buffers as they were
    GLint max_tex = 0;
    GLint max_viewport[2] = {0, 0};
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_tex);
    glGetIntegerv(GL_MAX_VIEWPORT_DIMS, max_viewport);
    for(int b = 0; b < NUM_BUFFERS; ++b)
    {
        int w = buffers[b].desc.width;
        int h = buffers[b].desc.height;
        if(buffers[b].offscreen && w > 0 &&
           (w > max_tex || h > max_tex || w > max_viewport[0] || h > max_viewport[1]))
        {
            std::cerr << "Buffer " << (char) ('A' + b) << " size " << w << "x" << h
                << " is too big, this GPU allows up to "
                << std::min((int) max_tex, (int) max_viewport[0]) << "x"
                << std::min((int) max_tex, (int) max_viewport[1]) << std::endl;
            return -1;
        }
    }

    for(int b = 0; b < NUM_BUFFERS; ++b)
    {
        int w = (buffers[b].desc.width > 0)  ? buffers[b].desc.width  : files.width;
        int h = (buffers[b].desc.height > 0) ? buffers[b].desc.height : files.height;
        if(buffers[b].offscreen && !create_pass_targets(buffers[b], w, h))
        {
            std::cerr << "Failed to create framebuffers for Buffer " << (char) ('A' + b) << std::endl;
            return -1;
        }
    }

    return 0;
}


// ======== ENTRY POINT  ======== //
int main(int argc, char* argv[])
{
    Args args;
    const char* const short_args = "vhW:H:a:b:c:d:C:";
    const struct option long_args[] = {{0, 0, 0, 0}};
    int status;

    // get args
    while(1)
    {
        const auto opt = getopt_long(argc, argv, short_args, long_args, nullptr);
        if(opt == -1)
            break;

        switch(opt)
        {
            // NOTE: does nothing as of now
            case 'v':
                args.verbose = true;
                break;

            case 'h':
                std::cout << "Usage: " << argv[0] << " [-W width] [-H height] [-a buf_a.frag] [-b buf_b.frag] [-c buf_c.frag] [-d buf_d.frag] [-C common.glsl] [shader.frag]" << std::endl;
                std::cout << "  iChannel<i> reads Buffer <i> by default. Override with a line like" << std::endl;
                std::cout << "  '// @iChannel0 = B' in the shader file. The value is A-D, none, or an" << std::endl;
                std::cout << "  image file path relative to the shader file, optionally followed by" << std::endl;
                std::cout << "  filter=nearest|linear|mipmap wrap=clamp|repeat vflip=true|false." << std::endl;
                std::cout << "  -C code is added to every Shadertoy style (no #version) pass. In compile" << std::endl;
                std::cout << "  errors, '1:N' is line N of the common file and '0:N' line N of the pass." << std::endl;
                std::cout << "  Instead of -a to -d and -C, shader.frag can name its buffers and common" << std::endl;
                std::cout << "  code with lines like '// @bufferA = buf_a.frag' and '// @common = common.glsl'," << std::endl;
                std::cout << "  relative to shader.frag. The command line takes precedence. Add size=WxH" << std::endl;
                std::cout << "  to a @buffer line to give that buffer its own size instead of the window's." << std::endl;
                exit(0);

            case 'W':
                args.width = (int) strtol(optarg, nullptr, 10);
                break;

            case 'H':
                args.height = (int) strtol(optarg, nullptr, 10);
                break;

            case 'a':
            case 'b':
            case 'c':
            case 'd':
                args.buf_fname[opt - 'a'] = std::string(optarg);
                break;

            case 'C':
                args.common_fname = std::string(optarg);
                break;

            default:
                exit(-1);
        }
    }

    // fragment shader is the first non-option arg, otherwise keep the default
    if(optind < argc)
        args.frag_shader_fname = std::string(argv[optind]);

    // Set up SDL
    SDL_Window* window;
    SDL_GLContext gl_ctx;

    window = create_window(args.frag_shader_fname.c_str(), args.width, args.height);
    gl_ctx = SDL_GL_CreateContext(window);
    if(!gl_ctx)
    {
        std::cerr << "Failed to create GL context: " << SDL_GetError() << std::endl;
        exit(-1);
    }

    // vsync. Applies to the current context, so it has to come after creating it.
    if(SDL_GL_SetSwapInterval(1) < 0)
        std::cerr << "Couldn't turn on vsync: " << SDL_GetError() << std::endl;

    glewExperimental = GL_TRUE;
    glewInit();

    status = reload_shaders(args);
    if(status < 0)
        exit(status);

    bool running = true;
    bool paused = false;
    int frame = 0;
    auto start = std::chrono::high_resolution_clock::now();
    auto prev = start;
    Mouse mouse;

    while(running)
    {
        SDL_Event event;

        while(SDL_PollEvent(&event))
        {
            switch(event.type)
            {
                case SDL_MOUSEBUTTONDOWN:
                    if(event.button.button == SDL_BUTTON_LEFT)
                        mouse_button_down(mouse, event.button.x, event.button.y, args.height);
                    break;

                case SDL_MOUSEBUTTONUP:
                    if(event.button.button == SDL_BUTTON_LEFT)
                        mouse_button_up(mouse);
                    break;

                case SDL_MOUSEMOTION:
                    mouse_motion(mouse, event.motion.x, event.motion.y, args.height);
                    break;

                case SDL_KEYDOWN:
                    switch(event.key.keysym.sym)
                    {
                        case SDLK_r:
                            if(reload_shaders(args) == 0)
                                frame = 0;
                            break;

                        case SDLK_p:
                            paused = !paused;
                            break;

						case SDLK_q:
							running = false;
							break;
                    }
                    break;

                case SDL_QUIT:
                    running = false;
                    break;
            }
        }

        if(!paused)
        {
            auto now       = std::chrono::high_resolution_clock::now();
            float diff     = std::chrono::duration_cast<std::chrono::duration<float>>(now - prev).count();
            float now_time = std::chrono::duration_cast<std::chrono::duration<float>>(now - start).count();

            prev = now;
            render(now_time, diff, mouse, frame, args.width, args.height);
            SDL_GL_SwapWindow(window);
            mouse_end_frame(mouse);
            frame++;

            GLenum err = glGetError();
            if(err != GL_NO_ERROR)
                std::cerr << "GL error 0x" << std::hex << err << std::dec << " on frame " << frame << std::endl;
        }
    }

    // GL objects have to go before the context does
    clear_images();
    destroy_samplers();
    destroy_pass_resources();

    SDL_GL_DeleteContext(gl_ctx);
    destroy_window(window);

    return 0;
}
