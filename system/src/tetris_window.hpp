/**
 * @file tetris_window.hpp
 * @brief Declares tetris window functionality for the MasterX project.
 */
#ifndef TETRIS_WINDOW_H
#define TETRIS_WINDOW_H

#include "mx_window.hpp"
#include <cstdlib>
#include <ctime>
#include <vector>

namespace mx {

/** @brief Runs the Tetris board, active piece, collision, and scoring logic. */
class TetrisWindow : public Window {
public:
  /** @brief Constructs the Tetris game window and its board state. */
  TetrisWindow(mxApp &app);
  /** @brief Releases resources held by the tetris window object. */
  virtual ~TetrisWindow() {}
  /** @brief Renders this object with the application renderer. */
  virtual void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  virtual bool event(mxApp &app, SDL_Event &e) override;
  /** @brief Resets game. */
  void resetGame();
  /** @brief Chooses and places a new piece at the top of the Tetris board. */
  void spawnPiece();
  /** @brief Moves the active piece down one board row when space permits. */
  void movePieceDown();
  /** @brief Moves the active piece one column left when space permits. */
  void movePieceLeft();
  /** @brief Moves the active piece one column right when space permits. */
  void movePieceRight();
  /** @brief Rotates the active piece when the rotated shape fits on the board. */
  void rotatePiece();
  /** @brief Moves the active piece to its lowest valid board position. */
  void dropPiece();
  /** @brief Checks collision. */
  bool checkCollision(int newX, int newY,
                      const std::vector<std::vector<int>> &piece);
  /** @brief Copies the landed piece into the board and advances play. */
  void lockPiece();
  /** @brief Clears lines. */
  void clearLines();
  /** @brief Marks the current game as finished. */
  void gameOver();
  /** @brief Updates the layout after a screen resize. */
  virtual void screenResize(int w, int h) override;

private:
  TickCount fallTime = SDL_GetTicks();
  const int rows = 20;
  const int cols = 10;
  std::vector<std::vector<int>> grid;
  std::vector<std::vector<int>> currentPiece;
  std::vector<std::vector<int>> nextPiece;
  int pieceX = 0, pieceY = 0;
  bool isGameOver = false;
  int score = 0;

  /** @brief Returns random piece. */
  std::vector<std::vector<int>> getRandomPiece();
  /** @brief Returns a rotated copy of the supplied piece matrix. */
  std::vector<std::vector<int>>
  rotate(const std::vector<std::vector<int>> &piece);
};

} // namespace mx

#endif
