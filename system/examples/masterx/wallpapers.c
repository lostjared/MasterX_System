using cstd;

enum { CONFIG_BYTES = 65536, PATH_BYTES = 4096, MAX_WALLPAPERS = 128 };

struct wallpaper {
    char path[PATH_BYTES];
};

struct wallpaper wallpapers[MAX_WALLPAPERS];
char original[CONFIG_BYTES];
char updated[CONFIG_BYTES];
char backgrounds[CONFIG_BYTES];
int count, config_length, value_start, value_end, insert_at;

int space(char ch) {
    return ch == ' ' || ch == '\t' || ch == '\r';
}

int skip_space(int start, int end) {
    while (start < end && space(original[start]))
        ++start;
    return start;
}

int trim_end(int start, int end) {
    while (end > start && space(original[end - 1]))
        --end;
    return end;
}

int matches(int first, int last, const char *text) {
    return last - first == cstd_strlen(text) &&
           cstd_strncmp(original + first, text, last - first) == 0;
}

int load_wallpapers(void) {
    config_length = mx_config_read(original, sizeof(original));
    if (config_length < 0)
        return 0;
    int start = 0;
    if (config_length >= 3 && (unsigned char)original[0] == 239 &&
        (unsigned char)original[1] == 187 && (unsigned char)original[2] == 191)
        start = 3;
    int desktop = 0;
    insert_at = -1;
    value_start = -1;
    while (start < config_length) {
        int end = start;
        while (end < config_length && original[end] != '\n')
            ++end;
        int first = skip_space(start, end);
        int last = trim_end(first, end);
        start = end < config_length ? end + 1 : end;
        if (first == last || original[first] == '#' || original[first] == ';')
            continue;
        if (original[first] == '[') {
            desktop = last - first >= 2 && original[last - 1] == ']' &&
                      matches(skip_space(first + 1, last - 1),
                              trim_end(first + 1, last - 1), "desktop");
            if (desktop)
                insert_at = start;
        } else if (desktop) {
            int equal = first;
            while (equal < last && original[equal] != '=')
                ++equal;
            if (equal < last && matches(first, trim_end(first, equal), "backgrounds")) {
                value_start = skip_space(equal + 1, last);
                value_end = last;
            }
        }
    }
    if (insert_at < 0)
        return 0;

    for (int first = value_start; first >= 0 && first < value_end;) {
        int end = first;
        while (end < value_end && original[end] != ',')
            ++end;
        first = skip_space(first, end);
        int length = trim_end(first, end) - first;
        if (length > 0) {
            if (count == MAX_WALLPAPERS || length >= PATH_BYTES)
                return 0;
            for (int i = 0; i < length; ++i)
                wallpapers[count].path[i] = original[first + i];
            wallpapers[count].path[length] = 0;
            ++count;
        }
        first = end + 1;
    }
    return 1;
}

int append_config(int offset, const char *text) {
    int length = cstd_strlen(text);
    if (offset < 0 || length >= CONFIG_BYTES - offset)
        return -1;
    for (int i = 0; i < length; ++i)
        updated[offset + i] = text[i];
    return offset + length;
}

int save_wallpapers(void) {
    if (count == 0) {
        mx_dialog_message("Wallpapers", "Keep at least one wallpaper in the list.", 0);
        return 0;
    }
    for (int i = 0; i < count; ++i) {
        if (!mx_wallpaper_is_valid(wallpapers[i].path)) {
            char message[PATH_BYTES + 128];
            cstd_snprintf(message, sizeof(message),
                          "Wallpaper %d could not be loaded as a .png file:\n%s",
                          i + 1, wallpapers[i].path);
            mx_dialog_message("Wallpapers", message, 0);
            return 0;
        }
    }

    int adding_key = value_start < 0;
    int start = adding_key ? insert_at : value_start;
    int end = adding_key ? insert_at : value_end;
    for (int i = 0; i < start; ++i)
        updated[i] = original[i];
    int offset = start;
    const char *newline = "\n";
    int first_break = 0;
    while (first_break < config_length && original[first_break] != '\n')
        ++first_break;
    if (first_break > 0 && original[first_break - 1] == '\r')
        newline = "\r\n";
    if (adding_key) {
        if (original[start - 1] != '\n')
            offset = append_config(offset, newline);
        offset = append_config(offset, "backgrounds=");
    }
    int new_start = offset;
    for (int i = 0; i < count; ++i) {
        if (i > 0)
            offset = append_config(offset, ",");
        offset = append_config(offset, wallpapers[i].path);
    }
    int new_end = offset;
    if (adding_key)
        offset = append_config(offset, newline);
    int length = append_config(offset, original + end);
    if (length < 0) {
        mx_dialog_message("Wallpapers", "The updated mx.cfg would exceed 64 KiB.", 0);
        return 0;
    }
    updated[length] = 0;
    for (int i = new_start; i < new_end; ++i)
        backgrounds[i - new_start] = updated[i];
    backgrounds[new_end - new_start] = 0;
    int result = mx_wallpapers_save(original, updated, backgrounds);
    if (result != 1) {
        mx_dialog_message("Wallpapers", result == -1 ?
                          "mx.cfg changed on disk. Reopen Wallpapers before saving." : result == -2 ?
                          "Could not load the new wallpaper textures. Check the images and try again." :
                          "Could not save mx.cfg. Check that the file is writable.", 0);
        return 0;
    }
    for (int i = 0; i <= length; ++i)
        original[i] = updated[i];
    config_length = length;
    value_start = new_start;
    value_end = new_end;
    return 1;
}

void refresh_list(int window, int list, int selected) {
    mx_item_view_clear(window, list);
    for (int i = 0; i < count; ++i)
        mx_listbox_add(window, list, wallpapers[i].path);
    mx_item_view_select(window, list, selected);
}

int add_wallpaper(int window, int list) {
    if (count == MAX_WALLPAPERS) {
        mx_dialog_message("Wallpapers", "The list already contains 128 wallpapers.", 0);
        return 0;
    }
    char path[PATH_BYTES];
    if (!mx_dialog_file(0, "../../assets/images", path, sizeof(path)) ||
        !mx_window_is_open(window))
        return 0;
    if (!mx_wallpaper_is_valid(path)) {
        mx_dialog_message("Wallpapers", "Choose a readable .png image with no comma in its path.", 0);
        return 0;
    }
    for (int i = 0; i < count; ++i) {
        if (cstd_strcmp(wallpapers[i].path, path) == 0) {
            mx_item_view_select(window, list, i + 1);
            return 0;
        }
    }
    cstd_snprintf(wallpapers[count].path, PATH_BYTES, "%s", path);
    ++count;
    mx_item_view_select(window, list, mx_listbox_add(window, list, path));
    return 1;
}

int main(void) {
    if (!load_wallpapers()) {
        mx_dialog_message("Wallpapers",
                          "Could not load the wallpaper list. Check that mx.cfg has a [desktop] section and is smaller than 64 KiB.",
                          0);
        return 1;
    }
    int previous = mx_dimension_current();
    int dimension = mx_dimension_create("Wallpapers");
    mx_dimension_show(dimension);
    int window = mx_window_create_hidden(dimension, "Wallpapers", 72, 70, 660, 442);
    mx_window_set_opacity(window, 140);
    mx_window_set_min_size(window, 498, 288);
    mx_label_create(window, "Choose the PNG images MasterX uses as wallpapers.", 16, 12);
    int list = mx_listbox_create(window, 16, 42, 620, 278, 0);
    int add = mx_button_create(window, "Add PNG...", 16, 334, 110, 32);
    int remove = mx_button_create(window, "Remove", 138, 334, 110, 32);
    int save = mx_button_create(window, "Save", 260, 334, 100, 32);
    int status = mx_label_create(window, "Save to apply the wallpaper list now.", 16, 375);
    mx_label_set_color(window, status, 255, 255, 255);
    mx_control_set_anchors(window, list,
                           MX_ANCHOR_LEFT | MX_ANCHOR_RIGHT | MX_ANCHOR_TOP | MX_ANCHOR_BOTTOM);
    mx_control_set_anchors(window, add, MX_ANCHOR_LEFT | MX_ANCHOR_BOTTOM);
    mx_control_set_anchors(window, remove, MX_ANCHOR_LEFT | MX_ANCHOR_BOTTOM);
    mx_control_set_anchors(window, save, MX_ANCHOR_LEFT | MX_ANCHOR_BOTTOM);
    mx_control_set_anchors(window, status, MX_ANCHOR_LEFT | MX_ANCHOR_BOTTOM);
    refresh_list(window, list, 0);
    mx_window_focus(window);

    while (mx_window_is_open(window)) {
        if (mx_button_clicked(window, add) && add_wallpaper(window, list))
            mx_control_set_text(window, status, "Wallpaper added. Click Save to keep it.");
        if (mx_button_clicked(window, remove)) {
            int selected = mx_item_view_get_selected(window, list);
            if (selected > 0) {
                for (int i = selected; i < count; ++i)
                    cstd_snprintf(wallpapers[i - 1].path, PATH_BYTES, "%s", wallpapers[i].path);
                --count;
                refresh_list(window, list, selected <= count ? selected : count);
                mx_control_set_text(window, status, "Wallpaper removed. Click Save to keep the list.");
            } else {
                mx_control_set_text(window, status, "Select a wallpaper to remove.");
            }
        }
        if (mx_button_clicked(window, save) && save_wallpapers())
            mx_control_set_text(window, status, "Wallpapers saved and refreshed.");
        mx_ui_wait(16);
    }
    if (mx_dimension_current() == dimension)
        mx_dimension_show(previous);
    return 0;
}
