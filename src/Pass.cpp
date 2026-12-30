/*
 * PASS
 * One shader pass: what it draws (PassDesc) and the GL state to draw it (Pass)
 *
 */

#include <algorithm>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <regex>
#include <sstream>

#include "Pass.hpp"
#include "StockShaders.hpp"


// Every pass draws with no vertex buffers: vertex shaders make their positions from
// gl_VertexID. The core profile still needs a VAO bound to draw, so this one is empty.
static GLuint empty_vao = 0;

static std::string resolve_relative(const std::string& fname, const std::string& path);


/*
 * parse_draw_mode()
 * GL style names, lower case: points, lines, line_strip, line_loop, triangles,
 * triangle_strip, triangle_fan. vertexshaderart.com's tri_strip and tri_fan work too.
 */
bool parse_draw_mode(const std::string& s, DrawMode& mode)
{
    if(s == "points")
        mode = DrawMode::POINTS;
    else if(s == "lines")
        mode = DrawMode::LINES;
    else if(s == "line_strip")
        mode = DrawMode::LINE_STRIP;
    else if(s == "line_loop")
        mode = DrawMode::LINE_LOOP;
    else if(s == "triangles")
        mode = DrawMode::TRIANGLES;
    else if(s == "triangle_strip" || s == "tri_strip")
        mode = DrawMode::TRIANGLE_STRIP;
    else if(s == "triangle_fan" || s == "tri_fan")
        mode = DrawMode::TRIANGLE_FAN;
    else
        return false;

    return true;
}

/*
 * parse_blend()
 * none, premultiplied or additive
 */
bool parse_blend(const std::string& s, Blend& blend)
{
    if(s == "none")
        blend = Blend::NONE;
    else if(s == "premultiplied")
        blend = Blend::PREMULTIPLIED;
    else if(s == "additive")
        blend = Blend::ADDITIVE;
    else
        return false;

    return true;
}

/*
 * gl_draw_mode()
 */
GLenum gl_draw_mode(DrawMode mode)
{
    switch(mode)
    {
        case DrawMode::POINTS:          return GL_POINTS;
        case DrawMode::LINES:           return GL_LINES;
        case DrawMode::LINE_STRIP:      return GL_LINE_STRIP;
        case DrawMode::LINE_LOOP:       return GL_LINE_LOOP;
        case DrawMode::TRIANGLES:       return GL_TRIANGLES;
        case DrawMode::TRIANGLE_STRIP:  return GL_TRIANGLE_STRIP;
        case DrawMode::TRIANGLE_FAN:    return GL_TRIANGLE_FAN;
    }
    return GL_TRIANGLES;
}

/*
 * check_pass_desc()
 * Fixes what can be fixed (with a warning naming the pass) and returns false for
 * what can't. name is for messages, e.g. "Buffer A".
 */
bool check_pass_desc(PassDesc& desc, const std::string& name)
{
    // A vertex pass may have an empty fragment name, in which case we default to the
	// stock fragment shader. A fragment pass must name a fragment file.
    if(desc.frag_fname.empty() && desc.vert_fname.empty())
    {
        std::cerr << "[" << __func__ << "] " << name << " has no fragment shader" << std::endl;
        return false;
    }

    if(desc.count < 0 || desc.count > MAX_VERTEX_COUNT)
    {
        int count = std::clamp(desc.count, 0, MAX_VERTEX_COUNT);
        std::cerr << "[" << __func__ << "] " << name << " count " << desc.count
            << " is outside 0 to " << MAX_VERTEX_COUNT << ", using " << count << std::endl;
        desc.count = count;
    }

    return true;
}


/*
 * vertex_pass_defaults()
 * Default PassDesc for a vertex pass. 
 */
PassDesc vertex_pass_defaults(void)
{
    PassDesc desc;
    desc.mode  = DrawMode::POINTS;
    desc.count = 10000;
    desc.blend = Blend::PREMULTIPLIED; 		// alpha blend
    desc.depth = true;		// enable depth test by default
    desc.clear = true;		// clear to black each frame
    return desc;
}

/*
 * parse_clear()
 * none, or 3 or 4 numbers separated by commas or spaces
 */
static bool parse_clear(const std::string& value, PassOptions& opts)
{
    if(value == "none")
    {
        opts.clear = false;
        return true;
    }

    static const std::regex sep(R"([,\s]+)");
    std::array<float, 4> c = {0.0f, 0.0f, 0.0f, 1.0f};
    int n = 0;
    for(std::sregex_token_iterator it(value.begin(), value.end(), sep, -1), end; it != end; ++it)
    {
        const std::string part = *it;
        if(part.empty())
            continue;

        if(n == 4)
            return false;

        size_t used = 0;
        try { c[n] = std::stof(part, &used); } catch(...) { return false; }
        if(used != part.size())
            return false;

        n++;
    }

    if(n < 3)
        return false;

    opts.clear = true;
    opts.clear_color = c;

    return true;
}

/*
 * parse_pass_option()
 * One setting, e.g. key "mode" and value "lines". fname is the file the setting is
 * in, which a fragment path is relative to. Returns false if it isn't valid.
 */
bool parse_pass_option(const std::string& key, const std::string& value, const std::string& fname, PassOptions& opts)
{
    if(key == "mode")
    {
        DrawMode mode;
        if(!parse_draw_mode(value, mode))
            return false;
        opts.mode = mode;
    }
    else if(key == "count")
    {
        if(value.empty() || value.size() > 9 || value.find_first_not_of("0123456789") != std::string::npos)
            return false;
        opts.count = std::stoi(value);
    }
    else if(key == "blend")
    {
        Blend blend;
        if(!parse_blend(value, blend))
            return false;
        opts.blend = blend;
    }
    else if(key == "depth")
    {
        if(value != "true" && value != "false")
            return false;
        opts.depth = (value == "true");
    }
    else if(key == "clear")
        return parse_clear(value, opts);
    else if(key == "fragment")
    {
        if(value.empty() || value.find_first_of(" \t") != std::string::npos)
            return false;
        opts.frag_fname = resolve_relative(fname, value);
    }
    else
        return false;

    return true;
}

/*
 * read_pass_options()
 * Reads lines of the form
 *
 *     // @mode  = lines
 *     // @count = 20000
 *     // @clear = 0.1 0.1 0.15
 *
 * from a pass's file, with the keys and values of parse_pass_option().
 * Returns -1 if the file can't be read.
 */
int read_pass_options(const std::string& fname, PassOptions& opts)
{
    static const std::regex option(R"(^\s*//\s*@(mode|count|blend|depth|clear|fragment)\b\s*=?\s*(.*?)\s*$)");

    opts = PassOptions();

    std::ifstream file(fname);
    if(!file.is_open())
        return -1;

    std::string line;
    int line_num = 0;
    while(std::getline(file, line))
    {
        line_num++;

        std::smatch match;
        if(!std::regex_search(line, match, option))
            continue;

        if(!parse_pass_option(match[1].str(), match[2].str(), fname, opts))
            std::cerr << "[" << __func__ << "] " << fname << ":" << line_num
                << " ignoring bad value '" << match[2].str() << "' for @" << match[1].str() << std::endl;
    }

    return 0;
}

/*
 * apply_pass_options()
 * Sets the fields of desc that opts gives
 */
void apply_pass_options(PassDesc& desc, const PassOptions& opts)
{
    if(opts.mode)
        desc.mode = *opts.mode;
    if(opts.count)
        desc.count = *opts.count;
    if(opts.blend)
        desc.blend = *opts.blend;
    if(opts.depth)
        desc.depth = *opts.depth;
    if(opts.clear)
        desc.clear = *opts.clear;
    if(opts.clear_color)
        std::copy(opts.clear_color->begin(), opts.clear_color->end(), desc.clear_color);
    if(opts.frag_fname)
        desc.frag_fname = *opts.frag_fname;
}

/*
 * load_pass_shader()
 */
int load_pass_shader(Shader& shader, ShaderUniforms& uniforms, const std::string& vert_fname, const std::string& frag_fname, const std::string& common_fname)
{
    int status = shader.load(vert_fname, frag_fname, common_fname);
    if(status < 0 || !shader.ok())
    {
        std::cerr << "[" << __func__ << "] failed to load shader files ["
            << (vert_fname.empty() ? STOCK_VERTEX_NAME : vert_fname) << "] and ["
            << (frag_fname.empty() ? STOCK_FRAGMENT_NAME : frag_fname) << "]" << std::endl;
        return -1;
    }

    uniforms.i_time       = shader.getUniform("i_time");
    uniforms.i_time_delta = shader.getUniform("i_time_delta");
    uniforms.i_resolution = shader.getUniform("i_resolution");
    uniforms.i_mouse      = shader.getUniform("i_mouse");
    uniforms.i_mouse_st   = shader.getUniform("i_mouse_st");
    uniforms.i_frame      = shader.getUniform("i_frame");
    for(int i = 0; i < NUM_CHANNELS; ++i)
        uniforms.i_channel[i] = shader.getUniform("i_channel" + std::to_string(i));
    uniforms.i_channel_resolution = shader.getUniform("i_channel_resolution");
    uniforms.i_mouse_ndc          = shader.getUniform("i_mouse_ndc");
    uniforms.i_vertex_count       = shader.getUniform("i_vertex_count");
    uniforms.i_background         = shader.getUniform("i_background");

    return 0;
}

/*
 * set_common_uniforms()
 * Uniforms belong to a program, so this must be called after each use()
 */
void set_common_uniforms(const ShaderUniforms& uniforms, float time_now, float time_diff, const Mouse& mouse, int frame, int width, int height)
{
    glUniform1f(uniforms.i_time, time_now);
    glUniform1f(uniforms.i_time_delta, time_diff);
    glUniform2f(uniforms.i_resolution, (float) width, (float) height);
    glUniform4fv(uniforms.i_mouse, 1, mouse.native);
    glUniform4fv(uniforms.i_mouse_st, 1, mouse.shadertoy);
    glUniform1i(uniforms.i_frame, frame);
}

/*
 * load_pass()
 * Builds the pass's program from desc. On failure the pass keeps its previous
 * program and desc so it carries on drawing as it was.
 */
int load_pass(Pass& pass, const PassDesc& desc)
{
	int ret = load_pass_shader(
		pass.shader,
		pass.uniforms,
		desc.vert_fname,
		desc.frag_fname,
		desc.common_fname
	);

	if(ret < 0)
		return -1;

    pass.desc = desc;
    return 0;
}

/*
 * create_pass_targets()
 * Replaces any existing targets. This can also be used to clear and resize targets.
 */
bool create_pass_targets(Pass& pass, int width, int height)
{
    destroy_pass_targets(pass);

    for(int i = 0; i < 2; ++i)
    {
        if(!create_render_target(pass.target[i], width, height, pass.desc.depth))
        {
            destroy_pass_targets(pass);
            return false;
        }
    }
    pass.cur = 0;

    return true;
}

/*
 * destroy_pass_targets()
 */
void destroy_pass_targets(Pass& pass)
{
    for(int i = 0; i < 2; ++i)
        destroy_render_target(pass.target[i]);
}

/*
 * destroy_pass_resources()
 * GL objects shared by every pass. Call before the context goes.
 */
void destroy_pass_resources(void)
{
    if(empty_vao)
        glDeleteVertexArrays(1, &empty_vao);
    empty_vao = 0;
}

/*
 * apply_pass_state()
 * Sets the depth test and blending for a pass. We also set any clear bits required. 
 * Each pass sets every related property so that parameters are isolated from one pass
 * to the next.
 */
static void apply_pass_state(const PassDesc& desc)
{
    if(desc.depth)
    {
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        glDepthMask(GL_TRUE);
    }
    else
        glDisable(GL_DEPTH_TEST);

    switch(desc.blend)
    {
        case Blend::NONE:
            glDisable(GL_BLEND);
            break;
        case Blend::PREMULTIPLIED:
            glEnable(GL_BLEND);
            glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            break;
        case Blend::ADDITIVE:
            glEnable(GL_BLEND);
            glBlendFunc(GL_ONE, GL_ONE);
            break;
    }

    // Lets a vertex shader set gl_PointSize. Always on in WebGL, off by default here.
    glEnable(GL_PROGRAM_POINT_SIZE);

    GLbitfield clear_bits = (desc.clear ? GL_COLOR_BUFFER_BIT : 0) | (desc.depth ? GL_DEPTH_BUFFER_BIT : 0);
    if(clear_bits)
    {
        glClearColor(desc.clear_color[0], desc.clear_color[1], desc.clear_color[2], desc.clear_color[3]);
        glClear(clear_bits);
    }
}

/*
 * pass_output()
 * The texture this pass wrote most recently, or 0 for a pass that renders to the window.
 * Never the texture the pass will write next so it is always safe to sample.
 */
GLuint pass_output(const Pass& pass)
{
    if(!pass.offscreen)
        return 0;

    return pass.target[1 - pass.cur].tex;
}

/*
 * draw_pass()
 */
void draw_pass(Pass& pass, float time_now, float time_diff, const Mouse& mouse, int frame, int win_w, int win_h)
{
    GLuint fbo  = 0;
    int width   = win_w;
    int height  = win_h;

    if(pass.offscreen)
    {
        fbo    = pass.target[pass.cur].fbo;
        width  = pass.target[pass.cur].width;
        height = pass.target[pass.cur].height;
    }

    // Look up inputs before swapping, so a pass reading itself gets the previous frame
    GLuint input[NUM_CHANNELS];
    float input_res[3 * NUM_CHANNELS];
    for(int i = 0; i < NUM_CHANNELS; ++i)
    {
        int w = 0;
        int h = 0;
        input[i] = 0;

        if(pass.channel[i])
        {
            input[i] = pass_output(*pass.channel[i]);
            w = pass.channel[i]->target[0].width;
            h = pass.channel[i]->target[0].height;
        }
        else if(pass.image[i])
        {
            input[i] = pass.image[i]->tex;
            w = pass.image[i]->width;
            h = pass.image[i]->height;
        }

        // A buffer is only rendered at level 0 so its mip chain is rebuilt each time a
        // channel reads it with mipmap filtering. Images get mipmaps when loaded.
        if(pass.channel[i] && input[i] && pass.sampler[i].filter == Filter::MIPMAP)
        {
            glBindTexture(GL_TEXTURE_2D, input[i]);
            glGenerateMipmap(GL_TEXTURE_2D);
        }

        input_res[3*i + 0] = (input[i]) ? (float) w : 0.0f;
        input_res[3*i + 1] = (input[i]) ? (float) h : 0.0f;
        input_res[3*i + 2] = (input[i]) ? 1.0f : 0.0f;
    }

    // iMouse is in window pixels. Scale it to this pass's pixels so it lines up with
    // fragCoord in a buffer that isn't the size of the window. Scaling keeps the signs.
    // i_mouse (native) is left in window coordinates.
    Mouse pass_mouse = mouse;
    float sx = (float) width / (float) win_w;
    float sy = (float) height / (float) win_h;
    for(int i = 0; i < 4; ++i)
        pass_mouse.shadertoy[i] *= (i % 2 == 0) ? sx : sy;

    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width, height);
    pass.shader.use();
    set_common_uniforms(pass.uniforms, time_now, time_diff, pass_mouse, frame, width, height);

    // i_channel<i> samples from texture unit i. Unused channels get texture 0, which
    // samples as black, rather than defaulting to unit 0 and aliasing i_channel0.
    // The sampler object on each unit overrides the texture's own filter and wrap.
    for(int i = 0; i < NUM_CHANNELS; ++i)
    {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, input[i]);
        glBindSampler(i, (input[i]) ? get_sampler(pass.sampler[i].filter, pass.sampler[i].wrap) : 0);
        glUniform1i(pass.uniforms.i_channel[i], i);
    }
    glUniform3fv(pass.uniforms.i_channel_resolution, NUM_CHANNELS, input_res);

    // For vertex passes. The mouse is from the window so is the same in every pass.
    glUniform2f(pass.uniforms.i_mouse_ndc, 2.0f * mouse.native[0] / (float) win_w - 1.0f,
                                           1.0f - 2.0f * mouse.native[1] / (float) win_h);
    glUniform1f(pass.uniforms.i_vertex_count, (float) pass.desc.count);
    glUniform4fv(pass.uniforms.i_background, 1, pass.desc.clear_color);

    apply_pass_state(pass.desc);

    if(!empty_vao)
        glGenVertexArrays(1, &empty_vao);
    glBindVertexArray(empty_vao);
    glDrawArrays(gl_draw_mode(pass.desc.mode), 0, pass.desc.count);

    if(pass.offscreen)
        pass.cur = 1 - pass.cur;
}

/*
 * resolve_relative()
 * Path written in a directive in fname, relative to fname's directory
 */
static std::string resolve_relative(const std::string& fname, const std::string& path)
{
    std::filesystem::path dir = std::filesystem::path(fname).parent_path();
    return (dir / path).lexically_normal().string();
}

/*
 * parse_channel_option()
 * One "key=value" token after the channel's value. Returns false if it isn't valid.
 */
static bool parse_channel_option(const std::string& token, ChannelDirective& d)
{
    size_t eq = token.find('=');
    if(eq == std::string::npos)
        return false;

    std::string key   = token.substr(0, eq);
    std::string value = token.substr(eq + 1);

    if(key == "filter" && parse_filter(value, d.options.filter))
        d.has_filter = true;
    else if(key == "wrap" && parse_wrap(value, d.options.wrap))
        d.has_wrap = true;
    else if(key == "vflip" && (value == "true" || value == "false"))
    {
        d.options.vflip = (value == "true");
        d.has_vflip = true;
    }
    else
        return false;

    return true;
}

/*
 * read_channel_directives()
 * Reads lines of the form
 *
 *     // @iChannel1 = B
 *     // @iChannel2 = tex/noise256.png filter=nearest wrap=clamp vflip=false
 *
 * from a shader file. The value is one of A, B, C, D (Buffer A-D), none, or the path
 * of an image file relative to the shader file (no spaces). It may be followed by
 *
 *     filter=nearest|linear|mipmap
 *     wrap=clamp|repeat
 *     vflip=true|false             (images only)
 *
 * Channels the file says nothing about are left with source CHANNEL_UNSET.
 * Returns -1 if the file can't be read.
 */
int read_channel_directives(const std::string& fname, ChannelDirective directives[NUM_CHANNELS])
{
    static const std::regex directive(R"(^\s*//\s*@iChannel([0-9]+)\s*=?\s*(\S+)(.*))");

    for(int i = 0; i < NUM_CHANNELS; ++i)
        directives[i] = ChannelDirective();

    std::ifstream file(fname);
    if(!file.is_open())
        return -1;

    std::string line;
    int line_num = 0;
    while(std::getline(file, line))
    {
        line_num++;

        std::smatch match;
        if(!std::regex_search(line, match, directive))
            continue;

        int channel = std::stoi(match[1].str());
        std::string value = match[2].str();

        if(channel >= NUM_CHANNELS)
        {
            std::cerr << "[" << __func__ << "] " << fname << ":" << line_num
                << " no such channel iChannel" << channel << std::endl;
            continue;
        }

        ChannelDirective d;

        if(value == "none")
            d.source = CHANNEL_NONE;
        else if(value.size() == 1 && value[0] >= 'A' && value[0] < 'A' + NUM_CHANNELS)
            d.source = value[0] - 'A';
        else
        {
            d.source = CHANNEL_IMAGE;
            d.image_fname = resolve_relative(fname, value);
        }

        std::istringstream options(match[3].str());
        std::string token;
        while(options >> token)
        {
            if(!parse_channel_option(token, d))
                std::cerr << "[" << __func__ << "] " << fname << ":" << line_num
                    << " ignoring unknown option '" << token << "' (expected filter=nearest|linear|mipmap,"
                    << " wrap=clamp|repeat or vflip=true|false)" << std::endl;
        }

        if(d.has_vflip && d.source != CHANNEL_IMAGE)
            std::cerr << "[" << __func__ << "] " << fname << ":" << line_num
                << " vflip only applies to images, ignoring it" << std::endl;

        directives[channel] = d;
    }

    return 0;
}

/*
 * parse_size_option()
 * A "size=WxH" token, with both sides positive whole numbers
 */
static bool parse_size_option(const std::string& token, int& w, int& h)
{
    static const std::regex size(R"(size=([0-9]+)x([0-9]+))");

    std::smatch match;
    if(!std::regex_match(token, match, size) || match[1].length() > 6 || match[2].length() > 6)
        return false;

    w = std::stoi(match[1].str());
    h = std::stoi(match[2].str());
    return w > 0 && h > 0;
}

/*
 * read_pipeline_directives()
 * Reads lines of the form
 *
 *     // @bufferA = buf_a.frag
 *     // @bufferB = buf_b.frag size=1024x1024
 *     // @common  = common.glsl
 *
 * from a shader file, giving the files for Buffers A-D and the Common code. Paths are
 * relative to the shader file (no spaces). A buffer is the size of the window unless
 * size=WxH is given. Anything the file doesn't mention is left empty.
 * Returns -1 if the file can't be read.
 */
int read_pipeline_directives(const std::string& fname, PipelineDirectives& directives)
{
    static const std::regex buffer(R"(^\s*//\s*@buffer(\S)\s*=?\s*(\S+)(.*))");
    static const std::regex common(R"(^\s*//\s*@common\s*=?\s*(\S+)(.*))");

    directives = PipelineDirectives();

    std::ifstream file(fname);
    if(!file.is_open())
        return -1;

    std::string line;
    int line_num = 0;
    while(std::getline(file, line))
    {
        line_num++;

        std::smatch match;
        std::string rest;
        int buf = -1;
        if(std::regex_search(line, match, buffer))
        {
            char letter = match[1].str()[0];
            if(letter < 'A' || letter >= 'A' + NUM_BUFFERS)
            {
                std::cerr << "[" << __func__ << "] " << fname << ":" << line_num
                    << " no such buffer '" << match[1].str() << "' (expected @bufferA to @bufferD)" << std::endl;
                continue;
            }
            buf = letter - 'A';
            directives.buf_fname[buf]   = resolve_relative(fname, match[2].str());
            directives.buf_width[buf]   = 0;
            directives.buf_height[buf]  = 0;
            directives.buf_options[buf] = PassOptions();
            rest = match[3].str();
        }
        else if(std::regex_search(line, match, common))
        {
            directives.common_fname = resolve_relative(fname, match[1].str());
            rest = match[2].str();
        }
        else
            continue;

        std::istringstream extra(rest);
        std::string token;
        while(extra >> token)
        {
            int w, h;
            size_t eq = token.find('=');
            if(buf >= 0 && parse_size_option(token, w, h))
            {
                directives.buf_width[buf]  = w;
                directives.buf_height[buf] = h;
            }
            else if(buf >= 0 && eq != std::string::npos &&
                    parse_pass_option(token.substr(0, eq), token.substr(eq + 1), fname, directives.buf_options[buf]))
                ;
            else
                std::cerr << "[" << __func__ << "] " << fname << ":" << line_num
                    << " ignoring unknown option '" << token << "'"
                    << ((buf >= 0) ? " (expected size=WxH, mode=, count=, blend=, depth=, clear= or fragment=)" : "") << std::endl;
        }
    }

    return 0;
}
