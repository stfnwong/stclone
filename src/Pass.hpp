/*
 * PASS
 * One shader pass: what it draws (PassDesc) and the GL state to draw it (Pass)
 *
 */

#ifndef __PASS_HPP
#define __PASS_HPP

#include <array>
#include <optional>
#include <string>
#include <GL/glew.h>

#include "Image.hpp"
#include "Mouse.hpp"
#include "RenderTarget.hpp"
#include "Sampler.hpp"
#include "Shader.hpp"


constexpr int NUM_CHANNELS = 4;
constexpr int NUM_BUFFERS  = 4;     // Shadertoy Buffers A-D

constexpr int MAX_VERTEX_COUNT = 100000;    // vertexshaderart.com's limit

/*
 * DrawMode
 * The primitive glDrawArrays() assembles the vertices into.
 */
enum class DrawMode
{
    POINTS,
    LINES,
    LINE_STRIP,
    LINE_LOOP,
    TRIANGLES,
    TRIANGLE_STRIP,
    TRIANGLE_FAN
};

/*
 * Blend
 * How a pass's output combines with what is already in its target
 *   NONE           replaces it
 *   PREMULTIPLIED  over, for colours premultiplied by alpha: src + (1 - src.a) * dst
 *   ADDITIVE       src + dst
 */
enum class Blend
{
    NONE,
    PREMULTIPLIED,
    ADDITIVE
};

bool   parse_draw_mode(const std::string& s, DrawMode& mode);
bool   parse_blend(const std::string& s, Blend& blend);
GLenum gl_draw_mode(DrawMode mode);

/*
 * PassDesc
 * Describes what a pass draws and how to draw it. This collects all input sources 
 * like files, command line directives and so on. Creation of GL objects is deferred 
 * so that checking can occur in this object before construction.
 *
 * The default settings give a Shadertoy-style fragment pass. The stock vertext shader 
 * draws one triangle (count 3) that covers the whole target and the fragment shader
 * does the rest. A vertex shader pass changes vert_fname, mode, count, and often
 * blend, depth and clear.
 *
 * A pass draws into a target based on which buffer it is in. In this way each target 
 * has exactly one pass which is rendered in buffer-order (we render buffer A first,
 * then buffer B and so on alphabetically).
 */
struct PassDesc
{
    std::string vert_fname;             // empty: the stock full screen triangle
    std::string frag_fname;
    std::string common_fname;           // Shadertoy Common code, empty for none

    DrawMode mode  = DrawMode::TRIANGLES;
    int      count = 3;                 // vertices, 0 to MAX_VERTEX_COUNT
    Blend    blend = Blend::NONE;
    bool     depth = false;             // depth test, against a depth buffer cleared each frame
    bool     clear = false;             // clear to clear_color each frame. Not needed when every
                                        // pixel is drawn, as with the full screen triangle
    float    clear_color[4] = {0.0f, 0.0f, 0.0f, 1.0f};

    int width  = 0;                     // offscreen size, 0 for the window's
    int height = 0;
};

bool     check_pass_desc(PassDesc& desc, const std::string& name);
PassDesc vertex_pass_defaults(void);

/*
 * PassOptions
 * Settings for a pass from "// @mode = lines" style lines in its file, or from
 * "mode=lines" options on an @buffer line. Given options are set, unspecified 
 * options fail through to defaults for the given pass type.
 *
 *   mode=points|lines|line_strip|line_loop|triangles|triangle_strip|triangle_fan
 *   count=N                0 to MAX_VERTEX_COUNT
 *   blend=none|premultiplied|additive
 *   depth=true|false
 *   clear=none|R,G,B[,A]   clear colour each frame (in a file, spaces also separate)
 *   fragment=file          path to fragment shader for a vertex pass, relative to 
 *                          the file the setting is in
 */
struct PassOptions
{
    std::optional<DrawMode> mode;
    std::optional<int>      count;
    std::optional<Blend>    blend;
    std::optional<bool>     depth;
    std::optional<bool>     clear;
    std::optional<std::array<float, 4>> clear_color;
    std::optional<std::string> frag_fname;
};

bool   parse_pass_option(const std::string& key, const std::string& value, const std::string& fname, PassOptions& opts);
int    read_pass_options(const std::string& fname, PassOptions& opts);
void   apply_pass_options(PassDesc& desc, const PassOptions& opts);

/*
 * Shader uniforms. 
 * Locations are per-program meaning each pass has its own copy.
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
    GLint i_mouse_ndc;              // vertexshaderart.com mouse
    GLint i_vertex_count;
    GLint i_background;
};

/*
 * Pass
 * The GL side of a pass: its program, targets and inputs, and the PassDesc it was
 * made from. An offscreen pass (a "Buffer" in Shadertoy parlance) renders into a 
 * ping-pong pair of targets, otherwise the pass renders into the window.
 *
 * channel[i] is the pass whose output is bound to i_channel<i>. It may be this pass, in
 * which case the shader sees its own output from the previous frame. If channel[i] is
 * null, image[i] is used instead, and if both are null the channel samples as black.
 * sampler[i] sets how the channel is filtered and wrapped.
 */
struct Pass
{
    PassDesc desc;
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


int    load_pass(Pass& pass, const PassDesc& desc);
bool   create_pass_targets(Pass& pass, int width, int height);
void   destroy_pass_resources(void);
void   destroy_pass_targets(Pass& pass);
GLuint pass_output(const Pass& pass);

// Values written by read_channel_directives()
constexpr int CHANNEL_UNSET = -2;       // no directive for this channel
constexpr int CHANNEL_NONE  = -1;       // directive says "none"
constexpr int CHANNEL_IMAGE = -3;       // directive gives an image file

/*
 * ChannelDirective
 * What a "// @iChannel<i> = X option=value ..." line says. Options that are not
 * provided by the line are left unset. Unset fields (has_* = false) fail over to 
 * defaults for that kind of input.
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
 * buffer size of 0 means the window size. An @buffer line can also give any of the
 * PassOptions, which override the buffer file's own.
 */
struct PipelineDirectives
{
    std::string buf_fname[NUM_BUFFERS];
    int buf_width[NUM_BUFFERS]  = {0, 0, 0, 0};
    int buf_height[NUM_BUFFERS] = {0, 0, 0, 0};
    PassOptions buf_options[NUM_BUFFERS];       // mode=lines etc. on the @buffer line
    std::string common_fname;
};

int    read_pipeline_directives(const std::string& fname, PipelineDirectives& directives);
void   draw_pass(Pass& pass, float time_now, float time_diff, const Mouse& mouse, int frame, int win_w, int win_h);

#endif /*__PASS_HPP*/
