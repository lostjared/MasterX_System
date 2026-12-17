#ifndef _MSGBOX_H__
#define _MSGBOX_H__

#include "mx_window.hpp"
#include <array>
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
  bool interceptClose() override;
  bool isModal() const override { return true; }

  static void OkMX_MessageBox(mxApp &app, DimensionContainer *dim,
                              const std::string &title, const std::string &text);
  static void OkCancelMX_MessageBox(mxApp &app, DimensionContainer *dim,
                                    const std::string &title, const std::string &text,
                                    EventCallbackMsg callback);
  static MX_MessageBox *Prompt(mxApp &app, DimensionContainer &workspace,
                              const std::string &title, const std::string &text, bool confirm,
                              EventCallbackMsg callback);

private:
  enum class Buttons { ok, okCancel, yesNoCancel };
  static MX_MessageBox *open(mxApp &app, DimensionContainer &workspace, const std::string &title,
                             const std::string &text, EventCallbackMsg callback, Buttons buttons,
                             int cancelResult);
  void layout(int width, int height);
  SDL_Rect textArea();
  int maxScroll();
  void dismiss(int button);

  mxApp &app_;
  std::string text_;
  EventCallbackMsg callback_;
  struct Choice {
    Button *button = nullptr;
    const char *label = nullptr;
  };
  std::array<Choice, 3> choices_{};
  int choiceCount_ = 0;
  int cancelResult_ = 2;
  int buttonHeight_ = 0;
  int scroll_ = 0;
  std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> textTexture_{nullptr, SDL_DestroyTexture};
};

} // namespace mx

#endif
