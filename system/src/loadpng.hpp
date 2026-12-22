/**
 * @file loadpng.hpp
 * @brief Declares loadpng functionality for the MasterX project.
 */
#ifndef __LOADPNG_H__
#define __LOADPNG_H__
#include "sdl_compat.hpp"
namespace mx {
/** @brief Loads a PNG image as an SDL surface or texture. */
SDL_Surface *LoadPNG(const char *file);
}
#endif