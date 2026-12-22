/* Live, read-only views of the MasterX error and system output logs. */

enum { LOG_ERROR = 1, LOG_SYSTEM = 2 };
char log_buffer[8192];

void log_title(int window, int kind) {
    mx_window_set_title(window, kind == LOG_ERROR ? "MasterX Error Log" :
                                                     "MasterX System Output");
}

void log_refresh(int window, int view, int kind, long long *offset, int replace) {
    if (replace) {
        mx_textview_set_text(window, view, "");
        *offset = 0;
    }
    int count;
    while ((count = mx_log_read(kind == LOG_ERROR ? 0 : 1, *offset,
                                log_buffer, sizeof(log_buffer))) > 0) {
        mx_textview_append_log(window, view, log_buffer);
        *offset += count;
    }
}

int main(void) {
    int previous = mx_dimension_current();
    int dimension = mx_dimension_create("Log");
    int window = mx_window_create_hidden(dimension, "MasterX Error Log", 24, 24, 900, 600);
    mx_window_set_opacity(window, 140);
    mx_window_set_min_size(window, 420, 240);
    int view = mx_textview_create_log_at(window, 8, 54, 880, 500);
    mx_textview_set_dark_mode(window, view, 1);
    mx_textview_set_chrome(window, view, 0, 0);
    int error = mx_button_create(window, "Error Log", 14, 12, 110, 30);
    int system = mx_button_create(window, "System Out Log", 132, 12, 140, 30);
    mx_control_set_anchors(window, view, MX_ANCHOR_LEFT | MX_ANCHOR_RIGHT |
                                           MX_ANCHOR_TOP | MX_ANCHOR_BOTTOM);
    mx_window_set_maximized(window, 1);
    mx_dimension_show(dimension);
    mx_window_focus(window);

    int kind = LOG_ERROR;
    long long offset = 0;
    log_title(window, kind);
    log_refresh(window, view, kind, &offset, 1);

    while (mx_window_is_open(window)) {
        int origin;
        int action = mx_dimension_next_action(dimension, &origin);
        if (mx_button_clicked(window, error)) {
            kind = LOG_ERROR;
            offset = 0;
            log_title(window, kind);
            log_refresh(window, view, kind, &offset, 1);
        } else if (mx_button_clicked(window, system)) {
            kind = LOG_SYSTEM;
            offset = 0;
            log_title(window, kind);
            log_refresh(window, view, kind, &offset, 1);
        }
        log_refresh(window, view, kind, &offset, 0);
        mx_ui_wait(100);
    }

    if (mx_dimension_current() == dimension)
        mx_dimension_show(previous);
    return 0;
}
