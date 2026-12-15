#include "mx_controls.hpp"
#include "mx_chrome.hpp"
#include "mx_window.hpp"
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <utility>

namespace mx {

Label::Label(mxApp &app)
    : font_(nullptr), name_(""), text_(""), x(0), y(0), size_(0), wx(0), wy(0),
      w(0), h(0) {
  parent = nullptr;
}

Label::~Label() {
  if (font_ != nullptr)
    TTF_CloseFont(font_);
}

void Label::setWindowPos(int xx, int yy) {
  wx = xx;
  wy = yy;
}

void Label::draw(mxApp &app) {

  if (!show)
    return;

  if (font_ != nullptr && text_.length() > 0 && multi_lined == false) {
    if (mode == false || under_ == false) {
      TTF_SetFontStyle(font_, TTF_STYLE_NORMAL);
    } else if (under_ == true) {
      cursor_shown = true;
      TTF_SetFontStyle(font_, TTF_STYLE_UNDERLINE);
    }

    SDL_Surface *surf = mx::blendedText(font_, text_.c_str(), color_);
    if (surf == nullptr) {
      mx::system_err << "MasterX System: Error creating surface.\n";
      mx::system_err.flush();
      return;
    }
    int sw = surf->w;
    int sh = surf->h;
    w = sw;
    h = sh;
    SDL_Texture *t = SDL_CreateTextureFromSurface(app.ren, surf);
    if (t == nullptr) {
      mx::system_err << "MasterX System: Error creating texture.\n";
      mx::system_err.flush();
      return;
    }
    SDL_FreeSurface(surf);
    SDL_SetRenderTarget(app.ren, app.tex);
    SDL_Rect point = {x + wx, y + wy + kTitleBarHeight, sw, sh};
    SDL_RenderCopy(app.ren, t, nullptr, &point);
    SDL_DestroyTexture(t);

  } else if (font_ != nullptr && multi_text.size() > 0 && multi_lined == true) {
    int off_y = 0;
    int height = mx::fontHeight(font_);

    for (int i = 0; i < static_cast<int>(multi_text.size()); ++i) {
      if (multi_text[i].length() == 0)
        continue;
      SDL_Surface *surf =
          mx::blendedText(font_, multi_text[i].c_str(), color_);
      if (surf == nullptr) {
        mx::system_err << "MasterX System: Error creating surface.\n";
        mx::system_err.flush();
        return;
      }
      int sw = surf->w;
      int sh = surf->h;
      w = sw;
      h = sh;
      SDL_Texture *t = SDL_CreateTextureFromSurface(app.ren, surf);
      if (t == nullptr) {
        mx::system_err << "MasterX System: Error creating texture.\n";
        mx::system_err.flush();
        return;
      }
      SDL_FreeSurface(surf);
      SDL_SetRenderTarget(app.ren, app.tex);
      SDL_Rect point = {x + wx, y + wy + kTitleBarHeight + off_y + height, sw,
                        sh};
      SDL_RenderCopy(app.ren, t, nullptr, &point);
      SDL_DestroyTexture(t);
      off_y += height;
    }
  }
}

void Label::linkMode(bool m) { mode = m; }

void Label::create(Window *parent, const std::string &text, SDL_Color col,
                   int xx, int yy) {
  setText(text, col);
  setGeometry(xx, yy);
  this->parent = parent;
  multi_lined = false;
  color_ = col;
}

void Label::create_multi(Window *parent, std::vector<std::string> &t,
                         SDL_Color col, int xx, int yy) {
  setMultiLine(t);
  setGeometry(xx, yy);
  this->parent = parent;
  multi_lined = true;
  color_ = col;
}

bool Label::event(mxApp &app, SDL_Event &e) {

  if (!show)
    return false;

  if (e.type == SDL_MOUSEMOTION) {
    int mx = static_cast<int>(e.motion.x);
    int my = static_cast<int>(e.motion.y);
    SDL_Rect rc = {x + wx, y + wy + kTitleBarHeight, w, h};
    SDL_Point cp = {mx, my};
    if (SDL_PointInRect(&cp, &rc)) {
      cursor_shown = true;
      under_ = true;
      return true;
    } else {
      under_ = false;
    }
  }

  return false;
}

void Label::setMultiLine(std::vector<std::string> &v) {
  multi_text = std::move(v);
}

void Label::loadFont(const std::string &name, int sizex) {
  name_ = name;
  size_ = sizex;
  font_ = mx::openFont(getPath(name).c_str(), size_);
  if (font_ == nullptr) {
    mx::system_err << "Error opening font: " << getPath(name) << "\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
}

void Label::setText(const std::string &text, SDL_Color col) {
  text_ = text;
  color_ = col;
}

void Label::setGeometry(int xx, int yy) {
  x = xx;
  y = yy;
}

Button::Button(mxApp &app)
    : x(0), y(0), w(0), h(0), wx(0), wy(0), hover(false), pressed(false) {
  fgColor = {200, 200, 200, 255};
  bgColor = {240, 240, 240, 255};
  hover_fg = {180, 180, 180, 255};
  hover_bg = {220, 220, 220, 255};
  pressed_fg = {120, 120, 120, 255};
  pressed_bg = {200, 200, 200, 255};
  textColor = {0, 0, 0, 255};
  parent = nullptr;
}

Button::~Button() {}

void Button::draw(mxApp &app) {
  if (!show)
    return;

  SDL_Renderer *renderer = app.ren;
  const SDL_Rect rect = bounds();
  if (rect.w <= 0 || rect.h <= 0)
    return;

  SDL_Color topLeftColor = fgColor;
  SDL_Color bottomRightColor = {100, 100, 100, 255};

  if (pressed) {
    SDL_SetRenderDrawColor(renderer, pressed_bg.r, pressed_bg.g, pressed_bg.b,
                           pressed_bg.a);
    topLeftColor = pressed_fg;
    bottomRightColor = {150, 150, 150, 255};
  } else if (hover) {
    SDL_SetRenderDrawColor(renderer, hover_bg.r, hover_bg.g, hover_bg.b,
                           hover_bg.a);
  } else {
    SDL_SetRenderDrawColor(renderer, bgColor.r, bgColor.g, bgColor.b,
                           bgColor.a);
  }

  SDL_RenderFillRect(renderer, &rect);

  drawBevel(renderer, rect, topLeftColor, bottomRightColor);

  if (app.font) {
    SDL_Surface *surface =
        mx::blendedText(app.font, text.c_str(), textColor);
    if (!surface)
      return;
    SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);

    const int textWidth = std::max(0, std::min(surface->w, rect.w - 4));
    const int textHeight = std::max(0, std::min(surface->h, rect.h - 2));
    if (texture && textWidth && textHeight) {
      const SDL_Rect source{0, 0, textWidth, textHeight};
      const SDL_Rect destination{rect.x + (rect.w - textWidth) / 2,
                                 rect.y + (rect.h - textHeight) / 2, textWidth, textHeight};
      SDL_RenderCopy(renderer, texture, &source, &destination);
    }

    SDL_FreeSurface(surface);
    SDL_DestroyTexture(texture);
  }
}

void Button::setWindowPos(int xx, int yy) {
  wx = xx;
  wy = yy;
}

bool Button::event(mxApp &app, SDL_Event &e) {
  const auto rect = bounds();
  if (e.type == SDL_MOUSEMOTION) {
    const SDL_Point pointer{static_cast<int>(e.motion.x), static_cast<int>(e.motion.y)};
    hover = SDL_PointInRect(&pointer, &rect);
  } else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
    const SDL_Point pointer{static_cast<int>(e.button.x), static_cast<int>(e.button.y)};
    pressed = show && SDL_PointInRect(&pointer, &rect);
  } else if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
    const SDL_Point pointer{static_cast<int>(e.button.x), static_cast<int>(e.button.y)};
    const bool clicked = show && pressed && SDL_PointInRect(&pointer, &rect);
    pressed = false;
    if (clicked)
      return callback && parent ? callback(app, parent, e) : true;
  } else if (mx::mouseLeftWindow(e)) {
    hover = false;
    pressed = false;
  }
  return false;
}

void Button::create(Window *parent, const std::string &text, int x, int y,
                    int w, int h) {
  this->text = text;
  this->x = x;
  this->y = y;
  this->w = w;
  this->h = h;
  this->parent = parent;
}

void Button::setText(const std::string &t) { text = t; }

void Button::setGeometry(int xx, int yy, int ww, int hh) {
  x = xx;
  y = yy;
  w = ww;
  h = hh;
}

void Button::resizeWindow(int w, int h) {
  if (rcallback && parent) {
    rcallback(parent, w, h);
  }
}

namespace {

constexpr SDL_Color controlLight{255, 255, 255, 255};
constexpr SDL_Color controlDark{96, 96, 96, 255};
constexpr SDL_Color controlFace{235, 235, 235, 255};
constexpr SDL_Color controlInk{25, 25, 25, 255};
constexpr SDL_Color controlAccent{40, 82, 186, 255};
constexpr int sliderThumbWidth = 12;

void fillControl(SDL_Renderer *renderer, const SDL_Rect &bounds, SDL_Color color) {
  SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
  SDL_RenderFillRect(renderer, &bounds);
}

bool pointerLeft(const SDL_Event &event) {
#ifdef MASTERX_SDL3
  return mx::mouseLeftWindow(event) || event.type == SDL_EVENT_WINDOW_FOCUS_LOST;
#else
  return mx::mouseLeftWindow(event) ||
         (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_FOCUS_LOST);
#endif
}

} // namespace

ValueControl::ValueControl(Window &window, SDL_Rect geometry, int minimum, int maximum, int value)
    : geometry_(geometry), minimum_(minimum), maximum_(maximum) {
  if (minimum >= maximum)
    throw std::invalid_argument("MasterX control minimum must be smaller than its maximum");
  parent = &window;
  setValue(value);
}

void ValueControl::setValue(int value) {
  value_ = std::clamp(value, minimum_, maximum_);
}

SDL_Rect ValueControl::bounds() const {
  SDL_Rect client{};
  parent->getDrawRect(client);
  return {client.x + geometry_.x, client.y + geometry_.y, geometry_.w, geometry_.h};
}

bool ValueControl::hit(const mxApp &app, SDL_Point point) const {
  SDL_Rect client{};
  parent->getDrawRect(client);
  const auto area = bounds();
  const SDL_Rect workspace{0, kMenuBarHeight, app.width,
                           std::max(0, app.height - kMenuBarHeight - kTaskbarHeight)};
  return show && SDL_PointInRect(&point, &area) && SDL_PointInRect(&point, &client) &&
         SDL_PointInRect(&point, &workspace);
}

int ValueControl::positionForValue(int extent) const {
  const auto span = static_cast<std::int64_t>(maximum_) - minimum_;
  const auto offset = static_cast<std::int64_t>(value_) - minimum_;
  return static_cast<int>((offset * extent + span / 2) / span);
}

int ValueControl::valueAtPosition(int position, int extent) const {
  const auto span = static_cast<std::int64_t>(maximum_) - minimum_;
  const auto distance = static_cast<std::int64_t>(std::clamp(position, 0, extent));
  return static_cast<int>(minimum_ + (span * distance + extent / 2) / extent);
}

void ValueControl::changeValue(mxApp &app, SDL_Event &event, int value) {
  const int previous = value_;
  setValue(value);
  if (value_ != previous && callback)
    callback(app, parent, event);
}

CheckBox::CheckBox(Window &window, SDL_Rect geometry, std::string text, bool checked)
    : ValueControl(window, geometry, 0, 1, checked), text_(std::move(text)) {}

void CheckBox::setText(std::string text) {
  text_ = std::move(text);
  label_.reset();
}

void CheckBox::draw(mxApp &app) {
  if (!show)
    return;
  const auto rect = bounds();
  const int side = std::min({16, rect.w, rect.h});
  const SDL_Rect box{rect.x, rect.y + (rect.h - side) / 2, side, side};
  fillControl(app.ren, box, pressed_ ? controlFace : controlLight);
  drawBevel(app.ren, box, controlDark, controlLight);
  if (value() && side >= 10) {
    SDL_SetRenderDrawColor(app.ren, controlAccent.r, controlAccent.g, controlAccent.b, 255);
    SDL_RenderDrawLine(app.ren, box.x + 3, box.y + side / 2, box.x + 6, box.y + side - 4);
    SDL_RenderDrawLine(app.ren, box.x + 6, box.y + side - 4, box.x + side - 3, box.y + 3);
  }

  const int textWidth = rect.w - side - 6;
  if (text_.empty() || textWidth <= 0 || !app.font)
    return;
  if (!label_) {
    const std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> surface(
        mx::blendedText(app.font, text_.c_str(), controlInk), SDL_FreeSurface);
    if (surface)
      label_.reset(SDL_CreateTextureFromSurface(app.ren, surface.get()));
  }
  if (label_) {
    const SDL_Rect source{0, 0, std::min(textWidth, label_->w), std::min(rect.h, label_->h)};
    const SDL_Rect destination{box.x + side + 6, rect.y + (rect.h - source.h) / 2, source.w, source.h};
    SDL_RenderCopy(app.ren, label_.get(), &source, &destination);
  }
}

bool CheckBox::event(mxApp &app, SDL_Event &event) {
  if (!show || pointerLeft(event))
    pressed_ = false;
  if ((event.type != SDL_MOUSEBUTTONDOWN && event.type != SDL_MOUSEBUTTONUP) ||
      event.button.button != SDL_BUTTON_LEFT)
    return false;

  const SDL_Point point{static_cast<int>(event.button.x), static_cast<int>(event.button.y)};
  if (event.type == SDL_MOUSEBUTTONDOWN) {
    pressed_ = hit(app, point);
    return pressed_;
  }
  const bool clicked = std::exchange(pressed_, false) && hit(app, point);
  if (clicked)
    changeValue(app, event, !value());
  return clicked;
}

Slider::Slider(Window &window, SDL_Rect geometry, int minimum, int maximum, int value)
    : ValueControl(window, geometry, minimum, maximum, value) {
  if (geometry.w <= sliderThumbWidth || geometry.h < 8)
    throw std::invalid_argument("MasterX slider requires at least 13 by 8 pixels");
}

void Slider::draw(mxApp &app) {
  if (!show)
    return;
  const auto rect = bounds();
  const int travel = rect.w - sliderThumbWidth;
  const SDL_Rect track{rect.x + sliderThumbWidth / 2, rect.y + (rect.h - 4) / 2, travel + 1, 4};
  fillControl(app.ren, track, controlDark);
  drawBevel(app.ren, track, controlDark, controlLight);
  const SDL_Rect thumb{rect.x + positionForValue(travel), rect.y, sliderThumbWidth, rect.h};
  fillControl(app.ren, thumb, dragging_ ? controlAccent : controlFace);
  drawBevel(app.ren, thumb, controlLight, controlDark);
}

void Slider::moveTo(mxApp &app, SDL_Event &event, int x) {
  const auto rect = bounds();
  changeValue(app, event, valueAtPosition(x - rect.x - sliderThumbWidth / 2,
                                         rect.w - sliderThumbWidth));
}

bool Slider::event(mxApp &app, SDL_Event &event) {
  if (!show || pointerLeft(event)) {
    dragging_ = false;
    return false;
  }
  if (event.type == SDL_MOUSEMOTION) {
    dragging_ = dragging_ && (event.motion.state & SDL_BUTTON_LMASK);
    if (dragging_)
      moveTo(app, event, static_cast<int>(event.motion.x));
    return dragging_;
  }
  if ((event.type != SDL_MOUSEBUTTONDOWN && event.type != SDL_MOUSEBUTTONUP) ||
      event.button.button != SDL_BUTTON_LEFT)
    return false;

  const SDL_Point point{static_cast<int>(event.button.x), static_cast<int>(event.button.y)};
  if (event.type == SDL_MOUSEBUTTONDOWN) {
    dragging_ = hit(app, point);
    if (!dragging_)
      return false;
  } else if (!std::exchange(dragging_, false)) {
    return false;
  }
  moveTo(app, event, point.x);
  return true;
}

ProgressBar::ProgressBar(Window &window, SDL_Rect geometry, int minimum, int maximum, int value)
    : ValueControl(window, geometry, minimum, maximum, value) {
  if (geometry.w < 3 || geometry.h < 3)
    throw std::invalid_argument("MasterX progress bar requires at least 3 by 3 pixels");
}

void ProgressBar::draw(mxApp &app) {
  if (!show)
    return;
  const auto rect = bounds();
  fillControl(app.ren, rect, controlFace);
  drawBevel(app.ren, rect, controlDark, controlLight);
  const SDL_Rect progress{rect.x + 1, rect.y + 1, positionForValue(rect.w - 2), rect.h - 2};
  if (progress.w > 0)
    fillControl(app.ren, progress, controlAccent);
}

Image::Image(mxApp &app) : x(0), y(0), w(0), h(0), image(nullptr) {}

Image::~Image() {
  if (image) {
    SDL_DestroyTexture(image);
  }
}

void Image::setWindowPos(int x, int y) {
  wx = x;
  wy = y;
}

void Image::draw(mxApp &app) {

  if (!show)
    return;

  if (image) {
    int dw = w, dh = h;
    if (w == 0 || h == 0) {
      dw = sw;
      dh = sh;
    }
    SDL_Rect rc = {x + wx, y + wy + kTitleBarHeight, dw, dh};
    SDL_RenderCopy(app.ren, image, (use_rect == true) ? &src : nullptr, &rc);
  }
}

void Image::getRect(SDL_Rect &rc) {
  rc.x = x;
  rc.y = y;
  rc.w = w;
  rc.h = h;
}

bool Image::event(mxApp &app, SDL_Event &e) {
  if (show == false)
    return false;
  int cx = x + wx;
  int cy = y + wy + kTitleBarHeight;
  if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
    int mouseX = static_cast<int>(e.button.x);
    int mouseY = static_cast<int>(e.button.y);
    if (mouseX >= cx && mouseX <= cx + w && mouseY >= cy && mouseY <= cy + h) {
      if (callback && parent) {
        return callback(app, parent, e);
      }
      return true;
    }
  }
  return false;
}

void Image::create(mxApp &app, Window *window, const std::string &path, int x,
                   int y) {
  image = loadTexture(app, path, sw, sh);
  parent = window;
  this->x = x;
  this->y = y;
  w = sw;
  h = sh;
}

void Image::setSourceRect(int x, int y, int w, int h) {
  src.x = x;
  src.y = y;
  src.w = w;
  src.h = h;
  use_rect = true;
}

void Image::setGeometry(int x, int y, int w, int h) {
  this->x = x;
  this->y = y;
  this->w = w;
  this->h = h;
}

void Image::resizeWindow(int w, int h) { setGeometry(x, y, w, h); }
} // namespace mx
