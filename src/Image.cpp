/*
 * IMAGE
 * A texture loaded from an image file, for use as a channel input
 *
 */

#include <iostream>

#include "external/stb_image.h"
#include "Image.hpp"


/*
 * load_image_texture()
 * Loads any format stb_image supports (PNG, JPG, BMP, TGA, ...) as RGBA8, with
 * mipmaps. With vflip (Shadertoy's default) the bottom row of the image is at v = 0.
 * The filter and wrap set here are Shadertoy's defaults, but a channel's sampler
 * object overrides them.
 */
bool load_image_texture(ImageTexture& img, const std::string& fname, bool vflip)
{
    int width, height, num_channels;

    stbi_set_flip_vertically_on_load(vflip ? 1 : 0);
    unsigned char* data = stbi_load(fname.c_str(), &width, &height, &num_channels, 4);
    if(!data)
    {
        std::cerr << "[" << __func__ << "] failed to load image [" << fname << "]: "
            << stbi_failure_reason() << std::endl;
        return false;
    }

    destroy_image_texture(img);
    img.width = width;
    img.height = height;

    glGenTextures(1, &img.tex);
    glBindTexture(GL_TEXTURE_2D, img.tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glBindTexture(GL_TEXTURE_2D, 0);

    stbi_image_free(data);

    return true;
}

/*
 * destroy_image_texture()
 * Safe to call on an image that was never loaded.
 */
void destroy_image_texture(ImageTexture& img)
{
    if(img.tex)
        glDeleteTextures(1, &img.tex);

    img = ImageTexture();
}
