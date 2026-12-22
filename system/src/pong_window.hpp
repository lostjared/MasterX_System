/**
 * @file pong_window.hpp
 * @brief Declares pong window functionality for the MasterX project.
 */
#ifndef _PONG_WINDOW_H_
#define _PONG_WINDOW_H_

#include "mx_window.hpp"
#include "window.hpp"

namespace mx {

class Dimension;

/** @brief Runs the Pong paddles, ball, collision, and scoring logic. */
class PongWindow : public Window {
public:
  /** @brief Constructs the Pong game window. */
  PongWindow(mxApp &app);
  /** @brief Releases resources held by the pong window object. */
  virtual ~PongWindow();

  /** @brief Renders this object with the application renderer. */
  virtual void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  virtual bool event(mxApp &app, SDL_Event &e) override;
  /** @brief Updates the layout after a screen resize. */
  virtual void screenResize(int w, int h) override;

  /** @brief Runs the main entry point for this component. */
  static void main(mxApp &app, Dimension *dim);

  /** @brief Resets the board, score, and other game state for a new game. */
  void newGame();
  /** @brief Resets game. */
  void resetGame();

private:
  /** @brief Creates window. */
  static void createWindow(mxApp &app, DimensionContainer &workspace);
  TickCount last = SDL_GetTicks();
  SDL_Texture *draw_tex = nullptr;
  /** @brief Renders game. */
  void drawGame(mxApp &app);
  int ballX = 0;
  int ballY = 0;
  int ballVelX = 0;
  int ballVelY = 0;
  int ballSpeed = 5;
  int playerPaddleX = 0;
  int playerPaddleY = 0;
  int aiPaddleX = 0;
  int aiPaddleY = 0;
  int paddleWidth = 10;
  int paddleHeight = 100;
  int paddleSpeed = 5;
  int aiPaddleSpeed = 4;
  int playerScore = 0;
  int aiScore = 0;
  int windowWidth = 640;
  int windowHeight = 480;
  int ballSize = 5;
};
} // namespace mx

#endif