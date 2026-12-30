// A rippling grid in 3D, drawn as lines with the depth test on. Written with the
// snake_case names: vertex_id and vertex_count. Move the mouse to turn it.
// Run with: ./stclone examples/vertex/grid.vert
//
// In lines mode every two vertices make one segment. The grid has N rows of N - 1
// segments along x, and the same along z, so it needs 2 * 2 * N * (N - 1) vertices:
// 14160 for N = 60.
//
// @mode  = lines
// @count = 14160
// @clear = 0.02 0.02 0.04

#define N 60.0

void main()
{
    float seg     = floor(vertex_id / 2.0);
    float end     = mod(vertex_id, 2.0);        // 0 for the start of the segment, 1 for the end
    float per_dir = N * (N - 1.0);

    // vertices past the grid (a bigger count) go off screen
    if(seg >= 2.0 * per_dir)
    {
        gl_Position = vec4(0.0, 0.0, 2.0, 1.0);
        return;
    }

    float dir = floor(seg / per_dir);           // 0 along x, 1 along z
    float s   = mod(seg, per_dir);
    float row = floor(s / (N - 1.0));
    float col = mod(s, N - 1.0) + end;
    vec2  g   = (dir < 0.5) ? vec2(col, row) : vec2(row, col);
    vec2  xz  = g / (N - 1.0) * 2.0 - 1.0;

    float y = 0.22 * sin(4.0 * xz.x + time) * cos(3.0 * xz.y - 0.7 * time);
    vec3  p = vec3(xz.x, y, xz.y);

    // turn with time and the mouse, then tilt towards the camera
    float yaw   = 0.2 * time + 2.0 * mouse.x;
    float pitch = 0.55 + 0.4 * mouse.y;
    p.xz = mat2(cos(yaw), -sin(yaw), sin(yaw), cos(yaw)) * p.xz;
    p.yz = mat2(cos(pitch), -sin(pitch), sin(pitch), cos(pitch)) * p.yz;
    p.z += 2.6;

    // perspective, looking down +z, near 0.1, far 10
    float near = 0.1, far = 10.0, focal = 1.8;
    float aspect = resolution.x / resolution.y;
    gl_Position = vec4(p.x * focal / aspect, p.y * focal,
                       (p.z * (far + near) - 2.0 * far * near) / (far - near), p.z);

    vec3 low  = vec3(0.1, 0.4, 1.0);
    vec3 high = vec3(1.0, 0.55, 0.15);
    v_color = vec4(mix(low, high, y / 0.44 + 0.5) * (1.6 - 0.35 * p.z), 1.0);
}
