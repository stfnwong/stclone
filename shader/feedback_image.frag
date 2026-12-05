/*
 * Image pass of a native (#version) multipass example. Displays Buffer A.
 * Run with: ./stclone shader/feedback_image.frag
 */
// @bufferA = feedback_buf_a.frag

#version 330 core

out vec4 out_color;

uniform vec2  i_resolution;
uniform sampler2D i_channel0;   // Buffer A

void main(void)
{
    // Buffer A can exceed 1.0 where the brush overlaps itself, so clamp for display
    out_color = vec4(clamp(texture(i_channel0, gl_FragCoord.xy / i_resolution).rgb, 0.0, 1.0), 1.0);
}
