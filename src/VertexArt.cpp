/*
 * VERTEX ART
 * Wraps vertexshaderart.com style shaders (no #version, a main() that sets
 * gl_Position and v_color from vertexId) so they compile against the stclone uniforms
 *
 */

#include <cctype>
#include <filesystem>

#include "VertexArt.hpp"


// Uniforms shared by both stages. Unused ones are dropped by the compiler and their
// locations come back as -1 which is ignored by glUniform*().
#define VERTEX_ART_UNIFORMS R"(
uniform float i_time;
uniform float i_time_delta;
uniform vec2  i_resolution;
uniform vec4  i_mouse_st;       // Shadertoy iMouse, see Mouse.hpp
uniform vec2  i_mouse_ndc;      // pointer position, -1 to 1 with y up, button or not
uniform int   i_frame;
uniform float i_vertex_count;
uniform vec4  i_background;     // the pass's clear colour
uniform sampler2D i_channel0;
uniform sampler2D i_channel1;
uniform sampler2D i_channel2;
uniform sampler2D i_channel3;
uniform vec3  i_channel_resolution[4];
)"

// Macros to map names from the vertexshaderart style to my preferred style. This allows
// us to drop in a vertexshaderart shader directly without having to do source edits
// or otherwise notify the program about unifor names.

#define VERTEX_ART_NAMES R"(
#define vertex_count        i_vertex_count
#define vertexCount         i_vertex_count
#define time                i_time
#define resolution          i_resolution
#define mouse               i_mouse_ndc
#define background          i_background

#define iTime               i_time
#define iTimeDelta          i_time_delta
#define iFrame              i_frame
#define iResolution         vec3(i_resolution, 1.0)
#define iMouse              i_mouse_st
#define iChannel0           i_channel0
#define iChannel1           i_channel1
#define iChannel2           i_channel2
#define iChannel3           i_channel3
#define iChannelResolution  i_channel_resolution

// WebGL 1 (GLSL ES 1.0) spellings
#define texture2D           texture
)"


// vertexId and vertex_id are real globals rather than macros for gl_VertexID so 
// that a shader can assign to them. On vertexshaderart.com these are floats.
// The user's main() is renamed so the wrapper's can set them before calling it.
static const char* vertex_header = "#version 330 core\n" VERTEX_ART_UNIFORMS R"(
out vec4 v_color;

float vertexId;
float vertex_id;
)" VERTEX_ART_NAMES R"(
#define varying             out
#define main                _vsa_main

)";

static const char* vertex_footer = R"(

#undef main
void main(void)
{
    vertexId     = float(gl_VertexID);
    vertex_id    = vertexId;
    gl_PointSize = 1.0;
    v_color      = vec4(1.0);       // white if the shader never sets it
    _vsa_main();
}
)";

// A fragment shader for a vertex pass written in WebGL 1 style (gl_FragColor and
// "varying vec4 v_color"). gl_FragColor is a built-in that core GLSL dropped, and names
// starting with gl_ are reserved so that source has to be renamed (we can't just #define away the difference).
static const char* fragment_header = "#version 330 core\n" VERTEX_ART_UNIFORMS R"(
in vec4 v_color;
out vec4 _vsa_frag_color;
)" VERTEX_ART_NAMES R"(
#define varying             in
#define main                _vsa_main

)";

static const char* fragment_footer = R"(

#undef main
void main(void)
{
    _vsa_main();
}
)";


/*
 * is_vertex_file()
 * A pass whose file ends in .vert is a vertex pass
 */
bool is_vertex_file(const std::string& fname)
{
    return std::filesystem::path(fname).extension() == ".vert";
}

/*
 * wrap()
 * #line directives as for Shadertoy sources: in compile errors "1:N" is line N of the
 * common file and "0:N" is line N of the pass's own file.
 */
static std::string wrap(const char* header, const std::string& source, const std::string& common_source, const char* footer)
{
    std::string out(header);

    if(!common_source.empty())
        out += "#line 1 1\n" + common_source + "\n";

    out += "#line 1 0\n" + source + footer;

    return out;
}

/*
 * replace_word()
 * Replaces whole-word occurrences of name so that gl_FragColorX is unmodified
 */
static std::string replace_word(const std::string& source, const std::string& name, const std::string& with)
{
    auto is_ident = [](char c) { return std::isalnum((unsigned char) c) || c == '_'; };

    std::string out;
    size_t pos = 0;
    while(true)
    {
        size_t found = source.find(name, pos);
        if(found == std::string::npos)
            break;

        bool starts = (found == 0) || !is_ident(source[found - 1]);
        bool ends   = (found + name.size() >= source.size()) || !is_ident(source[found + name.size()]);
        out += source.substr(pos, found - pos);
        out += (starts && ends) ? with : name;
        pos = found + name.size();
    }
    out += source.substr(pos);

    return out;
}

/*
 * wrap_vertex_art_source()
 * For a vertex pass's vertex shader with no #version
 */
std::string wrap_vertex_art_source(const std::string& source, const std::string& common_source)
{
    return wrap(vertex_header, source, common_source, vertex_footer);
}

/*
 * wrap_vertex_art_fragment()
 * For a vertex pass's own fragment shader with no #version
 */
std::string wrap_vertex_art_fragment(const std::string& source, const std::string& common_source)
{
    return wrap(fragment_header, replace_word(source, "gl_FragColor", "_vsa_frag_color"), common_source, fragment_footer);
}
