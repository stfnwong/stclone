// Shadertoy style Common tab, shared by st_palette_buf_a.frag and st_palette_image.frag.
// Run with:
//   ./stclone -C shader/st_palette_common.glsl -a shader/st_palette_buf_a.frag shader/st_palette_image.frag

#define TRAIL_FADE 0.985

// Soft round brush of radius r centred on m
float brush(vec2 p, vec2 m, float r)
{
    return smoothstep(r, 0.0, length(p - m));
}

// iq's cosine palette, https://iquilezles.org/articles/palettes/
vec3 palette(float t)
{
    return 0.5 + 0.5 * cos(6.28318 * (t + vec3(0.0, 0.33, 0.67)));
}
