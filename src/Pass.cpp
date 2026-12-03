/*
 * PASS
 * Helpers for a single full screen shader pass
 *
 */

#include <iostream>
#include <fstream>
#include <filesystem>
#include <regex>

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

        input_res[3*i + 0] = (input[i]) ? (float) w : 0.0f;
        input_res[3*i + 1] = (input[i]) ? (float) h : 0.0f;
        input_res[3*i + 2] = (input[i]) ? 1.0f : 0.0f;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width, height);
    pass.shader.use();
    set_common_uniforms(pass.uniforms, time_now, time_diff, mouse, frame, width, height);

    // i_channel<i> samples from texture unit i. Unused channels get texture 0, which
    // samples as black, rather than defaulting to unit 0 and aliasing i_channel0.
    for(int i = 0; i < NUM_CHANNELS; ++i)
    {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, input[i]);
        glUniform1i(pass.uniforms.i_channel[i], i);
    }
    glUniform3fv(pass.uniforms.i_channel_resolution, NUM_CHANNELS, input_res);

    glDrawArrays(GL_TRIANGLES, 0, 6);

    if(pass.offscreen)
        pass.cur = 1 - pass.cur;
}

/*
 * read_channel_directives()
 * Reads lines of the form
 *
 *     // @iChannel1 = B
 *     // @iChannel2 = tex/noise256.png
 *
 * from a shader file, where the value is one of A, B, C, D (Buffer A-D), none, or the
 * path of an image file relative to the shader file (no spaces).
 *
 * source[i] is set to 0-3 for Buffer A-D, CHANNEL_NONE, CHANNEL_IMAGE (with the
 * resolved path in image_fname[i]), or CHANNEL_UNSET if the file says nothing about
 * channel i. Returns -1 if the file can't be read.
 */
int read_channel_directives(const std::string& fname, int source[NUM_CHANNELS], std::string image_fname[NUM_CHANNELS])
{
    static const std::regex directive(R"(^\s*//\s*@iChannel([0-9]+)\s*=?\s*(\S+))");

    for(int i = 0; i < NUM_CHANNELS; ++i)
    {
        source[i] = CHANNEL_UNSET;
        image_fname[i].clear();
    }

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

        if(value == "none")
            source[channel] = CHANNEL_NONE;
        else if(value.size() == 1 && value[0] >= 'A' && value[0] < 'A' + NUM_CHANNELS)
            source[channel] = value[0] - 'A';
        else
        {
            source[channel] = CHANNEL_IMAGE;
            std::filesystem::path dir = std::filesystem::path(fname).parent_path();
            image_fname[channel] = (dir / value).lexically_normal().string();
        }
    }

    return 0;
}
