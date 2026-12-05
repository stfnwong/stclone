// Shadertoy style Buffer A: accumulates brush strokes (left button held) as a single
// intensity value.
// Uses st_palette_common.glsl. Run with: ./stclone shader/st_palette_image.frag

void mainImage( out vec4 fragColor, in vec2 fragCoord )
{
    float prev = (iFrame == 0) ? 0.0 : texture(iChannel0, fragCoord / iResolution.xy).r;
    float held = (iMouse.z > 0.0) ? 1.0 : 0.0;
    float v = prev * TRAIL_FADE + 0.2 * held * brush(fragCoord, iMouse.xy, 25.0);

    fragColor = vec4(v, 0.0, 0.0, 1.0);
}
