#include "mx_menu.hpp"
#include "mx_chrome.hpp"
#include "mx_window.hpp"
#include <algorithm>
#include <cmath>

namespace mx {
namespace {

constexpr int itemPadding = 8;
constexpr int iconSize = 20;
constexpr int iconGap = 6;
constexpr int arrowSpace = 18;
constexpr int popupGap = 6;
constexpr int minimumPopupRowHeight = 42;
constexpr SDL_Color hoverBackground{28, 79, 153, 255};
constexpr SDL_Color launchSelectionBackground{216, 230, 250, 255};
constexpr SDL_Color launchHoverInk{0, 58, 156, 255};

SDL_Color menuInk(bool enabled, bool hovered) {
  if (hovered)
    return {255, 255, 255, 255};
  return enabled ? SDL_Color{20, 20, 20, 255} : SDL_Color{120, 120, 120, 255};
}

void fill(mxApp &app, const SDL_Rect &rect, SDL_Color color) {
  SDL_SetRenderDrawColor(app.ren, color.r, color.g, color.b, color.a);
  SDL_RenderFillRect(app.ren, &rect);
}

void drawMenuText(mxApp &app, TTF_Font *font, const char *label, SDL_Color ink,
                  const SDL_Rect &area) {
  if (area.w <= 0 || area.h <= 0)
    return;
  const std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)>
      surface(mx::blendedText(font, label, ink), SDL_FreeSurface);
  if (!surface)
    return;
  const std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>
      texture(SDL_CreateTextureFromSurface(app.ren, surface.get()), SDL_DestroyTexture);
  if (!texture)
    return;
  const auto destination = fitText(*texture, area);
  SDL_RenderCopy(app.ren, texture.get(), nullptr, &destination);
}

void drawChevron(mxApp &app, int x, int y, int dx, int dy, SDL_Color ink) {
  const SDL_Point tip{x + dx * 2, y + dy * 2};
  const SDL_Point base{x - dx * 2, y - dy * 2};
  SDL_SetRenderDrawColor(app.ren, ink.r, ink.g, ink.b, ink.a);
  SDL_RenderDrawLine(app.ren, base.x + dy * 4, base.y - dx * 4, tip.x, tip.y);
  SDL_RenderDrawLine(app.ren, base.x - dy * 4, base.y + dx * 4, tip.x, tip.y);
}

} // namespace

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
    win->requestClose();
    return true;
  };
  item_.text = "Quit";
  addItem(id, addIcon(loadTexture(app, "images/xicon.png")), item_);
  hide();
}
int Menu::addIcon(SDL_Texture *tex) {
  icons.push_back(tex);
  return static_cast<int>(icons.size()) - 1;
}

void Menu::hide() {
  menu_active = false;
  popupFont = nullptr;
  levels.clear();
  for (auto &header : menu) {
    header.visible = false;
    header.underline = false;
  }
}

void Menu::showPopup(Menu_ID header, TTF_Font *font) {
  open(menu.at(header));
  popupFont = font;
}

void Menu::drawPopup(mxApp &app, const SDL_Point &pointer) {
  if (menu_active)
    drawPanels(app, &pointer);
}

void Menu::open(Menu_Header &header) {
  if (header.visible)
    return;
  hide();
  header.visible = true;
  menu_active = true;
}

void Menu::selectItem(size_t depth, int item) {
  if (levels[depth].selected != item) {
    levels.resize(depth + 1);
    levels[depth].selected = item;
  }
}

void Menu::showHand() {
  if (!handCursor)
    handCursor.reset(SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND));
  if (handCursor)
    SDL_SetCursor(handCursor.get());
  cursor_shown = true;
  cursor_handled = true;
}

std::vector<Menu::Panel> Menu::layoutPanels(mxApp &app) {
  std::vector<Panel> panels;
  auto header = std::find_if(menu.begin(), menu.end(), [](const auto &entry) {
    return entry.visible && entry.enabled && !entry.is_messagebox;
  });
  const bool bottomPopup = popupFont != nullptr;
  const int border = bottomPopup ? 2 : 1;
  auto *font = bottomPopup ? popupFont : app.font;
  const int bottom = app.height - kTaskbarHeight - (bottomPopup ? popupGap : 0);
  const int barHeight = menuBarHeight(app);
  const int available = bottom - barHeight;
  if (header == menu.end() || app.width <= 2 * border || available <= 2 * border)
    return panels;

  const auto style = TTF_GetFontStyle(font);
  TTF_SetFontStyle(font, TTF_STYLE_BOLD);
  const int rowHeight = bottomPopup ? std::max(minimumPopupRowHeight, mx::fontHeight(font) + 14)
                                   : barHeight;
  auto *items = &header->items;
  SDL_Rect anchor = header->text_rect;
  bool opensLeft = bottomPopup;
  while (!items->empty()) {
    const size_t depth = panels.size();
    if (levels.size() <= depth)
      levels.emplace_back();
    auto &level = levels[depth];
    int labelWidth = 0;
    bool hasIcons = false, hasChildren = false;
    for (auto &item : *items) {
      int width = 0;
      mx::textSize(font, item.text.c_str(), &width, nullptr);
      labelWidth = std::max(labelWidth, width);
      hasIcons |= item.icon >= 0 || item.borrowedIcon;
      hasChildren |= !item.children.empty();
      item.item_rect = {};
    }
    const int arrows = hasChildren ? arrowSpace : 0;
    const int textInset = itemPadding + (hasIcons ? iconSize + iconGap : 0) +
                          (bottomPopup ? arrows : 0);
    const int arrowInset = itemPadding + (bottomPopup ? 0 : arrows);
    const int width = std::min(app.width, std::max(kMinimumMenuWidth, 2 * border + textInset + labelWidth + arrowInset));
    const int count = static_cast<int>(items->size());
    const int innerHeight = available - 2 * border;
    const int rowsWithoutArrows = innerHeight / rowHeight;
    const int preferredScrollHeight = bottomPopup ? std::max(24, mx::fontHeight(font) + 4) : 12;
    const int scrollHeight = count > rowsWithoutArrows
                                 ? std::clamp((innerHeight - rowHeight) / 2, 0, preferredScrollHeight)
                                 : 0;
    const int rows = std::min(count, (innerHeight - 2 * scrollHeight) / rowHeight);
    if (rows <= 0)
      break;
    const int height = 2 * border + 2 * scrollHeight + rows * rowHeight;
    level.firstItem = std::clamp(level.firstItem, 0, count - rows);
    const int first = level.firstItem;
    int x = anchor.x - 5;
    int y = barHeight;
    if (panels.empty() && bottomPopup) {
      x = app.width - width;
      y = bottom - height;
    } else if (!panels.empty()) {
      const auto &parent = panels.back().bounds;
      const int right = parent.x + parent.w;
      const bool fitsLeft = parent.x >= width;
      const bool fitsRight = app.width - right >= width;
      opensLeft = fitsLeft ? opensLeft || !fitsRight : !fitsRight && parent.x > app.width - right;
      x = opensLeft ? parent.x - width : right;
      y = std::clamp(bottomPopup ? anchor.y + anchor.h + border - height : anchor.y - border,
                     barHeight, bottom - height);
    }
    const SDL_Rect bounds{std::clamp(x, 0, app.width - width), y, width, height};
    const int contentX = bounds.x + border;
    const int contentWidth = width - 2 * border;
    const SDL_Rect up{contentX, y + border, contentWidth, scrollHeight};
    const SDL_Rect down{contentX, y + height - border - scrollHeight, contentWidth, scrollHeight};
    for (int row = 0; row < rows; ++row)
      (*items)[first + row].item_rect = {contentX, y + border + scrollHeight + row * rowHeight,
                                        contentWidth, rowHeight};
    panels.push_back({items, bounds, up, down, rows, textInset, arrowInset, opensLeft});

    if (level.selected < first || level.selected >= first + rows)
      break;
    auto &selected = (*items)[level.selected];
    if (!selected.enabled)
      break;
    anchor = selected.item_rect;
    items = &selected.children;
  }
  levels.resize(panels.size());
  TTF_SetFontStyle(font, style);
  return panels;
}

void Menu::drawPanels(mxApp &app, const SDL_Point *pointer) {
  const auto panels = layoutPanels(app);
  auto *font = popupFont ? popupFont : app.font;
  const auto style = TTF_GetFontStyle(font);
  for (size_t depth = 0; depth < panels.size(); ++depth) {
    const auto &panel = panels[depth];
    const auto &level = levels[depth];
    fill(app, panel.bounds, {236, 236, 236, 255});
    if (popupFont)
      drawBevelFrame(app.ren, panel.bounds);
    else
      drawBevel(app.ren, panel.bounds, {255, 255, 255, 255}, {120, 120, 120, 255});
    if (panel.scrollUp.h > 0) {
      const int center = panel.bounds.x + panel.bounds.w / 2;
      const SDL_Color active{30, 30, 30, 255}, disabled{145, 145, 145, 255};
      const auto drawScroll = [&](const SDL_Rect &row, int direction, bool enabled) {
        const bool hovered = enabled && pointer && SDL_PointInRect(pointer, &row);
        const auto ink = enabled ? active : disabled;
        const int centerY = row.y + row.h / 2;
        if (!popupFont) {
          if (row.h >= 5)
            drawChevron(app, center, centerY, 0, direction, ink);
          return;
        }
        fill(app, row, hovered ? launchSelectionBackground : SDL_Color{220, 220, 220, 255});
        const int radius = std::min({5, (row.h - 1) / 2, (row.w - 1) / 2});
        if (radius < 1)
          return;
        SDL_SetRenderDrawColor(app.ren, ink.r, ink.g, ink.b, ink.a);
        for (int offset = 0; offset <= 2 * radius; ++offset) {
          const int halfWidth = offset / 2;
          const int y = centerY + direction * (radius - offset);
          SDL_RenderDrawLine(app.ren, center - halfWidth, y, center + halfWidth, y);
        }
      };
      drawScroll(panel.scrollUp, -1, level.firstItem > 0);
      drawScroll(panel.scrollDown, 1,
                 level.firstItem + panel.itemCount < static_cast<int>(panel.items->size()));
    }
    for (int index = level.firstItem; index < level.firstItem + panel.itemCount; ++index) {
      const auto &item = (*panel.items)[index];
      const auto &row = item.item_rect;
      const bool selected = index == level.selected && item.enabled;
      const bool launchHovered = pointer && item.enabled && (item.callback || !item.children.empty()) &&
                                 SDL_PointInRect(pointer, &row);
      if (selected || launchHovered)
        fill(app, row, pointer ? launchSelectionBackground : hoverBackground);
      const auto ink = launchHovered ? launchHoverInk : menuInk(item.enabled, selected && !pointer);
      if (launchHovered)
        TTF_SetFontStyle(font, style | TTF_STYLE_UNDERLINE);
      drawMenuText(app, font, item.text.c_str(), ink,
                   {row.x + panel.textInset, row.y, row.w - panel.textInset - panel.arrowInset, row.h});
      if (launchHovered)
        TTF_SetFontStyle(font, style);
      auto *texture = item.borrowedIcon;
      if (!texture && item.icon >= 0 && static_cast<size_t>(item.icon) < icons.size())
        texture = icons[item.icon];
      if (texture && row.w >= panel.textInset + panel.arrowInset) {
        const SDL_Rect icon{row.x + panel.textInset - iconGap - iconSize,
                            row.y + (row.h - iconSize) / 2, iconSize, iconSize};
        SDL_RenderCopy(app.ren, texture, nullptr, &icon);
      }
      if (!item.children.empty() && row.w >= arrowSpace + itemPadding) {
        const bool childOpensLeft = selected && depth + 1 < panels.size() ? panels[depth + 1].opensLeft
                                                                      : panel.opensLeft;
        const int arrowX = popupFont ? row.x + itemPadding + arrowSpace / 2
                                    : row.x + row.w - itemPadding - arrowSpace / 2;
        drawChevron(app, arrowX, row.y + row.h / 2,
                    childOpensLeft ? -1 : 1, 0, ink);
      }
    }
  }
}

void Menu::draw(mxApp &app) {
  const auto style = TTF_GetFontStyle(app.font);
  TTF_SetFontStyle(app.font, TTF_STYLE_BOLD);
  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_BLEND);
  const int barHeight = menuBarHeight(app);
  fill(app, {0, 0, app.width, barHeight}, {200, 200, 200, 200});
  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_NONE);
  const int inset = (10 * app.fontScalePercent + 50) / 100;
  const int headerPadding = inset / 2;
  const int side = 2 * inset;
  const SDL_Rect icon{inset, (barHeight - side) / 2, side, side};
  SDL_RenderCopy(app.ren, win && win->icon ? win->icon : app.icon, nullptr, &icon);
  int x = 4 * inset;
  for (auto &header : menu) {
    if (header.is_messagebox) {
      header.header_rect = header.text_rect = {};
      continue;
    }
    const char *label = header.window_menu && win ? win->title.c_str() : header.text.c_str();
    int width = 0;
    mx::textSize(app.font, label, &width, nullptr);
    const int left = x - headerPadding;
    header.text_rect = {x, 0, std::clamp(app.width - x, 0, width), barHeight};
    header.header_rect = {left, 0, std::clamp(app.width - left, 0, width + 2 * headerPadding), barHeight};
    const bool hovered = header.enabled && (header.underline || header.visible);
    if (hovered)
      fill(app, header.header_rect, hoverBackground);
    drawMenuText(app, app.font, label, menuInk(header.enabled, hovered), header.text_rect);
    x += width + 2 * inset + headerPadding;
  }

  if (menu_active)
    drawPanels(app);
  TTF_SetFontStyle(app.font, style);
}

bool Menu::event(mxApp &app, SDL_Event &e) {
  if (mx::mouseLeftWindow(e)) {
    for (auto &header : menu)
      header.underline = false;
    if (!levels.empty())
      levels.back().selected = -1;
    return false;
  }
  if (menu_active && e.type == SDL_KEYDOWN && mx::eventKey(e) == SDLK_ESCAPE) {
    hide();
    return true;
  }
#ifdef MASTERX_SDL3
  if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST)
#else
  if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
#endif
    hide();

  const bool moving = e.type == SDL_MOUSEMOTION;
  const bool clicking = e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT;
  const bool scrolling = e.type == SDL_MOUSEWHEEL && menu_active;
  if (!moving && !clicking && !scrolling)
    return false;

  SDL_Point point{};
  if (moving) {
    point = {static_cast<int>(e.motion.x), static_cast<int>(e.motion.y)};
  } else if (clicking) {
    point = {static_cast<int>(e.button.x), static_cast<int>(e.button.y)};
  } else {
#ifdef MASTERX_SDL3
    point = {static_cast<int>(e.wheel.mouse_x), static_cast<int>(e.wheel.mouse_y)};
#else
    mx::getMousePosition(&point.x, &point.y);
#endif
  }

  Menu_Header *hoveredHeader = nullptr;
  if (!scrolling) {
    for (auto &header : menu) {
      header.underline = header.enabled && !header.is_messagebox &&
                         SDL_PointInRect(&point, &header.header_rect);
      if (header.underline)
        hoveredHeader = &header;
    }
  }
  if (hoveredHeader) {
    if (moving) {
      if (menu_active)
        open(*hoveredHeader);
      showHand();
      return menu_active;
    }
    if (hoveredHeader->visible)
      hide();
    else
      open(*hoveredHeader);
    return true;
  }

  if (!menu_active)
    return false;

  const auto panels = layoutPanels(app);
  for (size_t depth = panels.size(); depth-- > 0;) {
    const auto &panel = panels[depth];
    if (!SDL_PointInRect(&point, &panel.bounds))
      continue;

    auto &level = levels[depth];
    const int first = level.firstItem;
    const int limit = static_cast<int>(panel.items->size()) - panel.itemCount;
    const bool overUp = SDL_PointInRect(&point, &panel.scrollUp);
    const bool overDown = SDL_PointInRect(&point, &panel.scrollDown);
    if (moving && (overUp || overDown)) {
      if ((overUp && first > 0) || (overDown && first < limit))
        showHand();
      return true;
    }

    int scroll = 0;
    if (scrolling) {
      const auto delta = e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y : e.wheel.y;
      if (std::isfinite(delta) && delta != 0) {
        const auto steps = static_cast<int>(std::min(std::ceil(std::abs(static_cast<double>(delta))),
                                                     static_cast<double>(limit)));
        scroll = delta > 0 ? -steps : steps;
      }
    } else if (clicking) {
      scroll = overDown - overUp;
    }
    if (scroll != 0) {
      level.firstItem = std::clamp(first + scroll, 0, limit);
      if (level.firstItem != first)
        selectItem(depth, -1);
      return true;
    }

    if (!scrolling) {
      for (int index = first; index < first + panel.itemCount; ++index) {
        const auto &item = (*panel.items)[index];
        if (!SDL_PointInRect(&point, &item.item_rect))
          continue;
        if (!item.enabled || (item.children.empty() && !item.callback)) {
          selectItem(depth, -1);
          return true;
        }
        selectItem(depth, index);
        if (moving) {
          showHand();
        } else if (item.children.empty()) {
          auto callback = item.callback;
          hide();
          callback(app, win, e);
        }
        return true;
      }
    }
    // Crossing the panel border into a child keeps the current branch open.
    return true;
  }

  if (clicking)
    hide();
  else if (moving && !levels.empty())
    levels.back().selected = -1;
  return false;
}

Menu_ID Menu::addHeader(const Menu_Header &h) {
  menu.push_back(h);
  return static_cast<Menu_ID>(menu.size()) - 1;
}

Menu_ID Menu::addItem(int header, int icon, const Menu_Item<menuCallback> &item) {
  return addItem(menu[header].items, icon, item);
}

Menu_ID Menu::addItem(MenuItems &items, int icon, const Menu_Item<menuCallback> &item) {
  items.push_back(item);
  items.back().icon = icon;
  return static_cast<Menu_ID>(items.size()) - 1;
}

} // namespace mx
