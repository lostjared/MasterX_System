#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include "ast.hpp"
#include <algorithm>
#include <unordered_map>
#include <memory>
#include <cmath>
#include <functional>
#include <vector>

static SDL_Window* g_window = nullptr;
static SDL_Renderer* g_renderer = nullptr;
static bool g_running = true;
static int g_window_width = 800;
static int g_window_height = 600;
static bool g_keys[SDL_SCANCODE_COUNT] = {false};
static int g_mouse_x = 0;
static int g_mouse_y = 0;
static bool g_mouse_buttons[5] = {false};
static Uint64 g_last_frame_time = 0;
static float g_delta_time = 0.0f;
static std::unordered_map<int, std::function<void(SDL_Event&)>> g_event_handlers;

std::unordered_map<std::string, SDL_Surface*> surfaces;
std::unordered_map<std::string, SDL_Texture*> textures;

static std::unordered_map<std::string, TTF_Font*> font_cache;
static bool ttf_initialized = false;
static SDL_InitFlags initialized = 0;

static int sdlError(std::ostream &output, const char *operation) {
    output << operation << " failed: " << SDL_GetError() << '\n';
    return 1;
}

static void destroyResources() {
    for (auto &entry : font_cache)
        TTF_CloseFont(entry.second);
    font_cache.clear();
    if (ttf_initialized) {
        TTF_Quit();
        ttf_initialized = false;
    }
    for (auto &entry : textures)
        SDL_DestroyTexture(entry.second);
    textures.clear();
    for (auto &entry : surfaces)
        SDL_DestroySurface(entry.second);
    surfaces.clear();
    if (g_renderer)
        SDL_DestroyRenderer(g_renderer);
    g_renderer = nullptr;
    if (g_window)
        SDL_DestroyWindow(g_window);
    g_window = nullptr;
}

static void shutdownModule() {
    destroyResources();
    if (initialized)
        SDL_QuitSubSystem(initialized);
    initialized = 0;
}

static struct ModuleCleanup {
    ~ModuleCleanup() { shutdownModule(); }
} cleanup;

static bool setFullscreen(SDL_Window *window, bool enabled, bool desktop) {
    SDL_DisplayMode mode{};
    if (enabled && !desktop) {
        int w, h;
        if (!SDL_GetWindowSize(window, &w, &h) ||
            !SDL_GetClosestFullscreenDisplayMode(SDL_GetDisplayForWindow(window), w, h, 0, false, &mode))
            return false;
    }
    return SDL_SetWindowFullscreenMode(window, enabled && !desktop ? &mode : nullptr) &&
           SDL_SetWindowFullscreen(window, enabled);
}

std::string createResourceId(const std::string& prefix) {
    static std::unordered_map<std::string, int> counters;
    int id = counters[prefix]++;
    return prefix + "_" + std::to_string(id);
}

void updateTiming() {
    Uint64 current_time = SDL_GetTicks();
    g_delta_time = (current_time - g_last_frame_time) / 1000.0f;
    g_last_frame_time = current_time;
}

namespace app {
    
    int sdl_init(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        SDL_InitFlags flags = SDL_INIT_VIDEO;
        
        if (args.size() > 0) {
            std::string flag_str = cmd::getVar(args[0]);
            if (flag_str.find("audio") != std::string::npos) flags |= SDL_INIT_AUDIO;
            if (flag_str.find("joystick") != std::string::npos) flags |= SDL_INIT_JOYSTICK;
            if (flag_str.find("gamepad") != std::string::npos) flags |= SDL_INIT_GAMEPAD;
            if (flag_str.find("haptic") != std::string::npos) flags |= SDL_INIT_HAPTIC;
        }
        
        flags &= ~initialized;
        if (flags && !SDL_InitSubSystem(flags)) {
            output << "SDL_Init Error: " << SDL_GetError() << std::endl;
            return 1;
        }
        initialized |= flags;
        std::fill(std::begin(g_keys), std::end(g_keys), false);
        std::fill(std::begin(g_mouse_buttons), std::end(g_mouse_buttons), false);
        g_running = true;
        g_delta_time = 0;
        g_last_frame_time = SDL_GetTicks();
        return 0;
    }
    
    int sdl_create_window(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        std::string title = "SDL Window";
        int width = 800;
        int height = 600;
        int x = SDL_WINDOWPOS_CENTERED;
        int y = SDL_WINDOWPOS_CENTERED;
        SDL_WindowFlags flags = 0;
        bool fullscreen = false, desktop = false;
        
        if (args.size() > 0) title = cmd::getVar(args[0]);
        if (args.size() > 1) width = std::stoi(cmd::getVar(args[1]));
        if (args.size() > 2) height = std::stoi(cmd::getVar(args[2]));
        if (args.size() > 3) x = std::stoi(cmd::getVar(args[3]));
        if (args.size() > 4) y = std::stoi(cmd::getVar(args[4]));
        if (args.size() > 5) {
            std::string flag_str = cmd::getVar(args[5]);
            fullscreen = flag_str.find("fullscreen") != std::string::npos;
            desktop = flag_str.find("desktop") != std::string::npos;
            if (flag_str.find("resizable") != std::string::npos) flags |= SDL_WINDOW_RESIZABLE;
            if (flag_str.find("borderless") != std::string::npos) flags |= SDL_WINDOW_BORDERLESS;
            if (flag_str.find("opengl") != std::string::npos) flags |= SDL_WINDOW_OPENGL;
        }
        
        if (g_window || width <= 0 || height <= 0) {
            output << "Expected positive window dimensions and no active window\n";
            return 1;
        }
        auto *window = SDL_CreateWindow(title.c_str(), width, height, flags);
        if (!window)
            return sdlError(output, "SDL_CreateWindow");
        if ((args.size() > 3 && !SDL_SetWindowPosition(window, x, y)) ||
            ((fullscreen || desktop) && !setFullscreen(window, true, desktop)) ||
            !SDL_GetWindowSize(window, &g_window_width, &g_window_height)) {
            sdlError(output, "Window setup");
            SDL_DestroyWindow(window);
            return 1;
        }
        g_window = window;
        return 0;
    }

    int sdl_create_renderer(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (g_window == nullptr) {
            output << "Window must be created first" << std::endl;
            return 1;
        }
        
        if (g_renderer) {
            output << "Renderer already created\n";
            return 1;
        }
        const int index = args.empty() ? -1 : std::stoi(cmd::getVar(args[0]));
        const auto flags = args.size() > 1 ? cmd::getVar(args[1]) : "";
        const char *driver = nullptr;
        if (flags.find("software") != std::string::npos)
            driver = SDL_SOFTWARE_RENDERER;
        else if (index >= 0) {
            driver = SDL_GetRenderDriver(index);
            if (!driver)
                return sdlError(output, "SDL_GetRenderDriver");
        }
        auto *renderer = SDL_CreateRenderer(g_window, driver);
        if (!renderer)
            return sdlError(output, "SDL_CreateRenderer");
        if (!SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND) ||
            (flags.find("vsync") != std::string::npos && !SDL_SetRenderVSync(renderer, 1))) {
            sdlError(output, "Renderer setup");
            SDL_DestroyRenderer(renderer);
            return 1;
        }
        g_renderer = renderer;
        return 0;
    }

    int sdl_loadsurface(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (g_window == nullptr) {
            output << "Window must be created first" << std::endl;
            return 1;
        }
        
        if (args.size() < 1) {
            output << "Usage: sdl_loadsurface <filename>" << std::endl;
            return 1;
        }
        
        std::string filename = cmd::getVar(args[0]);
        SDL_Surface* surface = SDL_LoadBMP(filename.c_str());
        
        if (surface == nullptr) {
            output << "SDL_LoadBMP Error: " << SDL_GetError() << std::endl;
            return 1;
        }
        if (args.size() >= 4) {
            int r = std::stoi(cmd::getVar(args[1]));
            int g = std::stoi(cmd::getVar(args[2]));
            int b = std::stoi(cmd::getVar(args[3]));    
            Uint32 colorkey = SDL_MapSurfaceRGB(surface, r, g, b);
            if (!SDL_SetSurfaceColorKey(surface, true, colorkey)) {
                SDL_DestroySurface(surface);
                return sdlError(output, "SDL_SetSurfaceColorKey");
            }
        }
        
        std::string id = createResourceId("surface");
        surfaces[id] = surface;
        output << id;
        return 0;
    }
    
    int sdl_create_texture(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (g_renderer == nullptr) {
            output << "Renderer must be created first" << std::endl;
            return 1;
        }
        
        if (args.size() < 1) {
            output << "Usage: sdl_create_texture <surface_id> [blend_mode]" << std::endl;
            return 1;
        }
        
        std::string surface_id = cmd::getVar(args[0]);
        auto it = surfaces.find(surface_id);
        
        if (it == surfaces.end()) {
            output << "Surface not found: " << surface_id << std::endl;
            return 1;
        }
        
        SDL_Texture* texture = SDL_CreateTextureFromSurface(g_renderer, it->second);
        
        if (texture == nullptr) {
            output << "Failed to create texture: " << SDL_GetError() << std::endl;
            return 1;
        }
        
        
        if (args.size() > 1) {
            std::string blend_mode = cmd::getVar(args[1]);
            SDL_BlendMode mode = SDL_BLENDMODE_NONE;
            
            if (blend_mode == "blend") mode = SDL_BLENDMODE_BLEND;
            else if (blend_mode == "add") mode = SDL_BLENDMODE_ADD;
            else if (blend_mode == "mod") mode = SDL_BLENDMODE_MOD;
            
            if (!SDL_SetTextureBlendMode(texture, mode)) {
                SDL_DestroyTexture(texture);
                return sdlError(output, "SDL_SetTextureBlendMode");
            }
        }
        
        std::string id = createResourceId("texture");
        textures[id] = texture;
        output << id;
        return 0;
    }
    
    int sdl_freesurface(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (args.size() < 1) {
            output << "Usage: sdl_freesurface <surface_id>" << std::endl;
            return 1;
        }
        
        std::string id = cmd::getVar(args[0]);
        auto it = surfaces.find(id);
        
        if (it == surfaces.end()) {
            output << "Surface not found: " << id << std::endl;
            return 0; 
        }
        
        SDL_DestroySurface(it->second);
        surfaces.erase(it);
        return 0;
    }
    
    int sdl_freetexture(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (args.size() < 1) {
            output << "Usage: sdl_freetexture <texture_id>" << std::endl;
            return 1;
        }
        
        std::string id = cmd::getVar(args[0]);
        auto it = textures.find(id);
        
        if (it == textures.end()) {
            output << "Texture not found: " << id << std::endl;
            return 0; 
        }
        
        SDL_DestroyTexture(it->second);
        textures.erase(it);
        return 0;
    }
    
    
    int sdl_set_color(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (g_renderer == nullptr) {
            output << "Renderer must be created first" << std::endl;
            return 1;
        }
        
        Uint8 r = 0, g = 0, b = 0, a = 255;
        
        if (args.size() > 0) r = static_cast<Uint8>(std::stoi(cmd::getVar(args[0])));
        if (args.size() > 1) g = static_cast<Uint8>(std::stoi(cmd::getVar(args[1])));
        if (args.size() > 2) b = static_cast<Uint8>(std::stoi(cmd::getVar(args[2])));
        if (args.size() > 3) a = static_cast<Uint8>(std::stoi(cmd::getVar(args[3])));
        
        if (!SDL_SetRenderDrawColor(g_renderer, r, g, b, a)) {
            output << "SDL_SetRenderDrawColor Error: " << SDL_GetError() << std::endl;
            return 1;
        }
        return 0;
    }
    
    int sdl_clear(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (g_renderer == nullptr) {
            output << "Renderer must be created first" << std::endl;
            return 1;
        }
        
        if (!SDL_RenderClear(g_renderer)) {
            output << "SDL_RenderClear Error: " << SDL_GetError() << std::endl;
            return 1;
        }
        return 0;
    }
    
    int sdl_draw_rect(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (g_renderer == nullptr) {
            output << "Renderer must be created first" << std::endl;
            return 1;
        }
        
        SDL_FRect rect = {0, 0, 100, 100};
        bool filled = true;
        
        if (args.size() > 0) rect.x = std::stoi(cmd::getVar(args[0]));
        if (args.size() > 1) rect.y = std::stoi(cmd::getVar(args[1]));
        if (args.size() > 2) rect.w = std::stoi(cmd::getVar(args[2]));
        if (args.size() > 3) rect.h = std::stoi(cmd::getVar(args[3]));
        if (args.size() > 4) filled = cmd::getVar(args[4]) != "0";
        
        bool result;
        if (filled) {
            result = SDL_RenderFillRect(g_renderer, &rect);
        } else {
            result = SDL_RenderRect(g_renderer, &rect);
        }
        
        if (!result) {
            output << "SDL_RenderRect Error: " << SDL_GetError() << std::endl;
            return 1;
        }
        return 0;
    }
    
    int sdl_draw_line(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (g_renderer == nullptr) {
            output << "Renderer must be created first" << std::endl;
            return 1;
        }
        
        int x1 = 0, y1 = 0, x2 = 100, y2 = 100;
        
        if (args.size() > 0) x1 = std::stoi(cmd::getVar(args[0]));
        if (args.size() > 1) y1 = std::stoi(cmd::getVar(args[1]));
        if (args.size() > 2) x2 = std::stoi(cmd::getVar(args[2]));
        if (args.size() > 3) y2 = std::stoi(cmd::getVar(args[3]));
        
        if (!SDL_RenderLine(g_renderer, x1, y1, x2, y2)) {
            output << "SDL_RenderLine Error: " << SDL_GetError() << std::endl;
            return 1;
        }
        return 0;
    }
    
    int sdl_draw_circle(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (g_renderer == nullptr) {
            output << "Renderer must be created first" << std::endl;
            return 1;
        }
        
        int x = g_window_width / 2;
        int y = g_window_height / 2;
        int radius = 50;
        bool filled = false;
        
        if (args.size() > 0) x = std::stoi(cmd::getVar(args[0]));
        if (args.size() > 1) y = std::stoi(cmd::getVar(args[1]));
        if (args.size() > 2) radius = std::stoi(cmd::getVar(args[2]));
        if (args.size() > 3) filled = cmd::getVar(args[3]) != "0";
        
        if (radius < 0 || radius > 65535) {
            output << "Invalid circle radius\n";
            return 1;
        }
        if (filled) {
            for (int dy = -radius; dy <= radius; dy++) {
                const float dx = std::floor(std::sqrt(double(radius) * radius - double(dy) * dy));
                if (!SDL_RenderLine(g_renderer, x - dx, float(y) + dy, x + dx, float(y) + dy))
                    return sdlError(output, "SDL_RenderLine");
            }
        } else {
            int offsetx = 0;
            int offsety = radius;
            int d = radius - 1;
            
            while (offsety >= offsetx) {
                const float cx = float(x), cy = float(y);
                const SDL_FPoint points[] = {
                    {cx + offsetx, cy + offsety}, {cx + offsety, cy + offsetx},
                    {cx - offsetx, cy + offsety}, {cx - offsety, cy + offsetx},
                    {cx + offsetx, cy - offsety}, {cx + offsety, cy - offsetx},
                    {cx - offsetx, cy - offsety}, {cx - offsety, cy - offsetx}
                };
                if (!SDL_RenderPoints(g_renderer, points, 8))
                    return sdlError(output, "SDL_RenderPoints");

                if (d >= 2 * offsetx) {
                    d -= 2 * offsetx + 1;
                    offsetx += 1;
                } else if (d < 2 * (radius - offsety)) {
                    d += 2 * offsety - 1;
                    offsety -= 1;
                } else {
                    d += 2 * (offsety - offsetx - 1);
                    offsety -= 1;
                    offsetx += 1;
                }
            }
        }
        
        return 0;
    }

    
    int sdl_color_string(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if(args.empty()) {
            output << "Usage: color_string \"r g b a\"" << std::endl;
            return 1;
        }
        int r = 0, g = 0, b = 0, a = 255;
        if (args.size() > 0) {
            std::string value = getVar(args[0]);
            auto tokenize = [](const std::string& str) -> std::vector<std::string> {
                std::vector<std::string> tokens;
                std::istringstream iss(str);
                std::string token;
                while (iss >> token) {
                    tokens.push_back(token);
                }
                return tokens;
            };
            std::vector<std::string> num = tokenize(value);
            if(num.empty()) {
                output << "Error: invalid color value..\n";
                return 1;
            }
            if(num.size() > 0)
                r = std::stoi(num[0]);
            if(num.size() > 1)
                g = std::stoi(num[1]);
            if(num.size() > 2)
                b = std::stoi(num[2]);
            if(num.size() > 3)
                a = std::stoi(num[3]);
        }
        if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255 || a < 0 || a > 255) {
            output << "Invalid color values. Must be between 0 and 255." << std::endl;
            return 1;
        }
        if (!SDL_SetRenderDrawColor(g_renderer, r, g, b, a))
            return sdlError(output, "SDL_SetRenderDrawColor");
        return 0;
    }
    
    int sdl_draw_text(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {       
        if (g_renderer == nullptr) {
            output << "Renderer must be created first" << std::endl;
            return 1;
        }
        
        if (!ttf_initialized) {
            if (!TTF_Init())
                return sdlError(output, "TTF_Init");
            ttf_initialized = true;
        }

        if (args.size() < 4) {
            output << "Usage: sdl_draw_text <text> <x> <y> <font_path> [size=24] [r=255] [g=255] [b=255] [a=255]" << std::endl;
            return 1;
        }
        
        std::string text = cmd::getVar(args[0]);
        int x = std::stoi(cmd::getVar(args[1]));
        int y = std::stoi(cmd::getVar(args[2]));
        std::string font_path = cmd::getVar(args[3]);
        
        int font_size = 24;  
        if (args.size() > 4) {
            font_size = std::stoi(cmd::getVar(args[4]));
        }
        
        SDL_Color color = {255, 255, 255, 255};
        if (args.size() > 5) color.r = static_cast<Uint8>(std::stoi(cmd::getVar(args[5])));
        if (args.size() > 6) color.g = static_cast<Uint8>(std::stoi(cmd::getVar(args[6])));
        if (args.size() > 7) color.b = static_cast<Uint8>(std::stoi(cmd::getVar(args[7])));
        if (args.size() > 8) color.a = static_cast<Uint8>(std::stoi(cmd::getVar(args[8])));
        std::string font_key = font_path + "_" + std::to_string(font_size);
        TTF_Font* font = nullptr;
        auto it = font_cache.find(font_key);
        
        if (it == font_cache.end()) {
            font = TTF_OpenFont(font_path.c_str(), font_size);
            if (font == nullptr) {
                output << "TTF_OpenFont Error: " << SDL_GetError() << " (Path: " << font_path << ")" << std::endl;
                return 1;
            }
            font_cache[font_key] = font;
        } else {
            font = it->second;
        }
        
        SDL_Surface* surface = TTF_RenderText_Blended(font, text.c_str(), text.size(), color);
        if (surface == nullptr) {
            output << "TTF_RenderText Error: " << SDL_GetError() << std::endl;
            return 1;
        }
        SDL_Texture* texture = SDL_CreateTextureFromSurface(g_renderer, surface);
        if (texture == nullptr) {
            SDL_DestroySurface(surface);
            output << "SDL_CreateTextureFromSurface Error: " << SDL_GetError() << std::endl;
            return 1;
        }
        SDL_FRect dst_rect{float(x), float(y), float(surface->w), float(surface->h)};
        const bool ok = SDL_RenderTexture(g_renderer, texture, nullptr, &dst_rect);
        SDL_DestroySurface(surface);
        SDL_DestroyTexture(texture);
        return ok ? 0 : sdlError(output, "SDL_RenderTexture");
    }

    int sdl_draw_triangle(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (g_renderer == nullptr) {
            output << "Renderer must be created first" << std::endl;
            return 1;
        }
        
        int x1 = g_window_width / 2;
        int y1 = g_window_height / 2 - 50;
        int x2 = g_window_width / 2 - 50;
        int y2 = g_window_height / 2 + 50;
        int x3 = g_window_width / 2 + 50;
        int y3 = g_window_height / 2 + 50;
        bool filled = false;
        
        if (args.size() > 0) x1 = std::stoi(cmd::getVar(args[0]));
        if (args.size() > 1) y1 = std::stoi(cmd::getVar(args[1]));
        if (args.size() > 2) x2 = std::stoi(cmd::getVar(args[2]));
        if (args.size() > 3) y2 = std::stoi(cmd::getVar(args[3]));
        if (args.size() > 4) x3 = std::stoi(cmd::getVar(args[4]));
        if (args.size() > 5) y3 = std::stoi(cmd::getVar(args[5]));
        if (args.size() > 6) filled = cmd::getVar(args[6]) != "0";
        
        SDL_FPoint points[] = {{float(x1), float(y1)}, {float(x2), float(y2)},
                               {float(x3), float(y3)}, {float(x1), float(y1)}};
        if (filled) {
            SDL_FColor color;
            if (!SDL_GetRenderDrawColorFloat(g_renderer, &color.r, &color.g, &color.b, &color.a))
                return sdlError(output, "SDL_GetRenderDrawColorFloat");
            const SDL_Vertex vertices[] = {{points[0], color, {}}, {points[1], color, {}}, {points[2], color, {}}};
            if (!SDL_RenderGeometry(g_renderer, nullptr, vertices, 3, nullptr, 0))
                return sdlError(output, "SDL_RenderGeometry");
        }
        if (!SDL_RenderLines(g_renderer, points, 4))
            return sdlError(output, "SDL_RenderLines");
        return 0;
    }

    int sdl_copysurface(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (g_renderer == nullptr) {
            output << "Renderer must be created first" << std::endl;
            return 1;
        }
        if (args.size() < 3) {
            output << "Usage: copysurface <surface_id> <x> <y>" << std::endl;
            return 1;
        }
        std::string surface_id = cmd::getVar(args[0]);
        int x = std::stoi(cmd::getVar(args[1]));
        int y = std::stoi(cmd::getVar(args[2]));
        auto it = surfaces.find(surface_id);
        if (it == surfaces.end()) {
            output << "Surface not found: " << surface_id << std::endl;
            return 1;
        }
        SDL_Surface* surface = it->second;
        int w = surface->w;
        int h = surface->h;
        if(args.size() >= 5) {
            w = std::stoi(cmd::getVar(args[3]));
            h = std::stoi(cmd::getVar(args[4]));
        }

        SDL_Texture* texture = SDL_CreateTextureFromSurface(g_renderer, surface);
        if (texture == nullptr) {
            output << "Failed to create texture: " << SDL_GetError() << std::endl;
            return 1;
        }
        SDL_FRect dst_rect{float(x), float(y), float(w), float(h)};
        const bool ok = SDL_RenderTexture(g_renderer, texture, nullptr, &dst_rect);
        SDL_DestroyTexture(texture);
        return ok ? 0 : sdlError(output, "SDL_RenderTexture");
    }
    
    int sdl_render_texture(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (g_renderer == nullptr) {
            output << "Renderer must be created first" << std::endl;
            return 1;
        }
        
        if (args.size() < 3) {
            output << "Usage: sdl_render_texture <texture_id> <x> <y> [w h] [angle] [flip]" << std::endl;
            return 1;
        }
        
        std::string texture_id = cmd::getVar(args[0]);
        int x = std::stoi(cmd::getVar(args[1]));
        int y = std::stoi(cmd::getVar(args[2]));
        
        auto it = textures.find(texture_id);
        if (it == textures.end()) {
            output << "Texture not found: " << texture_id << std::endl;
            return 1;
        }
        
        SDL_Texture* texture = it->second;
        
        int w = texture->w, h = texture->h;
        
        
        if (args.size() > 4) {
            w = std::stoi(cmd::getVar(args[3]));
            h = std::stoi(cmd::getVar(args[4]));
        }
        
        
        SDL_FRect dst_rect{float(x), float(y), float(w), float(h)};
        
        double angle = 0.0;
        SDL_FlipMode flip = SDL_FLIP_NONE;
        
        if (args.size() > 5) {
            angle = std::stod(cmd::getVar(args[5]));
        }
        
        if (args.size() > 6) {
            std::string flip_str = cmd::getVar(args[6]);
            if (flip_str == "h") flip = SDL_FLIP_HORIZONTAL;
            else if (flip_str == "v") flip = SDL_FLIP_VERTICAL;
            else if (flip_str == "hv") angle += 180.0;
        }
        
        if (angle != 0.0 || flip != SDL_FLIP_NONE) {
            SDL_FPoint center{w / 2.0f, h / 2.0f};
            if (!SDL_RenderTextureRotated(g_renderer, texture, nullptr, &dst_rect, angle, &center, flip)) {
                output << "SDL_RenderTextureRotated Error: " << SDL_GetError() << std::endl;
                return 1;
            }
        } else {
            if (!SDL_RenderTexture(g_renderer, texture, nullptr, &dst_rect)) {
                output << "SDL_RenderTexture Error: " << SDL_GetError() << std::endl;
                return 1;
            }
        }
        
        return 0;
    }
    
    int sdl_present(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (g_renderer == nullptr) {
            output << "Renderer must be created first" << std::endl;
            return 1;
        }
        
        if (!SDL_RenderPresent(g_renderer))
            return sdlError(output, "SDL_RenderPresent");
        updateTiming();  
        return 0;
    }
    
    
    int sdl_process_events(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        static SDL_Event event;
        bool verbose = args.size() > 0 && cmd::getVar(args[0]) == "verbose";
        
        
        while (SDL_PollEvent(&event)) {
            auto it = g_event_handlers.find(event.type);
            if (it != g_event_handlers.end()) {
                it->second(event);
            }
            
            switch (event.type) {
                case SDL_EVENT_QUIT:
                    g_running = false;
                    if (verbose) output << "Event: SDL_QUIT" << std::endl;
                    output << "0";
                    return 0;
                    
                case SDL_EVENT_KEY_DOWN:
                    if (event.key.scancode < SDL_SCANCODE_COUNT)
                        g_keys[event.key.scancode] = true;
                    if (event.key.key == SDLK_ESCAPE && event.key.repeat == 0) {
                        if (verbose) output << "Event: ESC pressed, quitting" << std::endl;
                        g_running = false;
                        output << "0";
                        return 0;
                    }
                    if (verbose) output << "Event: Key pressed: " << SDL_GetKeyName(event.key.key) << std::endl;
                    break;
                    
                case SDL_EVENT_KEY_UP:
                    if (event.key.scancode < SDL_SCANCODE_COUNT)
                        g_keys[event.key.scancode] = false;
                    if (verbose) output << "Event: Key released: " << SDL_GetKeyName(event.key.key) << std::endl;
                    break;
                    
                case SDL_EVENT_MOUSE_MOTION:
                    if (verbose) output << "Event: Mouse moved to: (" << event.motion.x << ", " << event.motion.y << ")" << std::endl;
                    break;
                    
                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                    if (verbose) output << "Event: Mouse button " << (int)event.button.button << " pressed at: ("
                                        << event.button.x << ", " << event.button.y << ")" << std::endl;
                    break;
                    
                case SDL_EVENT_MOUSE_BUTTON_UP:
                    if (verbose) output << "Event: Mouse button " << (int)event.button.button << " released at: ("
                                        << event.button.x << ", " << event.button.y << ")" << std::endl;
                    break;
                    
                case SDL_EVENT_WINDOW_RESIZED:
                    g_window_width = event.window.data1;
                    g_window_height = event.window.data2;
                    if (verbose) output << "Event: Window resized to: " << g_window_width << "x" << g_window_height << std::endl;
                    break;
                case SDL_EVENT_WINDOW_FOCUS_LOST:
                    std::fill(std::begin(g_keys), std::end(g_keys), false);
                    break;
            }
        }
        float x, y;
        const auto buttons = SDL_GetMouseState(&x, &y);
        g_mouse_x = static_cast<int>(x);
        g_mouse_y = static_cast<int>(y);
        g_mouse_buttons[0] = (buttons & SDL_BUTTON_LMASK) != 0;
        g_mouse_buttons[1] = (buttons & SDL_BUTTON_MMASK) != 0;
        g_mouse_buttons[2] = (buttons & SDL_BUTTON_RMASK) != 0;
        output << "1";
        return 0;
    }
    
    int sdl_is_key_pressed(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (args.size() < 1) {
            output << "Usage: sdl_is_key_pressed <key_name>" << std::endl;
            return 1;
        }
        
        std::string key_name = cmd::getVar(args[0]);
        SDL_Scancode scancode = SDL_GetScancodeFromName(key_name.c_str());
        
        if (scancode == SDL_SCANCODE_UNKNOWN) {
            output << "Unknown key: " << key_name << std::endl;
            return 1;
        }
        
        if (g_keys[scancode]) {
            output << "1";
            return 0;
        } else {
            output << "0";
            return 0;
        }
    }
    
    int sdl_get_mouse_pos(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        output << g_mouse_x << " " << g_mouse_y;
        return 0;
    }
    
    int sdl_is_mouse_button_pressed(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        int button = 0;  
        
        if (args.size() > 0) {
            button = std::stoi(cmd::getVar(args[0]));
        }
        
        if (button < 0 || button >= 3) {
            output << "Invalid mouse button index (0-2): " << button << std::endl;
            return 1;
        }
        
        output << (g_mouse_buttons[button] ? "1" : "0");
        return 0;
    }
    
 
    int sdl_set_window_title(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (g_window == nullptr) {
            output << "Window must be created first" << std::endl;
            return 1;
        }
        
        if (args.size() < 1) {
            output << "Usage: sdl_set_window_title <title>" << std::endl;
            return 1;
        }
        
        std::string title = cmd::getVar(args[0]);
        if (!SDL_SetWindowTitle(g_window, title.c_str()))
            return sdlError(output, "SDL_SetWindowTitle");
        return 0;
    }
    
    int sdl_set_fullscreen(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (g_window == nullptr) {
            output << "Window must be created first" << std::endl;
            return 1;
        }
        
        bool fullscreen = true;
        bool desktop = true;
        
        if (args.size() > 0) fullscreen = cmd::getVar(args[0]) != "0";
        if (args.size() > 1) desktop = cmd::getVar(args[1]) != "0";
        
        if (!setFullscreen(g_window, fullscreen, desktop)) {
            output << "SDL_SetWindowFullscreen Error: " << SDL_GetError() << std::endl;
            return 1;
        }
        
        return 0;
    }
    
    int sdl_get_window_size(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (g_window == nullptr) {
            output << "Window must be created first" << std::endl;
            return 1;
        }
        
        output << g_window_width << " " << g_window_height;
        return 0;
    }

    
    int sdl_delay(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        int ms = 16;  
        if (args.size() > 0) {
            ms = std::stoi(cmd::getVar(args[0]));
        }
        
        if (ms < 0) {
            output << "Delay cannot be negative" << std::endl;
            return 1;
        }
        
        SDL_Delay(static_cast<Uint32>(ms));
        return 0;
    }
    
    int sdl_get_delta_time(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        output << g_delta_time;
        return 0;
    }
    
    int sdl_get_fps(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        if (g_delta_time > 0) {
            output << (1.0f / g_delta_time);
        } else {
            output << "0";  
        }
        return 0;
    }
    
    int sdl_get_ticks(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        output << SDL_GetTicks();
        return 0;
    }
    
    int sdl_destroy(const std::vector<cmd::Argument>& args, std::istream& input, std::ostream& output) {
        destroyResources();
        return 0;
    }

    int sdl_quit(const std::vector<cmd::Argument>&, std::istream&, std::ostream&) {
        shutdownModule();
        return 0;
    }
}

// Report bad script arguments without unwinding through the module entry point.
#define MXCMD_SDL_COMMAND(name) \
    extern "C" int name(const std::vector<cmd::Argument>& args, std::istream& in, std::ostream& out) { \
        try { return app::name(args, in, out); } \
        catch (const std::exception &error) { out << #name ": " << error.what() << '\n'; } \
        catch (...) { out << #name ": invalid arguments\n"; } \
        return 1; \
    }

MXCMD_SDL_COMMAND(sdl_init)
MXCMD_SDL_COMMAND(sdl_create_window)
MXCMD_SDL_COMMAND(sdl_create_renderer)
MXCMD_SDL_COMMAND(sdl_loadsurface)
MXCMD_SDL_COMMAND(sdl_create_texture)
MXCMD_SDL_COMMAND(sdl_freesurface)
MXCMD_SDL_COMMAND(sdl_freetexture)
MXCMD_SDL_COMMAND(sdl_set_color)
MXCMD_SDL_COMMAND(sdl_clear)
MXCMD_SDL_COMMAND(sdl_draw_rect)
MXCMD_SDL_COMMAND(sdl_draw_line)
MXCMD_SDL_COMMAND(sdl_draw_circle)
MXCMD_SDL_COMMAND(sdl_color_string)
MXCMD_SDL_COMMAND(sdl_draw_text)
MXCMD_SDL_COMMAND(sdl_draw_triangle)
MXCMD_SDL_COMMAND(sdl_copysurface)
MXCMD_SDL_COMMAND(sdl_render_texture)
MXCMD_SDL_COMMAND(sdl_present)
MXCMD_SDL_COMMAND(sdl_process_events)
MXCMD_SDL_COMMAND(sdl_is_key_pressed)
MXCMD_SDL_COMMAND(sdl_get_mouse_pos)
MXCMD_SDL_COMMAND(sdl_is_mouse_button_pressed)
MXCMD_SDL_COMMAND(sdl_set_window_title)
MXCMD_SDL_COMMAND(sdl_set_fullscreen)
MXCMD_SDL_COMMAND(sdl_get_window_size)
MXCMD_SDL_COMMAND(sdl_delay)
MXCMD_SDL_COMMAND(sdl_get_delta_time)
MXCMD_SDL_COMMAND(sdl_get_fps)
MXCMD_SDL_COMMAND(sdl_get_ticks)
MXCMD_SDL_COMMAND(sdl_destroy)
MXCMD_SDL_COMMAND(sdl_quit)
