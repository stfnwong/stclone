// Terrain from a heightmap baked into Buffer A. Raymarches the heightfield, with
// soft shadows from the sun, materials by height and slope, and distance fog.
// Drag with the left mouse button to look around.
// Run with: ./stclone shader/terrain/image.frag
//
// @common  = common.glsl
// @bufferA = buf_a.frag size=1024x1024
// @iChannel0 = A wrap=repeat

#define TERRAIN_SIZE   48.0     // world units covered by one copy of the heightmap
#define HEIGHT_SCALE   9.0      // world height of a heightmap value of 1
#define MAX_DIST       140.0
#define SHOW_HEIGHTMAP 1        // 1: show Buffer A in the bottom left corner

const vec3 SUN_DIR = normalize(vec3(-0.9, 0.3, 0.25));   // low, from the left of the flight path
const vec3 SUN_COL = vec3(1.6, 1.35, 1.0);
const vec3 FOG_COL = vec3(0.62, 0.70, 0.80);

// Heightmap texel: .r height, .gb slope in texture coordinates. textureLod rather than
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

// Normal from the slope stored in the heightmap, plus a little noise for detail
// finer than the heightmap's texels. The noise is only used for lighting, so it costs
// one evaluation per pixel, not one per raymarch step.
vec3 terrain_normal(vec2 xz, float dist)
{
    vec2 slope = heightmap(xz).gb * (HEIGHT_SCALE / TERRAIN_SIZE);   // per world unit

    // fade the detail out with distance, where it would only alias
    float detail = 0.25 * clamp(1.0 - dist / 60.0, 0.0, 1.0);
    slope += detail * noised(xz * 1.5, 1e6).yz + 0.5 * detail * noised(xz * 3.7 + 11.0, 1e6).yz;

    return normalize(vec3(-slope.x, 1.0, -slope.y));
}

// Distance along the ray to the terrain, or -1 for sky
float march(vec3 ro, vec3 rd)
{
    float t      = 0.0;
    float last_t = 0.0;
    float last_d = ro.y - terrain(ro.xz);

    for(int i = 0; i < 300; ++i)
    {
        vec3  p = ro + t * rd;
        float d = p.y - terrain(p.xz);

        // Stepped below the surface: the crossing is between the last two steps.
        // Assume the height changes linearly between them and solve for zero.
        if(d < 0.0)
            return last_t + (t - last_t) * last_d / (last_d - d);

        // above every peak and climbing, so it can't hit anything
        if(t > MAX_DIST || (rd.y > 0.0 && p.y > HEIGHT_SCALE))
            break;

        last_t = t;
        last_d = d;

        // The height above the terrain is not a safe distance on a steep slope, so step
        // a fraction of it. The minimum, growing with distance, keeps it moving.
        t += max(0.4 * d, 0.01 + 0.002 * t);
    }

    return -1.0;
}

// Soft shadow: how close the ray towards the sun passes to the terrain, relative to
// how far along it is. 0 is full shadow.
float soft_shadow(vec3 p)
{
    float res = 1.0;
    float t   = 0.1;

    for(int i = 0; i < 48; ++i)
    {
        vec3  q = p + t * SUN_DIR;
        float d = q.y - terrain(q.xz);

        res = min(res, 10.0 * d / t);
        if(res < 0.0 || q.y > HEIGHT_SCALE)
            break;

        t += clamp(0.5 * d, 0.05, 2.0);
    }

    return smoothstep(0.0, 1.0, res);
}

vec3 sky(vec3 rd)
{
    vec3  col = mix(FOG_COL, vec3(0.30, 0.50, 0.85), clamp(rd.y * 2.5, 0.0, 1.0));
    float sun = max(dot(rd, SUN_DIR), 0.0);
    col += vec3(1.0, 0.8, 0.5) * (0.25 * pow(sun, 8.0) + 2.0 * pow(sun, 600.0));
    return col;
}

vec3 shade(vec3 p, vec3 rd, float t)
{
    vec3  n = terrain_normal(p.xz, t);
    float h = p.y / HEIGHT_SCALE;

    // grass in the valleys, rock on steep slopes, snow on high, flat-ish ground
    vec3 grass = vec3(0.10, 0.16, 0.05);
    vec3 rock  = vec3(0.22, 0.19, 0.16);
    vec3 snow  = vec3(0.85, 0.88, 0.92);

    vec3 mat = mix(rock, grass, smoothstep(0.75, 0.9, n.y));
    mat = mix(mat, rock, smoothstep(0.45, 0.6, h));
    mat = mix(mat, snow, smoothstep(0.58, 0.66, h) * smoothstep(0.6, 0.8, n.y));

    float diffuse = max(dot(n, SUN_DIR), 0.0);
    float shadow  = (diffuse > 0.0) ? soft_shadow(p + 0.05 * n) : 0.0;
    float sky_amb = 0.5 + 0.5 * n.y;                                     // more sky above
    float bounce  = max(dot(n, normalize(-SUN_DIR * vec3(1, 0, 1))), 0.0);   // light off the ground

    vec3 light = SUN_COL * diffuse * shadow
               + vec3(0.35, 0.45, 0.60) * sky_amb * 0.6
               + vec3(0.25, 0.20, 0.15) * bounce * 0.2;

    vec3 col = mat * light;

    // distance fog, with a little sun colour when looking towards the sun
    float fog     = 1.0 - exp(-0.018 * t);
    vec3  fog_col = FOG_COL + vec3(0.25, 0.18, 0.05) * pow(max(dot(rd, SUN_DIR), 0.0), 6.0);
    return mix(col, fog_col, fog);
}

void mainImage(out vec4 fragColor, in vec2 fragCoord)
{
    // Camera flies across the terrain at a cruising height, climbing over anything
    // higher just ahead of it
    vec2  heading = normalize(vec2(0.6, 1.0));
    vec2  travel  = 2.5 * iTime * heading;
    float ground  = 0.0;
    for(int i = 0; i <= 4; ++i)
        ground = max(ground, terrain(travel + 2.0 * float(i) * heading));
    vec3 ro = vec3(travel.x, max(ground + 1.5, 0.55 * HEIGHT_SCALE), travel.y);

    // look along the direction of travel, or where the mouse was dragged to
    float yaw   = atan(heading.x, heading.y);
    float pitch = -0.2;
    if(iMouse.z > 0.0 || iMouse.x > 0.0)
    {
        vec2 m = iMouse.xy / iResolution.xy - 0.5;
        yaw   += 3.0 * m.x;
        pitch += 1.5 * m.y;
    }
    vec3 forward = vec3(sin(yaw) * cos(pitch), sin(pitch), cos(yaw) * cos(pitch));
    vec3 right   = normalize(cross(vec3(0.0, 1.0, 0.0), forward));
    vec3 up      = cross(forward, right);

    vec2 uv = (2.0 * fragCoord - iResolution.xy) / iResolution.y;
    vec3 rd = normalize(uv.x * right + uv.y * up + 1.6 * forward);

    float t   = march(ro, rd);
    vec3  col = (t > 0.0) ? shade(ro + t * rd, rd, t) : sky(rd);

    col = 1.0 - exp(-1.3 * col);     // tonemap
    col = pow(col, vec3(1.0 / 2.2)); // gamma

#if SHOW_HEIGHTMAP
    // the heightmap itself, one tile, in the corner
    float inset = 0.28 * iResolution.y;
    if(fragCoord.x < inset && fragCoord.y < inset)
        col = vec3(texture(iChannel0, fragCoord / inset).r);
#endif

    fragColor = vec4(col, 1.0);
}
