/* An ls-C development workspace with one editor window per source file. */

using cstd;

enum {
    IDE_NEW = 1, IDE_OPEN, IDE_SAVE, IDE_SAVE_AS, IDE_CLOSE, IDE_EXIT,
    IDE_CUT, IDE_COPY, IDE_PASTE, IDE_SELECT_ALL,
    IDE_ZOOM_IN, IDE_ZOOM_OUT,
    IDE_FIND, IDE_FIND_NEXT, IDE_REPLACE, IDE_REPLACE_ALL,
    IDE_RUN, IDE_NEW_CONSOLE, IDE_NEW_WINDOW, IDE_TOGGLE_COMMENT, IDE_GOTO_LINE,
    IDE_SAVE_ALL, IDE_NEW_GRAPHICS, IDE_UNDO, IDE_REDO, IDE_CHECK_SYNTAX, IDE_DIAGNOSTICS,
    IDE_NEW_MXVK, IDE_LAUNCH_SETTINGS,
    IDE_MAX_DOCUMENTS = 24, IDE_PATH_BYTES = 4096
};

struct ide_document {
    int window;
    int view;
    int untitled_id;
    int displayed_modified;
    char untitled_name[32];
    char path[IDE_PATH_BYTES];
};

struct ide_document ide_documents[IDE_MAX_DOCUMENTS];
int ide_dimension;
int ide_launcher;
int ide_diagnostics_window;
int ide_diagnostics_log;
int ide_next_untitled;
char ide_launch_path[IDE_PATH_BYTES];
char ide_launch_args[IDE_PATH_BYTES];

const char *ide_console_source =
    "int main(void) {\n"
    "    printf(\"Hello from MasterX!\\n\");\n"
    "    return 0;\n"
    "}\n";

const char *ide_window_source =
    "int main(void) {\n"
    "    int previous = mx_dimension_current();\n"
    "    int workspace = mx_dimension_create(\"My App\");\n"
    "    int window = mx_window_create(workspace, \"My App\", 90, 90, 360, 150);\n"
    "    int label = mx_label_create(window, \"Hello from MasterX!\", 20, 16);\n"
    "    int button = mx_button_create(window, \"Click me\", 20, 50, 110, 34);\n"
    "    mx_dimension_show(workspace);\n"
    "\n"
    "    while (mx_window_is_open(window)) {\n"
    "        if (mx_button_clicked(window, button))\n"
    "            mx_control_set_text(window, label, \"Button clicked\");\n"
    "        mx_ui_wait(16);\n"
    "    }\n"
    "\n"
    "    if (mx_dimension_current() == workspace)\n"
    "        mx_dimension_show(previous);\n"
    "    return 0;\n"
    "}\n";

const char *ide_graphics_source =
    "using graphics;\n"
    "\n"
    "int main(void) {\n"
    "    if (!gfx_open(\"My Graphics App\", 480, 300))\n"
    "        return 1;\n"
    "\n"
    "    while (gfx_running()) {\n"
    "        while (gfx_poll() > 0) {\n"
    "        }\n"
    "        if (!gfx_running() || gfx_key_down(27))\n"
    "            break;\n"
    "        gfx_color(24, 30, 46, 255);\n"
    "        gfx_clear();\n"
    "        gfx_color(74, 154, 224, 255);\n"
    "        gfx_fill_rect(40, 50, 160, 90);\n"
    "        gfx_present();\n"
    "        gfx_delay(16);\n"
    "    }\n"
    "\n"
    "    gfx_close();\n"
    "    return 0;\n"
    "}\n";

const char *ide_mxvk_source =
    "using mxvk;\n"
    "\n"
    "int main(void) {\n"
    "    if (!mxvk_open(\"My MXVK App\", 640, 400))\n"
    "        return 1;\n"
    "\n"
    "    int result = 0;\n"
    "    int shade = 0;\n"
    "    int step = 1;\n"
    "    while (mxvk_running()) {\n"
    "        if (!mxvk_clear_color(24 + shade, 36, 72, 255) || mxvk_present() < 0) {\n"
    "            result = 2;\n"
    "            break;\n"
    "        }\n"
    "        shade += step;\n"
    "        if (shade == 80 || shade == 0)\n"
    "            step = -step;\n"
    "        mxvk_delay(16);\n"
    "    }\n"
    "\n"
    "    mxvk_close();\n"
    "    return result;\n"
    "}\n";

void ide_alert(const char *message) {
    mx_dialog_message("MasterX IDE", message, 0);
}

void ide_menus(int window, int document) {
    int file = mx_menu_add(window, "File");
    mx_menu_item_add(window, file, "New        Ctrl+N", IDE_NEW, 'n');
    int templates = mx_menu_submenu_add(window, file, "New from Template");
    mx_menu_item_add(window, templates, "Console Program", IDE_NEW_CONSOLE, 0);
    mx_menu_item_add(window, templates, "MasterX Window", IDE_NEW_WINDOW, 0);
    mx_menu_item_add(window, templates, "Graphics Window", IDE_NEW_GRAPHICS, 0);
    mx_menu_item_add(window, templates, "MXVK Program", IDE_NEW_MXVK, 0);
    mx_menu_item_add(window, file, "Open...    Ctrl+O", IDE_OPEN, 'o');
    if (document) {
        mx_menu_item_add(window, file, "Save       Ctrl+S", IDE_SAVE, 's');
        mx_menu_item_add(window, file, "Save As...", IDE_SAVE_AS, 0);
    }
    mx_menu_item_add(window, file, "Save All", IDE_SAVE_ALL, 0);
    if (document) {
        mx_menu_item_add(window, file, "Close      Ctrl+W", IDE_CLOSE, 'w');
    }
    mx_menu_item_add(window, file, "Exit IDE", IDE_EXIT, 0);

    if (document) {
        int edit = mx_menu_add(window, "Edit");
        mx_menu_item_add(window, edit, "Undo       Ctrl+Z", IDE_UNDO, 0);
        mx_menu_item_add(window, edit, "Redo       Ctrl+Y", IDE_REDO, 0);
        mx_menu_item_add(window, edit, "Cut        Ctrl+X", IDE_CUT, 'x');
        mx_menu_item_add(window, edit, "Copy       Ctrl+C", IDE_COPY, 'c');
        mx_menu_item_add(window, edit, "Paste      Ctrl+V", IDE_PASTE, 'v');
        mx_menu_item_add(window, edit, "Select All Ctrl+A", IDE_SELECT_ALL, 'a');
        mx_menu_item_add(window, edit, "Find...    Ctrl+F", IDE_FIND, 'f');
        mx_menu_item_add(window, edit, "Find Next  Ctrl+G", IDE_FIND_NEXT, 'g');
        mx_menu_item_add(window, edit, "Replace... Ctrl+H", IDE_REPLACE, 'h');
        mx_menu_item_add(window, edit, "Replace All...", IDE_REPLACE_ALL, 0);
        mx_menu_item_add(window, edit, "Toggle Line Comment Ctrl+/", IDE_TOGGLE_COMMENT, '/');

        int view = mx_menu_add(window, "View");
        mx_menu_item_add(window, view, "Go to Line... Ctrl+L", IDE_GOTO_LINE, 'l');
        mx_menu_item_add(window, view, "Zoom In    Ctrl++", IDE_ZOOM_IN, '+');
        mx_menu_item_add(window, view, "Zoom Out   Ctrl+-", IDE_ZOOM_OUT, '-');
        mx_menu_item_add(window, view, "Diagnostics", IDE_DIAGNOSTICS, 0);

        int run = mx_menu_add(window, "Run");
        mx_menu_item_add(window, run, "Run        Ctrl+R", IDE_RUN, 'r');
        mx_menu_item_add(window, run, "Launch Settings...", IDE_LAUNCH_SETTINGS, 0);
        mx_menu_item_add(window, run, "Check Syntax", IDE_CHECK_SYNTAX, 0);
    }
}

const char *ide_basename(const char *path) {
    const char *name = path;
    for (int i = 0; path[i]; ++i) {
        if (path[i] == '/' || path[i] == '\\')
            name = path + i + 1;
    }
    return name;
}

const char *ide_name(struct ide_document *document) {
    return document->path[0] ? ide_basename(document->path) : document->untitled_name;
}

void ide_title(struct ide_document *document) {
    int modified = mx_textview_modified(document->window, document->view);
    if (modified == document->displayed_modified)
        return;
    char title[IDE_PATH_BYTES + 24];
    cstd_snprintf(title, sizeof(title), "%s%s - MasterX IDE", modified ? "*" : "", ide_name(document));
    mx_window_set_title(document->window, title);
    document->displayed_modified = modified;
}

int ide_find_document(const char *path) {
    if (path[0]) {
        for (int i = 0; i < IDE_MAX_DOCUMENTS; ++i) {
            if (ide_documents[i].window && cstd_strcmp(ide_documents[i].path, path) == 0)
                return i;
        }
    }
    return -1;
}

int ide_open(const char *path, const char *starter) {
    int existing = ide_find_document(path);
    if (existing >= 0) {
        mx_window_focus(ide_documents[existing].window);
        return 1;
    }
    int slot = -1;
    for (int i = 0; i < IDE_MAX_DOCUMENTS; ++i) {
        if (!ide_documents[i].window) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        ide_alert("Close a document before opening another one.");
        return 0;
    }
    struct ide_document *document = &ide_documents[slot];
    if (cstd_strlen(path) >= sizeof(document->path)) {
        ide_alert("This example cannot store a path that long.");
        return 0;
    }
    cstd_snprintf(document->path, sizeof(document->path), "%s", path);
    document->displayed_modified = -1;
    document->untitled_id = path[0] ? 0 : ++ide_next_untitled;
    if (document->untitled_id)
        cstd_snprintf(document->untitled_name, sizeof(document->untitled_name),
                      "Untitled-%d.c", document->untitled_id);
    int offset = (slot % 7) * 27;
    document->window = mx_window_create_hidden(ide_dimension, ide_name(document),
                                               84 + offset, 60 + offset, 760, 470);
    mx_window_intercept_close(document->window, 1);
    document->view = mx_textview_create(document->window);
    mx_textview_set_dark_mode(document->window, document->view, 1);
    mx_textview_set_source_mode(document->window, document->view, 1);
    if (path[0] && !mx_textview_load(document->window, document->view, path)) {
        mx_window_close(document->window);
        document->window = 0;
        ide_alert("Could not open the file. Use a UTF-8 text file of at most 8 MiB.");
        return 0;
    }
    if (starter[0])
        mx_textview_set_text(document->window, document->view, starter);
    ide_title(document);
    ide_menus(document->window, 1);
    mx_window_focus(document->window);
    return 1;
}

int ide_save(struct ide_document *document, int save_as) {
    char chosen[IDE_PATH_BYTES];
    const char *destination = document->path;
    int choose = save_as || !document->path[0];
    if (choose) {
        const char *initial = document->path[0] ? document->path : document->untitled_name;
        if (!mx_dialog_file(1, initial, chosen, sizeof(chosen)))
            return 0;
        destination = chosen;
    }
    int owner = ide_find_document(destination);
    if (owner >= 0 && &ide_documents[owner] != document) {
        ide_alert("This file is open in another IDE window. Choose a different destination.");
        return 0;
    }
    if (!mx_textview_save(document->window, document->view, destination)) {
        ide_alert("The file could not be saved. Your edits are still in the document.");
        return 0;
    }
    if (choose && cstd_strcmp(document->path, chosen) != 0) {
        cstd_snprintf(document->path, sizeof(document->path), "%s", chosen);
        document->displayed_modified = -1;
    }
    ide_title(document);
    return 1;
}

int ide_save_all(void) {
    for (int i = 0; i < IDE_MAX_DOCUMENTS; ++i) {
        struct ide_document *document = &ide_documents[i];
        if (document->window && mx_textview_modified(document->window, document->view) &&
            !ide_save(document, 0))
            return 0;
    }
    return 1;
}

void ide_show_diagnostics(void) {
    if (ide_diagnostics_window && mx_window_focus(ide_diagnostics_window))
        return;
    ide_diagnostics_window = mx_window_create_bottom(ide_dimension, "IDE Diagnostics", 650, 144);
    ide_diagnostics_log = mx_textview_create_log(ide_diagnostics_window);
}

void ide_check_syntax(struct ide_document *document) {
    char diagnostic[1024];
    char entry[IDE_PATH_BYTES + 1026];
    int valid = mx_textview_check_syntax(document->window, document->view,
                                         diagnostic, sizeof(diagnostic));
    cstd_snprintf(entry, sizeof(entry), "%s: %s", ide_name(document),
                  valid ? "Syntax check passed." : diagnostic);
    ide_show_diagnostics();
    mx_textview_append_log(ide_diagnostics_window, ide_diagnostics_log, entry);
}

void ide_run(struct ide_document *document) {
    if ((!document->path[0] || mx_textview_modified(document->window, document->view)) &&
        !ide_save(document, 0))
        return;
    ide_show_diagnostics();
    const char *path = document->path;
    if (!mx_terminal_run_config(path, ide_launch_path, ide_launch_args,
                                     ide_diagnostics_window, ide_diagnostics_log))
        mx_textview_append_log(ide_diagnostics_window, ide_diagnostics_log,
                               "Could not find the source file. Save the document and try again.");
}

void ide_launch_settings(void) {
    int window = mx_window_create_bottom(ide_dimension, "Launch Settings", 560, 300);
    char path_value[IDE_PATH_BYTES], args_value[IDE_PATH_BYTES];
    cstd_snprintf(path_value, sizeof(path_value), "%s", ide_launch_path);
    cstd_snprintf(args_value, sizeof(args_value), "%s", ide_launch_args);
    int path_button = mx_button_create(window, "Working Directory", 16, 14, 150, 30);
    int args_button = mx_button_create(window, "Arguments", 176, 14, 110, 30);
    int label = mx_label_create(window, "Working directory (blank uses the script directory)", 16, 54);
    int input = mx_textview_create_at(window, 16, 80, 526, 64);
    mx_textview_set_chrome(window, input, 0, 0);
    mx_textview_set_text(window, input, path_value);
    int apply = mx_button_create(window, "Apply", 374, 174, 78, 30);
    int cancel = mx_button_create(window, "Cancel", 464, 174, 78, 30);
    int editing_args = 0;
    while (mx_window_is_open(window)) {
        int select_path = mx_button_clicked(window, path_button);
        int select_args = mx_button_clicked(window, args_button);
        if (select_path || select_args) {
            if (editing_args)
                mx_textview_get_text(window, input, args_value, sizeof(args_value));
            else
                mx_textview_get_text(window, input, path_value, sizeof(path_value));
            editing_args = select_args;
            mx_textview_set_text(window, input, editing_args ? args_value : path_value);
            mx_control_set_text(window, label, editing_args ?
                "Arguments passed to main (quote values containing spaces)" :
                "Working directory (blank uses the script directory)");
        }
        if (mx_button_clicked(window, apply)) {
            if (editing_args)
                mx_textview_get_text(window, input, args_value, sizeof(args_value));
            else
                mx_textview_get_text(window, input, path_value, sizeof(path_value));
            cstd_snprintf(ide_launch_path, sizeof(ide_launch_path), "%s", path_value);
            cstd_snprintf(ide_launch_args, sizeof(ide_launch_args), "%s", args_value);
            mx_window_close(window);
            break;
        }
        if (mx_button_clicked(window, cancel)) {
            mx_window_close(window);
            break;
        }
        mx_ui_wait(12);
    }
}
int ide_can_close(struct ide_document *document) {
    if (!mx_textview_modified(document->window, document->view))
        return 1;
    char question[IDE_PATH_BYTES + 48];
    cstd_snprintf(question, sizeof(question), "Save changes to %s?", ide_name(document));
    int choice = mx_dialog_message("MasterX IDE", question, 1);
    if (choice == 1)
        return ide_save(document, 0);
    return choice == 0;
}

int ide_exit(void) {
    for (int i = 0; i < IDE_MAX_DOCUMENTS; ++i) {
        if (ide_documents[i].window && !ide_can_close(&ide_documents[i]))
            return 0;
    }
    for (int i = 0; i < IDE_MAX_DOCUMENTS; ++i) {
        if (ide_documents[i].window)
            mx_window_close(ide_documents[i].window);
    }
    if (ide_diagnostics_window)
        mx_window_close(ide_diagnostics_window);
    mx_window_close(ide_launcher);
    return 1;
}

void ide_document_action(int window, int action) {
    for (int i = 0; i < IDE_MAX_DOCUMENTS; ++i) {
        struct ide_document *document = &ide_documents[i];
        if (document->window != window)
            continue;
        if (action == IDE_SAVE || action == IDE_SAVE_AS)
            ide_save(document, action == IDE_SAVE_AS);
        else if (action == IDE_CLOSE || action == MX_ACTION_CLOSE) {
            if (ide_can_close(document)) {
                mx_window_close(document->window);
                document->window = 0;
            }
        } else if (action >= IDE_CUT && action <= IDE_SELECT_ALL) {
            mx_textview_edit(window, document->view, action - IDE_CUT + MX_TEXT_CUT);
        } else if (action == IDE_ZOOM_IN || action == IDE_ZOOM_OUT) {
            mx_textview_adjust_font_size(window, document->view, action == IDE_ZOOM_IN ? 1 : -1);
        } else if (action >= IDE_FIND && action <= IDE_REPLACE_ALL) {
            mx_textview_search(window, document->view, action - IDE_FIND + MX_TEXT_FIND);
        } else if (action == IDE_TOGGLE_COMMENT) {
            mx_textview_edit(window, document->view, MX_TEXT_TOGGLE_COMMENT);
        } else if (action == IDE_UNDO || action == IDE_REDO) {
            mx_textview_edit(window, document->view, action == IDE_UNDO ? MX_TEXT_UNDO : MX_TEXT_REDO);
        } else if (action == IDE_GOTO_LINE) {
            mx_textview_search(window, document->view, MX_TEXT_GOTO_LINE);
        } else if (action == IDE_RUN) {
            ide_run(document);
        } else if (action == IDE_LAUNCH_SETTINGS) {
            ide_launch_settings();
        } else if (action == IDE_CHECK_SYNTAX) {
            ide_check_syntax(document);
        } else if (action == IDE_DIAGNOSTICS) {
            ide_show_diagnostics();
        }
        return;
    }
}

int main(int argc, char **argv) {
    int previous = mx_dimension_current();
    ide_dimension = mx_dimension_create("IDE");
    ide_launcher = mx_window_create(ide_dimension, "MasterX IDE", 45, 48, 485, 120);
    mx_window_intercept_close(ide_launcher, 1);
    mx_label_create(ide_launcher, "Use File to open source or start from a template.", 14, 15);
    mx_label_create(ide_launcher, "Use Run > Run in a source window to launch it in mXTerm.", 14, 42);
    ide_menus(ide_launcher, 0);
    /* The dimension becomes visible when the first prepared editor receives focus. */
    int opened = 0;
    if (argc == 1)
        opened = ide_open("", "");
    else
        for (int i = 1; i < argc; ++i)
            if (ide_open(argv[i], ""))
                opened = 1;
    if (!opened)
        mx_window_focus(ide_launcher);

    int next_title = 0;
    for (;;) {
        int window;
        int action = mx_dimension_next_action(ide_dimension, &window);
        if (action == IDE_NEW)
            ide_open("", "");
        else if (action == IDE_NEW_CONSOLE)
            ide_open("", ide_console_source);
        else if (action == IDE_NEW_WINDOW)
            ide_open("", ide_window_source);
        else if (action == IDE_NEW_GRAPHICS)
            ide_open("", ide_graphics_source);
        else if (action == IDE_NEW_MXVK)
            ide_open("", ide_mxvk_source);
        else if (action == IDE_OPEN) {
            char path[IDE_PATH_BYTES];
            if (mx_dialog_file(0, "", path, sizeof(path)))
                ide_open(path, "");
        } else if (action == IDE_EXIT || (action == MX_ACTION_CLOSE && window == ide_launcher)) {
            if (ide_exit())
                break;
        } else if (action == IDE_SAVE_ALL) {
            ide_save_all();
        } else if (action != 0) {
            ide_document_action(window, action);
        } else {
            mx_ui_wait(12);
        }
        /* Each TextView query crosses to the desktop thread. Check one per pass. */
        for (int i = 0; i < IDE_MAX_DOCUMENTS; ++i) {
            int slot = next_title;
            next_title = (next_title + 1) % IDE_MAX_DOCUMENTS;
            if (ide_documents[slot].window) {
                ide_title(&ide_documents[slot]);
                break;
            }
        }
    }

    if (mx_dimension_current() == ide_dimension)
        mx_dimension_show(previous);
    return 0;
}
