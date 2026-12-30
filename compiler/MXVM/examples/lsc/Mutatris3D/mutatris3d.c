// Mutatris 3D, adapted from Jared Bruni's MXVK examples/mutatris (BSD-2-Clause).
using cstd;
using mxvk;

enum {
    MENU, PLAY, PAUSED, OVER,
    LEFT = 0x40000050, RIGHT = 0x4000004f, UP = 0x40000052, DOWN = 0x40000051,
    PAGE_UP = 0x4000004b, PAGE_DOWN = 0x4000004e, HOME = 0x4000004a,
    WIDTH = 1280, HEIGHT = 720, STRIDE = 48, SIZE = 1344, STRIPS = 78,
    GHOST = 8, ACTIVE = 16, CLEAR = 24
};

// The four wells share a padded screen grid. Each origin is the first
// spawn-edge cell. Local depth always increases toward the centre.
// Screen columns 2..45 and rows 1..26 leave a sentinel around every run.
const int origin[4] = {48 + 17, 7 * 48 + 45, 26 * 48 + 17, 7 * 48 + 2};
const int inward[4] = {48, -1, -48, 1};
const int across[4] = {1, 48, 1, 48};
const int depth[4] = {13, 15, 13, 15};
const int steps[4] = {1, 48, 47, 49};
const int arrows[4] = {DOWN, LEFT, UP, RIGHT};
const int dx[4] = {0, 1, 0, -1};
const int dy[4] = {1, 0, -1, 0};
const int delays[3] = {1200, 900, 650};

int board[SIZE], marked[SIZE], piece[3], preview[3];
int screen, difficulty, arm, lane, row, angle, score, best, clears, chain;
int fallTime, flash, pulse, earned, dirty, sound, muted, flat, theme;
unsigned int seed;

int cell(int side, int x, int y) {
    return origin[side] + across[side] * x + inward[side] * y;
}

int tile(int x, int y, int facing, int i) {
    return cell(arm, x + i * dx[facing], y + i * dy[facing]);
}

int fits(int x, int y, int facing) {
    for (int i = 0; i < 3; ++i) {
        int u = x + i * dx[facing], v = y + i * dy[facing];
        if (u < 0 || u >= 14 || v < 0 || v >= depth[arm])
            return 0;
        if (board[cell(arm, u, v)])
            return 0;
    }
    return 1;
}

int landing(void) {
    int y = row;
    while (fits(lane, y + 1, angle))
        ++y;
    return y;
}

void loadBest(void) {
    unsigned long long file = cstd_fopen("mutatris3d.score", "r");
    if (file) {
        char line[32];
        int value;
        if (cstd_fgets(line, sizeof(line), file) && cstd_sscanf(line, "%9d", &value) == 1 && value > 0)
            best = value;
        cstd_fclose(file);
    }
}

void saveBest(void) {
    if (score <= best)
        return;
    best = score;
    unsigned long long file = cstd_fopen("mutatris3d.score", "w");
    if (file) {
        int written = cstd_fprintf(file, "%d\n", best);
        if (cstd_fclose(file) == 0 && written > 0)
            return;
    }
    cstd_puts("Could not save mutatris3d.score. Best score lasts this session.");
}

void deal(void) {
    do {
        for (int i = 0; i < 3; ++i) {
            seed = seed * 1664525U + 1013904223U;
            preview[i] = 1 + (seed >> 8) % 7;
        }
    } while (preview[0] == preview[1] && preview[1] == preview[2]);
}

void spawn(void) {
    for (int i = 0; i < 3; ++i)
        piece[i] = preview[i];
    deal();
    lane = 7;
    row = 0;
    angle = 0;
    fallTime = 0;
    dirty = 1;
    if (!fits(lane, row, angle)) {
        screen = OVER;
        saveBest();
    }
}

void start(void) {
    for (int i = 0; i < SIZE; ++i) {
        board[i] = 0;
        marked[i] = 0;
    }
    arm = 0;
    score = 0;
    clears = 0;
    chain = 0;
    flash = 0;
    pulse = 0;
    screen = PLAY;
    deal();
    spawn();
}

int interval(void) {
    int delay = delays[difficulty] - (clears / 8) * 100;
    return delay < 125 ? 125 : delay;
}

// Scan the whole cross before removing anything, so intersecting runs
// score in both directions and matches can straddle any seam.
int matches(void) {
    int points = 0;
    for (int p = STRIDE; p < SIZE - STRIDE; ++p) {
        int color = board[p];
        if (!color)
            continue;
        for (int d = 0; d < 4; ++d) {
            int step = steps[d];
            if (board[p - step] == color)
                continue;
            int count = 1;
            while (board[p + count * step] == color)
                ++count;
            if (count < 3)
                continue;
            int seam = 0;
            for (int i = 0; i < count; ++i) {
                int pos = p + i * step;
                marked[pos] = 1;
                if (i && d && pos / STRIDE == 14 && pos % STRIDE >= 17 && pos % STRIDE < 31 &&
                    (pos - step) % STRIDE >= 17 && (pos - step) % STRIDE < 31)
                    seam = 1;
            }
            ++clears;
            points += 10 * (count - 2);
            if (seam && count >= 4)
                points += 100;
        }
    }
    if (!points)
        return 0;
    ++chain;
    earned = points * chain;
    score += earned;
    flash = 230;
    pulse = 650;
    // The desktop mixer returns the playback channel, including channel zero.
    if (!muted && sound >= 0 && mxvk_audio_play(sound, 0, 0) < 0)
        cstd_puts("Could not play the clear sound.");
    return 1;
}

void settle(void) {
    for (int a = 0; a < 4; ++a) {
        for (int x = 0; x < 14; ++x) {
            int target = depth[a] - 1;
            for (int y = target; y >= 0; --y) {
                int p = cell(a, x, y);
                if (board[p] && !marked[p]) {
                    int color = board[p];
                    board[p] = 0;
                    board[cell(a, x, target)] = color;
                    --target;
                } else {
                    board[p] = 0;
                }
                marked[p] = 0;
            }
        }
    }
}

void resolve(void) {
    dirty = 1;
    settle();
    if (!matches()) {
        arm = (arm + 1) % 4;
        spawn();
    }
}

void drop(int hard) {
    dirty = 1;
    fallTime = 0;
    if (!hard && fits(lane, row + 1, angle)) {
        ++row;
        return;
    }
    row = landing();
    for (int i = 0; i < 3; ++i)
        board[tile(lane, row, angle, i)] = piece[i];
    chain = 0;
    if (!matches())
        resolve();
}

void control(int key) {
    int side = arm % 2;
    dirty = 1;
    if (key == 's') {
        drop(1);
    } else if (key == 'w' || key == arrows[(arm + 2) % 4]) {
        int last = piece[2];
        piece[2] = piece[1];
        piece[1] = piece[0];
        piece[0] = last;
    } else if (key == 'a' || key == 32) {
        int next = (angle + 1) % 4;
        int x = lane + dx[angle] - dx[next];
        int y = row + dy[angle] - dy[next];
        if (fits(x, y, next)) {
            lane = x;
            row = y;
            angle = next;
        } else if (fits(lane, row, next))
            angle = next;
    } else if (key == arrows[arm]) {
        drop(0);
    } else if (key == (side ? UP : LEFT) || key == (side ? DOWN : RIGHT)) {
        int x = lane + ((key == UP || key == LEFT) ? -1 : 1);
        if (fits(x, row, angle))
            lane = x;
    }
}

int pad, lastButtons, heldArrow, repeatTime, lastAction;
float pitch, yaw, bank, zoom, boardScale, face;
float lastX, lastY;
int dragging, customView;

float bounded(float value, float low, float high) {
    return value < low ? low : (value > high ? high : value);
}

// Fit the four opposite pairs of outer corners after the same X/Y/Z
// rotation used by MXVK. Allow manual zoom beyond the fitted view.
void fitView(void) {
    const float cornerX[4] = {22.4f, 22.4f, 7.4f, 7.4f};
    const float cornerY[4] = {7.4f, -7.4f, 13.4f, -13.4f};
    float sp = (float)cstd_sin(pitch), cp = (float)cstd_cos(pitch);
    float sy = (float)cstd_sin(yaw), cy = (float)cstd_cos(yaw);
    float sb = (float)cstd_sin(bank), cb = (float)cstd_cos(bank);
    face = cy < 0 ? -1 : 1;
    float extent = 1;
    for (int i = 0; i < 4; ++i) {
        float x = cb * cornerX[i] - sb * cornerY[i];
        float y = sb * cornerX[i] + cb * cornerY[i];
        float u = cy * x, v = cp * y + sp * sy * x;
        float z = sp * y - cp * sy * x;
        // Half extents at distance 68 and 24 degrees vertical FOV, with padding.
        float w = (u < 0 ? -u : u) / 25.0f;
        float h = (v < 0 ? -v : v) / (customView ? 12.3f : 14.1f);
        float size = (w > h ? w : h) + (z < 0 ? -z : z) / 68.0f;
        if (size > extent)
            extent = size;
    }
    boardScale = zoom / extent;
}

void resetView(void) {
    pitch = flat ? 0 : .20f;
    yaw = flat ? 0 : -.087f;
    bank = 0;
    zoom = 1;
    dragging = 0;
    customView = 0;
    fitView();
}

void moveView(float tilt, float turn, float roll, float zoomDelta) {
    if (!tilt && !turn && !roll && !zoomDelta)
        return;
    pitch = bounded(pitch + tilt, -1.22173f, 1.22173f);
    yaw += turn;
    bank += roll;
    zoom = bounded(zoom + zoomDelta, .45f, 1.6f);
    customView = 1;
    fitView();
}

void dragView(int down, float x, float y) {
    if (down && dragging)
        moveView((y - lastY) * .004f, (x - lastX) * .005f, 0, 0);
    dragging = down;
    lastX = x;
    lastY = y;
}

float stick(int axis) {
    float value = mxvk_gamepad_axis(axis) / 32767.0f;
    return value > -.18f && value < .18f ? 0 : value;
}

void viewInput(int ms, float uiScale) {
    float wheel = mxvk_mouse_wheel_y();
    if (screen == MENU || uiScale <= 0) {
        dragging = 0;
        return;
    }
    dragView(mxvk_mouse_button_down(1), mxvk_mouse_x() / uiScale, mxvk_mouse_y() / uiScale);
    float tilt = mxvk_key_down('i') - mxvk_key_down('k');
    float turn = mxvk_key_down('l') - mxvk_key_down('j');
    float roll = mxvk_key_down('e') - mxvk_key_down('q');
    float magnify = mxvk_key_down(PAGE_UP) - mxvk_key_down(PAGE_DOWN);
    if (pad) {
        tilt += stick(3);
        turn += stick(2);
        magnify += mxvk_gamepad_button(10) - mxvk_gamepad_button(9);
    }
    float dt = ms * .001f;
    moveView(tilt * dt * 1.5708f, turn * dt * 2.00713f, roll * dt * 1.74533f,
             magnify * dt + wheel * .08f);
}

int input(int ms) {
    int key = mxvk_key();
    if (!pad && mxvk_gamepads() > 0)
        pad = mxvk_gamepad_open(0);
    if (pad && !mxvk_gamepads()) {
        mxvk_gamepad_close();
        pad = 0;
    }
    int buttons = 0, direction = 0;
    if (pad) {
        for (int i = 0; i <= 6; ++i)
            if (mxvk_gamepad_button(i))
                buttons |= 1 << i;
        int x = mxvk_gamepad_axis(0), y = mxvk_gamepad_axis(1);
        if (x < -16000 || mxvk_gamepad_button(13)) direction = LEFT;
        if (x > 16000 || mxvk_gamepad_button(14)) direction = RIGHT;
        if (y < -16000 || mxvk_gamepad_button(11)) direction = UP;
        if (y > 16000 || mxvk_gamepad_button(12)) direction = DOWN;
    }
    int pressed = buttons & ~lastButtons;
    lastButtons = buttons;
    if (pressed & 1) return screen == PLAY ? 'a' : 13;
    if (pressed & 2) return screen == PLAY ? 's' : 8;
    if (pressed & 4) return 'w';
    if (pressed & 8) return 'v';
    if (pressed & 64) return screen == PLAY ? 'p' : 13;
    if (lastAction && !mxvk_key_down(lastAction))
        lastAction = 0;
    if (key && (key < RIGHT || key > UP)) {
        if (key == lastAction)
            return 0;
        lastAction = key;
        return key;
    }
    for (int i = 0; i < 4; ++i)
        if (key == arrows[i] || mxvk_key_down(arrows[i]))
            direction = arrows[i];
    if (heldArrow != direction) {
        heldArrow = direction;
        repeatTime = 210;
        return direction;
    }
    repeatTime -= ms;
    if (direction && repeatTime <= 0) {
        repeatTime = 95;
        return direction;
    }
    return 0;
}

void update(int key, int ms) {
    if (key == 'v' || key == HOME) {
        if (key == 'v' && !customView)
            flat = !flat;
        resetView();
    }
    if (key == 'b') theme = (theme + 1) % 3;
    if (key == 'm') muted = !muted;
    if (screen == MENU) {
        if (key == LEFT) difficulty = (difficulty + 2) % 3;
        if (key == RIGHT) difficulty = (difficulty + 1) % 3;
        if (key >= '1' && key <= '3') {
            difficulty = key - '1';
            start();
        } else if (key == 13 || key == 32)
            start();
        return;
    }
    if (key == 8 || key == 27 || (screen == OVER && key == 13)) {
        saveBest();
        screen = MENU;
        return;
    }
    if (key == 'r' && (screen == OVER || screen == PAUSED)) {
        saveBest();
        start();
        return;
    }
    if (key == 'p' || (screen == PAUSED && key == 13)) {
        if (screen == PAUSED) screen = PLAY;
        else if (screen == PLAY) screen = PAUSED;
        return;
    }
    if (screen != PLAY)
        return;
    if (pulse > 0)
        pulse -= ms;
    if (flash > 0) {
        flash -= ms;
        if (flash <= 0) {
            flash = 0;
            resolve();
        }
        return;
    }
    fallTime += ms;
    if (key)
        control(key);
    if (!flash && fallTime >= interval())
        drop(0);
}

// MXVK stores a model's transform and parameters for the whole frame.
// A strip holds 16 cubes. Four five-bit cells fit exactly in each float.
int backdrop, arena, strips[STRIPS], ornaments[6], shade, bar, highlight;
int packed[STRIPS][4], used[STRIPS], pixels[SIZE];
float scale;
int offsetX, offsetY, fontSize;

int mesh(void) {
    return mxvk_model_load_ex("data/strip.obj", "data/blocks.vert.spv",
                              "data/blocks.frag.spv", "", "", 0, 0);
}

int plane(void) {
    return mxvk_model_load_ex("data/plane.obj", "data/arena.vert.spv",
                              "data/arena.frag.spv", "", "", 0, 0);
}

int assets(void) {
    backdrop = plane();
    arena = plane();
    shade = mxvk_sprite_create(1, 1, "", "");
    bar = mxvk_sprite_create(1, 1, "", "");
    highlight = mxvk_sprite_create(1, 1, "", "");
    for (int i = 0; i < 6; ++i) {
        ornaments[i] = mesh();
        if (!ornaments[i])
            return 0;
    }
    sound = -1;
    if (mxvk_has_audio()) {
        sound = mxvk_audio_load("data/line.wav", 0);
        if (sound < 0)
            cstd_puts("Could not load data/line.wav.");
    }
    return backdrop && arena && shade && bar && highlight &&
           mxvk_sprite_fill(shade, 3, 10, 25, 225) &&
           mxvk_sprite_fill(bar, 19, 42, 69, 255) &&
           mxvk_sprite_fill(highlight, 70, 248, 199, 255);
}

void packBoard(void) {
    for (int i = 0; i < SIZE; ++i)
        pixels[i] = board[i] + marked[i] * CLEAR;
    if (!flash && screen != OVER) {
        int y = landing();
        for (int i = 0; i < 3; ++i)
            pixels[tile(lane, y, angle, i)] = piece[i] + GHOST;
        for (int j = 0; j < 3; ++j)
            pixels[tile(lane, row, angle, j)] = piece[j] + ACTIVE;
    }
    int pos = STRIDE;
    for (int s = 0; s < STRIPS; ++s) {
        used[s] = 0;
        for (int k = 0; k < 4; ++k) {
            int word = 0;
            for (int j = 0; j < 4; ++j) {
                word |= pixels[pos] << (5 * j);
                ++pos;
            }
            packed[s][k] = word;
            used[s] |= word;
        }
    }
    dirty = 0;
}

int drawBoard(float time, float glow) {
    if (!mxvk_model_params(arena, time, arm, lane, glow) ||
        !mxvk_model_draw(arena, 0, 0, face, pitch, yaw, bank, boardScale))
        return 0;
    if (dirty)
        packBoard();
    int count = 0;
    // The top four bits of the first 24-bit word animate clearing cells.
    int phase = (flash * 15 / 230) << 20;
    for (int s = 0; s < STRIPS; ++s) {
        if (!used[s])
            continue;
        if (!strips[count])
            strips[count] = mesh();
        int handle = strips[count];
        ++count;
        if (!handle || !mxvk_model_params(handle, packed[s][0] | phase, packed[s][1], packed[s][2], packed[s][3]) ||
            !mxvk_model_draw(handle, (s % 3) * 16 - 23.5f, 12.5f - s / 3,
                             face, pitch, yaw, bank, boardScale))
            return 0;
    }
    int next = preview[0] + 32 * preview[1] + 1024 * preview[2];
    if (!mxvk_model_params(ornaments[0], next, 0, 0, 0))
        return 0;
    if (customView)
        return mxvk_model_draw(ornaments[0], 12, 13.35f, 0, 0.1f, 0, 0, 1.15f);
    return mxvk_model_draw(ornaments[0], 15, 10.5f, 0, 0.1f, 0, 0, 1.44f);
}

int label(const char *text, int x, int y, int r, int g, int b) {
    return mxvk_text(text, offsetX + (int)(x * scale) - mxvk_text_width(text) / 2,
                     offsetY + (int)(y * scale), r, g, b, 255);
}

int rect(int id, int x, int y, int w, int h) {
    return mxvk_sprite_draw(id, offsetX + (int)(x * scale), offsetY + (int)(y * scale),
                            (int)(w * scale + .5f), (int)(h * scale + .5f));
}

int menu(float time) {
    for (int i = 0; i < 6; ++i) {
        int id = ornaments[i];
        int side = i < 3 ? -1 : 1;
        float t = time * .55f + i * 2;
        if (!mxvk_model_params(id, i + 1, 0, 0, 0) ||
            !mxvk_model_draw(id, side * (19 + (i % 3 == 1 ? 1 : 0)),
                             4 - (i % 3) * 5 + .5f * (float)cstd_sin(t), 0,
                             t * .62f, t, .32f * side, 2.65f))
            return 0;
    }
    if (!label("3 D   /   F O U R   W A Y   A R C A D E", 640, 34, 86, 253, 212) ||
        !label("Match 3 or more in a line. Diagonals count.", 640, 278, 234, 246, 255) ||
        !label("Gravity turns clockwise after every drop.", 640, 316, 167, 202, 232))
        return 0;
    for (int n = 0; n < 3; ++n) {
        int x = 420 + 220 * n;
        int selected = difficulty == n;
        const char *mode = n == 0 ? "1  EASY" : (n == 1 ? "2  NORMAL" : "3  HARD");
        if (!rect(selected ? highlight : bar, x - 99, 391, 198, 60) ||
            !label(mode, x, 407, selected ? 3 : 205, selected ? 23 : 228, selected ? 45 : 255))
            return 0;
    }
    char line[64];
    cstd_snprintf(line, sizeof(line), "BEST  %06d", best);
    char options[96];
    const char *background = theme == 0 ? "Runway" : (theme == 1 ? "Radar" : "Quiet");
    cstd_snprintf(options, sizeof(options), "B  %s     V  %s     M  %s",
                  background, customView ? "Reset view" : (flat ? "Front" : "Tilted"), muted ? "Muted" : "Sound");
    return label("<  Choose pace  >     ENTER  Play", 640, 488, 255, 208, 107) &&
           label(line, 640, 561, 219, 241, 255) &&
           label("Drag or swipe to turn the board", 640, 605, 126, 229, 215) &&
           label(options, 640, 647, 150, 190, 222);
}

const char *direction(int side) {
    if (side == 0) return "DOWN";
    if (side == 1) return "LEFT";
    if (side == 2) return "UP";
    return "RIGHT";
}

int cornerLabels(void) {
    char line[64];
    cstd_snprintf(line, sizeof(line), "SCORE  %06d", score);
    if (!label(line, 218, 33, 89, 255, 211))
        return 0;
    cstd_snprintf(line, sizeof(line), "BEST   %06d", score > best ? score : best);
    if (!label(line, 218, 70, 197, 222, 247))
        return 0;
    cstd_snprintf(line, sizeof(line), "LV %02d   %d / 8", 1 + clears / 8, clears % 8);
    if (!label(line, 218, 108, 255, 205, 106))
        return 0;
    cstd_snprintf(line, sizeof(line), "NEXT   %s", direction((arm + 1) % 4));
    if (!label(line, 1050, 27, 164, 207, 245))
        return 0;
    cstd_snprintf(line, sizeof(line), "GRAVITY   %s", direction(arm));
    if (pulse > 0 && chain)
        cstd_snprintf(line, sizeof(line), "CHAIN x%d   +%d", chain, earned);
    return label(line, 218, 585, 91, 254, 211) &&
           label(arm % 2 ? "UP / DOWN   Move" : "LEFT / RIGHT   Move", 218, 625, 215, 234, 255) &&
           label("W   Cycle colors", 218, 661, 215, 234, 255) &&
           label("SPACE   Rotate", 1060, 585, 215, 234, 255) &&
           label("S   Hard drop", 1060, 625, 255, 211, 116) &&
           label("Drag  View   P  Pause", 1060, 661, 176, 204, 231);
}

// A turned arm can pass through any corner. Keep the readouts in two
// narrow rows above and below the fitted board during free rotation.
int viewLabels(void) {
    char line[96];
    cstd_snprintf(line, sizeof(line), "SCORE %06d    BEST %06d    LV %02d   %d/8",
                  score, score > best ? score : best, 1 + clears / 8, clears % 8);
    if (!label(line, 390, 12, 89, 255, 211))
        return 0;
    cstd_snprintf(line, sizeof(line), "NEXT  %s", direction((arm + 1) % 4));
    if (!label(line, 832, 12, 164, 207, 245))
        return 0;
    if (pulse > 0 && chain)
        cstd_snprintf(line, sizeof(line), "CHAIN x%d  +%d", chain, earned);
    else
        cstd_snprintf(line, sizeof(line), "%s  Step", direction(arm));
    return label(line, 407, 679, 255, 211, 116) &&
           label("V  Reset view     P  Pause", 785, 679, 215, 234, 255);
}

int hud(void) {
    if (!(customView ? viewLabels() : cornerLabels()))
        return 0;
    if (screen == PLAY)
        return 1;
    return rect(shade, 310, 234, 660, 252) &&
           label(screen == OVER ? "G A M E   O V E R" : "P A U S E D", 640, 264, 84, 248, 212) &&
           label(screen == OVER ? "R   Try again" : "ENTER   Resume     R   Restart", 640, 323, 255, 222, 144) &&
           label("BACKSPACE   Main menu", 640, 366, 232, 245, 255) &&
           label(muted ? "M   Sound off" : "M   Sound on", 640, 422, 157, 196, 234);
}

int draw(float time, int width, int height) {
    scale = (float)width / WIDTH;
    if (height < scale * HEIGHT)
        scale = (float)height / HEIGHT;
    offsetX = (int)((width - WIDTH * scale) / 2);
    offsetY = (int)((height - HEIGHT * scale) / 2);
    int size = (int)(24 * scale + .5f);
    if (size < 1) size = 1;
    if (fontSize != size) {
        if (!mxvk_font_default(size))
            return 0;
        fontSize = size;
    }
    float distance = 68 * height / (scale * HEIGHT);
    float glow = pulse > 0 && screen != MENU ? pulse / 650.0f : 0;
    if (!mxvk_camera(0, 0, distance, 0, 0, 0, 24, .1f, distance + 100) ||
        !mxvk_model_params(backdrop, time, screen == MENU ? -1 : -2, theme, glow) ||
        !mxvk_model_draw(backdrop, 0, 0, 0, 0, 0, 0, 1))
        return 0;
    if (screen == MENU)
        return menu(time);
    return drawBoard(time, glow) && hud();
}

int main(void) {
    if (!mxvk_open("Mutatris 3D", WIDTH, HEIGHT))
        return 1;
    if (!assets()) {
        cstd_puts("Mutatris 3D could not load the arena, blocks or UI.");
        mxvk_close();
        return 2;
    }
    loadBest();
    resetView();
    seed = (unsigned int)cstd_time();
    difficulty = 1;
    unsigned long long before = mxvk_ticks();
    int status = 0;
    float time = 0;
    while (mxvk_running()) {
        unsigned long long now = mxvk_ticks();
        int ms = now - before > 100 ? 100 : (int)(now - before);
        before = now;
        int width = mxvk_width(), height = mxvk_height();
        if (width > 0 && height > 0) {
            int key = input(ms);
            viewInput(ms, scale);
            if (mxvk_mouse_button() && screen == MENU && scale > 0) {
                float x = (mxvk_mouse_x() - offsetX) / scale;
                float y = (mxvk_mouse_y() - offsetY) / scale;
                if (y >= 391 && y < 451)
                    for (int i = 0; i < 3; ++i)
                        if (x >= 321 + 220 * i && x < 519 + 220 * i)
                            key = '1' + i;
            }
            if (key == 27 && screen == MENU)
                break;
            update(key, ms);
            if (screen != PAUSED)
                time += ms * .001f;
            if (!draw(time, width, height)) {
                status = 3;
                break;
            }
        }
        if (mxvk_present() < 0) {
            status = 4;
            break;
        }
    }
    if (status)
        cstd_puts("Mutatris 3D could not render a frame.");
    saveBest();
    if (pad)
        mxvk_gamepad_close();
    mxvk_close();
    return status;
}
