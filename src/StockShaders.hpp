/*
 * STOCK SHADERS
 * Shaders built into stclone for the parts of a pass the user doesn't write
 *
 */

#ifndef __STOCK_SHADERS_HPP
#define __STOCK_SHADERS_HPP

// Names used for the stock shaders in messages
constexpr const char* STOCK_VERTEX_NAME   = "<stock full screen triangle>";
constexpr const char* STOCK_FRAGMENT_NAME = "<stock v_color fragment>";

const char* stock_vertex_source(void);
const char* stock_fragment_source(void);

#endif /*__STOCK_SHADERS_HPP*/
