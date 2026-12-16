using cstd;

int main(void) {
    int previous = mx_dimension_current();
    int dimension = mx_dimension_create("Shader");
    int window = mx_window_create_hidden(dimension, "Shader", 80, 65, 850, 560);
    mx_window_set_min_size(window, 240, 180);
    int file = mx_menu_add(window, "File");
    mx_menu_item_add(window, file, "Open Shader...    Ctrl+O", 1, 'o');
    mx_menu_item_add(window, file, "Open Image...    Ctrl+I", 3, 'i');
    mx_menu_item_add(window, file, "Close", 2, 0);
    int view = mx_shaderview_create(window, 0, 0, 848, 528,
        "assets/images/wallpaper.png", "examples/masterx/shader-visual.frag", "");
    mx_control_set_anchors(window, view, MX_ANCHOR_LEFT | MX_ANCHOR_RIGHT |
                                        MX_ANCHOR_TOP | MX_ANCHOR_BOTTOM);
    mx_window_focus(window);
    char path[4096];
    while (mx_window_is_open(window)) {
        int origin;
        int action = mx_dimension_next_action(dimension, &origin);
        if (origin == window && action == 1 && mx_dialog_file(0, "", path, sizeof(path))) {
            long long dot = cstd_strrchr_index(path, '.');
            if (dot >= 0 && (cstd_strcmp(path + dot, ".glsl") == 0 ||
                             cstd_strcmp(path + dot, ".frag") == 0))
                mx_shaderview_set_fragment(window, view, path);
            else
                mx_dialog_message("Shader", "Select a .glsl or .frag file.", 0);
        }
        if (origin == window && action == 3 && mx_dialog_file(0, "", path, sizeof(path)))
            mx_shaderview_set_image(window, view, path);
        if (origin == window && action == 2)
            mx_window_close(window);
        mx_ui_wait(16);
    }
    if (mx_dimension_current() == dimension)
        mx_dimension_show(previous);
    return 0;
}
