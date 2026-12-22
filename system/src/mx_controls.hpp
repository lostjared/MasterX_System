#ifndef __MX_CONTROLS__H_
#define __MX_CONTROLS__H_

#include "mx_abstract_control.hpp"
#include "window.hpp"
#include <chrono>
#include <optional>

namespace mx {

extern bool cursor_shown;
extern bool cursor_handled;

class Label : public Control {
public:
  Label(mxApp &app);
  virtual ~Label();
  virtual void draw(mxApp &app) override;
  virtual void setWindowPos(int xx, int yy) override;
  virtual bool event(mxApp &app, SDL_Event &e) override;
  void create(Window *parent, const std::string &text, SDL_Color col, int x,
              int y);
  void create_multi(Window *parent, std::vector<std::string> &t, SDL_Color col,
                    int xx, int yy);
  void loadFont(const std::string &name, int size);
  void setText(const std::string &text, SDL_Color color);
  void setColor(SDL_Color color) { color_ = color; }
  SDL_Color color() const { return color_; }
  void setMultiLine(std::vector<std::string> &v);
  void setGeometry(int xx, int yy);
  SDL_Point position() const { return {x, y}; }
  int nextLineY() const;
  void linkMode(bool m);
  void setCentered(bool centered) { centered_ = centered; }

private:
  mxApp &app_;
  TTF_Font *font_ = nullptr;
  std::string text_;
  int x = 0, y = 0;
  SDL_Color color_ = {0};
  int wx = 0, wy = 0;
  int w = 0, h = 0;
  bool mode = false;
  bool under_ = false;
  bool multi_lined = false;
  bool centered_ = false;
  std::vector<std::string> multi_text;
};

class Button : public Control {
public:
  Button(mxApp &app);
  virtual ~Button();
  virtual void draw(mxApp &app) override;
  virtual void setWindowPos(int xx, int yy) override;
  virtual bool event(mxApp &app, SDL_Event &e) override;
  void create(Window *parent, const std::string &text, int x, int y, int w,
              int h);
  void setText(const std::string &t);
  void setGeometry(int xx, int yy, int ww, int hh);
  SDL_Rect geometry() const { return {x, y, w, h}; }

private:
  SDL_Rect bounds() const { return {x + wx, y + wy, w, h}; }
  std::string text;
  int x = 0, y = 0, w = 0, h = 0;
  int wx = 0, wy = 0;
  bool hover = false;
  bool pressed = false;
  SDL_Color fgColor = {0};
  SDL_Color bgColor = {0};
  SDL_Color hover_fg = {0};
  SDL_Color hover_bg = {0};
  SDL_Color pressed_fg = {0};
  SDL_Color pressed_bg = {0};
  SDL_Color textColor = {0};
};

class Hyperlink final : public Control {
public:
  explicit Hyperlink(mxApp &app);
  ~Hyperlink() override;
  void create(Window *parent, std::string text, std::string url, int x, int y);
  void setFontSize(int size);
  void draw(mxApp &app) override;
  void setWindowPos(int x, int y) override;
  bool event(mxApp &app, SDL_Event &event) override;
  SDL_Point position() const { return {x_, precedingLabel_ ? precedingLabel_->nextLineY() : y_}; }
  void setCentered(bool centered) { centered_ = centered; }
  // The label and link are owned by the same window.
  void placeAfter(const Label &label) { precedingLabel_ = &label; }

private:
  SDL_Rect bounds() const;
  mxApp &app_;
  const Label *precedingLabel_ = nullptr;
  TTF_Font *font_ = nullptr;
  std::string text_;
  std::string url_;
  int x_ = 0, y_ = 0, windowX_ = 0, windowY_ = 0, width_ = 0, height_ = 0;
  bool hovered_ = false;
  bool centered_ = false;
};

class ValueControl : public Control {
public:
  int value() const { return value_; }
  void setValue(int value);
  void setWindowPos(int, int) override {}

protected:
  ValueControl(Window &window, SDL_Rect geometry, int minimum, int maximum, int value);
  SDL_Rect bounds() const;
  bool hit(const mxApp &app, SDL_Point point) const;
  int positionForValue(int extent) const;
  void changeValue(mxApp &app, SDL_Event &event, int value);
  int valueAtPosition(int position, int extent) const;

private:
  SDL_Rect geometry_;
  int minimum_, maximum_, value_;
};

class CheckBox final : public ValueControl {
public:
  CheckBox(Window &window, SDL_Rect geometry, std::string text, bool checked);
  void draw(mxApp &app) override;
  bool event(mxApp &app, SDL_Event &event) override;
  void setText(std::string text);

private:
  std::string text_;
  std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> label_{nullptr, SDL_DestroyTexture};
  bool pressed_ = false;
};

class Slider final : public ValueControl {
public:
  Slider(Window &window, SDL_Rect geometry, int minimum, int maximum, int value);
  void draw(mxApp &app) override;
  bool event(mxApp &app, SDL_Event &event) override;

private:
  void moveTo(mxApp &app, SDL_Event &event, int x);
  bool dragging_ = false;
};

class ProgressBar final : public ValueControl {
public:
  ProgressBar(Window &window, SDL_Rect geometry, int minimum, int maximum, int value);
  void draw(mxApp &app) override;
  bool event(mxApp &, SDL_Event &) override { return false; }
};

class Image : public Control {
public:
  Image(mxApp &app);
  virtual ~Image();
  virtual void draw(mxApp &app) override;
  virtual bool event(mxApp &app, SDL_Event &e) override;
  virtual void setWindowPos(int x, int y) override;
  virtual void resizeWindow(int w, int h) override;
  void create(mxApp &app, Window *parent, const std::string &path, int x,
              int y);
  void setGeometry(int x, int y, int w, int h);
  void setSourceRect(int x, int y, int w, int h);
  void getRect(SDL_Rect &rc);
  bool setEffectShader(mxApp &app, const std::string &fragment,
                       std::string *diagnostic = nullptr);

private:
  int x = 0, y = 0, w = 0, h = 0;
  SDL_Texture *image;
  int sw = 0, sh = 0;
  int wx = 0, wy = 0;
  bool use_rect = false;
  SDL_Rect src = {0};
  unsigned int effectShader = 0;
  std::chrono::steady_clock::time_point effectStarted = std::chrono::steady_clock::now();
};
} // namespace mx

#endif
