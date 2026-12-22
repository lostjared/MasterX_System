/**
 * @file mx_chrome.hpp
 * @brief Declares mx chrome functionality for the MasterX project.
 */
#pragma once

#include "window.hpp"
#include <algorithm>
#include <cstdint>

namespace mx {

inline constexpr int kDefaultMenuBarHeight = 30;

/** @brief Returns the configured height of the menu bar. */
inline int menuBarHeight(const mxApp &app) {
  const int scaled = (kDefaultMenuBarHeight * app.fontScalePercent + 50) / 100;
  return app.font ? std::max(scaled, mx::fontHeight(app.font) + 8) : scaled;
}
inline constexpr int kMinimumMenuWidth = 220;
inline constexpr int kTaskbarHeight = 50;

// Preserve glyph proportions when a control has less room than its caption.
/** @brief Fits text for this component. */
inline SDL_Rect fitText(const SDL_Texture &text, const SDL_Rect &area, bool centered = false) {
  if (area.w <= 0 || area.h <= 0 || text.w <= 0 || text.h <= 0)
    return {};
  int width = text.w;
  int height = text.h;
  if (width > area.w || height > area.h) {
    if (static_cast<std::int64_t>(area.w) * height <= static_cast<std::int64_t>(area.h) * width) {
      height = std::max(1, static_cast<int>(static_cast<std::int64_t>(height) * area.w / width));
      width = area.w;
    } else {
      width = std::max(1, static_cast<int>(static_cast<std::int64_t>(width) * area.h / height));
      height = area.h;
    }
  }
  return {area.x + (centered ? (area.w - width) / 2 : 0),
          area.y + (area.h - height) / 2, width, height};
}

/** @brief Renders bevel. */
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

/** @brief Renders bevel frame. */
inline void drawBevelFrame(SDL_Renderer *renderer, const SDL_Rect &rect, bool recessed = false) {
  const SDL_Color white{255, 255, 255, 255}, light{228, 228, 228, 255};
  const SDL_Color gray{120, 120, 120, 255}, dark{92, 92, 92, 255};
  const SDL_Rect inner{rect.x + 1, rect.y + 1, rect.w - 2, rect.h - 2};
  drawBevel(renderer, rect, recessed ? dark : white, recessed ? white : dark);
  drawBevel(renderer, inner, recessed ? gray : light, recessed ? light : gray);
}

} // namespace mx
