/*
 * MOUSE
 * Mouse state for the i_mouse (native) and iMouse (Shadertoy) uniforms
 *
 */

#ifndef __MOUSE_HPP
#define __MOUSE_HPP


/*
 * Mouse
 *
 * native is i_mouse, in SDL window coordinates (y down). xy follows the cursor,
 * zw is the click position while the left button is held and 0 otherwise.
 *
 * shadertoy is iMouse, with Shadertoy's rules (y up):
 *   xy      : cursor position, only updated while the left button is held
 *   abs(zw) : position of the last click
 *   z > 0   : button is held, negative once released
 *   w > 0   : only on the frame of the click, negative afterwards
 */
struct Mouse
{
    float native[4]    = {0.0f, 0.0f, 0.0f, 0.0f};
    float shadertoy[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    bool  down         = false;
};

// x, y are SDL window coordinates, height is the window height (to flip y)
void mouse_button_down(Mouse& m, float x, float y, int height);
void mouse_button_up(Mouse& m);
void mouse_motion(Mouse& m, float x, float y, int height);
void mouse_end_frame(Mouse& m);

#endif /*__MOUSE_HPP*/
