// Fragment shader for spiral.vert, written WebGL 1 style: gl_FragColor and v_color
// (declared by the wrapper, as the vertex side's is). gl_PointCoord runs 0 to 1
// across each point, so this cuts the square points into soft discs.
// The pass blends premultiplied alpha, so colour and alpha are scaled together.

void main()
{
    float d = length(gl_PointCoord - 0.5);
    float a = smoothstep(0.5, 0.3, d);
    if(a <= 0.0)
        discard;
    gl_FragColor = v_color * a;
}
