#pragma once

#include "window.hpp"

namespace mx {

inline constexpr int kMenuBarHeight = 30;
inline constexpr int kMinimumMenuWidth = 220;
inline constexpr int kTaskbarHeight = 50;

inline void drawBevel(SDL_Renderer *renderer, const SDL_Rect &rect,
                      SDL_Color light, SDL_Color dark) {
  if (rect.w < 2 || rect.h < 2)
    return;

  const SDL_Rect top{rect.x, rect.y, rect.w - 1, 1};
  const SDL_Rect left{rect.x, rect.y + 1, 1, rect.h - 2};
  const SDL_Rect bottom{rect.x, rect.y + rect.h - 1, rect.w, 1};
  const SDL_Rect right{rect.x + rect.w - 1, rect.y, 1, rect.h - 1};

  SDL_SetRenderDrawColor(renderer, light.r, light.g, light.b, light.a);
  SDL_RenderFillRect(renderer, &top);
  if (left.h > 0)
    SDL_RenderFillRect(renderer, &left);
  SDL_SetRenderDrawColor(renderer, dark.r, dark.g, dark.b, dark.a);
  SDL_RenderFillRect(renderer, &bottom);
  SDL_RenderFillRect(renderer, &right);
}

} // namespace mx
