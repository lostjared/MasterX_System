/**
 * @file mx_abstract_control.hpp
 * @brief Declares mx abstract control functionality for the MasterX project.
 */
#ifndef __MX_CONTROL_H_X
#define __MX_CONTROL_H_X

#include "window.hpp"
#include <functional>

namespace mx {

class Window;

using EventCallback =
    std::function<bool(mxApp &app, Window *window, SDL_Event &e)>;
using ResizeCallback = std::function<void(Window *, int, int)>;

/** @brief Defines the drawing and event interface for window controls. */
class Control : public Screen {
public:
  /** @brief Releases resources held by the control object. */
  virtual ~Control() = default;
  /** @brief Sets window pos. */
  virtual void setWindowPos(int x, int y) = 0;
  /** @brief Updates the SDL window and its render target dimensions. */
  virtual void resizeWindow(int w, int h) {
    if (rcallback && parent)
      /** @brief Invokes the registered resize callback. */
      rcallback(parent, w, h);
  }

  /** @brief Sets callback. */
  template <typename F> void setCallback(F callb) { callback = callb; }
  /** @brief Sets resize callback. */
  template <typename F> void setResizeCallback(F callb) { rcallback = callb; }
  Window *parent = nullptr;
  EventCallback callback = nullptr;
  ResizeCallback rcallback = nullptr;
  bool show = true;
  /** @brief Sets show. */
  void setShow(bool s) { show = s; }
};
} // namespace mx

#endif
