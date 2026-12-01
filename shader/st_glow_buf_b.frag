// Shadertoy style Buffer B: blurs this frame's Buffer A (iChannel0) into a glow.
// Run with:
//   ./stclone -a shader/st_trail_buf_a.frag -b shader/st_glow_buf_b.frag shader/st_glow_image.frag

void mainImage( out vec4 fragColor, in vec2 fragCoord )
{
    vec3 sum = vec3(0.0);
    float total = 0.0;

    for(int y = -4; y <= 4; ++y)
    for(int x = -4; x <= 4; ++x)
    {
        vec2 o = 3.0 * vec2(x, y);
        float w = exp(-dot(o, o) / 128.0);
        sum   += w * texture(iChannel0, (fragCoord + o) / iChannelResolution[0].xy).rgb;
        total += w;
    }

    fragColor = vec4(sum / total, 1.0);
}
