/*
 * IMAGE
 * A texture loaded from an image file, for use as a channel input
 *
 */

#ifndef __IMAGE_HPP
#define __IMAGE_HPP

#include <string>
#include <GL/glew.h>


/*
 * ImageTexture
 */
struct ImageTexture
{
    GLuint tex = 0;
    int width  = 0;
    int height = 0;
};

bool load_image_texture(ImageTexture& img, const std::string& fname, bool vflip = true);
void destroy_image_texture(ImageTexture& img);

#endif /*__IMAGE_HPP*/
