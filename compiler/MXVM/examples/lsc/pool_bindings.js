// Link only the pool game with these event adapters. SDL still supplies
// held keys, gamepad axes and buttons through mxvk_gl.
addToLibrary({
    __wrap_mxvk_key: () => Module['pool'].keys.shift() || 0,
    __wrap_mxvk_mouse_x: () => Module['pool'].x,
    __wrap_mxvk_mouse_y: () => Module['pool'].y,
    __wrap_mxvk_mouse_button: () => {
        const input = Module['pool'];
        const press = input.press;
        input.press = 0;
        return press;
    },
    __wrap_mxvk_mouse_button_down: button => {
        const input = Module['pool'];
        if (button === 3) return input.rotate;
        if (button === 4) {
            const cancel = input.cancel;
            input.cancel = false;
            return cancel;
        }
        return input.down === button;
    },
    __wrap_mxvk_mouse_wheel_y: () => {
        const input = Module['pool'];
        const wheel = input.wheel;
        input.wheel = 0;
        return wheel;
    }
});
