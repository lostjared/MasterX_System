# MasterX ls-C desktop API

The Windows and Linux builds of MasterX with ls-C enabled expose these functions in the mXTerm REPL and
in ls-C scripts launched through `run()`. The functions are built into
MasterX and are available at the start of every REPL session and script.
They create objects inside the MasterX desktop, where they use the standard
title bars, window focus, clipping, minimize and maximize controls, and taskbar.

For MXVM Pascal binary I/O and text formatting, see the [MXVM IO module](https://github.com/lostjared/MasterX_System/blob/main/compiler/MXVM/mainpage.md).

For ls-C programs compiled with `lsc2mxvm`, see the [MXVM ls-C standard library](compiler/MXVM/README.md#ls-c-standard-library)
and [score-file example](compiler/MXVM/src/cfrontend/scores.c). Use `using cstd;`
to access file I/O, formatted input and output, regex, directory and time functions.

For the separate MXCMD shell, see [C standard library commands](cmd/README.md#c-standard-library-commands)
and [Perl-compatible regular expressions](cmd/README.md#perl-compatible-regular-expressions).

## Getting started

Run these commands in mXTerm. Use your install directory on Windows. On
Linux, use the build directory or the installed MasterX data directory, such
as `/usr/local/share/applications/MasterX`, and enter `sh cd <directory>`.

```text
sh cd /d C:\acmx\masterx
run("examples/masterx/hello-window.c");
```

The following complete ls-C program creates a window in the active dimension
and adds a label. Save it as a `.c` file and pass its path to `run()`.

```c
int main(void) {
    int dimension = mx_dimension_current();
    int window = mx_window_create(dimension, "Hello", 100, 100, 360, 140);
    mx_label_create(window, "Drawn inside MasterX", 16, 16);
    return 0;
}
```

You can also call individual API functions at the REPL prompt. The standalone
`ls-c` interpreter does not provide the MasterX desktop. Run desktop
scripts from mXTerm.

## Handles, coordinates, and lifetime

- Dimensions, windows, and controls have positive integer handles. A control
  handle is local to the window that created it. Retain both handles to
  operate on a control.
- Window coordinates are relative to the MasterX desktop. A window's width
  and height include its title bar. The minimum is 160 × 80 pixels.
- Control coordinates are relative to the client area below the title bar.
  Canvas drawing coordinates start at the canvas's top-left corner. In all
  three coordinate systems, x increases to the right and y increases down.
  Positions and line endpoints accept integers from -32768 through 32767.
- MasterX clips controls to the window's client area. Resizing a window
  changes the visible area. Each canvas retains its own pixel dimensions.
- A window stays in its dimension when the creating script returns.
  Closing the window, either from the title bar or through the API,
  destroys its controls and invalidates its handle. Dimensions are kept
  for the lifetime of MasterX.
- Functions that return status values report a missing window as 0 where
  documented below. Invalid dimensions, invalid control handles on an
  existing window, and invalid sizes raise an ls-C error. Window and button
  widths and heights are limited to 32767 pixels, and canvas dimensions are
  limited to 4096 pixels per axis.

## Dimensions and windows

```c
int mx_dimension_current(void);
int mx_dimension_create(const char *name);
int mx_dimension_show(int dimension);

int mx_window_create(int dimension, const char *title,
                     int x, int y, int width, int height);
int mx_window_create_bottom(int dimension, const char *title, int width, int height);
int mx_window_is_open(int window);
int mx_window_close(int window);
int mx_window_focus(int window);
int mx_window_set_maximized(int window, int maximized);
int mx_window_set_title(int window, const char *title);
int mx_window_set_min_size(int window, int width, int height);
int mx_window_set_opacity(int window, int opacity);
int mx_label_set_color(int window, int label, int red, int green, int blue);
```

| Function | Behavior and return value |
| --- | --- |
| `mx_dimension_current` | Returns the active dimension's handle. Save it before switching if your script should restore the user's previous workspace. |
| `mx_dimension_create` | Creates a dimension and returns its handle. Supply a nonempty name, optionally followed by a background and a shader. |
| `mx_dimension_show` | Switches to the requested dimension and adds or brings it forward in the MasterX taskbar. On first entry, the previous workspace fades out while the script continues setup. Returns 1. |
| `mx_window_create` | Creates a visible, resizable window in the specified dimension and returns its handle. Supply a nonempty title. The dimension becomes visible when selected. |
| `mx_window_create_hidden` | Takes the same arguments as `mx_window_create` and returns a window handle. Add menus and controls, then call `mx_window_focus` to show the finished window. |
| `mx_window_create_bottom` | Creates a movable, resizable window centered just above the taskbar. The initial size shrinks to fit the workspace, down to the normal minimum window size. |
| `mx_window_is_open` | Returns 1 for an existing window, including a minimized one, and 0 for a closed or missing window. |
| `mx_window_close` | Closes the window and returns 1. Returns 0 if it was already closed or the handle does not exist. |
| `mx_window_set_maximized` | Fills the workspace with a resizable window when passed 1, or restores its previous size and position when passed 0. Works before `mx_window_focus` to open a hidden window maximized. Returns 0 if the window is missing, fixed-size, or minimized. |

A Dashboard launcher runs the script independently of mXTerm and releases
its dimensions when the script exits. For a script running in mXTerm,
Ctrl+C in the terminal or in a dimension created by that script stops the
evaluation and closes the dimensions it created during that run.
Closing the active script dimension transitions back to the workspace that was
active when the script created its first dimension. If that workspace is
gone, the transition returns to the Dashboard.
| `mx_window_focus` | Switches to the window's dimension and brings the window forward, restoring it if it was minimized. Returns 0 if the window is gone. |
| `mx_window_set_title` | Changes the title bar and the name in the desktop menu bar. Returns 0 if the window is gone. |
| `mx_window_set_min_size` | Sets the minimum size when dragging a window edge. Dimensions include the title bar and must be at least 160 × 80. Returns 0 if the window is gone. |
| `mx_window_set_opacity` | Sets the window client background opacity from 0 (transparent) to 255 (opaque). The title bar remains opaque. Returns 0 for a missing window or an out of range value. |
| `mx_label_set_color` | Sets a label's text color using RGB values from 0 to 255. Returns 0 if the window or label is missing or a color component is out of range. |

`mx_dimension_create(name, background, shader)` accepts one to three
arguments. The background is a PNG path. Use `"default"`, an empty string,
or omit the background to use the configured desktop wallpaper. The shader
can be a GLSL fragment shader path, `"default"` to display the image alone,
or `"random"` to choose a bundled shader from `system_shaders` at creation.
An omitted or empty shader also displays the image alone. Random selection
tries shaders in shuffled order and uses the image alone if none can load
and compile. Paths can be absolute or relative to the active ls-C working
directory. An invalid explicit path or shader raises an ls-C error.

When launched from a Dashboard icon, the launcher's section in `assets/mx.cfg`
can override these arguments with `wallpaper` and `shader`. These configuration
keys use assets-relative wallpaper paths and filenames inside `system_shaders`;
`default` selects a random wallpaper from `[desktop] backgrounds` or a random
bundled shader, respectively. The overrides apply to every dimension created by
that launch. Missing keys retain the API behavior described above, including
its existing meaning of the script argument `"default"`. Terminal runs continue
to use the script arguments.

From the MasterX build or install directory, these calls use bundled assets.

```c
int plain = mx_dimension_create("Plain", "assets/images/cat.png");
int custom = mx_dimension_create("Custom", "assets/images/cat.png",
                                 "assets/system_shaders/chrome_spiderweb.glsl");
int random_effect = mx_dimension_create("Random", "default", "random");
mx_dimension_show(random_effect);
```

To restore a workspace when your program ends, check that the program's
dimension is still active before switching. If the user has already moved
to another dimension, leave that selection in place.

## Labels and buttons

```c
int mx_label_create(int window, const char *text, int x, int y);
int mx_button_create(int window, const char *text,
                     int x, int y, int width, int height);
int mx_hyperlink_create(int window, const char *text, const char *url, int x, int y);
int mx_control_set_text(int window, int control, const char *text);
int mx_control_set_anchors(int window, int control, int anchors);
int mx_button_clicked(int window, int button);
```

| Function | Behavior and return value |
| --- | --- |
| `mx_label_create` | Adds a label using MasterX's system font. Returns the label handle. |
| `mx_button_create` | Adds a button at the requested position and size. Returns the button handle. Width and height must be positive. |
| `mx_hyperlink_create` | Adds a blue hyperlink at the requested position. Hovering underlines it and shows a hand cursor; clicking opens the URL in the system browser. Returns the control handle. |
| `mx_control_set_text` | Updates the text of a label, button, or checkbox and returns 1. Returns 0 if the window was closed. |
| `mx_control_set_anchors` | Anchors a label, button, ListBox, TreeView, or positioned TextView to window edges. Returns 1, or 0 if the window was closed. |
| `mx_button_clicked` | Consumes one queued click and returns 1. Returns 0 if the window is gone or the button has no pending clicks. |

Combine `MX_ANCHOR_LEFT`, `MX_ANCHOR_TOP`, `MX_ANCHOR_RIGHT`, and
`MX_ANCHOR_BOTTOM` with `|`. Two opposing edges stretch the control along
that axis. A right or bottom anchor on its own moves the control with that
edge. With zero anchors, the control stays at its left and top offsets.
Anchoring uses the current window size and control position as its reference.
Labels can move with an edge and retain their natural text size.

Poll click events from the script and use `mx_ui_wait` between polls. A
window may close while your script is waiting. The status from the update
call lets you handle that case.

```c
while (mx_window_is_open(window)) {
    if (mx_button_clicked(window, button))
        mx_control_set_text(window, label, "Clicked");
    mx_ui_wait(20);
}
```

## Checkboxes, sliders, and progress bars

```c
int mx_checkbox_create(int window, const char *text, int x, int y,
                       int width, int height, int checked, int action);
int mx_slider_create(int window, int x, int y, int width, int height,
                     int minimum, int maximum, int value, int action);
int mx_progress_create(int window, int x, int y, int width, int height,
                       int minimum, int maximum, int value);
int mx_control_get_value(int window, int control);
int mx_control_set_value(int window, int control, int value);
```

- A checkbox toggles between `0` and `1` when clicked. Pass a nonzero
  `checked` value to start checked. Its minimum size is 10 × 10 pixels.
- A horizontal slider accepts clicks and drags. Its minimum size is
  13 × 8 pixels. A progress bar displays a value and accepts no input.
  Its minimum size is 3 × 3 pixels.
- Slider and progress ranges are inclusive. `minimum` must be less than
  `maximum`. Initial values and values set by scripts clamp to the range.
  Setting a checkbox value clamps it to `0` or `1`.
- Pass a positive `action` to queue it through `mx_dimension_next_action`
  when a user changes a checkbox or slider. Use `0` to skip notifications.
  Script calls to `mx_control_set_value` update the control without queuing
  an action. An action identifies the control using the code you supplied.
- `mx_control_get_value` returns the current value, or `0` for a closed
  window. `mx_control_set_value` returns `1` on success, or `0` for a closed
  window. Both raise an error for a control without a numeric value.

Run `run("examples/masterx/basic-controls.c");` in mXTerm to try all three.

## ListBox and TreeView

```c
int mx_listbox_create(int window, int x, int y, int width, int height, int action);
int mx_listbox_add(int window, int list, const char *text);
int mx_treeview_create(int window, int x, int y, int width, int height, int action);
int mx_treeview_add(int window, int tree, int parent, const char *text);
int mx_treeview_set_expanded(int window, int tree, int node, int expanded);
int mx_treeview_is_expanded(int window, int tree, int node);
int mx_treeview_set_activate_action(int window, int tree, int action);
int mx_treeview_get_activated(int window, int tree);
int mx_item_view_get_selected(int window, int view);
int mx_item_view_select(int window, int view, int item);
int mx_item_view_set_text(int window, int view, int item, const char *text);
int mx_item_view_clear(int window, int view);
```

- Creation returns a control handle. The minimum size is 32 × 26 pixels.
  Both controls support a single selection, mouse-wheel scrolling, and a
  scrollbar. Click a control to use Up, Down, Home, End, and Page Up/Down.
  In a tree, click the branch indicator or use Left and Right to collapse,
  expand, or move between a parent and its children.
- Adding an item returns a positive handle local to that control. Pass
  `0` as `parent` for a root node, or an existing node handle for a child.
  Items stay in insertion order. Tree branches start collapsed.
- `get_selected` returns the selected item handle or `0` if there is no
  selection or the window has closed. Pass `0` to `select` to clear the
  selection. Selecting a tree node expands its ancestors and scrolls it
  into view. Collapsing a branch selects the parent if it hides the current
  selection. `clear` removes all items and invalidates their handles.
- A positive `action` is queued through `mx_dimension_next_action` when
  user input changes the selection. Pass `0` to skip notifications.
  Programmatic selection and expansion changes are silent. Setters and
  `clear` return `1` on success. Setting item text returns `0` if the window
  has closed. Invalid handles on an existing window raise an ls-C error.
- Set a positive activation action to receive a separate event on leaf-node
  double-click or Enter. Read the last activated node with
  `mx_treeview_get_activated`. Use `0` to disable activation events.

Open both controls with `run("examples/masterx/item-views.c");` in mXTerm.

The **Wallpapers** launcher uses a ListBox to edit `[desktop] backgrounds` in
`mx.cfg`. Add PNG images with the file picker, or select an entry to remove it.
Save checks every file, requires at least one wallpaper, and immediately
refreshes backgrounds drawn from the list.

`int mx_wallpaper_is_valid(const char *path);` returns 1 when a path can be
stored in the wallpaper list and its PNG can be decoded, or 0 on failure.
Pass an absolute path or a path relative to MasterX's assets directory.

`int mx_wallpapers_save(const char *original, const char *updated, const char *backgrounds);`
saves an updated configuration containing the supplied `[desktop] backgrounds`
value and applies that list to the running desktop. It returns 1 on success,
0 on a configuration I/O error, -1 if the config snapshot is stale, or -2 if
the wallpaper textures could not be prepared.

## TextView

A TextView fills a window's client area and resizes with it. It provides
multiline editing, a caret and line/column status, mouse and Shift selection,
scrolling, and system clipboard operations. Create one TextView per
window. Keyboard input follows the focused MasterX window.

```c
int mx_textview_create(int window);
int mx_textview_create_at(int window, int x, int y, int width, int height);
int mx_textview_focus(int window, int view);
int mx_textview_create_log(int window);
int mx_textview_create_log_at(int window, int x, int y, int width, int height);
int mx_textview_append_log(int window, int view, const char *text);
int mx_log_read(int kind, long long offset, char *buffer, int capacity);
int mx_textview_load(int window, int view, const char *path);
int mx_textview_save(int window, int view, const char *path);
int mx_textview_set_text(int window, int view, const char *text);
int mx_textview_get_text(int window, int view, char *text, int capacity);
int mx_textview_check_syntax(int window, int view, char *message, int capacity);
int mx_textview_modified(int window, int view);
int mx_textview_edit(int window, int view, int action);
int mx_textview_adjust_font_size(int window, int view, int delta);
int mx_textview_search(int window, int view, int action);
int mx_textview_set_source_mode(int window, int view, int enabled);
int mx_textview_set_chrome(int window, int view, int line_numbers, int status_bar);
int mx_textview_set_dark_mode(int window, int view, int enabled);
```

| Function | Behavior |
| --- | --- |
| `mx_textview_create` | Creates an empty TextView and returns its control handle. |
| `mx_textview_create_at` | Creates a TextView in a client-area rectangle, leaving room for other controls. The minimum size is 32 × 48 pixels. |
| `mx_textview_focus` | Gives the TextView keyboard input within its window. Returns `1`, or `0` if the window has closed. |
| `mx_textview_create_log` | Creates a read-only TextView for scrollable messages and returns its control handle. The user can select and copy text. |
| `mx_textview_create_log_at` | Creates the same read-only log view within a client-area rectangle, leaving room for buttons above it. The rectangle resizes when given anchors. |
| `mx_textview_append_log` | Adds an entry to a log TextView and scrolls to the newest line. Returns 1 when appended or 0 for empty text, a closed window, or a regular TextView. The log retains its latest 500 lines. |
| `mx_log_read` | Reads complete new lines from this MasterX process's error stream (`kind=0`) or system output stream (`kind=1`). Start at offset 0; add the returned byte count to the offset after each read. Returns 0 when no complete line is available, or -1 for invalid input or an offset older than the retained 4 MiB. Capacity must be 2 to 65536 bytes. |
| `mx_textview_load` | Replaces the buffer with the contents of a UTF-8 file. Returns 1 on success or 0 on a read or format error. A successful load starts a clean buffer with empty history. |
| `mx_textview_save` | Writes the buffer to the supplied path. Returns 1 on success or 0 on failure. It clears the modified flag only after the file has been replaced. |
| `mx_textview_set_text` | Replaces the buffer with a supplied string, clears its history, moves the caret to the beginning, and marks the text as modified. Returns 1. |
| `mx_textview_get_text` | Copies the buffer as NUL-terminated UTF-8 with LF line endings. Returns the byte count excluding the terminator, or -1 for a closed window. Supply the output array size as `capacity`. An undersized buffer raises an error. |
| `mx_textview_check_syntax` | Parses the current ls-C buffer without saving or running it. Returns 1 with an empty message on success, or 0 with the first parser diagnostic. When the parser supplies a location, the caret moves to it if the buffer still matches the checked source. Supply the output array size as `capacity`. Long messages are truncated to fit. |
| `mx_textview_modified` | Returns 1 when the buffer is on a different revision from the last successful load or save. Returns 0 for a clean buffer or a closed window. |
| `mx_textview_edit` | Applies `MX_TEXT_CUT`, `MX_TEXT_COPY`, `MX_TEXT_PASTE`, `MX_TEXT_SELECT_ALL`, `MX_TEXT_TOGGLE_COMMENT`, `MX_TEXT_UNDO`, or `MX_TEXT_REDO`. The comment action adds or removes `//` on the selected lines or the caret's line. Returns 1. |
| `mx_textview_adjust_font_size` | Changes the TextView font size by `delta` points, within 8 to 48 points. Returns 1 when the size changes or 0 otherwise. |
| `mx_textview_search` | Starts `MX_TEXT_FIND`, `MX_TEXT_REPLACE`, `MX_TEXT_REPLACE_ALL`, or `MX_TEXT_GOTO_LINE` in the TextView status bar, or repeats the last search with `MX_TEXT_FIND_NEXT`. Returns 1. |
| `mx_textview_set_source_mode` | When enabled, uses ls-C syntax highlighting even before a file has a name, and indents new lines on Enter. Pass 0 to use filename-based highlighting and regular line breaks. Returns 1. |
| `mx_textview_set_chrome` | Shows or hides the line numbers and bottom status bar independently. Pass 0 to hide either element. Document TextViews show both by default, and search prompts remain visible when active. Returns 1, or 0 if the window was closed. |
| `mx_textview_set_dark_mode` | Pass 1 to use the dark palette for the editor background, text, syntax highlighting, and controls. Pass 0 for the default light palette. Returns 1, or 0 if the window was closed. |

Searches match case and wrap from the end of the document to the beginning.
Enter the search text and press Enter. In Replace and Replace All, enter
the replacement and press Enter again. An empty replacement deletes the
matching text. Press Escape to cancel.
Go to Line accepts a line number starting at 1.

Ctrl+Z undoes an edit and Ctrl+Y redoes it. Each TextView keeps its own
history. Paste, Replace All, and Toggle Line Comment each undo in one step.
A new edit clears redo history. Returning to the saved revision clears the
modified flag. History retains at most 256 edits or 32 MiB per view.

Syntax checks report parser diagnostics only. They recognize leading
`using` directives and parse the source without loading modules or validating
module declarations. This example displays the first diagnostic for an
existing TextView.

```c
char diagnostic[1024];
if (!mx_textview_check_syntax(window, view, diagnostic, sizeof(diagnostic)))
    mx_dialog_message("Syntax check", diagnostic, 0);
```

Relative file paths are resolved against the mXTerm tab's working
directory. The file operations support plain UTF-8 files up to 8 MiB.
TextView preserves an existing UTF-8 BOM, the trailing newline when present,
and the first line ending style for CRLF and LF files. New documents save
with CRLF. Saving writes a temporary file beside the destination and
replaces the destination only after a successful write and flush.

## Running a script in mXTerm

```c
int mx_terminal_run(const char *path);
int mx_terminal_run_report(const char *path, int window, int log);
int mx_terminal_run_report_args(const char *path, const char *arguments,
                                int window, int log);
```

`mx_terminal_run` queues a saved ls-C script in a new mXTerm tab after the
transition to the Terminal finishes. With cube rotation enabled, this switch
turns to the right. Relative paths use the caller's working
directory. The new tab starts in the source file's directory and handles
the script's output, input, and diagnostics. The call returns 1 when
queued or 0 if the path does not identify a file.

`mx_terminal_run_report` queues the same run and reports its result to a
log TextView in an open window. A completed program adds a line such as
`Script main.c exited with code: 0`. Errors and cancellations are also
logged. Output from the program appears in mXTerm.
The log window must stay open to receive a pending result.
`mx_terminal_run_report_args` works the same way and splits its argument
string on spaces, with single or double quotes grouping values that contain
spaces. Those values are passed to the script's `main` after the script path.

```c
int output = mx_window_create_bottom(dimension, "Diagnostics", 650, 144);
int log = mx_textview_create_log(output);
mx_terminal_run_report("main.c", output, log);
mx_terminal_run_report_args("main.c", "--mode fast", output, log);
```

Declare native modules with `using name;` at the top of an ls-C source file,
before its declarations or statements. For example, `using graphics;` loads
the installed graphics library and its `graphics.ls-h` declarations. Each
directive applies to that script run. Modules already imported in the mXTerm
tab can still be used by `run()`. The same source directives work from the IDE,
mXTerm, and MasterX desktop launchers.

## Menus and document actions

Each window can define its own top-level menus. MasterX displays the menus
of the focused window at the top of the dimension. Menu items send integer
actions to the script so document state stays under ls-C control.

```c
int mx_menu_add(int window, const char *label);
int mx_menu_submenu_add(int window, int parent, const char *label);
int mx_menu_item_add(int window, int menu, const char *label,
                     int action, int shortcut);
int mx_window_intercept_close(int window, int enabled);
int mx_dimension_next_action(int dimension, int *window);
```

- `mx_menu_add` returns a menu handle scoped to the window. Pass that handle
  to `mx_menu_item_add` with a positive action ID chosen by your script.
  The item call returns its menu item handle. Pass a lowercase letter such
  as `'s'` or one of `'+'`, `'-'`, and `'/'` for a Ctrl shortcut. Pass 0 for a menu-only action.
  `'+'` also accepts Ctrl+= and Ctrl+keypad plus. `'-'` accepts Ctrl+keypad minus.
- `mx_menu_submenu_add` creates a submenu under a top-level menu or another
  submenu. Pass the returned handle to `mx_menu_item_add` or to another
  `mx_menu_submenu_add` call. Hover over or click the submenu label to open it.
- `mx_window_intercept_close(window, 1)` turns the title-bar close button
  and the built-in window menu's Quit entry into `MX_ACTION_CLOSE`
  notifications. The script can save, discard, or cancel before it calls
  `mx_window_close`. Closing through the API is immediate.
- `mx_dimension_next_action` consumes one pending action and writes the
  originating window handle to the supplied pointer. Both results are 0
  when no action is pending. Actions are queued per window in click order.

```c
int file = mx_menu_add(window, "File");
mx_menu_item_add(window, file, "Save", 1, 's');
int export_menu = mx_menu_submenu_add(window, file, "Export");
mx_menu_item_add(window, export_menu, "Plain Text", 2, 0);
int origin;
int action = mx_dimension_next_action(dimension, &origin);
if (action == 1 && origin == window)
    mx_textview_save(window, view, "notes.txt");
```

## File and message dialogs

```c
int mx_dialog_file(int save, const char *initial, char *path, int capacity);
int mx_dialog_message(const char *title, const char *message, int confirm);
```

`mx_dialog_file` opens the system Open dialog when `save` is 0, or a Save As
dialog when it is 1. Set `initial` to an empty string to start in the tab's
working directory, or pass a starting directory or suggested save path.
On selection it returns 1 and writes the full UTF-8 path to `path`. On cancel
it returns 0 and writes an empty string. Supply the output array's size as
`capacity`. The Save As dialog confirms replacement of existing files.

`mx_dialog_message` opens inside the current MasterX dimension and waits for
an answer while the desktop stays responsive. With `confirm` set to 0, OK returns
1. With `confirm` set to 1, Yes returns 1 and No returns 0. Cancel, Escape, or
closing the dialog returns -1. The message box is modal within its dimension.

## Canvases

Use a canvas for custom graphics, for example a board, status display, or
animated preview. The canvas retains the last submitted frame between
calls. Build the next frame in an ls-C array and submit it in one call.

```c
int mx_canvas_create(int window, int x, int y, int width, int height);
int mx_canvas_present(int window, int canvas,
                      const struct mx_draw_command *commands, int count);
```

`mx_canvas_create` adds a canvas to the window and returns a control handle.
`mx_canvas_present` replaces its frame and returns 1, or returns 0 if the
window is closed. It processes at most 1024 commands per frame. Each frame
starts with a transparent background. To erase the canvas, pass a count of
0. To make an opaque background, begin with a filled rectangle the size
of the canvas and use alpha 255.

The following structure and drawing constants are predefined. Use them
directly in your program.

```c
struct mx_draw_command {
    int kind;
    int x, y, w, h;
    int red, green, blue, alpha;
    char text[96];
};
```

| Kind | Geometry | Content |
| --- | --- | --- |
| `MX_DRAW_FILL_RECT` | `x, y` is the top-left corner. `w, h` is the positive size. | Fills the rectangle. |
| `MX_DRAW_RECT` | Same as the filled rectangle. | Draws a one-pixel outline. |
| `MX_DRAW_LINE` | `x, y` is the first endpoint. `w, h` is the second endpoint. | Draws a line between the two points. |
| `MX_DRAW_TEXT` | `x, y` is the top-left corner. | Draws a NUL-terminated UTF-8 string in `text`, up to 95 bytes plus the terminator. |

Color channels accept 0–255. Commands are drawn in array order, with later
commands appearing on top. Rectangle sizes accept 1–32767 pixels. The
canvas clips drawing to its own dimensions.

```c
struct mx_draw_command frame[2] = {
    {MX_DRAW_FILL_RECT, 0, 0, 320, 120, 16, 24, 42, 255, ""},
    {MX_DRAW_TEXT, 16, 16, 0, 0, 240, 245, 255, 255, "Canvas ready"}
};
int canvas = mx_canvas_create(window, 1, 1, 320, 120);
mx_canvas_present(window, canvas, frame, 2);
```

## ShaderView

ShaderView draws a PNG through a GLSL program in a rectangle inside a MasterX
window. It redraws with the window, so an animated shader runs without a script
redraw loop.

```c
int mx_shaderview_create(int window, int x, int y, int width, int height,
                         const char *image, const char *fragment_shader,
                         const char *vertex_shader);
int mx_shaderview_set_uniform(int window, int view, const char *name, float x, ...);
int mx_shaderview_take_wheel(int window, int view);
```

`mx_shaderview_create` returns a control handle. The position and size describe
the client-area rectangle, and the view is clipped to the client area. Use
`mx_control_set_anchors` to make the rectangle stretch when the window resizes.
Asset paths can be absolute or relative to the active ls-C working directory.
Use a GLSL fragment source file and pass `""` as `vertex_shader` to use the
built-in vertex shader. Read, compile, and link failures appear as script errors.

The built-in vertex shader supplies `vUV`, from `(0, 0)` at the image's upper left
to `(1, 1)` at its lower right. A custom vertex shader receives `aPos` in
view-local pixels and `aUV` in normalized image coordinates. Declare matching
varyings in both stages. For a pass-through vertex shader, assign `aUV` to `vUV`
and use `vec4(aPos.x * uProj.x - 1.0, aPos.y * uProj.y * uProj.w + uProj.z, 0.0, 1.0)`
as `gl_Position`.

| Built-in uniform | Type | Value |
| --- | --- | --- |
| `uTex` | `sampler2D` | Image on texture unit 0. |
| `uProj` | `vec4` | Projection from view-local pixels to clip space. |
| `uResolution` | `vec2` | Current view width and height in pixels. |
| `uTime` | `float` | Elapsed seconds since the view was created, updated on every draw. |

`mx_shaderview_set_uniform` takes one to four numeric components for a `float`,
`vec2`, `vec3`, or `vec4` uniform. Values persist across frames and resizes.
The call returns 1 on success and 0 for an unknown, inactive, or built-in
uniform, a type or component-count mismatch, or a closed window.

```c
mx_shaderview_set_uniform(window, view, "uStrength", 0.65f);
mx_shaderview_set_uniform(window, view, "uTint", 0.30f, 0.78f, 1.0f);
```

`mx_shaderview_take_wheel` enables wheel input for that view and consumes its
accumulated vertical wheel steps. It returns positive steps for scroll up,
negative steps for scroll down, or 0 when no whole step is pending or the window
has closed. Scroll events count only over the view in the focused window.

```c
int mx_shaderview_next_pointer(int window, int view, int *x, int *y);
int mx_shaderview_save_png(int window, int view, const char *filename, int width, int height);
```

`mx_shaderview_next_pointer` enables pointer input and returns the oldest queued
event, or 0 when the queue is empty. The event is `MX_SHADER_LEFT`,
`MX_SHADER_RIGHT`, or `MX_SHADER_DRAG` for a left-button drag. Coordinates are
normalized from 0 to 10000 across the view and may go outside that range while
dragging. The Y coordinate increases downwards.

`mx_shaderview_save_png` draws the current shader settings to an offscreen
image and writes an RGBA PNG without window borders or controls. Supply a width
and height from 1 to 4096. Relative filenames use the script's working directory.
Returns 1 on success or 0 if rendering or saving fails.

## Keyboard input and timing

```c
int mx_window_next_key(int window);
unsigned long long mx_ui_ticks(void);
void mx_ui_wait(int milliseconds);
```

- `mx_window_next_key` consumes the next key event for the focused script
  window. A positive value is a key press. Its negative counterpart is a
  release. A return value of 0 means there is no event, including when the
  window is closed. The API skips OS-generated repeat events.
- `MX_KEY_RESET` (-1) tells the script to clear its held-key state. This can
  happen when focus is lost or keyboard events overflow the queue. Treat
  it separately from key releases.
- Printable letters use lowercase character codes such as `'a'` and
  `'d'`. The available named keys are `MX_KEY_LEFT`, `MX_KEY_RIGHT`,
  `MX_KEY_UP`, `MX_KEY_DOWN`, and `MX_KEY_ESCAPE`. Use `' '` for Space.
- `mx_ui_ticks` returns a monotonic count of milliseconds since SDL
  initialization. Measure elapsed time with differences between readings.
- `mx_ui_wait` pauses the current script for the requested nonnegative
  number of milliseconds. MasterX continues drawing and accepting input
  during the wait. Use the clock to schedule movement and redraw only
  when the game or UI changes.

```c
int key;
while ((key = mx_window_next_key(window)) != 0) {
    if (key == MX_KEY_ESCAPE)
        mx_window_close(window);
    if (key == MX_KEY_LEFT)
        left_held = 1;
    if (key == -MX_KEY_LEFT || key == MX_KEY_RESET)
        left_held = 0;
}
```

## Configuration file

```c
int mx_config_read(char *buffer, int capacity);
int mx_config_replace(const char *original, const char *updated);
```

`mx_config_read` copies the UTF-8 contents of the active `mx.cfg`, preserving
its line endings and any UTF-8 BOM. It returns the byte count or `-1` if the
file cannot be read or does not fit. Pass the buffer size including its NUL
terminator. `mx_config_replace` saves updated text and returns `1`. It returns
`-1` if the file differs from `original`, or `0` on a read or write failure.
Saved settings take effect the next time MasterX starts.

## Installed examples

These programs are in `examples/masterx` under the Windows install directory
or the Linux MasterX data directory. This reference is installed in the same
directory that contains `examples`.

| Program | What it demonstrates |
| --- | --- |
| `hello-window.c` | Creates a window and label in the current dimension, then leaves the window open when the script returns. |
| `masterx-desktop.c` | Creates a dimension with a click counter, updates a label in response to a button, and returns to the previous dimension when closed. |
| `basic-controls.c` | Links a slider to a progress bar and uses a checkbox to turn the link on or off. |
| `item-views.c` | Shows a scrollable ListBox and a hierarchical TreeView with selection notifications. |
| `file-browser.c` | Browses folders, searches filenames recursively with PCRE2 expressions, and previews UTF-8 text files in MasterX. |
| `config.c` | Opens the active `mx.cfg` as a resizable tree. Double-click a setting, edit its value below the tree, and click Save. Open Config from the Dashboard or Launch menu. |
| `columns.c` | Ports the MXParser Columns example to a MasterX canvas and keyboard events. The board, scoring, chains, and timing come from the original ls-C example. |
| `notepad.c` | Creates a Notepad dimension with one window per document. It uses TextView, focused-window menus, file dialogs, and save prompts. |
| `ide.c` | Creates a multi-document ls-C workspace and runs the active source file in mXTerm. |
| `graphics-window.c` | Imports `graphics` from inside the script and draws a window with the module. |
| `shader-view.c` | Draws a PNG with custom vertex and fragment shaders. A slider sets the effect strength while `uTime` drives the animation. |
| `fractal-viewer.c` | Generates the Mandelbrot set in a ShaderView fragment shader. Sliders control the X and Y center, zoom, the iteration limit, and the color palette. |
| `fractal-studio.c` | Ports Fractal Studio to ls-C with four fractal types, six palettes, presets, mouse navigation, animation, and PNG export. |

From the directory containing `assets` and `examples`, run
`run("examples/masterx/shader-view.c");` in mXTerm to open the ShaderView example.

Open **Fractal Viewer** from the Dashboard or Launch menu, or run
`run("examples/masterx/fractal-viewer.c");` from the same directory. Use
**Center X** and **Center Y** or the arrow keys to pan. Scroll up or down over
the fractal to zoom in or out. The Zoom slider tracks wheel zoom, which keeps the
current center and gives both position sliders a finer range as you zoom in. **Reset view**
restores the initial framing and colors. The viewport stretches with the window.

Start Columns from the install directory with
`run("examples/masterx/columns.c");`. Click the game window if another
window has focus. Use Left/Right or A/D to move, Down or S for a soft drop,
Up/W/X to cycle the gems, Z to reverse the cycle, and Space for a hard
drop. P pauses, R restarts, and Escape closes the game.

Open **File Browser** from the Dashboard or Launch menu, or run
`run("examples/masterx/file-browser.c");` in mXTerm. Double-click a folder
or select it and press Enter to open it. Use **Up** to see its parent, or
enter an absolute directory path and click **Go**. Enter a PCRE2 expression
such as `(?i)\.txt$` and click **Search subtree** to match filenames anywhere
under the displayed folder. Open results from the same list. **Browse /
Refresh** returns to the folder listing. Opening a UTF-8 text file shows a
preview. This example uses the directory functions in the updated MXParser
`cstd` module. The list and path or regex field stretch as you resize or
maximize the window.

Start Notepad with `run("examples/masterx/notepad.c");`. Pass one or more
paths to open multiple documents immediately, for example
`run("examples/masterx/notepad.c", "notes.txt", "todo.txt");`.
Use Ctrl+N for a new document, Ctrl+O to open, Ctrl+S to save, and Ctrl+W to
close the focused document. Choose **File > Exit Editor** to close Notepad
and return to the dimension you started from. The example keeps up to
24 documents open at once.

Start the IDE from **Launch > MasterX IDE** or with
`run("examples/masterx/ide.c");`. Choose **Run > Run** or press Ctrl+R to
run the focused source file. **Run > Launch Settings** lets you choose a
working directory (blank uses the script directory) and arguments passed to `main`.
When the saved source declares `using graphics;` or `using mxvk;`, the IDE
launches it with the bundled standalone ls-C interpreter. Other scripts, such
as console programs and MasterX window apps, run in the embedded interpreter.
Run saves modified files and prompts for a
filename for new files. Select **IDE** on the taskbar to return to your
open source files. **Run > Check Syntax** parses the focused buffer, moves the
caret to the first reported location, and appends the result to **IDE Diagnostics**.
The same window shows exit codes from **Run > Run**. Drag its title bar to
move it or its edges to resize it. Scroll to review older entries or choose
**View > Diagnostics** to bring the log forward.

Choose **File > New from Template**, then **Console Program** for a runnable
`main` that prints to mXTerm, **MasterX Window** for a window with a button,
**Graphics Window** for an example using the graphics module, or **MXVK Program**
for a Vulkan window with an animated clear color. The MXVK template requires
the installed `mxvk` module and a Vulkan-capable runtime. New files
have syntax highlighting and automatic indentation. Untitled documents
receive sequential names. An asterisk in a document title indicates unsaved
edits. **File > Save All** saves modified documents in slot order and stops
on the first canceled or failed save. The IDE compares paths as written
when reopening an existing document or checking for a Save As conflict.
Use **Edit > Toggle Line Comment** (Ctrl+/) on the current line or selection,
and **View > Go to Line** (Ctrl+L) to jump to a line number.

Both editors provide **Edit > Undo** (Ctrl+Z), **Redo** (Ctrl+Y),
**Find** (Ctrl+F), **Find Next** (Ctrl+G),
**Replace** (Ctrl+H), and **Replace All**.

### SDL3 gamepads in MXVM Pascal

After `sdl_init()`, call `sdl_bind_gamepad(button, scancode)` once for each
action. Use SDL3 gamepad button numbers and **scancodes**. The first binding
also maps the left stick and D-pad to the arrow keys. A scancode of zero
disables a binding. Drain `sdl_poll_event()` every frame before checking
`sdl_is_key_pressed()`. The module reports key down and up events for
mapped buttons, including repeats for Left, Right and Down.

```pascal
{ South fires with Space. Start selects with Enter. }
sdl_bind_gamepad(0, 44);
sdl_bind_gamepad(6, 40);
```

See [Space Shooter](compiler/MXVM/src/frontend/pas/spaceshooter/space.pas)
for a complete example and the [browser build guide](compiler/MXVM/modules/mxvk_gl/README.md)
for touch controls.

### MXVK calls in MXVM Pascal

The [Space Rox example](compiler/MXVM/src/frontend/pas/Asteroids/README.md)
uses the MXVM `mxvk` module for its game loop and sprite rendering.
For a 3D example, see [PongView.pas](https://github.com/lostjared/MasterX_System/blob/main/compiler/MXVM/examples/pascal/Pong/PongView.pas)
and the [Pong build guide](compiler/MXVM/examples/pascal/Pong/README.md).
The WebGL build uses [mxvk_gl](compiler/MXVM/modules/mxvk_gl/README.md)
to provide MXVK calls in the browser.

| Call | Behavior |
| --- | --- |
| `mxvk_delay(milliseconds)` | Waits for the given number of milliseconds. |
| `mxvk_gamepad_axis(axis)` | Returns the signed SDL axis value for the open gamepad, or zero when unavailable. |
| `mxvk_readback(enabled)` | Pass 1 to retain rendered frames for capture, or 0 to stop. |
| `mxvk_snapshot(path)` | Saves the last presented frame to a PNG. Enable readback before presenting. Returns 0 on failure. |
| `mxvk_sprite3d_load(path, vertex_shader, fragment_shader)` | Loads a PNG as a camera-facing 3D sprite and returns its handle. Empty shader paths select the default billboard shaders. |
| `mxvk_sprite3d_draw(sprite, x, y, z, width, height, radians, red, green, blue, alpha)` | Draws the sprite centered at the given world coordinates using the current camera. Size is in world units and tint channels range from 0 to 255. |
| `mxvk_sprite3d_depth(sprite, test, write)` | Sets depth testing and depth writes independently. Pass 0 to disable either setting. |
| `mxvk_sprite3d_destroy(sprite)` | Releases a 3D sprite handle. |
| `mxvk_text_height(text)` | Returns the text height in pixels using the current font. |

### Circuit Stack and MXVK texture layers

Open **Circuit Stack** from the Dashboard or Launch menu. Use A/D to orbit
sideways, W/S to orbit vertically, Q/E to roll, Page Up/Page Down to zoom,
and V to reset the view.

Create a sprite with the default shader before calling
`mxvk_sprite_load_layers(sprite, directory, filenames, fragment_shader)`. Pass a
newline-separated list of 1 to 256 equally sized PNGs in layer order. The module
replaces the sprite's history texture, then applies the optional fragment shader.
The shader can sample the layers using `sampler2DArray` at set 0, binding 2.
Check for a return value of 1 before drawing.

Shader opens with run("examples/masterx/shader-visual.c");. Choose File > Open to load a .glsl or .frag file. The view stretches with the window. mx_shaderview_set_fragment(window, view, filename) returns 1 after replacing the fragment program, or displays a diagnostic and returns 0 on failure. It uses the default vertex stage and the ShaderView uniform interface.
In Shader, choose File > Open Image (Ctrl+I) to replace the PNG used by the effect. The Desktop API also exposes mx_shaderview_set_image(window, view, filename), which returns 1 on success and 0 on failure. The active shader and its uniform values persist when the image changes.
MasterX keeps assets/mx.cfg.bak after a successful desktop startup. Missing or invalid configuration items recover from the backup when it contains a valid value. Resolution, terminal color, fonts, wallpaper, background images, and launcher resources are validated. If both copies lack a working value, startup reports the affected setting.

Launch configuration API: `int mx_terminal_run_config(const char *path, const char *directory, const char *arguments, int window, int log);` runs the script at path with the selected working directory and arguments, reporting to the log TextView. An empty directory uses the script directory. Installed examples/ asset paths fall back to the installation root when absent in the working directory.
