// 3D Pool, ported from Jared Bruni's MXVK examples/pool_demo (BSD-2-Clause).
using cstd;
using mxvk;

enum {
    WIDTH = 1280, HEIGHT = 720, BALLS = 16, LIMIT = 10,
    INTRO, START, GAME, SCORES,
    AIMING, CHARGING, ROLLING, PLACING, CALL, DECIDE, RESULT,
    LEFT = 0x40000050, RIGHT = 0x4000004f, UP = 0x40000052, DOWN = 0x40000051
};

const float radius = 0.18f, maxPower = 1.5f, sinkDuration = 0.45f;
const int order[BALLS] = {0, 1, 2, 3, 8, 4, 5, 6, 7, 9, 10, 11, 12, 13, 14, 15};
const float pocketX[6] = {-5.75f, 0, 5.75f, -5.75f, 0, 5.75f};
const float pocketZ[6] = {2.75f, 2.85f, 2.75f, -2.75f, -2.85f, -2.75f};
const float colors[9][3] = {
    {1, 1, 1}, {1, 0.84f, 0}, {0, 0, 0.8f}, {0.9f, 0, 0},
    {0.5f, 0, 0.5f}, {1, 0.5f, 0}, {0, 0.5f, 0}, {0.55f, 0, 0}, {0.1f, 0.1f, 0.1f}
};

struct Ball {
    float x, z, vx, vz, spin, sink;
    int pocketed;
};
struct Ball balls[BALLS];
int screen, phase, remaining, shots, chargeButton;
float cueAngle, power, elapsedPhysics, introTime;
float yaw = 0.4f, pitch = 0.744604f, zoom = 13.0f;
int felt, wood, pockets, cue, guide, deflection, background, logo, startArt, scoreArt, shade;

struct Score {
    char name[16];
    int shots;
};
struct Score scores[LIMIT];
int scoreCount, entering, nameLength, saveError;
char player[16];

enum { COMPUTER, LOCAL, PRACTICE };
enum { OPEN, SOLIDS, STRIPES, BLACK };
enum { FREE = 1, KITCHEN };
enum { BAD_BREAK, BREAK_EIGHT, FOUL_EIGHT, BREAK_FOUL, FIRST_BREAK };

struct Shot {
    int first, rail, rails, cushion[BALLS], landed[BALLS], sunk;
    int touching[BALLS];
    int crossed, kitchenFoul, target;
};
struct Shot shot;
int mode, turn, breaker, opening, hand, groups[2], wins[2], help;
int called, destination, safety, decision, choice, quietTurns;
int lag, footHits[2];
float lagPower[2];
unsigned int randomState;
float thinkTime, computerPower;
char notice[96];
int numberBall[BALLS], sphere[BALLS], accent;

float clamp(float value, float low, float high) {
    return value < low ? low : (value > high ? high : value);
}

void insertScore(const char *name, int count) {
    int slot = 0;
    while (slot < scoreCount && scores[slot].shots <= count)
        ++slot;
    if (slot >= LIMIT)
        return;
    if (scoreCount < LIMIT)
        ++scoreCount;
    for (int i = scoreCount - 1; i > slot; --i)
        scores[i] = scores[i - 1];
    scores[slot].shots = count;
    cstd_snprintf(scores[slot].name, 16, "%s", name);
}

void loadScores(void) {
    unsigned long long file = cstd_fopen("pool_scores.dat", "r");
    if (file) {
        char record[64], name[16];
        int count;
        while (scoreCount < LIMIT && cstd_fgets(record, sizeof(record), file)) {
            if (cstd_sscanf(record, "%15[A-Za-z0-9 _-]:%d", name, &count) == 2 && count > 0)
                insertScore(name, count);
        }
        cstd_fclose(file);
    }
    if (!scoreCount)
        for (int i = 1; i <= LIMIT; ++i)
            insertScore("Anonymous", i * 20);
}

void saveScore(void) {
    if (!nameLength)
        return;
    entering = 0;
    insertScore(player, shots);
    unsigned long long file = cstd_fopen("pool_scores.dat", "w");
    saveError = !file;
    if (file) {
        for (int i = 0; i < scoreCount; ++i)
            if (cstd_fprintf(file, "%s:%d\n", scores[i].name, scores[i].shots) < 0)
                saveError = 1;
        if (cstd_fclose(file) != 0)
            saveError = 1;
    }
}

void resetGame(void) {
    shots = 0;
    remaining = BALLS - 1;
    phase = AIMING;
    chargeButton = 0;
    power = 0;
    cueAngle = 0;
    elapsedPhysics = 0;
    for (int i = 0; i < BALLS; ++i) {
        balls[i].vx = 0;
        balls[i].vz = 0;
        balls[i].spin = 0;
        balls[i].sink = 0;
        balls[i].pocketed = 0;
    }
    balls[0].x = -3;
    balls[0].z = 0;
    int index = 1;
    unsigned int seed = (unsigned int)mxvk_ticks();
    float spacing = radius * 2.1f;
    for (int row = 0; row < 5; ++row) {
        for (int col = 0; col <= row; ++col) {
            int n = order[index];
            ++index;
            balls[n].x = 1.8f + row * spacing * 0.866f;
            balls[n].z = (col - row * 0.5f) * spacing;
            seed = seed * 1664525U + 1013904223U;
            balls[n].spin = (seed % 6283U) * 0.001f;
        }
    }
}

float length2d(float x, float z) {
    return (float)cstd_sqrt(x * x + z * z);
}

unsigned int randomNext(void) {
    randomState = randomState * 1664525U + 1013904223U;
    return randomState >> 8;
}

int computerTurn(void) {
    return mode == COMPUTER && turn == 1;
}

const char *playerLabel(int who) {
    if (mode == COMPUTER)
        return who ? "Computer" : "You";
    return who ? "Player 2" : "Player 1";
}

int groupOf(int n) {
    if (n == 8)
        return BLACK;
    return n < 8 ? SOLIDS : STRIPES;
}

int leftIn(int group) {
    int count = 0;
    for (int n = 1; n < BALLS; ++n)
        if (!balls[n].pocketed && groupOf(n) == group)
            ++count;
    return count;
}

int targetGroup(void) {
    int group = groups[turn];
    if (!group)
        return OPEN;
    return leftIn(group) ? group : BLACK;
}

int legalTarget(int n, int group) {
    if (!n)
        return 0;
    if (group == OPEN)
        return n != 8;
    return groupOf(n) == group;
}

int callable(int n) {
    if (n < 1 || n >= BALLS || balls[n].pocketed)
        return 0;
    int group = targetGroup();
    if (!group && n == 8)
        return !leftIn(SOLIDS) || !leftIn(STRIPES);
    return legalTarget(n, group);
}

int validCue(float x, float z) {
    if (x < -5.82f || x > 5.82f || z < -2.82f || z > 2.82f || (hand == KITCHEN && x >= -3))
        return 0;
    for (int i = 1; i < BALLS; ++i)
        if (!balls[i].pocketed && length2d(x - balls[i].x, z - balls[i].z) < 0.361f)
            return 0;
    for (int p = 0; p < 6; ++p)
        if (length2d(x - pocketX[p], z - pocketZ[p]) < 0.26f)
            return 0;
    return 1;
}

void putCue(float x, float z) {
    balls[0].pocketed = 0;
    balls[0].sink = 0;
    balls[0].x = x;
    balls[0].z = z;
    balls[0].vx = 0;
    balls[0].vz = 0;
}

void giveHand(int area) {
    hand = area;
    phase = PLACING;
    for (int i = 0; i < 30; ++i) {
        float x = -3.6f - (i / 10) * 0.6f;
        float z = ((i + 5) % 10 - 5) * 0.5f;
        if (validCue(x, z)) {
            putCue(x, z);
            return;
        }
    }
}

// Find the closest unobstructed point on the long string, foot side first.
void spot(int n) {
    for (int direction = 1; direction >= -1; direction -= 2) {
        float x = 3;
        for (int pass = 0; pass < BALLS; ++pass) {
            int blocked = 0;
            for (int i = 0; i < BALLS; ++i) {
                if (i != n && !balls[i].pocketed) {
                    float d = i == 0 ? 0.362f : 0.3601f;
                    float z = balls[i].z;
                    if (length2d(x - balls[i].x, z) < d) {
                        x = balls[i].x + direction * ((float)cstd_sqrt(d * d - z * z) + 0.0001f);
                        blocked = 1;
                    }
                }
            }
            if (!blocked && x >= -5.82f && x <= 5.82f) {
                if (balls[n].pocketed)
                    ++remaining;
                balls[n].pocketed = 0;
                balls[n].sink = 0;
                balls[n].x = x;
                balls[n].z = 0;
                return;
            }
        }
    }
}

void newRack(int who) {
    resetGame();
    lag = 0;
    breaker = who;
    turn = who;
    opening = 1;
    quietTurns = 0;
    groups[0] = 0;
    groups[1] = 0;
    called = 0;
    safety = 0;
    thinkTime = 0;
    notice[0] = 0;
    // Reserve one random solid and one random stripe for the rear corners.
    // Shuffle the other twelve balls around the fixed center eight.
    int rack[16];
    int corner = 1 + randomNext() % 7;
    int other = 9 + randomNext() % 7;
    int count = 0;
    for (int i = 1; i < BALLS; ++i) {
        if (i != 8 && i != corner && i != other) {
            ++count;
            rack[count] = i;
        }
    }
    for (int i = count; i > 1; --i) {
        int j = 1 + randomNext() % i;
        int tmp = rack[i];
        rack[i] = rack[j];
        rack[j] = tmp;
    }
    if (randomNext() % 2) {
        int tmp = corner;
        corner = other;
        other = tmp;
    }
    int index = 1;
    for (int row = 0; row < 5; ++row) {
        for (int col = 0; col <= row; ++col) {
            int n;
            if (row == 2 && col == 1)
                n = 8;
            else if (row == 4 && col == 0)
                n = corner;
            else if (row == 4 && col == 4)
                n = other;
            else {
                n = rack[index];
                ++index;
            }
            balls[n].x = 3 + row * 0.3601f * 0.8660254f;
            balls[n].z = (col - row * 0.5f) * 0.3601f;
        }
    }
    giveHand(KITCHEN);
}

void startLag(void) {
    resetGame();
    turn = 0;
    opening = 0;
    lag = 1;
    hand = 0;
    called = 0;
    safety = 0;
    groups[0] = 0;
    groups[1] = 0;
    notice[0] = 0;
    for (int i = 0; i < BALLS; ++i) {
        balls[i].x = -3.1f;
        balls[i].z = i ? -1.25f : 1.25f;
        balls[i].pocketed = i > 1;
        balls[i].sink = i > 1 ? 1 : 0;
    }
    footHits[0] = 0;
    footHits[1] = 0;
}

void ask(int kind) {
    phase = DECIDE;
    decision = kind;
    choice = 0;
    thinkTime = 0;
}

void finishLag(void) {
    int good0 = footHits[0] == 1, good1 = footHits[1] == 1;
    float delta = balls[0].x - balls[1].x;
    if ((!good0 && !good1) || (good0 && good1 && delta > -0.01f && delta < 0.01f)) {
        startLag();
        cstd_snprintf(notice, 96, "No winner. Lag again.");
        return;
    }
    turn = !good0 || (good1 && delta > 0);
    cstd_snprintf(notice, 96, "Lag winner: %s", playerLabel(turn));
    ask(FIRST_BREAK);
}

int railMask(struct Ball *ball) {
    return (ball->x <= -5.82f) | ((ball->x >= 5.82f) << 1) |
           ((ball->z <= -2.82f) << 2) | ((ball->z >= 2.82f) << 3);
}

void startShot(void) {
    shot.first = 0;
    shot.rail = 0;
    shot.rails = 0;
    shot.sunk = 0;
    shot.crossed = 0;
    shot.kitchenFoul = 0;
    shot.target = targetGroup();
    if (!shot.target && called == 8 && !safety)
        shot.target = BLACK;
    for (int i = 0; i < BALLS; ++i) {
        shot.landed[i] = 0;
        shot.cushion[i] = 0;
        shot.touching[i] = railMask(&balls[i]);
    }
    elapsedPhysics = 0;
    notice[0] = 0;
}

void nextShot(int area) {
    opening = 0;
    safety = 0;
    called = 0;
    destination = 0;
    thinkTime = 0;
    hand = area;
    if (area)
        giveHand(area);
    else
        phase = CALL;
}

int options(void) {
    if (decision == BAD_BREAK)
        return 3;
    return 2;
}

void decide(int option) {
    if (decision == FIRST_BREAK) {
        newRack(option ? 1 - turn : turn);
    } else if (decision == BREAK_FOUL) {
        nextShot(option ? 0 : KITCHEN);
    } else if (option) {
        newRack(option == 2 ? 1 - turn : turn);
    } else {
        if (decision == BREAK_EIGHT || decision == FOUL_EIGHT)
            spot(8);
        nextShot(decision == FOUL_EIGHT || balls[0].pocketed ? KITCHEN : 0);
    }
}

void finishBreak(void) {
    int foul = balls[0].pocketed || !shot.first || shot.kitchenFoul;
    if (shot.landed[8]) {
        if (foul)
            turn = 1 - turn;
        cstd_snprintf(notice, 96, "%s", foul ? "8 on a foul break" : "8 on the break");
        ask(foul ? FOUL_EIGHT : BREAK_EIGHT);
    } else if (!shot.sunk && shot.rails < 4) {
        turn = 1 - turn;
        cstd_snprintf(notice, 96, "Illegal break: %d of 4 balls reached a rail", shot.rails);
        ask(BAD_BREAK);
    } else if (foul) {
        turn = 1 - turn;
        cstd_snprintf(notice, 96, "Break foul: cue in hand behind the line");
        if (balls[0].pocketed)
            nextShot(KITCHEN);
        else
            ask(BREAK_FOUL);
    } else {
        if (!shot.sunk)
            turn = 1 - turn;
        cstd_snprintf(notice, 96, "%s", shot.sunk ? "Legal break. Shoot again." : "Dry break. Turn passes.");
        nextShot(0);
    }
}

void finishShot(void) {
    if (lag) {
        finishLag();
        return;
    }
    if (opening) {
        finishBreak();
        return;
    }
    const char *reason = "";
    if (balls[0].pocketed)
        reason = "Scratch";
    else if (!shot.first)
        reason = "No object ball hit";
    else if (shot.kitchenFoul)
        reason = "Head string not crossed";
    else if (!legalTarget(shot.first, shot.target))
        reason = "Wrong first ball";
    else if (!shot.sunk && !shot.rail)
        reason = "No rail after contact";
    int foul = reason[0] != 0;
    int made = !safety && called && shot.landed[called] == destination + 1;
    if (shot.landed[8]) {
        if (foul || shot.target != BLACK || called != 8 || !made) {
            turn = 1 - turn;
            if (!foul)
                reason = shot.target != BLACK ? "Early 8" : "8 in an uncalled pocket";
        } else
            reason = "8 in the called pocket";
        ++wins[turn];
        cstd_snprintf(notice, 96, "%s", reason);
        phase = RESULT;
        return;
    }
    if (shot.sunk)
        quietTurns = 0;
    else
        ++quietTurns;
    if (quietTurns >= 12) {
        newRack(breaker);
        cstd_snprintf(notice, 96, "Stalemate. Original player breaks again.");
        return;
    }
    if (foul) {
        turn = 1 - turn;
        cstd_snprintf(notice, 96, "%s. Ball in hand.", reason);
        nextShot(FREE);
    } else if (made) {
        if (!groups[turn]) {
            groups[turn] = groupOf(called);
            groups[1 - turn] = 3 - groups[turn];
        }
        cstd_snprintf(notice, 96, "Made the %d. Shoot again.", called);
        nextShot(0);
    } else {
        turn = 1 - turn;
        cstd_snprintf(notice, 96, "%s", safety ? "Safety. Turn passes." : "Missed call. Turn passes.");
        nextShot(0);
    }
    if (quietTurns >= 6)
        cstd_snprintf(notice, 96, "%s   /   %d turns until stalemate", foul ? reason : "No pot", 12 - quietTurns);
}

void shoot(void) {
    if (mode != PRACTICE)
        startShot();
    if (lag) {
        lagPower[turn] = power * 0.55f;
        power = 0;
        chargeButton = 0;
        if (!turn && mode == LOCAL) {
            turn = 1;
            phase = AIMING;
            return;
        }
        if (mode == COMPUTER)
            lagPower[1] = 0.46f + (randomNext() % 125) * 0.001f;
        balls[0].vx = lagPower[0];
        balls[1].vx = lagPower[1];
        phase = ROLLING;
        return;
    }
    float angle = mode == PRACTICE ? cueAngle + yaw : cueAngle;
    float speed = mode == PRACTICE ? power : power * (opening ? 0.92f : 0.4f);
    balls[0].vx = (float)cstd_cos(angle) * speed;
    balls[0].vz = (float)cstd_sin(angle) * speed;
    ++shots;
    phase = ROLLING;
    power = 0;
    chargeButton = 0;
}

void collide(int i, int j) {
    struct Ball *a = &balls[i], *b = &balls[j];
    float x = b->x - a->x, z = b->z - a->z;
    float d2 = x * x + z * z;
    if (d2 >= 4 * radius * radius || d2 <= 0.00000001f)
        return;
    float distance = (float)cstd_sqrt(d2);
    x /= distance;
    z /= distance;
    float offset = radius - distance * 0.5f;
    a->x -= x * offset;
    a->z -= z * offset;
    b->x += x * offset;
    b->z += z * offset;
    float speed = (a->vx - b->vx) * x + (a->vz - b->vz) * z;
    if (speed > 0) {
        if (mode != PRACTICE && !i && !shot.first) {
            shot.first = j;
            shot.kitchenFoul = hand == KITCHEN && !shot.crossed && b->x < -3;
        }
        a->vx -= x * speed;
        a->vz -= z * speed;
        b->vx += x * speed;
        b->vz += z * speed;
    }
}

void railAndPocket(struct Ball *ball, int index, float friction) {
    float edgeX = 6 - radius, edgeZ = 3 - radius;
    // A ball already frozen to a cushion must leave it before it can count.
    int mask = mode == PRACTICE ? 0 : railMask(ball);
    int contact = mask & ~shot.touching[index];
    shot.touching[index] = mask;
    if (contact) {
        if (lag && index < 2 && (contact & 2))
            ++footHits[index];
        if (shot.first)
            shot.rail = 1;
        if (index && !shot.cushion[index]) {
            shot.cushion[index] = 1;
            ++shot.rails;
        }
    }
    if (ball->x < -edgeX || ball->x > edgeX) {
        ball->x = clamp(ball->x, -edgeX, edgeX);
        ball->vx *= -0.8f;
    }
    if (ball->z < -edgeZ || ball->z > edgeZ) {
        ball->z = clamp(ball->z, -edgeZ, edgeZ);
        ball->vz *= -0.8f;
    }
    for (int p = 0; p < 6; ++p) {
        float x = ball->x - pocketX[p], z = ball->z - pocketZ[p];
        if (x * x + z * z < 0.25f * 0.25f) {
            ball->pocketed = 1;
            ball->x = pocketX[p];
            ball->z = pocketZ[p];
            ball->vx = 0;
            ball->vz = 0;
            if (index) {
                --remaining;
                ++shot.sunk;
                shot.landed[index] = p + 1;
            }
            return;
        }
    }
    ball->vx *= friction;
    ball->vz *= friction;
    if (ball->vx * ball->vx + ball->vz * ball->vz < 0.000001f) {
        ball->vx = 0;
        ball->vz = 0;
    }
}

// Velocities and friction in pool_demo are per frame at 60 Hz. Keep that
// cadence independent of the browser frame rate, subdividing fast shots.
void physicsTick(void) {
    float fastest = 0;
    for (int i = 0; i < BALLS; ++i) {
        float speed = balls[i].vx * balls[i].vx + balls[i].vz * balls[i].vz;
        if (speed > fastest)
            fastest = speed;
    }
    int steps = (int)cstd_ceil(cstd_sqrt(fastest) / (radius * 0.75f));
    if (steps < 8)
        steps = 8;
    // Match cloth lets soft positional shots stop within one table length.
    float friction = (float)cstd_pow(mode == PRACTICE ? 0.9988f : 0.994f, 4.0f / steps);
    for (int step = 0; step < steps; ++step) {
        for (int i = 0; i < BALLS; ++i) {
            if (!balls[i].pocketed) {
                balls[i].x += balls[i].vx / steps;
                balls[i].z += balls[i].vz / steps;
            }
        }
        if (hand == KITCHEN && balls[0].x >= -3)
            shot.crossed = 1;
        for (int i = 0; i < BALLS; ++i) {
            if (!balls[i].pocketed)
                for (int j = i + 1; j < BALLS; ++j)
                    if (!balls[j].pocketed)
                        collide(i, j);
        }
        for (int i = 0; i < BALLS; ++i)
            if (!balls[i].pocketed)
                railAndPocket(&balls[i], i, friction);
    }
    int moving = 0;
    for (int i = 0; i < BALLS; ++i) {
        if (balls[i].pocketed && balls[i].sink < sinkDuration) {
            balls[i].sink += 1.0f / 60;
            moving = 1;
        } else if (balls[i].vx != 0 || balls[i].vz != 0) {
            float speed = balls[i].vx * balls[i].vx + balls[i].vz * balls[i].vz;
            balls[i].spin += (float)cstd_sqrt(speed) * 5 / 60;
            moving = 1;
        }
    }
    if (moving)
        return;
    if (mode != PRACTICE) {
        finishShot();
        return;
    }
    phase = AIMING;
    if (!remaining) {
        screen = SCORES;
        nameLength = 0;
        player[0] = 0;
        entering = scoreCount < LIMIT || shots < scores[LIMIT - 1].shots;
    } else if (balls[0].pocketed) {
        phase = PLACING;
        balls[0].pocketed = 0;
        balls[0].sink = 0;
        balls[0].x = -3;
        balls[0].z = 0;
    }
}

int canPlace(void) {
    for (int i = 1; i < BALLS; ++i) {
        float x = balls[0].x - balls[i].x, z = balls[0].z - balls[i].z;
        if (!balls[i].pocketed && x * x + z * z < 0.45f * 0.45f)
            return 0;
    }
    return 1;
}

void moveCue(float right, float down) {
    float c = (float)cstd_cos(yaw), s = (float)cstd_sin(yaw);
    balls[0].x += right * c + down * s;
    balls[0].z += down * c - right * s;
}

// The UI and input use the original 1280 x 720 layout. MXVK draws in
// framebuffer pixels and sets the 3D aspect ratio from the current extent.
int viewWidth, viewHeight, fontSize;
float scaleX, scaleY, uiScale, focalX, focalY, cameraFov;
float lastX, lastY;

int resizeView(int width, int height) {
    if (width <= 0 || height <= 0)
        return 0;
    if (width == viewWidth && height == viewHeight)
        return 1;
    viewWidth = width;
    viewHeight = height;
    scaleX = (float)width / WIDTH;
    scaleY = (float)height / HEIGHT;
    uiScale = scaleX < scaleY ? scaleX : scaleY;
    // Keep the vertical 45-degree view on wide displays. Widen it on
    // narrow displays so the table still fits without changing user zoom.
    float focal = HEIGHT * 0.5f * uiScale / 0.41421356f;
    focalX = focal / scaleX;
    focalY = focal / scaleY;
    cameraFov = scaleX < scaleY ? 114.59156f * (float)cstd_atan2(height * 0.5f, focal) : 45;
    // Rebase the next drag so resizing cannot turn the cue or camera.
    lastX = 0;
    lastY = 0;
    return 1;
}

// Intersect the touch ray with the felt using the same projection as drawTable.
void touchAim(float px, float py) {
    float sx = (px - WIDTH * 0.5f) / focalX;
    float sy = (py - HEIGHT * 0.5f) / focalY;
    float sp = (float)cstd_sin(pitch), cp = (float)cstd_cos(pitch);
    float divisor = sp + sy * cp;
    if (divisor <= 0.0001f)
        return;
    float scale = zoom * 1.359411f / divisor;
    float right = sx * scale * sp, down = sy * scale;
    float c = (float)cstd_cos(yaw), s = (float)cstd_sin(yaw);
    float x = right * c + down * s, z = down * c - right * s;
    if (phase == PLACING) {
        balls[0].x = x;
        balls[0].z = z;
    } else {
        x -= balls[0].x;
        z -= balls[0].z;
        if (x * x + z * z > 0.00001f)
            cueAngle = (float)cstd_atan2(z, x) - (mode == PRACTICE ? yaw : 0);
    }
}

float axis(int index) {
    float value = mxvk_gamepad_axis(index) / 32767.0f;
    return value < -0.15f || value > 0.15f ? value : 0;
}

enum { MOUSE = 1, TOUCH, SPACE, SOUTH, EAST };
int pad, prevPad, prevMouse, prevSpace, placingPointer, prevRotate;

// Estimate direct pots by placing a virtual cue ball two radii behind
// the object ball. Both legs must clear the other balls by a diameter.
int clearPath(float x, float z, float endX, float endZ, int skip) {
    float dx = endX - x, dz = endZ - z;
    float len = dx * dx + dz * dz;
    if (len < 0.00001f)
        return 0;
    for (int i = 1; i < BALLS; ++i) {
        if (i != skip && !balls[i].pocketed) {
            float ax = balls[i].x - x, az = balls[i].z - z;
            float t = clamp((ax * dx + az * dz) / len, 0, 1);
            ax -= t * dx;
            az -= t * dz;
            if (ax * ax + az * az < 0.36f * 0.36f)
                return 0;
        }
    }
    return 1;
}

float contactX, contactZ, pathX, pathZ;
float contactPoint(int n, int p) {
    float x = balls[n].x, z = balls[n].z;
    float dist = length2d(pocketX[p] - x, pocketZ[p] - z);
    pathX = (pocketX[p] - x) / dist;
    pathZ = (pocketZ[p] - z) / dist;
    contactX = x - 2 * radius * pathX;
    contactZ = z - 2 * radius * pathZ;
    return dist;
}

void aimAt(float x, float z) {
    cueAngle = (float)cstd_atan2(z - balls[0].z, x - balls[0].x);
}

void plan(int place) {
    float best = 1000;
    float sourceX = balls[0].x, sourceZ = balls[0].z;
    int direct = 0;
    called = 0;
    destination = 0;
    for (int n = 1; n < BALLS; ++n) {
        if (!callable(n))
            continue;
        float x = balls[n].x, z = balls[n].z;
        if (!called)
            called = n;
        if (hand == KITCHEN && x < -3)
            continue;
        float distance = length2d(x - balls[0].x, z - balls[0].z);
        if (100 + distance < best && clearPath(balls[0].x, balls[0].z, x, z, n)) {
            called = n;
            best = 100 + distance;
        }
        for (int p = 0; p < 6; ++p) {
            float travel = contactPoint(n, p);
            if (contactX < -5.82f || contactX > 5.82f || contactZ < -2.82f || contactZ > 2.82f ||
                !clearPath(x, z, pocketX[p], pocketZ[p], n))
                continue;
            float cx = balls[0].x, cz = balls[0].z;
            if (place && validCue(contactX - pathX, contactZ - pathZ)) {
                cx = contactX - pathX;
                cz = contactZ - pathZ;
            }
            float dx = contactX - cx, dz = contactZ - cz;
            float approach = length2d(dx, dz);
            if (approach < 0.01f)
                continue;
            float cut = (dx * pathX + dz * pathZ) / approach;
            if (cut < 0.32f || !clearPath(cx, cz, contactX, contactZ, n))
                continue;
            float cost = approach + travel / cut + (1 - cut) * 6;
            if (cost < best && cost < 20) {
                best = cost;
                sourceX = cx;
                sourceZ = cz;
                called = n;
                destination = p;
                direct = 1;
            }
        }
    }
    if (direct) {
        if (place)
            putCue(sourceX, sourceZ);
        contactPoint(called, destination);
        aimAt(contactX, contactZ);
        computerPower = clamp(0.22f + best * 0.064f, 0.35f, 1.45f);
    } else {
        float closest = 100;
        for (int p = 0; p < 6; ++p) {
            float d = contactPoint(called, p);
            if (d < closest) {
                closest = d;
                destination = p;
            }
        }
        aimAt(balls[called].x, balls[called].z);
        computerPower = 0.92f;
        if (computerTurn()) {
            safety = called != 8;
            // Try one cushion when no legal object is visible.
            if (best >= 1000) {
                for (int n = 1; n < BALLS; ++n) {
                    if (!callable(n))
                        continue;
                    for (int edge = 0; edge < 4; ++edge) {
                        float tx = balls[n].x, tz = balls[n].z;
                        float x = balls[0].x, z = balls[0].z;
                        float rail = edge % 2 ? 1 : -1;
                        float rx = rail * 5.82f, rz = rail * 2.82f;
                        if (edge < 2)
                            rx = x + (tx - x) * (rz - z) / (2 * rz - z - tz);
                        else
                            rz = z + (tz - z) * (rx - x) / (2 * rx - x - tx);
                        if (clearPath(x, z, rx, rz, 0) && clearPath(rx, rz, tx, tz, n)) {
                            aimAt(rx, rz);
                            called = n;
                            safety = n != 8;
                            return;
                        }
                    }
                }
            }
        }
    }
}

void confirmCue(void) {
    if (opening) {
        phase = AIMING;
        aimAt(3, 0);
    } else {
        phase = CALL;
        called = 0;
    }
}

int nearestKitchenBall(void) {
    int best = 0;
    for (int i = 1; i < BALLS; ++i) {
        if (callable(i)) {
            if (balls[i].x >= -3)
                return 0;
            if (!best || balls[i].x > balls[best].x)
                best = i;
        }
    }
    return best;
}

void computer(float dt) {
    thinkTime += dt;
    if (phase == DECIDE) {
        if (thinkTime >= 1.7f)
            decide(decision == BAD_BREAK ? 1 : 0);
        return;
    }
    if (phase == CALL || phase == PLACING) {
        if (thinkTime < 0.8f)
            return;
        if (opening) {
            putCue(-3.6f, ((int)(randomNext() % 11) - 5) * 0.06f);
            aimAt(3, 0);
            computerPower = 1.4f;
        } else {
            int nearest = hand == KITCHEN ? nearestKitchenBall() : 0;
            if (nearest)
                spot(nearest);
            plan(phase == PLACING);
            cueAngle += ((int)(randomNext() % 201) - 100) * 0.000075f;
        }
        phase = AIMING;
        thinkTime = 0;
    } else if (phase == AIMING && thinkTime >= 0.85f) {
        phase = CHARGING;
        power = 0;
    } else if (phase == CHARGING) {
        power = clamp(power + dt * 1.6f, 0, computerPower);
        if (power >= computerPower)
            shoot();
    }
}

// Project a point through the same camera for selection and pocket markers.
float pixelX, pixelY;
int project(float x, float height, float z) {
    float c = (float)cstd_cos(yaw), s = (float)cstd_sin(yaw);
    float sp = (float)cstd_sin(pitch), cp = (float)cstd_cos(pitch);
    float forward = x * s + z * c;
    float depth = zoom * 1.359411f - forward * cp - height * sp;
    if (depth < 0.1f)
        return 0;
    pixelX = WIDTH * 0.5f + (x * c - z * s) * focalX / depth;
    pixelY = HEIGHT * 0.5f + (forward * sp - height * cp) * focalY / depth;
    return pixelX > 0 && pixelX < WIDTH && pixelY > 0 && pixelY < HEIGHT;
}

void cycleBall(int direction) {
    for (int k = 0; k < 15; ++k) {
        called = (called + direction + 14) % 15 + 1;
        if (callable(called))
            return;
    }
}

void callInput(int key, int pressed, int pushed, float x, float y) {
    if (!called)
        plan(0);
    if (pressed && y >= 640) {
        if (x < 320)
            key = 'b';
        else if (x < 640)
            key = 'p';
        else if (x < 960)
            key = 'f';
        else
            key = 13;
    } else if (pressed) {
        float nearest = 32;
        for (int p = 0; p < 6; ++p) {
            if (project(pocketX[p], 0, pocketZ[p])) {
                float d = length2d(pixelX - x, pixelY - y);
                if (d < nearest) {
                    destination = p;
                    nearest = d;
                }
            }
        }
        for (int n = 1; n < BALLS; ++n) {
            if (callable(n) && project(balls[n].x, radius, balls[n].z)) {
                float d = length2d(pixelX - x, pixelY - y);
                if (d < nearest) {
                    called = n;
                    nearest = d;
                }
            }
        }
    }
    if (key == 'b' || key == RIGHT || (pushed & 4))
        cycleBall(1);
    if (key == LEFT)
        cycleBall(-1);
    if (key == 'p' || (pushed & 8))
        destination = (destination + 1) % 6;
    if (key >= '1' && key <= '6')
        destination = key - '1';
    if (key == 13 || key == 'f' || (pushed & 3)) {
        safety = key == 'f' || (pushed & 2);
        phase = AIMING;
        aimAt(balls[called].x, balls[called].z);
    }
}

void charge(float dt, int key, int pressed, int held, int buttons, int pushed) {
    int space = mxvk_key_down(32);
    if (phase == AIMING) {
        if (pressed)
            chargeButton = pressed;
        else if ((space && !prevSpace) || key == 32)
            chargeButton = SPACE;
        else if (pushed & 3)
            chargeButton = (pushed & 1) ? SOUTH : EAST;
        if (chargeButton)
            phase = CHARGING;
    }
    if (phase == CHARGING) {
        power = clamp(power + maxPower * 0.8f * dt, 0, maxPower);
        if ((chargeButton == SPACE && !space) ||
            (chargeButton == SOUTH && !(buttons & 1)) ||
            (chargeButton == EAST && !(buttons & 2)) ||
            (chargeButton <= TOUCH && held != chargeButton))
            shoot();
    }
}

void startGame(int withLag) {
    screen = GAME;
    help = 0;
    placingPointer = 0;
    wins[0] = 0;
    wins[1] = 0;
    if (mode == PRACTICE) {
        zoom = 13;
        pitch = 0.744604f;
        yaw = 0.4f;
        hand = 0;
        lag = 0;
        opening = 0;
        resetGame();
        return;
    }
    zoom = 10.2f;
    pitch = 1.04f;
    yaw = 0;
    randomState = (unsigned int)mxvk_ticks();
    if (withLag)
        startLag();
    else
        newRack(0);
}

void matchInput(float dt, int key, int pressed, int held, int buttons, int pushed, float x, float y,
                float dx, float dy, int rotate, int cancel) {
    if (phase == RESULT) {
        if (key == 13 || (pushed & 65) || (pressed && x < 800))
            newRack(1 - breaker);
        else if (pressed || key == 'm')
            screen = START;
        return;
    }
    if (computerTurn()) {
        computer(dt);
        return;
    }
    if (phase == DECIDE) {
        int count = options();
        if (key == LEFT || (pushed & 4))
            choice = (choice + count - 1) % count;
        if (key == RIGHT || (pushed & 8))
            choice = (choice + 1) % count;
        if (pressed && y >= 640)
            key = '1' + (int)(x * count / WIDTH);
        if (key >= '1' && key < '1' + count)
            decide(key - '1');
        else if (key == 13 || (pushed & 65))
            decide(choice);
        return;
    }
    if (cancel) {
        placingPointer = 0;
        if (phase == CHARGING)
            phase = AIMING;
        chargeButton = 0;
        power = 0;
        return;
    }
    if (phase == CALL) {
        if (hand && (key == 'g' || (pushed & 64) || (pressed && y < 85))) {
            phase = PLACING;
            return;
        }
        callInput(key, pressed, pushed, x, y);
        return;
    }
    int touch = held == TOUCH || pressed == TOUCH || prevMouse == TOUCH;
    float horizontal = mxvk_key_down(RIGHT) - mxvk_key_down(LEFT) + axis(0);
    float vertical = mxvk_key_down(DOWN) - mxvk_key_down(UP) + axis(1);
    if (phase == PLACING) {
        int nearest = hand == KITCHEN && !opening ? nearestKitchenBall() : 0;
        if (nearest && (key == 't' || (pushed & 4) || (pressed && y >= 640 && x < 640))) {
            spot(nearest);
            return;
        }
        int confirm = pressed && y >= 640;
        if (touch && !confirm && (pressed || placingPointer))
            touchAim(x, y);
        moveCue(horizontal * 3 * dt, vertical * 3 * dt);
        if (!touch && !rotate && held && y < 640)
            moveCue(dx * 0.014f, dy * 0.014f);
        balls[0].x = clamp(balls[0].x, -5.82f, hand == KITCHEN ? -3.01f : 5.82f);
        balls[0].z = clamp(balls[0].z, -2.82f, 2.82f);
        if (pressed)
            placingPointer = 1;
        if (key == 13 || (pushed & 3) || confirm || (placingPointer && !held)) {
            placingPointer = 0;
            if (validCue(balls[0].x, balls[0].z))
                confirmCue();
        }
        return;
    }
    if (phase == AIMING && !lag) {
        if (pressed && y >= 640 && x < 900) {
            if (x < 300)
                key = 'g';
            else if (x < 600)
                key = 'c';
            else
                key = 'h';
            pressed = 0;
        }
        if (hand && (key == 'g' || (pushed & 8))) {
            phase = PLACING;
            return;
        }
        if (!opening && (key == 'c' || (pushed & 4))) {
            phase = CALL;
            safety = 0;
            return;
        }
        if (key == 'h' || (pushed & 64)) {
            if (opening)
                aimAt(3, 0);
            else if (!safety) {
                contactPoint(called, destination);
                aimAt(contactX, contactZ);
            }
            return;
        }
    }
    if (!lag) {
        cueAngle += (horizontal * 1.15f + vertical * 0.085f) * dt;
        if (!rotate && !touch && y < 594 && lastY < 594)
            cueAngle += dx * (held ? 0.002f : 0.008f);
        if (touch && y < 640 && (pressed || chargeButton == TOUCH))
            touchAim(x, y);
    }
    charge(dt, key, pressed, held, buttons, pushed);
}

void play(float dt, int key, int pressed, int held, int buttons, int pushed,
          float x, float y, float wheel) {
    float dx = x - lastX, dy = y - lastY;
    int rotate = mxvk_mouse_button_down(3);
    int cancel = mxvk_mouse_button_down(4);
    int touch = held == TOUCH || pressed == TOUCH || prevMouse == TOUCH;
    if (mode == PRACTICE && (key == 'r' || key == 'R')) {
        resetGame();
        placingPointer = 0;
        return;
    }
    // A click or the first motion after keyboard navigation establishes
    // the pointer origin. Don't turn an initial absolute position into a drag.
    if (pressed || (lastX == 0 && lastY == 0) || rotate != prevRotate) {
        dx = 0;
        dy = 0;
    }
    prevRotate = rotate;
    if (rotate) {
        yaw += dx * 0.01f;
        pitch = clamp(pitch - dy * 0.006f, 0.3f, 1.25f);
    }
    yaw += dt * (1.2f * (mxvk_key_down('s') - mxvk_key_down('a')) + 1.5f * axis(2));
    zoom += dt * 5 * (mxvk_key_down('e') - mxvk_key_down('w') + axis(3));
    zoom = clamp(zoom - wheel * 1.2f, 5, 25);
    if (phase == ROLLING) {
        elapsedPhysics += dt;
        while (elapsedPhysics >= 1.0f / 60 && phase == ROLLING) {
            elapsedPhysics -= 1.0f / 60;
            physicsTick();
        }
        return;
    }
    if (mode != PRACTICE) {
        matchInput(dt, key, pressed, held, buttons, pushed, x, y, dx, dy, rotate, cancel);
        return;
    }
    if (cancel) {
        placingPointer = 0;
        phase = phase == CHARGING ? AIMING : phase;
        chargeButton = 0;
        power = 0;
        return;
    }
    float horizontal = mxvk_key_down(RIGHT) - mxvk_key_down(LEFT) + axis(0);
    if (touch)
        touchAim(x, y);
    if (phase == PLACING) {
        float vertical = mxvk_key_down(DOWN) - mxvk_key_down(UP) + axis(1);
        moveCue(horizontal * 3 * dt, vertical * 3 * dt);
        if (!touch && !rotate)
            moveCue(dx * 0.02f, dy * 0.02f);
        balls[0].x = clamp(balls[0].x, -5.72f, 5.72f);
        balls[0].z = clamp(balls[0].z, -2.72f, 2.72f);
        if (pressed)
            placingPointer = 1;
        if (key == 13 || (pushed & 3) || (placingPointer && !held)) {
            placingPointer = 0;
            if (canPlace())
                phase = AIMING;
        }
        return;
    }

    cueAngle += horizontal * 1.5f * dt;
    if (!rotate && !touch)
        cueAngle += dx * 0.012f;
    charge(dt, key, pressed, held, buttons, pushed);
}

void scoresInput(int key, int pressed, int pushed, int x, int y) {
    if (!entering) {
        if (key == 13 || (pushed & 67) || pressed) {
            screen = INTRO;
            introTime = 0;
        }
        return;
    }
    if (pressed && y >= 592)
        key = x < WIDTH / 2 ? 13 : 8;
    if (pressed && x >= 820 && x < 1180 && y >= 160 && y < 460) {
        const char *keys = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
        key = keys[((y - 160) / 50) * 6 + (x - 820) / 60];
    }
    if (key == 13)
        saveScore();
    else if (key == 8 && nameLength)
        --nameLength;
    else if (nameLength < 15 && ((key >= 'a' && key <= 'z') ||
             (key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9') ||
             key == ' ' || key == '_' || key == '-')) {
        player[nameLength] = (char)key;
        ++nameLength;
    }
    player[nameLength] = 0;
}

void update(float dt) {
    if (!pad && mxvk_gamepads() > 0)
        pad = mxvk_gamepad_open(0);
    if (pad && !mxvk_gamepads()) {
        mxvk_gamepad_close();
        pad = 0;
    }
    int buttons = 0;
    if (pad)
        for (int i = 0; i <= 6; ++i)
            if (mxvk_gamepad_button(i))
                buttons |= 1 << i;
    int pushed = buttons & ~prevPad;
    int key = mxvk_key();
    int pressed = mxvk_mouse_button();
    int held = mxvk_mouse_button_down(1) ? MOUSE : (mxvk_mouse_button_down(2) ? TOUCH : 0);
    float x = mxvk_mouse_x() / scaleX, y = mxvk_mouse_y() / scaleY;
    float wheel = mxvk_mouse_wheel_y();

    int toolbar = screen == GAME && mode != PRACTICE && pressed && y < 75;
    if (help) {
        if (pressed || pushed || key == 27 || key == 13 || key == '?' || key == 'i')
            help = 0;
    } else if (screen == GAME && mode != PRACTICE &&
               (key == '?' || key == 'i' || (pushed & 32) || (toolbar && x >= 1080 && x < 1182))) {
        help = 1;
        if (!computerTurn() && phase == CHARGING) {
            phase = AIMING;
            chargeButton = 0;
            power = 0;
        }
        placingPointer = 0;
    } else if (key == 27 || (pushed & 16) || (toolbar && x > 982 && x < 1080)) {
        entering = 0;
        introTime = 0;
        screen = screen == GAME ? START : INTRO;
    } else if (screen == INTRO) {
        introTime += dt;
        if (introTime >= 5 || pressed || (pushed & 65) || key == 13)
            screen = START;
    } else if (screen == START) {
        if (pressed && y >= 640) {
            if (x < 900)
                key = '1' + (int)(x / 300);
            else if (x < 1050)
                key = 'l';
            else
                key = 32;
        }
        if (key >= '1' && key <= '3')
            mode = key - '1';
        else if (key == LEFT || (pushed & 4))
            mode = (mode + 2) % 3;
        else if (key == RIGHT || (pushed & 2))
            mode = (mode + 1) % 3;
        else if (key == 'l' && mode != PRACTICE)
            startGame(1);
        else if (key == 13 || (pushed & 65) || (pressed && y >= 471 && y < 640 && x >= 395 && x <= 885))
            startGame(0);
        else if (key == 32 || (pushed & 8)) {
            screen = SCORES;
            entering = 0;
        }
    } else if (screen == SCORES)
        scoresInput(key, pressed, pushed, (int)x, (int)y);
    else
        play(dt, key, pressed, held, buttons, pushed, x, y, wheel);

    lastX = x;
    lastY = y;
    prevPad = buttons;
    prevMouse = held;
    prevSpace = mxvk_key_down(32);
}

int model(const char *mesh, const char *texture) {
    return mxvk_model_load_ex(mesh, "data/model.vert.spv", "data/model.frag.spv",
                              texture, "data", 0, 0);
}

int loadAssets(void) {
    // Desktop MXVK renders every sprite over the 3D scene.
    background = mxvk_model_load_ex("data/background.obj", "data/background.vert.spv",
                                    "data/background.frag.spv", "data/background.txt", "data", 0, 0);
    startArt = mxvk_sprite_load("data/start.png", "", "");
    scoreArt = mxvk_sprite_load("data/scores.png", "", "");
    shade = mxvk_sprite_create(1, 1, "", "");
    logo = mxvk_sprite_load("data/logo.png", "", "data/bend.frag.spv");
    felt = model("data/pooltable_felt.obj", "data/felt.txt");
    wood = model("data/pooltable_wood.obj", "");
    pockets = model("data/pooltable_pocket.obj", "");
    // Each Vulkan model stores one transform and material per frame.
    for (int i = 0; i < BALLS; ++i) {
        numberBall[i] = mxvk_model_load_ex("data/geosphere.obj", "data/ball.vert.spv",
                                           "data/ball.frag.spv", "", "", 0, 0);
        sphere[i] = model("data/geosphere.obj", "");
        if (!numberBall[i] || !sphere[i])
            return 0;
    }
    accent = mxvk_sprite_create(1, 1, "", "");
    cue = model("data/cue.obj", "");
    guide = model("data/guide.obj", "");
    deflection = model("data/guide.obj", "");
    return background && startArt && scoreArt && logo && felt && wood && pockets &&
           accent && mxvk_sprite_fill(accent, 255, 207, 86, 255) &&
           cue && guide && deflection && shade && mxvk_sprite_fill(shade, 4, 12, 10, 164);
}

int drawModel(int handle, float x, float y, float z, float angle, float scale,
              float r, float g, float b) {
    return mxvk_model_params(handle, r, g, b, 1) &&
           mxvk_model_draw(handle, x, y, z, 0, angle, 0, scale);
}

// Trace the cue center to the first impact. The short green segment is
// the object ball's initial direction. Red warns of an illegal first hit.
int trajectory(float dx, float dz, float angle) {
    float x = balls[0].x, z = balls[0].z;
    float distance = 20;
    if (dx > 0.0001f)
        distance = (5.82f - x) / dx;
    else if (dx < -0.0001f)
        distance = (-5.82f - x) / dx;
    if (dz > 0.0001f)
        distance = (float)cstd_fmin(distance, (2.82f - z) / dz);
    else if (dz < -0.0001f)
        distance = (float)cstd_fmin(distance, (-2.82f - z) / dz);
    int hit = 0;
    for (int i = 1; i < BALLS; ++i) {
        if (balls[i].pocketed)
            continue;
        float ax = balls[i].x - x, az = balls[i].z - z;
        float along = ax * dx + az * dz;
        float offset = ax * dz - az * dx;
        if (along > 0 && offset * offset < 4 * radius * radius) {
            float d = along - (float)cstd_sqrt(4 * radius * radius - offset * offset);
            if (d < distance) {
                hit = i;
                distance = d;
            }
        }
    }
    float half = (distance - radius) * 0.5f;
    if (half > 0.01f && !drawModel(guide, x + dx * (radius + half), radius + 0.02f,
                                  z + dz * (radius + half), -angle, half, 0.96f, 0.83f, 0.24f))
        return 0;
    if (!hit || opening)
        return 1;
    float nx = balls[hit].x - x - distance * dx;
    float nz = balls[hit].z - z - distance * dz;
    int group = targetGroup();
    if (called == 8 && !group && !safety)
        group = BLACK;
    int ok = legalTarget(hit, group) && (hand != KITCHEN || balls[hit].x >= -3);
    return drawModel(deflection, balls[hit].x + 2.5f * nx, radius + 0.02f, balls[hit].z + 2.5f * nz,
                     -(float)cstd_atan2(nz, nx), 0.72f, ok ? 0.2f : 1, ok ? 1 : 0.12f, ok ? 0.6f : 0.08f);
}

int drawTable(void) {
    float distance = zoom * 1.359411f;
    float horizontal = distance * (float)cstd_cos(pitch);
    if (!mxvk_camera(horizontal * (float)cstd_sin(yaw), distance * (float)cstd_sin(pitch),
                     horizontal * (float)cstd_cos(yaw), 0, 0, 0, cameraFov, 0.1f, 100) ||
        !mxvk_model_draw(background, 0, 0, 0, 0, 0, 0, 1) ||
        !drawModel(felt, 0, 0, 0, 0, 1, 1, 1, 1) ||
        !drawModel(wood, 0, 0, 0, 0, 1, 0.4f, 0.22f, 0.05f) ||
        !drawModel(pockets, 0, 0, 0, 0, 1, 0.08f, 0.08f, 0.08f))
        return 0;
    for (int i = 0; i < BALLS; ++i) {
        float t = balls[i].sink / sinkDuration;
        if (t < 1) {
            int color = i > 8 ? i - 8 : i;
            if (mode != PRACTICE) {
                if (!mxvk_model_params(numberBall[i], colors[color][0], colors[color][1], colors[color][2], i) ||
                    !mxvk_model_draw(numberBall[i], balls[i].x, radius * (1 - 4.5f * t), balls[i].z,
                                     0, balls[i].spin + 6 * t, 0, radius * (1 - 0.75f * t)))
                    return 0;
            } else if (!drawModel(sphere[i], balls[i].x, radius * (1 - 4.5f * t), balls[i].z,
                           balls[i].spin + 6 * t, radius * (1 - 0.75f * t),
                           colors[color][0], colors[color][1], colors[color][2]))
                return 0;
        }
    }
    if (lag || (phase != AIMING && phase != CHARGING))
        return 1;
    float angle = mode == PRACTICE ? cueAngle + yaw : cueAngle;
    float x = (float)cstd_cos(angle), z = (float)cstd_sin(angle);
    float pct = power / maxPower;
    float pull = radius + 0.3f + pct + 1.25f;
    if (!drawModel(cue, balls[0].x - x * pull, radius + 0.05f, balls[0].z - z * pull,
                     -angle, 1, 0.55f + pct * 0.45f, 0.27f * (1 - pct), 0.07f * (1 - pct)))
        return 0;
    if (mode != PRACTICE)
        return trajectory(x, z, angle);
    return drawModel(guide, balls[0].x + x * (radius + 1), radius + 0.06f,
                     balls[0].z + z * (radius + 1), -angle, 1, 1, 1, 0);
}

int drawSprite(int sprite, int x, int y, int width, int height) {
    // Round the edges separately so adjacent panels share a pixel boundary.
    int left = (int)(x * scaleX + 0.5f), top = (int)(y * scaleY + 0.5f);
    int w = (int)((x + width) * scaleX + 0.5f) - left;
    int h = (int)((y + height) * scaleY + 0.5f) - top;
    return mxvk_sprite_draw(sprite, left, top, w > 0 ? w : 1, h > 0 ? h : 1);
}

int drawText(const char *line, int x, int y, int r, int g, int b, int a) {
    return mxvk_text(line, (int)(x * scaleX + 0.5f), (int)(y * scaleY + 0.5f), r, g, b, a);
}

int drawHUD(void) {
    char line[64];
    cstd_snprintf(line, sizeof(line), "Shots: %d", shots);
    if (!drawText(line, 15, 45, 255, 255, 0, 255))
        return 0;
    cstd_snprintf(line, sizeof(line), "Balls: %d", remaining);
    if (!drawText(line, 15, 75, 200, 200, 200, 255))
        return 0;
    if (phase == CHARGING) {
        int percent = (int)(power / maxPower * 100);
        cstd_snprintf(line, sizeof(line), "Power: %d%%", percent);
        return drawText(line, 15, 105, 255, 255 - percent * 2, 0, 255);
    }
    if (phase == AIMING)
        return drawText("Mouse: move aim + hold/release | Right-drag: rotate table | Wheel/Pinch: zoom",
                         15, HEIGHT - 40, 180, 180, 180, 255);
    if (phase == PLACING)
        return drawText("Mouse move: place cue by camera direction | Click/Enter/A/B: place",
                         15, HEIGHT - 40, 255, 100, 100, 255);
    return 1;
}

int centered(const char *line, int x, int y, int r, int g, int b) {
    return mxvk_text(line, (int)(x * scaleX + 0.5f) - mxvk_text_width(line) / 2,
                     (int)(y * scaleY + 0.5f), r, g, b, 255);
}

const char *groupLabel(int group) {
    if (!group)
        return "Open";
    if (!leftIn(group))
        return "On the 8";
    return group == SOLIDS ? "Solids" : "Stripes";
}

int panel(int x, int y, int width, int height) {
    return drawSprite(shade, x, y, width, height);
}

int button(const char *text, int x, int width, int active) {
    if (active && !drawSprite(accent, x + 10, 689, width - 20, 4))
        return 0;
    return centered(text, x + width / 2, 652, active ? 255 : 224, active ? 207 : 234,
                    active ? 93 : 230);
}

int drawMenu(void) {
    return panel(0, 640, WIDTH, 80) &&
           button("1  vs Computer", 0, 300, mode == COMPUTER) &&
           button("2  Two players", 300, 300, mode == LOCAL) &&
           button("3  Practice", 600, 300, mode == PRACTICE) &&
           (mode == PRACTICE || button("L  Lag", 900, 150, 0)) &&
           button("Space  Scores", 1050, 230, 0) &&
           panel(433, 471, 414, 45) &&
           centered(mode == PRACTICE ? "ENTER   /   Solo practice" : "ENTER   /   Start 8-ball",
                    640, 479, 255, 228, 142);
}

int drawPlayer(int who, int x) {
    char line[48];
    int group = groups[who];
    if (group && leftIn(group))
        cstd_snprintf(line, 48, "%s  %d  |  %s %d", playerLabel(who), wins[who],
                      groupLabel(group), leftIn(group));
    else
        cstd_snprintf(line, 48, "%s  %d  |  %s", playerLabel(who), wins[who], groupLabel(group));
    return (turn != who || drawSprite(accent, x - 173, 54, 346, 4)) &&
           centered(line, x, 19, turn == who ? 255 : 206, turn == who ? 211 : 210,
                    turn == who ? 100 : 210);
}

int drawDecision(void) {
    if (decision == FIRST_BREAK)
        return button("1   Break first", 0, 640, !choice) && button("2   Pass break", 640, 640, choice);
    if (decision == BREAK_FOUL)
        return button("1   Behind line", 0, 640, !choice) && button("2   Play as is", 640, 640, choice);
    if (decision == BAD_BREAK)
        return button("1   Accept table", 0, 426, !choice) &&
               button("2   Take break", 426, 427, choice == 1) &&
               button("3   Return break", 853, 427, choice == 2);
    return button("1   Spot the 8", 0, 640, !choice) && button("2   Break again", 640, 640, choice);
}

int drawMarkers(void) {
    char text[8];
    if (phase == PLACING && hand == KITCHEN) {
        if (!drawModel(guide, -3, 0.012f, 0, 1.5707963f, 3, 1, 0.92f, 0.25f))
            return 0;
    }
    if (opening || lag || phase == RESULT || phase == DECIDE || phase == PLACING || !called || safety)
        return 1;
    for (int p = 0; p < 6; ++p) {
        if ((phase == CALL || p == destination) && project(pocketX[p], 0.08f, pocketZ[p])) {
            cstd_snprintf(text, 8, "%d", p + 1);
            int x = (int)pixelX, y = (int)pixelY;
            int selected = p == destination;
            if (!drawSprite(selected ? accent : shade, x - 15, y - 16, 30, 32) ||
                !centered(text, x, y - 15, selected ? 32 : 244, selected ? 26 : 244, selected ? 16 : 244))
                return 0;
        }
    }
    if (phase != ROLLING && project(balls[called].x, radius, balls[called].z)) {
        cstd_snprintf(text, 8, "%d", called);
        int x = (int)pixelX, y = (int)pixelY - 35;
        if (!panel(x - 22, y - 16, 44, 31) || !centered(text, x, y - 15, 255, 216, 90) ||
            !drawSprite(accent, x - 3, y + 15, 6, 5))
            return 0;
    }
    return 1;
}

int drawRules(void) {
    return panel(70, 44, 1140, 632) && panel(70, 44, 1140, 632) &&
           centered("8-BALL    /    TABLE RULES", 640, 70, 255, 213, 102) &&
           drawText("BREAK", 111, 135, 255, 213, 102, 255) &&
           drawText("Pocket a ball or send four different balls to rails.", 280, 130, 245, 248, 245, 255) &&
           drawText("The table stays open. An 8 gives a spot or re-break choice.", 280, 164, 245, 248, 245, 255) &&
           drawText("CALL", 111, 224, 255, 213, 102, 255) &&
           drawText("Call a ball and pocket. A legal pot assigns solids (1-7)", 280, 219, 245, 248, 245, 255) &&
           drawText("and stripes (9-15). Make your call to keep the turn.", 280, 253, 245, 248, 245, 255) &&
           drawText("SAFETY", 111, 313, 255, 213, 102, 255) &&
           drawText("Press F during the call to pass the turn after a legal shot.", 280, 308, 245, 248, 245, 255) &&
           drawText("Pocketed balls stay down. The 8 still loses the rack.", 280, 342, 245, 248, 245, 255) &&
           drawText("FOUL", 111, 402, 255, 213, 102, 255) &&
           drawText("Hit your group first, then pocket a ball or reach a rail.", 280, 397, 245, 248, 245, 255) &&
           drawText("A foul or scratch gives your opponent ball in hand.", 280, 431, 245, 248, 245, 255) &&
           drawText("WIN", 111, 491, 255, 213, 102, 255) &&
           drawText("Clear your group, then sink the 8 in the called pocket.", 280, 486, 245, 248, 245, 255) &&
           drawText("An early 8, wrong pocket or foul while sinking it loses.", 280, 520, 245, 248, 245, 255) &&
           centered("Tap to resume    /    Enter or Esc", 640, 605, 255, 213, 102);
}

int matchHUD(void) {
    if (help)
        return drawRules();
    char title[64], line[96];
    if (!drawMarkers() || !panel(0, 0, WIDTH, 78) || !panel(0, 594, WIDTH, 126) ||
        !drawPlayer(0, 187) || !drawPlayer(1, 800) || !centered("Menu", 1028, 19, 196, 210, 205) ||
        !centered("Rules", 1126, 19, 255, 218, 119))
        return 0;
    const char *action = "AIM";
    if (phase == RESULT)
        action = "RACK OVER";
    else if (phase == DECIDE)
        action = "CHOOSE";
    else if (phase == ROLLING)
        action = "IN PLAY";
    else if (lag)
        action = "LAG";
    else if (phase == PLACING)
        action = "PLACE";
    else if (opening)
        action = "BREAK";
    else if (phase == CALL)
        action = "CALL";
    else if (phase == CHARGING)
        action = "POWER";
    cstd_snprintf(title, 64, "8-BALL  %s", action);
    if (!centered(title, 488, 19, 255, 248, 226))
        return 0;
    if (notice[0]) {
        int width = (int)(mxvk_text_width(notice) / scaleX) + 56;
        if (!panel(640 - width / 2, 85, width, 45) || !centered(notice, 640, 93, 255, 224, 140))
            return 0;
    }
    if (phase == RESULT) {
        cstd_snprintf(line, 96, "Rack winner   /   %s", playerLabel(turn));
        return panel(350, 300, 580, 84) && centered(line, 640, 327, 255, 222, 116) &&
               centered("The break alternates each rack", 640, 605, 237, 242, 236) &&
               button("Enter   Play next rack", 0, 800, 1) && button("M   Menu", 800, 480, 0);
    }
    if (phase == DECIDE) {
        cstd_snprintf(line, 96, "%s   /   Choose the next play", playerLabel(turn));
        return centered(line, 640, 604, 255, 231, 163) &&
               (computerTurn() || drawDecision());
    }
    if (phase == CHARGING) {
        int percent = (int)(power * 100 / maxPower);
        if (!panel(332, 554, 616, 33) ||
            !drawSprite(accent, 340, 564, 1 + percent * 6, 12))
            return 0;
    }
    if (lag) {
        cstd_snprintf(line, 96, "Lag   /   %s   /   Hold Space or press and hold, then release", playerLabel(turn));
        return centered(phase == ROLLING ? "Closest return to the left rail wins" : line,
                        640, 604, 255, 219, 116) &&
               centered("Reach the right rail once. White is player 1, yellow is player 2.", 640, 654, 227, 233, 230);
    }
    if (phase == PLACING) {
        const char *hint = hand == KITCHEN ? "Behind the yellow line" : "Anywhere on the table";
        if (!validCue(balls[0].x, balls[0].z))
            hint = "Move clear of balls and pockets";
        cstd_snprintf(line, 96, "%s   /   %s", playerLabel(turn), hint);
        if (!centered(line, 640, 604, 255, 226, 140))
            return 0;
        if (computerTurn())
            return centered("Choosing cue position", 640, 650, 240, 245, 249);
        if (hand == KITCHEN && !opening && nearestKitchenBall())
            return button("T   Spot nearest ball", 0, 640, 0) && button("Enter   Place", 640, 640, 1);
        return centered("Drag or use arrows to move    /    Enter or tap here to place",
                        640, 651, 232, 238, 231);
    }
    if (opening)
        cstd_snprintf(line, 96, "%s   /   Break   /   Pocket a ball or drive four balls to rails", playerLabel(turn));
    else if (safety)
        cstd_snprintf(line, 96, "%s   /   Safety   /   Turn passes after the shot", playerLabel(turn));
    else if (called)
        cstd_snprintf(line, 96, "%s   /   Ball %d   to   pocket %d", playerLabel(turn), called, destination + 1);
    else
        cstd_snprintf(line, 96, "%s   /   Choose a ball and a pocket", playerLabel(turn));
    if (!centered(line, 640, 604, 255, 222, 125))
        return 0;
    if (phase == ROLLING)
        return centered("Right-drag to orbit    /    Wheel or pinch to zoom", 640, 653, 199, 214, 209);
    if (computerTurn())
        return centered(phase == CALL ? "Reading the table" : "Lining up the shot", 640, 653, 213, 226, 224);
    if (phase == CALL) {
        return button("B   Ball", 0, 320, 0) && button("1-6   Pocket", 320, 320, 0) &&
               button("F   Safety", 640, 320, 0) && button("Enter   Aim", 960, 320, 1);
    }
    if (phase == CHARGING) {
        cstd_snprintf(line, 96, "Power   %d%%    /    Release to shoot", (int)(power * 100 / maxPower));
        return centered(line, 640, 653, 247, 247, 227);
    }
    return button(hand ? "G   Move cue" : "Arrows   Aim", 0, 300, 0) &&
           button(opening ? "Up/Down   Fine" : "C   Change call", 300, 300, 0) &&
           button(safety ? "Up/Down  Fine" : "H   Line up", 600, 300, 0) && button("Hold Space / Shoot", 900, 380, 1);
}

int drawScores(void) {
    if (!drawSprite(scoreArt, 0, 0, WIDTH, HEIGHT) ||
        !drawSprite(shade, 0, 130, WIDTH, 518))
        return 0;
    char line[64];
    for (int i = 0; i < scoreCount; ++i) {
        cstd_snprintf(line, sizeof(line), "%d. %s  %d shots", i + 1, scores[i].name, scores[i].shots);
        if (!drawText(line, 176, 136 + i * 40, 255, 255, 255, 255))
            return 0;
    }
    if (saveError && !centered("Could not save scores", 640, 535, 255, 120, 100))
        return 0;
    if (!entering)
        return centered("Press ENTER to return to intro", 614, 580, 255, 255, 0);
    const char *keys = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    for (int k = 0; k < 36; ++k) {
        line[0] = keys[k];
        line[1] = 0;
        if (!centered(line, 850 + k % 6 * 60, 168 + k / 6 * 50, 255, 255, 255))
            return 0;
    }
    cstd_snprintf(line, sizeof(line), "Your score: %d shots   %s_", shots, player);
    return centered(line, 640, 546, 255, 255, 0) &&
           centered("ENTER to confirm", 450, 596, 200, 255, 255) &&
           centered("BACKSPACE to delete", 830, 596, 200, 255, 255);
}

int draw(float time) {
    if (screen == GAME)
        return drawTable() && (mode == PRACTICE ? drawHUD() : matchHUD());
    if (screen == SCORES)
        return drawScores();
    if (!drawSprite(startArt, 0, 0, WIDTH, HEIGHT))
        return 0;
    if (screen == INTRO) {
        float fade = clamp((5 - introTime) / 1.5f, 0, 1);
        return mxvk_sprite_params(logo, fade, 1, 1, time) &&
               drawSprite(logo, 0, 0, WIDTH, HEIGHT);
    }
    return drawMenu();
}

int main(void) {
    if (!mxvk_open("3D Pool / MXVK", WIDTH, HEIGHT))
        return 1;
    if (!loadAssets()) {
        cstd_puts("3D Pool could not load the table, sprites, shaders or font.");
        mxvk_close();
        return 2;
    }
    loadScores();
    screen = INTRO;
    unsigned long long previous = mxvk_ticks();
    int status = 0;
    while (mxvk_running()) {
        unsigned long long now = mxvk_ticks();
        float dt = (float)(now - previous) / 1000.0f;
        previous = now;
        if (!resizeView(mxvk_width(), mxvk_height())) {
            // Keep pumping events while minimized, without dividing by zero.
            if (mxvk_present() < 0) {
                status = 4;
                break;
            }
            continue;
        }
        update(clamp(dt, 0, 0.05f));
        int size = (int)((screen == SCORES ? 32 : 24) * uiScale + 0.5f);
        if (size < 1)
            size = 1;
        if (size != fontSize) {
            if (!mxvk_font_default(size)) {
                status = 3;
                break;
            }
            fontSize = size;
        }
        if (!draw((float)now / 1000.0f) || mxvk_present() < 0) {
            cstd_puts("3D Pool could not render a frame.");
            status = 4;
            break;
        }
    }
    mxvk_close();
    return status;
}
