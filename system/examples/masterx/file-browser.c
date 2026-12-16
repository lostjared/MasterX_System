using cstd;

enum { FB_ACTIVATE = 1, FB_PATH_BYTES = 131072 };

int fb_dimension;
int fb_window;
int fb_location;
int fb_status;
int fb_list;
int fb_preview;
long long fb_scan;
int fb_searching;
int fb_scanning;
int fb_count;
int fb_relative;
char *fb_root;
char *fb_path;

void fb_status_text(const char *text) {
    mx_control_set_text(fb_window, fb_status, text);
}

int fb_begin(const char *path, const char *pattern) {
    long long scan = cstd_dir_open(path, pattern);
    if (scan <= 0) {
        fb_status_text(scan < 0 ? "Invalid PCRE2 expression." : "Could not open that directory.");
        return 0;
    }
    int length = cstd_dir_path(scan, 0, fb_root, FB_PATH_BYTES);
    if (length <= 0 || length >= FB_PATH_BYTES) {
        cstd_dir_close(scan);
        fb_status_text("Could not read the directory path.");
        return 0;
    }
    if (fb_scan)
        cstd_dir_close(fb_scan);
    fb_scan = scan;
    fb_relative = length + (fb_root[length - 1] != '/');
    fb_searching = pattern[0] != '\0';
    fb_scanning = 1;
    fb_count = 0;
    mx_item_view_clear(fb_window, fb_list);
    mx_control_set_text(fb_window, fb_location, fb_root);
    fb_status_text(fb_searching ? "Searching filenames…" : "Reading directory…");
    return 1;
}

void fb_read_entries(void) {
    for (int i = 0; i < 12; ++i) {
        int entry = cstd_dir_next(fb_scan, 256);
        if (entry == -2)
            return;
        if (entry <= 0) {
            char status[96];
            if (entry < 0)
                cstd_snprintf(status, sizeof(status), "Scan ended early. %d entries shown.", fb_count);
            else if (fb_searching && fb_count == 0)
                cstd_snprintf(status, sizeof(status), "No filenames matched.");
            else if (fb_searching)
                cstd_snprintf(status, sizeof(status), "Search results: %d", fb_count);
            else
                cstd_snprintf(status, sizeof(status), "Directory entries: %d", fb_count);
            fb_status_text(status);
            fb_scanning = 0;
            return;
        }

        int size = cstd_dir_path(fb_scan, entry, fb_path, FB_PATH_BYTES);
        if (size < fb_relative || size >= FB_PATH_BYTES)
            mx_treeview_add(fb_window, fb_list, 0, "(Path unavailable)");
        else {
            if (cstd_dir_type(fb_scan, entry) == 2) {
                fb_path[size] = '/';
                fb_path[size + 1] = '\0';
            }
            mx_treeview_add(fb_window, fb_list, 0, fb_path + fb_relative);
        }
        ++fb_count;
    }
}

void fb_open(int entry) {
    if (entry <= 0) {
        fb_status_text("Select a file or folder to open.");
        return;
    }
    int size = cstd_dir_path(fb_scan, entry, fb_path, FB_PATH_BYTES);
    if (size <= 0 || size >= FB_PATH_BYTES) {
        fb_status_text("Could not read that path.");
        return;
    }
    int type = cstd_dir_type(fb_scan, entry);
    if (type == 2) {
        fb_begin(fb_path, "");
        return;
    }
    if (type != 1) {
        fb_status_text("Select a regular file or a folder.");
        return;
    }
    int preview = mx_window_create_hidden(fb_dimension, "File preview", 130, 95, 680, 430);
    int view = mx_textview_create(preview);
    if (!mx_textview_load(preview, view, fb_path)) {
        mx_window_close(preview);
        fb_status_text("Could not preview that file. Use a UTF-8 text file up to 8 MiB.");
        return;
    }
    if (fb_preview)
        mx_window_close(fb_preview);
    fb_preview = preview;
    mx_window_set_title(preview, fb_path);
    mx_window_focus(preview);
}

int main(int argc, char **argv) {
    fb_root = cstd_malloc(FB_PATH_BYTES);
    fb_path = cstd_malloc(FB_PATH_BYTES + 1);
    if (!fb_root || !fb_path) {
        cstd_free(fb_root);
        cstd_free(fb_path);
        return 1;
    }
    int previous = mx_dimension_current();
    fb_dimension = mx_dimension_create("File Browser");
    fb_window = mx_window_create_hidden(fb_dimension, "File Browser", 62, 52, 742, 501);
    mx_window_set_min_size(fb_window, 460, 320);
    fb_location = mx_label_create(fb_window, "", 14, 14);
    mx_label_create(fb_window, "Directory path or filename regex", 14, 44);
    int input = mx_textview_create_at(fb_window, 14, 64, 508, 55);
    int go = mx_button_create(fb_window, "Go", 534, 74, 66, 31);
    int search = mx_button_create(fb_window, "Search subtree", 610, 74, 116, 31);
    int up = mx_button_create(fb_window, "Up", 14, 131, 66, 31);
    int browse = mx_button_create(fb_window, "Browse / Refresh", 90, 131, 143, 31);
    int open = mx_button_create(fb_window, "Open selected", 243, 131, 128, 31);
    fb_list = mx_treeview_create(fb_window, 14, 175, 712, 255, 0);
    mx_treeview_set_activate_action(fb_window, fb_list, FB_ACTIVATE);
    fb_status = mx_label_create(fb_window, "", 14, 440);

    mx_textview_set_chrome(fb_window, input, 0, 0);
    mx_control_set_anchors(fb_window, input, MX_ANCHOR_LEFT | MX_ANCHOR_RIGHT);
    mx_control_set_anchors(fb_window, go, MX_ANCHOR_RIGHT);
    mx_control_set_anchors(fb_window, search, MX_ANCHOR_RIGHT);
    mx_control_set_anchors(fb_window, fb_list,
                           MX_ANCHOR_LEFT | MX_ANCHOR_RIGHT | MX_ANCHOR_TOP | MX_ANCHOR_BOTTOM);
    mx_control_set_anchors(fb_window, fb_status, MX_ANCHOR_BOTTOM);

    fb_begin(argc > 1 ? argv[1] : ".", "");
    mx_window_focus(fb_window);
    while (mx_window_is_open(fb_window)) {
        int origin;
        int action = mx_dimension_next_action(fb_dimension, &origin);
        if (origin == fb_window && action == FB_ACTIVATE)
            fb_open(mx_treeview_get_activated(fb_window, fb_list));
        if (mx_button_clicked(fb_window, open))
            fb_open(mx_item_view_get_selected(fb_window, fb_list));
        if (mx_button_clicked(fb_window, up) && fb_scan) {
            int length = cstd_dir_path(fb_scan, -1, fb_path, FB_PATH_BYTES);
            if (length > 0 && length < FB_PATH_BYTES && cstd_strcmp(fb_path, fb_root) != 0)
                fb_begin(fb_path, "");
        }
        if (mx_button_clicked(fb_window, browse))
            fb_begin(fb_scan ? fb_root : ".", "");
        int go_clicked = mx_button_clicked(fb_window, go);
        int search_clicked = mx_button_clicked(fb_window, search);
        if (go_clicked || search_clicked) {
            int length = mx_textview_get_text(fb_window, input, fb_path, FB_PATH_BYTES);
            if (length == 0)
                fb_status_text(go_clicked ? "Enter a directory path." : "Enter a filename regular expression.");
            else if (length > 0 && go_clicked)
                fb_begin(fb_path, "");
            else if (length > 0)
                fb_begin(fb_scan ? fb_root : ".", fb_path);
        }
        if (fb_scanning)
            fb_read_entries();
        mx_ui_wait(12);
    }

    if (fb_scan)
        cstd_dir_close(fb_scan);
    cstd_free(fb_root);
    cstd_free(fb_path);
    if (fb_preview)
        mx_window_close(fb_preview);
    if (mx_dimension_current() == fb_dimension)
        mx_dimension_show(previous);
    return 0;
}
