#include "mxvk.h"
#include "mesh.hpp"

#include <GLES3/gl3.h>
#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#include "../web_gamepad.h"
#endif

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <iterator>
#include <limits>
#include <memory>
#include <sstream>
#include <unordered_map>
#include <utility>

namespace mxvk_gl {
int open_audio();
void close_audio();
}

namespace {
using namespace mxvk_gl;

constexpr char quad_vertex[] = R"(#version 300 es
layout(location=0) in vec2 position;
layout(location=1) in vec2 uv;
layout(std140) uniform SpritePushConstants {
    float screenWidth, screenHeight, spritePosX, spritePosY;
    float spriteSizeW, spriteSizeH, effectsOn, padding2;
    vec4 params;
} pc;
out highp vec2 out_uv;
void main() {
    vec2 size = vec2(pc.spriteSizeW, pc.spriteSizeH);
    vec2 p = (position - 0.5) * size;
    float c = cos(radians(pc.padding2)), s = sin(radians(pc.padding2));
    p = mat2(c, s, -s, c) * p + 0.5 * size + vec2(pc.spritePosX, pc.spritePosY);
    gl_Position = vec4(p / vec2(pc.screenWidth, pc.screenHeight) * vec2(2, -2) + vec2(-1, 1), 0, 1);
    out_uv = uv;
}
)";

constexpr char post_vertex[] = R"(#version 300 es
layout(location=0) in vec2 position;
out highp vec2 out_uv;
void main() {
    gl_Position = vec4(position * 2.0 - 1.0, 0, 1);
    out_uv = position;
}
)";

constexpr char copy_fragment[] = R"(#version 300 es
precision highp float;
in vec2 out_uv;
uniform sampler2D sprite_tex;
out vec4 color;
void main() { color = texture(sprite_tex, out_uv); }
)";

constexpr char billboard_vertex[] = R"(#version 300 es
layout(location=0) in vec2 position;
layout(location=1) in vec2 uv;
layout(std140) uniform CameraUBO { mat4 view, proj; } camera;
layout(std140) uniform Sprite3DPushConstants {
    vec4 position_size_x, color, size_y_rotation_alpha;
} pc;
out highp vec2 out_uv;
out highp vec4 out_color;
void main() {
    vec2 size = vec2(pc.position_size_x.w, pc.size_y_rotation_alpha.x);
    float c = cos(pc.size_y_rotation_alpha.y), s = sin(pc.size_y_rotation_alpha.y);
    vec4 center = camera.view * vec4(pc.position_size_x.xyz, 1.0);
    gl_Position = camera.proj * (center + vec4(mat2(c, s, -s, c) * (position * size), 0, 0));
    out_uv = uv;
    out_color = pc.color;
}
)";

constexpr char billboard_fragment[] = R"(#version 300 es
precision highp float;
in vec2 out_uv;
in vec4 out_color;
uniform sampler2D sprite_tex;
layout(std140) uniform Sprite3DPushConstants {
    vec4 position_size_x, color, size_y_rotation_alpha;
} pc;
out vec4 frag_color;
void main() {
    frag_color = texture(sprite_tex, out_uv) * out_color;
    if (frag_color.a < pc.size_y_rotation_alpha.z) discard;
}
)";

using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)>;
using Font = std::unique_ptr<TTF_Font, decltype(&TTF_CloseFont)>;

struct Texture {
    GLuint id = 0;
    int width = 0, height = 0;
    ~Texture() { if (id) glDeleteTextures(1, &id); }
};

struct Program {
    GLuint id = 0;
    GLint sprite_color = -1;
    ~Program() { if (id) glDeleteProgram(id); }
};

struct Sprite {
    Texture texture;
    std::unique_ptr<Texture> layers;
    std::unique_ptr<Program> shader;
    Vec4 params{};
    bool effects = true;
};

struct Billboard {
    Texture texture;
    std::unique_ptr<Program> shader;
    bool depth_test = true, depth_write = false;
};

struct Model {
    std::unique_ptr<Program> shader;
    GLuint vao = 0, buffer = 0;
    std::vector<MeshRange> ranges;
    std::vector<std::shared_ptr<Texture>> textures;
    bool blend = false;
    Vec3 center{};
    float scale = 1;
    Vec4 params{0, 0, 0, 1};
    ~Model() {
        if (vao) glDeleteVertexArrays(1, &vao);
        if (buffer) glDeleteBuffers(1, &buffer);
    }
};

struct Console {
    Font font{nullptr, TTF_CloseFont};
    bool visible = false, fullscreen = false;
    std::string path, prompt, input, reading;
    size_t read_index = 0;
    std::deque<std::string> log, commands;
};

struct Window {
    SDL_Window *window = nullptr;
    SDL_GLContext context = nullptr;
    SDL_GameController *gamepad = nullptr;
    EmscriptenGamepadEvent browser_pad{};
    int browser_index = -1, browser_count = 0;
    double stick_x = 0, stick_y = 0;
    bool running = false, headless = false, vsync = true, frame = false, readback = false;
    bool audio = false, ttf = false, image = false, post_time = false;
    int width = 0, height = 0, fixed_width = 0, fixed_height = 0;
    int key = 0, button = 0, music = -1;
    float wheel = 0;
    Vec4 clear{0, 0, 0, 1}, post_params{};
    Mat4 view = translate({0, 0, -5});
    float fov = 45, near_clip = 0.1f, far_clip = 100;
    GLuint quad = 0, quad_buffer = 0, uniforms = 0, fbo = 0, depth = 0;
    GLuint billboard_quad = 0, billboard_buffer = 0, billboard_uniforms = 0;
    Texture scene, white;
    std::unique_ptr<Program> copy, sprite_shader, post;
    std::unordered_map<int, std::unique_ptr<Sprite>> sprites;
    std::unordered_map<int, std::unique_ptr<Billboard>> billboards;
    std::unordered_map<int, std::unique_ptr<Model>> models;
    Font font{nullptr, TTF_CloseFont}, preview_font{nullptr, TTF_CloseFont};
    std::unordered_map<std::string, std::unique_ptr<Texture>> text_cache;
    std::vector<unsigned char> pixels;
    int pixel_width = 0, pixel_height = 0;
    Console console;
    Uint64 opened = 0, last_frame = 0;
    ~Window() {
        if (gamepad) SDL_GameControllerClose(gamepad);
        if (audio) close_audio();
        sprites.clear();
        billboards.clear();
        models.clear();
        text_cache.clear();
        copy.reset();
        sprite_shader.reset();
        post.reset();
        if (scene.id) glDeleteTextures(1, &scene.id);
        if (white.id) glDeleteTextures(1, &white.id);
        scene.id = white.id = 0;
        if (fbo) glDeleteFramebuffers(1, &fbo);
        if (depth) glDeleteRenderbuffers(1, &depth);
        if (quad) glDeleteVertexArrays(1, &quad);
        if (quad_buffer) glDeleteBuffers(1, &quad_buffer);
        if (uniforms) glDeleteBuffers(1, &uniforms);
        if (billboard_quad) glDeleteVertexArrays(1, &billboard_quad);
        if (billboard_buffer) glDeleteBuffers(1, &billboard_buffer);
        if (billboard_uniforms) glDeleteBuffers(1, &billboard_uniforms);
        console.font.reset();
        font.reset();
        preview_font.reset();
        if (ttf) TTF_Quit();
        if (image) IMG_Quit();
        if (context) SDL_GL_DeleteContext(context);
        if (window) SDL_DestroyWindow(window);
        SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER);
    }
};

std::unique_ptr<Window> window;
int next_handle = 1;

int error(const char *operation, const char *detail) {
    std::fprintf(stderr, "mxvk_gl: %s: %s\n", operation, detail ? detail : "");
    return 0;
}

bool named(const char *path) { return path && *path; }

GLuint compile(GLenum stage, const char *source, const char *label) {
    const auto shader = glCreateShader(stage);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok)
        return shader;
    char message[2048]{};
    glGetShaderInfoLog(shader, sizeof(message), nullptr, message);
    error(label, message);
    glDeleteShader(shader);
    return 0;
}

std::string shader_source(const char *path) {
    std::string filename(path);
    if (filename.ends_with(".spv"))
        filename += ".gles";
    std::ifstream stream(filename);
    if (!stream)
        error("could not open GLSL ES shader", filename.c_str());
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

std::unique_ptr<Program> program(const char *vert, const char *frag,
                                 const char *default_vert, const char *default_frag,
                                 bool billboard = false) {
    const auto vertex_source = named(vert) ? shader_source(vert) : std::string(default_vert);
    const auto fragment_source = named(frag) ? shader_source(frag) : std::string(default_frag);
    if (vertex_source.empty() || fragment_source.empty())
        return {};
    const GLuint vertex = compile(GL_VERTEX_SHADER, vertex_source.c_str(), named(vert) ? vert : "sprite vertex");
    if (!vertex)
        return {};
    const GLuint fragment = compile(GL_FRAGMENT_SHADER, fragment_source.c_str(), named(frag) ? frag : "copy fragment");
    auto result = std::make_unique<Program>();
    if (fragment) {
        result->id = glCreateProgram();
        glAttachShader(result->id, vertex);
        glAttachShader(result->id, fragment);
        glLinkProgram(result->id);
        glDeleteShader(fragment);
    }
    glDeleteShader(vertex);
    if (!result->id)
        return {};
    GLint linked = 0;
    glGetProgramiv(result->id, GL_LINK_STATUS, &linked);
    if (!linked) {
        char message[2048]{};
        glGetProgramInfoLog(result->id, sizeof(message), nullptr, message);
        error(named(frag) ? frag : "link shader", message);
        return {};
    }
    // GLES 3.0 has no layout(binding) on uniform blocks. The billboard camera
    // shares binding zero with models and 2D draws, and its push constants use one.
    const GLuint billboard_constants = billboard
        ? glGetUniformBlockIndex(result->id, "Sprite3DPushConstants") : GL_INVALID_INDEX;
    GLint blocks = 0;
    glGetProgramiv(result->id, GL_ACTIVE_UNIFORM_BLOCKS, &blocks);
    for (GLint block = 0; block < blocks; ++block) {
        GLint size = 0;
        glGetActiveUniformBlockiv(result->id, block, GL_UNIFORM_BLOCK_DATA_SIZE, &size);
        const bool push_constants = static_cast<GLuint>(block) == billboard_constants;
        if (size > (push_constants ? 48 : 208)) {
            error("unsupported uniform block", named(frag) ? frag : vert);
            return {};
        }
        glUniformBlockBinding(result->id, block, push_constants ? 1 : 0);
    }
    // Space Rox uses a lone color at push-constant offset 32. SPIRV-Cross
    // emits that layout as a flat vec4 array on GLES 3.
    result->sprite_color = glGetUniformLocation(result->id, "SpriteConstants[2]");
    // A single input image is available on unit zero, the initial sampler value.
    return result;
}

void texture_filter(bool linear) {
    const GLint mode = linear ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mode);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, mode);
}

bool allocate(Texture &texture, int width, int height, const void *pixels) {
    GLint limit = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
    if (width <= 0 || height <= 0 || width > limit || height > limit)
        return error("invalid texture dimensions", "dimensions exceed the GLES texture limit");
    if (!texture.id) {
        glGenTextures(1, &texture.id);
        glBindTexture(GL_TEXTURE_2D, texture.id);
        texture_filter(true);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    } else {
        glBindTexture(GL_TEXTURE_2D, texture.id);
    }
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    if (glGetError() != GL_NO_ERROR)
        return error("texture upload failed", "glTexImage2D");
    texture.width = width;
    texture.height = height;
    return true;
}

bool upload(Texture &texture, SDL_Surface *source) {
    Surface rgba(SDL_ConvertSurfaceFormat(source, SDL_PIXELFORMAT_RGBA32, 0), SDL_FreeSurface);
    if (!rgba)
        return error("convert image", SDL_GetError());
    glPixelStorei(GL_UNPACK_ROW_LENGTH, rgba->pitch / 4);
    const bool ok = allocate(texture, rgba->w, rgba->h, rgba->pixels);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    return ok;
}

bool load_model_textures(Model &model, const char *manifest, const char *base) {
    std::ifstream file(manifest);
    if (!file)
        return error(manifest, "could not open model texture manifest");
    std::unordered_map<std::string, std::shared_ptr<Texture>> loaded;
    std::string line;
    while (std::getline(file, line)) {
        const auto first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos || line[first] == '#')
            continue;
        const auto last = line.find_last_not_of(" \t\r");
        auto path = std::filesystem::path(line.substr(first, last - first + 1));
        if (named(base))
            path = std::filesystem::path(base) / path;
        const auto filename = path.string();
        auto [entry, added] = loaded.try_emplace(filename);
        if (added) {
            Surface image(IMG_Load(filename.c_str()), SDL_FreeSurface);
            if (!image)
                return error(filename.c_str(), IMG_GetError());
            entry->second = std::make_shared<Texture>();
            if (!upload(*entry->second, image.get()))
                return false;
        }
        model.textures.push_back(entry->second);
    }
    return file.eof();
}

Mat4 projection(const Window &w) {
    const float f = 1.f / std::tan(w.fov * pi / 360.f);
    const float d = w.near_clip - w.far_clip;
    return {
        f * w.height / w.width, 0, 0, 0, 0, f, 0, 0,
        0, 0, (w.far_clip + w.near_clip) / d, -1, 0, 0, 2 * w.far_clip * w.near_clip / d, 0
    };
}

bool resize(Window &w, int width, int height) {
    if (width == w.width && height == w.height)
        return true;
    if (!allocate(w.scene, width, height, nullptr))
        return false;
    glBindFramebuffer(GL_FRAMEBUFFER, w.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, w.scene.id, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, w.depth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, w.depth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        return error("resize render surface", "framebuffer incomplete");
    w.width = width;
    w.height = height;
    w.frame = false;
    return true;
}

bool begin(Window &w) {
    if (!w.running)
        return false;
    if (!w.frame) {
        glBindFramebuffer(GL_FRAMEBUFFER, w.fbo);
        glViewport(0, 0, w.width, w.height);
        glDepthMask(GL_TRUE);
        glClearColor(w.clear[0], w.clear[1], w.clear[2], w.clear[3]);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        w.frame = true;
    }
    return true;
}

void blend(bool enabled) {
    if (enabled) {
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    } else {
        glDisable(GL_BLEND);
    }
}

void quad(Window &w, const Program &shader, const Texture &texture,
          float x, float y, float width, float height, float rotation, bool effects,
          Vec4 params, bool alpha = true, float screen_width = 0, float screen_height = 0) {
    const float constants[] = {
        screen_width ? screen_width : float(w.width), screen_height ? screen_height : float(w.height),
        x, y, width, height, effects ? 1.0f : 0.0f, rotation, params[0], params[1], params[2], params[3]
    };
    glDisable(GL_DEPTH_TEST);
    blend(alpha);
    glUseProgram(shader.id);
    glBindBuffer(GL_UNIFORM_BUFFER, w.uniforms);
    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(constants), constants);
    if (shader.sprite_color >= 0)
        glUniform4fv(shader.sprite_color, 1, params.data());
    glBindTexture(GL_TEXTURE_2D, texture.id);
    glBindVertexArray(w.quad);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

template<typename T>
T *find(const std::unordered_map<int, std::unique_ptr<T>> &items, int id) {
    const auto entry = items.find(id);
    return entry == items.end() ? nullptr : entry->second.get();
}

SDL_Color rgba8(int r, int g, int b, int a) {
    const auto channel = [](int n) { return static_cast<Uint8>(std::clamp(n, 0, 255)); };
    return {channel(r), channel(g), channel(b), channel(a)};
}

bool set_font(Font &font, const char *path, int size) {
    if (!named(path) || size <= 0)
        return false;
    Font loaded(TTF_OpenFont(path, size), TTF_CloseFont);
    if (!loaded)
        return error(path, TTF_GetError());
    font = std::move(loaded);
    window->text_cache.clear();
    return true;
}

bool draw_text(Window &w, TTF_Font *font, const char *text, int x, int y, SDL_Color color,
               int screen_width = 0, int screen_height = 0) {
    if (!font || !text)
        return false;
    if (!*text)
        return true;
    std::string key(reinterpret_cast<const char *>(&font), sizeof(font));
    key.append({char(color.r), char(color.g), char(color.b), char(color.a)});
    key += text;
    auto found = w.text_cache.find(key);
    if (found == w.text_cache.end()) {
        Surface surface(TTF_RenderUTF8_Blended(font, text, color), SDL_FreeSurface);
        if (!surface)
            return error("render text", TTF_GetError());
        auto texture = std::make_unique<Texture>();
        if (!upload(*texture, surface.get()))
            return false;
        if (w.text_cache.size() >= 256)
            w.text_cache.clear();
        found = w.text_cache.emplace(std::move(key), std::move(texture)).first;
    }
    const auto &texture = *found->second;
    quad(w, *w.sprite_shader, texture, x, y, texture.width, texture.height, 0, false, {},
         true, screen_width, screen_height);
    return true;
}

void draw_console(Window &w, int width, int height) {
    auto &c = w.console;
    if (!c.visible || !c.font)
        return;
    const int line_height = std::max(1, TTF_FontLineSkip(c.font.get()));
    const int panel_height = c.fullscreen ? height : height / 3;
    const int lines = std::min<int>(c.log.size(), std::max(0, (panel_height - 16) / line_height - 1));
    glEnable(GL_SCISSOR_TEST);
    glScissor(0, height - panel_height, width, panel_height);
    glClearColor(0.04f, 0.05f, 0.09f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    const SDL_Color color{228, 240, 255, 255};
    for (int i = 0; i < lines; ++i)
        draw_text(w, c.font.get(), c.log[c.log.size() - lines + i].c_str(),
                  8, 8 + i * line_height, color, width, height);
    draw_text(w, c.font.get(), (c.prompt + c.input + "_").c_str(),
              8, 8 + lines * line_height, color, width, height);
    glDisable(GL_SCISSOR_TEST);
}

void sample_gamepads(Window &w) {
    w.browser_count = web_gamepads(w.browser_index, &w.browser_pad);
    // While held, the touch stick supplies the first pad's left axes.
    // Keep physical buttons, triggers and the right stick available.
    if (w.stick_x == 0 && w.stick_y == 0) return;
    if (w.browser_count == 0) w.browser_count = 1;
    if (w.browser_index != 0) return;
    if (!w.browser_pad.connected) w.browser_pad = {};
    w.browser_pad.connected = true;
    if (w.browser_pad.numAxes < 2) w.browser_pad.numAxes = 2;
    w.browser_pad.axis[0] = w.stick_x;
    w.browser_pad.axis[1] = w.stick_y;
}

void pump(Window &w) {
    sample_gamepads(w);
    SDL_Event event;
    auto &console = w.console;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_QUIT:
            w.running = false;
            break;
        case SDL_KEYDOWN: {
            const auto key = event.key.keysym.sym;
            if (console.font && key == SDLK_F3 && !event.key.repeat) {
                console.visible = !console.visible;
                if (console.visible) SDL_StartTextInput(); else SDL_StopTextInput();
            } else if (console.visible) {
                if ((key == SDLK_RETURN || key == SDLK_KP_ENTER) && !console.input.empty()) {
                    if (console.commands.size() < 32) console.commands.push_back(console.input);
                    mxvk_console_print((console.prompt + console.input).c_str());
                    console.input.clear();
                } else if (key == SDLK_BACKSPACE && !console.input.empty()) {
                    size_t last = console.input.size() - 1;
                    while (last && (static_cast<unsigned char>(console.input[last]) & 0xc0) == 0x80)
                        --last;
                    console.input.resize(last);
                }
            } else {
                w.key = key;
            }
            break;
        }
        case SDL_TEXTINPUT:
            if (console.visible && console.input.size() + std::strlen(event.text.text) < 256)
                console.input += event.text.text;
            break;
        case SDL_MOUSEBUTTONDOWN:
            if (!console.visible) w.button = event.button.button;
            break;
        case SDL_MOUSEWHEEL:
            if (!console.visible)
                w.wheel += (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1) * event.wheel.preciseY;
            break;
        }
    }
}

int drawable_size(Window &w, int &width, int &height) {
    SDL_GL_GetDrawableSize(w.window, &width, &height);
    return width > 0 && height > 0;
}

void yield_frame(Window &w) {
    if (!w.headless) {
#ifdef __EMSCRIPTEN__
        const auto now = SDL_GetTicks64();
        const auto elapsed = now - w.last_frame;
        emscripten_sleep(w.vsync && elapsed < 16 ? unsigned(16 - elapsed) : 0);
#endif
        w.last_frame = SDL_GetTicks64();
    }
}

int open_window(const char *title, int width, int height, bool headless, bool fullscreen, bool vsync) {
    if (window || width <= 0 || height <= 0)
        return 0;
    auto w = std::make_unique<Window>();
#ifdef __EMSCRIPTEN__
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_KEYBOARD_ELEMENT, "#canvas");
#endif
    if (SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) < 0)
        return error("initialize SDL", SDL_GetError());
    w->ttf = TTF_Init() == 0;
    if (!w->ttf)
        return error("initialize fonts", TTF_GetError());
    w->image = true;
    if (!(IMG_Init(IMG_INIT_PNG) & IMG_INIT_PNG))
        return error("initialize PNG loader", IMG_GetError());
    w->audio = open_audio() != 0;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
    w->window = SDL_CreateWindow(named(title) ? title : "MXVK", SDL_WINDOWPOS_UNDEFINED,
                                 SDL_WINDOWPOS_UNDEFINED, width, height,
                                 SDL_WINDOW_OPENGL | (headless ? SDL_WINDOW_HIDDEN : SDL_WINDOW_SHOWN));
    if (!w->window)
        return error("create window", SDL_GetError());
    w->context = SDL_GL_CreateContext(w->window);
    if (!w->context)
        return error("create GLES 3 / WebGL 2 context", SDL_GetError());
    w->headless = headless;
    w->readback = headless;
    w->vsync = vsync;
    if (headless) {
        w->fixed_width = width;
        w->fixed_height = height;
    }
#ifndef __EMSCRIPTEN__
    SDL_GL_SetSwapInterval(vsync ? 1 : 0);
#endif
    const float vertices[]{0, 0, 0, 0, 1, 0, 1, 0, 0, 1, 0, 1, 1, 1, 1, 1};
    glGenVertexArrays(1, &w->quad);
    glBindVertexArray(w->quad);
    glGenBuffers(1, &w->quad_buffer);
    glBindBuffer(GL_ARRAY_BUFFER, w->quad_buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void *>(2 * sizeof(float)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glGenBuffers(1, &w->uniforms);
    glBindBuffer(GL_UNIFORM_BUFFER, w->uniforms);
    glBufferData(GL_UNIFORM_BUFFER, 208, nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, w->uniforms);
    glGenFramebuffers(1, &w->fbo);
    glGenRenderbuffers(1, &w->depth);
    const unsigned char white[]{255, 255, 255, 255};
    if (!allocate(w->white, 1, 1, white) || !resize(*w, width, height))
        return 0;
    w->sprite_shader = program(nullptr, nullptr, quad_vertex, copy_fragment);
    w->copy = program(nullptr, nullptr, post_vertex, copy_fragment);
    if (!w->sprite_shader || !w->copy)
        return 0;
    w->running = true;
    w->last_frame = w->opened = SDL_GetTicks64();
    SDL_StopTextInput();
    window = std::move(w);
    if (named(title))
        mxvk_window_title(title);
    if (fullscreen)
        mxvk_window_fullscreen(1);
    return 1;
}
} // namespace

int mxvk_open(const char *title, int width, int height) {
    return mxvk_open_window(title, width, height, 0, 1);
}

int mxvk_open_window(const char *title, int width, int height, int fullscreen, int vsync) {
    return open_window(title, width, height, false, fullscreen != 0, vsync != 0);
}

int mxvk_open_headless(int width, int height) {
    return open_window("MXVK", width, height, true, false, false);
}

void mxvk_close(void) { window.reset(); }
int mxvk_headless(void) { return window && window->headless; }
int mxvk_width(void) { return window ? window->width : 0; }
int mxvk_height(void) { return window ? window->height : 0; }
unsigned long long mxvk_ticks(void) { return SDL_GetTicks64(); }

void mxvk_delay(unsigned int milliseconds) {
#ifdef __EMSCRIPTEN__
    emscripten_sleep(milliseconds);
#else
    SDL_Delay(milliseconds);
#endif
}

int mxvk_running(void) {
    if (!window)
        return 0;
    auto &w = *window;
    pump(w);
    int width, height;
    if (!w.frame && !w.fixed_width && drawable_size(w, width, height) && !resize(w, width, height))
        w.running = false;
    return w.running;
}

int mxvk_clear_color(int red, int green, int blue, int alpha) {
    if (!window)
        return 0;
    const auto color = rgba8(red, green, blue, alpha);
    window->clear = {color.r / 255.f, color.g / 255.f, color.b / 255.f, color.a / 255.f};
    return 1;
}

int mxvk_present(void) {
    if (!window)
        return -1;
    auto &w = *window;
    if (!begin(w))
        return 0;
    int width, height;
    if (drawable_size(w, width, height)) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, width, height);
        Vec4 params = w.post_params;
        if (w.post_time) params[0] = (SDL_GetTicks64() - w.opened) / 1000.f;
        quad(w, w.post ? *w.post : *w.copy, w.scene, 0, 0, w.width, w.height, 0, true, params, false);
        if (w.readback) {
            w.pixel_width = width;
            w.pixel_height = height;
            w.pixels.resize(static_cast<size_t>(width) * height * 4);
            glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, w.pixels.data());
        }
        draw_console(w, width, height);
        SDL_GL_SwapWindow(w.window);
    }
    w.frame = false;
    yield_frame(w);
    return mxvk_running();
}

int mxvk_render_size(int width, int height) {
    if (!window || width < 0 || height < 0 || ((!width) != (!height)) || (window->headless && !width))
        return 0;
    if (width && !resize(*window, width, height))
        return 0;
    window->fixed_width = width;
    window->fixed_height = height;
    return 1;
}

int mxvk_window_title(const char *title) {
    if (!window || !named(title))
        return 0;
    SDL_SetWindowTitle(window->window, title);
#ifdef __EMSCRIPTEN__
    emscripten_set_window_title(title);
#endif
    return 1;
}

int mxvk_window_resizable(int enabled) {
    if (!window || window->headless)
        return 0;
    SDL_SetWindowResizable(window->window, enabled ? SDL_TRUE : SDL_FALSE);
    return 1;
}

int mxvk_window_fullscreen(int enabled) {
    if (!window || window->headless)
        return 0;
#ifdef __EMSCRIPTEN__
    if (enabled) {
        EmscriptenFullscreenStrategy strategy{};
        strategy.scaleMode = EMSCRIPTEN_FULLSCREEN_SCALE_ASPECT;
        strategy.canvasResolutionScaleMode = EMSCRIPTEN_FULLSCREEN_CANVAS_SCALE_STDDEF;
        strategy.filteringMode = EMSCRIPTEN_FULLSCREEN_FILTERING_DEFAULT;
        const auto result = emscripten_request_fullscreen_strategy("#canvas", true, &strategy);
        return result == EMSCRIPTEN_RESULT_SUCCESS || result == EMSCRIPTEN_RESULT_DEFERRED;
    }
    return emscripten_exit_fullscreen() == EMSCRIPTEN_RESULT_SUCCESS;
#else
    return SDL_SetWindowFullscreen(window->window, enabled ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0) == 0;
#endif
}

int mxvk_cursor(int visible) { return window && SDL_ShowCursor(visible ? SDL_ENABLE : SDL_DISABLE) >= 0; }
int mxvk_key(void) { return window ? std::exchange(window->key, 0) : 0; }
int mxvk_mouse_button(void) { return window ? std::exchange(window->button, 0) : 0; }
float mxvk_mouse_wheel_y(void) { return window ? std::exchange(window->wheel, 0.f) : 0.f; }

int mxvk_key_down(int key) {
    if (!window || window->console.visible)
        return 0;
    int count = 0;
    const auto *keys = SDL_GetKeyboardState(&count);
    const auto index = SDL_GetScancodeFromKey(key);
    return index > SDL_SCANCODE_UNKNOWN && index < count && keys[index];
}

int mxvk_mouse_button_down(int button) {
    return window && !window->console.visible && button >= 1 && button <= 5 &&
           (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON(button));
}

float mxvk_mouse_x(void) {
    int x = 0;
    if (window) SDL_GetMouseState(&x, nullptr);
    return x;
}

float mxvk_mouse_y(void) {
    int y = 0;
    if (window) SDL_GetMouseState(nullptr, &y);
    return y;
}

extern "C" EMSCRIPTEN_KEEPALIVE void mxvk_touch_stick(double x, double y) {
    if (!window) return;
    window->stick_x = x >= -1 && x <= 1 ? x : 0;
    window->stick_y = y >= -1 && y <= 1 ? y : 0;
}

int mxvk_gamepads(void) {
    int count = 0;
    if (window && !window->headless && window->browser_count)
        return window->browser_count;
    if (window && !window->headless)
        for (int i = 0, size = SDL_NumJoysticks(); i < size; ++i)
            if (SDL_IsGameController(i)) ++count;
    return count;
}

int mxvk_gamepad_open(int index) {
    if (!window || window->headless || index < 0)
        return 0;
    // SDL2's controller database may not recognize browser joystick names.
    if (window->browser_count) {
        if (index >= window->browser_count) return 0;
        mxvk_gamepad_close();
        window->browser_index = index;
        sample_gamepads(*window);
        return window->browser_pad.connected;
    }
    for (int i = 0, size = SDL_NumJoysticks(); i < size; ++i) {
        if (SDL_IsGameController(i) && index-- == 0) {
            auto *pad = SDL_GameControllerOpen(i);
            if (!pad)
                return error("open gamepad", SDL_GetError());
            mxvk_gamepad_close();
            window->gamepad = pad;
            return 1;
        }
    }
    return 0;
}

void mxvk_gamepad_close(void) {
    if (window) {
        window->browser_index = -1;
        window->browser_pad.connected = false;
    }
    if (window && window->gamepad)
        SDL_GameControllerClose(std::exchange(window->gamepad, nullptr));
}

int mxvk_gamepad_button(int button) {
    if (window && window->browser_index >= 0)
        return web_button(&window->browser_pad, button);
    if (!window || !window->gamepad || button < 0 || button >= SDL_CONTROLLER_BUTTON_MAX)
        return 0;
    return SDL_GameControllerGetButton(window->gamepad, static_cast<SDL_GameControllerButton>(button));
}

int mxvk_gamepad_axis(int axis) {
    if (window && window->browser_index >= 0)
        return web_axis(&window->browser_pad, axis);
    if (!window || !window->gamepad || axis < 0 || axis >= SDL_CONTROLLER_AXIS_MAX)
        return 0;
    return SDL_GameControllerGetAxis(window->gamepad, static_cast<SDL_GameControllerAxis>(axis));
}

int mxvk_readback(int enabled) {
    if (!window)
        return 0;
    window->readback = enabled != 0;
    if (!enabled) window->pixels.clear();
    return 1;
}

long long mxvk_pixel(int x, int y) {
    if (!window || window->pixels.empty() || x < 0 || y < 0 ||
        x >= window->pixel_width || y >= window->pixel_height)
        return -1;
    const size_t index = (static_cast<size_t>(window->pixel_height - y - 1) * window->pixel_width + x) * 4;
    const auto *p = window->pixels.data() + index;
    return (static_cast<long long>(p[0]) << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
}

int mxvk_snapshot(const char *path) {
    if (!window || !named(path) || window->pixels.empty())
        return 0;
    const int width = window->pixel_width, height = window->pixel_height;
    Surface surface(SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_RGBA32), SDL_FreeSurface);
    if (!surface)
        return error("create snapshot", SDL_GetError());
    for (int y = 0; y < height; ++y)
        std::memcpy(static_cast<unsigned char *>(surface->pixels) + y * surface->pitch,
                    window->pixels.data() + static_cast<size_t>(height - y - 1) * width * 4, width * 4);
    return IMG_SavePNG(surface.get(), path) == 0 || error(path, IMG_GetError());
}

int mxvk_font(const char *path, int size) { return window && set_font(window->font, path, size); }
int mxvk_preview_font(const char *path, int size) { return window && set_font(window->preview_font, path, size); }
int mxvk_font_default(int size) { return mxvk_font("data/font.ttf", size); }

int mxvk_text(const char *text, int x, int y, int r, int g, int b, int a) {
    return window && begin(*window) && draw_text(*window, window->font.get(), text, x, y, rgba8(r, g, b, a));
}

int mxvk_preview_text(const char *text, int x, int y, int r, int g, int b, int a) {
    return window && begin(*window) && draw_text(*window, window->preview_font.get(), text, x, y, rgba8(r, g, b, a));
}

int mxvk_text_width(const char *text) {
    int width = 0;
    if (window && window->font && text)
        TTF_SizeUTF8(window->font.get(), text, &width, nullptr);
    return width;
}

int mxvk_text_height(const char *text) {
    int height = 0;
    if (window && window->font && text)
        TTF_SizeUTF8(window->font.get(), text, nullptr, &height);
    return height;
}

namespace {
std::unique_ptr<Sprite> make_sprite(const char *vert, const char *frag) {
    auto sprite = std::make_unique<Sprite>();
    if (named(vert) || named(frag)) {
        sprite->shader = program(vert, frag, quad_vertex, copy_fragment);
        if (!sprite->shader)
            return {};
    }
    return sprite;
}

int add_sprite(std::unique_ptr<Sprite> sprite) {
    const int handle = next_handle++;
    window->sprites.emplace(handle, std::move(sprite));
    return handle;
}

Sprite *get_sprite(int handle) { return window ? find(window->sprites, handle) : nullptr; }

int draw_sprite(Sprite &sprite, float x, float y, float width, float height, float angle) {
    if (!(width > 0 && height > 0 && std::isfinite(width) && std::isfinite(height) &&
          std::isfinite(angle)) || !begin(*window))
        return 0;
    if (sprite.layers) {
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D_ARRAY, sprite.layers->id);
        glActiveTexture(GL_TEXTURE0);
    }
    quad(*window, sprite.shader ? *sprite.shader : *window->sprite_shader, sprite.texture,
         x, y, width, height, angle, sprite.effects, sprite.params);
    return 1;
}
} // namespace

int mxvk_sprite_create(int width, int height, const char *vert, const char *frag) {
    if (!window)
        return 0;
    auto sprite = make_sprite(vert, frag);
    return sprite && allocate(sprite->texture, width, height, nullptr) ? add_sprite(std::move(sprite)) : 0;
}

int mxvk_sprite_load(const char *path, const char *vert, const char *frag) {
    if (!window || !named(path))
        return 0;
    Surface surface(IMG_Load(path), SDL_FreeSurface);
    if (!surface)
        return error(path, IMG_GetError());
    auto sprite = make_sprite(vert, frag);
    return sprite && upload(sprite->texture, surface.get()) ? add_sprite(std::move(sprite)) : 0;
}

int mxvk_sprite_destroy(int sprite) { return window && window->sprites.erase(sprite); }
int mxvk_sprite_load_layers(int sprite, const char *directory, const char *filenames, const char *frag) {
    auto *s = get_sprite(sprite);
    if (!s || !directory || !named(filenames) || !named(frag))
        return 0;
    GLint limit = 0;
    glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &limit);
    std::istringstream lines(filenames);
    std::vector<std::string> names;
    for (std::string name; std::getline(lines, name);) {
        if (name.ends_with('\r')) name.pop_back();
        if (name.empty()) continue;
        if (names.size() >= static_cast<size_t>(limit))
            return error(frag, "too many texture layers");
        names.push_back((std::filesystem::path(directory) / name).string());
    }
    if (names.empty())
        return error(frag, "no texture layers");

    auto shader = program(nullptr, frag, quad_vertex, copy_fragment);
    if (!shader) return 0;
    // SPIRV-Cross drops sampler bindings in ES 3.0. Keep the sprite on
    // unit zero and assign the array sampler to MXVK's layer binding.
    GLint count = 0;
    glGetProgramiv(shader->id, GL_ACTIVE_UNIFORMS, &count);
    GLint sampler = -1;
    for (GLint i = 0; i < count; ++i) {
        char name[256];
        GLint size = 0;
        GLenum type = 0;
        glGetActiveUniform(shader->id, i, sizeof(name), nullptr, &size, &type, name);
        if (type == GL_SAMPLER_2D_ARRAY) {
            sampler = glGetUniformLocation(shader->id, name);
            break;
        }
    }
    if (sampler < 0) return error(frag, "missing sampler2DArray");
    glUseProgram(shader->id);
    glUniform1i(sampler, 2);

    auto layers = std::make_unique<Texture>();
    glGenTextures(1, &layers->id);
    glBindTexture(GL_TEXTURE_2D_ARRAY, layers->id);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    for (size_t i = 0; i < names.size(); ++i) {
        const auto path = names[i].c_str();
        Surface image(IMG_Load(path), SDL_FreeSurface);
        if (!image) return error(path, IMG_GetError());
        Surface rgba(SDL_ConvertSurfaceFormat(image.get(), SDL_PIXELFORMAT_RGBA32, 0), SDL_FreeSurface);
        if (!rgba) return error(path, SDL_GetError());
        if (i == 0) {
            layers->width = rgba->w;
            layers->height = rgba->h;
            glTexStorage3D(GL_TEXTURE_2D_ARRAY, 1, GL_RGBA8, rgba->w, rgba->h, GLsizei(names.size()));
        } else if (rgba->w != layers->width || rgba->h != layers->height) {
            return error(path, "texture layer dimensions do not match");
        }
        glPixelStorei(GL_UNPACK_ROW_LENGTH, rgba->pitch / 4);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, GLint(i), rgba->w, rgba->h, 1,
                        GL_RGBA, GL_UNSIGNED_BYTE, rgba->pixels);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        if (glGetError() != GL_NO_ERROR) return error(path, "texture layer upload failed");
    }
    s->layers = std::move(layers);
    s->shader = std::move(shader);
    return 1;
}

int mxvk_sprite_width(int sprite) { const auto *s = get_sprite(sprite); return s ? s->texture.width : 0; }
int mxvk_sprite_height(int sprite) { const auto *s = get_sprite(sprite); return s ? s->texture.height : 0; }

int mxvk_sprite_draw(int sprite, int x, int y, int width, int height) {
    auto *s = get_sprite(sprite);
    return s && draw_sprite(*s, x, y, width, height, 0);
}

int mxvk_sprite_rotate(int sprite, int x, int y, float scale_x, float scale_y, float radians) {
    auto *s = get_sprite(sprite);
    return s && draw_sprite(*s, x, y, s->texture.width * scale_x, s->texture.height * scale_y,
                            radians * 180.f / pi);
}

int mxvk_sprite_params(int sprite, float p1, float p2, float p3, float p4) {
    auto *s = get_sprite(sprite);
    if (!s) return 0;
    s->params = {p1, p2, p3, p4};
    return 1;
}

int mxvk_sprite_effects(int sprite, int enabled) {
    auto *s = get_sprite(sprite);
    if (!s) return 0;
    s->effects = enabled != 0;
    return 1;
}

int mxvk_sprite_filter(int sprite, int linear) {
    const auto *s = get_sprite(sprite);
    if (!s) return 0;
    glBindTexture(GL_TEXTURE_2D, s->texture.id);
    texture_filter(linear != 0);
    return 1;
}

int mxvk_sprite_fill(int sprite, int red, int green, int blue, int alpha) {
    auto *s = get_sprite(sprite);
    if (!s) return 0;
    const auto color = rgba8(red, green, blue, alpha);
    const std::array<unsigned char, 4> pixel{color.r, color.g, color.b, color.a};
    const std::vector pixels(static_cast<size_t>(s->texture.width) * s->texture.height, pixel);
    return allocate(s->texture, s->texture.width, s->texture.height, pixels.data());
}

int mxvk_sprite_upload_hex(int sprite, int width, int height, const char *rgba) {
    auto *s = get_sprite(sprite);
    if (!s || !rgba || width <= 0 || height <= 0)
        return 0;
    const size_t length = std::strlen(rgba);
    const auto row = static_cast<size_t>(width);
    if (length % 8 || (length / 8) % row || length / 8 / row != static_cast<size_t>(height))
        return 0;
    const size_t bytes = length / 2;
    std::vector<unsigned char> pixels(bytes);
    for (size_t i = 0; i < bytes; ++i) {
        unsigned channel = 0;
        const char *end = rgba + 2*i + 2;
        const auto result = std::from_chars(end - 2, end, channel, 16);
        if (result.ec != std::errc{} || result.ptr != end)
            return 0;
        pixels[i] = static_cast<unsigned char>(channel);
    }
    return allocate(s->texture, width, height, pixels.data());
}

int mxvk_post_shader(const char *frag) {
    if (!window || !named(frag))
        return 0;
    auto post = program(nullptr, frag, post_vertex, copy_fragment);
    if (!post)
        return 0;
    window->post = std::move(post);
    return 1;
}

int mxvk_post_params(float p1, float p2, float p3, float p4) {
    if (!window) return 0;
    window->post_params = {p1, p2, p3, p4};
    return 1;
}

int mxvk_post_time(int enabled) {
    if (!window) return 0;
    window->post_time = enabled != 0;
    return 1;
}

int mxvk_post_clear(void) {
    if (!window) return 0;
    window->post.reset();
    return 1;
}

int mxvk_camera(float x, float y, float z, float tx, float ty, float tz,
                float fov, float near_clip, float far_clip) {
    if (!window || !(fov > 0 && fov < 180 && near_clip > 0 && far_clip > near_clip && std::isfinite(far_clip)))
        return 0;
    const Vec3 eye{x, y, z};
    const Vec3 forward = unit(subtract({tx, ty, tz}, eye));
    const Vec3 side = unit(cross(forward, {0, 1, 0}));
    if (side == Vec3{})
        return 0;
    const Vec3 up = cross(side, forward);
    window->view = {
        side[0], up[0], -forward[0], 0,
        side[1], up[1], -forward[1], 0,
        side[2], up[2], -forward[2], 0,
        -dot(side, eye), -dot(up, eye), dot(forward, eye), 1
    };
    window->fov = fov;
    window->near_clip = near_clip;
    window->far_clip = far_clip;
    return 1;
}

int mxvk_model_load_ex(const char *path, const char *vert, const char *frag,
                       const char *texture_manifest, const char *texture_base, int alpha, int normalize) {
    if (!window || !named(path) || !named(vert) || !named(frag))
        return 0;
    auto model = std::make_unique<Model>();
    std::vector<Vertex> vertices;
    if (!load_obj(path, vertices, model->ranges) ||
        vertices.size() > static_cast<size_t>(std::numeric_limits<GLsizei>::max()))
        return error(path, "could not load OBJ geometry");
    if (named(texture_manifest) && !load_model_textures(*model, texture_manifest, texture_base))
        return 0;
    model->shader = program(vert, frag, "", "");
    if (!model->shader)
        return 0;
    model->blend = alpha != 0;
    if (normalize) {
        Vec3 low = vertices.front().position, high = low;
        for (const auto &v : vertices) {
            for (int i = 0; i < 3; ++i) {
                low[i] = std::min(low[i], v.position[i]);
                high[i] = std::max(high[i], v.position[i]);
            }
        }
        for (int i = 0; i < 3; ++i)
            model->center[i] = -(low[i] + high[i]) * 0.5f;
        const auto size = subtract(high, low);
        const float extent = *std::max_element(size.begin(), size.end());
        if (extent > 1e-6f) model->scale = 2.5f / extent;
    }
    glGenVertexArrays(1, &model->vao);
    glGenBuffers(1, &model->buffer);
    glBindVertexArray(model->vao);
    glBindBuffer(GL_ARRAY_BUFFER, model->buffer);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, position)));
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, uv)));
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, normal)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    if (glGetError() != GL_NO_ERROR)
        return error(path, "could not upload OBJ geometry");
    const int handle = next_handle++;
    window->models.emplace(handle, std::move(model));
    return handle;
}

int mxvk_model_load(const char *path, const char *vert, const char *frag,
                    const char *texture_manifest, const char *texture_base) {
    return mxvk_model_load_ex(path, vert, frag, texture_manifest, texture_base, 0, 0);
}

int mxvk_model_params(int model, float p1, float p2, float p3, float p4) {
    auto *m = window ? find(window->models, model) : nullptr;
    if (!m) return 0;
    m->params = {p1, p2, p3, p4};
    return 1;
}

int mxvk_model_draw(int model, float x, float y, float z, float rx, float ry, float rz, float scale) {
    const auto *m = window ? find(window->models, model) : nullptr;
    if (!m || !(scale > 0) || !std::isfinite(scale) || !std::isfinite(x) || !std::isfinite(y) ||
        !std::isfinite(z) || !std::isfinite(rx) || !std::isfinite(ry) || !std::isfinite(rz) || !begin(*window))
        return 0;
    auto &w = *window;
    const float s = scale * m->scale;
    const Mat4 scaling{s, 0, 0, 0, 0, s, 0, 0, 0, 0, s, 0, 0, 0, 0, 1};
    auto transform = translate({x, y, z});
    transform = multiply(transform, rotate(rx, 0));
    transform = multiply(transform, rotate(ry, 1));
    transform = multiply(transform, rotate(rz, 2));
    transform = multiply(transform, multiply(scaling, translate(m->center)));
    struct {
        Mat4 model, view, projection;
        Vec4 params;
    } constants{transform, w.view, projection(w), m->params};
    static_assert(sizeof(constants) == 208);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(m->blend ? GL_FALSE : GL_TRUE);
    blend(m->blend);
    glUseProgram(m->shader->id);
    glBindBuffer(GL_UNIFORM_BUFFER, w.uniforms);
    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(constants), &constants);
    glBindVertexArray(m->vao);
    if (m->textures.empty()) {
        glBindTexture(GL_TEXTURE_2D, w.white.id);
        const auto &last = m->ranges.back();
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(last.first + last.count));
    } else {
        for (const auto &range : m->ranges) {
            glBindTexture(GL_TEXTURE_2D, m->textures[std::min(range.texture, m->textures.size() - 1)]->id);
            glDrawArrays(GL_TRIANGLES, static_cast<GLint>(range.first), static_cast<GLsizei>(range.count));
        }
    }
    return 1;
}

int mxvk_model_destroy(int model) { return window && window->models.erase(model); }

int mxvk_console_attach_layout(const char *font, int size, const char *prompt, int fullscreen) {
    if (!window || !set_font(window->console.font, font, size))
        return 0;
    auto &c = window->console;
    c.fullscreen = fullscreen != 0;
    c.path = font;
    c.prompt = prompt ? prompt : "";
    return 1;
}

int mxvk_console_attach(const char *font, int size, const char *prompt) {
    return mxvk_console_attach_layout(font, size, prompt, 1);
}

int mxvk_console_set_font_size(int size) {
    return window && window->console.font && set_font(window->console.font, window->console.path.c_str(), size);
}

int mxvk_console_visible(void) { return window && window->console.visible; }

int mxvk_console_print(const char *text) {
    if (!window || !window->console.font || !text)
        return 0;
    auto &lines = window->console.log;
    std::istringstream input(text);
    for (std::string line; std::getline(input, line); ) {
        if (lines.size() >= 128) lines.pop_front();
        lines.push_back(std::move(line));
    }
    return 1;
}

int mxvk_console_log(const char *text) { return mxvk_console_print(text); }

int mxvk_console_read(void) {
    if (!window || !window->console.font) return -1;
    auto &c = window->console;
    if (c.reading.empty()) {
        if (c.commands.empty()) return -1;
        c.reading = std::move(c.commands.front());
        c.commands.pop_front();
        c.read_index = 0;
    }
    if (c.read_index < c.reading.size())
        return static_cast<unsigned char>(c.reading[c.read_index++]);
    c.reading.clear();
    return 0;
}

char *mxvk_console_line(void) {
    static char line[256];
    size_t length = 0;
    int ch;
    while ((ch = mxvk_console_read()) > 0)
        if (length + 1 < sizeof(line)) line[length++] = static_cast<char>(ch);
    line[ch == 0 ? length : 0] = '\0';
    return line;
}

int mxvk_console_text_equal(const char *left, const char *right) {
    return left && right && std::strcmp(left, right) == 0;
}

// Optional native services have the same failure/availability values as ls-MXVK.
int mxvk_has_cuda(void) { return 0; }
int mxvk_has_capture(void) { return 0; }
int mxvk_has_recording(void) { return 0; }
int mxvk_console_wait_for_source(const char *, int, int) { return -1; }
int mxvk_console_eval(const char *, int) { return -1; }
int mxvk_console_background_load(const char *, const char *) { return 0; }
int mxvk_console_background_draw(int, float, int, int) { return 0; }
int mxvk_video_sprite_create(const char *) { return 0; }
int mxvk_video_shader_step(int, int) { return 0; }
int mxvk_video_shader_frame(int, float, float, float, unsigned int) { return 0; }
int mxvk_sprite3d_load(const char *path, const char *vert, const char *frag) {
    if (!window || !named(path))
        return 0;
    auto &w = *window;
    Surface image(IMG_Load(path), SDL_FreeSurface);
    if (!image)
        return error(path, IMG_GetError());
    auto sprite = std::make_unique<Billboard>();
    sprite->shader = program(vert, frag, billboard_vertex, billboard_fragment, true);
    if (!sprite->shader || !upload(sprite->texture, image.get()))
        return 0;
    if (!w.billboard_quad) {
        const float vertices[]{
            -.5f, -.5f, 0, 1, .5f, -.5f, 1, 1,
            -.5f,  .5f, 0, 0, .5f,  .5f, 1, 0
        };
        glGenVertexArrays(1, &w.billboard_quad);
        glBindVertexArray(w.billboard_quad);
        glGenBuffers(1, &w.billboard_buffer);
        glBindBuffer(GL_ARRAY_BUFFER, w.billboard_buffer);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                              reinterpret_cast<void *>(2 * sizeof(float)));
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glGenBuffers(1, &w.billboard_uniforms);
        glBindBuffer(GL_UNIFORM_BUFFER, w.billboard_uniforms);
        glBufferData(GL_UNIFORM_BUFFER, 48, nullptr, GL_DYNAMIC_DRAW);
        glBindBufferBase(GL_UNIFORM_BUFFER, 1, w.billboard_uniforms);
    }
    const int handle = next_handle++;
    w.billboards.emplace(handle, std::move(sprite));
    return handle;
}

int mxvk_sprite3d_draw(int handle, float x, float y, float z, float width, float height,
                       float radians, int red, int green, int blue, int alpha) {
    const auto *sprite = window ? find(window->billboards, handle) : nullptr;
    if (!sprite || !(width > 0 && height > 0) || !std::isfinite(width) || !std::isfinite(height) ||
        !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
        !std::isfinite(radians) || !begin(*window))
        return 0;
    auto &w = *window;
    const std::array<Mat4, 2> camera{w.view, projection(w)};
    const auto color = rgba8(red, green, blue, alpha);
    const std::array<Vec4, 3> constants{{
        {x, y, z, width}, {color.r / 255.f, color.g / 255.f, color.b / 255.f, color.a / 255.f},
        {height, radians, 0.01f, 0}
    }};
    if (sprite->depth_test || sprite->depth_write) glEnable(GL_DEPTH_TEST);
    else glDisable(GL_DEPTH_TEST);
    glDepthFunc(sprite->depth_test ? GL_LESS : GL_ALWAYS);
    glDepthMask(sprite->depth_write ? GL_TRUE : GL_FALSE);
    blend(true);
    glUseProgram(sprite->shader->id);
    glBindBuffer(GL_UNIFORM_BUFFER, w.uniforms);
    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(camera), camera.data());
    glBindBuffer(GL_UNIFORM_BUFFER, w.billboard_uniforms);
    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(constants), constants.data());
    glBindTexture(GL_TEXTURE_2D, sprite->texture.id);
    glBindVertexArray(w.billboard_quad);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDepthFunc(GL_LESS);
    return 1;
}

int mxvk_sprite3d_depth(int handle, int test, int write) {
    auto *sprite = window ? find(window->billboards, handle) : nullptr;
    if (!sprite)
        return 0;
    sprite->depth_test = test != 0;
    sprite->depth_write = write != 0;
    return 1;
}

int mxvk_sprite3d_destroy(int handle) { return window && window->billboards.erase(handle); }
int mxvk_record_start(const char *, float, const char *) { return 0; }
int mxvk_record_start_options(const char *, float, const char *, const char *, int) { return 0; }
int mxvk_record_present(void) { return -1; }
int mxvk_record_stop(void) { return 0; }
int mxvk_capture_file(const char *) { return 0; }
int mxvk_capture_camera(int) { return 0; }
int mxvk_capture_read(int, int, int) { return 0; }
double mxvk_capture_get(int, int) { return -1; }
int mxvk_capture_close(int) { return 0; }
