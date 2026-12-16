using cstd;

enum { ZOOM_CHANGED = 1, DETAIL_CHANGED, PALETTE_CHANGED, X_CHANGED, Y_CHANGED };
enum { PAN_LIMIT = 1000, PAN_STEP = 120 };
enum { ZOOM_MAX = 120, WHEEL_ZOOM_STEP = 3 };

struct FractalSettings {
    float origin_x, origin_y, scale;
    int pan_x, pan_y;
    int zoom, detail, palette;
};

void fractal_reset(struct FractalSettings *settings) {
    settings->origin_x = -0.65f;
    settings->origin_y = 0.0f;
    settings->scale = 1.0f;
    settings->pan_x = 0;
    settings->pan_y = 0;
    settings->zoom = 0;
    settings->detail = 128;
    settings->palette = 20;
}

float fractal_offset(const struct FractalSettings *settings, int position) {
    return 2.0f * settings->scale * position / PAN_LIMIT;
}

void fractal_recenter(struct FractalSettings *settings) {
    settings->origin_x += fractal_offset(settings, settings->pan_x);
    settings->origin_y += fractal_offset(settings, settings->pan_y);
    settings->pan_x = 0;
    settings->pan_y = 0;
}

int fractal_zoom(struct FractalSettings *settings, int value, int window, int center_x, int center_y) {
    if (value < 0)
        value = 0;
    if (value > ZOOM_MAX)
        value = ZOOM_MAX;
    if (value == settings->zoom)
        return 0;
    fractal_recenter(settings);
    settings->zoom = value;
    settings->scale = (float)cstd_pow(2.0, -value / 12.0);
    mx_control_set_value(window, center_x, 0);
    mx_control_set_value(window, center_y, 0);
    return 1;
}

int fractal_update(int window, int view, const struct FractalSettings *settings) {
    float x = settings->origin_x + fractal_offset(settings, settings->pan_x);
    float y = settings->origin_y + fractal_offset(settings, settings->pan_y);
    return mx_shaderview_set_uniform(window, view, "uCenter", x, y) &&
           mx_shaderview_set_uniform(window, view, "uZoom", settings->zoom / 12.0f) &&
           mx_shaderview_set_uniform(window, view, "uIterations", settings->detail) &&
           mx_shaderview_set_uniform(window, view, "uPalette", settings->palette / 100.0f);
}

int main(void) {
    struct FractalSettings settings;
    fractal_reset(&settings);
    int previous = mx_dimension_current();
    int dimension = mx_dimension_create("Fractal Viewer");
    int window = mx_window_create_hidden(dimension, "Fractal Viewer", 70, 65, 850, 620);
    mx_window_set_min_size(window, 620, 320);

    mx_label_create(window, "Zoom", 16, 8);
    mx_label_create(window, "Iteration limit", 184, 8);
    mx_label_create(window, "Palette", 352, 8);
    int zoom = mx_slider_create(window, 16, 28, 148, 21, 0, ZOOM_MAX, settings.zoom, ZOOM_CHANGED);
    int detail = mx_slider_create(window, 184, 28, 148, 21, 24, 256, settings.detail, DETAIL_CHANGED);
    int palette = mx_slider_create(window, 352, 28, 148, 21, 0, 100, settings.palette, PALETTE_CHANGED);
    int reset = mx_button_create(window, "Reset view", 516, 20, 86, 28);
    mx_label_create(window, "Center X", 16, 55);
    mx_label_create(window, "Center Y", 270, 55);
    int center_x = mx_slider_create(window, 16, 75, 230, 21, -PAN_LIMIT, PAN_LIMIT, 0, X_CHANGED);
    int center_y = mx_slider_create(window, 270, 75, 230, 21, -PAN_LIMIT, PAN_LIMIT, 0, Y_CHANGED);
    mx_label_create(window, "Scroll over the fractal to zoom. Arrow keys pan.", 16, 104);

    int view = mx_shaderview_create(window, 16, 127, 816, 445,
                                    "examples/masterx/fractal-viewer.png",
                                    "examples/masterx/fractal-viewer.frag", "");
    mx_control_set_anchors(window, view, MX_ANCHOR_LEFT | MX_ANCHOR_RIGHT |
                                        MX_ANCHOR_TOP | MX_ANCHOR_BOTTOM);
    if (!fractal_update(window, view, &settings)) {
        mx_window_close(window);
        return 1;
    }
    mx_shaderview_take_wheel(window, view);
    mx_window_focus(window);

    while (mx_window_is_open(window)) {
        int dirty = 0;
        int action, origin;
        while ((action = mx_dimension_next_action(dimension, &origin)) != 0) {
            if (origin != window)
                continue;
            if (action == ZOOM_CHANGED)
                fractal_zoom(&settings, mx_control_get_value(window, zoom), window, center_x, center_y);
            else if (action == DETAIL_CHANGED)
                settings.detail = mx_control_get_value(window, detail);
            else if (action == PALETTE_CHANGED)
                settings.palette = mx_control_get_value(window, palette);
            else if (action == X_CHANGED)
                settings.pan_x = mx_control_get_value(window, center_x);
            else if (action == Y_CHANGED)
                settings.pan_y = mx_control_get_value(window, center_y);
            dirty = 1;
        }

        int wheel = mx_shaderview_take_wheel(window, view);
        if (wheel) {
            if (wheel < -ZOOM_MAX)
                wheel = -ZOOM_MAX;
            if (wheel > ZOOM_MAX)
                wheel = ZOOM_MAX;
            if (fractal_zoom(&settings, settings.zoom + wheel * WHEEL_ZOOM_STEP, window, center_x, center_y)) {
                mx_control_set_value(window, zoom, settings.zoom);
                dirty = 1;
            }
        }

        int dx = 0, dy = 0, key;
        while ((key = mx_window_next_key(window)) != 0) {
            dx += (key == MX_KEY_RIGHT) - (key == MX_KEY_LEFT);
            dy += (key == MX_KEY_UP) - (key == MX_KEY_DOWN);
        }
        if (dx || dy) {
            settings.pan_x += PAN_STEP * dx;
            settings.pan_y += PAN_STEP * dy;
            if (settings.pan_x < -PAN_LIMIT || settings.pan_x > PAN_LIMIT ||
                settings.pan_y < -PAN_LIMIT || settings.pan_y > PAN_LIMIT)
                fractal_recenter(&settings);
            mx_control_set_value(window, center_x, settings.pan_x);
            mx_control_set_value(window, center_y, settings.pan_y);
            dirty = 1;
        }
        if (mx_button_clicked(window, reset)) {
            fractal_reset(&settings);
            mx_control_set_value(window, zoom, settings.zoom);
            mx_control_set_value(window, detail, settings.detail);
            mx_control_set_value(window, palette, settings.palette);
            mx_control_set_value(window, center_x, settings.pan_x);
            mx_control_set_value(window, center_y, settings.pan_y);
            dirty = 1;
        }
        if (dirty)
            fractal_update(window, view, &settings);
        mx_ui_wait(16);
    }

    if (mx_dimension_current() == dimension)
        mx_dimension_show(previous);
    return 0;
}
