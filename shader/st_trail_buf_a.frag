// Shadertoy style Buffer A: fades its previous frame (iChannel0) and paints at the mouse
// while the left button is held.
// Run with: ./stclone -a shader/st_trail_buf_a.frag shader/st_trail_image.frag

void mainImage( out vec4 fragColor, in vec2 fragCoord )
{
    vec2 uv   = fragCoord / iResolution.xy;
    vec3 prev = (iFrame == 0) ? vec3(0.0) : texture(iChannel0, uv).rgb;

    // iMouse.z > 0 while the left button is held
    float strength = (iMouse.z > 0.0) ? 2.0 : 0.0;
    float d = length(fragCoord - iMouse.xy);
    vec3 brush = strength * vec3(0.2, 0.5, 1.0) * smoothstep(20.0, 0.0, d);

    fragColor = vec4(prev * 0.98 + brush, 1.0);
}
