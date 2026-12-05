// Shadertoy style Image pass: colours Buffer A's intensity with the shared palette.
// Run with: ./stclone shader/st_palette_image.frag
//
// @common  = st_palette_common.glsl
// @bufferA = st_palette_buf_a.frag

void mainImage( out vec4 fragColor, in vec2 fragCoord )
{
    float v = texture(iChannel0, fragCoord / iResolution.xy).r;
    vec3 col = (v > 0.01) ? palette(0.3 * v + 0.1 * iTime) * min(v, 1.0) : vec3(0.0);

    fragColor = vec4(col, 1.0);
}
