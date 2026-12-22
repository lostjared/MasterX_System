/**
 * @file sdl_compat.hpp
 * @brief Declares sdl compat functionality for the MasterX project.
 */
#pragma once

#include <memory>
#include <string>

#ifdef MASTERX_SDL3
#define SDL_DISABLE_OLD_NAMES
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

// Event names shared with the SDL2 browser build.
#define SDL_QUIT SDL_EVENT_QUIT
#define SDL_KEYDOWN SDL_EVENT_KEY_DOWN
#define SDL_KEYUP SDL_EVENT_KEY_UP
#define SDL_TEXTINPUT SDL_EVENT_TEXT_INPUT
#define SDL_MOUSEBUTTONDOWN SDL_EVENT_MOUSE_BUTTON_DOWN
#define SDL_MOUSEBUTTONUP SDL_EVENT_MOUSE_BUTTON_UP
#define SDL_MOUSEMOTION SDL_EVENT_MOUSE_MOTION
#define SDL_MOUSEWHEEL SDL_EVENT_MOUSE_WHEEL
#define KMOD_ALT SDL_KMOD_ALT
#define KMOD_CTRL SDL_KMOD_CTRL
#define KMOD_GUI SDL_KMOD_GUI
#define KMOD_SHIFT SDL_KMOD_SHIFT
#define SDLK_a SDLK_A
#define SDLK_c SDLK_C
#define SDLK_d SDLK_D
#define SDLK_e SDLK_E
#define SDLK_k SDLK_K
#define SDLK_n SDLK_N
#define SDLK_o SDLK_O
#define SDLK_s SDLK_S
#define SDLK_v SDLK_V
#define SDLK_x SDLK_X
#define SDLK_y SDLK_Y
#define SDLK_z SDLK_Z
#define SDL_SYSTEM_CURSOR_ARROW SDL_SYSTEM_CURSOR_DEFAULT
#define SDL_SYSTEM_CURSOR_HAND SDL_SYSTEM_CURSOR_POINTER
#define SDL_SYSTEM_CURSOR_SIZENESW SDL_SYSTEM_CURSOR_NESW_RESIZE
#define SDL_SYSTEM_CURSOR_SIZENS SDL_SYSTEM_CURSOR_NS_RESIZE
#define SDL_SYSTEM_CURSOR_SIZENWSE SDL_SYSTEM_CURSOR_NWSE_RESIZE
#define SDL_SYSTEM_CURSOR_SIZEWE SDL_SYSTEM_CURSOR_EW_RESIZE
#define SDL_FreeCursor SDL_DestroyCursor
#define SDL_FreeSurface SDL_DestroySurface
#define SDL_HasIntersection SDL_HasRectIntersection
#define SDL_GL_DeleteContext SDL_GL_DestroyContext
#define SDL_GL_GetDrawableSize SDL_GetWindowSizeInPixels
#else
#include <SDL.h>
#include <SDL_ttf.h>
#endif

namespace mx {

using TickCount = decltype(SDL_GetTicks());

/** @brief Opens font. */
inline TTF_Font *openFont(const char *path, int points) {
#ifdef MASTERX_SDL3
  return TTF_OpenFont(path, static_cast<float>(points));
#else
  return TTF_OpenFont(path, points);
#endif
}

/** @brief Returns the key code associated with this input event. */
inline SDL_Keycode eventKey(const SDL_Event &event) {
#ifdef MASTERX_SDL3
  return event.key.key;
#else
  return event.key.keysym.sym;
#endif
}

/** @brief Returns the modifier flags associated with this key event. */
inline Uint16 eventKeyModifiers(const SDL_Event &event) {
#ifdef MASTERX_SDL3
  return event.key.mod;
#else
  return event.key.keysym.mod;
#endif
}

/** @brief Handles an SDL window resize event. */
inline bool windowResized(const SDL_Event &event) {
#ifdef MASTERX_SDL3
  return event.type == SDL_EVENT_WINDOW_RESIZED;
#else
  return event.type == SDL_WINDOWEVENT &&
         (event.window.event == SDL_WINDOWEVENT_RESIZED ||
          event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED);
#endif
}

/** @brief Clears hover state when the pointer leaves the window. */
inline bool mouseLeftWindow(const SDL_Event &event) {
#ifdef MASTERX_SDL3
  return event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE;
#else
  return event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_LEAVE;
#endif
}

/** @brief Returns mouse position. */
inline void getMousePosition(int *x, int *y) {
#ifdef MASTERX_SDL3
  float mouseX = 0, mouseY = 0;
  SDL_GetMouseState(&mouseX, &mouseY);
  *x = static_cast<int>(mouseX);
  *y = static_cast<int>(mouseY);
#else
  SDL_GetMouseState(x, y);
#endif
}

/** @brief Returns the directory containing the running executable. */
inline std::string executableDirectory() {
#ifdef MASTERX_SDL3
  const char *base = SDL_GetBasePath();
  return base ? base : "";
#else
  const std::unique_ptr<char, decltype(&SDL_free)> base(SDL_GetBasePath(), SDL_free);
  return base ? base.get() : "";
#endif
}

/** @brief Shows cursor. */
inline void showCursor() {
#ifdef MASTERX_SDL3
  SDL_ShowCursor();
#else
  SDL_ShowCursor(SDL_TRUE);
#endif
}

#ifdef MASTERX_SDL3
using IOStream = SDL_IOStream;
/** @brief Opens file. */
inline IOStream *openFile(const char *file, const char *mode) { return SDL_IOFromFile(file, mode); }
/** @brief Reads file. */
inline size_t readFile(IOStream *file, void *buffer, size_t size) { return SDL_ReadIO(file, buffer, size); }
/** @brief Closes file. */
inline void closeFile(IOStream *file) { SDL_CloseIO(file); }
/** @brief Returns the rendered line height of the active font. */
inline int fontHeight(TTF_Font *font) { return TTF_GetFontHeight(font); }
/** @brief Measures the rendered dimensions of the given text. */
inline void textSize(TTF_Font *font, const char *text, int *width, int *height) {
  TTF_GetStringSize(font, text, 0, width, height);
}
/** @brief Creates antialiased text using the requested color. */
inline SDL_Surface *blendedText(TTF_Font *font, const char *text, SDL_Color color) {
  return TTF_RenderText_Blended(font, text, 0, color);
}
/** @brief Creates text without antialiasing. */
inline SDL_Surface *solidText(TTF_Font *font, const char *text, SDL_Color color) {
  return TTF_RenderText_Solid(font, text, 0, color);
}
#else
using IOStream = SDL_RWops;
/** @brief Opens file. */
inline IOStream *openFile(const char *file, const char *mode) { return SDL_RWFromFile(file, mode); }
/** @brief Reads file. */
inline size_t readFile(IOStream *file, void *buffer, size_t size) { return SDL_RWread(file, buffer, 1, size); }
/** @brief Closes file. */
inline void closeFile(IOStream *file) { SDL_RWclose(file); }
/** @brief Returns the rendered line height of the active font. */
inline int fontHeight(TTF_Font *font) { return TTF_FontHeight(font); }
/** @brief Measures the rendered dimensions of the given text. */
inline void textSize(TTF_Font *font, const char *text, int *width, int *height) {
  TTF_SizeUTF8(font, text, width, height);
}
/** @brief Creates antialiased text using the requested color. */
inline SDL_Surface *blendedText(TTF_Font *font, const char *text, SDL_Color color) {
  return TTF_RenderUTF8_Blended(font, text, color);
}
/** @brief Creates text without antialiasing. */
inline SDL_Surface *solidText(TTF_Font *font, const char *text, SDL_Color color) {
  return TTF_RenderText_Solid(font, text, color);
}
#endif
}
