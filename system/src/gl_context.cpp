#include "gl_context.hpp"
#include "mx_render_compat.hpp"
#include "tee_stream.hpp"
#include <array>
#include <charconv>
#include <cmath>
#include <cstring>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

#if (defined(_WIN32) || defined(__APPLE__)) && defined(MASTERX_SDL3)
#include <SDL3/SDL_opengl.h>
#elif defined(_WIN32) || defined(__APPLE__)
#include <SDL_opengl.h>
#elif defined(FOR_WASM)
#include <SDL_opengles2.h>
#else
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#endif

namespace mx {

// ---------------------------------------------------------------------
// Shader sources (GLES2 / GLSL 1.00 — works on desktop GL too via the
// GL_ES guard).
// ---------------------------------------------------------------------
namespace {

#if defined(_WIN32) || defined(__APPLE__)
// Resolve the shader, buffer, and framebuffer APIs from the SDL context on
// Windows and macOS, where the desktop OpenGL headers expose the legacy API.
#define MASTERX_GL_FUNCTIONS(X)                                                 \
  X(PFNGLACTIVETEXTUREPROC, glActiveTexture)                                     \
  X(PFNGLATTACHSHADERPROC, glAttachShader)                                       \
  X(PFNGLBINDATTRIBLOCATIONPROC, glBindAttribLocation)                           \
  X(PFNGLBINDBUFFERPROC, glBindBuffer)                                           \
  X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer)                                 \
  X(PFNGLBUFFERDATAPROC, glBufferData)                                           \
  X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus)                   \
  X(PFNGLCOMPILESHADERPROC, glCompileShader)                                     \
  X(PFNGLCREATEPROGRAMPROC, glCreateProgram)                                    \
  X(PFNGLCREATESHADERPROC, glCreateShader)                                       \
  X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers)                                     \
  X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers)                           \
  X(PFNGLDELETEPROGRAMPROC, glDeleteProgram)                                    \
  X(PFNGLDELETESHADERPROC, glDeleteShader)                                       \
  X(PFNGLDISABLEVERTEXATTRIBARRAYPROC, glDisableVertexAttribArray)               \
  X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray)                 \
  X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D)                        \
  X(PFNGLGENBUFFERSPROC, glGenBuffers)                                           \
  X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers)                                 \
  X(PFNGLGETACTIVEUNIFORMPROC, glGetActiveUniform)                               \
  X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog)                              \
  X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)                                       \
  X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)                                \
  X(PFNGLGETSHADERIVPROC, glGetShaderiv)                                         \
  X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation)                           \
  X(PFNGLLINKPROGRAMPROC, glLinkProgram)                                        \
  X(PFNGLSHADERSOURCEPROC, glShaderSource)                                      \
  X(PFNGLUNIFORM1FPROC, glUniform1f)                                            \
  X(PFNGLUNIFORM1IPROC, glUniform1i)                                            \
  X(PFNGLUNIFORM2FPROC, glUniform2f)                                            \
  X(PFNGLUNIFORM3FPROC, glUniform3f)                                            \
  X(PFNGLUNIFORM4FPROC, glUniform4f)                                            \
  X(PFNGLUSEPROGRAMPROC, glUseProgram)                                         \
  X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)

#define DECLARE_GL_FUNCTION(type, name) type name = nullptr;
MASTERX_GL_FUNCTIONS(DECLARE_GL_FUNCTION)
#undef DECLARE_GL_FUNCTION

bool loadGLFunctions() {
#define LOAD_GL_FUNCTION(type, name)                                           \
  name = reinterpret_cast<type>(SDL_GL_GetProcAddress(#name));                   \
  if (!name) {                                                                 \
    mx::system_err << "GLContext: missing OpenGL function " #name "\n";          \
    return false;                                                              \
  }
  MASTERX_GL_FUNCTIONS(LOAD_GL_FUNCTION)
#undef LOAD_GL_FUNCTION
  return true;
}
#undef MASTERX_GL_FUNCTIONS
#endif

constexpr char kVertexMain[] =
    "void main() {\n"
    "    float ndcX = aPos.x * uProj.x - 1.0;\n"
    "    float ndcY = aPos.y * uProj.y * uProj.w + uProj.z;\n"
    "    gl_Position = aPos.w * vec4(ndcX, ndcY, 0.0, 1.0);\n"
    "    vUV = aUV;\n"
    "}\n";

const std::string kVS = std::string(
    "#ifdef GL_ES\n"
    "precision mediump float;\n"
    "#endif\n"
    "attribute vec4 aPos;\n"
    "attribute vec2 aUV;\n"
    "uniform vec4 uProj;\n" // (2/w, 2/h, -1 or +1 for flipY, -1 or +1)
    "varying vec2 vUV;\n") + kVertexMain;

const std::string kModernVS = std::string(
    "#ifdef GL_ES\n"
    "precision mediump float;\n"
    "#endif\n"
    "in vec4 aPos;\n"
    "in vec2 aUV;\n"
    "uniform vec4 uProj;\n"
    "out vec2 vUV;\n") + kVertexMain;

const char *kFSSolid = "#ifdef GL_ES\n"
                       "precision mediump float;\n"
                       "#endif\n"
                       "uniform vec4 uColor;\n"
                       "varying vec2 vUV;\n"
                       "void main() {\n"
                       "    gl_FragColor = uColor;\n"
                       "}\n";

const char *kFSTex = "#ifdef GL_ES\n"
                     "precision mediump float;\n"
                     "#endif\n"
                     "uniform sampler2D uTex;\n"
                     "uniform vec4 uMod;\n" // rgba modulation 0..1
                     "varying vec2 vUV;\n"
                     "void main() {\n"
                     "    vec4 c = texture2D(uTex, vUV);\n"
                     "    gl_FragColor = c * uMod;\n"
                     "}\n";

#ifdef _WIN32
constexpr char kDefaultVersion[] = "#version 130\n";
#else
constexpr char kDefaultVersion[] = "";
#endif

std::string_view versionDirective(std::string_view source) {
  // GLSL permits whitespace and comments before its version directive.
  constexpr std::string_view whitespace = " \t\r\n\f\v";
  for (;;) {
    const auto first = source.find_first_not_of(whitespace);
    if (first == std::string_view::npos)
      return {};
    source.remove_prefix(first);
    if (source.starts_with("//")) {
      const auto end = source.find('\n');
      if (end == std::string_view::npos)
        return {};
      source.remove_prefix(end + 1);
    } else if (source.starts_with("/*")) {
      const auto end = source.find("*/", 2);
      if (end == std::string_view::npos)
        return {};
      source.remove_prefix(end + 2);
    } else {
      break;
    }
  }
  if (!source.starts_with('#'))
    return {};
  const auto line = source.substr(0, source.find('\n'));
  const auto name = line.find_first_not_of(" \t", 1);
  if (name == std::string_view::npos || !line.substr(name).starts_with("version"))
    return {};
  return line.substr(name + std::string_view("version").size());
}

unsigned int compile(unsigned int type, const char *src, std::string *diagnostic = nullptr,
                     const char *version = kDefaultVersion,
                     bool reportErrors = true) {
  unsigned int sh = glCreateShader(type);
  const char *sources[] = {version, src};
  glShaderSource(sh, 2, sources, nullptr);
  glCompileShader(sh);
  GLint ok = 0;
  glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[1024] = {0};
    GLsizei n = 0;
    glGetShaderInfoLog(sh, sizeof(log) - 1, &n, log);
    if (diagnostic)
      diagnostic->assign(log, n);
    if (reportErrors)
      mx::system_err << "GLContext: shader compile error: " << log << "\n";
    glDeleteShader(sh);
    return 0;
  }
  return sh;
}

unsigned int link(unsigned int vs, unsigned int fs, std::string *diagnostic = nullptr,
                  bool reportErrors = true) {
  unsigned int p = glCreateProgram();
  glAttachShader(p, vs);
  glAttachShader(p, fs);
  glBindAttribLocation(p, 0, "aPos");
  glBindAttribLocation(p, 1, "aUV");
  glLinkProgram(p);
  GLint ok = 0;
  glGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) {
    char log[1024] = {0};
    GLsizei n = 0;
    glGetProgramInfoLog(p, sizeof(log) - 1, &n, log);
    if (diagnostic)
      diagnostic->assign(log, n);
    if (reportErrors)
      mx::system_err << "GLContext: program link error: " << log << "\n";
    glDeleteProgram(p);
    return 0;
  }
  return p;
}

} // namespace

// ---------------------------------------------------------------------
// Setup / teardown
// ---------------------------------------------------------------------
GLContext::~GLContext() { shutdown(); }

bool GLContext::init(SDL_Window *win) {
  win_ = win;

  glctx_ = SDL_GL_CreateContext(win_);
  if (!glctx_) {
    mx::system_err << "SDL_GL_CreateContext failed: " << SDL_GetError() << "\n";
    return false;
  }
#ifdef MASTERX_SDL3
  if (!SDL_GL_MakeCurrent(win_, glctx_)) {
#else
  if (SDL_GL_MakeCurrent(win_, glctx_) != 0) {
#endif
    mx::system_err << "SDL_GL_MakeCurrent failed: " << SDL_GetError() << "\n";
    return false;
  }
  SDL_GL_SetSwapInterval(1);

#if defined(_WIN32) || defined(__APPLE__)
  if (!loadGLFunctions())
    return false;
#endif

  if (!buildShaders())
    return false;

  glGenBuffers(1, &vbo_);

  SDL_GL_GetDrawableSize(win_, &outW_, &outH_);
  logicalW_ = outW_;
  logicalH_ = outH_;

  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glViewport(0, 0, outW_, outH_);

  ready_ = true;
  mx::system_out << "MasterX GL: context ready (" << outW_ << "x" << outH_
                 << ")\n";
  return true;
}

bool GLContext::buildShaders() {
  unsigned int vs = compile(GL_VERTEX_SHADER, kVS.c_str());
  if (!vs)
    return false;
  unsigned int fsSolid = compile(GL_FRAGMENT_SHADER, kFSSolid);
  unsigned int fsTex = compile(GL_FRAGMENT_SHADER, kFSTex);
  if (!fsSolid || !fsTex) {
    glDeleteShader(vs);
    if (fsSolid)
      glDeleteShader(fsSolid);
    if (fsTex)
      glDeleteShader(fsTex);
    return false;
  }
  progSolid_ = link(vs, fsSolid);
  progTex_ = link(vs, fsTex);
  glDeleteShader(vs);
  glDeleteShader(fsSolid);
  glDeleteShader(fsTex);
  if (!progSolid_ || !progTex_)
    return false;

  locSolidProj_ = glGetUniformLocation(progSolid_, "uProj");
  locSolidColor_ = glGetUniformLocation(progSolid_, "uColor");
  locTexProj_ = glGetUniformLocation(progTex_, "uProj");
  locTexSampler_ = glGetUniformLocation(progTex_, "uTex");
  locTexMod_ = glGetUniformLocation(progTex_, "uMod");
  return true;
}

void GLContext::shutdown() {
  if (vbo_) {
    glDeleteBuffers(1, &vbo_);
    vbo_ = 0;
  }
  if (progSolid_) {
    glDeleteProgram(progSolid_);
    progSolid_ = 0;
  }
  if (progTex_) {
    glDeleteProgram(progTex_);
    progTex_ = 0;
  }
  if (glctx_) {
    SDL_GL_DeleteContext(glctx_);
    glctx_ = nullptr;
  }
  ready_ = false;
  win_ = nullptr;
}

// ---------------------------------------------------------------------
// State
// ---------------------------------------------------------------------
void GLContext::setDrawColor(Uint8 r, Uint8 g, Uint8 b, Uint8 a) {
  drawCol_ = {r, g, b, a};
}

void GLContext::setBlendMode(SDL_BlendMode m) {
  blend_ = m;
  if (m == SDL_BLENDMODE_NONE) {
    glDisable(GL_BLEND);
  } else {
    glEnable(GL_BLEND);
    switch (m) {
    case SDL_BLENDMODE_ADD:
      glBlendFunc(GL_SRC_ALPHA, GL_ONE);
      break;
    case SDL_BLENDMODE_MOD:
      glBlendFunc(GL_DST_COLOR, GL_ZERO);
      break;
    case SDL_BLENDMODE_BLEND:
    default:
      glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
      break;
    }
  }
}

void GLContext::setClipRect(const SDL_Rect *rect) {
  if (!rect) {
    clipEnabled_ = false;
    glDisable(GL_SCISSOR_TEST);
    return;
  }
  clipEnabled_ = true;
  clip_ = *rect;
  glEnable(GL_SCISSOR_TEST);
  // GL scissor uses bottom-left origin when drawing to default FB.
  const int th = currentTargetH();
  if (currentTargetFlipY()) {
    glScissor(rect->x, th - (rect->y + rect->h), rect->w, rect->h);
  } else {
    glScissor(rect->x, rect->y, rect->w, rect->h);
  }
}

void GLContext::setRenderTarget(Texture *t) {
  target_ = t;
  applyTarget();
}

int GLContext::currentTargetW() const { return target_ ? target_->w : outW_; }

int GLContext::currentTargetH() const { return target_ ? target_->h : outH_; }

bool GLContext::currentTargetFlipY() const { return target_ == nullptr; }

void GLContext::applyTarget() {
  if (target_ && target_->fbo) {
    glBindFramebuffer(GL_FRAMEBUFFER, target_->fbo);
    glViewport(0, 0, target_->w, target_->h);
  } else {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, outW_, outH_);
  }
  if (clipEnabled_) {
    // Re-apply scissor in target's coordinate space.
    setClipRect(&clip_);
  }
}

void GLContext::setLogicalSize(int w, int h) {
  SDL_GL_GetDrawableSize(win_, &outW_, &outH_);
  logicalW_ = w > 0 ? w : outW_;
  logicalH_ = h > 0 ? h : outH_;
  if (!target_)
    glViewport(0, 0, outW_, outH_);
}

void GLContext::getOutputSize(int *w, int *h) const {
  if (w)
    *w = outW_;
  if (h)
    *h = outH_;
}

void GLContext::present() { SDL_GL_SwapWindow(win_); }

// ---------------------------------------------------------------------
// Primitive drawing
// ---------------------------------------------------------------------
void GLContext::uploadProj(int locProj) {
  const int tw = currentTargetW();
  const int th = currentTargetH();
  if (tw <= 0 || th <= 0)
    return;
  // uProj.xy = pixel->NDC scale, .z = NDC y offset, .w = y flip
  // Use NDC y = aPos.y * (2/h) * flip + offset.
  const float flip = currentTargetFlipY() ? -1.0f : 1.0f;
  const float yOff = currentTargetFlipY() ? 1.0f : -1.0f;
  glUniform4f(locProj, 2.0f / static_cast<float>(tw),
              2.0f / static_cast<float>(th), yOff, flip);
}

void GLContext::useSolid() {
  glUseProgram(progSolid_);
  uploadProj(locSolidProj_);
}

void GLContext::useTextured(Texture *t) {
  glUseProgram(progTex_);
  uploadProj(locTexProj_);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, t->id);
  if (locTexSampler_ >= 0)
    glUniform1i(locTexSampler_, 0);
  if (locTexMod_ >= 0) {
    glUniform4f(locTexMod_, t->rMod / 255.0f, t->gMod / 255.0f,
                t->bMod / 255.0f, t->aMod / 255.0f);
  }
}

void GLContext::issueQuad(float x0, float y0, float x1, float y1, float u0,
                          float v0, float u1, float v1) {
  const float verts[] = {
      x0, y0, u0, v0, x1, y0, u1, v0, x0, y1, u0, v1, x1, y1, u1, v1,
  };
  issueTexturedVertices(verts, 2);
}

void GLContext::issueTexturedVertices(const float *vertices, int positionSize) {
  const auto stride = static_cast<GLsizei>((positionSize + 2) * sizeof(float));
  glBindBuffer(GL_ARRAY_BUFFER, vbo_);
  glBufferData(GL_ARRAY_BUFFER, 4 * stride, vertices, GL_STREAM_DRAW);
  glEnableVertexAttribArray(0);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(0, positionSize, GL_FLOAT, GL_FALSE, stride,
                        reinterpret_cast<const void *>(0));
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride,
                        reinterpret_cast<const void *>(positionSize * sizeof(float)));
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glDisableVertexAttribArray(0);
  glDisableVertexAttribArray(1);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void GLContext::clear() {
  // Make sure the right framebuffer is bound (in case the user just
  // called setRenderTarget without issuing any other state).
  applyTarget();
  glClearColor(drawCol_.r / 255.0f, drawCol_.g / 255.0f, drawCol_.b / 255.0f,
               drawCol_.a / 255.0f);
  glClear(GL_COLOR_BUFFER_BIT);
}

void GLContext::fillRect(const SDL_Rect *rect) {
  applyTarget();
  useSolid();
  if (locSolidColor_ >= 0) {
    glUniform4f(locSolidColor_, drawCol_.r / 255.0f, drawCol_.g / 255.0f,
                drawCol_.b / 255.0f, drawCol_.a / 255.0f);
  }
  SDL_Rect r =
      rect ? *rect : SDL_Rect{0, 0, currentTargetW(), currentTargetH()};
  issueQuad(static_cast<float>(r.x), static_cast<float>(r.y),
            static_cast<float>(r.x + r.w), static_cast<float>(r.y + r.h), 0, 0,
            1, 1);
}

void GLContext::drawRect(const SDL_Rect *rect) {
  if (!rect || rect->w <= 0 || rect->h <= 0)
    return;
  if (rect->w == 1 || rect->h == 1) {
    fillRect(rect);
    return;
  }
  const SDL_Rect top{rect->x, rect->y, rect->w, 1};
  const SDL_Rect bottom{rect->x, rect->y + rect->h - 1, rect->w, 1};
  const SDL_Rect left{rect->x, rect->y + 1, 1, rect->h - 2};
  const SDL_Rect right{rect->x + rect->w - 1, rect->y + 1, 1, rect->h - 2};
  fillRect(&top);
  fillRect(&bottom);
  if (left.h > 0) {
    fillRect(&left);
    fillRect(&right);
  }
}

void GLContext::drawLine(int x1, int y1, int x2, int y2) {
  // Thick lines aren't reliably supported in GLES; for the only two
  // axis-aligned use cases (caret + arrow chrome) approximate with a
  // 1-pixel rect along the dominant axis. For diagonal lines fall
  // back to GL_LINES with width 1.
  if (x1 == x2) {
    int y0 = y1 < y2 ? y1 : y2;
    int yh = (y1 < y2 ? y2 - y1 : y1 - y2) + 1;
    SDL_Rect r{x1, y0, 1, yh};
    fillRect(&r);
    return;
  }
  if (y1 == y2) {
    int x0 = x1 < x2 ? x1 : x2;
    int xw = (x1 < x2 ? x2 - x1 : x1 - x2) + 1;
    SDL_Rect r{x0, y1, xw, 1};
    fillRect(&r);
    return;
  }
  applyTarget();
  useSolid();
  if (locSolidColor_ >= 0) {
    glUniform4f(locSolidColor_, drawCol_.r / 255.0f, drawCol_.g / 255.0f,
                drawCol_.b / 255.0f, drawCol_.a / 255.0f);
  }
  const float verts[] = {
      static_cast<float>(x1), static_cast<float>(y1), 0.0f, 0.0f,
      static_cast<float>(x2), static_cast<float>(y2), 1.0f, 1.0f,
  };
  glBindBuffer(GL_ARRAY_BUFFER, vbo_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STREAM_DRAW);
  glEnableVertexAttribArray(0);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                        reinterpret_cast<const void *>(0));
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                        reinterpret_cast<const void *>(2 * sizeof(float)));
  glDrawArrays(GL_LINES, 0, 2);
  glDisableVertexAttribArray(0);
  glDisableVertexAttribArray(1);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void GLContext::drawPoint(int x, int y) {
  SDL_Rect r{x, y, 1, 1};
  fillRect(&r);
}

void GLContext::copy(Texture *t, const SDL_Rect *src, const SDL_Rect *dst) {
  if (!t || !t->id)
    return;
  applyTarget();
  // Honor the texture's own blend mode, like SDL_Renderer does, so
  // text/icons drawn after a BLENDMODE_NONE pass don't suddenly
  // render as opaque blocks.
  SDL_BlendMode prev = blend_;
  if (t->blend != blend_)
    setBlendMode(t->blend);
  useTextured(t);
  SDL_Rect d = dst ? *dst : SDL_Rect{0, 0, currentTargetW(), currentTargetH()};
  float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
  if (src && t->w > 0 && t->h > 0) {
    u0 = static_cast<float>(src->x) / t->w;
    v0 = static_cast<float>(src->y) / t->h;
    u1 = static_cast<float>(src->x + src->w) / t->w;
    v1 = static_cast<float>(src->y + src->h) / t->h;
  }
  issueQuad(static_cast<float>(d.x), static_cast<float>(d.y),
            static_cast<float>(d.x + d.w), static_cast<float>(d.y + d.h), u0,
            v0, u1, v1);
  glBindTexture(GL_TEXTURE_2D, 0);
  if (prev != blend_)
    setBlendMode(prev);
}

void GLContext::drawCubeTransition(Texture *outgoing, Texture *incoming, float progress, bool leftward) {
  if (progress <= 0.0f) {
    copy(outgoing, nullptr, nullptr);
    return;
  }
  if (progress >= 1.0f) {
    copy(incoming, nullptr, nullptr);
    return;
  }

  constexpr auto pi = std::numbers::pi_v<float>;
  const float eased = progress * progress * (3.0f - 2.0f * progress);
  const float angle = eased * (pi / 2.0f);
  const float cosine = std::cos(angle);
  const float sine = std::sin(angle);
  const float direction = leftward ? 1.0f : -1.0f;
  const float halfWidth = currentTargetW() / 2.0f;
  const float halfHeight = currentTargetH() / 2.0f;
  const float cameraDistance = 4.8f * halfWidth;
  const float scale = 1.0f - 0.25f * std::sin(eased * pi);

  const auto previousColor = drawCol_;
  const auto previousBlend = blend_;
  setDrawColor(12, 17, 28, 255);
  clear();
  setDrawColor(previousColor.r, previousColor.g, previousColor.b, previousColor.a);
  setBlendMode(SDL_BLENDMODE_BLEND);

  struct Edge {
    float x, z;
  };
  const auto face = [&](Texture *texture, Edge left, Edge right, float facing) {
    const auto rotate = [&](Edge edge) -> Edge {
      return {edge.x * cosine - direction * edge.z * sine,
              direction * edge.x * sine + edge.z * cosine};
    };
    const auto l = rotate(left);
    const auto r = rotate(right);
    const float lw = 1.0f + (halfWidth - l.z) / cameraDistance;
    const float rw = 1.0f + (halfWidth - r.z) / cameraDistance;
    const float lx = halfWidth + scale * l.x / lw;
    const float rx = halfWidth + scale * r.x / rw;
    if (lx >= rx)
      return;
    const float lh = scale * halfHeight / lw;
    const float rh = scale * halfHeight / rw;
    // Carry clip W so the texture is interpolated in perspective across each face.
    const float vertices[] = {
        lx, halfHeight - lh, 0.0f, lw, 0.0f, 0.0f,
        rx, halfHeight - rh, 0.0f, rw, 1.0f, 0.0f,
        lx, halfHeight + lh, 0.0f, lw, 0.0f, 1.0f,
        rx, halfHeight + rh, 0.0f, rw, 1.0f, 1.0f,
    };
    useTextured(texture);
    const float light = 0.73f + 0.27f * facing;
    glUniform4f(locTexMod_, light, light, light, 0.80f + 0.20f * facing);
    issueTexturedVertices(vertices, 4);
  };

  face(outgoing, {-halfWidth, halfWidth}, {halfWidth, halfWidth}, cosine);
  const float side = direction * halfWidth;
  face(incoming, {side, side}, {side, -side}, sine);
  glBindTexture(GL_TEXTURE_2D, 0);
  setBlendMode(previousBlend);
}

// ---------------------------------------------------------------------
// Texture creation
// ---------------------------------------------------------------------
Texture *GLContext::createFromSurface(SDL_Surface *surf) {
  if (!surf)
    return nullptr;
  SDL_Surface *converted = nullptr;
  SDL_Surface *use = surf;
#ifdef MASTERX_SDL3
  if (surf->format != SDL_PIXELFORMAT_RGBA32) {
    converted = SDL_ConvertSurface(surf, SDL_PIXELFORMAT_RGBA32);
#else
  if (surf->format->format != SDL_PIXELFORMAT_RGBA32) {
    converted = SDL_ConvertSurfaceFormat(surf, SDL_PIXELFORMAT_RGBA32, 0);
#endif
    if (!converted)
      return nullptr;
    use = converted;
  }
  Texture *t = new Texture();
  t->w = use->w;
  t->h = use->h;
  glGenTextures(1, &t->id);
  glBindTexture(GL_TEXTURE_2D, t->id);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, use->w, use->h, 0, GL_RGBA,
               GL_UNSIGNED_BYTE, use->pixels);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindTexture(GL_TEXTURE_2D, 0);
  if (converted)
    SDL_FreeSurface(converted);
  return t;
}

Texture *GLContext::createTarget(int w, int h) {
  Texture *t = new Texture();
  t->w = w;
  t->h = h;
  glGenTextures(1, &t->id);
  glBindTexture(GL_TEXTURE_2D, t->id);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE,
               nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

  glGenFramebuffers(1, &t->fbo);
  glBindFramebuffer(GL_FRAMEBUFFER, t->fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                         t->id, 0);
  GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
  if (status != GL_FRAMEBUFFER_COMPLETE) {
    mx::system_err << "GLContext::createTarget: incomplete FBO\n";
  }
  // Initialise with transparent black
  glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
  glClear(GL_COLOR_BUFFER_BIT);
  // Restore previous framebuffer (default or current target)
  applyTarget();
  glBindTexture(GL_TEXTURE_2D, 0);
  return t;
}

Texture *GLContext::createStreaming(int w, int h) {
  // Streaming/Lock semantics aren't actually used in the codebase;
  // return a regular sampleable texture so the call is safe.
  Texture *t = new Texture();
  t->w = w;
  t->h = h;
  glGenTextures(1, &t->id);
  glBindTexture(GL_TEXTURE_2D, t->id);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE,
               nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glBindTexture(GL_TEXTURE_2D, 0);
  return t;
}

void GLContext::destroyTexture(Texture *t) {
  if (!t)
    return;
  if (t->fbo)
    glDeleteFramebuffers(1, &t->fbo);
  if (t->id && t->ownsId)
    glDeleteTextures(1, &t->id);
  delete t;
}

// =====================================================================
// Compatibility shim wrappers
// =====================================================================
void DestroyRenderer(GLContext *r) { /* lifecycle owned by mxApp */ (void)r; }
void DestroyTexture(Texture *t) {
  if (!t)
    return;
  if (t->fbo)
    glDeleteFramebuffers(1, &t->fbo);
  if (t->id && t->ownsId)
    glDeleteTextures(1, &t->id);
  delete t;
}

int RenderClear(GLContext *r) {
  if (r)
    r->clear();
  return 0;
}
void RenderPresent(GLContext *r) {
  if (r)
    r->present();
}
int RenderFlush(GLContext *r) {
  (void)r;
  glFlush();
  return 0;
}

int SetRenderDrawColor(GLContext *r, Uint8 R, Uint8 G, Uint8 B, Uint8 A) {
  if (r)
    r->setDrawColor(R, G, B, A);
  return 0;
}
int SetRenderDrawBlendMode(GLContext *r, SDL_BlendMode m) {
  if (r)
    r->setBlendMode(m);
  return 0;
}
int RenderSetClipRect(GLContext *r, const SDL_Rect *rect) {
  if (r)
    r->setClipRect(rect);
  return 0;
}
int RenderSetLogicalSize(GLContext *r, int w, int h) {
  if (r)
    r->setLogicalSize(w, h);
  return 0;
}
int GetRendererOutputSize(GLContext *r, int *w, int *h) {
  if (r)
    r->getOutputSize(w, h);
  return 0;
}
int SetRenderTarget(GLContext *r, Texture *t) {
  if (r)
    r->setRenderTarget(t);
  return 0;
}
Texture *GetRenderTarget(GLContext *r) {
  return r ? r->renderTarget() : nullptr;
}

int RenderFillRect(GLContext *r, const SDL_Rect *rect) {
  if (r)
    r->fillRect(rect);
  return 0;
}
int RenderDrawRect(GLContext *r, const SDL_Rect *rect) {
  if (r)
    r->drawRect(rect);
  return 0;
}
int RenderDrawLine(GLContext *r, int x1, int y1, int x2, int y2) {
  if (r)
    r->drawLine(x1, y1, x2, y2);
  return 0;
}
int RenderDrawPoint(GLContext *r, int x, int y) {
  if (r)
    r->drawPoint(x, y);
  return 0;
}
int RenderCopy(GLContext *r, Texture *t, const SDL_Rect *src,
               const SDL_Rect *dst) {
  if (r)
    r->copy(t, src, dst);
  return 0;
}

Texture *CreateTextureFromSurface(GLContext *r, SDL_Surface *s) {
  return r ? r->createFromSurface(s) : nullptr;
}
Texture *CreateTexture(GLContext *r, Uint32 fmt, int access, int w, int h) {
  (void)fmt;
  if (!r)
    return nullptr;
  if (access == SDL_TEXTUREACCESS_TARGET)
    return r->createTarget(w, h);
  return r->createStreaming(w, h);
}
int QueryTexture(Texture *t, Uint32 *fmt, int *access, int *w, int *h) {
  if (fmt)
    *fmt = SDL_PIXELFORMAT_ABGR8888;
  if (access)
    *access = t && t->fbo ? SDL_TEXTUREACCESS_TARGET : SDL_TEXTUREACCESS_STATIC;
  if (w)
    *w = t ? t->w : 0;
  if (h)
    *h = t ? t->h : 0;
  return 0;
}
int SetTextureBlendMode(Texture *t, SDL_BlendMode m) {
  if (t)
    t->blend = m;
  return 0;
}
int SetTextureAlphaMod(Texture *t, Uint8 a) {
  if (t)
    t->aMod = a;
  return 0;
}
int SetTextureColorMod(Texture *t, Uint8 R, Uint8 G, Uint8 B) {
  if (t) {
    t->rMod = R;
    t->gMod = G;
    t->bMod = B;
  }
  return 0;
}

// -----------------------------------------------------------------------
// Effect shader helpers
// -----------------------------------------------------------------------
unsigned int GLContext::buildEffectShader(const char *fragmentSrc, std::string *diagnostic,
                                          const char *vertexSrc,
                                          bool reportErrors) {
  const auto directive = versionDirective(fragmentSrc);
  std::string version = kDefaultVersion;
  int level = 0;
  if (const auto first = directive.find_first_not_of(" \t"); first != std::string_view::npos) {
    const char *end = directive.data() + directive.size();
    const auto parsed = std::from_chars(directive.data() + first, end, level);
    if (parsed.ec == std::errc{}) {
      const std::string_view suffix(parsed.ptr, end);
      const auto profile = suffix.find_first_not_of(" \t");
      const auto name = profile == std::string_view::npos ? std::string_view{}
          : suffix.substr(profile, suffix.find_first_of(" \t\r/", profile) - profile);
      version = "#version " + std::to_string(level);
      if (name == "core" || name == "compatibility" || name == "es") {
        version += ' ';
        version += name;
      }
      version += '\n';
    }
  }
  const bool modern = level >= 130;
  const auto *vertexSource = vertexSrc ? vertexSrc : (modern ? kModernVS : kVS).c_str();
  const auto *vertexVersion = vertexSrc && !versionDirective(vertexSrc).empty() ? "" : version.c_str();
  unsigned int vs = compile(GL_VERTEX_SHADER, vertexSource, diagnostic, vertexVersion,
                            reportErrors);
  if (!vs) {
    if (diagnostic)
      diagnostic->insert(0, "Vertex shader: ");
    return 0;
  }
  unsigned int fs = compile(GL_FRAGMENT_SHADER, fragmentSrc, diagnostic,
                            directive.empty() ? kDefaultVersion : "", reportErrors);
  if (!fs) {
    if (diagnostic)
      diagnostic->insert(0, "Fragment shader: ");
    glDeleteShader(vs);
    return 0;
  }
  unsigned int prog = link(vs, fs, diagnostic, reportErrors);
  glDeleteShader(vs);
  glDeleteShader(fs);
  return prog; // 0 on failure; caller owns
}

void GLContext::deleteEffectShader(unsigned int program) {
  if (!program)
    return;
  GLint current = 0;
  glGetIntegerv(GL_CURRENT_PROGRAM, &current);
  if (static_cast<GLuint>(current) == program)
    glUseProgram(0);
  glDeleteProgram(program);
}

bool GLContext::setEffectUniform(unsigned int program, const std::string &name,
                                 std::span<const float> values) {
  constexpr std::array<GLenum, 4> types{GL_FLOAT, GL_FLOAT_VEC2, GL_FLOAT_VEC3, GL_FLOAT_VEC4};
  if (!program || values.empty() || values.size() > types.size() ||
      name == "uProj" || name == "uTex" || name == "uTime" || name == "uResolution")
    return false;

  const GLint location = glGetUniformLocation(program, name.c_str());
  if (location < 0)
    return false;
  GLint count = 0, capacity = 0;
  glGetProgramiv(program, GL_ACTIVE_UNIFORMS, &count);
  glGetProgramiv(program, GL_ACTIVE_UNIFORM_MAX_LENGTH, &capacity);
  std::string uniformName(static_cast<size_t>(capacity), '\0');
  for (GLint i = 0; i < count; ++i) {
    GLsizei length = 0;
    GLint arraySize = 0;
    GLenum type = 0;
    glGetActiveUniform(program, i, capacity, &length, &arraySize, &type, uniformName.data());
    if (std::string_view(uniformName.data(), length) != name)
      continue;
    if (arraySize != 1 || type != types[values.size() - 1])
      return false;

    GLint previousProgram = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
    glUseProgram(program);
    switch (values.size()) {
    case 1: glUniform1f(location, values[0]); break;
    case 2: glUniform2f(location, values[0], values[1]); break;
    case 3: glUniform3f(location, values[0], values[1], values[2]); break;
    case 4: glUniform4f(location, values[0], values[1], values[2], values[3]); break;
    }
    glUseProgram(static_cast<GLuint>(previousProgram));
    return true;
  }
  return false;
}

bool GLContext::captureEffect(Texture *t, unsigned int prog, float time, int width, int height,
                              std::span<Uint8> rgba) {
  if (!prog || width <= 0 || height <= 0 ||
      rgba.size() != static_cast<size_t>(width) * height * 4)
    return false;
  auto *previousTarget = target_;
  const auto previousClip = clipRect();
  const auto previousBlend = blend_;
  const auto previousColor = drawCol_;
  auto *image = createTarget(width, height);
  setRenderTarget(image);
  setClipRect(nullptr);
  bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
  if (ok) {
    setBlendMode(SDL_BLENDMODE_NONE);
    setDrawColor(0, 0, 0, 0);
    clear();
    applyEffect(t, prog, time);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    ok = glGetError() == GL_NO_ERROR;
  }
  setRenderTarget(previousTarget);
  setClipRect(previousClip ? &*previousClip : nullptr);
  setBlendMode(previousBlend);
  setDrawColor(previousColor.r, previousColor.g, previousColor.b, previousColor.a);
  destroyTexture(image);
  return ok;
}

void GLContext::applyEffect(Texture *t, unsigned int prog, float time) {
  if (!prog)
    return;
  applyTarget();
  drawEffect(t, prog, time, currentTargetW(), currentTargetH());
}

void GLContext::applyEffect(Texture *t, unsigned int prog, float time,
                            const SDL_Rect &destination) {
  if (!prog || destination.w <= 0 || destination.h <= 0)
    return;
  if (clipEnabled_ && (destination.x >= clip_.x + clip_.w || destination.y >= clip_.y + clip_.h ||
      destination.x + destination.w <= clip_.x || destination.y + destination.h <= clip_.y))
    return;
  applyTarget();
  const int viewportY = currentTargetFlipY()
      ? currentTargetH() - destination.y - destination.h : destination.y;
  glViewport(destination.x, viewportY, destination.w, destination.h);
  const auto previousBlend = blend_;
  setBlendMode(SDL_BLENDMODE_BLEND);
  drawEffect(t, prog, time, destination.w, destination.h);
  setBlendMode(previousBlend);
  applyTarget();
}

void GLContext::drawEffect(Texture *t, unsigned int prog, float time, int width, int height) {
  if (width <= 0 || height <= 0)
    return;
  glUseProgram(prog);

  // Projection: same encoding as uploadProj for the built-in shaders
  int locProj = glGetUniformLocation(prog, "uProj");
  if (locProj >= 0) {
    const float flip = currentTargetFlipY() ? -1.0f : 1.0f;
    const float yOff = currentTargetFlipY() ? 1.0f : -1.0f;
    glUniform4f(locProj, 2.0f / width, 2.0f / height, yOff, flip);
  }
  int locTime = glGetUniformLocation(prog, "uTime");
  if (locTime >= 0)
    glUniform1f(locTime, time);
  int locRes = glGetUniformLocation(prog, "uResolution");
  if (locRes >= 0)
    glUniform2f(locRes, static_cast<float>(width), static_cast<float>(height));

  // Texture (optional – procedural effects may not declare uTex)
  if (t && t->id) {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, t->id);
    int locTex = glGetUniformLocation(prog, "uTex");
    if (locTex >= 0)
      glUniform1i(locTex, 0);
  }

  // Full-screen quad
  issueQuad(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f,
            0.0f, 1.0f, 1.0f);
}

} // namespace mx
