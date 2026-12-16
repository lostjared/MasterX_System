using cstd;

int main(void) {
    int previous = mx_dimension_current();
    int dimension = mx_dimension_create("Set Text Color");
    int window = mx_window_create_hidden(dimension, "Set Text Color", 110, 90, 420, 300);
    int packed = gettextcolor();
    int red = (packed >> 16) & 255, green = (packed >> 8) & 255, blue = packed & 255;
    mx_label_create(window, "Red", 16, 16);
    mx_label_create(window, "Green", 16, 48);
    mx_label_create(window, "Blue", 16, 80);
    int rslider = mx_slider_create(window, 85, 14, 315, 22, 0, 255, red, 1);
    int gslider = mx_slider_create(window, 85, 46, 315, 22, 0, 255, green, 1);
    int bslider = mx_slider_create(window, 85, 78, 315, 22, 0, 255, blue, 1);
    mx_label_create(window, "RGB (0-255)", 16, 119);
    int input = mx_textview_create_at(window, 130, 108, 270, 48);
    mx_textview_set_chrome(window, input, 0, 0);
    int preview = mx_canvas_create(window, 16, 164, 384, 48);
    int apply = mx_button_create(window, "Apply", 224, 223, 80, 28);
    int cancel = mx_button_create(window, "Cancel", 320, 223, 80, 28);

    char text[4096];
    cstd_snprintf(text, sizeof(text), "%d, %d, %d", red, green, blue);
    mx_textview_set_text(window, input, text);
    mx_window_focus(window);
    int drawn = -1;
    while (mx_window_is_open(window)) {
        int origin;
        if (mx_dimension_next_action(dimension, &origin) == 1 && origin == window) {
            red = mx_control_get_value(window, rslider);
            green = mx_control_get_value(window, gslider);
            blue = mx_control_get_value(window, bslider);
            cstd_snprintf(text, sizeof(text), "%d, %d, %d", red, green, blue);
            mx_textview_set_text(window, input, text);
        }

        mx_textview_get_text(window, input, text, sizeof(text));
        char extra;
        int valid = cstd_sscanf(text, " %3d , %3d , %3d %c", &red, &green, &blue, &extra) == 3 &&
            red >= 0 && red <= 255 && green >= 0 && green <= 255 && blue >= 0 && blue <= 255;
        if (valid) {
            packed = (red << 16) | (green << 8) | blue;
            if (packed != drawn) {
                mx_control_set_value(window, rslider, red);
                mx_control_set_value(window, gslider, green);
                mx_control_set_value(window, bslider, blue);
                struct mx_draw_command swatch[1] = {
                    {MX_DRAW_FILL_RECT, 0, 0, 384, 48, red, green, blue, 255, ""}
                };
                mx_canvas_present(window, preview, swatch, 1);
                drawn = packed;
            }
        }
        if (mx_button_clicked(window, apply)) {
            if (valid) {
                setcolor(red, green, blue);
                mx_window_close(window);
                break;
            }
            mx_dialog_message("Set Text Color", "Enter three comma-separated values from 0 to 255.", 0);
        }
        if (mx_button_clicked(window, cancel)) {
            mx_window_close(window);
            break;
        }
        mx_ui_wait(16);
    }
    if (mx_dimension_current() == dimension)
        mx_dimension_show(previous);
    return 0;
}
