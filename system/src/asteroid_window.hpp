/**
 * @file asteroid_window.hpp
 * @brief Declares asteroid window functionality for the MasterX project.
 */
#ifndef __ASTER__H_
#define __ASTER__H_

#include "mx_window.hpp"

namespace mx {
/** @brief Runs the Asteroids ship, projectiles, and asteroid updates. */
class AsteroidsWindow : public Window {
public:
  /** @brief Constructs the Asteroids game window and its initial game state. */
  AsteroidsWindow(mxApp &app);
  /** @brief Releases resources held by the asteroids window object. */
  virtual ~AsteroidsWindow();

  /** @brief Renders this object with the application renderer. */
  virtual void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  virtual bool event(mxApp &app, SDL_Event &e) override;
  /** @brief Updates the layout after a screen resize. */
  virtual void screenResize(int w, int h) override;
  /** @brief Resets the board, score, and other game state for a new game. */
  void newGame();

private:
  TickCount lastUpdate = SDL_GetTicks();
  TickCount lastFireTime = 0;
  /** @brief Represents the asteroid component. */
  struct Asteroid {
    float x, y;
    float dx, dy;
    float radius;
  };

  /** @brief Represents the bullet component. */
  struct Bullet {
    float x, y;
    float dx, dy;
  };

  /** @brief Represents the ship component. */
  struct Ship {
    float x, y;
    float angle;
    float speed;
  };

  Ship ship;
  std::vector<Asteroid> asteroids;
  std::vector<Bullet> bullets;

  int lives = 3;
  int score = 0;

  /** @brief Resets ship. */
  void resetShip();
  /** @brief Checks ship collision. */
  void checkShipCollision();
  /** @brief Adds an asteroid to the active game. */
  void spawnAsteroid();
  /** @brief Updates asteroids. */
  void updateAsteroids();
  /** @brief Updates bullets. */
  void updateBullets();
  /** @brief Updates ship. */
  void updateShip();
  /** @brief Renders ship. */
  void drawShip(SDL_Renderer *renderer, int x, int y, float angle);
  /** @brief Renders asteroids. */
  void drawAsteroids(SDL_Renderer *renderer);
  /** @brief Renders bullets. */
  void drawBullets(SDL_Renderer *renderer);
  /** @brief Creates a projectile at the player or ship position. */
  void fireBullet();
  /** @brief Renders circle. */
  void draw_circle(SDL_Renderer *renderer, int center_x, int center_y,
                   int radius);
  SDL_Texture *screen = nullptr;
};
} // namespace mx

#endif