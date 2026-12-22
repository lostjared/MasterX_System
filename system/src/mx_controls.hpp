/**
 * @file mx_controls.hpp
 * @brief Declares mx controls functionality for the MasterX project.
 */
#ifndef __MX_CONTROLS__H_
#define __MX_CONTROLS__H_

#include "mx_abstract_control.hpp"
#include "window.hpp"
#include <chrono>
#include <optional>

namespace mx {

extern bool cursor_shown;
extern bool cursor_handled;

/** @brief Displays text inside a window. */
class Label : public Control {
public:
  /** @brief Constructs a text label control. */
  Label(mxApp &app);
  /** @brief Releases resources held by the label object. */
  virtual ~Label();
  /** @brief Renders this object with the application renderer. */
  virtual void draw(mxApp &app) override;
  /** @brief Sets window pos. */
  virtual void setWindowPos(int xx, int yy) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  virtual bool event(mxApp &app, SDL_Event &e) override;
  /** @brief Creates and configures the object. */
  void create(Window *parent, const std::string &text, SDL_Color col, int x,
              int y);
  /** @brief Creates multi. */
  void create_multi(Window *parent, std::vector<std::string> &t, SDL_Color col,
                    int xx, int yy);
  /** @brief Loads font. */
  void loadFont(const std::string &name, int size);
  /** @brief Sets text. */
  void setText(const std::string &text, SDL_Color color);
  /** @brief Sets color. */
  void setColor(SDL_Color color) { color_ = color; }
  /** @brief Returns the current drawing or text color. */
  SDL_Color color() const { return color_; }
  /** @brief Sets multi line. */
  void setMultiLine(std::vector<std::string> &v);
  /** @brief Sets geometry. */
  void setGeometry(int xx, int yy);
  /** @brief Returns the current on-screen position. */
  SDL_Point position() const { return {x, y}; }
  /** @brief Returns the vertical position of the next text line. */
  int nextLineY() const;
  /** @brief Enables or disables link behavior on this label. */
  void linkMode(bool m);
  /** @brief Sets centered. */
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

/** @brief Handles pointer interaction for a clickable window control. */
class Button : public Control {
public:
  /** @brief Constructs a clickable button control. */
  Button(mxApp &app);
  /** @brief Releases resources held by the button object. */
  virtual ~Button();
  /** @brief Renders this object with the application renderer. */
  virtual void draw(mxApp &app) override;
  /** @brief Sets window pos. */
  virtual void setWindowPos(int xx, int yy) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  virtual bool event(mxApp &app, SDL_Event &e) override;
  /** @brief Creates and configures the object. */
  void create(Window *parent, const std::string &text, int x, int y, int w,
              int h);
  /** @brief Sets text. */
  void setText(const std::string &t);
  /** @brief Sets geometry. */
  void setGeometry(int xx, int yy, int ww, int hh);
  /** @brief Returns the position and size of the control. */
  SDL_Rect geometry() const { return {x, y, w, h}; }

private:
  /** @brief Returns the control rectangle in window coordinates. */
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

/** @brief Displays clickable text that invokes a link action. */
class Hyperlink final : public Control {
public:
  /** @brief Configures this text control to respond as a link. */
  explicit Hyperlink(mxApp &app);
  /** @brief Releases resources held by the hyperlink object. */
  ~Hyperlink() override;
  /** @brief Creates and configures the object. */
  void create(Window *parent, std::string text, std::string url, int x, int y);
  /** @brief Sets font size. */
  void setFontSize(int size);
  /** @brief Renders this object with the application renderer. */
  void draw(mxApp &app) override;
  /** @brief Sets window pos. */
  void setWindowPos(int x, int y) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  bool event(mxApp &app, SDL_Event &event) override;
  /** @brief Returns the current on-screen position. */
  SDL_Point position() const { return {x_, precedingLabel_ ? precedingLabel_->nextLineY() : y_}; }
  /** @brief Sets centered. */
  void setCentered(bool centered) { centered_ = centered; }
  // The label and link are owned by the same window.
  /** @brief Inserts an item after the specified entry. */
  void placeAfter(const Label &label) { precedingLabel_ = &label; }

private:
  /** @brief Returns the control rectangle in window coordinates. */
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

/** @brief Represents the value control component. */
class ValueControl : public Control {
public:
  /** @brief Returns the current value of this control. */
  int value() const { return value_; }
  /** @brief Sets value. */
  void setValue(int value);
  /** @brief Sets window pos. */
  void setWindowPos(int, int) override {}

protected:
  /** @brief Constructs a control that holds a numeric value. */
  ValueControl(Window &window, SDL_Rect geometry, int minimum, int maximum, int value);
  /** @brief Returns the control rectangle in window coordinates. */
  SDL_Rect bounds() const;
  /** @brief Reports whether a point intersects this control. */
  bool hit(const mxApp &app, SDL_Point point) const;
  /** @brief Converts a slider value to its on-screen position. */
  int positionForValue(int extent) const;
  /** @brief Updates the control value and notifies its callback. */
  void changeValue(mxApp &app, SDL_Event &event, int value);
  /** @brief Converts a pointer position to a slider value. */
  int valueAtPosition(int position, int extent) const;

private:
  SDL_Rect geometry_;
  int minimum_, maximum_, value_;
};

/** @brief Represents the check box component. */
class CheckBox final : public ValueControl {
public:
  /** @brief Checks box for this component. */
  CheckBox(Window &window, SDL_Rect geometry, std::string text, bool checked);
  /** @brief Renders this object with the application renderer. */
  void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  bool event(mxApp &app, SDL_Event &event) override;
  /** @brief Sets text. */
  void setText(std::string text);

private:
  std::string text_;
  std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> label_{nullptr, SDL_DestroyTexture};
  bool pressed_ = false;
};

/** @brief Lets the user choose a numeric value by dragging a control. */
class Slider final : public ValueControl {
public:
  /** @brief Constructs a control for choosing a value from a range. */
  Slider(Window &window, SDL_Rect geometry, int minimum, int maximum, int value);
  /** @brief Renders this object with the application renderer. */
  void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  bool event(mxApp &app, SDL_Event &event) override;

private:
  /** @brief Moves to for this component. */
  void moveTo(mxApp &app, SDL_Event &event, int x);
  bool dragging_ = false;
};

/** @brief Displays progress through a bounded task. */
class ProgressBar final : public ValueControl {
public:
  /** @brief Constructs a control that displays progress. */
  ProgressBar(Window &window, SDL_Rect geometry, int minimum, int maximum, int value);
  /** @brief Renders this object with the application renderer. */
  void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  bool event(mxApp &, SDL_Event &) override { return false; }
};

/** @brief Displays an SDL texture as a window control. */
class Image : public Control {
public:
  /** @brief Constructs an image control backed by an SDL texture. */
  Image(mxApp &app);
  /** @brief Releases resources held by the image object. */
  virtual ~Image();
  /** @brief Renders this object with the application renderer. */
  virtual void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  virtual bool event(mxApp &app, SDL_Event &e) override;
  /** @brief Sets window pos. */
  virtual void setWindowPos(int x, int y) override;
  /** @brief Updates the SDL window and its render target dimensions. */
  virtual void resizeWindow(int w, int h) override;
  /** @brief Creates and configures the object. */
  void create(mxApp &app, Window *parent, const std::string &path, int x,
              int y);
  /** @brief Sets geometry. */
  void setGeometry(int x, int y, int w, int h);
  /** @brief Sets source rect. */
  void setSourceRect(int x, int y, int w, int h);
  /** @brief Sets resize with window. */
  void setResizeWithWindow(bool enabled) { resizeWithWindow_ = enabled; }
  /** @brief Writes the window bounds to the supplied rectangle. */
  void getRect(SDL_Rect &rc);
  /** @brief Sets effect shader. */
  bool setEffectShader(mxApp &app, const std::string &fragment,
                       std::string *diagnostic = nullptr);

private:
  int x = 0, y = 0, w = 0, h = 0;
  SDL_Texture *image;
  int sw = 0, sh = 0;
  int wx = 0, wy = 0;
  bool use_rect = false;
  bool resizeWithWindow_ = true;
  SDL_Rect src = {0};
  unsigned int effectShader = 0;
  std::chrono::steady_clock::time_point effectStarted = std::chrono::steady_clock::now();
};
} // namespace mx

#endif
