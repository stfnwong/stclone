// Buffer B: particles orbiting the centre.
// Run with: ./stclone examples/vertex/trails/image.frag
//
// count and blend are overridden by the @bufferB line in image.frag.
//
// @mode  = points
// @count = 1000
// @depth = false
// @clear = 0 0 0 0

float hash(float n) { return fract(sin(n * 78.233) * 43758.5453); }

void main()
{
    float i = vertex_id;

    // each particle orbits the centre at its own radius and speed, wobbling in and out
    float r     = 0.15 + 0.7 * hash(i);
    float speed = (0.2 + 0.3 * hash(i + 1.7)) / (0.3 + r);      // inner orbits faster
    float a     = speed * time + 6.2831853 * hash(i + 3.1);
    r += 0.08 * sin(3.0 * a + time + 6.2831853 * hash(i + 5.3));

    vec2 p = r * vec2(cos(a), sin(a));
    p.x *= resolution.y / resolution.x;

    gl_Position  = vec4(p, 0.0, 1.0);
    gl_PointSize = 2.0;

    float h = hash(i + 9.9);
    v_color = vec4(0.08 * mix(vec3(0.2, 0.6, 1.0), vec3(1.0, 0.3, 0.6), h), 0.0);   // additive: alpha unused
}
