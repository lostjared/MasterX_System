#include "../modules/sdl/mx_sdl.h"
#include <stdio.h>

static int check_resources(const char *bitmap) {
    if (init() != 0 || !init_text())
        return 1;
    int64_t window = create_window("resource check", 0, 0, 32, 32, 0);
    int64_t renderer = create_renderer(window, -1, 0);
    int64_t texture = load_texture(renderer, bitmap);
    if (texture < 0)
        return 2;
    set_window_icon(UINT64_MAX, bitmap);
    destroy_renderer(renderer);
    destroy_texture(texture);
    renderer = create_renderer(window, -1, 0);
    texture = load_texture(renderer, bitmap);
    if (texture < 0)
        return 3;
    destroy_window(window);
    void *pixels = NULL;
    int64_t pitch = -1;
    if (lock_texture(texture, &pixels, &pitch) || pixels || pitch)
        return 4;
    destroy_renderer(renderer);

    // A two-sample silent PCM file, mono, 8 kHz.
    static const unsigned char wav[] = {
        'R','I','F','F',38,0,0,0,'W','A','V','E','f','m','t',' ',
        16,0,0,0,1,0,1,0,64,31,0,0,64,31,0,0,1,0,8,0,
        'd','a','t','a',2,0,0,0,128,128
    };
    FILE *file = fopen("lifetime.wav", "wb");
    if (!file)
        return 5;
    size_t written = fwrite(wav, 1, sizeof(wav), file);
    if (fclose(file) || written != sizeof(wav))
        return 6;
    int64_t first, second, length, spec;
    if (!load_wav("lifetime.wav", &first, &length, &spec) || length != 2 || !spec ||
        !load_wav("lifetime.wav", &second, &length, &spec))
        return 7;
    free_wav(first);
    free_wav(first);
    // Leave the second buffer and the text subsystem for quit().
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2)
        return 1;
    for (int i = 0; i < 2; ++i) {
        int status = check_resources(argv[1]);
        quit();
        if (status)
            return status;
    }
    return 0;
}
