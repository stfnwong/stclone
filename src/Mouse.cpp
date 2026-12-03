/*
 * MOUSE
 * Mouse state for the i_mouse (native) and iMouse (Shadertoy) uniforms
 *
 */

#include <cmath>

#include "Mouse.hpp"


/*
 * mouse_button_down()
 * Left button pressed
 */
void mouse_button_down(Mouse& m, float x, float y, int height)
{
    m.native[0] = x;
    m.native[1] = y;
    m.native[2] = x;
    m.native[3] = y;

    float st_y = (float) height - y;
    m.shadertoy[0] = x;
    m.shadertoy[1] = st_y;
    m.shadertoy[2] = x;         // positive: held
    m.shadertoy[3] = st_y;      // positive: clicked this frame

    m.down = true;
}

/*
 * mouse_button_up()
 * Left button released
 */
void mouse_button_up(Mouse& m)
{
    m.native[2] = 0.0f;
    m.native[3] = 0.0f;

    // keep the click position, the sign says the button is no longer held. w is
    // left to mouse_end_frame(), so a click released within one frame is still seen.
    m.shadertoy[2] = -std::fabs(m.shadertoy[2]);

    m.down = false;
}

/*
 * mouse_motion()
 */
void mouse_motion(Mouse& m, float x, float y, int height)
{
    m.native[0] = x;
    m.native[1] = y;

    if(m.down)
    {
        m.shadertoy[0] = x;
        m.shadertoy[1] = (float) height - y;
    }
}

/*
 * mouse_end_frame()
 * Call after each rendered frame, so iMouse.w is only positive on the frame of the click
 */
void mouse_end_frame(Mouse& m)
{
    m.shadertoy[3] = -std::fabs(m.shadertoy[3]);
}
