#ifndef _MSGBOX_H__
#define _MSGBOX_H__

#include "mx_window.hpp"
#include <memory>

namespace mx {

using EventCallbackMsg =
    std::function<bool(mxApp &app, Window *window, int button)>;

class MX_MessageBox : public Window {
public:
  explicit MX_MessageBox(mxApp &app);
  void draw(mxApp &app) override;
  bool event(mxApp &app, SDL_Event &event) override;
  void screenResize(int width, int height) override;

  static void OkMX_MessageBox(mxApp &app, DimensionContainer *dim,
                              const std::string &title, const std::string &text);
  static void OkCancelMX_MessageBox(mxApp &app, DimensionContainer *dim,
                                    const std::string &title, const std::string &text,
                                    EventCallbackMsg callback);

private:
  static void open(mxApp &app, DimensionContainer &workspace, const std::string &title,
                   const std::string &text, EventCallbackMsg callback, bool hasCancel);
  void layout(int width, int height);
  SDL_Rect textArea();
  int maxScroll();
  void dismiss(int button);

  mxApp &app_;
  std::string text_;
  EventCallbackMsg callback_;
  Button *ok_ = nullptr;
  Button *cancel_ = nullptr;
  int buttonHeight_ = 0;
  int scroll_ = 0;
  std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> textTexture_{nullptr, SDL_DestroyTexture};
};

} // namespace mx

#endif
