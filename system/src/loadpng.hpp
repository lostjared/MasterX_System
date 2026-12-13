#ifndef __LOADPNG_H__
#define __LOADPNG_H__
#include "sdl_compat.hpp"
namespace mx {
SDL_Surface *LoadPNG(const char *file);
}
#endif