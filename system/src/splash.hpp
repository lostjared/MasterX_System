#ifndef _SPLASH_H_
#define _SPLASH_H_

#include "window.hpp"

namespace mx {

class Splash : public Screen {
public:
  Splash(mxApp &app);
  virtual ~Splash();
  virtual void draw(mx::mxApp &app) override;
  virtual bool event(mxApp &app, SDL_Event &e) override;

private:
  SDL_Texture *bg = nullptr;
  SDL_Texture *title = nullptr;
  unsigned int shader = 0;
  decltype(SDL_GetTicks()) started = 0;
};

} // namespace mx

#endif
