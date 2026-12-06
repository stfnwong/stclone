// Buffer A: bakes the terrain heightmap. Its size (1024x1024) is set by the
// @bufferA line in image.frag, so the map doesn't depend on the window.
//
//   .r   height, roughly 0 to 1
//   .gb  slope: d(height)/du and d(height)/dv, in texture coordinates
//
// The map never changes, so it is only computed on frame 0. After that each frame
// copies its previous frame (iChannel0 is this buffer). Press r to rebuild it.
// Run with: ./stclone examples/terrain/image.frag
//
// @iChannel0 = A

#define PERIOD  4.0     // noise cells across the map at the lowest octave; whole number so it tiles
#define OCTAVES 8

float terrain_fbm(vec2 uv)
{
    vec2  p      = uv * PERIOD;
    float period = PERIOD;
    float amp    = 0.5;
    float h      = 0.0;

    for(int i = 0; i < OCTAVES; ++i)
    {
        h += amp * noised(p, period).x;

        // Next octave: twice the frequency, with a whole-number offset so octaves
        // don't line up. Doubling the period keeps every octave tiling over uv in [0, 1).
        p       = 2.0 * p + vec2(17.0, 31.0);
        period *= 2.0;
        amp    *= 0.5;
    }

    // fbm is about -0.5 to 0.5 here. Shape it into 0 to 1 with flatter valleys and
    // sharper peaks: low ground squashed together, high ground stretched apart.
    h = clamp(h + 0.5, 0.0, 1.0);
    return pow(smoothstep(0.1, 0.95, h), 1.6);
}

void mainImage(out vec4 fragColor, in vec2 fragCoord)
{
    if(iFrame > 0)
    {
        fragColor = texelFetch(iChannel0, ivec2(fragCoord), 0);
        return;
    }

    vec2 uv = fragCoord / iResolution.xy;

    // Slope from central differences. Costs 4 more fbm calls, but only once, and saves
    // the Image pass 4 texture reads per pixel. The noise tiles, so this is seamless.
    vec2  e  = vec2(0.5 / iResolution.x, 0.0);
    float h  = terrain_fbm(uv);
    float du = terrain_fbm(uv + e.xy) - terrain_fbm(uv - e.xy);
    float dv = terrain_fbm(uv + e.yx) - terrain_fbm(uv - e.yx);

    fragColor = vec4(h, vec2(du, dv) / (2.0 * e.x), 1.0);
}
