using graphics;

int main(void) {
    if (!gfx_open("MasterX Graphics", 480, 300))
        return 1;

    while (gfx_running()) {
        while (gfx_poll() > 0) {
        }
        if (!gfx_running() || gfx_key_down(27))
            break;

        gfx_color(24, 30, 46, 255);
        gfx_clear();
        gfx_color(230, 237, 250, 255);
        gfx_text(20, 20, "Hello from the graphics module");
        gfx_color(74, 154, 224, 255);
        gfx_fill_rect(20, 60, 160, 90);
        gfx_present();
        gfx_delay(16);
    }

    gfx_close();
    return 0;
}
