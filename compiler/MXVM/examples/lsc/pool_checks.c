// Entry point for build_web.py check-pool, compiled with the game source.
int failures;
void check(int result, const char *message) {
    if (!result) {
        ++failures;
        cstd_puts(message);
    }
}

void prepareShot(int group) {
    newRack(0);
    nextShot(0);
    groups[0] = group;
    groups[1] = group ? 3 - group : 0;
    called = 1;
    destination = 2;
    startShot();
    shot.first = 1;
    shot.rail = 1;
}

void sink(int n, int p) {
    balls[n].x = pocketX[p];
    balls[n].z = pocketZ[p];
    railAndPocket(&balls[n], n, 1);
    balls[n].sink = sinkDuration;
}

void checkView(int width, int height) {
    check(resizeView(width, height), "valid window extent");
    check(length2d(scaleX * WIDTH - width, scaleY * HEIGHT - height) < 0.01f, "full window layout");
    check(length2d(focalX * scaleX - focalY * scaleY, 0) < 0.01f, "square camera pixels");
    check(project(0, 0, 0) && pixelX == 640 && pixelY == 360, "table centered");
    check(project(-3.2f, 0, 1.1f), "felt point visible");
    phase = PLACING;
    touchAim(pixelX, pixelY);
    check(length2d(balls[0].x + 3.2f, balls[0].z - 1.1f) < 0.001f, "pointer projection after resize");
}

int main(void) {
    checkView(1280, 720);
    check(cameraFov == 45 && uiScale == 1, "original frame");
    lastX = 400;
    check(resizeView(1280, 720) && lastX == 400, "stable drag");
    checkView(1920, 1080);
    check(!lastX && uiScale == 1.5f, "resize resets drag origin");
    checkView(1600, 600);
    check(cameraFov == 45, "wide window");
    checkView(600, 800);
    check(cameraFov > 45 && cameraFov < 180, "narrow window");
    check(!resizeView(0, 0) && viewWidth == 600 && viewHeight == 800, "minimized window");
    checkView(1280, 720);
    mode = LOCAL;
    randomState = 9;
    newRack(0);
    check(hand == KITCHEN && !validCue(-3, 0) && validCue(-3.1f, 0), "head string");
    check(balls[8].x > 3.62f && balls[8].x < 3.63f && balls[8].z == 0, "8 position");
    int corners = 0;
    for (int n = 1; n < BALLS; ++n) {
        if (balls[n].z < -0.71f || balls[n].z > 0.71f)
            corners += groupOf(n);
        for (int j = n + 1; j < BALLS; ++j)
            check(length2d(balls[n].x - balls[j].x, balls[n].z - balls[j].z) >= 0.36f, "overlap");
    }
    check(corners == 3, "rack corners");
    startShot();
    shot.first = 4;
    for (int i = 0; i < 4; ++i) {
        balls[4].x = 6;
        railAndPocket(&balls[4], 4, 1);
    }
    check(shot.rails == 1, "count distinct balls on rails");
    finishShot();
    check(phase == DECIDE && decision == BAD_BREAK && turn == 1, "illegal break");
    decide(2);
    check(opening && turn == 0, "give back break");
    startShot();
    shot.first = 2;
    shot.rails = 4;
    finishShot();
    check(turn == 1 && !hand && phase == CALL && !groups[1], "dry break");
    newRack(0);
    startShot();
    shot.first = 9;
    sink(9, 3);
    finishShot();
    check(!turn && !opening && !groups[0], "table open after pot on break");
    newRack(0);
    startShot();
    shot.first = 8;
    sink(8, 0);
    finishShot();
    check(phase == DECIDE && decision == BREAK_EIGHT && !turn, "8 on break");
    decide(0);
    check(!balls[8].pocketed && remaining == 15 && !hand && !opening, "spot 8");
    newRack(0);
    startShot();
    shot.first = 1;
    sink(8, 1);
    sink(0, 2);
    finishShot();
    check(decision == FOUL_EIGHT && turn == 1, "scratch and 8 on break");
    decide(0);
    check(hand == KITCHEN && !balls[8].pocketed, "spot 8 on scratch");

    prepareShot(OPEN);
    sink(1, 2);
    finishShot();
    check(!turn && groups[0] == SOLIDS && groups[1] == STRIPES, "assign groups");
    prepareShot(OPEN);
    sink(1, 1);
    finishShot();
    check(turn && !hand && !groups[0], "wrong pocket leaves table open");
    prepareShot(SOLIDS);
    shot.first = 9;
    sink(1, 2);
    finishShot();
    check(turn && hand == FREE && balls[1].pocketed, "wrong first ball");
    prepareShot(OPEN);
    shot.first = 8;
    finishShot();
    check(hand == FREE, "8 first on open table");
    prepareShot(SOLIDS);
    shot.first = 0;
    finishShot();
    check(hand == FREE, "missed all balls");
    prepareShot(SOLIDS);
    shot.rail = 0;
    finishShot();
    check(turn && hand == FREE && !validCue(balls[1].x, balls[1].z), "no rail and invalid placement");
    prepareShot(SOLIDS);
    balls[1].x = 5.82f;
    balls[1].z = 0;
    startShot();
    shot.first = 1;
    balls[1].x = 5.83f;
    railAndPocket(&balls[1], 1, 1);
    check(!shot.rail, "frozen cushion");
    balls[1].x = 5.7f;
    railAndPocket(&balls[1], 1, 1);
    balls[1].x = 5.83f;
    railAndPocket(&balls[1], 1, 1);
    check(shot.rail, "return to cushion");
    prepareShot(OPEN);
    hand = KITCHEN;
    putCue(-4, 0);
    balls[1].x = -3.65f;
    balls[1].z = 0;
    balls[0].vx = 0.1f;
    startShot();
    collide(0, 1);
    check(shot.kitchenFoul, "contact before crossing the head string");
    prepareShot(OPEN);
    for (int n = 1; n <= 7; ++n)
        sink(n, 1);
    check(callable(8), "temporary claim on an open table");
    called = 8;
    startShot();
    shot.first = 8;
    sink(8, 2);
    finishShot();
    check(phase == RESULT && !turn, "open table win after one group is gone");
    prepareShot(SOLIDS);
    safety = 1;
    sink(1, 2);
    finishShot();
    check(turn && !hand && balls[1].pocketed, "declared safety");
    prepareShot(SOLIDS);
    sink(0, 1);
    finishShot();
    check(turn && hand == FREE && !balls[0].pocketed, "scratch");
    prepareShot(SOLIDS);
    for (int n = 1; n <= 7; ++n)
        sink(n, 2);
    sink(8, 2);
    finishShot();
    check(phase == RESULT && turn == 1, "last ball and early 8");
    for (int k = 0; k < 3; ++k) {
        prepareShot(SOLIDS);
        for (int n = 1; n <= 7; ++n)
            sink(n, 1);
        called = 8;
        startShot();
        shot.first = 8;
        sink(8, k == 1 ? 1 : 2);
        if (k == 2)
            sink(0, 4);
        finishShot();
        check(phase == RESULT && turn == (k != 0), "8 called, wrong pocket or scratch");
    }
    prepareShot(SOLIDS);
    quietTurns = 11;
    finishShot();
    check(opening && !turn, "stalemate");
    startLag();
    footHits[0] = 1;
    finishLag();
    check(!turn && decision == FIRST_BREAK, "lag winner");
    decide(1);
    check(turn == 1 && opening, "pass first break");
    startLag();
    finishLag();
    check(lag && phase == AIMING, "repeat a failed lag");

    // Let the computer choose and execute a real straight pot.
    mode = COMPUTER;
    prepareShot(STRIPES);
    turn = 1;
    for (int n = 2; n < BALLS; ++n) {
        balls[n].pocketed = 1;
        balls[n].sink = sinkDuration;
    }
    putCue(0, 0);
    balls[1].x = 0;
    balls[1].z = 1;
    computer(1);
    check(phase == AIMING && called == 1 && destination == 1 && !safety, "computer selection");
    computer(1);
    computer(1);
    check(phase == ROLLING && shots == 1, "computer stroke");
    for (int tick = 0; tick < 160 && phase == ROLLING; ++tick)
        physicsTick();
    check(balls[1].pocketed && phase == CALL && turn == 1, "computer pot and continuation");
    if (!failures)
        cstd_puts("8-ball checks passed");
    return failures;
}
