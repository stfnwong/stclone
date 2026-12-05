// Shadertoy style Image pass: the Buffer A trail plus the Buffer B glow.
// Run with: ./stclone shader/st_glow_image.frag
//
// @bufferA = st_trail_buf_a.frag
// @bufferB = st_glow_buf_b.frag
//
// The default mapping would be iChannel0 = A, iChannel1 = B. These lines swap them,
// to show the override:
//
// @iChannel0 = B
// @iChannel1 = A

void mainImage( out vec4 fragColor, in vec2 fragCoord )
{
    vec2 uv   = fragCoord / iResolution.xy;
    vec3 glow  = texture(iChannel0, uv).rgb;
    vec3 trail = texture(iChannel1, uv).rgb;

    fragColor = vec4(clamp(trail + 3.0 * glow, 0.0, 1.0), 1.0);
}
