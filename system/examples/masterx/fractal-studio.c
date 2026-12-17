/* Fractal Studio, ported from the GPL-3.0 fractal-studio project. */
using cstd;

enum {
    PARAMETERS = 10, EXPORT_PNG, RESET, RANDOMIZE, HELP,
    ZOOM_CHANGED, DETAIL_CHANGED, SPEED_CHANGED,
    TYPE_BASE = 100, PALETTE_BASE = 110, PRESET_BASE = 120, SIZE_BASE = 130
};

struct Studio {
    double x, y, julia_x, julia_y, zoom;
    int detail, type, palette, width, height;
    double phase;
    unsigned int random_state;
};

double clamp_value(double value, double low, double high) {
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

void reset_studio(struct Studio *s) {
    s->x = -0.743643887032151;
    s->y = 0.142625924205330;
    s->julia_x = -0.4;
    s->julia_y = 0.6;
    s->zoom = 1000.0;
    s->detail = 100;
    s->type = 0;
    s->palette = 0;
    s->width = 800;
    s->height = 600;
    s->phase = 0.0;
}

double random_unit(struct Studio *s) {
    s->random_state = 1664525u * s->random_state + 1013904223u;
    return (s->random_state >> 8) / 16777216.0;
}

void randomize(struct Studio *s) {
    s->x = random_unit(s) * 4.0 - 2.0;
    s->y = random_unit(s) * 4.0 - 2.0;
    s->zoom = 100.0 + random_unit(s) * 1000.0;
    s->detail = 50 + (int)(random_unit(s) * 200.0);
    s->phase = random_unit(s) * 1024.0;
    if (s->type == 1) {
        s->julia_x = random_unit(s) * 2.0 - 1.0;
        s->julia_y = random_unit(s) * 2.0 - 1.0;
    }
}

void load_preset(struct Studio *s, int preset) {
    s->type = 0;
    if (preset == 0) {
        s->x = -0.743643887037151; s->y = 0.13182590420533; s->zoom = 500000.0;
    } else if (preset == 1) {
        s->x = -0.235125; s->y = 0.827215; s->zoom = 4000.0;
    } else if (preset == 2) {
        s->x = -0.8; s->y = 0.156; s->zoom = 1000.0;
    } else {
        s->x = -0.154; s->y = 1.0405; s->zoom = 100.0;
    }
}

void set_export_size(struct Studio *s, int choice) {
    int widths[4] = {800, 1920, 2560, 3840};
    int heights[4] = {600, 1080, 1440, 2160};
    s->width = widths[choice];
    s->height = heights[choice];
}

void zoom_at(struct Studio *s, double x, double y, double factor) {
    double previous = s->zoom;
    s->zoom = clamp_value(s->zoom * factor, 0.1, 1000000.0);
    // Keep the complex coordinate under the pointer fixed while zooming.
    double offset = 1.0 / previous - 1.0 / s->zoom;
    s->x = clamp_value(s->x + (x - 0.5) * offset, -4.0, 4.0);
    s->y = clamp_value(s->y + (0.5 - y) * offset, -4.0, 4.0);
}

int apply_studio(int window, int view, const struct Studio *s) {
    return mx_shaderview_set_uniform(window, view, "uCenter", s->x, s->y) &&
           mx_shaderview_set_uniform(window, view, "uJulia", s->julia_x, s->julia_y) &&
           mx_shaderview_set_uniform(window, view, "uZoom", s->zoom) &&
           mx_shaderview_set_uniform(window, view, "uIterations", s->detail) &&
           mx_shaderview_set_uniform(window, view, "uFractalType", s->type) &&
           mx_shaderview_set_uniform(window, view, "uPalette", s->palette) &&
           mx_shaderview_set_uniform(window, view, "uPhase", s->phase);
}

void update_controls(int window, int status, int zoom, int detail, const struct Studio *s) {
    const char *types[4] = {"Mandelbrot", "Julia", "Burning Ship", "Tricorn"};
    const char *palettes[6] = {"Random", "Fire", "Ocean", "Nebula", "Grayscale", "Psychedelic"};
    char text[192];
    cstd_snprintf(text, sizeof(text), "%s | %s | Center %.9g, %.9g | Zoom %.5g | %d iterations | PNG %d x %d",
                  types[s->type], palettes[s->palette], s->x, s->y, s->zoom, s->detail, s->width, s->height);
    mx_control_set_text(window, status, text);
    mx_control_set_value(window, zoom, (int)(cstd_log10(s->zoom) * 30.0 + 31.5));
    mx_control_set_value(window, detail, s->detail);
}

int edit_parameters(int dimension, struct Studio *s) {
    int dialog = mx_window_create_hidden(dimension, "Fractal Parameters", 100, 100, 450, 318);
    mx_label_create(dialog, "Edit one row per setting, in the order shown.", 14, 8);
    mx_label_create(dialog, "Center X/Y, Julia X/Y, zoom, iterations, PNG width/height", 14, 29);
    int editor = mx_textview_create_at(dialog, 14, 53, 405, 147);
    mx_textview_set_chrome(dialog, editor, 0, 0);
    int apply = mx_button_create(dialog, "Apply", 14, 215, 86, 28);
    int cancel = mx_button_create(dialog, "Cancel", 108, 215, 86, 28);
    int status = mx_label_create(dialog, "", 14, 250);
    char text[512];
    cstd_snprintf(text, sizeof(text), "%.15g %.15g\n%.15g %.15g\n%.15g\n%d\n%d %d",
                  s->x, s->y, s->julia_x, s->julia_y, s->zoom, s->detail, s->width, s->height);
    mx_textview_set_text(dialog, editor, text);
    mx_window_focus(dialog);
    mx_textview_focus(dialog, editor);
    while (mx_window_is_open(dialog)) {
        if (mx_button_clicked(dialog, cancel))
            break;
        if (mx_button_clicked(dialog, apply)) {
            double x, y, jx, jy, z;
            int iterations, width, height;
            char extra;
            if (mx_textview_get_text(dialog, editor, text, sizeof(text)) >= 0 &&
                cstd_sscanf(text, "%lf %lf %lf %lf %lf %d %d %d %c",
                            &x, &y, &jx, &jy, &z, &iterations, &width, &height, &extra) == 8 &&
                x >= -4.0 && x <= 4.0 && y >= -4.0 && y <= 4.0 &&
                jx >= -4.0 && jx <= 4.0 && jy >= -4.0 && jy <= 4.0 &&
                z >= 0.1 && z <= 1000000.0 && iterations >= 10 && iterations <= 1000 &&
                width >= 1 && width <= 4096 && height >= 1 && height <= 4096) {
                s->x = x; s->y = y; s->julia_x = jx; s->julia_y = jy;
                s->zoom = z; s->detail = iterations; s->width = width; s->height = height;
                mx_window_close(dialog);
                return 1;
            }
            mx_control_set_text(dialog, status, "Check the values and try again.");
        }
        mx_ui_wait(16);
    }
    if (mx_window_is_open(dialog))
        mx_window_close(dialog);
    return 0;
}

void export_png(int window, int view, int status, const struct Studio *s) {
    char path[4096];
    if (!mx_dialog_file(1, "fractal.png", path, sizeof(path))) return;
    int length = (int)cstd_strlen(path);
    if (length < 4 || (path[length - 4] != '.' ||
        (path[length - 3] != 'p' && path[length - 3] != 'P') ||
        (path[length - 2] != 'n' && path[length - 2] != 'N') ||
        (path[length - 1] != 'g' && path[length - 1] != 'G'))) {
        if (length + 4 >= sizeof(path)) {
            mx_control_set_text(window, status, "The PNG path is too long.");
            return;
        }
        cstd_snprintf(path + length, sizeof(path) - length, ".png");
    }
    if (mx_shaderview_save_png(window, view, path, s->width, s->height))
        mx_control_set_text(window, status, "PNG saved.");
    else
        mx_control_set_text(window, status, "Could not save the PNG.");
}

void add_studio_menus(int window) {
    int file = mx_menu_add(window, "File");
    mx_menu_item_add(window, file, "Save PNG...", EXPORT_PNG, 's');
    int size = mx_menu_submenu_add(window, file, "Export size");
    mx_menu_item_add(window, size, "800 x 600", SIZE_BASE, 0);
    mx_menu_item_add(window, size, "1920 x 1080", SIZE_BASE + 1, 0);
    mx_menu_item_add(window, size, "2560 x 1440", SIZE_BASE + 2, 0);
    mx_menu_item_add(window, size, "3840 x 2160", SIZE_BASE + 3, 0);
    int fractal = mx_menu_add(window, "Fractal");
    mx_menu_item_add(window, fractal, "Mandelbrot", TYPE_BASE, 0);
    mx_menu_item_add(window, fractal, "Julia", TYPE_BASE + 1, 0);
    mx_menu_item_add(window, fractal, "Burning Ship", TYPE_BASE + 2, 0);
    mx_menu_item_add(window, fractal, "Tricorn", TYPE_BASE + 3, 0);
    mx_menu_item_add(window, fractal, "Parameters...", PARAMETERS, 'e');
    mx_menu_item_add(window, fractal, "Randomize", RANDOMIZE, 0);
    mx_menu_item_add(window, fractal, "Reset defaults", RESET, 0);
    int palette = mx_menu_add(window, "Palette");
    mx_menu_item_add(window, palette, "Random colors", PALETTE_BASE, 0);
    mx_menu_item_add(window, palette, "Fire", PALETTE_BASE + 1, 0);
    mx_menu_item_add(window, palette, "Ocean", PALETTE_BASE + 2, 0);
    mx_menu_item_add(window, palette, "Nebula", PALETTE_BASE + 3, 0);
    mx_menu_item_add(window, palette, "Grayscale", PALETTE_BASE + 4, 0);
    mx_menu_item_add(window, palette, "Psychedelic", PALETTE_BASE + 5, 0);
    int presets = mx_menu_add(window, "Presets");
    mx_menu_item_add(window, presets, "Seahorse Valley", PRESET_BASE, 0);
    mx_menu_item_add(window, presets, "Elephant Valley", PRESET_BASE + 1, 0);
    mx_menu_item_add(window, presets, "Lightning Spiral", PRESET_BASE + 2, 0);
    mx_menu_item_add(window, presets, "Dendrite", PRESET_BASE + 3, 0);
    int help = mx_menu_add(window, "Help");
    mx_menu_item_add(window, help, "Controls", HELP, 0);
}

int main(void) {
    struct Studio s;
    reset_studio(&s);
    s.random_state = (unsigned int)mx_ui_ticks();
    int dimension = mx_dimension_create("Fractal Studio");
    int window = mx_window_create_hidden(dimension, "Fractal Studio", 48, 60, 880, 595);
    mx_window_set_min_size(window, 735, 345);
    add_studio_menus(window);

    mx_label_create(window, "Zoom", 14, 7);
    mx_label_create(window, "Iterations", 179, 7);
    int speed_label = mx_label_create(window, "Speed: 3.0x", 344, 7);
    int zoom = mx_slider_create(window, 14, 27, 148, 20, 1, 211, 121, ZOOM_CHANGED);
    int detail = mx_slider_create(window, 179, 27, 148, 20, 10, 1000, 100, DETAIL_CHANGED);
    int speed = mx_slider_create(window, 344, 27, 137, 20, 1, 80, 30, SPEED_CHANGED);
    int animate = mx_checkbox_create(window, "Animate", 498, 10, 84, 22, 0, 0);
    int pan = mx_checkbox_create(window, "Drag to pan", 498, 34, 108, 22, 0, 0);
    int params = mx_button_create(window, "Parameters", 612, 19, 96, 28);
    int status = mx_label_create(window, "", 14, 62);
    int view = mx_shaderview_create(window, 14, 86, 850, 455,
        "examples/masterx/fractal-viewer.png", "examples/masterx/fractal-studio.frag", "");
    mx_control_set_anchors(window, view, MX_ANCHOR_LEFT | MX_ANCHOR_TOP |
                                         MX_ANCHOR_RIGHT | MX_ANCHOR_BOTTOM);
    if (!apply_studio(window, view, &s)) {
        mx_window_close(window);
        return 1;
    }
    update_controls(window, status, zoom, detail, &s);
    mx_window_set_maximized(window, 1);
    mx_window_focus(window);
    int drag_x = 0, drag_y = 0;
    unsigned long long last_time = mx_ui_ticks();

    while (mx_window_is_open(window)) {
        int changed = 0;
        int origin, action;
        if (mx_button_clicked(window, params)) {
            changed = edit_parameters(dimension, &s);
            mx_window_focus(window);
        }
        while ((action = mx_dimension_next_action(dimension, &origin)) != 0) {
            if (origin != window) continue;
            if (action >= TYPE_BASE && action < TYPE_BASE + 4) {
                s.type = action - TYPE_BASE;
                if (s.type == 1) { s.x = 0.0; s.y = 0.0; s.zoom = 0.3; }
                changed = 1;
            } else if (action >= PALETTE_BASE && action < PALETTE_BASE + 6) {
                s.palette = action - PALETTE_BASE;
                changed = 1;
            } else if (action >= PRESET_BASE && action < PRESET_BASE + 4) {
                load_preset(&s, action - PRESET_BASE);
                changed = 1;
            } else if (action >= SIZE_BASE && action < SIZE_BASE + 4) {
                set_export_size(&s, action - SIZE_BASE);
                changed = 1;
            } else if (action == PARAMETERS) {
                if (edit_parameters(dimension, &s)) changed = 1;
                mx_window_focus(window);
            } else if (action == EXPORT_PNG) {
                apply_studio(window, view, &s);
                export_png(window, view, status, &s);
            } else if (action == RESET) {
                reset_studio(&s);
                mx_control_set_value(window, animate, 0);
                mx_control_set_value(window, pan, 0);
                mx_control_set_value(window, speed, 30);
                mx_control_set_text(window, speed_label, "Speed: 3.0x");
                changed = 1;
            } else if (action == RANDOMIZE) {
                randomize(&s);
                changed = 1;
            } else if (action == ZOOM_CHANGED) {
                zoom_at(&s, 0.5, 0.5, cstd_pow(10.0, (mx_control_get_value(window, zoom) - 31) / 30.0) / s.zoom);
                changed = 1;
            } else if (action == DETAIL_CHANGED) {
                s.detail = mx_control_get_value(window, detail);
                changed = 1;
            } else if (action == SPEED_CHANGED) {
                char label[32];
                cstd_snprintf(label, sizeof(label), "Speed: %.1fx",
                              mx_control_get_value(window, speed) / 10.0);
                mx_control_set_text(window, speed_label, label);
            } else if (action == HELP) {
                mx_dialog_message("Fractal Studio",
                    "Scroll to zoom. Click to zoom in at a point, or right-click to zoom out. "
                    "Enable Drag to pan or use the arrow keys. Choose File > Save PNG to export. "
                    "Use the title-bar restore button to return to a smaller window.", 0);
            }
        }

        int x, y, event;
        while ((event = mx_shaderview_next_pointer(window, view, &x, &y)) != 0) {
            if (event == MX_SHADER_RIGHT) {
                zoom_at(&s, x / 10000.0, y / 10000.0, 0.5);
                changed = 1;
            } else if (event == MX_SHADER_LEFT && !mx_control_get_value(window, pan)) {
                zoom_at(&s, x / 10000.0, y / 10000.0, 2.0);
                changed = 1;
            } else if (event == MX_SHADER_DRAG && mx_control_get_value(window, pan)) {
                s.x = clamp_value(s.x - (x - drag_x) / (10000.0 * s.zoom), -4.0, 4.0);
                s.y = clamp_value(s.y + (y - drag_y) / (10000.0 * s.zoom), -4.0, 4.0);
                changed = 1;
            }
            drag_x = x; drag_y = y;
        }
        int wheel = mx_shaderview_take_wheel(window, view);
        if (wheel) {
            zoom_at(&s, 0.5, 0.5, cstd_pow(1.15, clamp_value(wheel, -40.0, 40.0)));
            changed = 1;
        }
        int key, dx = 0, dy = 0;
        while ((key = mx_window_next_key(window)) != 0) {
            dx += (key == MX_KEY_RIGHT) - (key == MX_KEY_LEFT);
            dy += (key == MX_KEY_UP) - (key == MX_KEY_DOWN);
        }
        if (dx || dy) {
            s.x = clamp_value(s.x + dx * 0.075 / s.zoom, -4.0, 4.0);
            s.y = clamp_value(s.y + dy * 0.075 / s.zoom, -4.0, 4.0);
            changed = 1;
        }
        if (changed) {
            apply_studio(window, view, &s);
            update_controls(window, status, zoom, detail, &s);
        }
        unsigned long long now = mx_ui_ticks();
        if (mx_control_get_value(window, animate)) {
            s.phase += clamp_value((now - last_time) / 1000.0, 0.0, 0.1) *
                       mx_control_get_value(window, speed) / 10.0;
            mx_shaderview_set_uniform(window, view, "uPhase", s.phase);
        }
        last_time = now;
        mx_ui_wait(16);
    }
    return 0;
}

