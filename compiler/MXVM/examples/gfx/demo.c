using graphics;

int main(int argc, char **argv) {
    if (!gfx_open("MXVM graphics", 480, 270))
        return 1;

    int frames = argc > 1 ? 1 : 180;
    int success = 1;
    for (int frame = 0; frame < frames && gfx_running(); ++frame) {
        int event;
        while ((event = gfx_poll()) > 0) {
            if (event == 1 || (event == 2 && gfx_key() == 27)) {
                gfx_close();
                return 0;
            }
        }
        float x = 28.0f + 2.25f * frame;
        if (event < 0 || !gfx_color(17, 24, 39, 255) || !gfx_clear() ||
            !gfx_color(210, 238, 255, 255) || !gfx_text(24, 24, "MXVM / gfx") ||
            !gfx_line(24, 160, 456, 160) || !gfx_rect(24, 100, 432, 52) ||
            !gfx_color(68, 218, 184, 255) || !gfx_fill_rect(x, 104, 20, 44) ||
            !gfx_present()) {
            success = 0;
            break;
        }
        gfx_delay(16);
    }
    gfx_close();
    return success ? 0 : 1;
}
