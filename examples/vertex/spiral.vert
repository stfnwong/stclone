// A spiral galaxy of points, written with vertexshaderart.com's names: vertexId,
// vertexCount, time and resolution. Each vertex works out where it goes from its id.
// Run with: ./stclone examples/vertex/spiral.vert
//
// It's flat, so no depth test: with every point at z = 0 the test would let only
// the first point drawn at each pixel through.
//
// @mode     = points
// @count    = 30000
// @depth    = false
// @clear    = 0.01 0.01 0.03
// @fragment = round_points.frag

#define ARMS 5.0

vec3 hsv2rgb(vec3 c)
{
    vec3 p = abs(fract(c.xxx + vec3(0.0, 2.0, 1.0) / 3.0) * 6.0 - 3.0);
    return c.z * mix(vec3(1.0), clamp(p - 1.0, 0.0, 1.0), c.y);
}

void main()
{
    float t   = vertexId / vertexCount;         // 0 at the centre to 1 at the edge
    float arm = mod(vertexId, ARMS);

    // wind each arm round, inner parts faster, and scatter the points a little
    float r = sqrt(t);
    float a = 9.0 * r + arm / ARMS * 6.2831853 + time * 0.4 / (0.3 + r);
    a += 0.35 * (fract(sin(vertexId * 12.9898) * 43758.5453) - 0.5);

    vec2 p = 0.9 * r * vec2(cos(a), sin(a));
    p.x *= resolution.y / resolution.x;         // keep it round in a wide window

    gl_Position  = vec4(p, 0.0, 1.0);
    gl_PointSize = mix(5.0, 2.0, t);

    vec3 col = hsv2rgb(vec3(fract(arm / ARMS + 0.3 * t + 0.05 * time), 0.6, 1.0));
    v_color  = vec4(col * mix(1.0, 0.35, t), 1.0);
}
