#include "mx_item_views.hpp"
#include "mx_chrome.hpp"
#include "mx_window.hpp"
#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>

namespace mx {
namespace {

constexpr int minimumRowHeight = 24;
constexpr int scrollWidth = 14;
constexpr int indentWidth = 16;
constexpr SDL_Color white{255, 255, 255, 255};
constexpr SDL_Color ink{25, 25, 25, 255};
constexpr SDL_Color border{100, 100, 100, 255};
constexpr SDL_Color selection{40, 82, 186, 255};

void fill(SDL_Renderer *renderer, const SDL_Rect &rect, SDL_Color color) {
  SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
  SDL_RenderFillRect(renderer, &rect);
}

bool focusLost(const SDL_Event &event) {
#ifdef MASTERX_SDL3
  return event.type == SDL_EVENT_WINDOW_FOCUS_LOST;
#else
  return event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_FOCUS_LOST;
#endif
}

} // namespace

ItemView::ItemView(Window &window, SDL_Rect geometry, bool tree)
    : geometry_(geometry), tree_(tree) {
  parent = &window;
}

void ItemView::checkItem(int item, bool allowRoot) const {
  if (item < (allowRoot ? 0 : 1) || static_cast<size_t>(item) >= items_.size())
    throw std::out_of_range("Invalid MasterX list item or tree node handle");
}

int ItemView::append(int parentItem, std::string text) {
  checkItem(parentItem, true);
  if (items_.size() >= static_cast<size_t>(std::numeric_limits<int>::max()))
    throw std::length_error("MasterX item handles exhausted");
  const int id = static_cast<int>(items_.size());
  Item item;
  item.text = std::move(text);
  item.parent = parentItem;
  item.depth = parentItem ? items_[parentItem].depth + 1 : 0;
  items_.push_back(std::move(item));
  auto &owner = items_[parentItem];
  if (owner.lastChild)
    items_[owner.lastChild].nextSibling = id;
  else
    owner.firstChild = id;
  owner.lastChild = id;
  rowsDirty_ = true;
  return id;
}

int ListBox::addItem(std::string text) { return append(0, std::move(text)); }
int TreeView::addNode(int parent, std::string text) { return append(parent, std::move(text)); }

void ItemView::clear() {
  items_.resize(1);
  items_[0] = Item{};
  rows_.clear();
  selected_ = activated_ = first_ = 0;
  thumbOffset_ = -1;
  rowsDirty_ = revealSelection_ = false;
}

void ItemView::setText(int item, std::string text) {
  checkItem(item);
  items_[item].text = std::move(text);
  items_[item].label.reset();
}

void ItemView::select(int item) {
  checkItem(item, true);
  selected_ = item;
  for (int ancestor = items_[item].parent; ancestor; ancestor = items_[ancestor].parent) {
    if (!items_[ancestor].expanded) {
      items_[ancestor].expanded = true;
      rowsDirty_ = true;
    }
  }
  revealSelection_ = item != 0;
}

bool ItemView::isExpanded(int item) const {
  checkItem(item);
  return items_[item].expanded;
}

void ItemView::expand(int item, bool expanded) {
  checkItem(item);
  if (items_[item].expanded == expanded)
    return;
  items_[item].expanded = expanded;
  rowsDirty_ = true;
  if (!expanded) {
    for (int ancestor = items_[selected_].parent; ancestor; ancestor = items_[ancestor].parent) {
      if (ancestor == item) {
        select(item);
        break;
      }
    }
  }
}

void ItemView::updateRows() {
  if (!rowsDirty_)
    return;
  rows_.clear();
  for (int item = items_[0].firstChild; item;) {
    rows_.push_back(item);
    if (items_[item].expanded && items_[item].firstChild) {
      item = items_[item].firstChild;
      continue;
    }
    while (item && !items_[item].nextSibling)
      item = items_[item].parent;
    item = items_[item].nextSibling;
  }
  rowsDirty_ = false;
}

ItemView::Layout ItemView::layout(const mxApp &app) {
  updateRows();
  SDL_Rect client{};
  parent->getDrawRect(client);
  const int x = client.x + geometry_.x;
  const int y = client.y + geometry_.y;
  const int right = std::min({x + geometry_.w, client.x + client.w, app.width});
  const int bottom = std::min({y + geometry_.h, client.y + client.h, app.height - kTaskbarHeight});
  Layout result{};
  result.frame = {x, y, std::max(0, right - x), std::max(0, bottom - y)};
  result.content = {x + 1, y + 1, std::max(0, result.frame.w - 2), std::max(0, result.frame.h - 2)};
  result.rowHeight = std::max(minimumRowHeight, mx::fontHeight(app.font) + 6);
  result.page = result.content.h / result.rowHeight;
  if (result.page == 0)
    return result;
  result.maxFirst = std::max(0, static_cast<int>(rows_.size()) - result.page);
  if (revealSelection_) {
    const auto index = std::ranges::find(rows_, selected_) - rows_.begin();
    first_ = std::clamp(first_, std::max(0, static_cast<int>(index) - result.page + 1),
                        static_cast<int>(index));
    revealSelection_ = false;
  }
  first_ = std::clamp(first_, 0, result.maxFirst);
  if (result.maxFirst && result.content.w > scrollWidth) {
    result.content.w -= scrollWidth;
    result.track = {result.content.x + result.content.w, result.content.y, scrollWidth, result.content.h};
    const auto scaled = static_cast<std::int64_t>(result.track.h) * result.page;
    const int thumbHeight = std::max(12, static_cast<int>(scaled / rows_.size()));
    const auto travel = static_cast<std::int64_t>(result.track.h - thumbHeight);
    result.thumb = {result.track.x, result.track.y + static_cast<int>(travel * first_ / result.maxFirst),
                    scrollWidth, thumbHeight};
  }
  return result;
}

int ItemView::disclosureX(const SDL_Rect &row, const Item &item) const {
  return row.x + 5 + indentWidth * std::min(item.depth, std::max(0, (row.w - 42) / indentWidth));
}

void ItemView::drawRow(mxApp &app, int id, const SDL_Rect &row) {
  auto &item = items_[id];
  const bool selected = id == selected_;
  if (selected)
    fill(app.ren, row, selection);
  const auto color = selected ? white : ink;
  int textX = row.x + 5;
  if (tree_) {
    const int x = disclosureX(row, item);
    const int y = row.y + row.h / 2;
    if (item.firstChild && row.w >= indentWidth) {
      const SDL_Rect indicator{x, y - 4, 9, 9};
      SDL_SetRenderDrawColor(app.ren, color.r, color.g, color.b, 255);
      SDL_RenderDrawRect(app.ren, &indicator);
      SDL_RenderDrawLine(app.ren, x + 2, y, x + 6, y);
      if (!item.expanded)
        SDL_RenderDrawLine(app.ren, x + 4, y - 2, x + 4, y + 2);
    }
    textX = x + indentWidth;
  }
  const int available = row.x + row.w - textX - 3;
  if (available <= 0 || item.text.empty() || !app.font)
    return;
  if (!item.label) {
    const std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> surface(
        mx::blendedText(app.font, item.text.c_str(), white), SDL_FreeSurface);
    if (surface)
      item.label.reset(SDL_CreateTextureFromSurface(app.ren, surface.get()));
  }
  if (item.label) {
    SDL_SetTextureColorMod(item.label.get(), color.r, color.g, color.b);
    const SDL_Rect source{0, 0, std::min(available, item.label->w), std::min(row.h, item.label->h)};
    const SDL_Rect destination{textX, row.y + (row.h - source.h) / 2, source.w, source.h};
    SDL_RenderCopy(app.ren, item.label.get(), &source, &destination);
  }
}

void ItemView::draw(mxApp &app) {
  if (!show)
    return;
  const auto view = layout(app);
  if (view.frame.w == 0 || view.frame.h == 0)
    return;
  fill(app.ren, view.frame, white);
  drawBevel(app.ren, view.frame, border, white);
  const int count = std::min(view.page, static_cast<int>(rows_.size()) - first_);
  for (int i = 0; i < count; ++i)
    drawRow(app, rows_[first_ + i], {view.content.x, view.content.y + i * view.rowHeight,
                                    view.content.w, view.rowHeight});
  if (view.track.w > 0) {
    fill(app.ren, view.track, {218, 218, 218, 255});
    fill(app.ren, view.thumb, {184, 184, 184, 255});
    drawBevel(app.ren, view.thumb, white, border);
  }
}

void ItemView::notifySelection(mxApp &app, SDL_Event &event, int previous) {
  if (selected_ != previous && callback)
    callback(app, parent, event);
}

void ItemView::activate(mxApp &app, SDL_Event &event) {
  if (selected_ && activateCallback_) {
    activated_ = selected_;
    activateCallback_(app, parent, event);
  }
}

bool ItemView::keyEvent(mxApp &app, SDL_Event &event, const Layout &view) {
  if (!keyboardFocused_ || rows_.empty())
    return false;
  const auto key = mx::eventKey(event);
  if (activateCallback_ && (key == SDLK_RETURN || key == SDLK_KP_ENTER)) {
    if (event.type == SDL_KEYDOWN && !event.key.repeat)
      activate(app, event);
    return true;
  }
  const bool vertical = key == SDLK_UP || key == SDLK_DOWN || key == SDLK_HOME || key == SDLK_END ||
                        key == SDLK_PAGEUP || key == SDLK_PAGEDOWN;
  if (!vertical && !(tree_ && (key == SDLK_LEFT || key == SDLK_RIGHT)))
    return false;
  if (event.type == SDL_KEYUP)
    return true;

  const int previous = selected_;
  if (vertical) {
    const int last = static_cast<int>(rows_.size()) - 1;
    const int page = std::max(1, view.page);
    int index = static_cast<int>(std::ranges::find(rows_, selected_) - rows_.begin());
    if (key == SDLK_HOME || (index > last && key != SDLK_END))
      index = 0;
    else if (key == SDLK_END)
      index = last;
    else if (key == SDLK_UP || key == SDLK_PAGEUP)
      index -= key == SDLK_UP ? 1 : page;
    else
      index += std::min(last - index, key == SDLK_DOWN ? 1 : page);
    select(rows_[std::clamp(index, 0, last)]);
  } else if (selected_) {
    const auto &item = items_[selected_];
    if (key == SDLK_LEFT) {
      if (item.expanded && item.firstChild)
        expand(selected_, false);
      else if (item.parent)
        select(item.parent);
    } else if (item.firstChild) {
      if (item.expanded)
        select(item.firstChild);
      else
        expand(selected_, true);
    }
  }
  notifySelection(app, event, previous);
  return true;
}

bool ItemView::event(mxApp &app, SDL_Event &event) {
  if (!show || focusLost(event) || mx::mouseLeftWindow(event)) {
    thumbOffset_ = -1;
    if (!show || focusLost(event))
      clearKeyboardFocus();
    return false;
  }
  if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT)
    return std::exchange(thumbOffset_, -1) >= 0;
  if (event.type == SDL_MOUSEMOTION && thumbOffset_ >= 0) {
    if (!(event.motion.state & SDL_BUTTON_LMASK)) {
      thumbOffset_ = -1;
      return false;
    }
    const auto view = layout(app);
    const int travel = view.track.h - view.thumb.h;
    if (travel > 0) {
      const int offset = static_cast<int>(event.motion.y) - view.track.y - thumbOffset_;
      first_ = static_cast<int>(static_cast<std::int64_t>(std::clamp(offset, 0, travel)) *
                                view.maxFirst / travel);
    }
    return true;
  }
  const bool click = event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT;
  const bool wheel = event.type == SDL_MOUSEWHEEL;
  const bool key = event.type == SDL_KEYDOWN || event.type == SDL_KEYUP;
  if ((!click && !wheel && !key) || (key && !keyboardFocused_))
    return false;
  const auto view = layout(app);
  if (key)
    return keyEvent(app, event, view);

  SDL_Point point{};
  if (click)
    point = {static_cast<int>(event.button.x), static_cast<int>(event.button.y)};
#ifdef MASTERX_SDL3
  else
    point = {static_cast<int>(event.wheel.mouse_x), static_cast<int>(event.wheel.mouse_y)};
#else
  else
    mx::getMousePosition(&point.x, &point.y);
#endif
  SDL_Rect client{};
  parent->getDrawRect(client);
  const bool inside = point.x >= 0 && point.y >= menuBarHeight(app) &&
                      SDL_PointInRect(&point, &client) && SDL_PointInRect(&point, &view.frame);
  if (click)
    keyboardFocused_ = inside;
  if (!inside)
    return false;
  if (wheel) {
    if (!view.maxFirst || event.wheel.y == 0)
      return false;
    const bool down = (event.wheel.y < 0) != (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED);
    first_ += down ? std::min(3, view.maxFirst - first_) : -std::min(3, first_);
    return true;
  }
  if (SDL_PointInRect(&point, &view.track)) {
    if (SDL_PointInRect(&point, &view.thumb))
      thumbOffset_ = point.y - view.thumb.y;
    else
      first_ += point.y < view.thumb.y ? -std::min(view.page, first_)
                                      : std::min(view.page, view.maxFirst - first_);
    return true;
  }
  if (SDL_PointInRect(&point, &view.content)) {
    const int rowIndex = (point.y - view.content.y) / view.rowHeight;
    if (rowIndex < view.page && rowIndex < static_cast<int>(rows_.size()) - first_) {
      const int item = rows_[first_ + rowIndex];
      const auto &entry = items_[item];
      const int previous = selected_;
      if (tree_ && entry.firstChild && (point.x < disclosureX(view.content, entry) + indentWidth ||
                                        event.button.clicks > 1))
        expand(item, !entry.expanded);
      else
        select(item);
      notifySelection(app, event, previous);
      if (event.button.clicks == 2 && (!tree_ || !entry.firstChild))
        activate(app, event);
    }
  }
  return true;
}

} // namespace mx
