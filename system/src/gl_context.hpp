/**
 * @file gl_context.hpp
 * @brief Declares gl context functionality for the MasterX project.
 */
#ifndef MX_GL_CONTEXT_HPP
#define MX_GL_CONTEXT_HPP

// Pure-GL replacement for SDL_Renderer / SDL_Texture used throughout
// MasterX.  All drawing goes through mx::GLContext, which owns an
// SDL_GLContext and a small set of GLES2-flavoured shaders.  Textures are
// owned by mx::Texture (a wrapper holding a GL texture id, optional FBO
// for render-target use, and the original SDL_Surface for reference).
//
// Compatibility macros in mx_render_compat.hpp redirect existing
// SDL_Render*/SDL_Texture/SDL_Renderer call sites to this implementation,
// so the rest of the codebase keeps the SDL_Renderer-shaped API.

#include "sdl_compat.hpp"
#include <optional>
#include <span>
#include <string>

namespace mx {

/** @brief Represents the texture component. */
struct Texture {
  unsigned int id = 0;  // GL texture id
  unsigned int fbo = 0; // non-zero when this texture is a render target
  int w = 0;
  int h = 0;
  bool ownsId = true;
  // Modulation state (mirrors SDL_SetTextureAlphaMod / ColorMod)
  Uint8 rMod = 255;
  Uint8 gMod = 255;
  Uint8 bMod = 255;
  Uint8 aMod = 255;
  SDL_BlendMode blend = SDL_BLENDMODE_BLEND;
};

/** @brief Manages the OpenGL context and shader-backed rendering resources. */
class GLContext {
public:
  /** @brief Creates and manages an OpenGL context for SDL rendering. */
  GLContext() = default;
  /** @brief Releases resources held by the glcontext object. */
  ~GLContext();

  /** @brief Initializes the object and its resources. */
  bool init(SDL_Window *win);
  /** @brief Shuts down the object and releases its resources. */
  void shutdown();
  /** @brief Reports whether ready. */
  bool isReady() const { return ready_; }

  // Lifecycle / framebuffer
  /** @brief Submits the current frame to the display. */
  void present();
  /** @brief Sets logical size. */
  void setLogicalSize(int w, int h);
  /** @brief Returns output size. */
  void getOutputSize(int *w, int *h) const;
  /** @brief Constructs a desktop window associated with the application. */
  SDL_Window *window() const { return win_; }

  // State
  /** @brief Sets draw color. */
  void setDrawColor(Uint8 r, Uint8 g, Uint8 b, Uint8 a);
  /** @brief Renders color. */
  SDL_Color drawColor() const { return drawCol_; }
  /** @brief Sets blend mode. */
  void setBlendMode(SDL_BlendMode m);
  /** @brief Sets clip rect. */
  void setClipRect(const SDL_Rect *rect);
  /** @brief Returns the clipping rectangle for the current drawing area. */
  std::optional<SDL_Rect> clipRect() const { return clipEnabled_ ? std::optional{clip_} : std::nullopt; }
  /** @brief Sets render target. */
  void setRenderTarget(Texture *t);
  /** @brief Renders target. */
  Texture *renderTarget() const { return target_; }

  // Drawing primitives
  /** @brief Clears the stored contents or current drawing target. */
  void clear();
  /** @brief Fills the requested rectangle using the current render color. */
  void fillRect(const SDL_Rect *rect);
  /** @brief Renders rect. */
  void drawRect(const SDL_Rect *rect);
  /** @brief Renders line. */
  void drawLine(int x1, int y1, int x2, int y2);
  /** @brief Renders point. */
  void drawPoint(int x, int y);
  /** @brief Copies the selected text or object into the destination. */
  void copy(Texture *t, const SDL_Rect *src, const SDL_Rect *dst);
  /** @brief Renders cube transition. */
  void drawCubeTransition(Texture *outgoing, Texture *incoming, float progress, bool leftward);

  // Texture creation
  /** @brief Creates from surface. */
  Texture *createFromSurface(SDL_Surface *surf);
  /** @brief Creates target. */
  Texture *createTarget(int w, int h);
  /** @brief Creates streaming. */
  Texture *createStreaming(int w, int h);
  /** @brief Destroys texture. */
  void destroyTexture(Texture *t);

  // Effect shader support.
  // Build an effect with a custom fragment shader and an optional custom vertex shader.
  // Returns 0 on failure. Release the returned program with deleteEffectShader.
  /** @brief Builds effect shader. */
  unsigned int buildEffectShader(const char *fragmentSrc, std::string *diagnostic = nullptr,
                                 const char *vertexSrc = nullptr,
                                 bool reportErrors = true);
  /** @brief Deletes effect shader for this component. */
  static void deleteEffectShader(unsigned int program);
  /** @brief Sets effect uniform. */
  bool setEffectUniform(unsigned int program, const std::string &name,
                        std::span<const float> values);

  // Render texture t full-screen through prog.
  // Uniforms supplied automatically: uProj (vec4), uTex (sampler2D, slot 0),
  // uTime (float), uResolution (vec2).
  /** @brief Applies effect. */
  void applyEffect(Texture *t, unsigned int prog, float time);
  /** @brief Captures the current shader effect for later restoration. */
  bool captureEffect(Texture *t, unsigned int prog, float time, int width, int height,
                     std::span<Uint8> rgba);
  // Draw the effect in a target-relative rectangle. Projection and resolution
  // are local to the rectangle, and the current render clip still applies.
  /** @brief Applies effect. */
  void applyEffect(Texture *t, unsigned int prog, float time, const SDL_Rect &destination);

  // Internal: bind whatever framebuffer corresponds to the current
  // render target and apply the matching viewport.
  /** @brief Applies target. */
  void applyTarget();

private:
  SDL_Window *win_ = nullptr;
  SDL_GLContext glctx_ = nullptr;

  // Output / logical sizing
  int outW_ = 0, outH_ = 0;
  int logicalW_ = 0, logicalH_ = 0;

  // Solid-color shader
  unsigned int progSolid_ = 0;
  int locSolidProj_ = -1;
  int locSolidColor_ = -1;

  // Textured shader (with color + alpha modulation)
  unsigned int progTex_ = 0;
  int locTexProj_ = -1;
  int locTexSampler_ = -1;
  int locTexMod_ = -1;

  unsigned int vbo_ = 0;
  bool ready_ = false;

  // Render state
  SDL_Color drawCol_ = {255, 255, 255, 255};
  SDL_BlendMode blend_ = SDL_BLENDMODE_BLEND;
  bool clipEnabled_ = false;
  SDL_Rect clip_{0, 0, 0, 0};
  Texture *target_ = nullptr;

  /** @brief Builds shaders. */
  bool buildShaders();
  /** @brief Selects solid-color rendering for subsequent drawing. */
  void useSolid();
  /** @brief Selects textured rendering for subsequent drawing. */
  void useTextured(Texture *t);
  /** @brief Uploads proj for this component. */
  void uploadProj(int locProj);
  /** @brief Reports whether sue quad. */
  void issueQuad(float x0, float y0, float x1, float y1, float u0, float v0,
                 float u1, float v1);
  /** @brief Reports whether sue textured vertices. */
  void issueTexturedVertices(const float *vertices, int positionSize);
  /** @brief Renders effect. */
  void drawEffect(Texture *t, unsigned int prog, float time, int width, int height);
  /** @brief Returns the width of the current render target. */
  int currentTargetW() const;
  /** @brief Returns the height of the current render target. */
  int currentTargetH() const;
  /** @brief Reports whether the current render target is vertically flipped. */
  bool currentTargetFlipY() const; // true when drawing to default FB
};

} // namespace mx

#endif
