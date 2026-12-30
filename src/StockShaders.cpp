/*
 * STOCK SHADERS
 * Shaders built into stclone, for the parts of a pass the user doesn't write
 *
 */

#include "StockShaders.hpp"


// One triangle that covers the whole target, made from gl_VertexID with no vertex
// buffer: vertices (-1, -1), (3, -1) and (-1, 3). The parts outside [-1, 1] are
// clipped away to leave the screen with no diagonal seam (as would happen with 
// two triangles). Draw with count 3.
//
// `position_out` is the clip space position (-1 to 1 across the target) which native
// fragment shaders written for the old full screen quad read.
static const char* stock_vertex = R"(#version 330 core

out vec2 position_out;

void main(void)
{
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
    gl_Position  = vec4(p, 0.0, 1.0);
    position_out = p;
}
)";


// Default fragment shader for a vertex pass. This just passes the color that the 
// vertex shader gave directly through to the fragment stage.
static const char* stock_fragment = R"(#version 330 core

in vec4 v_color;
out vec4 frag_color;

void main(void)
{
    frag_color = v_color;
}
)";


/*
 * stock_vertex_source()
 */
const char* stock_vertex_source(void)
{
    return stock_vertex;
}

/*
 * stock_fragment_source()
 */
const char* stock_fragment_source(void)
{
    return stock_fragment;
}
