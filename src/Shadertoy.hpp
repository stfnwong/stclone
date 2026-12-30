/*
 * SHADERTOY
 * Wraps Shadertoy style fragment shaders (no #version, just mainImage()) so they
 * compile against the stclone uniforms
 *
 */

#ifndef __SHADERTOY_HPP
#define __SHADERTOY_HPP

#include <string>


bool has_version_directive(const std::string& source);
bool is_shadertoy_source(const std::string& source);
std::string wrap_shadertoy_source(const std::string& source, const std::string& common_source = "");

#endif /*__SHADERTOY_HPP*/
