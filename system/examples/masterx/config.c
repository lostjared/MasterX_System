using cstd;

enum { EDIT_SETTING = 1, FILE_CAPACITY = 65536, MAX_NODES = 1024 };

struct setting {
    int key_start, key_end;
    int value_start, value_end;
};

char original[FILE_CAPACITY];
char updated[FILE_CAPACITY];
char value[FILE_CAPACITY];
struct setting settings[MAX_NODES];
int file_length, last_node;

int config_space(char c) {
    return c == ' ' || c == '\t' || c == '\r';
}

int skip_space(int start, int end) {
    while (start < end && config_space(original[start]))
        ++start;
    return start;
}

int trim_end(int start, int end) {
    while (end > start && config_space(original[end - 1]))
        --end;
    return end;
}

void copy_slice(char *destination, int capacity, int start, int end) {
    int length = end - start;
    if (length >= capacity)
        length = capacity - 1;
    for (int i = 0; i < length; ++i)
        destination[i] = original[start + i];
    destination[length] = 0;
}

void setting_label(int node, char *label, int capacity) {
    struct setting *entry = &settings[node];
    char key[180];
    char preview[320];
    copy_slice(key, sizeof(key), entry->key_start, entry->key_end);
    copy_slice(preview, sizeof(preview), entry->value_start, entry->value_end);
    cstd_snprintf(label, capacity, "%s = %s", key, preview);
}

int populate_tree(int window, int tree) {
    int section = 0;
    int offset = 0;
    if (file_length >= 3 && (unsigned char)original[0] == 239 &&
        (unsigned char)original[1] == 187 && (unsigned char)original[2] == 191)
        offset = 3;
    while (offset < file_length) {
        int end = offset;
        while (end < file_length && original[end] != '\n')
            ++end;
        int first = skip_space(offset, end);
        int last = trim_end(first, end);
        offset = end + 1;
        if (first == last || original[first] == '#' || original[first] == ';')
            continue;
        if (last - first >= 2 && original[first] == '[' && original[last - 1] == ']') {
            char name[320];
            int name_start = skip_space(first + 1, last - 1);
            int name_end = trim_end(name_start, last - 1);
            section = 0;
            if (name_start != name_end) {
                if (last_node + 1 >= MAX_NODES)
                    return 0;
                copy_slice(name, sizeof(name), name_start, name_end);
                section = mx_treeview_add(window, tree, 0, name);
                last_node = section;
                mx_treeview_set_expanded(window, tree, section, 1);
            }
        } else if (section) {
            int equal = first;
            while (equal < last && original[equal] != '=')
                ++equal;
            if (equal == last)
                continue;
            if (last_node + 1 >= MAX_NODES)
                return 0;
            int node = last_node + 1;
            settings[node].key_start = first;
            settings[node].key_end = trim_end(first, equal);
            settings[node].value_start = skip_space(equal + 1, last);
            settings[node].value_end = last;
            char label[512];
            setting_label(node, label, sizeof(label));
            last_node = mx_treeview_add(window, tree, section, label);
        }
    }
    return 1;
}

int save_setting(int node, int window, int view) {
    int length = mx_textview_get_text(window, view, value, sizeof(value));
    if (length < 0)
        return 0;
    if (cstd_strcspn(value, "\r\n") != length) {
        mx_dialog_message("Config", "Enter the new value on a single line.", 0);
        return 0;
    }
    struct setting *entry = &settings[node];
    int delta = length - (entry->value_end - entry->value_start);
    int new_length = file_length + delta;
    if (new_length >= FILE_CAPACITY) {
        mx_dialog_message("Config", "The updated configuration is too large.", 0);
        return 0;
    }
    for (int i = 0; i < entry->value_start; ++i)
        updated[i] = original[i];
    for (int i = 0; i < length; ++i)
        updated[entry->value_start + i] = value[i];
    for (int i = entry->value_end; i <= file_length; ++i)
        updated[i + delta] = original[i];

    int result = mx_config_replace(original, updated);
    if (result != 1) {
        if (result == -1)
            mx_dialog_message("Config", "mx.cfg changed on disk. Reopen Config before saving.", 0);
        else
            mx_dialog_message("Config", "Could not save mx.cfg. Check that the file is writable.", 0);
        return 0;
    }

    for (int i = 0; i <= new_length; ++i)
        original[i] = updated[i];
    file_length = new_length;
    settings[node].value_end += delta;
    for (int i = node + 1; i <= last_node; ++i) {
        if (settings[i].key_start == settings[i].key_end)
            continue;
        settings[i].key_start += delta;
        settings[i].key_end += delta;
        settings[i].value_start += delta;
        settings[i].value_end += delta;
    }
    return 1;
}

int main(void) {
    file_length = mx_config_read(original, sizeof(original));
    if (file_length < 0) {
        mx_dialog_message("Config", "Could not read mx.cfg as UTF-8. Config supports files smaller than 64 KiB.", 0);
        return 1;
    }

    int previous = mx_dimension_current();
    int dimension = mx_dimension_create("Config");
    mx_dimension_show(dimension);
    int window = mx_window_create_hidden(dimension, "Config", 72, 70, 634, 518);
    mx_window_set_opacity(window, 140);
    mx_window_set_min_size(window, 420, 315);
    int tree = mx_treeview_create(window, 16, 38, 594, 264, 0);
    mx_treeview_set_activate_action(window, tree, EDIT_SETTING);
    mx_label_create(window, "Double-click a setting to edit its value.", 16, 10);
    int heading = mx_label_create(window, "Value", 16, 317);
    int view = mx_textview_create_at(window, 16, 342, 594, 74);
    int save = mx_button_create(window, "Save", 16, 435, 99, 32);
    int status = mx_label_create(window, "Choose a setting to edit.", 130, 443);
    mx_label_set_color(window, status, 255, 255, 255);
    mx_textview_set_chrome(window, view, 0, 0);
    mx_control_set_anchors(window, tree,
                           MX_ANCHOR_LEFT | MX_ANCHOR_RIGHT | MX_ANCHOR_TOP | MX_ANCHOR_BOTTOM);
    mx_control_set_anchors(window, heading, MX_ANCHOR_BOTTOM);
    mx_control_set_anchors(window, view, MX_ANCHOR_LEFT | MX_ANCHOR_RIGHT | MX_ANCHOR_BOTTOM);
    mx_control_set_anchors(window, save, MX_ANCHOR_BOTTOM);
    mx_control_set_anchors(window, status, MX_ANCHOR_BOTTOM);
    if (!populate_tree(window, tree)) {
        mx_window_close(window);
        mx_dimension_show(previous);
        mx_dialog_message("Config", "mx.cfg contains too many sections and settings.", 0);
        return 1;
    }
    mx_window_focus(window);

    int editing = 0;
    while (mx_window_is_open(window)) {
        int origin;
        int action = mx_dimension_next_action(dimension, &origin);
        if (action == EDIT_SETTING && origin == window) {
            int node = mx_treeview_get_activated(window, tree);
            if (node > 0 && node <= last_node && settings[node].key_end > settings[node].key_start) {
                editing = node;
                struct setting *entry = &settings[node];
                char key[180];
                char title[200];
                copy_slice(key, sizeof(key), entry->key_start, entry->key_end);
                cstd_snprintf(title, sizeof(title), "Value for %s", key);
                copy_slice(value, sizeof(value), entry->value_start, entry->value_end);
                mx_textview_set_text(window, view, value);
                mx_textview_edit(window, view, MX_TEXT_SELECT_ALL);
                mx_textview_focus(window, view);
                mx_control_set_text(window, heading, title);
                mx_control_set_text(window, status, "Edit the value, then click Save.");
            }
        }
        if (mx_button_clicked(window, save)) {
            if (!editing) {
                mx_control_set_text(window, status, "Double-click a setting before saving.");
            } else if (save_setting(editing, window, view)) {
                char label[512];
                setting_label(editing, label, sizeof(label));
                mx_item_view_set_text(window, tree, editing, label);
                mx_control_set_text(window, status, "Saved to mx.cfg. Restart MasterX to apply the change.");
            }
        }
        mx_ui_wait(16);
    }

    if (mx_dimension_current() == dimension)
        mx_dimension_show(previous);
    return 0;
}
