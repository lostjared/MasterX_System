// Changing the window font clears MXVK's text queue. Bake the static labels
// that use several sizes in one frame, leaving the choices and HUD dynamic.
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <stdio.h>

static bool label(SDL_Surface *page, const char *text, int size, SDL_Color color,
                  int x, int y, int width, int height) {
    TTF_Font *font = TTF_OpenFont("data/font.ttf", (float)size);
    if (!font)
        return false;
    SDL_Surface *glyphs = TTF_RenderText_Blended(font, text, 0, color);
    TTF_CloseFont(font);
    if (!glyphs)
        return false;
    SDL_Rect dest = {x, y, glyphs->w, glyphs->h};
    if (width > 0) {
        dest.x += (width - glyphs->w) / 2;
        dest.y += (height - glyphs->h) / 2;
    }
    bool ok = SDL_SetSurfaceBlendMode(glyphs, SDL_BLENDMODE_NONE) &&
              SDL_BlitSurface(glyphs, NULL, page, &dest);
    SDL_DestroySurface(glyphs);
    return ok;
}

int main(void) {
    const SDL_Color white = {255, 255, 255, 255};
    const SDL_Color blue = {80, 120, 255, 255};
    if (!TTF_Init()) {
        fprintf(stderr, "Cannot initialize SDL_ttf: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Surface *page = SDL_CreateSurface(1280, 720, SDL_PIXELFORMAT_RGBA32);
    bool ok = page &&
        label(page, "[Press Enter to Play]", 44, white, 25, 25, 0, 0) &&
        label(page, "Mutatris", 220, white, 50, 250, 0, 0) &&
        label(page, "lostsidedead.biz", 44, blue, 780, 670, 0, 0) &&
        SDL_SavePNG(page, "data/title_text.png") &&
        SDL_FillSurfaceRect(page, NULL, 0) &&
        label(page, "Mutatris", 36, white, 560, 325, 0, 0) &&
        label(page, "Press Space", 18, white, 530, 548, 217, 78) &&
        SDL_SavePNG(page, "data/start_text.png");
    if (!ok)
        fprintf(stderr, "Cannot generate Mutatris menu labels: %s\n", SDL_GetError());
    SDL_DestroySurface(page);
    TTF_Quit();
    return ok ? 0 : 1;
}
