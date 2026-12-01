/*
 * ST ENTRY POINT
 *
 * Stefan Wong 2020
 */

#include <iostream>
#include <string>
#include <chrono>
// GL stuff
#include <GL/glew.h>
#include <SDL2/SDL.h>
// input args
#include <getopt.h>

#include "Pass.hpp"
#include "Shader.hpp"
#include "Util.hpp"


// Passes, drawn in the order Buffer A-D, Image. A buffer is in use if it is offscreen.
Pass buffers[NUM_BUFFERS];
Pass image;


/*
 * render()
 */
void render(float time_now, float time_diff, const float* mouse, int frame, int width, int height)
{
    for(int b = 0; b < NUM_BUFFERS; ++b)
    {
        if(buffers[b].offscreen)
            draw_pass(buffers[b], time_now, time_diff, mouse, frame, width, height);
    }
    draw_pass(image, time_now, time_diff, mouse, frame, width, height);
}

/*
 * assign_channels()
 * By default iChannel<i> reads Buffer <i> if it is in use. "// @iChannel<i> = X"
 * lines in the shader file override that.
 */
void assign_channels(Pass& pass, const std::string& frag_fname)
{
    int source[NUM_CHANNELS];
    read_channel_directives(frag_fname, source);

    for(int i = 0; i < NUM_CHANNELS; ++i)
    {
        int src = source[i];
        if(src == CHANNEL_UNSET)
            src = (i < NUM_BUFFERS && buffers[i].offscreen) ? i : CHANNEL_NONE;

        if(src >= 0 && !buffers[src].offscreen)
        {
            std::cerr << "[" << __func__ << "] " << frag_fname << " wants Buffer "
                << (char) ('A' + src) << " on iChannel" << i << " but it isn't loaded" << std::endl;
            src = CHANNEL_NONE;
        }

        pass.channel[i] = (src >= 0) ? &buffers[src] : nullptr;
    }
}

/*
 * reload_shaders()
 * A pass whose shader fails to load keeps its previous program. Buffers are only
 * cleared if every pass loaded.
 */
int reload_shaders(const Args& args)
{
    int status = 0;

    std::cout << "Using vertex shader [" << args.vert_shader_fname << "]" << std::endl;
    if(!args.common_fname.empty())
        std::cout << "Using common code [" << args.common_fname << "]" << std::endl;

    for(int b = 0; b < NUM_BUFFERS; ++b)
    {
        if(!buffers[b].offscreen)
            continue;

        std::cout << "Using Buffer " << (char) ('A' + b) << " shader [" << args.buf_fname[b] << "]" << std::endl;
        if(load_pass(buffers[b], args.vert_shader_fname, args.buf_fname[b], args.common_fname) < 0)
            status = -1;
        assign_channels(buffers[b], args.buf_fname[b]);
    }

    std::cout << "Using fragment shader [" << args.frag_shader_fname << "]" << std::endl;
    if(load_pass(image, args.vert_shader_fname, args.frag_shader_fname, args.common_fname) < 0)
        status = -1;
    assign_channels(image, args.frag_shader_fname);

    if(status < 0)
        return status;

    for(int b = 0; b < NUM_BUFFERS; ++b)
    {
        if(buffers[b].offscreen && !create_pass_targets(buffers[b], args.width, args.height))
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
                std::cout << "  '// @iChannel0 = B' (A-D or none) in the shader file." << std::endl;
                std::cout << "  -C code is added to every Shadertoy style (no #version) pass. In compile" << std::endl;
                std::cout << "  errors, '1:N' is line N of the common file and '0:N' line N of the pass." << std::endl;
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
    glewExperimental = GL_TRUE;
    glewInit();

    create_quad();

    for(int b = 0; b < NUM_BUFFERS; ++b)
        buffers[b].offscreen = !args.buf_fname[b].empty();

    status = reload_shaders(args);
    if(status < 0)
        exit(status);

    bool running = true;
    bool paused = false;
    int frame = 0;
    auto start = std::chrono::high_resolution_clock::now();
    auto prev = start;
    float mouse[4] = {0.0f, 0.0f, 0.0f, 0.0f};

    while(running)
    {
        SDL_Event event;

        while(SDL_PollEvent(&event))
        {
            switch(event.type)
            {
                case SDL_MOUSEBUTTONDOWN:
                    if(event.button.button == SDL_BUTTON_LEFT)
                    {
                        mouse[2] = mouse[0];
                        mouse[3] = mouse[1];
                    }
                    break;

                case SDL_MOUSEBUTTONUP:
                    if(event.button.button == SDL_BUTTON_LEFT)
                    {
                        mouse[2] = 0.0f;
                        mouse[3] = 0.0f;
                    }
                    break;

                case SDL_MOUSEMOTION:
                    mouse[0] = event.motion.x;
                    mouse[1] = event.motion.y;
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
            frame++;

            GLenum err = glGetError();
            if(err != GL_NO_ERROR)
                std::cerr << "GL error 0x" << std::hex << err << std::dec << " on frame " << frame << std::endl;
        }
    }

    SDL_GL_DeleteContext(gl_ctx);
    destroy_window(window);

    return 0;
}
