/* The Pascal browser examples each own one window. Keep their fixed game
 * coordinates when the browser rotates, resizes or enters fullscreen. */
#include <SDL3/SDL.h>
#include <emscripten/html5.h>

static int game_width, game_height;

SDL_Window *__real_SDL_CreateWindow(const char *, int, int, SDL_WindowFlags);
void __real_SDL_DestroyWindow(SDL_Window *);
bool __real_SDL_RenderClear(SDL_Renderer *);
bool __real_SDL_SetRenderTarget(SDL_Renderer *, SDL_Texture *);

static bool resize_game(int type, const EmscriptenUiEvent *event, void *data) {
    (void)type;
    (void)event;
    double width, height;
    if (emscripten_get_element_css_size("#stage", &width, &height) != EMSCRIPTEN_RESULT_SUCCESS ||
        width < 1 || height < 1) return false;
    if (emscripten_set_element_css_size("#canvas", width, height) != EMSCRIPTEN_RESULT_SUCCESS ||
        !SDL_SetWindowSize(data, (int)width, (int)height))
        SDL_Log("Resize browser canvas: %s", SDL_GetError());
    return false;
}

SDL_Window *__wrap_SDL_CreateWindow(const char *title, int width, int height, SDL_WindowFlags flags) {
    SDL_Window *window = __real_SDL_CreateWindow(title, width, height, flags | SDL_WINDOW_RESIZABLE);
    if (window) {
        game_width = width;
        game_height = height;
        resize_game(0, NULL, window);
        if (emscripten_set_resize_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, window, false, resize_game)
            != EMSCRIPTEN_RESULT_SUCCESS)
            SDL_Log("Could not register browser resize callback");
    }
    return window;
}

void __wrap_SDL_DestroyWindow(SDL_Window *window) {
    emscripten_set_resize_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, false, NULL);
    __real_SDL_DestroyWindow(window);
}

static bool fit_window(SDL_Renderer *renderer) {
    if (SDL_GetRenderTarget(renderer)) return true;
    int width, height;
    SDL_RendererLogicalPresentation mode;
    if (!SDL_GetRenderLogicalPresentation(renderer, &width, &height, &mode)) return false;
    // create_render_target may already have selected smaller logical dimensions.
    if (mode == SDL_LOGICAL_PRESENTATION_LETTERBOX) return true;
    return SDL_SetRenderLogicalPresentation(renderer, game_width, game_height,
                                            SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

bool __wrap_SDL_RenderClear(SDL_Renderer *renderer) {
    return fit_window(renderer) && __real_SDL_RenderClear(renderer);
}

bool __wrap_SDL_SetRenderTarget(SDL_Renderer *renderer, SDL_Texture *texture) {
    return __real_SDL_SetRenderTarget(renderer, texture) && (texture || fit_window(renderer));
}
