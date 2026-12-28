/**
 * @file sdl.c
 * @brief SDL3 module C implementation — window, renderer, texture, and event handling
 * @author Jared Bruni
 */
#include "mx_sdl.h"
#include <stdlib.h>
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
#if defined(__GNUC__) && !defined(__clang__)
/* Existing generated Windows code can reach a native helper with an
 * 8-byte stack skew.  GCC may emit aligned SSE stores for SDL FRect
 * temporaries, so realign at this C ABI boundary. */
#define MXVM_SDL_ALIGN __attribute__((force_align_arg_pointer))
#else
#define MXVM_SDL_ALIGN
#endif


static SDL_Event g_event;
static SDL_Window **g_windows = NULL;
static SDL_Renderer **g_renderers = NULL;
static SDL_Texture **g_textures = NULL;
static int64_t g_window_count = 0;
static int64_t g_renderer_count = 0;
static int64_t g_texture_count = 0;
static TTF_Font **g_fonts = NULL;
static int64_t g_font_count = 0;

static int g_text_inits = 0;
static char *g_clipboard = NULL;
static int64_t g_render_target_count = 0;
static SDL_AudioDeviceID g_audio_device = 0;
static SDL_AudioStream *g_audio_stream = NULL;

// free_wav receives only the buffer, so keep its format alive with it.
typedef struct LoadedWav {
    SDL_AudioSpec spec;
    Uint8 *data;
    struct LoadedWav *next;
} LoadedWav;
static LoadedWav *g_wavs = NULL;

int64_t init(void) {
    // SDL3 returns true on success; keep the MXVM API's historical 0-success
    // convention so existing programs do not need to change.
    return SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_JOYSTICK) ? 0 : 1;
}

static void close_fonts(void) {
    for (int64_t i = 0; i < g_font_count; ++i) {
        if (g_fonts[i])
            TTF_CloseFont(g_fonts[i]);
    }
    free(g_fonts);
    g_fonts = NULL;
    g_font_count = 0;
}

void quit(void) {
    close_audio();
    while (g_wavs)
        free_wav((int64_t)(intptr_t)g_wavs->data);
    SDL_free(g_clipboard);
    g_clipboard = NULL;
    close_fonts();
    while (g_text_inits > 0) {
        TTF_Quit();
        --g_text_inits;
    }
    g_render_target_count = 0;

    if (g_textures) {
        for (int64_t i = 0; i < g_texture_count; ++i) {
            if (g_textures[i])
                SDL_DestroyTexture(g_textures[i]);
            g_textures[i] = NULL;
        }
        free(g_textures);
        g_textures = NULL;
        g_texture_count = 0;
    }
    if (g_renderers) {
        for (int64_t i = 0; i < g_renderer_count; ++i) {
            if (g_renderers[i])
                SDL_DestroyRenderer(g_renderers[i]);
        }
        free(g_renderers);
        g_renderers = NULL;
        g_renderer_count = 0;
    }
    if (g_windows) {
        for (int64_t i = 0; i < g_window_count; ++i) {
            if (g_windows[i])
                SDL_DestroyWindow(g_windows[i]);
        }
        free(g_windows);
        g_windows = NULL;
        g_window_count = 0;
    }
    SDL_Quit();
}

int64_t create_window(const char *title, int64_t x, int64_t y, int64_t w, int64_t h, int64_t flags) {
    SDL_WindowFlags window_flags = (SDL_WindowFlags)flags;
#ifdef __EMSCRIPTEN__
    // Let SDL follow the canvas's CSS dimensions when the browser window resizes.
    window_flags |= SDL_WINDOW_RESIZABLE;
#endif
    SDL_Window *window = SDL_CreateWindow(title, (int)w, (int)h, window_flags);
    if (!window)
        return -1;
    SDL_SetWindowPosition(window, (int)x, (int)y);

    void *tmp = realloc(g_windows, sizeof(SDL_Window *) * (g_window_count + 1));
    if (!tmp) {
        SDL_DestroyWindow(window);
        return -1;
    }
    g_windows = tmp;
    g_windows[g_window_count] = window;
    SDL_Surface *surf = SDL_LoadBMP("icon.bmp");
    if (surf != NULL) {
        SDL_SetWindowIcon(window, surf);
        SDL_DestroySurface(surf);
    }
    return g_window_count++;
}

void destroy_window(int64_t window_id) {
    if (window_id >= 0 && window_id < g_window_count && g_windows[window_id]) {
        SDL_Renderer *renderer = SDL_GetRenderer(g_windows[window_id]);
        if (renderer) {
            for (int64_t i = 0; i < g_renderer_count; ++i) {
                if (g_renderers[i] == renderer) {
                    destroy_renderer(i);
                    break;
                }
            }
        }
        SDL_DestroyWindow(g_windows[window_id]);
        g_windows[window_id] = NULL;
    }
}

void set_window_icon(uint64_t window_id, const char *path) {
    if (window_id >= (uint64_t)g_window_count || !g_windows[window_id] || !path)
        return;
    SDL_Surface *surf = SDL_LoadBMP(path);
    if (!surf)
        return;
    SDL_SetWindowIcon(g_windows[window_id], surf);
    SDL_DestroySurface(surf);
}

int64_t create_renderer(int64_t window_id, int64_t index, int64_t flags) {
    if (window_id < 0 || window_id >= g_window_count || !g_windows[window_id])
        return -1;

    (void)index;
    (void)flags;
    SDL_Renderer *renderer = SDL_CreateRenderer(g_windows[window_id], NULL);
    if (!renderer) {
        return -1;
    }

    void *tmp = realloc(g_renderers, sizeof(SDL_Renderer *) * (g_renderer_count + 1));
    if (!tmp) {
        SDL_DestroyRenderer(renderer);
        return -1;
    }
    g_renderers = tmp;
    g_renderers[g_renderer_count] = renderer;
    return g_renderer_count++;
}

void destroy_renderer(int64_t renderer_id) {
    if (renderer_id >= 0 && renderer_id < g_renderer_count && g_renderers[renderer_id]) {
        // SDL destroys the renderer's textures too. Retire their handles first.
        for (int64_t i = 0; i < g_texture_count; ++i) {
            if (g_textures[i] && SDL_GetRendererFromTexture(g_textures[i]) == g_renderers[renderer_id])
                destroy_texture(i);
        }
        SDL_DestroyRenderer(g_renderers[renderer_id]);
        g_renderers[renderer_id] = NULL;
    }
}

int64_t create_render_target(int64_t renderer_id, int64_t width, int64_t height) {
    if (renderer_id < 0 || renderer_id >= g_renderer_count || !g_renderers[renderer_id])
        return -1;

    // SDL3 keeps the logical presentation size on the renderer itself.
    if (!SDL_SetRenderLogicalPresentation(g_renderers[renderer_id], (int)width, (int)height,
                                          SDL_LOGICAL_PRESENTATION_LETTERBOX))
        return -1;

    SDL_SetRenderDrawColor(g_renderers[renderer_id], 0, 0, 0, 255);
    SDL_RenderClear(g_renderers[renderer_id]);

    return g_render_target_count++;
}

void set_render_target(int64_t renderer_id, int64_t target_id) {
    (void)renderer_id;
    (void)target_id;
}

void destroy_render_target(int64_t target_id) {
    (void)target_id;
}

int64_t poll_event(void) {
    return SDL_PollEvent(&g_event);
}

int64_t get_event_type(void) {
    return g_event.type;
}

int64_t get_key_code(void) {
    return g_event.key.key;
}

int64_t get_mouse_x(void) {
    return g_event.motion.x;
}

int64_t get_mouse_y(void) {
    return g_event.motion.y;
}

int64_t get_mouse_button(void) {
    return g_event.button.button;
}

void set_draw_color(int64_t renderer_id, int64_t r, int64_t g, int64_t b, int64_t a) {
    if (renderer_id >= 0 && renderer_id < g_renderer_count && g_renderers[renderer_id]) {
        SDL_SetRenderDrawColor(g_renderers[renderer_id], (Uint8)r, (Uint8)g, (Uint8)b, (Uint8)a);
    }
}

void clear(int64_t renderer_id) {
    if (renderer_id >= 0 && renderer_id < g_renderer_count && g_renderers[renderer_id]) {
        SDL_RenderClear(g_renderers[renderer_id]);
    }
}

void present(int64_t renderer_id) {
    if (renderer_id >= 0 && renderer_id < g_renderer_count && g_renderers[renderer_id]) {
        SDL_RenderPresent(g_renderers[renderer_id]);
    }
}

void present_scaled(int64_t renderer_id, int64_t target_id, int64_t scale_width, int64_t scale_height) {
    (void)target_id;
    (void)scale_width;
    (void)scale_height;
    if (renderer_id < 0 || renderer_id >= g_renderer_count || !g_renderers[renderer_id])
        return;
    SDL_RenderPresent(g_renderers[renderer_id]);
}

void present_stretched(int64_t renderer_id, int64_t target_id, int64_t dst_width, int64_t dst_height) {
    (void)target_id;
    (void)dst_width;
    (void)dst_height;
    if (renderer_id < 0 || renderer_id >= g_renderer_count || !g_renderers[renderer_id])
        return;
    SDL_RenderPresent(g_renderers[renderer_id]);
}

void draw_point(int64_t renderer_id, int64_t x, int64_t y) {
    if (renderer_id >= 0 && renderer_id < g_renderer_count && g_renderers[renderer_id]) {
        SDL_RenderPoint(g_renderers[renderer_id], (float)x, (float)y);
    }
}

void draw_line(int64_t renderer_id, int64_t x1, int64_t y1, int64_t x2, int64_t y2) {
    if (renderer_id >= 0 && renderer_id < g_renderer_count && g_renderers[renderer_id]) {
        SDL_RenderLine(g_renderers[renderer_id], (float)x1, (float)y1, (float)x2, (float)y2);
    }
}

void MXVM_SDL_ALIGN draw_rect(int64_t renderer_id, int64_t x, int64_t y, int64_t w, int64_t h) {
    if (renderer_id >= 0 && renderer_id < g_renderer_count && g_renderers[renderer_id]) {
        SDL_FRect rect;
        rect.x = (float)x;
        rect.y = (float)y;
        rect.w = (float)w;
        rect.h = (float)h;
        SDL_RenderRect(g_renderers[renderer_id], &rect);
    }
}

void MXVM_SDL_ALIGN fill_rect(int64_t renderer_id, int64_t x, int64_t y, int64_t w, int64_t h) {
    if (renderer_id >= 0 && renderer_id < g_renderer_count && g_renderers[renderer_id]) {
        SDL_FRect rect;
        rect.x = (float)x;
        rect.y = (float)y;
        rect.w = (float)w;
        rect.h = (float)h;
        SDL_RenderFillRect(g_renderers[renderer_id], &rect);
    }
}

int64_t create_texture(int64_t renderer_id, int64_t format, int64_t access, int64_t w, int64_t h) {
    if (renderer_id < 0 || renderer_id >= g_renderer_count || !g_renderers[renderer_id])
        return -1;

    SDL_Texture *texture = SDL_CreateTexture(g_renderers[renderer_id], (Uint32)format, (int)access, (int)w, (int)h);
    if (!texture)
        return -1;

    void *tmp = realloc(g_textures, sizeof(SDL_Texture *) * (g_texture_count + 1));
    if (!tmp) {
        SDL_DestroyTexture(texture);
        return -1;
    }
    g_textures = tmp;
    g_textures[g_texture_count] = texture;
    return g_texture_count++;
}

void destroy_texture(int64_t texture_id) {
    if (texture_id >= 0 && texture_id < g_texture_count && g_textures[texture_id]) {
        SDL_DestroyTexture(g_textures[texture_id]);
        g_textures[texture_id] = NULL;
    }
}

int64_t load_texture(int64_t renderer_id, const char *file_path) {
    if (renderer_id < 0 || renderer_id >= g_renderer_count || !g_renderers[renderer_id])
        return -1;

    SDL_Surface *surface = SDL_LoadBMP(file_path);
    if (!surface)
        return -2;

    SDL_Texture *texture = SDL_CreateTextureFromSurface(g_renderers[renderer_id], surface);
    SDL_DestroySurface(surface);
    if (!texture)
        return -3;

    void *tmp = realloc(g_textures, sizeof(SDL_Texture *) * (g_texture_count + 1));
    if (!tmp) {
        SDL_DestroyTexture(texture);
        return -1;
    }
    g_textures = tmp;
    g_textures[g_texture_count] = texture;

    return g_texture_count++;
}

int64_t load_texture_color_key(int64_t renderer_id, const char *file_path) {
    if (renderer_id < 0 || renderer_id >= g_renderer_count || !g_renderers[renderer_id])
        return -1;

    SDL_Surface *surface = SDL_LoadBMP(file_path);
    if (!surface)
        return -2;

    const SDL_PixelFormatDetails *details = SDL_GetPixelFormatDetails(surface->format);
    SDL_SetSurfaceColorKey(surface, true, SDL_MapRGB(details, NULL, 0, 0, 0));
    SDL_Texture *texture = SDL_CreateTextureFromSurface(g_renderers[renderer_id], surface);
    SDL_DestroySurface(surface);
    if (!texture)
        return -3;
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);

    void *tmp = realloc(g_textures, sizeof(SDL_Texture *) * (g_texture_count + 1));
    if (!tmp) {
        SDL_DestroyTexture(texture);
        return -1;
    }
    g_textures = tmp;
    g_textures[g_texture_count] = texture;

    return g_texture_count++;
}

/**
 * @brief Load a BMP file as an SDL texture with a custom RGB color-key transparency.
 *
 * Loads the bitmap via SDL_LoadBMP, sets the specified (r, g, b) color as the
 * transparent color key with SDL_SetSurfaceColorKey, then creates an accelerated
 * texture from the surface.  The surface is freed after texture creation.
 *
 * @param renderer_id  Index into the renderer array.
 * @param file_path    Path to the .bmp file.
 * @param r            Red component of the color key (0–255).
 * @param g            Green component of the color key (0–255).
 * @param b            Blue component of the color key (0–255).
 * @return Texture index on success, -1 on bad renderer or allocation failure,
 *         -2 on load failure, -3 on texture creation failure.
 */
int64_t load_texture_color_key_rgb(int64_t renderer_id, const char *file_path, int64_t r, int64_t g, int64_t b) {
    if (renderer_id < 0 || renderer_id >= g_renderer_count || !g_renderers[renderer_id])
        return -1;

    SDL_Surface *surface = SDL_LoadBMP(file_path);
    if (!surface)
        return -2;

    const SDL_PixelFormatDetails *details = SDL_GetPixelFormatDetails(surface->format);
    SDL_SetSurfaceColorKey(surface, true,
                           SDL_MapRGB(details, NULL,
                                      (Uint8)r, (Uint8)g, (Uint8)b));
    SDL_Texture *texture = SDL_CreateTextureFromSurface(g_renderers[renderer_id], surface);
    SDL_DestroySurface(surface);
    if (!texture)
        return -3;
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);

    void *tmp = realloc(g_textures, sizeof(SDL_Texture *) * (g_texture_count + 1));
    if (!tmp) {
        SDL_DestroyTexture(texture);
        return -1;
    }
    g_textures = tmp;
    g_textures[g_texture_count] = texture;

    return g_texture_count++;
}

void MXVM_SDL_ALIGN render_texture(int64_t renderer_id, int64_t texture_id, int64_t src_x, int64_t src_y, int64_t src_w, int64_t src_h, int64_t dst_x, int64_t dst_y, int64_t dst_w, int64_t dst_h) {
    if (renderer_id >= 0 && renderer_id < g_renderer_count && g_renderers[renderer_id] &&
        texture_id >= 0 && texture_id < g_texture_count && g_textures[texture_id]) {
        SDL_Renderer *renderer = g_renderers[renderer_id];
        SDL_Texture *texture = g_textures[texture_id];

        SDL_FRect *psrc = NULL;
        SDL_FRect src_rect;
        if (!((src_x == -1 || src_y == -1) && src_w == -1 && src_h == -1)) {
            src_rect.x = (float)src_x;
            src_rect.y = (float)src_y;
            src_rect.w = (float)src_w;
            src_rect.h = (float)src_h;
            psrc = &src_rect;
        }

        SDL_FRect *pdst = NULL;
        SDL_FRect dst_rect;
        if (!(dst_x == -1 && dst_y == -1 && dst_w == -1 && dst_h == -1)) {
            dst_rect.x = (float)dst_x;
            dst_rect.y = (float)dst_y;
            dst_rect.w = (float)dst_w;
            dst_rect.h = (float)dst_h;
            pdst = &dst_rect;
        }

        SDL_RenderTexture(renderer, texture, psrc, pdst);
    }
}

int64_t fill_noise_texture(int64_t texture_id) {
    if (texture_id < 0 || texture_id >= g_texture_count || !g_textures[texture_id])
        return 0;

    SDL_Texture *texture = g_textures[texture_id];
    if (texture->format != SDL_PIXELFORMAT_ARGB8888)
        return 0;

    void *pixels;
    int pitch;
    if (!SDL_LockTexture(texture, NULL, &pixels, &pitch))
        return 0;

    for (int y = 0; y < texture->h; ++y) {
        Uint32 *row = (Uint32 *)((Uint8 *)pixels + (size_t)y * pitch);
        for (int x = 0; x < texture->w; ++x)
            row[x] = 0xff000000u | (SDL_rand_bits() & 0x00ffffffu);
    }

    SDL_UnlockTexture(texture);
    return 1;
}

int64_t update_texture(int64_t texture_id, const void *pixels, int64_t pitch) {
    if (texture_id >= 0 && texture_id < g_texture_count && g_textures[texture_id]) {
        return SDL_UpdateTexture(g_textures[texture_id], NULL, pixels, (int)pitch) ? 1 : 0;
    }
    return 0;
}

int64_t lock_texture(int64_t texture_id, void **pixels, int64_t *pitch) {
    if (!pixels || !pitch)
        return 0;
    *pixels = NULL;
    *pitch = 0;
    if (texture_id < 0 || texture_id >= g_texture_count || !g_textures[texture_id])
        return 0;
    void *data = NULL;
    int row_size = 0;
    if (!SDL_LockTexture(g_textures[texture_id], NULL, &data, &row_size))
        return 0;
    *pixels = data;
    *pitch = row_size;
    return 1;
}

void unlock_texture(int64_t texture_id) {
    if (texture_id >= 0 && texture_id < g_texture_count && g_textures[texture_id]) {
        SDL_UnlockTexture(g_textures[texture_id]);
    }
}

int64_t get_ticks(void) {
    return (int64_t)SDL_GetTicks();
}

void delay(int64_t ms) {
#ifdef __EMSCRIPTEN__
	emscripten_sleep((unsigned int)ms);
#else
	SDL_Delay((Uint32)ms);
#endif
}

int64_t open_audio(int64_t freq, int64_t format, int64_t channels, int64_t samples) {
    SDL_AudioSpec wanted_spec;
    SDL_zero(wanted_spec);
    wanted_spec.freq = (int)freq;
    wanted_spec.format = (SDL_AudioFormat)format;
    wanted_spec.channels = (int)channels;
    (void)samples;
    SDL_AudioStream *stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
                                                       &wanted_spec, NULL, NULL);
    if (!stream)
        return 0;
    close_audio();
    g_audio_stream = stream;
    g_audio_device = SDL_GetAudioStreamDevice(stream);
    return 1;
}

void close_audio(void) {
    if (g_audio_stream != NULL) {
        SDL_DestroyAudioStream(g_audio_stream);
        g_audio_stream = NULL;
        g_audio_device = 0;
    }
}

void pause_audio(int64_t pause_on) {
    if (g_audio_device != 0 && pause_on)
        SDL_PauseAudioDevice(g_audio_device);
    else if (g_audio_device != 0)
        SDL_ResumeAudioDevice(g_audio_device);
}

int64_t load_wav(const char *file_path, int64_t *audio_buf, int64_t *audio_len, int64_t *audio_spec) {
    if (!audio_buf || !audio_len || !audio_spec)
        return 0;
    *audio_buf = *audio_len = *audio_spec = 0;
    if (!file_path)
        return 0;
    LoadedWav *wav = malloc(sizeof(*wav));
    if (!wav)
        return 0;
    Uint32 len;
    if (!SDL_LoadWAV(file_path, &wav->spec, &wav->data, &len)) {
        free(wav);
        return 0;
    }

    wav->next = g_wavs;
    g_wavs = wav;
    *audio_buf = (int64_t)(intptr_t)wav->data;
    *audio_len = len;
    *audio_spec = (int64_t)(intptr_t)&wav->spec;
    return 1;
}

void free_wav(int64_t audio_buf) {
    for (LoadedWav **entry = &g_wavs; *entry; entry = &(*entry)->next) {
        LoadedWav *wav = *entry;
        if ((int64_t)(intptr_t)wav->data == audio_buf) {
            *entry = wav->next;
            SDL_free(wav->data);
            free(wav);
            return;
        }
    }
}

int64_t queue_audio(const void *data, int64_t len) {
    return g_audio_stream != NULL && SDL_PutAudioStreamData(g_audio_stream, data, (int)len) ? 1 : 0;
}

int64_t get_queued_audio_size(void) {
    return g_audio_stream != NULL ? (int64_t)SDL_GetAudioStreamAvailable(g_audio_stream) : 0;
}

void clear_queued_audio(void) {
    if (g_audio_stream != NULL)
        SDL_ClearAudioStream(g_audio_stream);
}

int64_t get_mouse_buttons(void) {
    float x, y;
    return SDL_GetMouseState(&x, &y);
}

int64_t get_relative_mouse_x(void) {
    float x, y;
    SDL_GetRelativeMouseState(&x, &y);
    return x;
}

int64_t get_relative_mouse_y(void) {
    float x, y;
    SDL_GetRelativeMouseState(&x, &y);
    return y;
}

int64_t get_relative_mouse_buttons(void) {
    float x, y;
    return SDL_GetRelativeMouseState(&x, &y);
}

int64_t get_keyboard_state(int64_t *numkeys) {
    int nk;
    const bool *state = SDL_GetKeyboardState(&nk);
    if (numkeys)
        *numkeys = nk;
    return (int64_t)state;
}

int64_t is_key_pressed(int64_t scancode) {
    int numkeys;
    const bool *state = SDL_GetKeyboardState(&numkeys);
    if (scancode < 0 || scancode >= numkeys)
        return 0;
    return state[scancode] ? 1 : 0;
}

int64_t get_num_keys(void) {
    int numkeys;
    SDL_GetKeyboardState(&numkeys);
    return numkeys;
}

void set_clipboard_text(const char *text) {
    SDL_SetClipboardText(text);
}

const char *get_clipboard_text(void) {
    SDL_free(g_clipboard);
    g_clipboard = SDL_GetClipboardText();
    return g_clipboard;
}

void set_window_title(int64_t window_id, const char *title) {
    if (window_id >= 0 && window_id < g_window_count && g_windows[window_id]) {
        SDL_SetWindowTitle(g_windows[window_id], title);
    }
}

void set_window_position(int64_t window_id, int64_t x, int64_t y) {
    if (window_id >= 0 && window_id < g_window_count && g_windows[window_id]) {
        SDL_SetWindowPosition(g_windows[window_id], (int)x, (int)y);
    }
}

void get_window_size(int64_t window_id, int64_t *w, int64_t *h) {
    if (window_id >= 0 && window_id < g_window_count && g_windows[window_id]) {
        int ww, hh;
        if (!w || !h || !SDL_GetWindowSize(g_windows[window_id], &ww, &hh))
            return;
        *w = ww;
        *h = hh;
    }
}

void set_window_fullscreen(int64_t window_id, int64_t fullscreen) {
    if (window_id >= 0 && window_id < g_window_count && g_windows[window_id]) {
        SDL_SetWindowFullscreen(g_windows[window_id], fullscreen != 0);
    }
}

void get_renderer_output_size(int64_t renderer_id, int64_t *w, int64_t *h) {
    if (renderer_id >= 0 && renderer_id < g_renderer_count && g_renderers[renderer_id]) {
        int ww, hh;
        if (!w || !h || !SDL_GetCurrentRenderOutputSize(g_renderers[renderer_id], &ww, &hh))
            return;
        *w = ww;
        *h = hh;
    }
}

void show_cursor(int64_t show) {
    if (show)
        SDL_ShowCursor();
    else
        SDL_HideCursor();
}

int64_t init_text(void) {
    // SDL3_ttf also returns true on success.
    if (!TTF_Init())
        return 0;
    ++g_text_inits;
    return 1;
}

void quit_text(void) {
    close_fonts();
    if (g_text_inits > 0) {
        TTF_Quit();
        --g_text_inits;
    }
}

int64_t load_font(const char *file, int64_t ptsize) {
    TTF_Font *font = TTF_OpenFont(file, (float)ptsize);
    if (!font)
        return -1;
    void *tmp = realloc(g_fonts, sizeof(TTF_Font *) * (g_font_count + 1));
    if (!tmp) {
        TTF_CloseFont(font);
        return -1;
    }
    g_fonts = tmp;
    g_fonts[g_font_count] = font;
    return g_font_count++;
}

void MXVM_SDL_ALIGN draw_text(int64_t renderer_id, int64_t font_id, const char *text, int64_t x, int64_t y, int64_t r, int64_t g, int64_t b, int64_t a) {
    if (renderer_id < 0 || renderer_id >= g_renderer_count || !g_renderers[renderer_id])
        return;
    if (font_id < 0 || font_id >= g_font_count || !g_fonts[font_id])
        return;

    SDL_Color color = {(Uint8)r, (Uint8)g, (Uint8)b, (Uint8)a};
    SDL_Surface *surface = TTF_RenderText_Blended(g_fonts[font_id], text, 0, color);
    if (!surface)
        return;

    SDL_Texture *texture = SDL_CreateTextureFromSurface(g_renderers[renderer_id], surface);
    if (!texture) {
        SDL_DestroySurface(surface);
        return;
    }

    SDL_FRect dst = {(float)x, (float)y, (float)surface->w, (float)surface->h};
    SDL_RenderTexture(g_renderers[renderer_id], texture, NULL, &dst);
    SDL_DestroyTexture(texture);
    SDL_DestroySurface(surface);
}

int64_t create_rgb_surface(int64_t width, int64_t height, int64_t depth) {
    SDL_Surface *s = NULL;
    int w = (int)width, h = (int)height, d = (int)depth;

    if (d == 32)
        s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    else if (d == 24)
        s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGB24);
    else if (d == 16)
        s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGB565);
    else
        return 0;

    return (int64_t)s;
}

void free_surface(int64_t surf_ptr) {
    if (surf_ptr)
        SDL_DestroySurface((SDL_Surface *)surf_ptr);
}

int64_t blit_surface(int64_t src_ptr, int64_t dst_ptr, int64_t x, int64_t y) {
    if (!src_ptr || !dst_ptr)
        return 0;
    SDL_Surface *src = (SDL_Surface *)src_ptr;
    SDL_Surface *dst = (SDL_Surface *)dst_ptr;
    SDL_Rect dst_rc = {(int)x, (int)y, 0, 0};
    return SDL_BlitSurface(src, NULL, dst, &dst_rc) ? 1 : 0;
}

int64_t get_mouse_state(int64_t *x, int64_t *y) {
    float ix, iy;
    SDL_MouseButtonFlags m = SDL_GetMouseState(&ix, &iy);
    if (x)
        *x = ix;
    if (y)
        *y = iy;
    return (int64_t)m;
}

int64_t get_relative_mouse_state(int64_t *x, int64_t *y) {
    float ix, iy;
    SDL_MouseButtonFlags m = SDL_GetRelativeMouseState(&ix, &iy);
    if (x)
        *x = ix;
    if (y)
        *y = iy;
    return (int64_t)m;
}
