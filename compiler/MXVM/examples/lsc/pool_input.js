// Keep a tap or a short key press until ls-C polls the next frame.
// Touch is button 2 (absolute aim), and a pinch cancels the shot (4).
Module['pool'] = (() => {
    const canvas = Module['canvas'];
    const touches = new Map();
    const keys = [];
    const state = {x: 0, y: 0, down: 0, press: 0, rotate: false, cancel: false, wheel: 0, keys};
    let distance = 0;
    function point(event) {
        const rect = canvas.getBoundingClientRect();
        return {
            x: (event.clientX - rect.left) * canvas.width / rect.width,
            y: (event.clientY - rect.top) * canvas.height / rect.height
        };
    }
    function pinch() {
        const [a, b] = touches.values();
        return Math.hypot(a.x - b.x, a.y - b.y);
    }
    function cancel() {
        state.down = state.press = 0;
        state.rotate = false;
        state.cancel = true;
    }
    canvas.addEventListener('pointerdown', event => {
        canvas.setPointerCapture(event.pointerId);
        const p = point(event);
        Object.assign(state, p);
        if (event.pointerType === 'touch') {
            touches.set(event.pointerId, p);
            if (touches.size > 1) {
                distance = pinch();
                cancel();
                return;
            }
            state.down = state.press = 2;
        } else if (event.button === 0) {
            state.down = state.press = 1;
        } else if (event.button === 2) {
            state.rotate = true;
        }
    });
    canvas.addEventListener('pointermove', event => {
        const p = point(event);
        if (event.pointerType === 'touch') {
            if (!touches.has(event.pointerId)) return;
            touches.set(event.pointerId, p);
            if (touches.size >= 2) {
                const next = pinch();
                state.wheel += (next - distance) / 60;
                distance = next;
            }
            if (state.down !== 2) return;
        }
        Object.assign(state, p);
    });
    canvas.addEventListener('pointerup', event => {
        if (event.pointerType === 'touch') {
            touches.delete(event.pointerId);
            if (state.down === 2) Object.assign(state, point(event));
        }
        if (event.button === 2) state.rotate = false;
        else state.down = 0;
    });
    canvas.addEventListener('pointercancel', event => {
        touches.delete(event.pointerId);
        cancel();
    });
    canvas.addEventListener('wheel', event => {
        event.preventDefault();
        state.wheel -= Math.sign(event.deltaY);
    }, {passive: false});
    canvas.addEventListener('keydown', event => {
        if (event.altKey || event.ctrlKey || event.metaKey) return;
        const code = {Enter: 13, Escape: 27, Backspace: 8,
                      ArrowLeft: 0x40000050, ArrowRight: 0x4000004f}[event.key] ||
                     (event.key.length === 1 ? event.key.charCodeAt(0) : 0);
        if (code && keys.length < 32 && (!event.repeat || code === 8))
            keys.push(code);
    });
    window.addEventListener('blur', () => {
        touches.clear();
        keys.length = 0;
        cancel();
    });
    return state;
})();
