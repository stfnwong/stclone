// Common code for the terrain example: noise shared by Buffer A (which bakes the
// heightmap) and the Image pass (which adds fine detail to the lighting), and the
// terrain and camera path shared by Buffer B (camera height) and the Image pass.
// Run with: ./stclone examples/terrain/image.frag

// Two well mixed random uints from two uints (Jarzynski and Olano's pcg2d). A cheap
// hash that is close to linear shows up here: each octave's lattice is a refinement
// of the one before, so related lattice points must not get related values.
uvec2 pcg2d(uvec2 v)
{
    v = v * 1664525u + 1013904223u;
    v.x += v.y * 1664525u;
    v.y += v.x * 1664525u;
    v ^= v >> 16u;
    v.x += v.y * 1664525u;
    v.y += v.x * 1664525u;
    v ^= v >> 16u;
    return v;
}

// Random unit vector for a lattice point. The lattice repeats every `period` cells.
vec2 lattice_grad(vec2 i, float period)
{
    uvec2 h = pcg2d(uvec2(mod(i, period)));
    float a = 6.2831853 * float(h.x) * (1.0 / 4294967296.0);
    return vec2(cos(a), sin(a));
}

// Gradient noise and its derivative: .x is the value (about -0.7 to 0.7), .yz is
// d/dx and d/dy. Tiles every `period` units. Gradient noise rather than value noise,
// as value noise looks blocky, lined up with the axes.
vec3 noised(vec2 p, float period)
{
    vec2 i = floor(p);
    vec2 f = fract(p);

    // quintic fade, so the derivative is continuous too
    vec2 u  = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    vec2 du = 30.0 * f * f * (f * (f - 2.0) + 1.0);

    vec2 ga = lattice_grad(i,                  period);
    vec2 gb = lattice_grad(i + vec2(1.0, 0.0), period);
    vec2 gc = lattice_grad(i + vec2(0.0, 1.0), period);
    vec2 gd = lattice_grad(i + vec2(1.0, 1.0), period);

    float va = dot(ga, f);
    float vb = dot(gb, f - vec2(1.0, 0.0));
    float vc = dot(gc, f - vec2(0.0, 1.0));
    float vd = dot(gd, f - vec2(1.0, 1.0));
    float k4 = va - vb - vc + vd;

    float value = va + u.x * (vb - va) + u.y * (vc - va) + u.x * u.y * k4;
    vec2  deriv = ga + u.x * (gb - ga) + u.y * (gc - ga) + u.x * u.y * (ga - gb - gc + gd)
                + du * (u.yx * k4 + vec2(vb, vc) - va);

    return vec3(value, deriv);
}


// ---- Terrain, for the passes that read the heightmap (Buffer B and Image) ----

#define TERRAIN_SIZE   48.0     // world units covered by one copy of the heightmap
#define HEIGHT_SCALE   9.0      // world height of a heightmap value of 1

// Heightmap texel: .r height, .gb slope in texture coordinates. Reads iChannel0, so
// only call these from passes where iChannel0 is Buffer A. textureLod rather than
// texture(): inside a loop, neighbouring pixels have taken different paths, so the
// derivatives texture() picks a mip level from are meaningless.
vec3 heightmap(vec2 xz)
{
    return textureLod(iChannel0, xz / TERRAIN_SIZE, 0.0).rgb;
}

float terrain(vec2 xz)
{
    return HEIGHT_SCALE * heightmap(xz).r;
}

// ---- Camera path. Buffer B works out the height, the Image pass the rest ----

const vec2 CAM_HEADING = vec2(0.5144958, 0.8574929);   // normalize(vec2(0.6, 1.0))

vec2 camera_xz(float time)
{
    return 2.5 * time * CAM_HEADING;
}
