#pragma once

#include <emscripten/html5.h>
#include <string.h>

// The browser's standard layout uses different button numbers from SDL.
// Enumerate connected pads only, skipping gaps after a disconnect.
static int web_gamepads(int selected, EmscriptenGamepadEvent *state) {
    if (state) state->connected = false;
    if (emscripten_sample_gamepad_data() != EMSCRIPTEN_RESULT_SUCCESS) return 0;
    int count = 0;
    const int slots = emscripten_get_num_gamepads();
    for (int i = 0; i < slots; ++i) {
        EmscriptenGamepadEvent pad;
        if (emscripten_get_gamepad_status(i, &pad) != EMSCRIPTEN_RESULT_SUCCESS ||
            !pad.connected || strcmp(pad.mapping, "standard") != 0)
            continue;
        if (state && count == selected) *state = pad;
        ++count;
    }
    return count;
}

static int web_button(const EmscriptenGamepadEvent *pad, int button) {
    static const int indices[] = {0, 1, 2, 3, 8, 16, 9, 10, 11, 4, 5, 12, 13, 14, 15};
    if (!pad->connected || button < 0 || button >= (int)(sizeof(indices) / sizeof(indices[0])))
        return 0;
    int index = indices[button];
    return index < pad->numButtons && pad->digitalButton[index];
}

static int web_axis(const EmscriptenGamepadEvent *pad, int axis) {
    if (!pad->connected || axis < 0 || axis > 5) return 0;
    double value = 0;
    if (axis < 4 && axis < pad->numAxes) value = pad->axis[axis];
    if (axis >= 4 && axis + 2 < pad->numButtons) value = pad->analogButton[axis + 2];
    return value >= -1 && value <= 1 ? (int)(value * 32767) : 0;
}
