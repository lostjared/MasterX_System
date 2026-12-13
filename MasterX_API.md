# MasterX ls-C desktop API

The Windows build of MasterX exposes these functions in the mXTerm REPL and
in ls-C scripts launched through `run()`. The functions are built into
MasterX and are available at the start of every REPL session and script.
They create objects inside the MasterX desktop, where they use the standard
title bars, window focus, clipping, minimize and maximize controls, and taskbar.

## Getting started

Run these commands in mXTerm. Adjust the path if you installed MasterX elsewhere.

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
`ls-c.exe` interpreter does not provide the MasterX desktop. Run desktop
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
int mx_window_is_open(int window);
int mx_window_close(int window);
```

| Function | Behavior and return value |
| --- | --- |
| `mx_dimension_current` | Returns the active dimension's handle. Save it before switching if your script should restore the user's previous workspace. |
| `mx_dimension_create` | Creates a dimension with the default desktop wallpaper. Supply a nonempty name. Returns the new handle. |
| `mx_dimension_show` | Switches to the requested dimension and adds or brings it forward in the MasterX taskbar. Returns 1. |
| `mx_window_create` | Creates a visible, resizable window in the specified dimension and returns its handle. Supply a nonempty title. The dimension becomes visible when selected. |
| `mx_window_is_open` | Returns 1 for an existing window, including a minimized one, and 0 for a closed or missing window. |
| `mx_window_close` | Closes the window and returns 1. Returns 0 if it was already closed or the handle does not exist. |

To restore a workspace when your program ends, check that the program's
dimension is still active before switching. If the user has already moved
to another dimension, leave that selection in place.

## Labels and buttons

```c
int mx_label_create(int window, const char *text, int x, int y);
int mx_button_create(int window, const char *text,
                     int x, int y, int width, int height);
int mx_control_set_text(int window, int control, const char *text);
int mx_button_clicked(int window, int button);
```

| Function | Behavior and return value |
| --- | --- |
| `mx_label_create` | Adds a label using MasterX's system font. Returns the label handle. |
| `mx_button_create` | Adds a button at the requested position and size. Returns the button handle. Width and height must be positive. |
| `mx_control_set_text` | Updates a label or button and returns 1. Returns 0 if the window was closed. |
| `mx_button_clicked` | Consumes one queued click and returns 1. Returns 0 if the window is gone or the button has no pending clicks. |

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

## Installed examples

The Windows install puts these programs in `examples/masterx`. It also
installs this reference beside `MasterX.exe`.

| Program | What it demonstrates |
| --- | --- |
| `hello-window.c` | Creates a window and label in the current dimension, then leaves the window open when the script returns. |
| `masterx-desktop.c` | Creates a dimension with a click counter, updates a label in response to a button, and returns to the previous dimension when closed. |
| `columns.c` | Ports the MXParser Columns example to a MasterX canvas and keyboard events. The board, scoring, chains, and timing come from the original ls-C example. |

Start Columns from the install directory with
`run("examples/masterx/columns.c");`. Click the game window if another
window has focus. Use Left/Right or A/D to move, Down or S for a soft drop,
Up/W/X to cycle the gems, Z to reverse the cycle, and Space for a hard
drop. P pauses, R restarts, and Escape closes the game.
