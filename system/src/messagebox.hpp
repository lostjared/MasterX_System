/**
 * @file messagebox.hpp
 * @brief Declares messagebox functionality for the MasterX project.
 */
#ifndef _MSGBOX_H__
#define _MSGBOX_H__

#include "mx_window.hpp"
#include <array>
#include <memory>

namespace mx {

using EventCallbackMsg =
    std::function<bool(mxApp &app, Window *window, int button)>;

/** @brief Represents the mx message box component. */
class MX_MessageBox : public Window {
public:
  /** @brief Constructs a modal message dialog. */
  explicit MX_MessageBox(mxApp &app);
  /** @brief Renders this object with the application renderer. */
  void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  bool event(mxApp &app, SDL_Event &event) override;
  /** @brief Updates the layout after a screen resize. */
  void screenResize(int width, int height) override;
  /** @brief Allows a window to handle a close request before destruction. */
  bool interceptClose() override;
  /** @brief Reports whether modal. */
  bool isModal() const override { return true; }

  /** @brief Constructs a message dialog with an OK action. */
  static void OkMX_MessageBox(mxApp &app, DimensionContainer *dim,
                              const std::string &title, const std::string &text);
  /** @brief Constructs a message dialog with OK and Cancel actions. */
  static void OkCancelMX_MessageBox(mxApp &app, DimensionContainer *dim,
                                    const std::string &title, const std::string &text,
                                    EventCallbackMsg callback);
  /** @brief Returns or displays the current terminal prompt. */
  static MX_MessageBox *Prompt(mxApp &app, DimensionContainer &workspace,
                              const std::string &title, const std::string &text, bool confirm,
                              EventCallbackMsg callback);

private:
  /** @brief Represents the buttons component. */
  enum class Buttons { ok, okCancel, yesNoCancel };
  /** @brief Opens a file into the editor, or starts an empty buffer if it does not exist. */
  static MX_MessageBox *open(mxApp &app, DimensionContainer &workspace, const std::string &title,
                             const std::string &text, EventCallbackMsg callback, Buttons buttons,
                             int cancelResult);
  /** @brief Calculates positions and sizes for child controls. */
  void layout(int width, int height);
  /** @brief Constructs an editable multiline text control. */
  SDL_Rect textArea();
  /** @brief Returns the largest valid scroll offset. */
  int maxScroll();
  /** @brief Closes the current dialog or popup. */
  void dismiss(int button);

  mxApp &app_;
  std::string text_;
  EventCallbackMsg callback_;
  /** @brief Represents the choice component. */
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
