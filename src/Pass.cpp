/*
 * PASS
 * Helpers for a single full screen shader pass
 *
 */

#include <iostream>
#include <fstream>
#include <filesystem>
#include <regex>
#include <sstream>

#include "Pass.hpp"


/*
 * load_pass_shader()
 */
int load_pass_shader(Shader& shader, ShaderUniforms& uniforms, const std::string& vert_fname, const std::string& frag_fname, const std::string& common_fname)
{
    int status = shader.load(vert_fname, frag_fname, common_fname);
    if(status < 0 || !shader.ok())
    {
        std::cerr << "[" << __func__ << "] failed to load shader files ["
            << vert_fname << "] and [" << frag_fname << "]" << std::endl;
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
 */
int load_pass(Pass& pass, const std::string& vert_fname, const std::string& frag_fname, const std::string& common_fname)
{
    return load_pass_shader(pass.shader, pass.uniforms, vert_fname, frag_fname, common_fname);
}

/*
 * create_pass_targets()
 * Replaces any existing targets, so this also serves to clear and resize them.
 */
bool create_pass_targets(Pass& pass, int width, int height)
{
    destroy_pass_targets(pass);

    for(int i = 0; i < 2; ++i)
    {
        if(!create_render_target(pass.target[i], width, height))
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
 * pass_output()
 * The texture this pass wrote most recently, or 0 for a pass that renders to the window.
 * Never the texture the pass will write next, so it is always safe to sample.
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

        // A buffer is only rendered at level 0, so its mip chain is rebuilt each time a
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

    // iMouse is in window pixels. Scale it to this pass's pixels, so it lines up with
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

    glDrawArrays(GL_TRIANGLES, 0, 6);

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
            directives.buf_fname[buf]  = resolve_relative(fname, match[2].str());
            directives.buf_width[buf]  = 0;
            directives.buf_height[buf] = 0;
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
            if(buf >= 0 && parse_size_option(token, w, h))
            {
                directives.buf_width[buf]  = w;
                directives.buf_height[buf] = h;
            }
            else
                std::cerr << "[" << __func__ << "] " << fname << ":" << line_num
                    << " ignoring unknown option '" << token << "'"
                    << ((buf >= 0) ? " (expected size=WxH, e.g. size=1024x1024)" : "") << std::endl;
        }
    }

    return 0;
}
