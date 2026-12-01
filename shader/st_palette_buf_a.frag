// Shadertoy style Buffer A: accumulates brush strokes as a single intensity value.
// Needs -C shader/st_palette_common.glsl

void mainImage( out vec4 fragColor, in vec2 fragCoord )
{
    float prev = (iFrame == 0) ? 0.0 : texture(iChannel0, fragCoord / iResolution.xy).r;
    float v = prev * TRAIL_FADE + 0.2 * brush(fragCoord, iMouse.xy, 25.0);

    fragColor = vec4(v, 0.0, 0.0, 1.0);
}
