#include <string.h>

int mxvk_open_window(const char *title, int width, int height, int fullscreen, int vsync) {
    return title && title[0] == 'T' && width == 320 && height == 240 && fullscreen == 0 && vsync == 1 ? -7 : 0;
}

int mxvk_font_default(int size) {
    return size == 20;
}

int mxvk_sprite_load_layers(int sprite, const char *directory, const char *filenames, const char *fragment_shader) {
    return sprite == 3 && directory && filenames && fragment_shader &&
        strcmp(directory, "circuit-stack/") == 0 && strcmp(filenames, "block_red.png\n") == 0 &&
        strcmp(fragment_shader, "circuit-stack/field.frag.spv") == 0;
}

int mxvk_sprite_upload_hex(int sprite, int width, int height, const char *rgba) {
    return sprite == 3 && width == 1 && height == 1 && rgba && strcmp(rgba, "ff0000ff") == 0;
}

int mxvk_camera(float x, float y, float z, float tx, float ty, float tz, float fov, float near, float far) {
    return x == 1.5f && y == 2 && z == 3 && tx == 4 && ty == 5 &&
        tz == 6 && fov == 7 && near == 8 && far == 9 ? 42 : 0;
}

float mxvk_mouse_x(void) {
    return 1.25f;
}

unsigned long long mxvk_ticks(void) {
    return 4294967297ULL;
}
