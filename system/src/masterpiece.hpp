/**
 * @file masterpiece.hpp
 * @brief Declares masterpiece functionality for the MasterX project.
 */
#ifndef __MASTERPIECE__H_
#define __MASTERPIECE__H_

#include "dimension.hpp"
#include "mx_window.hpp"
#include "window.hpp"

namespace mx {

/** @brief Represents the master piece component. */
class MasterPiece : public Window {
public:
  /** @brief Constructs the main desktop screen and its controls. */
  MasterPiece(mxApp &);
  /** @brief Releases resources held by the master piece object. */
  virtual ~MasterPiece();
  /** @brief Handles an SDL event and reports whether it was consumed. */
  virtual bool event(mxApp &app, SDL_Event &e) override;
  /** @brief Renders this object with the application renderer. */
  virtual void draw(mxApp &app) override;
  /** @brief Responds when the window becomes active. */
  virtual void activate() override;
  /** @brief Updates the layout after a screen resize. */
  virtual void screenResize(int w, int h) override;
  /** @brief Resets the board, score, and other game state for a new game. */
  void newGame();
  /** @brief Resets game. */
  void resetGame();
  /** @brief Sets screen. */
  void setScreen(int scr);

private:
  /** @brief Loads gfx. */
  void load_gfx(mxApp &);
  /** @brief Releases graphics resources held by this component. */
  void release_gfx();
  /** @brief Renders intro. */
  void draw_intro(mxApp &);
  /** @brief Renders start. */
  void draw_start(mxApp &);
  /** @brief Renders game. */
  void draw_game(mxApp &);
  /** @brief Renders credits. */
  void draw_credits(mxApp &);
  /** @brief Renders options. */
  void draw_options(mxApp &);
  int cur_screen = 0;
  SDL_Texture *draw_tex = 0, *logo = 0, *start = 0, *cursor = 0, *gamebg = 0,
              *blocks[12] = {0}, *alien = 0;
  TickCount startTime = 0;
  TickCount waitTime = 3000;
  int cursor_pos = 0;
  TickCount startTime2 = 0;
  TickCount waitTime2 = 1000;
  bool show_cursor = false;

  /** @brief Represents the tile matrix component. */
  class TileMatrix {
  public:
    /** @brief Represents the game data component. */
    struct GameData {
      unsigned long score;
      int lines;
      int speed;
      int lineamt;
      int linenum = 0;

      bool game_is_over = false;

      /** @brief Ends the current game and records its final state. */
      void gameover() { game_is_over = true; }

      /** @brief Reports whether game over. */
      bool isGameOver() const { return game_is_over; }

      /** @brief Constructs the state shared by the current game. */
      GameData() { newgame(); }

      /** @brief Resets the board, score, and other game state for a new game. */
      void newgame() {
        score = 0;
        lines = 0;
        speed = 1500;
        lineamt = 0;
        game_is_over = false;
      }

      /** @brief Adds line. */
      void addline() {
        lines++;
        score += 6;
        lineamt++;

        if (lineamt >= linenum) {
          lineamt = 0;
          speed -= 101;
          if (speed < 100) {
            speed = 100;
          }
        }
      }
    };

    /** @brief Represents the game block component. */
    struct GameBlock {

      /** @brief Represents the color component. */
      struct Color {
        int c1, c2, c3;

        /** @brief Generates a random display color. */
        void randcolor() {
          c1 = rand() % 10;
          c2 = rand() % 10;
          c3 = rand() % 10;
          if (c1 == 0) {
            c1++;
          }
          if (c2 == 0) {
            c2++;
          }
          if (c3 == 0) {
            c3++;
          }

          if (c1 == c2 && c1 == c3) {
            /** @brief Generates a random display color. */
            randcolor();
            return;
          }
        }

        /** @brief Copies color. */
        void copycolor(Color *c) {
          c1 = c->c1;
          c2 = c->c2;
          c3 = c->c3;
        }

        /** @brief Shifts a color channel for a visual effect. */
        void shiftcolor(bool dir) {
          int ic1 = c1, ic2 = c2, ic3 = c3;

          if (dir) {
            c1 = ic3;
            c2 = ic1;
            c3 = ic2;
          } else {
            c1 = ic2;
            c2 = ic3;
            c3 = ic1;
          }
        }
      };

      Color color;
      Color nextcolor;
      int x = 3, y = 0;

      /** @brief Constructs a block used by the game board. */
      GameBlock() {
        color.randcolor();
        nextcolor.randcolor();
      }

      /** @brief Advances to the next game block. */
      void NextBlock() {
        color.copycolor(&nextcolor);
        nextcolor.randcolor();
        x = 3;
        y = 0;
      }

      /** @brief Moves down for this component. */
      void MoveDown() {
        if (y + 2 < 16) {
          y++;
        }
      }

      /** @brief Moves left for this component. */
      void MoveLeft() {
        if (x > 0) {
          x--;
        }
      }

      /** @brief Moves right for this component. */
      void MoveRight() {
        if (x < 7) {
          x++;
        }
      }
    };

    GameData Game;
    GameBlock block;
    int Tiles[17][8]; // BR removed, strictly 17x8 bounds

    /** @brief Clears tiles. */
    void cleartiles() {
      for (int i = 0; i < 17; i++) {
        for (int j = 0; j < 8; j++) {
          Tiles[i][j] = 0;
        }
      }
    }

    /** @brief Initializes the matrix effect resources. */
    void init_matrix() {
      /** @brief Clears tiles. */
      cleartiles();
      Game.newgame();
      block.NextBlock();
    }

    /** @brief Sets block. */
    void setblock() {
      if (block.y <= 0) {
        Game.gameover();
      }

      if (block.y < 15) { // Ensuring block.y + 2 stays within bounds
        Tiles[block.y][block.x] = block.color.c1;
        Tiles[block.y + 1][block.x] = block.color.c2;
        Tiles[block.y + 2][block.x] = block.color.c3;
        block.NextBlock();
      }
    }

    /** @brief Constructs the tile grid used by the game. */
    TileMatrix() { cleartiles(); }

    /** @brief Updates the active blocks on the game board. */
    void ProccessBlocks() {
      for (int z = 0; z < 8; z++) {
        for (int i = 0; i < 16; i++) {
          if (Tiles[i][z] != 0 && Tiles[i + 1][z] == 0) {
            Tiles[i + 1][z] = Tiles[i][z];
            Tiles[i][z] = 0;
          }
        }
      }
    }

    /** @brief Clears blocks. */
    void clearBlocks() {
      for (int z = 0; z < 8; z++) {
        for (int i = 0; i < 17; i++) {
          if (Tiles[i][z] == -1) {
            Tiles[i][z] = 0;
          }
        }
      }
    }
  };

  TileMatrix matrix;
  /** @brief Processes one block in the game update. */
  void blockProc();
};

} // namespace mx

#endif
