/**
 * @file matrix.hpp
 * @brief Declares matrix functionality for the MasterX project.
 */
#ifndef __MATRIX_H__
#define __MATRIX_H__

#include "mx_window.hpp"
#include "window.hpp"

namespace mx {
/** @brief Creates matrix rain texture. */
void createMatrixRainTexture(SDL_Renderer *renderer, SDL_Texture *tex,
                             TTF_Font *font, int screen_width,
                             int screen_height);
/** @brief Releases matrix effect resources. */
void releaseMatrix();
} // namespace mx

#endif