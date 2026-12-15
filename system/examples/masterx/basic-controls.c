enum { LINK_CHANGED = 1, SLIDER_CHANGED };

int main(void) {
    int previous = mx_dimension_current();
    int dimension = mx_dimension_create("Basic Controls");
    int window = mx_window_create_hidden(dimension, "Basic Controls", 90, 90, 360, 220);

    int link = mx_checkbox_create(window, "Link the progress bar to the slider",
                                  18, 16, 310, 26, 1, LINK_CHANGED);
    int slider = mx_slider_create(window, 18, 56, 312, 20, 0, 100, 35, SLIDER_CHANGED);
    int progress = mx_progress_create(window, 18, 95, 312, 18, 0, 100, 35);
    int reset = mx_button_create(window, "Reset", 18, 132, 90, 30);
    mx_window_focus(window);

    while (mx_window_is_open(window)) {
        int origin;
        int action = mx_dimension_next_action(dimension, &origin);
        if (origin == window && (action == LINK_CHANGED || action == SLIDER_CHANGED)) {
            if (mx_control_get_value(window, link))
                mx_control_set_value(window, progress, mx_control_get_value(window, slider));
        }
        if (mx_button_clicked(window, reset)) {
            mx_control_set_value(window, link, 1);
            mx_control_set_value(window, slider, 35);
            mx_control_set_value(window, progress, 35);
        }
        mx_ui_wait(16);
    }

    if (mx_dimension_current() == dimension)
        mx_dimension_show(previous);
    return 0;
}
