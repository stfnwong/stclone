// Shows an image channel. Should look like tex/orient.png in an image viewer:
// red top left, green top right, blue bottom left, white bottom right.
// Run with: ./stclone shader/st_image.frag
//
// @iChannel0 = tex/orient.png

void mainImage( out vec4 fragColor, in vec2 fragCoord )
{
    vec2 uv = fragCoord / iResolution.xy;
    fragColor = vec4(texture(iChannel0, uv).rgb, 1.0);
}
