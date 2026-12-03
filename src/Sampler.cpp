/*
 * SAMPLER
 * Per-channel filter and wrap settings, as GL sampler objects
 *
 * A sampler object bound to a texture unit overrides the filter and wrap settings
 * of whatever texture is bound there, so the same texture can be read with
 * different settings by different channels.
 */

#include "Sampler.hpp"


constexpr int NUM_FILTERS = 3;
constexpr int NUM_WRAPS   = 2;

static GLuint samplers[NUM_FILTERS][NUM_WRAPS] = {};


SamplerOptions default_buffer_options(void)
{
    SamplerOptions opts;
    opts.filter = Filter::LINEAR;
    opts.wrap   = Wrap::CLAMP;
    return opts;
}

SamplerOptions default_image_options(void)
{
    SamplerOptions opts;
    opts.filter = Filter::MIPMAP;
    opts.wrap   = Wrap::REPEAT;
    opts.vflip  = true;
    return opts;
}

/*
 * parse_filter()
 */
bool parse_filter(const std::string& s, Filter& filter)
{
    if(s == "nearest")
        filter = Filter::NEAREST;
    else if(s == "linear")
        filter = Filter::LINEAR;
    else if(s == "mipmap")
        filter = Filter::MIPMAP;
    else
        return false;

    return true;
}

/*
 * parse_wrap()
 */
bool parse_wrap(const std::string& s, Wrap& wrap)
{
    if(s == "clamp")
        wrap = Wrap::CLAMP;
    else if(s == "repeat")
        wrap = Wrap::REPEAT;
    else
        return false;

    return true;
}

/*
 * get_sampler()
 */
GLuint get_sampler(Filter filter, Wrap wrap)
{
    GLuint& s = samplers[(int) filter][(int) wrap];
    if(s)
        return s;

    GLint min_filter = GL_LINEAR;
    GLint mag_filter = GL_LINEAR;
    if(filter == Filter::NEAREST)
    {
        min_filter = GL_NEAREST;
        mag_filter = GL_NEAREST;
    }
    else if(filter == Filter::MIPMAP)
        min_filter = GL_LINEAR_MIPMAP_LINEAR;

    GLint gl_wrap = (wrap == Wrap::REPEAT) ? GL_REPEAT : GL_CLAMP_TO_EDGE;

    glGenSamplers(1, &s);
    glSamplerParameteri(s, GL_TEXTURE_MIN_FILTER, min_filter);
    glSamplerParameteri(s, GL_TEXTURE_MAG_FILTER, mag_filter);
    glSamplerParameteri(s, GL_TEXTURE_WRAP_S, gl_wrap);
    glSamplerParameteri(s, GL_TEXTURE_WRAP_T, gl_wrap);

    return s;
}

/*
 * destroy_samplers()
 */
void destroy_samplers(void)
{
    for(int f = 0; f < NUM_FILTERS; ++f)
    {
        for(int w = 0; w < NUM_WRAPS; ++w)
        {
            if(samplers[f][w])
                glDeleteSamplers(1, &samplers[f][w]);
            samplers[f][w] = 0;
        }
    }
}
