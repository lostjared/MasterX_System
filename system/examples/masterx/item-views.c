using cstd;

enum { LIST_CHANGED = 1, TREE_CHANGED };

int main(void) {
    int previous = mx_dimension_current();
    int dimension = mx_dimension_create("Item Views");
    int window = mx_window_create_hidden(dimension, "ListBox and TreeView", 90, 90, 565, 344);
    mx_label_create(window, "Recent files", 16, 12);
    mx_label_create(window, "Project", 280, 12);
    int list = mx_listbox_create(window, 16, 38, 248, 240, LIST_CHANGED);
    int tree = mx_treeview_create(window, 280, 38, 260, 240, TREE_CHANGED);
    int status = mx_label_create(window, "Select a file or a project node", 16, 284);

    for (int i = 1; i <= 16; ++i) {
        char name[64];
        cstd_snprintf(name, sizeof(name), "Document %02d.c", i);
        mx_listbox_add(window, list, name);
    }

    int project = mx_treeview_add(window, tree, 0, "MasterX example");
    int source = mx_treeview_add(window, tree, project, "Source");
    mx_treeview_add(window, tree, source, "main.c");
    mx_treeview_add(window, tree, source, "controls.c");
    int assets = mx_treeview_add(window, tree, project, "Assets");
    mx_treeview_add(window, tree, assets, "background.png");
    mx_treeview_add(window, tree, project, "README.md");
    mx_treeview_set_expanded(window, tree, project, 1);
    mx_window_focus(window);

    while (mx_window_is_open(window)) {
        int origin;
        int action = mx_dimension_next_action(dimension, &origin);
        if (origin == window && (action == LIST_CHANGED || action == TREE_CHANGED)) {
            char text[64];
            int view = action == LIST_CHANGED ? list : tree;
            cstd_snprintf(text, sizeof(text), "%s selection: %d",
                          action == LIST_CHANGED ? "ListBox" : "TreeView",
                          mx_item_view_get_selected(window, view));
            mx_control_set_text(window, status, text);
        }
        mx_ui_wait(16);
    }

    if (mx_dimension_current() == dimension)
        mx_dimension_show(previous);
    return 0;
}
