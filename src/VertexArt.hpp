/*
 * VERTEX ART
 * Wraps vertexshaderart.com style shaders (no #version, a main() that sets
 * gl_Position and v_color from vertexId) so they compile against the stclone uniforms
 *
 */

#ifndef __VERTEX_ART_HPP
#define __VERTEX_ART_HPP

#include <string>


bool        is_vertex_file(const std::string& fname);
std::string wrap_vertex_art_source(const std::string& source, const std::string& common_source = "");
std::string wrap_vertex_art_fragment(const std::string& source, const std::string& common_source = "");

#endif /*__VERTEX_ART_HPP*/
