// Shadertoy style Image pass: displays Buffer A (iChannel0)

void mainImage( out vec4 fragColor, in vec2 fragCoord )
{
    vec3 col = texture(iChannel0, fragCoord / iChannelResolution[0].xy).rgb;
    fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
