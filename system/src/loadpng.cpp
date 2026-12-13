#include "loadpng.hpp"
#include "sdl_compat.hpp"
#include <cstdio>
#include <cstdlib>
#include <png.h>

namespace mx {
SDL_Surface *LoadPNG(const char *file) {
  auto *input = openFile(file, "rb");
  if (!input) {
    printf("Failed to open file: %s\n", file);
    return nullptr;
  }
  png_structp png =
      png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
  if (!png) {
    closeFile(input);
    return nullptr;
  }

  png_infop info = png_create_info_struct(png);
  if (!info) {
    png_destroy_read_struct(&png, nullptr, nullptr);
    closeFile(input);
    return nullptr;
  }

  if (setjmp(png_jmpbuf(png))) {
    png_destroy_read_struct(&png, &info, nullptr);
    closeFile(input);
    return nullptr;
  }

  png_set_read_fn(png, input, [](png_structp reader, png_bytep buffer,
                                 png_size_t size) {
    auto *stream = static_cast<IOStream *>(png_get_io_ptr(reader));
    if (readFile(stream, buffer, size) != size)
      png_error(reader, "Could not read PNG data");
  });
  png_read_info(png, info);

  int width = png_get_image_width(png, info);
  int height = png_get_image_height(png, info);
  png_byte color_type = png_get_color_type(png, info);
  png_byte bit_depth = png_get_bit_depth(png, info);

  if (bit_depth == 16) {
    png_set_strip_16(png);
  }

  if (color_type == PNG_COLOR_TYPE_PALETTE) {
    png_set_palette_to_rgb(png);
  }

  if (png_get_valid(png, info, PNG_INFO_tRNS)) {
    png_set_tRNS_to_alpha(png);
  }

  if (color_type == PNG_COLOR_TYPE_GRAY ||
      color_type == PNG_COLOR_TYPE_GRAY_ALPHA) {
    png_set_gray_to_rgb(png);
  }

  if (color_type == PNG_COLOR_TYPE_RGB) {
    png_set_add_alpha(png, 0xFF, PNG_FILLER_AFTER);
  }

  png_read_update_info(png, info);

#ifdef MASTERX_SDL3
  SDL_Surface *surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
#else
  SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_RGBA32);
#endif

  if (!surface) {
    png_destroy_read_struct(&png, &info, nullptr);
    closeFile(input);
    return nullptr;
  }

  png_bytep *row_pointers = (png_bytep *)malloc(sizeof(png_bytep) * height);
  if (row_pointers == NULL) {
    fprintf(stderr, "Error memory allocation error.\n");
    return NULL;
  }
  Uint8 *pixels = (Uint8 *)surface->pixels;

  for (int y = 0; y < height; ++y) {
    row_pointers[y] = pixels + y * surface->pitch;
  }

  png_read_image(png, row_pointers);
  png_read_end(png, nullptr);

  free(row_pointers);
  png_destroy_read_struct(&png, &info, nullptr);
  closeFile(input);
  return surface;
}
} // namespace mx
