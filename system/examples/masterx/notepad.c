/* A multi-document text editor built from MasterX windows, menus and TextViews. */

using cstd;

enum {
    NOTE_NEW = 1, NOTE_OPEN, NOTE_SAVE, NOTE_SAVE_AS, NOTE_CLOSE, NOTE_EXIT,
    NOTE_CUT, NOTE_COPY, NOTE_PASTE, NOTE_SELECT_ALL,
    NOTE_ZOOM_IN, NOTE_ZOOM_OUT,
    NOTE_FIND, NOTE_FIND_NEXT, NOTE_REPLACE, NOTE_REPLACE_ALL,
    NOTE_UNDO, NOTE_REDO,
    NOTE_MAX_DOCUMENTS = 24, NOTE_PATH_BYTES = 4096
};

struct note_document {
    int window;
    int view;
    char path[NOTE_PATH_BYTES];
};

struct note_document note_documents[NOTE_MAX_DOCUMENTS];
int note_dimension;
int note_launcher;

void note_alert(const char *message) {
    mx_dialog_message("MasterX Notepad", message, 0);
}

void note_menus(int window, int document) {
    int file = mx_menu_add(window, "File");
    mx_menu_item_add(window, file, "New        Ctrl+N", NOTE_NEW, 'n');
    mx_menu_item_add(window, file, "Open...    Ctrl+O", NOTE_OPEN, 'o');
    if (document) {
        mx_menu_item_add(window, file, "Save       Ctrl+S", NOTE_SAVE, 's');
        mx_menu_item_add(window, file, "Save As...", NOTE_SAVE_AS, 0);
        mx_menu_item_add(window, file, "Close      Ctrl+W", NOTE_CLOSE, 'w');
    }
    mx_menu_item_add(window, file, "Exit Editor", NOTE_EXIT, 0);

    if (document) {
        int edit = mx_menu_add(window, "Edit");
        mx_menu_item_add(window, edit, "Undo       Ctrl+Z", NOTE_UNDO, 0);
        mx_menu_item_add(window, edit, "Redo       Ctrl+Y", NOTE_REDO, 0);
        mx_menu_item_add(window, edit, "Cut        Ctrl+X", NOTE_CUT, 'x');
        mx_menu_item_add(window, edit, "Copy       Ctrl+C", NOTE_COPY, 'c');
        mx_menu_item_add(window, edit, "Paste      Ctrl+V", NOTE_PASTE, 'v');
        mx_menu_item_add(window, edit, "Select All Ctrl+A", NOTE_SELECT_ALL, 'a');
        mx_menu_item_add(window, edit, "Find...    Ctrl+F", NOTE_FIND, 'f');
        mx_menu_item_add(window, edit, "Find Next  Ctrl+G", NOTE_FIND_NEXT, 'g');
        mx_menu_item_add(window, edit, "Replace... Ctrl+H", NOTE_REPLACE, 'h');
        mx_menu_item_add(window, edit, "Replace All...", NOTE_REPLACE_ALL, 0);

        int view = mx_menu_add(window, "View");
        mx_menu_item_add(window, view, "Zoom In    Ctrl++", NOTE_ZOOM_IN, '+');
        mx_menu_item_add(window, view, "Zoom Out   Ctrl+-", NOTE_ZOOM_OUT, '-');
    }
    mx_window_intercept_close(window, 1);
}

const char *note_basename(const char *path) {
    const char *name = path;
    for (int i = 0; path[i]; ++i) {
        if (path[i] == '/' || path[i] == '\\')
            name = path + i + 1;
    }
    return name;
}

void note_title(struct note_document *document) {
    char title[NOTE_PATH_BYTES + 24];
    const char *name = document->path[0] ? note_basename(document->path) : "Untitled";
    cstd_snprintf(title, sizeof(title), "%s - MasterX Notepad", name);
    mx_window_set_title(document->window, title);
}

int note_open(const char *path) {
    int slot = -1;
    for (int i = 0; i < NOTE_MAX_DOCUMENTS; ++i) {
        if (note_documents[i].window && path[0] && cstd_strcmp(note_documents[i].path, path) == 0) {
            mx_window_focus(note_documents[i].window);
            return 1;
        }
        if (!note_documents[i].window && slot < 0)
            slot = i;
    }
    if (slot < 0) {
        note_alert("Close a document before opening another one.");
        return 0;
    }
    struct note_document *document = &note_documents[slot];
    if (cstd_strlen(path) >= sizeof(document->path)) {
        note_alert("This example cannot store a path that long.");
        return 0;
    }
    cstd_snprintf(document->path, sizeof(document->path), "%s", path);
    int offset = (slot % 7) * 27;
    document->window = mx_window_create_hidden(note_dimension, "Untitled - MasterX Notepad",
                                               84 + offset, 60 + offset, 650, 411);
    document->view = mx_textview_create(document->window);
    if (path[0] && !mx_textview_load(document->window, document->view, path)) {
        mx_window_close(document->window);
        document->window = 0;
        note_alert("Could not open the file. Use a UTF-8 text file of at most 8 MiB.");
        return 0;
    }
    note_title(document);
    note_menus(document->window, 1);
    mx_window_focus(document->window);
    return 1;
}

int note_save(struct note_document *document, int save_as) {
    char chosen[NOTE_PATH_BYTES];
    const char *destination = document->path;
    int choose = save_as || !document->path[0];
    if (choose) {
        if (!mx_dialog_file(1, document->path, chosen, sizeof(chosen)))
            return 0;
        destination = chosen;
    }
    if (!mx_textview_save(document->window, document->view, destination)) {
        note_alert("The file could not be saved. Your edits are still in the document.");
        return 0;
    }
    if (choose)
        cstd_snprintf(document->path, sizeof(document->path), "%s", chosen);
    note_title(document);
    return 1;
}

int note_can_close(struct note_document *document) {
    if (!mx_textview_modified(document->window, document->view))
        return 1;
    char question[NOTE_PATH_BYTES + 48];
    const char *name = document->path[0] ? note_basename(document->path) : "Untitled";
    cstd_snprintf(question, sizeof(question), "Save changes to %s?", name);
    int choice = mx_dialog_message("MasterX Notepad", question, 1);
    if (choice == 1)
        return note_save(document, 0);
    return choice == 0;
}

int note_exit(void) {
    for (int i = 0; i < NOTE_MAX_DOCUMENTS; ++i) {
        if (note_documents[i].window && !note_can_close(&note_documents[i]))
            return 0;
    }
    for (int i = 0; i < NOTE_MAX_DOCUMENTS; ++i) {
        if (note_documents[i].window)
            mx_window_close(note_documents[i].window);
    }
    mx_window_close(note_launcher);
    return 1;
}

void note_document_action(int window, int action) {
    for (int i = 0; i < NOTE_MAX_DOCUMENTS; ++i) {
        struct note_document *document = &note_documents[i];
        if (document->window != window)
            continue;
        if (action == NOTE_SAVE || action == NOTE_SAVE_AS)
            note_save(document, action == NOTE_SAVE_AS);
        else if (action == NOTE_CLOSE || action == MX_ACTION_CLOSE) {
            if (note_can_close(document)) {
                mx_window_close(document->window);
                document->window = 0;
            }
        } else if (action >= NOTE_CUT && action <= NOTE_SELECT_ALL) {
            mx_textview_edit(window, document->view, action - NOTE_CUT + MX_TEXT_CUT);
        } else if (action == NOTE_UNDO || action == NOTE_REDO) {
            mx_textview_edit(window, document->view, action == NOTE_UNDO ? MX_TEXT_UNDO : MX_TEXT_REDO);
        } else if (action == NOTE_ZOOM_IN || action == NOTE_ZOOM_OUT) {
            mx_textview_adjust_font_size(window, document->view, action == NOTE_ZOOM_IN ? 1 : -1);
        } else if (action >= NOTE_FIND && action <= NOTE_REPLACE_ALL) {
            mx_textview_search(window, document->view, action - NOTE_FIND + MX_TEXT_FIND);
        }
        return;
    }
}

int main(int argc, char **argv) {
    int previous = mx_dimension_current();
    note_dimension = mx_dimension_create("Notepad");
    mx_dimension_show(note_dimension);
    note_launcher = mx_window_create_hidden(note_dimension, "MasterX Notepad", 45, 48, 420, 120);
    mx_label_create(note_launcher, "Use File > New or Open to start a document.", 14, 15);
    note_menus(note_launcher, 0);
    mx_window_focus(note_launcher);
    if (argc == 1)
        note_open("");
    else
        for (int i = 1; i < argc; ++i)
            note_open(argv[i]);

    for (;;) {
        int window;
        int action = mx_dimension_next_action(note_dimension, &window);
        if (action == NOTE_NEW)
            note_open("");
        else if (action == NOTE_OPEN) {
            char path[NOTE_PATH_BYTES];
            if (mx_dialog_file(0, "", path, sizeof(path)))
                note_open(path);
        } else if (action == NOTE_EXIT || (action == MX_ACTION_CLOSE && window == note_launcher)) {
            if (note_exit())
                break;
        } else if (action != 0) {
            note_document_action(window, action);
        } else {
            mx_ui_wait(12);
        }
    }

    if (mx_dimension_current() == note_dimension)
        mx_dimension_show(previous);
    return 0;
}
