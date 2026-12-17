#include "mx_system_bar.hpp"
#include "dimension.hpp"
#include "mx_chrome.hpp"
#include "mx_window.hpp"
#include "window.hpp"
#include <cstdlib>

namespace mx {

namespace {
constexpr int buttonWidth = 150;
constexpr int buttonHeight = 36;
constexpr int buttonGap = 10;
constexpr int closeSize = 20;
constexpr int launchWidth = 100;
constexpr int arrowWidth = 18;
constexpr int arrowHeight = 30;

constexpr int menuPadding = 10;
constexpr int menuStripe = 20;
constexpr int menuItemGap = 5;
constexpr int menuRowHeight = 35;

SDL_Rect launchBounds(const SDL_Rect &bar) {
  const int width = std::min(launchWidth, bar.w);
  return {bar.w - width, bar.y, width, bar.h};
}

SDL_Rect menuItemBounds(const SDL_Rect &panel, int index, int visibleRows) {
  const int row = (panel.h - 2 * menuPadding + menuItemGap) / visibleRows;
  return {panel.x + menuPadding, panel.y + menuPadding + index * row,
          std::max(0, panel.w - menuStripe - 2 * menuPadding),
          std::max(0, row - menuItemGap)};
}

SDL_Rect minimizedRowBounds(const SDL_Rect &panel, int index) {
  return {panel.x + 2, panel.y + 2 + index * 30, panel.w - 4, 30};
}

void fillGradient(SDL_Renderer *renderer, const SDL_Rect &rect, SDL_Color top, SDL_Color bottom) {
  for (int y = 0; y < rect.h; ++y) {
    const auto interpolate = [&](int a, int b) {
      return a + (b - a) * y / std::max(1, rect.h - 1);
    };
    SDL_SetRenderDrawColor(renderer, interpolate(top.r, bottom.r),
                          interpolate(top.g, bottom.g), interpolate(top.b, bottom.b), top.a);
    const SDL_Rect row{rect.x, rect.y + y, rect.w, 1};
    SDL_RenderFillRect(renderer, &row);
  }
}

void drawBevelFrame(SDL_Renderer *renderer, const SDL_Rect &rect, bool recessed = false) {
  const SDL_Color white{255, 255, 255, 255}, light{228, 228, 228, 255};
  const SDL_Color gray{120, 120, 120, 255}, dark{92, 92, 92, 255};
  const SDL_Rect inner{rect.x + 1, rect.y + 1, rect.w - 2, rect.h - 2};
  drawBevel(renderer, rect, recessed ? dark : white, recessed ? white : dark);
  drawBevel(renderer, inner, recessed ? gray : light, recessed ? light : gray);
}

void drawText(SDL_Renderer *renderer, TTF_Font *font, const char *text,
              SDL_Color color, const SDL_Rect &area, bool centered) {
  if (area.w <= 0 || area.h <= 0)
    return;
  auto *surface = mx::blendedText(font, text, color);
  if (!surface)
    return;
  const int w = std::min(surface->w, area.w);
  const int h = std::min(surface->h, area.h);
  auto *texture = SDL_CreateTextureFromSurface(renderer, surface);
  SDL_FreeSurface(surface);
  if (!texture)
    return;
  const SDL_Rect source{0, 0, w, h};
  const SDL_Rect position{area.x + (centered ? (area.w - w) / 2 : 0),
                          area.y + (area.h - h) / 2, w, h};
  SDL_RenderCopy(renderer, texture, &source, &position);
  SDL_DestroyTexture(texture);
}

void drawArrow(SDL_Renderer *renderer, const SDL_Rect &rect, bool left, bool enabled) {
  if (rect.w == 0)
    return;
  fillGradient(renderer, rect, {192, 192, 192, 255}, {128, 128, 128, 255});
  drawBevelFrame(renderer, rect);
  const Uint8 ink = enabled ? 30 : 110;
  SDL_SetRenderDrawColor(renderer, ink, ink, ink, 255);
  for (int row = -4; row <= 4; ++row) {
    const SDL_Rect step{rect.x + (rect.w - 2) / 2 + (left ? std::abs(row) - 2 : 2 - std::abs(row)),
                       rect.y + (rect.h - 1) / 2 + row, 2, 1};
    SDL_RenderFillRect(renderer, &step);
  }
}
} // namespace

SystemBar::SystemBar(mxApp &app) : menu{std::make_unique<MenuBar>(app)} {
  const std::pair<const char *, int> shortcuts[] = {
      {"Welcome", 1}, {"Terminal", 3}, {"Dashboard", 0}, {"MasterPiece", 4},
      {"Asteroids", 5}, {"Tetris", 6}, {"About", 2}};
  for (const auto &[label, dimension] : shortcuts)
    menu->entries.push_back({label, [this, dimension](mxApp &) { loadDimension(dimension); }});
  menu->entries.push_back({"Shutdown", [](mxApp &target) {
    system_out << "MasterX System: Shutdown signal sent...\n";
    target.shutdown();
  }});
  font = TTF_OpenFont(getPath(app.system_font).c_str(), 14);
  if (!font) {
    mx::system_err << "Error opening font: " << getPath(app.system_font)
                   << "\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
}

SystemBar::~SystemBar() {
  if (font != nullptr)
    TTF_CloseFont(font);
}

void SystemBar::addMinimizedWindow(Window *window) {
  DimensionContainer *con =
      dynamic_cast<DimensionContainer *>(dimensions->operator[](cur_dim).get());
  if (con != nullptr) {
    con->mini_win.push_back(window);
    mx::system_out << "MasterX System: Minimized Window.\n";
  } else {
    mx::system_err << "MasterX System: Error: Wrong Type\n";
  }
}

void SystemBar::restoreWindow(Window *window) {
  if (window->minimized) {
    window->isMinimizing = false;
    window->restoreTargetX = window->originalX;
    window->restoreTargetY = window->originalY;
    window->restoreTargetW = window->originalWidth;
    window->restoreTargetH = window->originalHeight;
    window->restoreFrame = 0;
    window->restoreStartX = window->x;
    window->restoreStartY = window->y;
    window->restoreStartW = window->w;
    window->restoreStartH = window->h;
    window->isRestoring = true;
    window->minimize(false);
    DimensionContainer *con = dynamic_cast<DimensionContainer *>(
        dimensions->operator[](cur_dim).get());
    if (con != nullptr) {
      auto w = std::find(con->mini_win.begin(), con->mini_win.end(), window);
      if (w != con->mini_win.end()) {
        con->mini_win.erase(w);
      }
    }
  }
}

SDL_Rect SystemBar::minimizedMenuBounds(const Layout &layout) const {
  if (!showMinimizedMenu)
    return {};
  for (const auto &button : layout.buttons) {
    if (button.dimension == cur_dim) {
      const auto *dimension = static_cast<DimensionContainer *>((*dimensions)[cur_dim].get());
      const int height = static_cast<int>(dimension->mini_win.size()) * 30 + 4;
      int width = std::max(button.bounds.w, kMinimumMenuWidth);
      for (const auto *window : dimension->mini_win) {
        int textWidth = 0;
        mx::textSize(font, window->title.c_str(), &textWidth, nullptr);
        width = std::max(width, textWidth + 36);
      }
      width = std::min(width, layout.bar.w);
      return {std::min(button.bounds.x, layout.bar.w - width), layout.bar.y - height - 5, width, height};
    }
  }
  return {};
}

void SystemBar::drawMinimizedMenu(mxApp &app, const SDL_Rect &panel) {
  if (panel.w == 0)
    return;
  auto *dimension = static_cast<DimensionContainer *>((*dimensions)[cur_dim].get());
  fillGradient(app.ren, panel, {255, 255, 255, 255}, {180, 180, 180, 255});
  drawBevelFrame(app.ren, panel);
  for (int i = 0; i < static_cast<int>(dimension->mini_win.size()); ++i) {
    const auto row = minimizedRowBounds(panel, i);
    const auto *window = dimension->mini_win[i];
    const bool hovered = SDL_PointInRect(&pointer, &row);
    if (hovered) {
      SDL_SetRenderDrawColor(app.ren, 210, 224, 248, 255);
      SDL_RenderFillRect(app.ren, &row);
    }
    const SDL_Rect icon{row.x + 5, row.y + (row.h - 16) / 2, 16, 16};
    SDL_RenderCopy(app.ren, window->icon ? window->icon : app.icon, nullptr, &icon);
    const SDL_Rect text{icon.x + icon.w + 6, row.y, row.w - 32, row.h};
    drawText(app.ren, font, window->title.c_str(), {25, 25, 25, 255}, text, false);
  }
}

void SystemBar::setDimensions(std::vector<std::unique_ptr<Screen>> *dim) {
  dimensions = dim;
}

void SystemBar::activateDimension(int dim) {
  auto it = std::find(activeDimensionsStack.begin(),
                      activeDimensionsStack.end(), dim);
  if (it != activeDimensionsStack.end()) {
    activeDimensionsStack.erase(it);
  }
  activeDimensionsStack.push_back(dim);
}

void SystemBar::deactivateDimension(int dim) {
  std::erase(dimensionHistory, dim);
  auto it = std::find(activeDimensionsStack.begin(),
                      activeDimensionsStack.end(), dim);
  if (it != activeDimensionsStack.end()) {
    activeDimensionsStack.erase(it);
    if (bar_offset >= activeDimensionsStack.size())
      bar_offset = activeDimensionsStack.empty() ? 0 : activeDimensionsStack.size() - 1;
  }
}

void SystemBar::closeDimension(int dim) {
  if (dim <= 0 || dim >= static_cast<int>(dimensions->size()))
    return;
  auto *dimension = static_cast<DimensionContainer *>((*dimensions)[dim].get());
  if (!dimension)
    return;
  dimension->setActive(false);
  dimension->setVisible(false);
  deactivateDimension(dim);
  if (dim != cur_dim)
    return;
  const int previous = dimensionHistory.empty() ? 0 : dimensionHistory.back();
  setCurrentDimension(previous);
}

SystemBar::Layout SystemBar::layoutFor(const mxApp &app) {
  const int height = std::min(kTaskbarHeight, app.height);
  Layout layout;
  layout.bar = {0, animationComplete ? app.height - height : yPos, app.width, height};
  layout.launch = launchBounds(layout.bar);
  if (!animationComplete || !dimensions)
    return layout;

  const int buttonY = layout.bar.y + (layout.bar.h - buttonHeight) / 2;
  const int dashboardWidth = std::clamp(layout.launch.x - 2 * buttonGap, 0, buttonWidth);
  if (dashboardWidth > 0 && !dimensions->empty() && dimensions->front())
    layout.buttons.push_back({0, {buttonGap, buttonY, dashboardWidth, buttonHeight}, {}});

  std::vector<int> active;
  for (int index : activeDimensionsStack) {
    if (index == 0)
      continue;
    const auto *dimension = static_cast<DimensionContainer *>((*dimensions)[index].get());
    if (dimension && dimension->isActive())
      active.push_back(index);
  }

  const int pitch = buttonWidth + buttonGap;
  const int firstX = buttonGap + static_cast<int>(layout.buttons.size()) * pitch;
  const int availableWidth = layout.launch.x - firstX;
  int capacity = std::max(0, availableWidth / pitch);
  if (static_cast<int>(active.size()) > capacity) {
    capacity = std::max(0, (availableWidth - 2 * (arrowWidth + buttonGap)) / pitch);
    const int rightX = layout.launch.x - buttonGap - arrowWidth;
    const int arrowY = layout.bar.y + (layout.bar.h - arrowHeight) / 2;
    if (capacity > 0) {
      layout.rightArrow = {rightX, arrowY, arrowWidth, arrowHeight};
      layout.leftArrow = {rightX - buttonGap - arrowWidth, arrowY, arrowWidth, arrowHeight};
    }
  }

  const size_t visible = std::min(active.size(), static_cast<size_t>(capacity));
  bar_offset = std::min(bar_offset, active.size() - visible);
  layout.canScrollLeft = visible > 0 && bar_offset > 0;
  layout.canScrollRight = visible > 0 && bar_offset + visible < active.size();

  for (size_t slot = 0; slot < visible; ++slot) {
    const int index = active[bar_offset + slot];
    const int x = firstX + static_cast<int>(slot) * pitch;
    const SDL_Rect bounds{x, buttonY, buttonWidth, buttonHeight};
    const SDL_Rect close{x + buttonWidth - closeSize - 5, buttonY + (buttonHeight - closeSize) / 2,
                         closeSize, closeSize};
    layout.buttons.push_back({index, bounds, close});
  }
  return layout;
}

void SystemBar::drawDimensions(mxApp &app, const Layout &layout) {
  for (const auto &button : layout.buttons) {
    const auto *dimension = static_cast<DimensionContainer *>((*dimensions)[button.dimension].get());
    const bool selected = button.dimension == cur_dim;
    if (selected)
      fillGradient(app.ren, button.bounds, {40, 82, 186, 255}, {13, 35, 110, 255});
    else
      fillGradient(app.ren, button.bounds, {210, 210, 210, 255}, {153, 153, 153, 255});
    drawBevelFrame(app.ren, button.bounds, selected);

    const SDL_Rect icon{button.bounds.x + 6, button.bounds.y + (button.bounds.h - 20) / 2, 20, 20};
    SDL_RenderCopy(app.ren, dimension->icon ? dimension->icon : app.icon, nullptr, &icon);
    const int textX = icon.x + icon.w + 4;
    const int textRight = button.close.w ? button.close.x : button.bounds.x + button.bounds.w;
    const SDL_Color ink = selected ? SDL_Color{255, 255, 255, 255} : SDL_Color{0, 0, 0, 255};
    drawText(app.ren, font, dimension->name.c_str(), ink,
             {textX, button.bounds.y, textRight - textX - 5, button.bounds.h}, false);

    if (button.close.w) {
      const bool hovered = SDL_PointInRect(&pointer, &button.close);
      SDL_SetRenderDrawColor(app.ren, hovered ? 176 : 205, hovered ? 28 : 205, hovered ? 28 : 205, 255);
      SDL_RenderFillRect(app.ren, &button.close);
      drawBevelFrame(app.ren, button.close);
      const SDL_Color ink = hovered ? SDL_Color{255, 255, 255, 255} : SDL_Color{0, 0, 0, 255};
      drawText(app.ren, font, "X", ink, button.close, true);
    }
  }
  drawArrow(app.ren, layout.leftArrow, true, layout.canScrollLeft);
  drawArrow(app.ren, layout.rightArrow, false, layout.canScrollRight);
}

void SystemBar::setCurrentDimension(int dim, std::optional<bool> rotateLeft) {
  if (dim != cur_dim) {
    DimensionContainer *old, *setv;
    old = dynamic_cast<DimensionContainer *>(
        dimensions->operator[](cur_dim).get());
    if (!old) {
      mx::system_err << "MasterX System: Bad cast..\n";
      mx::system_err.flush();
      exit(EXIT_FAILURE);
    }
    setv =
        dynamic_cast<DimensionContainer *>(dimensions->operator[](dim).get());
    if (!setv) {
      mx::system_err << "MasterX System: Bad cast..\n";
      mx::system_err.flush();
      exit(EXIT_FAILURE);
    }
    showMinimizedMenu = false;
    menu->menuOpen = false;
    std::erase(dimensionHistory, dim);
    dimensionHistory.push_back(dim);
    cur_dim = dim;
    requestedRotationLeft = rotateLeft;
    if (setv) {
      setv->setActive(true);
      setv->setVisible(true);
      mx::system_out << "MasterX System: Switching from: " << old->name
                     << " to " << setv->name << "\n";
    }
  }
}

int SystemBar::getCurrentDimension() const { return cur_dim; }

void SystemBar::draw(mxApp &app) {
  const int targetY = std::max(0, app.height - kTaskbarHeight);
  static Uint64 lastTime = SDL_GetTicks();
  if (!animationComplete) {
    const Uint64 now = SDL_GetTicks();
    yPos += static_cast<int>((now - lastTime) * 0.8);
    if (yPos >= targetY) {
      animationComplete = true;
      if (auto *dimension = static_cast<DimensionContainer *>((*dimensions)[cur_dim].get()))
        dimension->setVisible(true);
    }
    lastTime = now;
  }
  if (animationComplete)
    yPos = targetY;

  const auto layout = layoutFor(app);
  SDL_SetRenderTarget(app.ren, app.tex);
  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_BLEND);
  menu->draw(app);
  drawMinimizedMenu(app, minimizedMenuBounds(layout));

  fillGradient(app.ren, layout.bar, {210, 210, 210, 255}, {140, 140, 140, 255});
  drawBevel(app.ren, layout.bar, {255, 255, 255, 255}, {96, 96, 96, 255});

  const bool hoverLaunch = SDL_PointInRect(&pointer, &layout.launch);
  if (hoverLaunch || menu->menuOpen)
    fillGradient(app.ren, layout.launch, {40, 82, 186, 255}, {13, 35, 110, 255});
  else
    fillGradient(app.ren, layout.launch, {215, 215, 215, 255}, {155, 155, 155, 255});
  drawBevelFrame(app.ren, layout.launch, menu->menuOpen);
  const SDL_Color ink = hoverLaunch || menu->menuOpen ? SDL_Color{255, 255, 255, 255}
                                                     : SDL_Color{0, 0, 0, 255};
  drawText(app.ren, font, "Launch", ink, layout.launch, true);
  drawDimensions(app, layout);

  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_NONE);
  SDL_SetRenderTarget(app.ren, nullptr);
}

bool SystemBar::empty() const { return activeDimensionsStack.empty(); }

bool SystemBar::event(mxApp &app, SDL_Event &event) {
  if (mx::mouseLeftWindow(event)) {
    pointer = {-1, -1};
    return false;
  }
  if (event.type == SDL_MOUSEWHEEL && menu->menuOpen) {
    const auto panel = menu->bounds(app);
    SDL_Point mouse{};
#ifdef MASTERX_SDL3
    mouse = {static_cast<int>(event.wheel.mouse_x), static_cast<int>(event.wheel.mouse_y)};
#else
    mx::getMousePosition(&mouse.x, &mouse.y);
#endif
    if (SDL_PointInRect(&mouse, &panel)) {
      const auto delta = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED
                              ? -event.wheel.y : event.wheel.y;
      menu->offset = menu->firstVisible(panel) + (delta < 0) - (delta > 0);
      menu->offset = menu->firstVisible(panel);
      return true;
    }
  }
  if (event.type != SDL_MOUSEMOTION && event.type != SDL_MOUSEBUTTONDOWN)
    return false;

  const auto layout = layoutFor(app);
  const auto panel = minimizedMenuBounds(layout);
  const bool motion = event.type == SDL_MOUSEMOTION;
  pointer = motion ? SDL_Point{static_cast<int>(event.motion.x), static_cast<int>(event.motion.y)}
                   : SDL_Point{static_cast<int>(event.button.x), static_cast<int>(event.button.y)};
  const bool overLaunch = SDL_PointInRect(&pointer, &layout.launch);
  const bool overMinimized = SDL_PointInRect(&pointer, &panel);
  const bool overLeft = SDL_PointInRect(&pointer, &layout.leftArrow);
  const bool overRight = SDL_PointInRect(&pointer, &layout.rightArrow);
  const auto menuPanel = menu->bounds(app);
  const bool overMenu = menu->menuOpen && SDL_PointInRect(&pointer, &menuPanel);
  const auto button = std::ranges::find_if(layout.buttons, [&](const auto &entry) {
    return SDL_PointInRect(&pointer, &entry.bounds);
  });

  if (motion) {
    if (SDL_PointInRect(&pointer, &layout.bar) || overMenu || overMinimized) {
      const bool hand = overLaunch || overMinimized ||
                        (overLeft && layout.canScrollLeft) || (overRight && layout.canScrollRight) ||
                        button != layout.buttons.end() ||
                        (overMenu && menu->itemClicked(app, pointer) != -1);
      static SDL_Cursor *handCursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
      if (auto *cursor = hand && handCursor ? handCursor : SDL_GetDefaultCursor())
        SDL_SetCursor(cursor);
      cursor_handled = true;
      cursor_shown = hand;
    }
    return false;
  }

  if (event.button.button == SDL_BUTTON_RIGHT && button != layout.buttons.end()) {
    if (button->dimension == cur_dim) {
      const auto *dimension = static_cast<DimensionContainer *>((*dimensions)[cur_dim].get());
      showMinimizedMenu = !showMinimizedMenu && !dimension->mini_win.empty();
    }
    return true;
  }
  if (event.button.button != SDL_BUTTON_LEFT)
    return false;

  if (overMinimized) {
    auto *dimension = static_cast<DimensionContainer *>((*dimensions)[cur_dim].get());
    const int item = (pointer.y - panel.y - 2) / 30;
    if (item >= 0 && item < static_cast<int>(dimension->mini_win.size())) {
      const auto row = minimizedRowBounds(panel, item);
      if (SDL_PointInRect(&pointer, &row)) {
        restoreWindow(dimension->mini_win[item]);
        system_out << "MasterX System: Restored Window\n";
        showMinimizedMenu = false;
      }
    }
    return true;
  }
  showMinimizedMenu = false;

  if (overLaunch) {
    if (!menu->menuOpen)
      menu->offset = 0;
    menu->menuOpen = !menu->menuOpen;
    return true;
  }
  if (overLeft || overRight) {
    if (overLeft && layout.canScrollLeft)
      --bar_offset;
    if (overRight && layout.canScrollRight)
      ++bar_offset;
    return true;
  }
  if (button != layout.buttons.end()) {
    const int index = button->dimension;
    if (SDL_PointInRect(&pointer, &button->close)) {
#ifdef MASTERX_LSC
      auto *dimension = static_cast<DimensionContainer *>((*dimensions)[index].get());
      if (app.scriptDesktop.closeRunningDimension(*dimension, index))
        return true;
#endif
      closeDimension(index);
    } else {
      std::optional<bool> rotateLeft;
      if (index == 0 || cur_dim == 0) {
        rotateLeft = index == 0;
      } else {
        const auto current = std::ranges::find(activeDimensionsStack, cur_dim);
        const auto selected = std::ranges::find(activeDimensionsStack, index);
        if (current != activeDimensionsStack.end() && selected != activeDimensionsStack.end())
          rotateLeft = selected < current;
      }
      setCurrentDimension(index, rotateLeft);
    }
    return true;
  }

  if (menu->menuOpen) {
    const int action = menu->itemClicked(app, pointer);
    if (action != -1 || !overMenu)
      menu->menuOpen = false;
    if (action != -1)
      menu->entries[action].launch(app);
    return true;
  }

  return SDL_PointInRect(&pointer, &layout.bar);
}

void SystemBar::loadDimension(int id) {
  DimensionContainer *dim =
      dynamic_cast<DimensionContainer *>(dimensions->operator[](id).get());
  if (!dim) {
    mx::system_err << "MasterX System: Bad cast..\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
  if (std::find(activeDimensionsStack.begin(), activeDimensionsStack.end(),
                id) == activeDimensionsStack.end()) {
    dim->setActive(true);
    setCurrentDimension(id);
    activateDimension(id);
  } else {
    dim->setActive(true);
    setCurrentDimension(id);
  }
}

void SystemBar::addLaunchItem(std::string label, std::function<void(mxApp &)> launch) {
  menu->entries.insert(menu->entries.end() - 1, {std::move(label), std::move(launch)});
  menu->labelWidth = -1;
}

MenuBar::MenuBar(mxApp &app) {
  font = TTF_OpenFont(getPath(app.system_font).c_str(), 14);
  if (!font) {
    system_err << "Error opening font: " << getPath(app.system_font) << '\n';
    exit(EXIT_FAILURE);
  }
}

MenuBar::~MenuBar() { TTF_CloseFont(font); }

SDL_Rect MenuBar::bounds(const mxApp &app) const {
  if (labelWidth < 0) {
    labelWidth = 0;
    for (const auto &entry : entries) {
      int width = 0;
      mx::textSize(font, entry.label.c_str(), &width, nullptr);
      labelWidth = std::max(labelWidth, width);
    }
  }
  const int width = std::min(app.width, std::max(kMinimumMenuWidth, labelWidth + 4 * menuPadding + menuStripe));
  const int preferredHeight = 2 * menuPadding + static_cast<int>(entries.size()) * menuRowHeight - menuItemGap;
  const int barY = std::max(0, app.height - kTaskbarHeight);
  const int height = std::min(preferredHeight, barY);
  return {app.width - width, barY - height, width, height};
}

int MenuBar::visibleRows(const SDL_Rect &panel) const {
  return std::min(static_cast<int>(entries.size()),
                  std::max(1, (panel.h - 2 * menuPadding + menuItemGap) / menuRowHeight));
}

int MenuBar::firstVisible(const SDL_Rect &panel) const {
  return std::clamp(offset, 0, static_cast<int>(entries.size()) - visibleRows(panel));
}

void MenuBar::draw(mxApp &app) {
  if (!menuOpen)
    return;

  const auto panel = bounds(app);
  const SDL_Rect items{panel.x, panel.y, std::max(0, panel.w - menuStripe), panel.h};
  const SDL_Rect stripe{items.x + items.w, panel.y, panel.w - items.w, panel.h};
  fillGradient(app.ren, items, {210, 210, 210, 255}, {151, 151, 151, 255});
  fillGradient(app.ren, stripe, {40, 82, 186, 255}, {13, 35, 110, 255});
  drawBevelFrame(app.ren, panel);

  SDL_Point mouse{};
  mx::getMousePosition(&mouse.x, &mouse.y);
  const int rows = visibleRows(panel);
  const int first = firstVisible(panel);
  for (int i = 0; i < rows; ++i) {
    const auto item = menuItemBounds(panel, i, rows);
    if (!item.w || !item.h)
      continue;
    const bool hovered = SDL_PointInRect(&mouse, &item);
    const Uint8 gray = hovered ? 135 : 195;
    SDL_SetRenderDrawColor(app.ren, gray, hovered ? 166 : gray, hovered ? 225 : gray, 255);
    SDL_RenderFillRect(app.ren, &item);
    drawBevelFrame(app.ren, item);
    drawText(app.ren, font, entries[first + i].label.c_str(), {0, 0, 0, 255}, item, true);
  }
}

int MenuBar::itemClicked(const mxApp &app, const SDL_Point &mouse) const {
  if (menuOpen) {
    const auto panel = bounds(app);
    const int rows = visibleRows(panel);
    for (int i = 0; i < rows; ++i) {
      const auto item = menuItemBounds(panel, i, rows);
      if (SDL_PointInRect(&mouse, &item))
        return firstVisible(panel) + i;
    }
  }
  return -1;
}

} // namespace mx
