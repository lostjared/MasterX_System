/**
 * @file pac_window.hpp
 * @brief Declares pac window functionality for the MasterX project.
 */
#ifndef __PAC_WINDOW_H__
#define __PAC_WINDOW_H__

#include "mx_window.hpp"
#include <memory>
#include <vector>

namespace mx {

class DimensionContainer;
class Dimension;

/** @brief Represents the direction component. */
enum class Direction { DIR_LEFT, DIR_RIGHT, DIR_UP, DIR_DOWN };

/** @brief Runs the Pac game board, player, ghosts, and scoring logic. */
class PacWindow : public mx::Window {
public:
  /** @brief Constructs the Pac game window. */
  PacWindow(mxApp &app);
  /** @brief Releases resources held by the pac window object. */
  virtual ~PacWindow();

  /** @brief Renders this object with the application renderer. */
  virtual void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  virtual bool event(mxApp &app, SDL_Event &e) override;
  /** @brief Updates the layout after a screen resize. */
  virtual void screenResize(int w, int h) override;

  /** @brief Resets the board, score, and other game state for a new game. */
  void newGame();
  /** @brief Advances the game to the next level. */
  void nextLevel();
  /** @brief Resets and initializes all state for a new game. */
  void initializeGame();
  /** @brief Moves player for this component. */
  bool movePlayer(int dx, int dy);
  /** @brief Reports whether all pellets have been collected. */
  bool pelletsEmpty() const;
  /** @brief Runs the main entry point for this component. */
  static void main(mxApp &app, Dimension *dim);

private:
  /** @brief Creates window. */
  static void createWindow(mxApp &app, DimensionContainer &workspace);
  TickCount last = SDL_GetTicks();
  using GameFont = std::unique_ptr<TTF_Font, decltype(&TTF_CloseFont)>;
  GameFont title_font;
  GameFont score_font;
  GameFont label_font;
  GameFont game_over_font;
  using RenderTexture = std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>;
  RenderTexture draw_tex{nullptr, SDL_DestroyTexture};
  RenderTexture board_tex{nullptr, SDL_DestroyTexture};
  RenderTexture game_over_tex{nullptr, SDL_DestroyTexture};
  bool game_over = false;
  int playerX = 0, playerY = 0;
  int previousPlayerX = 0, previousPlayerY = 0;
  std::vector<std::vector<int>> grid;
  std::vector<std::vector<int>> pellet_grid;
  /** @brief Represents the ghost component. */
  struct Ghost {
    int x = 0;
    int y = 0;
    Direction direction = Direction::DIR_LEFT;
    int speed = 0;
    SDL_Color color = {0};
    int previousX = x;
    int previousY = y;
  };
  std::vector<Ghost> ghosts;
  Direction direction = Direction::DIR_RIGHT;
  Direction nextDirection = Direction::DIR_RIGHT;
  Uint32 time_remaining = 0;
  Uint32 score = 0;
  Uint32 lives = 3;
  Uint32 level = 1;
  void resetPlayer();
  void drawBoard(mxApp &app) const;
  void drawGrid(SDL_Renderer *renderer, TickCount now) const;
  void drawHud(mxApp &app) const;
  void drawGameOver(mxApp &app) const;

  /** @brief Advances moving game objects for one update step. */
  void movementLogic();
  /** @brief Creates the starting ghosts for a new game. */
  void initGhosts();
  /** @brief Clears ghosts. */
  void clearGhosts();
  /** @brief Moves ghosts for this component. */
  void moveGhosts();
  /** @brief Resolves collisions between the player and ghosts. */
  void checkCollision();
};

} // namespace mx

#endif
