/**
 * @file splash.hpp
 * @brief Declares splash functionality for the MasterX project.
 */
#ifndef _SPLASH_H_
#define _SPLASH_H_

#include "window.hpp"

namespace mx {

/** @brief Represents the splash component. */
class Splash : public Screen {
public:
  /** @brief Constructs the startup splash screen. */
  Splash(mxApp &app);
  /** @brief Releases resources held by the splash object. */
  virtual ~Splash();
  /** @brief Renders this object with the application renderer. */
  virtual void draw(mx::mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  virtual bool event(mxApp &app, SDL_Event &e) override;

private:
  SDL_Texture *bg = nullptr;
  SDL_Texture *title = nullptr;
  unsigned int shader = 0;
  decltype(SDL_GetTicks()) started = 0;
};

} // namespace mx

#endif
