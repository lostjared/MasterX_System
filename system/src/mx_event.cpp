#include "mx_event.hpp"
#include "mx_menu.hpp"
#include "mx_window.hpp"
#include <vector>

namespace mx {

bool EventHandler::pumpEvent(SDL_Event &e) {
  // Modal dialogs own input within their workspace. The SystemBar still
  // handles switching dimensions before events reach this handler.
  if (auto *window = modalWindow()) {
    window->event(app_, e);
    return true;
  }
  Window *chk = nullptr;
  if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
    const int x = static_cast<int>(e.button.x);
    const int y = static_cast<int>(e.button.y);
    chk = checkWindowClick(x, y);
  }

  Window *win = currentWindow();

  // Pointer interaction follows the window under the cursor. Keep keyboard
  // focus unchanged so hover and clicks work like links in a browser.
  if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONUP) {
    const int x = e.type == SDL_MOUSEMOTION ? static_cast<int>(e.motion.x)
                                             : static_cast<int>(e.button.x);
    const int y = e.type == SDL_MOUSEMOTION ? static_cast<int>(e.motion.y)
                                             : static_cast<int>(e.button.y);
    if (auto *underPointer = checkWindowClick(x, y)) {
      if (underPointer->menu.event(app_, e))
        return true;
      return underPointer->event(app_, e);
    }
  }

  if (win && win->menu.event(app_, e))
    return true;
  if (chk && chk != win) {
    if (win)
      win->menu.hide();
    setFocus(chk);
    return chk->event(app_, e);
  }
  return win && win->event(app_, e);
}

void EventHandler::removeWindow(Window *window) {
  for (auto it = window_stack.begin(); it != window_stack.end(); ++it) {
    Window *win = *it;
    if (win == window) {
      mx::system_out << "MasterX: Removing Window: " << window->title << "\n";
      window_stack.erase(it);
      if (!window_stack.empty()) {
        setFocus(window_stack.back());
      } else {
        clearFocus();
      }
      return;
    }
  }
}
void EventHandler::setNextVisible() {
  for (auto it = window_stack.rbegin(); it != window_stack.rend(); ++it) {
    Window *win = *it;
    if (win->isVisible()) {
      setFocus(win);
      return;
    }
  }
}

bool EventHandler::allHidden() const {
  for (auto &i : window_stack) {
    if (i->isVisible() == true)
      return false;
  }
  return true;
}

void EventHandler::sendDrawMessage() {
  auto *dialog = modalWindow();
  for (auto *window : window_stack) {
    if (window && window != dialog)
      window->draw(app_);
  }
  if (dialog) {
    dialog->draw(app_);
    dialog->menu.draw(app_);
  } else if (!window_stack.empty() && !allHidden() && window_stack[cur_focus]) {
    window_stack[cur_focus]->menu.draw(app_);
  }
}

Window *EventHandler::checkWindowClick(int x, int y) {
  for (auto it = window_stack.rbegin(); it != window_stack.rend(); ++it) {
    Window *window = *it;
    if (window->isDraw() && window->isPointInside(x, y)) {
      return window;
    }
  }
  return nullptr;
}

void EventHandler::setFocus(int index) {
  if (index >= 0 && static_cast<size_t>(index) < window_stack.size())
    cur_focus = static_cast<size_t>(index);
}

void EventHandler::setFocus(Window *window) {
  auto it = std::find(window_stack.begin(), window_stack.end(), window);
  if (it != window_stack.end()) {
    window_stack.erase(it);
    window_stack.push_back(window);
    cur_focus = window_stack.size() - 1;
  }
}

void EventHandler::clearFocus() {
  if (window_stack.empty()) {
    cur_focus = 0;
  }
}

Window *EventHandler::modalWindow() const {
  for (auto it = window_stack.rbegin(); it != window_stack.rend(); ++it) {
    if ((*it)->isModal() && (*it)->isDraw())
      return *it;
  }
  return nullptr;
}

Window *EventHandler::currentWindow() {
  if (!window_stack.empty()) {
    return window_stack.back();
  }
  return nullptr;
}

void EventHandler::addWindow(Window *window) {
  if (window != nullptr)
    window_stack.push_back(window);
}
} // namespace mx
