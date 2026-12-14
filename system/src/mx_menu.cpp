#include "mx_menu.hpp"
#include "mx_chrome.hpp"
#include "mx_window.hpp"

namespace mx {

Menu_Header create_header(const std::string &text) {
  Menu_Header header;
  header.enabled = true;
  header.text = text;
  return header;
}
Menu_Item<menuCallback> create_menu_item(const std::string &text,
                                         menuCallback callback) {
  Menu_Item<menuCallback> item;
  item.callback = callback;
  item.text = text;
  item.enabled = true;
  item.icon = -1;
  return item;
}

Menu_Header::Menu_Header() { visible = false; }

Menu_Header::~Menu_Header() {}

void Menu::setWindowPos(int w, int h) {}

Menu::Menu(mxApp &app, Window *w) : win{w} {
  if (!win)
    return;

  Menu_Header header;
  header.enabled = true;
  header.text = "Window";
  header.window_menu = true;
  Menu_ID id = addHeader(header);
  Menu_Item<menuCallback> item_;
  item_.item_rect = {0};
  item_.callback = [](mxApp &app, Window *win, SDL_Event &e) -> bool {
    win->show(false);
    return true;
  };
  item_.text = "Quit";
  addItem(id, addIcon(loadTexture(app, "images/xicon.png")), item_);
  hide();
}
int Menu::addIcon(SDL_Texture *tex) {
  icons.push_back(tex);
  return icons.size() - 1;
}

void Menu::hide() {
  menu_active = false;
  for (auto &i : menu) {
    i.visible = false;
    for (auto &mi : i.items) {
      mi.underline = false;
    }
  }
}

void Menu::draw(mxApp &app) {
  TTF_SetFontStyle(app.font, TTF_STYLE_BOLD);
  SDL_Rect rc = {0, 0, app.width, kMenuBarHeight};
  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_BLEND);
  SDL_SetRenderDrawColor(app.ren, 200, 200, 200, 200);
  SDL_RenderFillRect(app.ren, &rc);
  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_NONE);
  SDL_Rect rci = {10, 5, 20, 20};
  SDL_RenderCopy(app.ren, win && win->icon ? win->icon : app.icon, nullptr,
                 &rci);
  int padding = 25;
  int x = 15 + padding;
  for (auto &header : menu) {
    // Hovered (or open) headers render in blue+underlined,
    // matching the dropdown item hover style. Open headers stay
    // highlighted while their menu is shown.
    bool hovered = header.underline || header.visible;
    if (hovered) {
      TTF_SetFontStyle(app.font, TTF_STYLE_UNDERLINE | TTF_STYLE_BOLD);
    } else {
      TTF_SetFontStyle(app.font, TTF_STYLE_BOLD);
    }
    SDL_Color hcol =
        hovered ? SDL_Color{0, 0, 255, 255} : SDL_Color{0, 0, 0, 255};
    SDL_Surface *headerSurface = mx::blendedText(
        app.font, header.window_menu && win ? win->title.c_str() : header.text.c_str(),
        hcol);
    SDL_Texture *headerTexture =
        SDL_CreateTextureFromSurface(app.ren, headerSurface);
    SDL_QueryTexture(headerTexture, NULL, NULL, &header.header_rect.w,
                     &header.header_rect.h);
    header.header_rect.x = x;
    header.header_rect.y = (rc.h - header.header_rect.h) / 2;
    if (header.is_messagebox == false) {
      SDL_RenderCopy(app.ren, headerTexture, NULL, &header.header_rect);
      header.text_rect = header.header_rect;
    }
    TTF_SetFontStyle(app.font, TTF_STYLE_BOLD);
    SDL_FreeSurface(headerSurface);
    SDL_DestroyTexture(headerTexture);
    header.header_rect.x -= 5;
    x += header.header_rect.w + padding;

    if (header.visible) {
      constexpr int rowHeight = 30;
      const int panelWidth = std::min(175, app.width);
      const SDL_Rect panel{std::clamp(header.header_rect.x, 0, app.width - panelWidth), rc.h,
                           panelWidth, 2 + static_cast<int>(header.items.size()) * rowHeight};
      SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_BLEND);
      SDL_SetRenderDrawColor(app.ren, 200, 200, 200, 220);
      SDL_RenderFillRect(app.ren, &panel);
      drawBevel(app.ren, panel, {255, 255, 255, 255}, {120, 120, 120, 255});
      SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_NONE);
      int itemY = panel.y + 1;
      for (auto &item : header.items) {
        item.item_rect = {panel.x + 1, itemY, std::max(0, panel.w - 2), rowHeight};
        SDL_Color col;
        if (item.underline) {
          TTF_SetFontStyle(app.font, TTF_STYLE_UNDERLINE | TTF_STYLE_BOLD);
          cursor_shown = true;
          col = {0, 0, 255, 255};
        } else {
          col = {0, 0, 0, 255};
          TTF_SetFontStyle(app.font, TTF_STYLE_BOLD);
        }

        SDL_Surface *itemSurface =
            mx::blendedText(app.font, item.text.c_str(), col);
        SDL_Texture *itemTexture =
            SDL_CreateTextureFromSurface(app.ren, itemSurface);
        if (itemSurface && itemTexture && panel.w > 35) {
          const int width = std::min(itemSurface->w, panel.w - 35);
          const int height = std::min(itemSurface->h, rowHeight - 2);
          const SDL_Rect source{0, 0, width, height};
          const SDL_Rect text{panel.x + 30, itemY + (rowHeight - height) / 2, width, height};
          SDL_RenderCopy(app.ren, itemTexture, &source, &text);
        }
        TTF_SetFontStyle(app.font, TTF_STYLE_BOLD);
        SDL_FreeSurface(itemSurface);
        SDL_DestroyTexture(itemTexture);
        if (item.icon != -1 && panel.w >= 30) {
          const SDL_Rect ico_rect{panel.x + 5, itemY + (rowHeight - 20) / 2, 20, 20};
          SDL_RenderCopy(app.ren, icons[item.icon], nullptr, &ico_rect);
        }

        itemY += rowHeight;
      }
    }
  }
  TTF_SetFontStyle(app.font, TTF_STYLE_NORMAL);
}

bool Menu::event(mxApp &app, SDL_Event &e) {
  // Lazily-created hand cursor used for hovering over menu headers
  // and visible drop-down items so the OS cursor reflects clickability.
  static SDL_Cursor *menu_hand_cursor = nullptr;
  if (e.type == SDL_MOUSEMOTION && menu_hand_cursor == nullptr) {
    menu_hand_cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
  }

  if (menu_active) {
    if (e.type == SDL_MOUSEMOTION) {
      SDL_Point p = {static_cast<int>(e.motion.x), static_cast<int>(e.motion.y)};
      bool over_menu = false;
      for (auto &header : menu) {
        if (SDL_PointInRect(&p, &header.text_rect)) {
          for (auto &h : menu) {
            h.visible = false;
          }
          header.visible = true;
          over_menu = true;
        }
        if (header.visible) {
          for (auto &item : header.items) {
            if (SDL_PointInRect(&p, &item.item_rect)) {
              over_menu = true;
              break;
            }
          }
        }
      }
      if (over_menu) {
        if (menu_hand_cursor)
          SDL_SetCursor(menu_hand_cursor);
        cursor_shown = true;
        cursor_handled = true;
        return true;
      }
    }

    if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
      SDL_Point p = {static_cast<int>(e.button.x), static_cast<int>(e.button.y)};
      bool clicked_outside = true;
      for (auto &header : menu) {
        if (header.visible && header.is_messagebox == false) {
          for (auto &item : header.items) {
            if (SDL_PointInRect(&p, &item.item_rect)) {
              if (item.callback) {
                if (item.callback(app, win, e)) {
                  menu_active = false;
                  hide();
                  return true;
                }
              }
            }
          }
        }
        if (SDL_PointInRect(&p, &header.text_rect)) {
          clicked_outside = false;
        }
      }
      if (clicked_outside) {
        menu_active = false;
        hide();
      }
    }
  }

  if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
    SDL_Point p = {static_cast<int>(e.button.x), static_cast<int>(e.button.y)};
    for (auto &header : menu) {
      if (SDL_PointInRect(&p, &header.text_rect)) {
        menu_active = true;
        for (auto &h : menu) {
          h.visible = false;
        }
        header.visible = true;
        return true;
      }
    }
  }

  if (e.type == SDL_MOUSEMOTION) {
    SDL_Point p = {static_cast<int>(e.motion.x), static_cast<int>(e.motion.y)};
    bool over_header_or_item = false;
    for (auto &header : menu) {
      bool over_header = SDL_PointInRect(&p, &header.text_rect);
      header.underline = over_header;
      if (over_header)
        over_header_or_item = true;
      if (header.visible) {
        for (auto &item : header.items) {
          if (SDL_PointInRect(&p, &item.item_rect)) {
            item.underline = true;
            over_header_or_item = true;
          } else {
            item.underline = false;
          }
        }
      }
    }
    if (over_header_or_item) {
      if (menu_hand_cursor)
        SDL_SetCursor(menu_hand_cursor);
      cursor_shown = true;
      cursor_handled = true;
    }
  }
  return false;
}

Menu_ID Menu::addHeader(const Menu_Header &h) {
  menu.push_back(h);
  return menu.size() - 1;
}

Menu_ID Menu::addItem(int header, int id, const Menu_Item<menuCallback> &i) {
  menu[header].items.push_back(i);
  menu[header].items.back().icon = id;
  return menu[header].items.size() - 1;
}

} // namespace mx
