/**
 * @file mx_render_compat.hpp
 * @brief Declares mx render compat functionality for the MasterX project.
 */
#ifndef MX_RENDER_COMPAT_HPP
#define MX_RENDER_COMPAT_HPP

// Compatibility shim that lets the existing SDL_Render*-shaped code keep
// compiling, while every call is actually serviced by mx::GLContext.
// Include AFTER <SDL.h>.  All call sites become free functions in the
// `mx` namespace plus a few preprocessor redirects.
//
// The macros are intentionally simple textual substitutions; they only
// affect code that includes window.hpp (which includes this header).

#include "gl_context.hpp"

namespace mx {

// Renderer / texture lifecycle
/** @brief Releases the underlying renderer resources. */
void DestroyRenderer(GLContext *r);
/** @brief Releases a texture created by the renderer. */
void DestroyTexture(Texture *t);

// Frame
/** @brief Clears the current render target. */
int RenderClear(GLContext *r);
/** @brief Presents the completed frame. */
void RenderPresent(GLContext *r);
/** @brief Renders flush for this component. */
int RenderFlush(GLContext *r);

// State
/** @brief Sets render draw color for this component. */
int SetRenderDrawColor(GLContext *r, Uint8 R, Uint8 G, Uint8 B, Uint8 A);
/** @brief Sets render draw blend mode for this component. */
int SetRenderDrawBlendMode(GLContext *r, SDL_BlendMode m);
/** @brief Renders set clip rect for this component. */
int RenderSetClipRect(GLContext *r, const SDL_Rect *rect);
/** @brief Renders set logical size for this component. */
int RenderSetLogicalSize(GLContext *r, int w, int h);
/** @brief Returns renderer output size for this component. */
int GetRendererOutputSize(GLContext *r, int *w, int *h);
/** @brief Selects the texture receiving subsequent draw commands. */
int SetRenderTarget(GLContext *r, Texture *t);
/** @brief Returns the current renderer target texture. */
Texture *GetRenderTarget(GLContext *r);

// Primitives
/** @brief Renders fill rect for this component. */
int RenderFillRect(GLContext *r, const SDL_Rect *rect);
/** @brief Renders draw rect for this component. */
int RenderDrawRect(GLContext *r, const SDL_Rect *rect);
/** @brief Renders draw line for this component. */
int RenderDrawLine(GLContext *r, int x1, int y1, int x2, int y2);
/** @brief Renders draw point for this component. */
int RenderDrawPoint(GLContext *r, int x, int y);
/** @brief Copies a texture to the current render target. */
int RenderCopy(GLContext *r, Texture *t, const SDL_Rect *src,
               const SDL_Rect *dst);

// Texture
/** @brief Creates an SDL texture from a surface owned by the caller. */
Texture *CreateTextureFromSurface(GLContext *r, SDL_Surface *s);
/** @brief Allocates a texture for the active renderer. */
Texture *CreateTexture(GLContext *r, Uint32 fmt, int access, int w, int h);
/** @brief Reads the dimensions and properties of a texture. */
int QueryTexture(Texture *t, Uint32 *fmt, int *access, int *w, int *h);
/** @brief Sets texture blend mode for this component. */
int SetTextureBlendMode(Texture *t, SDL_BlendMode m);
/** @brief Sets texture alpha mod for this component. */
int SetTextureAlphaMod(Texture *t, Uint8 a);
/** @brief Sets texture color mod for this component. */
int SetTextureColorMod(Texture *t, Uint8 R, Uint8 G, Uint8 B);

} // namespace mx

// Type redirects. Done AFTER <SDL.h> so SDL's own declarations are intact.
#define SDL_Renderer mx::GLContext
#define SDL_Texture mx::Texture

// Function redirects.
#define SDL_DestroyRenderer mx::DestroyRenderer
#define SDL_DestroyTexture mx::DestroyTexture

#define SDL_RenderClear mx::RenderClear
#define SDL_RenderPresent mx::RenderPresent
#define SDL_RenderFlush mx::RenderFlush

#define SDL_SetRenderDrawColor mx::SetRenderDrawColor
#define SDL_SetRenderDrawBlendMode mx::SetRenderDrawBlendMode
#define SDL_RenderSetClipRect mx::RenderSetClipRect
#define SDL_RenderSetLogicalSize mx::RenderSetLogicalSize
#define SDL_GetRendererOutputSize mx::GetRendererOutputSize
#define SDL_SetRenderTarget mx::SetRenderTarget
#define SDL_GetRenderTarget mx::GetRenderTarget

#define SDL_RenderFillRect mx::RenderFillRect
#define SDL_RenderDrawRect mx::RenderDrawRect
#define SDL_RenderDrawLine mx::RenderDrawLine
#define SDL_RenderDrawPoint mx::RenderDrawPoint
#define SDL_RenderCopy mx::RenderCopy

#define SDL_CreateTextureFromSurface mx::CreateTextureFromSurface
#define SDL_CreateTexture mx::CreateTexture
#define SDL_QueryTexture mx::QueryTexture
#define SDL_SetTextureBlendMode mx::SetTextureBlendMode
#define SDL_SetTextureAlphaMod mx::SetTextureAlphaMod
#define SDL_SetTextureColorMod mx::SetTextureColorMod

#endif
