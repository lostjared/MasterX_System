/**
 * @file mx_event.hpp
 * @brief Declares mx event functionality for the MasterX project.
 */
#ifndef __MX_EVENT_H_X
#define __MX_EVENT_H_X

#include "window.hpp"

namespace mx {

class Window;

/** @brief Registers callbacks and dispatches desktop input events. */
class EventHandler {
public:
  /** @brief Constructs the object that dispatches registered events. */
  EventHandler(mxApp &app) : app_{app} {}
  /** @brief Polls and dispatches pending SDL events. */
  bool pumpEvent(SDL_Event &e);
  /** @brief Sends draw message. */
  void sendDrawMessage();
  /** @brief Sets focus. */
  void setFocus(int index);
  /** @brief Sets focus. */
  void setFocus(Window *window);
  /** @brief Clears focus. */
  void clearFocus();
  /** @brief Returns the active desktop window. */
  Window *currentWindow();
  /** @brief Constructs a window that blocks interaction with other windows. */
  Window *modalWindow() const;
  /** @brief Adds window. */
  void addWindow(Window *window);
  /** @brief Removes window. */
  void removeWindow(Window *window);
  std::vector<Window *> window_stack;
  /** @brief Checks window click. */
  Window *checkWindowClick(int x, int y);
  /** @brief Reports whether every managed window is hidden. */
  bool allHidden() const;
  /** @brief Sets next visible. */
  void setNextVisible();

private:
  mxApp &app_;
  size_t cur_focus = 0;
};
} // namespace mx

#endif
