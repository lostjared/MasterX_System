// Stand in for the desktop mixer without opening an audio device.
int clearSounds;

int mxvk_audio_play(int id, int music, int loops) {
    if (id != 0 || music || loops)
        return -1;
    ++clearSounds;
    return 0; // Successful playback on channel zero.
}

// Test entry point for the same ls-C game logic, without a graphics context.
int main(void) {
    sound = -1;
    seed = 42;
    start();
    for (int a = 0; a < 4; ++a) {
        for (int x = 0; x < 14; ++x) {
            for (int y = 0; y < depth[a]; ++y) {
                int p = cell(a, x, y);
                if (p < STRIDE || p >= SIZE - STRIDE || board[p])
                    return 1;
                board[p] = 1;
            }
        }
    }
    start();
    for (int side = 0; side < 4; ++side) {
        if (side != arm || landing() != depth[side] - 3)
            return 2;
        if (fits(-1, 0, 0) || fits(14, 0, 0) || fits(0, -1, 0) || fits(0, depth[side] - 2, 0))
            return 3;
        int last = piece[2];
        control('w');
        if (piece[0] != last)
            return 4;
        control('a');
        if (angle != 1 || !fits(lane, row, angle))
            return 5;
        lane = 0;
        piece[0] = 1;
        piece[1] = 2;
        piece[2] = 3;
        control('s');
        if (board[cell(side, 0, depth[side] - 1)] != 1)
            return 6;
    }
    start();
    sound = 0;
    board[cell(0, 5, 11)] = 2;
    board[cell(0, 5, 12)] = 2;
    board[cell(2, 5, 12)] = 2;
    board[cell(2, 5, 11)] = 2;
    board[cell(0, 5, 10)] = 3;
    board[cell(0, 4, 12)] = 3;
    board[cell(0, 6, 12)] = 3;
    if (!matches() || score != 120 || clearSounds != 1)
        return 7;
    update('p', 20);
    update(0, 250);
    if (screen != PAUSED || flash != 230)
        return 8;
    update('p', 0);
    update(0, 230);
    if (chain != 2 || score != 140 || clearSounds != 2)
        return 9;
    update(0, 230);
    if (flash || arm != 1 || board[cell(0, 5, 12)])
        return 10;
    start();
    update('m', 0);
    board[cell(3, 6, 14)] = 6;
    board[cell(0, 0, 11)] = 6;
    board[cell(0, 1, 10)] = 6;
    if (!matches() || clearSounds != 2)
        return 11;
    update('m', 0);
    clears = 8;
    if (interval() != 1100)
        return 12;
    clears = 96;
    if (interval() != 125)
        return 13;
    start();
    board[cell(0, 7, 2)] = 5;
    spawn();
    if (screen != OVER)
        return 14;
    update('r', 0);
    if (screen != PLAY || score || clears || board[cell(0, 7, 2)])
        return 15;
    int pivot = cell(0, 7, 6);
    for (int j = -1; j <= 1; ++j) {
        board[pivot + j] = 4;
        board[pivot + 49 * j] = 4;
    }
    if (!matches() || clears != 2 || score != 20 || clearSounds != 3)
        return 16;
    update(0, 230);
    if (board[pivot] || flash || arm != 1)
        return 17;
    start();
    for (int k = 0; k < 4; ++k) {
        int side = arm;
        int pos = tile(lane, row, angle, 0);
        int ghost = tile(lane, landing(), angle, 2);
        packBoard();
        if (pixels[pos] != ACTIVE + piece[0] || pixels[ghost] != GHOST + piece[2])
            return 18;
        int strip = pos / 16 - 3;
        int shift = (pos % 4) * 5;
        if (((packed[strip][pos % 16 / 4] >> shift) & 31) != pixels[pos])
            return 19;
        control(arrows[side]);
        if (row != 1)
            return 20;
        control('s');
        while (flash > 0)
            update(0, 230);
    }
    start();
    update('?', 0);
    if (row != 0 || lane != 7 || angle != 0)
        return 21;
    update(0, interval());
    if (row != 1)
        return 22;
    resetView();
    float initial = yaw;
    dragView(1, 40, 60);
    if (yaw != initial || customView)
        return 23;
    dragView(1, 440, 160);
    if (face != -1 || pitch < .59f || pitch > .61f || lane != 7 || row != 1 || angle)
        return 24;
    float turned = yaw;
    dragView(0, 500, 160);
    dragView(1, 0, 0);
    if (yaw != turned)
        return 25;
    moveView(5, 0, 1.57f, 5);
    if (pitch > 1.222f || zoom > 1.601f || boardScale <= 0)
        return 26;
    moveView(-5, 0, 0, -5);
    if (pitch < -1.222f || zoom < .449f)
        return 27;
    update('v', 0);
    if (customView || dragging || yaw != initial || bank || zoom != 1 || face != 1)
        return 28;
    update('v', 0);
    moveView(0, 0, 1.5708f, 0);
    if (pitch || yaw || boardScale >= .56f || boardScale <= .54f)
        return 29;
    cstd_puts("Mutatris 3D checks passed");
    return 0;
}
