/*
 * PASS
 * Helpers for a single full screen shader pass
 *
 */

#ifndef __PASS_HPP
#define __PASS_HPP

#include <string>
#include <GL/glew.h>

#include "Image.hpp"
#include "Mouse.hpp"
#include "RenderTarget.hpp"
#include "Sampler.hpp"
#include "Shader.hpp"


constexpr int NUM_CHANNELS = 4;
constexpr int NUM_BUFFERS  = 4;     // Shadertoy Buffers A-D

/*
 * Shader uniforms. Locations are per-program, so each pass has its own copy.
 */
struct ShaderUniforms
{
    GLint i_time;
    GLint i_time_delta;
    GLint i_resolution;
    GLint i_mouse;
    GLint i_mouse_st;               // Shadertoy iMouse
    GLint i_frame;
    GLint i_channel[NUM_CHANNELS];
    GLint i_channel_resolution;
};

/*
 * Pass
 * One full screen shader pass. An offscreen pass (a Shadertoy "Buffer") renders into a
 * ping-pong pair of targets, otherwise the pass renders into the window.
 *
 * channel[i] is the pass whose output is bound to i_channel<i>. It may be this pass, in
 * which case the shader sees its own output from the previous frame. If channel[i] is
 * null, image[i] is used instead, and if both are null the channel samples as black.
 * sampler[i] sets how the channel is filtered and wrapped.
 */
struct Pass
{
    Shader shader;
    ShaderUniforms uniforms;
    bool offscreen = false;
    RenderTarget target[2];
    int cur = 0;                        // index of the target written next
    const Pass* channel[NUM_CHANNELS] = {nullptr, nullptr, nullptr, nullptr};
    const ImageTexture* image[NUM_CHANNELS] = {nullptr, nullptr, nullptr, nullptr};
    SamplerOptions sampler[NUM_CHANNELS];
};

int load_pass_shader(Shader& shader, ShaderUniforms& uniforms, const std::string& vert_fname, const std::string& frag_fname, const std::string& common_fname = "");
void set_common_uniforms(const ShaderUniforms& uniforms, float time_now, float time_diff, const Mouse& mouse, int frame, int width, int height);


int    load_pass(Pass& pass, const std::string& vert_fname, const std::string& frag_fname, const std::string& common_fname = "");
bool   create_pass_targets(Pass& pass, int width, int height);
void   destroy_pass_targets(Pass& pass);
GLuint pass_output(const Pass& pass);

// Values written by read_channel_directives()
constexpr int CHANNEL_UNSET = -2;       // no directive for this channel
constexpr int CHANNEL_NONE  = -1;       // directive says "none"
constexpr int CHANNEL_IMAGE = -3;       // directive gives an image file

/*
 * ChannelDirective
 * What a "// @iChannel<i> = X option=value ..." line says. Options the line doesn't
 * give are left unset (has_* false), so the defaults for the kind of input apply.
 */
struct ChannelDirective
{
    int source = CHANNEL_UNSET;         // 0-3 for Buffer A-D, or CHANNEL_*
    std::string image_fname;            // resolved path, for CHANNEL_IMAGE

    bool has_filter = false;
    bool has_wrap   = false;
    bool has_vflip  = false;
    SamplerOptions options;
};

int    read_channel_directives(const std::string& fname, ChannelDirective directives[NUM_CHANNELS]);

/*
 * PipelineDirectives
 * The files a "// @bufferA = buf_a.frag size=WxH" or "// @common = common.glsl" line
 * names, resolved relative to the file the line is in. Empty means not given. A
 * buffer size of 0 means the window size.
 */
struct PipelineDirectives
{
    std::string buf_fname[NUM_BUFFERS];
    int buf_width[NUM_BUFFERS]  = {0, 0, 0, 0};
    int buf_height[NUM_BUFFERS] = {0, 0, 0, 0};
    std::string common_fname;
};

int    read_pipeline_directives(const std::string& fname, PipelineDirectives& directives);
void   draw_pass(Pass& pass, float time_now, float time_diff, const Mouse& mouse, int frame, int win_w, int win_h);

#endif /*__PASS_HPP*/
