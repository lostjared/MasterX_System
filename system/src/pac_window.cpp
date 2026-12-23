#include "pac_window.hpp"
#include "dimension.hpp"
#include "loadpng.hpp"
#include "messagebox.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace mx {
namespace {

constexpr int canvasWidth = 832;
constexpr int canvasHeight = 636;
constexpr int boardX = 28;
constexpr int boardY = 28;
constexpr int tileSize = 20;
constexpr int panelX = 612;
constexpr int panelWidth = 192;
constexpr TickCount stepTime = 100;
constexpr Uint32 powerDuration = 50;

constexpr SDL_Color cabinet{10, 14, 25, 255};
constexpr SDL_Color panel{17, 24, 40, 255};
constexpr SDL_Color border{43, 61, 91, 255};
constexpr SDL_Color ink{238, 245, 255, 255};
constexpr SDL_Color muted{163, 182, 208, 255};
constexpr SDL_Color gold{255, 199, 80, 255};
constexpr SDL_Color mint{98, 245, 205, 255};

using Sprite = std::array<std::string_view, 9>;
using Palette = std::array<SDL_Color, 3>;

// The scout faces right in the sprite. Its front panels open on alternate frames.
constexpr Sprite scoutOpen{
    ".........", "..1111...", ".1222221.", "1222233.1", "12223....",
    "1222233.1", ".1222221.", "..1111...", "........."};
constexpr Sprite scoutClosed{
    ".........", "..1111...", ".1222221.", "122223331", "122233331",
    "122223331", ".1222221.", "..1111...", "........."};
constexpr Sprite sentry{
    "....3....", "..11111..", ".1222221.", "122222221", "123333321",
    "122222221", ".1111111.", "..3...3..", "........."};

void fill(SDL_Renderer *renderer, int x, int y, int w, int h, SDL_Color color) {
  const SDL_Rect rect{x, y, w, h};
  SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
  SDL_RenderFillRect(renderer, &rect);
}

void frame(SDL_Renderer *renderer, const SDL_Rect &rect, SDL_Color color) {
  SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
  SDL_RenderDrawRect(renderer, &rect);
}

SDL_Point heading(Direction direction) {
  switch (direction) {
  case Direction::DIR_LEFT: return {-1, 0};
  case Direction::DIR_RIGHT: return {1, 0};
  case Direction::DIR_UP: return {0, -1};
  case Direction::DIR_DOWN: return {0, 1};
  }
  return {1, 0};
}

void drawSprite(SDL_Renderer *renderer, SDL_Point center, const Sprite &sprite,
                const Palette &colors, SDL_Point facing = {1, 0}) {
  constexpr int scale = 2;
  constexpr int middle = 4;
  for (int y = 0; y < static_cast<int>(sprite.size()); ++y) {
    const auto row = sprite[y];
    int start = 0;
    while (start < static_cast<int>(row.size())) {
      const char pixel = row[start];
      int end = start + 1;
      while (end < static_cast<int>(row.size()) && row[end] == pixel)
        ++end;
      if (pixel != '.') {
        const int u = (start - middle) * scale;
        const int v = (y - middle) * scale;
        const int dx = (end - start - 1) * scale * facing.x;
        const int dy = (end - start - 1) * scale * facing.y;
        fill(renderer, center.x + u * facing.x - v * facing.y + std::min(0, dx) - 1,
             center.y + u * facing.y + v * facing.x + std::min(0, dy) - 1,
             std::abs(dx) + scale, std::abs(dy) + scale, colors[pixel - '1']);
      }
      start = end;
    }
  }
}

SDL_Point cellCenter(int x, int y) {
  return {boardX + x * tileSize + tileSize / 2,
          boardY + y * tileSize + tileSize / 2};
}

SDL_Point movingCenter(int fromX, int fromY, int toX, int toY, float progress) {
  const auto from = cellCenter(fromX, fromY);
  const auto to = cellCenter(toX, toY);
  return {static_cast<int>(std::lround(std::lerp(from.x, to.x, progress))),
          static_cast<int>(std::lround(std::lerp(from.y, to.y, progress)))};
}

void diamond(SDL_Renderer *renderer, SDL_Point center, int radius, SDL_Color color) {
  for (int y = -radius; y <= radius; ++y) {
    const int span = radius - std::abs(y);
    fill(renderer, center.x - span, center.y + y, 2 * span + 1, 1, color);
  }
}

} // namespace

PacWindow::PacWindow(mxApp &app)
    : Window(app),
      title_font(mx::openFont(getPath("fonts/Nunito-ExtraBold.ttf").c_str(), 30), TTF_CloseFont),
      score_font(mx::openFont(getPath("fonts/jetbrainsmono.ttf").c_str(), 26), TTF_CloseFont),
      label_font(mx::openFont(getPath("fonts/jetbrainsmono.ttf").c_str(), 14), TTF_CloseFont),
      game_over_font(mx::openFont(getPath("fonts/Nunito-ExtraBold.ttf").c_str(), 44), TTF_CloseFont) {
  if (!title_font || !score_font || !label_font || !game_over_font)
    mx::system_err << "MasterX System: Could not load PacAttack fonts.\n";
  const auto gameOverPath = getPath("images/pacgameover.png");
  const std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> artwork(
      LoadPNG(gameOverPath.c_str()), SDL_FreeSurface);
  if (artwork)
    game_over_tex.reset(SDL_CreateTextureFromSurface(app.ren, artwork.get()));
  if (!game_over_tex)
    mx::system_err << "MasterX System: Could not load PacAttack artwork: " << gameOverPath << '\n';
  draw_tex.reset(SDL_CreateTexture(app.ren, SDL_PIXELFORMAT_RGBA8888,
                                  SDL_TEXTUREACCESS_TARGET, canvasWidth, canvasHeight));
  if (!draw_tex) {
    mx::system_err << "MasterX System: Error creating texture in PacAttack.\n";
  }
  newGame();
  board_tex.reset(SDL_CreateTexture(app.ren, SDL_PIXELFORMAT_RGBA8888,
                                   SDL_TEXTUREACCESS_TARGET, canvasWidth, canvasHeight));
  if (board_tex) {
    auto *target = SDL_GetRenderTarget(app.ren);
    SDL_SetRenderTarget(app.ren, board_tex.get());
    drawBoard(app);
    SDL_SetRenderTarget(app.ren, target);
  }
}

PacWindow::~PacWindow() = default;

void PacWindow::initializeGame() {
  grid.clear();
  pellet_grid.clear();
  static const std::vector<std::vector<int>> cgrid{
      {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
       1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
      {1, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 1},
      {1, 0, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1,
       1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 1},
      {1, 0, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1,
       1, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 1, 0, 1},
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1,
       1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1},
      {1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1,
       1, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1},
      {1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1},
      {1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1,
       1, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1},
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1,
       1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
       1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1},
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
       1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1},
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
       1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1},
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 0, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1,
       1, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 1, 0, 1},
      {1, 0, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1,
       1, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 1, 0, 1},
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1,
       1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1},
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1,
       1, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1},
      {1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1},
      {1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1,
       1, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1},
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1,
       1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
       1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1},
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
       1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}};

  static const std::vector<std::vector<int>> cpellet_grid{
      {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
       1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
      {1, 2, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 2, 1},
      {1, 0, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1,
       1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 1},
      {1, 0, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1,
       1, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 1, 0, 1},
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1,
       1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1},
      {1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1,
       1, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1},
      {1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1},
      {1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1,
       1, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1},
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1,
       1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
       1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1},
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
       1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1},
      {1, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1},
      {1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
       1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1},
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 0, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1,
       1, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 1, 0, 1},
      {1, 0, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1,
       1, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 1, 0, 1},
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1,
       1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1},
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1,
       1, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1},
      {1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1},
      {1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1,
       1, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1},
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1,
       1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
      {1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
       1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1},
      {1, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1},
      {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
       1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}};

  grid = cgrid;
  pellet_grid = cpellet_grid;
  clearGhosts();
  initGhosts();
}

bool PacWindow::pelletsEmpty() const {

  for (const auto &i : pellet_grid) {
    for (const auto &z : i) {
      if (z == 0 || z == 2)
        return false;
    }
  }
  return true;
}

void PacWindow::draw(mxApp &app) {
  if (!isVisible() || !isDraw())
    return;

  Window::draw(app);
  Window::drawMenubar(app);
  if (!draw_tex)
    return;

  if (!game_over && pelletsEmpty())
    nextLevel();
  const auto now = SDL_GetTicks();
  if (!game_over) {
    if (now - last >= stepTime) {
      previousPlayerX = playerX;
      previousPlayerY = playerY;
      movementLogic();
      last = now;
      if (time_remaining > 0)
        --time_remaining;
    }
    if (!game_over)
      checkCollision();
  }

  auto *target = SDL_GetRenderTarget(app.ren);
  SDL_SetRenderTarget(app.ren, draw_tex.get());
  if (game_over) {
    drawGameOver(app);
  } else {
    if (board_tex)
      SDL_RenderCopy(app.ren, board_tex.get(), nullptr, nullptr);
    else
      drawBoard(app);
    drawGrid(app.ren, now);
    drawHud(app);
  }
  SDL_SetRenderTarget(app.ren, target);

  SDL_Rect client;
  Window::getDrawRect(client);
  if (client.w <= 0 || client.h <= 0)
    return;
  fill(app.ren, client.x, client.y, client.w, client.h, cabinet);
  const auto scale = std::min(static_cast<float>(client.w) / canvasWidth,
                              static_cast<float>(client.h) / canvasHeight);
  const int width = static_cast<int>(canvasWidth * scale);
  const int height = static_cast<int>(canvasHeight * scale);
  const SDL_Rect dest{client.x + (client.w - width) / 2,
                      client.y + (client.h - height) / 2, width, height};
  SDL_RenderCopy(app.ren, draw_tex.get(), nullptr, &dest);
}

void PacWindow::drawBoard(mxApp &app) const {
  auto *renderer = app.ren;
  const int rows = static_cast<int>(grid.size());
  const int columns = static_cast<int>(grid.front().size());
  const int width = columns * tileSize;
  const int height = rows * tileSize;

  fill(renderer, 0, 0, canvasWidth, canvasHeight, cabinet);
  fill(renderer, boardX, boardY, width, height, {18, 28, 58, 255});
  frame(renderer, {boardX - 1, boardY - 1, width + 2, height + 2}, border);
  for (int y = 0; y < rows; ++y) {
    for (int x = 0; x < columns; ++x) {
      if (grid[y][x] != 1)
        fill(renderer, boardX + x * tileSize, boardY + y * tileSize,
             tileSize, tileSize, {5, 9, 19, 255});
    }
  }

  // Draw the maze contours on the wall side of each corridor.
  for (int thickness : {4, 2}) {
    const SDL_Color edge = thickness == 4 ? SDL_Color{31, 52, 102, 255}
                                         : SDL_Color{87, 133, 227, 255};
    for (int y = 1; y < rows - 1; ++y) {
      for (int x = 1; x < columns - 1; ++x) {
        if (grid[y][x] == 1)
          continue;
        const int left = boardX + x * tileSize;
        const int top = boardY + y * tileSize;
        if (grid[y - 1][x] == 1)
          fill(renderer, left, top - thickness, tileSize, thickness, edge);
        if (grid[y + 1][x] == 1)
          fill(renderer, left, top + tileSize, tileSize, thickness, edge);
        if (grid[y][x - 1] == 1)
          fill(renderer, left - thickness, top, thickness, tileSize, edge);
        if (grid[y][x + 1] == 1)
          fill(renderer, left + tileSize, top, thickness, tileSize, edge);
      }
    }
  }

  fill(renderer, panelX, boardY, panelWidth, height, panel);
  frame(renderer, {panelX, boardY, panelWidth, height}, border);
  fill(renderer, panelX + 1, boardY + 1, panelWidth - 2, 3, mint);
  const int textX = panelX + 18;
  for (int y : {110, 258, 352, 510})
    fill(renderer, textX, y, panelWidth - 36, 1, border);
  if (title_font)
    app.font_printText(title_font.get(), textX, 51, "PacAttack", ink);
  if (label_font) {
    app.font_printText(label_font.get(), textX, 128, "SCORE", muted);
    app.font_printText(label_font.get(), textX, 195, "LEVEL", muted);
    app.font_printText(label_font.get(), textX, 276, "LIVES", muted);
    app.font_printText(label_font.get(), textX, 370, "POWER", muted);
    app.font_printText(label_font.get(), textX, 528, "ARROW KEYS", ink);
    app.font_printText(label_font.get(), textX, 550, "Move the scout", muted);
  }
}

void PacWindow::drawGrid(SDL_Renderer *renderer, TickCount now) const {
  const bool pulse = (now / 220) % 2 == 0;
  for (int y = 0; y < static_cast<int>(pellet_grid.size()); ++y) {
    for (int x = 0; x < static_cast<int>(pellet_grid[y].size()); ++x) {
      const auto center = cellCenter(x, y);
      if (pellet_grid[y][x] == 0) {
        fill(renderer, center.x - 1, center.y - 1, 3, 3, {216, 184, 124, 255});
      } else if (pellet_grid[y][x] == 2) {
        diamond(renderer, center, pulse ? 7 : 6, {27, 77, 81, 255});
        diamond(renderer, center, 4, mint);
        fill(renderer, center.x - 1, center.y - 1, 3, 3, ink);
      }
    }
  }

  const bool powered = time_remaining > 0;
  const float progress = game_over ? 1.0f :
      static_cast<float>(std::min(now - last, stepTime)) / stepTime;
  for (const auto &ghost : ghosts) {
    auto center = movingCenter(ghost.previousX, ghost.previousY, ghost.x, ghost.y, progress);
    center.y += static_cast<int>((now / 120) % 2);
    const auto shell = powered ? SDL_Color{91, 118, 161, 255} : ghost.color;
    const Palette colors{{{29, 42, 70, 255}, shell, ink}};
    drawSprite(renderer, center, sentry, colors);
    const auto look = heading(ghost.direction);
    const int eyeY = center.y + look.y;
    fill(renderer, center.x - 4 + look.x, eyeY, 2, 2, cabinet);
    fill(renderer, center.x + 2 + look.x, eyeY, 2, 2, cabinet);
  }

  const SDL_Color playerTrim = powered ? SDL_Color{33, 120, 107, 255}
                                       : SDL_Color{147, 85, 34, 255};
  const Palette playerColors{{playerTrim, powered ? mint : gold, ink}};
  const auto player = movingCenter(previousPlayerX, previousPlayerY, playerX, playerY, progress);
  const bool open = !game_over && (now / 80) % 2 == 0;
  drawSprite(renderer, player, open ? scoutOpen : scoutClosed, playerColors, heading(direction));
}

void PacWindow::drawHud(mxApp &app) const {
  const int textX = panelX + 18;
  if (score_font) {
    app.font_printText(score_font.get(), textX, 147, std::to_string(score), gold);
    app.font_printText(score_font.get(), textX, 214, std::to_string(level), ink);
  }
  const Palette lifeColors{{{147, 85, 34, 255}, gold, ink}};
  for (Uint32 life = 0; life < lives; ++life)
    drawSprite(app.ren, {textX + 9 + static_cast<int>(life) * 27, 310},
               scoutClosed, lifeColors);
  const int barWidth = panelWidth - 36;
  fill(app.ren, textX, 399, barWidth, 6, border);
  if (time_remaining > 0)
    fill(app.ren, textX, 399, static_cast<int>(time_remaining * barWidth / powerDuration), 6, mint);
}

void PacWindow::drawGameOver(mxApp &app) const {
  fill(app.ren, 0, 0, canvasWidth, canvasHeight, cabinet);
  if (game_over_tex)
    SDL_RenderCopy(app.ren, game_over_tex.get(), nullptr, nullptr);

  if (auto *font = game_over_font ? game_over_font.get() : title_font.get()) {
    constexpr auto title = "Game Over you Lose";
    int width = 0, height = 0;
    mx::textSize(font, title, &width, &height);
    const int x = (canvasWidth - width) / 2;
    const int y = (canvasHeight - height) / 2;
    app.font_printText_Solid(font, x, y, title, {255, 255, 255, 255});
    app.font_printText_Solid(font, x + 3, y + 3, title, {175, 0, 175, 255});
  }

  if (label_font) {
    constexpr auto prompt = "Press Enter to restart";
    int width = 0, height = 0;
    mx::textSize(label_font.get(), prompt, &width, &height);
    const int x = (canvasWidth - width) / 2;
    const int y = canvasHeight / 2 + 42;
    fill(app.ren, x - 9, y - 4, width + 18, height + 8, cabinet);
    app.font_printText(label_font.get(), x, y, prompt, ink);
  }
}

void PacWindow::checkCollision() {
  for (auto ghost = ghosts.begin(); ghost != ghosts.end(); ++ghost) {
    if (ghost->x != playerX || ghost->y != playerY)
      continue;
    if (time_remaining > 0) {
      ghosts.erase(ghost);
    } else if (--lives == 0) {
      game_over = true;
    } else {
      clearGhosts();
      initGhosts();
      resetPlayer();
    }
    return;
  }
}

bool PacWindow::event(mxApp &app, SDL_Event &e) {
  if (e.type == SDL_KEYDOWN) {
    switch (mx::eventKey(e)) {
    case SDLK_UP:
      nextDirection = Direction::DIR_UP;
      break;
    case SDLK_DOWN:
      nextDirection = Direction::DIR_DOWN;
      break;
    case SDLK_LEFT:
      nextDirection = Direction::DIR_LEFT;
      break;
    case SDLK_RIGHT:
      nextDirection = Direction::DIR_RIGHT;
      break;
    case SDLK_RETURN:
      if (game_over)
        newGame();
      break;
    }
    return true;
  }
  return Window::event(app, e);
}

bool PacWindow::movePlayer(int dx, int dy) {
  int newX = playerX + dx;
  int newY = playerY + dy;

  if (grid[newY][newX] != 1) {
    playerX = newX;
    playerY = newY;
    if (pellet_grid[playerY][playerX] == 0) {
      pellet_grid[playerY][playerX] = -1;
      score += 1;
    } else if (pellet_grid[playerY][playerX] == 2) {
      pellet_grid[playerY][playerX] = -1;
      time_remaining = powerDuration;
      score += 20;
    }
    return true;
  }
  return false;
}

void PacWindow::movementLogic() {
  moveGhosts();
  checkCollision();
  if (game_over)
    return;

  if (nextDirection != direction) {
    switch (nextDirection) {
    case Direction::DIR_LEFT:
      if (movePlayer(-1, 0)) {
        direction = Direction::DIR_LEFT;
        return;
      }
      break;
    case Direction::DIR_RIGHT:
      if (movePlayer(1, 0)) {
        direction = Direction::DIR_RIGHT;
        return;
      }
      break;
    case Direction::DIR_UP:
      if (movePlayer(0, -1)) {
        direction = Direction::DIR_UP;
        return;
      }
      break;
    case Direction::DIR_DOWN:
      if (movePlayer(0, 1)) {
        direction = Direction::DIR_DOWN;
        return;
      }
      break;
    }
  }
  int dx = 0, dy = 0;

  switch (direction) {
  case Direction::DIR_LEFT:
    dx = -1;
    break;
  case Direction::DIR_RIGHT:
    dx = 1;
    break;
  case Direction::DIR_UP:
    dy = -1;
    break;
  case Direction::DIR_DOWN:
    dy = 1;
    break;
  }

  if (movePlayer(dx, dy)) {
    checkCollision();
    return;
  }
}

void PacWindow::screenResize(int w, int h) {
  Window::screenResize(w, h);
  const int baseWidth = 1280;
  const int baseHeight = 720;
  int screenWidth = w;
  int screenHeight = h;
  float scaleX = static_cast<float>(screenWidth) / baseWidth;
  float scaleY = static_cast<float>(screenHeight) / baseHeight;
  int windowWidth = static_cast<int>(800 * scaleX);
  int windowHeight = static_cast<int>(600 * scaleY);
  int windowPosX = (screenWidth - windowWidth) / 2;
  int windowPosY = (screenHeight - windowHeight) / 2;
  SDL_Rect rc = {windowPosX, windowPosY - 25, windowWidth, windowHeight};
  this->setRect(rc);
}

void PacWindow::main(mxApp &app, Dimension *dim) {
  auto *workspace = dim->createDimension(app, "PacAttack", false, false,
                                          loadTexture(app, "images/pacwall.png"),
                                          loadTexture(app, "images/ghost.png"));
  workspace->setStartupWindows([&app, workspace] {
    createWindow(app, *workspace);
  });
}

void PacWindow::createWindow(mxApp &app, DimensionContainer &workspace) {
  auto window = std::make_unique<PacWindow>(app);
  auto *pac_window = window.get();
  workspace.objects.push_back(std::move(window));
  const int baseWidth = 1280;
  const int baseHeight = 720;
  int screenWidth = app.width;
  int screenHeight = app.height;
  float scaleX = static_cast<float>(screenWidth) / baseWidth;
  float scaleY = static_cast<float>(screenHeight) / baseHeight;
  int windowWidth = static_cast<int>(800 * scaleX);
  int windowHeight = static_cast<int>(600 * scaleY);
  int windowPosX = (screenWidth - windowWidth) / 2;
  int windowPosY = (screenHeight - windowHeight) / 2;
  pac_window->create(&workspace, "PacAttack", windowPosX, windowPosY - 50,
                     windowWidth, windowHeight);
  workspace.events.addWindow(pac_window);
  pac_window->setIcon(loadTexture(app, "images/ghost.png"));
  pac_window->setSystemBar(workspace.system_bar);
  pac_window->setCanResize(false);

  Menu_ID game_id = pac_window->menu.addHeader(create_header("Game"));
  pac_window->menu.addItem(
      game_id, pac_window->menu.addIcon(loadTexture(app, "images/ghost.png")),
      create_menu_item(
          "New Game", [](mxApp &app, Window *win, SDL_Event &e) -> bool {
            auto *game = static_cast<PacWindow *>(win);
            MX_MessageBox::OkCancelMX_MessageBox(
                app, win->dim, "Start a new game?", "Start a new game?",
                [game](mxApp &app, Window *win, int ok) -> bool {
                  if (ok == 1) {
                    game->newGame();
                  }
                  return true;
                });
            return true;
          }));
  Menu_ID help_id = pac_window->menu.addHeader(create_header("Help"));
  pac_window->menu.addItem(
      help_id, pac_window->menu.addIcon(loadTexture(app, "images/ghost.png")),
      create_menu_item(
          "About", [](mxApp &app, Window *win, SDL_Event &e) -> bool {
            MX_MessageBox::OkMX_MessageBox(app, win->dim, "About PacAttack",
                                           "PacAttack created by Jared Bruni");
            return true;
          }));
  pac_window->show(true);
}

void PacWindow::newGame() {
  score = 0;
  lives = 3;
  level = 1;
  direction = nextDirection = Direction::DIR_RIGHT;
  time_remaining = 0;
  initializeGame();
  resetPlayer();
  last = SDL_GetTicks();
  game_over = false;
}

void PacWindow::nextLevel() {
  time_remaining = 0;
  initializeGame();
  resetPlayer();
  last = SDL_GetTicks();
  game_over = false;
  level++;
}

void PacWindow::resetPlayer() {
  previousPlayerX = playerX = 5;
  previousPlayerY = playerY = 5;
}

void PacWindow::initGhosts() {
  Ghost ghost1 = {
      13, 12, Direction::DIR_DOWN, 1, {67, 217, 238, 255}};
  Ghost ghost2 = {
      14, 12, Direction::DIR_DOWN, 1, {245, 99, 111, 255}};
  Ghost ghost3 = {
      13, 8, Direction::DIR_UP, 1, {179, 133, 241, 255}};
  Ghost ghost4 = {
      14, 8, Direction::DIR_UP, 1, {244, 161, 101, 255}};
  ghosts.push_back(ghost1);
  ghosts.push_back(ghost2);
  ghosts.push_back(ghost3);
  ghosts.push_back(ghost4);
}
void PacWindow::clearGhosts() { ghosts.clear(); }

void PacWindow::moveGhosts() {
  for (auto &g : ghosts) {
    g.previousX = g.x;
    g.previousY = g.y;
    int newX = g.x, newY = g.y;

    switch (g.direction) {
    case Direction::DIR_UP:
      newY -= g.speed;
      break;
    case Direction::DIR_DOWN:
      newY += g.speed;
      break;
    case Direction::DIR_LEFT:
      newX -= g.speed;
      break;
    case Direction::DIR_RIGHT:
      newX += g.speed;
      break;
    }

    if (grid[newY][newX] != 1) {
      g.x = newX;
      g.y = newY;
    } else {
      g.direction = static_cast<Direction>(rand() % 4);
    }
  }
}

} // namespace mx
