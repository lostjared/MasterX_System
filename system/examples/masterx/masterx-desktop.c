using cstd;

int main(void) {
    int previous = mx_dimension_current();
    int desktop = mx_dimension_create("ls-C Demo");
    int window = mx_window_create(desktop, "Click counter", 90, 90, 380, 210);
    int label = mx_label_create(window, "Clicks: 0", 18, 20);
    int button = mx_button_create(window, "Count a click", 18, 60, 132, 34);
    int close = mx_button_create(window, "Close", 164, 60, 92, 34);
    int count = 0;
    char message[64];

    mx_dimension_show(desktop);
    while (mx_window_is_open(window)) {
        if (mx_button_clicked(window, close)) {
            mx_window_close(window);
            break;
        }
        if (mx_button_clicked(window, button)) {
            cstd_snprintf(message, sizeof(message), "Clicks: %d", ++count);
            mx_control_set_text(window, label, message);
        }
        mx_ui_wait(20);
    }

    if (mx_dimension_current() == desktop)
        mx_dimension_show(previous);
    return 0;
}
