#include <stdint.h>
#include <stdlib.h>

int mxvk_camera(float x, float y, float z, float tx, float ty, float tz,
                float fov, float near_clip, float far_clip) {
    if (x != 1 || y != 2 || z != 3 || tx != 4 || ty != 5 || tz != 6 ||
        fov != 7 || near_clip != 8 || far_clip != 9)
        abort();
    return -7;
}

void render_texture(int64_t r, int64_t t, int64_t sx, int64_t sy,
                    int64_t sw, int64_t sh, int64_t dx, int64_t dy,
                    int64_t dw, int64_t dh) {
    if (r != 1 || t != 2 || sx != 3 || sy != 4 || sw != 5 || sh != 6 ||
        dx != 7 || dy != 8 || dw != 4294967297LL || dh != 4294967298LL)
        abort();
}

void draw_text(int64_t r, int64_t f, const char *s, int64_t x, int64_t y,
               int64_t red, int64_t g, int64_t b, int64_t a) {
    if (r != 1 || f != 2 || !s || x != 4 || y != 5 || red != 6 ||
        g != 7 || b != 8 || a != 4294967299LL)
        abort();
}
