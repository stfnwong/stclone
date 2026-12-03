/*
 * SAMPLER
 * Per-channel filter and wrap settings, as GL sampler objects
 *
 */

#ifndef __SAMPLER_HPP
#define __SAMPLER_HPP

#include <string>
#include <GL/glew.h>


enum class Filter { NEAREST, LINEAR, MIPMAP };
enum class Wrap   { CLAMP, REPEAT };

/*
 * SamplerOptions
 * How a channel samples its input. vflip only applies to images, and is applied
 * when the image is loaded rather than by the sampler.
 */
struct SamplerOptions
{
    Filter filter = Filter::LINEAR;
    Wrap   wrap   = Wrap::CLAMP;
    bool   vflip  = true;
};

// Shadertoy's defaults for each kind of input
SamplerOptions default_buffer_options(void);
SamplerOptions default_image_options(void);

bool parse_filter(const std::string& s, Filter& filter);
bool parse_wrap(const std::string& s, Wrap& wrap);

// One shared sampler object per filter/wrap combination, created on first use
GLuint get_sampler(Filter filter, Wrap wrap);
void   destroy_samplers(void);

#endif /*__SAMPLER_HPP*/
