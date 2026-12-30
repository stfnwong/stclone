// Buffer A: the trails. Fades the previous frame and adds the particles from Buffer B.
// Run with: ./stclone examples/vertex/trails/image.frag
//
// @iChannel0 = A
// @iChannel1 = B

void mainImage(out vec4 fragColor, in vec2 fragCoord)
{
    vec2 uv   = fragCoord / iResolution.xy;
    vec3 prev = (iFrame == 0) ? vec3(0.0) : texture(iChannel0, uv).rgb;
    fragColor = vec4(0.96 * prev + texture(iChannel1, uv).rgb, 1.0);
}
