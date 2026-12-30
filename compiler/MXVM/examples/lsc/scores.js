// Restore only the game's own score file before main. Persist completed
// writes on exit and while the game is running, even if a tab is closed.
Module['preRun'] = Module['preRun'] || [];
Module['preRun'].push(() => {
    const game = document.getElementById('stage').dataset.game;
    const path = game === 'lsc-pool' ? '/pool_scores.dat'
        : game === 'lsc-mutatris3d' ? '/mutatris3d.score'
        : game === 'lsc-circuit-stack' ? '/circuit-stack.score' : '/puzzle-drop.scores';
    const key = 'mxvm.lsc' + path;
    let saved;
    try {
        saved = localStorage.getItem(key);
        if (saved !== null) FS.writeFile(path, saved);
    } catch (error) {
        console.warn('Scores are limited to this session.', error);
        return;
    }
    function save() {
        if (!FS.analyzePath(path).exists) return;
        const text = FS.readFile(path, {encoding: 'utf8'});
        if (text === saved) return;
        try {
            localStorage.setItem(key, text);
            saved = text;
        } catch (error) {
            console.warn('Could not save scores.', error);
            clearInterval(timer);
        }
    }
    const timer = setInterval(save, 2000);
    window.addEventListener('pagehide', save);
    const onExit = Module['onExit'];
    Module['onExit'] = status => {
        clearInterval(timer);
        save();
        window.removeEventListener('pagehide', save);
        onExit(status);
    };
});
