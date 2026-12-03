// Shows each part of iMouse, to check it behaves like Shadertoy's:
//   white dot    : iMouse.xy, only moves while dragging
//   ring         : abs(iMouse.zw), the last click position
//   ring colour  : green while the button is held (z > 0), red after release
//   full flash   : one frame on each click (w > 0)
// Run with: ./stclone shader/st_mouse.frag

void mainImage( out vec4 fragColor, in vec2 fragCoord )
{
    vec3 col = vec3(0.1);

    // a frame-long flash on click
    if(iMouse.w > 0.0)
        col = vec3(0.5);

    float ring = abs(length(fragCoord - abs(iMouse.zw)) - 15.0);
    vec3 ring_col = (iMouse.z > 0.0) ? vec3(0.2, 1.0, 0.2) : vec3(1.0, 0.2, 0.2);
    col = mix(col, ring_col, smoothstep(2.0, 0.5, ring));

    float dot_d = length(fragCoord - iMouse.xy);
    col = mix(col, vec3(1.0), smoothstep(6.0, 4.0, dot_d));

    fragColor = vec4(col, 1.0);
}
