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

  // Keep allocations reachable if libpng reports a truncated image.
  SDL_Surface *volatile surface = nullptr;
  png_bytep *volatile row_pointers = nullptr;
  if (setjmp(png_jmpbuf(png))) {
    free(row_pointers);
    if (surface)
      SDL_FreeSurface(surface);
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

  const bool hasTransparency = png_get_valid(png, info, PNG_INFO_tRNS) != 0;
  if (hasTransparency) {
    png_set_tRNS_to_alpha(png);
  }

  if (color_type == PNG_COLOR_TYPE_GRAY ||
      color_type == PNG_COLOR_TYPE_GRAY_ALPHA) {
    if (bit_depth < 8)
      png_set_expand_gray_1_2_4_to_8(png);
    png_set_gray_to_rgb(png);
  }

  if (!(color_type & PNG_COLOR_MASK_ALPHA) && !hasTransparency) {
    png_set_add_alpha(png, 0xFF, PNG_FILLER_AFTER);
  }

  png_read_update_info(png, info);

#ifdef MASTERX_SDL3
  surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
#else
  surface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_RGBA32);
#endif

  if (!surface) {
    png_destroy_read_struct(&png, &info, nullptr);
    closeFile(input);
    return nullptr;
  }

  row_pointers = static_cast<png_bytep *>(malloc(sizeof(png_bytep) * height));
  if (!row_pointers)
    png_error(png, "Could not allocate PNG row pointers");
  Uint8 *pixels = (Uint8 *)surface->pixels;

  for (int y = 0; y < height; ++y) {
    row_pointers[y] = pixels + static_cast<size_t>(y) * surface->pitch;
  }

  png_read_image(png, row_pointers);
  png_read_end(png, nullptr);

  free(row_pointers);
  png_destroy_read_struct(&png, &info, nullptr);
  closeFile(input);
  return surface;
}
} // namespace mx
