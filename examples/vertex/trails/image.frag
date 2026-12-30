// Particles from a vertex pass, smeared into trails by a fragment pass.
// Run with: ./stclone examples/vertex/trails/image.frag
//
// Buffer B draws this frame's particles (cleared each frame, as vertex passes are).
// Buffer A keeps the trails: it fades its own previous frame and adds Buffer B on
// top. A runs before B, so it adds B's particles from the previous frame, one frame
// late, which can't be seen. The settings on the @bufferB line override the ones in
// particles.vert.
//
// @bufferA = trails.frag
// @bufferB = particles.vert count=3000 blend=additive
// @iChannel0 = A

void mainImage(out vec4 fragColor, in vec2 fragCoord)
{
    vec3 col = texture(iChannel0, fragCoord / iResolution.xy).rgb;
    fragColor = vec4(1.0 - exp(-1.5 * col), 1.0);     // tonemap, the trails add up past 1
}
