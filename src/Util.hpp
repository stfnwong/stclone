/*
 * UTIL
 */


#ifndef __UTIL_HPP
#define __UTIL_HPP

#include <string>
#include <GL/glew.h>
#include <SDL2/SDL.h>

#include "Pass.hpp"

// start with a tiny demo
constexpr int DISP_W = 800;
constexpr int DISP_H = 600;


/*
 * Command line args
 */
struct Args
{
    std::string vert_shader_fname;          // if empty we use the basic full screen triangle
    std::string frag_shader_fname;
    std::string buf_fname[NUM_BUFFERS];     // Buffer A-D, empty means not used
    int buf_width[NUM_BUFFERS]  = {0, 0, 0, 0};    // 0 means the window size
    int buf_height[NUM_BUFFERS] = {0, 0, 0, 0};
    PassOptions buf_options[NUM_BUFFERS];   // from @buffer lines, override the buffer file's
    std::string common_fname;               // Shadertoy Common tab, empty means none
    int width;
    int height;
    bool verbose;

    Args() : 
        vert_shader_fname(""),
        frag_shader_fname("shader/default.frag"),
        width(DISP_W),
        height(DISP_H),
        verbose(false) 
    {} 
};



SDL_Window* create_window(const char* window_title, int width, int height);
void destroy_window(SDL_Window* window);

#endif /*__UTIL_HPP*/
