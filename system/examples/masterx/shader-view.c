int main(void) {
    int previous = mx_dimension_current();
    int dimension = mx_dimension_create("ShaderView");
    int window = mx_window_create_hidden(dimension, "ShaderView", 80, 70, 610, 446);
    mx_window_set_min_size(window, 300, 220);
    mx_label_create(window, "Effect strength", 16, 12);
    int slider = mx_slider_create(window, 16, 36, 250, 22, 0, 100, 65, 0);
    int view = mx_shaderview_create(window, 16, 74, 576, 324,
                                    "assets/images/wallpaper.png",
                                    "examples/masterx/shader-view.frag",
                                    "examples/masterx/shader-view.vert");
    mx_control_set_anchors(window, view, MX_ANCHOR_LEFT | MX_ANCHOR_RIGHT |
                                        MX_ANCHOR_TOP | MX_ANCHOR_BOTTOM);
    mx_shaderview_set_uniform(window, view, "uStrength", 0.65f);
    mx_shaderview_set_uniform(window, view, "uTint", 0.30f, 0.78f, 1.0f);
    mx_window_focus(window);

    int strength = 65;
    while (mx_window_is_open(window)) {
        int value = mx_control_get_value(window, slider);
        if (value != strength) {
            strength = value;
            mx_shaderview_set_uniform(window, view, "uStrength", strength / 100.0f);
        }
        mx_ui_wait(16);
    }

    if (mx_dimension_current() == dimension)
        mx_dimension_show(previous);
    return 0;
}
