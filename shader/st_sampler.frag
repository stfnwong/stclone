// Per-channel sampler options. Three strips showing tex/pixels8.png (grey checkerboard,
// red pixel top left, green top right, blue bottom left), each with uv from -0.25 to
// 1.25 so the wrap mode shows outside the outlined image:
//   left   : nearest, repeat       sharp pixels, image tiles outside the outline
//   middle : linear,  clamp        blurred pixels, edge pixels smeared outwards
//   right  : nearest, clamp, no vflip   sharp, upside down (red bottom left)
// Run with: ./stclone shader/st_sampler.frag
//
// @iChannel0 = tex/pixels8.png filter=nearest wrap=repeat
// @iChannel1 = tex/pixels8.png filter=linear wrap=clamp
// @iChannel2 = tex/pixels8.png filter=nearest wrap=clamp vflip=false

void mainImage( out vec4 fragColor, in vec2 fragCoord )
{
    float strip_w = iResolution.x / 3.0;
    int   strip   = int(fragCoord.x / strip_w);
    vec2  local   = vec2(mod(fragCoord.x, strip_w) / strip_w, fragCoord.y / iResolution.y);
    vec2  uv      = local * 1.5 - 0.25;

    vec3 col;
    if(strip == 0)
        col = texture(iChannel0, uv).rgb;
    else if(strip == 1)
        col = texture(iChannel1, uv).rgb;
    else
        col = texture(iChannel2, uv).rgb;

    // outline the [0, 1] square
    vec2 px = 1.5 / vec2(strip_w, iResolution.y);
    vec2 d  = min(abs(uv), abs(uv - 1.0));
    if((d.x < 2.0 * px.x && uv.y > 0.0 && uv.y < 1.0) || (d.y < 2.0 * px.y && uv.x > 0.0 && uv.x < 1.0))
        col = vec3(1.0, 1.0, 0.0);

    // strip separators
    if(mod(fragCoord.x, strip_w) < 2.0)
        col = vec3(0.0);

    fragColor = vec4(col, 1.0);
}
