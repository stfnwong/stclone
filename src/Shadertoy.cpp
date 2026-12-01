/*
 * SHADERTOY
 * Wraps Shadertoy style fragment shaders (no #version, just mainImage()) so they
 * compile against the stclone uniforms
 *
 */

#include <sstream>

#include "Shadertoy.hpp"


// Shadertoy names are macros over the uniforms that stclone already sets, so the
// C++ side doesn't need to know whether a shader was wrapped.
static const char* shadertoy_header = R"(#version 330 core

uniform float i_time;
uniform float i_time_delta;
uniform vec2  i_resolution;
uniform vec4  i_mouse;
uniform int   i_frame;
uniform sampler2D i_channel0;
uniform sampler2D i_channel1;
uniform sampler2D i_channel2;
uniform sampler2D i_channel3;
uniform vec3  i_channel_resolution[4];

out vec4 _st_frag_color;

#define iTime               i_time
#define iTimeDelta          i_time_delta
#define iFrame              i_frame
#define iFrameRate          (1.0 / i_time_delta)
#define iResolution         vec3(i_resolution, 1.0)
#define iChannel0           i_channel0
#define iChannel1           i_channel1
#define iChannel2           i_channel2
#define iChannel3           i_channel3
#define iChannelResolution  i_channel_resolution

// SDL mouse y is top-down, Shadertoy is bottom-up. zw is the click position while
// the button is held, 0 otherwise.
#define iMouse vec4(i_mouse.x, i_resolution.y - i_mouse.y, i_mouse.z, (i_mouse.w > 0.0) ? i_resolution.y - i_mouse.w : 0.0)

)";

static const char* shadertoy_footer = R"(

void main(void)
{
    mainImage(_st_frag_color, gl_FragCoord.xy);
}
)";


/*
 * is_shadertoy_source()
 * True if there is no #version directive and mainImage() appears somewhere
 */
bool is_shadertoy_source(const std::string& source)
{
    std::istringstream stream(source);
    std::string line;

    while(std::getline(stream, line))
    {
        // the preprocessor allows whitespace before and after the '#'
        size_t pos = line.find_first_not_of(" \t");
        if(pos == std::string::npos || line[pos] != '#')
            continue;

        pos = line.find_first_not_of(" \t", pos + 1);
        if(pos != std::string::npos && line.compare(pos, 7, "version") == 0)
            return false;
    }

    return source.find("mainImage") != std::string::npos;
}

/*
 * wrap_shadertoy_source()
 * common_source is the Shadertoy "Common" tab, shared by every pass. May be empty.
 *
 * The #line directives make compile errors report line numbers from the original
 * files, with source string 1 for the common code and 0 for the pass, e.g.
 * "1:12" is line 12 of the common file and "0:12" is line 12 of the pass.
 */
std::string wrap_shadertoy_source(const std::string& source, const std::string& common_source)
{
    std::string out(shadertoy_header);

    if(!common_source.empty())
        out += "#line 1 1\n" + common_source + "\n";

    out += "#line 1 0\n" + source + shadertoy_footer;

    return out;
}
