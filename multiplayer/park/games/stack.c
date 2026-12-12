// Present Stack (together): everyone drops their own wrapped presents into the same sleigh, all at the same time.
// A full row gets packed into Santa's bag. Pack 10 rows (12 with 3 or 4 people) within 100 seconds.
// - The sleigh is 17 rows high and 12, 15, 18 or 21 presents wide for 1 to 4 people (0139: smaller presents, more room; one more column
//   each than before: more made it much harder with the same goal, measured with build/stack-bots).
//   A present falls one row every 33 frames at first, and one frame quicker every 10 seconds.
// - Falling presents pass through each other. When one lands, falling ones that overlap it are pushed up.
// - Stack over the top: "Whoops!", the top 6 rows fall off. Never game over, and no other punishment.
//   A drop with UP never does that: over the top it only rests for a moment, so it can still go somewhere else. And a full row saves you.
// - Holes stay when a row is packed. Only after a "Whoops!" everything left tumbles straight down, which closes them and can
//   fill more rows: a chain.
// - The presents are the 7 classic shapes of 4 (I, O, T, S, Z, J, L), wrapped in your color. S and Z come half as often: they leave holes.
// - Endless: no goal and no clock, presents fall faster with every 12 rows (more with more people), and a bit every 2 minutes.
//   Anything over the top ends it at once (no tries or hearts). Points are rows; also alone.
// - Stars: half the goal 1, the goal 2, the goal with 25 seconds left 3. If someone leaves, the rest of the goal shrinks.
#include "../park.h"

enum { ROWS = 17, COLS = 21, CELL = 8, TOP = 16, TIME = 100 * 60, FAST = 25 * 60, FLASH = 26, FLY = 40, SPILL = 60, WAIT = 14, LOCK = 30, OFF = 6, DANGER = 3 };
enum { SHAPES = 7, BOW = 256, MOVES = 10 }; // MOVES: so many moves and turns on the ground put off the landing, until it gets lower
// A cell in the sleigh: 0 is empty, else seat + 1, plus the sides where its present goes on (16 left, 32 right, 64 up, 128 down), plus BOW.
typedef struct { int32_t x, y, shape, turn, next, fall, lock, moves, repeat, wait, home, soft, drop, low; } Piece; // low: the lowest y it has been at. wait: frames until the next one appears. drop: UP waits until left and right are let go
typedef struct { int32_t t, x, y, w, from; } Landing; // the last landing, for the picture
typedef struct { int32_t t, y, seat; } Packed;
typedef struct {
    int32_t cols, goal, packed, people;
    int32_t time, done;             // frames used; done counts up once the goal is reached
    int32_t whoops, cheer;          // ticks of the last ones, 0: never
    int32_t warned;                 // 1: the stack was too high at the last landing (the "too high" click plays only when it gets there)
    int32_t combo;                  // rows packed at once
    int32_t tumble, chain;          // tumble: frames since things began to fall into the holes, 0: not now; chain: how many tumbles in a row filled one
    uint16_t cell[ROWS][COLS], spilled[OFF][COLS];
    uint8_t flash[ROWS];
    Piece piece[MAXP];
    Landing landing[MAXP];
    Packed last[4];
    int32_t next_last, lost;        // lost: endless, counts up after something went over the top for the last time
    int32_t spills;                 // endless: how often it went over the top
    int32_t most, most_by;          // the most rows packed at once, and whose present did it (seat + 1, 0: they tumbled in), for the fun line (0140)
} Stack;

// Our presents: the 7 classic shapes of 4. size: the square they turn in. The first cell has the bow
enum { I_SHAPE, O_SHAPE, T_SHAPE, S_SHAPE, Z_SHAPE, J_SHAPE, L_SHAPE };
static const struct { int8_t size, n, at[4][2]; } shapes[SHAPES] = {
    { 4, 4, { { 1, 1 }, { 0, 1 }, { 2, 1 }, { 3, 1 } } }, // I: 4 in a row
    { 2, 4, { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } } }, // O: a square
    { 3, 4, { { 1, 1 }, { 1, 0 }, { 0, 1 }, { 2, 1 } } }, // T: with a bump
    { 3, 4, { { 1, 1 }, { 1, 0 }, { 2, 0 }, { 0, 1 } } }, // S
    { 3, 4, { { 1, 1 }, { 0, 0 }, { 1, 0 }, { 2, 1 } } }, // Z
    { 3, 4, { { 1, 1 }, { 0, 0 }, { 0, 1 }, { 2, 1 } } }, // J: a long corner
    { 3, 4, { { 1, 1 }, { 2, 0 }, { 0, 1 }, { 2, 1 } } }, // L: the other one
};
static int top_row(int shape) { int t = 9; for (int i = 0; i < shapes[shape].n; i++) if (shapes[shape].at[i][1] < t) t = shapes[shape].at[i][1]; return t; } // when not turned

static void where(int shape, int turn, int i, int *x, int *y) {
    int a = shapes[shape].at[i][0], b = shapes[shape].at[i][1], s = shapes[shape].size - 1;
    for (; turn > 0; turn--) { int old = a; a = s - b; b = old; }
    *x = a; *y = b;
}
static int fits(const Stack *g, const Piece *p, int dx, int dy, int turn) {
    for (int i = 0; i < shapes[p->shape].n; i++) {
        int x, y;
        where(p->shape, turn, i, &x, &y);
        x += p->x + dx; y += p->y + dy;
        if (x < 0 || x >= g->cols || y >= ROWS || (y >= 0 && g->cell[y][x])) return 0;
    }
    return 1;
}
static int too_high(const Stack *g, int x) { // how many cells of this column are in the danger rows
    int y = 0;
    while (y < DANGER && !g->cell[y][x]) y++;
    return DANGER - y;
}
static int over_top(const Piece *p) {
    int x, y, over = 0;
    for (int i = 0; i < shapes[p->shape].n; i++) { where(p->shape, p->turn, i, &x, &y); over |= p->y + y < 0; }
    return over;
}
static uint16_t look(const Piece *p, int seat, int i) { // what cell i of a piece looks like
    int x, y, a, b, v = seat + 1;
    where(p->shape, p->turn, i, &x, &y);
    for (int j = 0; j < shapes[p->shape].n; j++) {
        where(p->shape, p->turn, j, &a, &b);
        if (b == y) v |= a == x - 1 ? 16 : a == x + 1 ? 32 : 0;
        if (a == x) v |= b == y - 1 ? 64 : b == y + 1 ? 128 : 0;
    }
    return (uint16_t)(i ? v : v | BOW);
}

static const int8_t lucky[12] = { I_SHAPE, I_SHAPE, O_SHAPE, O_SHAPE, T_SHAPE, T_SHAPE, S_SHAPE, Z_SHAPE, J_SHAPE, J_SHAPE, L_SHAPE, L_SHAPE }; // S and Z leave holes: they come half as often
static int pick(Match *m, int not_this) { int s = lucky[rnd(m, 12)]; return s == not_this ? lucky[rnd(m, 12)] : s; } // the same one twice is rarer
static void unstick(Stack *g, Piece *p) { // up, until it is free
    if (p->wait || fits(g, p, 0, 0, p->turn)) return;
    while (!fits(g, p, 0, 0, p->turn)) p->y--;
    p->lock = p->moves = 0; p->low = p->y;
}
static void appear(Stack *g, Match *m, Piece *p) {
    p->shape = p->next;
    p->next = pick(m, p->shape);
    p->turn = p->fall = p->lock = p->moves = p->wait = p->soft = p->drop = 0; // soft: DOWN counts only after it was let go once
    p->x = clampi(p->home - shapes[p->shape].size / 2, 0, g->cols - shapes[p->shape].size);
    p->y = -top_row(p->shape); // it starts in the top row
    p->low = p->y;
    unstick(g, p);
}
static void start(void *state, Match *m) {
    Stack *g = state;
    int n = count_here(m), k = 0;
    if (n < 1) n = 1;
    g->people = n;
    g->cols = clampi(9 + 3 * n, 12, COLS); // 12, 15, 18, 21 (0139: was 11, 14, 17, 20; 2 more each already took most 3-star games away)
    if (m->endless) g->goal = 10 + 2 * n; // rows until it gets faster
    else g->goal = n < 3 ? 10 : 12; // a wide sleigh is harder to fill
    for (int p = 0; p < MAXP; p++) if (m->here[p]) {
        g->piece[p].home = g->cols * (2 * k++ + 1) / (2 * n);
        g->piece[p].next = pick(m, -1);
        appear(g, m, &g->piece[p]);
    }
}

static void whoops(Stack *g, Match *m) {
    memcpy(g->spilled, g->cell, sizeof g->spilled);
    memset(g->cell, 0, sizeof g->spilled);
    memset(g->flash, 0, OFF);
    for (int x = 0; x < g->cols; x++) g->cell[OFF][x] &= (uint16_t)~64;
    g->whoops = m->tick + 1;
    g->tumble = 1;
    sfx(m, SFX_CRASH, EVERYONE); sfx(m, SFX_AWW, EVERYONE);
}
static int full_rows(Stack *g, Match *m, int seat) { // seat: whose present just landed, -1: things tumbled
    int rows = 0;
    for (int y = 0; y < ROWS; y++) {
        int full = !g->flash[y];
        for (int x = 0; x < g->cols && full; x++) full = g->cell[y][x] != 0;
        if (!full) continue;
        g->flash[y] = FLASH;
        rows++;
        int n[MAXP] = { 0 }, top = seat; // the row counts for whoever has the most presents in it (a tie: whose present just landed, else the first seat). Only for the results (0140)
        for (int x = 0; x < g->cols; x++) { int q = (g->cell[y][x] & 15) - 1; if (q >= 0 && q < MAXP) n[q]++; }
        for (int q = 0; q < MAXP; q++) if (top < 0 || n[q] > n[top]) top = q;
        m->own[top]++;
    }
    if (rows) {
        int before = g->packed;
        g->packed += rows;
        g->combo = rows;
        if (rows > g->most) { g->most = rows; g->most_by = seat + 1; } // for the fun line
        g->cheer = m->tick + 1;
        m->points = g->packed;
        if (m->endless) sfx(m, before / g->goal < g->packed / g->goal ? SFX_CHEER : g->chain ? SFX_TOY_DONE : rows > 1 ? SFX_PERFECT : SFX_BELLS, EVERYONE);
        else if (!g->done && g->packed >= g->goal) { g->done = 1; sfx(m, SFX_WIN, EVERYONE); sfx(m, SFX_CHEER, EVERYONE); }
        else sfx(m, before * 2 < g->goal && g->packed * 2 >= g->goal ? SFX_CHEER : g->chain ? SFX_TOY_DONE : rows > 1 ? SFX_PERFECT : SFX_BELLS, EVERYONE);
    }
    return rows;
}
static void land(Stack *g, Match *m, int seat, int from) {
    Piece *p = &g->piece[seat];
    int over = 0, left = COLS, right = 0, low = 0, high = 0;
    for (int i = 0; i < shapes[p->shape].n; i++) {
        int x, y;
        where(p->shape, p->turn, i, &x, &y);
        x += p->x; y += p->y;
        if (x < left) left = x;
        if (x > right) right = x;
        if (y > low) low = y;
        if (y < 0) over = 1; else g->cell[y][x] = look(p, seat, i);
    }
    g->landing[seat] = (Landing){ m->tick + 1, left, low, right - left + 1, from };
    p->wait = WAIT;
    sfx(m, from < p->y ? SFX_BUMP : SFX_LAND, seat);
    if (!full_rows(g, m, seat) && over) { whoops(g, m); if (m->endless) { g->spills++; g->lost = 1; } } // endless: over the top ends it at once, no tries (Adam, 2026-12-08: no hearts)
    for (int x = 0; x < g->cols; x++) high |= too_high(g, x);
    if (high && !g->warned) sfx(m, SFX_TICK_FAST, EVERYONE); // a quick click, not a fail sound: nothing went wrong yet ("Too high!" blinks on the picture)
    g->warned = high;
    for (int q = 0; q < MAXP; q++) if (m->here[q] && q != seat) unstick(g, &g->piece[q]);
}
static void pack_row(Stack *g, Match *m, int row) { // the row leaves, everything above moves down
    g->last[g->next_last++ & 3] = (Packed){ m->tick + 1, row, g->cell[row][g->cols / 2] % 16 };
    if (row) for (int x = 0; x < g->cols; x++) g->cell[row - 1][x] &= (uint16_t)~128;
    if (row < ROWS - 1) for (int x = 0; x < g->cols; x++) g->cell[row + 1][x] &= (uint16_t)~64;
    memmove(g->cell[1], g->cell[0], sizeof g->cell[0] * (size_t)row);
    memmove(g->flash + 1, g->flash, (size_t)row);
    memset(g->cell[0], 0, sizeof g->cell[0]);
    g->flash[0] = 0;
}

static void tumble(Stack *g, Match *m) { // everything with a hole below it moves down one cell. When nothing moves: maybe new full rows
    int moved = 0;
    for (int x = 0; x < g->cols; x++) {
        int y = ROWS - 1;
        while (y >= 0 && g->cell[y][x]) y--;
        for (; y > 0; y--) { moved |= g->cell[y - 1][x]; g->cell[y][x] = g->cell[y - 1][x]; }
        if (y == 0) g->cell[0][x] = 0;
    }
    if (!moved) {
        g->tumble = 0;
        g->chain++;
        if (!full_rows(g, m, -1)) g->chain = 0;
        return;
    }
    if (g->tumble == 2) sfx(m, SFX_CRUMBLE, EVERYONE);
    for (int y = 0; y < ROWS; y++) for (int x = 0; x < g->cols; x++) { // presents that broke apart: cut the ribbon there
        uint16_t *c = &g->cell[y][x];
        if (*c & 16 && !(x && g->cell[y][x - 1] & 32)) *c &= (uint16_t)~16;
        if (*c & 32 && !(x < g->cols - 1 && g->cell[y][x + 1] & 16)) *c &= (uint16_t)~32;
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) unstick(g, &g->piece[p]);
}

static int level(const Stack *g, const Match *m) { return 1 + g->packed / g->goal + m->tick / (60 * 120); }
static int pace(const Stack *g, const Match *m) { int l = level(g, m); return l < 10 ? 41 - l * 3 : clampi(23 - l, 3, 13); } // endless: frames for one cell. Speed 1 is 38 (0139: a slower start), speed 9 is 14 like before
static void steer(Stack *g, Match *m, int seat, int busy) { // busy: a row is leaving or things tumble, so there will be more room soon
    Piece *p = &g->piece[seat];
    int held = m->held[seat], hit = m->pressed[seat], side = held & (BTN_LEFT | BTN_RIGHT), moved = 0;
    int dir = side == BTN_LEFT ? -1 : side == BTN_RIGHT ? 1 : 0;
    if (!(held & BTN_DOWN)) p->soft = 1; // a thumb still down from the last present does not rush this one
    int down = held & BTN_DOWN && p->soft;
    if (!(held & BTN_UP)) p->drop = 0; else if (hit & BTN_UP && !p->wait) p->drop = 1;
    p->repeat = !dir || hit & side ? 0 : p->repeat + 1; // also counts while waiting
    if (p->wait) { if (--p->wait == 0) appear(g, m, p); return; }
    if (dir && (p->repeat == 0 || (p->repeat >= 12 && p->repeat % 4 == 0)) && fits(g, p, dir, 0, p->turn)) {
        p->x += dir;
        moved = 1;
        if (p->repeat == 0) sfx(m, SFX_SELECT, seat);
    }
    if (hit & (BTN_A | BTN_B)) {
        static const int8_t kick[9][2] = { { 0, 0 }, { -1, 0 }, { 1, 0 }, { 0, 1 }, { 0, -1 }, { -1, -1 }, { 1, -1 }, { -2, 0 }, { 2, 0 } };
        int turn = (p->turn + (hit & BTN_A ? 1 : 3)) & 3;
        for (int i = 0; i < 9; i++) if ((kick[i][1] >= 0 || p->moves < MOVES) && fits(g, p, kick[i][0], kick[i][1], turn)) { // not up forever
            p->x += kick[i][0]; p->y += kick[i][1]; p->turn = turn;
            moved = 1;
            sfx(m, SFX_FLAP, seat);
            break;
        }
    }
    if (p->drop && !side) { // not while left or right is down: that may be a thumb that slipped
        int from = p->y;
        p->drop = 0;
        while (fits(g, p, 0, 1, p->turn)) p->y++;
        if (!over_top(p)) { land(g, m, seat, from); return; }
    } // over the top: it stays up, no sound (nothing went wrong)
    if (p->y > p->low) { p->low = p->y; p->lock = p->moves = 0; }
    int lies = !fits(g, p, 0, 1, p->turn);
    if (moved && (lies || p->lock) && p->moves < MOVES) { p->moves++; p->lock = lies ? 0 : 1; } // also a turn that lifts it
    if (lies) { // a moment to still slide it
        p->lock += down ? 2 : 1;
        p->fall = 0;
        if (p->lock >= LOCK && !(busy && over_top(p))) land(g, m, seat, p->y);
        return;
    }
    int speed = m->endless ? pace(g, m) : 33 - clampi(m->tick / 600, 0, 12); // a row every 33 frames at first (0139: was 26), one frame quicker every 10 seconds
    if (down && speed > 3) speed = 3;
    if (++p->fall >= speed) { p->fall = 0; p->y++; }
}

static void step(void *state, Match *m) {
    Stack *g = state;
    int people = count_here(m);
    if (g->lost) { if (++g->lost > 50) m->over = 1; return; }
    if (people < g->people && people > 0 && !m->endless) {
        int left = g->goal - g->packed;
        if (left > 0) g->goal = g->packed + (left * people + g->people - 1) / g->people; // a smaller rest for fewer people
        g->people = people;
    }
    int flashing = 0;
    for (int y = 0; y < ROWS; y++) flashing |= g->flash[y];
    if (g->tumble && !flashing && !g->done && g->tumble++ % 3 == 1) tumble(g, m);
    for (int y = 0; y < ROWS; y++) if (g->flash[y] && --g->flash[y] == 0) {
        pack_row(g, m, y);
        for (int p = 0; p < MAXP; p++) if (m->here[p]) unstick(g, &g->piece[p]);
    }
    if (m->endless) { for (int p = 0; p < MAXP && !g->lost; p++) if (m->here[p]) steer(g, m, p, flashing || g->tumble); return; }
    if (g->done) { if (++g->done > 80) m->over = 1; }
    else {
        for (int p = 0; p < MAXP && !g->done; p++) if (m->here[p]) steer(g, m, p, flashing || g->tumble);
        if (!g->done) {
            g->time++;
            int left = TIME - g->time;
            if (left <= 0) { g->time = TIME; m->over = 1; sfx(m, g->packed * 2 >= g->goal ? SFX_CHEER : SFX_AWW, EVERYONE); }
            else if (left <= 600 && left % 60 == 0) sfx(m, SFX_COUNTDOWN, EVERYONE);
        }
    }
    m->stars = g->packed >= g->goal ? TIME - g->time >= FAST ? 3 : 2 : g->packed * 2 >= g->goal;
}

// ---- the picture
// A cell is its own block: a light top-left edge, a dark bottom-right edge. The sides where its present goes on (16 left, 32 right, 64 up, 128 down) have
// no dark line, so a present's 4 blocks get one dark line around the whole shape. In 8 px cells a thin line in its own color sits between the blocks.
static void draw_cell(int x, int y, int v, int s) { // s: 8 in the sleigh, 6 for "next" (4 beside a wide sleigh). The BOW bit is not drawn (0145: no ribbons, no bows)
    int seat = (v & 15) - 1, color = seat_color[seat], low = seat_shade[seat], dark = RGB(24, 16, 40);
    int l = !(v & 16), r = !(v & 32), u = !(v & 64), d = !(v & 128), big = s > 5; // l, r, u, d: 1 where the present ends
    int a = x + l, b = y + u, w = s - l - (r || big), h = s - u - (d || big); // the block inside its lines
    rect(x, y, s, s, color);
    shade(a, b, w, 1, RGB(255, 255, 255), 18); shade(a, b + 1, 1, h - 1, RGB(255, 255, 255), 12);
    rect(a + 1, b + h - 1, w - 1, 1, low); rect(a + w - 1, b + 1, 1, h - 1, low);
    if (big && !r) { rect(x + s - 1, y, 1, s, low); shade(x + s - 1, y, 1, s, dark, 12); } // the line to the next block of the same present
    if (big && !d) { rect(x, y + s - 1, s, 1, low); shade(x, y + s - 1, s, 1, dark, 12); }
    if (l) rect(x, y, 1, s, dark);
    if (r) rect(x + s - 1, y, 1, s, dark);
    if (u) rect(x, y, s, 1, dark);
    if (d) rect(x, y + s - 1, s, 1, dark);
}
static int joined(const Stack *g, int x, int y) { // a cell in the sleigh, without the sides whose other half is gone, so its outline is closed
    int v = g->cell[y][x];
    if (v & 16 && !(x && g->cell[y][x - 1] & 32)) v &= ~16;
    if (v & 32 && !(x < g->cols - 1 && g->cell[y][x + 1] & 16)) v &= ~32;
    if (v & 64 && !(y && g->cell[y - 1][x] & 128)) v &= ~64;
    if (v & 128 && !(y < ROWS - 1 && g->cell[y + 1][x] & 64)) v &= ~128;
    return v;
}
static void draw_piece(const Piece *p, int seat, int x0, int y0, int dy, int how) { // how: 0 someone else's (darker), 1 mine (a white line around it), 2 ghost
    static const int8_t side[4][5] = { { 16, 0, 0, 1, CELL }, { 32, CELL - 1, 0, 1, CELL }, { 64, 0, 0, CELL, 1 }, { 0, 0, CELL - 1, CELL, 1 } };
    int low = -9, top = 9;
    for (int i = 0; i < shapes[p->shape].n; i++) { int x, y; where(p->shape, p->turn, i, &x, &y); if (y > low) low = y; if (y < top) top = y; }
    if (p->y + dy + low < 0) dy = -p->y - top; // pushed out above the sleigh: show it in the top rows
    for (int i = 0; i < shapes[p->shape].n; i++) {
        int x, y, v = look(p, seat, i);
        where(p->shape, p->turn, i, &x, &y);
        y += p->y + dy;
        if (y < 0) continue;
        x = x0 + (p->x + x) * CELL; y = y0 + y * CELL;
        if (how < 2) draw_cell(x, y, v, CELL);
        else shade(x, y, CELL, CELL, seat_color[seat], 14);
        if (!how) shade(x, y, CELL, CELL, RGB(24, 28, 64), 12);
        if (how) for (int e = 0; e < 4; e++) if (!(v & (e == 3 ? 128 : side[e][0]))) rect(x + side[e][1], y + side[e][2], side[e][3], side[e][4], how == 1 ? RGB(255, 255, 255) : seat_color[seat]);
    }
}
static void small_star(int x, int y, int on) {
    static const char *const lit[] = { "...k...", "..kYk..", "kkkYkkk", "kYYYYYk", ".kYYYk.", "kYYkYYk", "kkk.kkk" }, *const off[] = { "...k...", "..kEk..", "kkkEkkk", "kEEEEEk", ".kEEEk.", "kEEkEEk", "kkk.kkk" };
    art(on ? lit : off, 7, x, y, 0);
}

static void draw(const void *state, const Match *m, int me) {
    const Stack *g = state;
    char t[40];
    // A sleigh wider than 180 px would leave only a thin strip on each side (none is, since 0139's measuring): the people sit at the edge, the next present is smaller
    // and has no word, the meter is thinner and the bag smaller.
    int W = g->cols * CELL, H = ROWS * CELL, wide = W > 180, x0 = wide ? 18 : 120 - W / 2, y0 = TOP, now = m->tick + 1, base = TOP + H;
    int side = wide ? 9 : (x0 - 4) / 2; // the middle of the room left of the sleigh
    int since = g->whoops ? now - g->whoops : 9999;
    if (since < 24) x0 += (since / 2 & 1 ? 1 : -1) * (24 - since) / 8;
    int hide = W >= 160; // a wide sleigh would cut the moon in half: it hides it
    backdrop(&art_night, hide ? 90 : 0, 0);
    if (hide) rect(108, 14, 16, 2, RGB(8, 8, 40)); // also its top
    disc(120, 196, 190, 34, RGB(160, 192, 232)); disc(120, 199, 190, 34, RGB(232, 244, 255)); // a snow hill

    // the sleigh: runners, red body, candy cane posts
    int red = RGB(208, 32, 48), wine = RGB(128, 16, 40), gold = RGB(248, 200, 64), dark = RGB(40, 16, 32), brass = RGB(184, 120, 24);
    rect(x0 - 4, base + 23, W + 12, 3, RGB(176, 204, 236));
    for (int i = 0; i < 4; i++) { int x = x0 + W * (2 * i + 1) / 8; rect(x - 2, base + 13, 4, 8, dark); rect(x - 1, base + 13, 2, 8, gold); }
    rect(x0 - 6, base + 19, W + 14, 4, dark); rect(x0 - 5, base + 20, W + 12, 1, gold); rect(x0 - 5, base + 21, W + 12, 1, brass);
    for (int i = 0; i < 2; i++) { int c = i ? gold : dark, r = i ? 5 : 6; ellipse(x0 + W + 6, base + 16, r, r, c); } // the curl in front
    rect(x0 - 5, base, W + 10, 14, dark); rect(x0 - 4, base + 1, W + 8, 12, red);
    rect(x0 - 4, base + 10, W + 8, 3, wine); rect(x0 - 4, base + 1, W + 8, 2, gold); rect(x0 - 4, base + 3, W + 8, 1, brass);
    for (int i = 0; i < g->cols; i += 2) { // holly lights that blink
        int x = x0 + i * CELL + CELL + (g->cols & 1 ? -CELL / 2 : 0);
        static const uint16_t bulb[3] = { RGB(248, 224, 80), RGB(96, 224, 96), RGB(120, 200, 255) };
        rect(x - 1, base + 6, 3, 3, (i / 2 + now / 30) % 3 ? bulb[i / 2 % 3] : RGB(255, 255, 255));
    }
    for (int k = 0; k < 2; k++) {
        int x = k ? x0 + W : x0 - 4;
        rect(x, y0 - 1, 4, H + 1, dark);
        for (int y = 0; y < H; y++) rect(x + (k ? 1 : 0), y0 + y, 3, 1, (y + x) / 4 & 1 ? red : RGB(255, 248, 248));
    }
    // inside
    rect(x0, y0, W, H, RGB(24, 28, 64));
    for (int x = 0; x < g->cols; x++) if (x & 1) rect(x0 + x * CELL, y0, CELL, H, RGB(32, 36, 76));
    for (int y = 5; y < ROWS; y += 5) for (int x = 0; x < W; x += 6) rect(x0 + x, y0 + y * CELL - 1, 1, 1, RGB(72, 80, 136));

    for (int y = 0; y < ROWS; y++) {
        for (int x = 0; x < g->cols; x++) if (g->cell[y][x]) draw_cell(x0 + x * CELL, y0 + y * CELL, joined(g, x, y), CELL);
        if (g->flash[y]) { // a white flash, from the middle to the sides
            int k = FLASH - g->flash[y], half = clampi(k * W / 20, 0, W / 2);
            shade(x0 + W / 2 - half, y0 + y * CELL, half * 2, CELL, RGB(255, 255, 255), k / 3 & 1 ? 30 : 18);
        }
    }
    // danger: red light on the columns that are too high
    int high = 0;
    for (int x = 0; x < g->cols; x++) high |= too_high(g, x);
    if (high && since >= SPILL) for (int x = 0; x < g->cols; x++) shade(x0 + x * CELL, y0, CELL, too_high(g, x) ? DANGER * CELL : 6, RGB(255, 32, 32), 12 + (now / 10 & 1) * 8);

    for (int p = 0; p < MAXP; p++) { // where things just landed
        const Landing *l = &g->landing[p];
        int k = l->t ? now - l->t : 99, x = x0 + l->x * CELL, y = y0 + (l->y + 1) * CELL;
        if (k < 8 && l->from + 1 < l->y) { int top = y0 + clampi(l->from, 0, ROWS) * CELL; shade(x, top, l->w * CELL, clampi(y - top, 0, H), RGB(255, 255, 255), 12 - k * 3 / 2); }
        if (k < 15) { sprite(&art_puff, k / 5, x - k / 3, y - 3, 1); sprite(&art_puff, k / 5, x + l->w * CELL + k / 3, y - 3, 0); }
    }
    // the top rows that fell off. They and the packed rows are behind the presents that still fall: you have to see those
    if (since < SPILL) for (int y = 0; y < OFF; y++) for (int x = 0; x < g->cols; x++) if (g->spilled[y][x]) {
        int out = x * 2 < g->cols ? -1 : 1;
        draw_cell(x0 + x * CELL + out * since * (2 + (x * 5 + y * 3) % 4) / 2, y0 + y * CELL - since * 2 + since * since / (10 + (x + y) % 3), g->spilled[y][x] & 15, CELL); // each one alone now
    }
    int right = wide ? 235 : 226, full = m->endless ? g->packed % g->goal : clampi(g->packed, 0, g->goal), r = wide ? 5 + 2 * full / g->goal : 7 + 4 * full / g->goal, by = 150 - r, busy = since < SPILL; // busy: things fly behind the top line
    for (int i = 0; i < 4; i++) { // packed rows fly into Santa's bag, the oldest first. Behind the bag's edge, so they go in
        const Packed *q = &g->last[(g->next_last + i) & 3];
        int k = q->t ? now - q->t : 99;
        if (k < FLY + 4 && q->y < 5) busy = 1;
        if (k < FLY + 4) for (int j = 0; j < 8; j++) {
            int f = clampi(k * 5 / 4 - (7 - j), 0, FLY), sx = x0 + W * (2 * j + 1) / 16, sy = y0 + q->y * CELL + 4;
            if (f >= FLY) continue;
            sprite(&art_present, (q->seat + j) % 3, sx + (right - sx) * f / FLY, sy + (by - r - 4 - sy) * f / FLY - isin(f * 128 / FLY) * 22 / 256, 0);
        }
    }
    int mine = me >= 0 && m->here[me] && !g->piece[me].wait && !g->done, dy = 0;
    while (mine && fits(g, &g->piece[me], 0, dy + 1, g->piece[me].turn)) dy++;
    if (dy) draw_piece(&g->piece[me], me, x0, y0, dy, 2); // where mine will land: under everything that still falls
    for (int p = 0; p < MAXP; p++) if (m->here[p] && p != me && !g->piece[p].wait && !g->done) draw_piece(&g->piece[p], p, x0, y0, 0, 0);
    if (mine) draw_piece(&g->piece[me], me, x0, y0, 0, 1);

    // left: who has which color. Below you: your next present
    int y = 32;
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int happy = (g->cheer && now - g->cheer < 50) || g->done;
        mini(m, p, since < 50 ? MINI_HIT : happy ? MINI_CHEER : MINI_DOWN, side, y - (happy ? now / 6 & 1 : 0) * 2, 0, me);
        if (p == me) {
            Piece next = { .shape = g->piece[p].next };
            int up = top_row(next.shape);
            int s = wide ? 4 : 6, at = wide ? y + 16 : y + 26; // 6 px blocks, so the shape reads well (0145). wide: no room for the word
            if (!wide) text_at(clampi(side - text_width("Next") / 2, 1, 60), y + 18, "Next", WHITE);
            for (int i = 0; i < shapes[next.shape].n; i++) {
                int a, b;
                where(next.shape, 0, i, &a, &b);
                draw_cell(side - shapes[next.shape].size * s / 2 + a * s, at + (b - up) * s, look(&next, p, i), s);
            }
            y += wide ? 8 : 18;
        }
        y += 33;
    }

    // right: the meter with its two stars, and Santa's bag that gets fuller
    int mh = 78, my = 26, part = mh * full / g->goal, mw = wide ? 4 : 5; // mw: half the meter's width
    rect(right - mw, my - 2, mw * 2, mh + 4, dark); rect(right - mw + 1, my - 1, mw * 2 - 2, mh + 2, RGB(232, 240, 255)); rect(right - mw + 2, my, mw * 2 - 4, mh, RGB(40, 48, 96));
    rect(right - mw + 2, my + mh - part, mw * 2 - 4, part, RGB(56, 200, 88)); rect(right - mw + 3, my + mh - part, 1, part, RGB(176, 248, 168));
    if (!m->endless) { small_star(right, my + mh / 2, g->packed * 2 >= g->goal); small_star(right, my, g->packed >= g->goal); }
    int gulp = 0;
    for (int i = 0; i < 4; i++) if (g->last[i].t && now - g->last[i].t >= FLY - 8 && now - g->last[i].t < FLY + 4) gulp = 1;
    int rw = r + gulp, cloth = RGB(192, 48, 56); // a sack with a fur edge, and presents that look out
    if (full) sprite(&art_present, 0, right - (full * 2 > g->goal && !wide ? 3 : 0), by - r - 5, 0);
    if (full * 2 > g->goal && !wide) sprite(&art_present, 1, right + 4, by - r - 4, 0);
    disc(right, by, rw + 1, r + 1, dark); rect(right - rw - 1, by, rw * 2 + 3, r + 2, dark);
    disc(right, by, rw, r, cloth); rect(right - rw, by, rw * 2 + 1, r + 1, cloth);
    rect(right + rw - 2, by, 3, r + 1, wine); rect(right - rw, by + r - 1, rw * 2 + 1, 2, wine);
    rect(right - rw + 2, by - 1, 1, r - 2, RGB(240, 112, 112));
    int fur = wide ? 6 : 8;
    rect(right - fur, by - r - 1, fur * 2 + 1, 6, dark); rect(right - fur + 1, by - r, fur * 2 - 1, 4, RGB(255, 255, 255)); rect(right - fur + 1, by - r + 3, fur * 2 - 1, 1, RGB(184, 208, 232));

    // the top line
    if (busy) rect(0, 0, GW, y0 - 1, RGB(8, 8, 40));
    snprintf(t, sizeof t, m->endless ? "Rows %d" : "Rows %d/%d", g->packed, g->goal);
    text_at(4, 8, t, g->packed >= g->goal && !m->endless ? GREEN : WHITE);
    int left = (TIME - g->time + 59) / 60;
    snprintf(t, sizeof t, "%d:%02d", left / 60, left % 60);
    if (m->endless) snprintf(t, sizeof t, "Speed %d", level(g, m));
    text_at(236 - text_width(t), 8, t, left <= 10 && !m->endless ? RED : WHITE);
    if (!m->endless) for (int i = 0, fast = TIME - g->time - FAST; i < 3; i++) // the stars so far. The third one blinks and goes when it's too late for it
        if (i < 2 || m->stars > 2 || fast >= 0) small_star(174 + i * 8, 7, m->stars > i || (i == 2 && fast < 300 && now / 8 & 1));
    int band = text_width("All packed!") * 2 + 8;
    if (band < W) band = W;
    int banner = g->done && !m->over; // "Finish!" comes in the same place
    if (banner) shade(band > W ? 120 - band / 2 : x0, 48, band, 30, dark, 24);
    if (banner) text_big(120, 70 - clampi(g->done, 0, 10), "All packed!", YELLOW, 2);
    else if (g->done) return;
    else if (since < 80) text(120, 8, g->lost ? "Over the top!" : "Whoops!", RED);
    else if (g->cheer && now - g->cheer < 50) text(120, 8, g->chain ? "Chain!" : g->combo > 2 ? "Super pack!" : g->combo == 2 ? "Double!" : "Packed!", YELLOW);
    else if (high && now / 10 % 4) text(120, 8, "Too high!", RED);
}

// ---- for the menus
static void icon(int x, int y, int tick) { // a present falls into the last gap
    static const struct { int8_t x, y; int16_t v; } at[12] = {
        { 0, 12, 3 | 32 | BOW }, { 1, 12, 3 | 16 }, { 5, 12, 2 | 128 }, { 0, 20, 1 | 32 }, { 1, 20, 1 | 16 | 32 | BOW }, { 2, 20, 1 | 16 }, { 4, 20, 2 | 32 }, { 5, 20, 2 | 16 | 64 | BOW },
        { 2, 0, 4 | 32 }, { 3, 0, 4 | 16 | 32 | 128 | BOW }, { 4, 0, 4 | 16 }, { 3, 8, 4 | 64 } };
    int t = tick % 96, fall = clampi(t / 4 - 4, 0, 12);
    rect(x, y, 48, 32, RGB(32, 40, 96));
    for (int i = 0; i < 12; i++) draw_cell(x + at[i].x * 8, y + at[i].y + (i > 7 ? fall : 0), at[i].v, 8);
    if (t > 66 && t < 88) shade(x, y + 12, 48, 16, RGB(255, 255, 255), t / 4 & 1 ? 26 : 12);
    rect(x, y + 28, 48, 4, RGB(208, 32, 48)); rect(x, y + 28, 48, 1, RGB(248, 200, 64));
}
// Everyone looks for a low place without holes, near their own part of the sleigh. Line 0: move, a bit of DOWN, then UP. Line 1: turns.
// The first rows wait for line 2.
static int demo(const void *state, const Match *m, int p, int line) {
    const Stack *g = state;
    const Piece *q = &g->piece[p];
    int t = m->tick + p * 5, best = -99999, to_x = q->x, to_turn = q->turn, fills = 0;
    if (q->wait) return q->wait > 6 ? m->held[p] & BTN_UP : 0; // so you can see the button
    if (line == 1 && !p && q->shape == O_SHAPE) return t % 20 < 8 ? BTN_UP : 0; // turning a square shows nothing
    if (line == 1 && !p) return m->tick % 30 > 11 ? 0 : m->tick / 30 % 4 < 2 ? BTN_A : BTN_B;
    for (int turn = 0; turn < 4; turn++) for (int x = -2; x < g->cols; x++) {
        Piece c = *q;
        int v = 0, rows = 0;
        c.x = x; c.turn = turn;
        if (!fits(g, &c, 0, 0, turn)) continue;
        while (fits(g, &c, 0, 1, turn)) c.y++;
        for (int i = 0; i < shapes[c.shape].n; i++) {
            int a, b, n = 0;
            where(c.shape, turn, i, &a, &b);
            a += x; b += c.y;
            v += b * 6;
            if (b < 0) { v -= 200; continue; }
            if (!(look(&c, p, i) & 128)) for (int y = b + 1; y < ROWS && !g->cell[y][a]; y++) v -= 30;
            for (int k = 0; k < g->cols; k++) n += g->cell[b][k] != 0;
            for (int j = 0; j < shapes[c.shape].n; j++) { int e, f; where(c.shape, turn, j, &e, &f); n += c.y + f == b; }
            rows += n == g->cols;
        }
        v = v * 4 / shapes[c.shape].n + (!rows ? 0 : !line && !p ? -150 : 60) - abs(x + shapes[c.shape].size / 2 - q->home) * (line == 0 || line == 1 ? 12 : 4) - abs(x - q->x) * 3 - (turn != q->turn);
        if (v > best) { best = v; to_x = x; to_turn = turn; fills = rows; }
    }
    if (to_turn != q->turn) return t % 16 > 7 ? 0 : ((to_turn - q->turn) & 3) < 3 ? BTN_A : BTN_B;
    if (to_x != q->x) return t % 16 > 7 ? 0 : to_x > q->x ? BTN_RIGHT : BTN_LEFT;
    if (p && fills && (line == 0 || line == 1)) return 0;
    if (!line && !p && q->y < 7) return BTN_DOWN;
    return t % (line ? 40 : 20) < 8 ? BTN_UP : 0;
}

// ---- the CPU players: they think first, turn and move press by press, and are not very tidy.
// Their form (0144, cpu_form -2 to 2): each step thinks and presses about 1/8 quicker or slower, and is about 1/8 tidier or sloppier
static uint32_t luck(const Match *m, int p, int k) { uint32_t h = (m->seed ^ (uint32_t)k * 2246822519u) + (uint32_t)(p + 1) * 2654435761u; h = (h ^ h >> 15) * 3266489917u; return (h ^ h >> 13) & 0xFFFF; }
static int cpu(const void *state, const Match *m, int p) {
    const Stack *g = state;
    const Piece *q = &g->piece[p];
    int born = g->landing[p].t, age = m->tick - born - WAIT, slow = (int)luck(m, p, 0) % 5, form = cpu_form(m, p), every = (15 + slow) * (8 - form) / 8, was = m->held[p], high = 0; // born: also the number of this present
    if (q->wait || g->done || g->lost) return 0;
    for (int x = 0; x < g->cols && !high; x++) high = g->cell[clampi(8 - g->people, 4, 6)][x] != 0; // hurry up
    age -= (30 + (int)luck(m, p, born) % 30) * (8 - form) / 8 / (1 + high);
    if (age < 0) return 0;
    int at = age % every, side = was & (BTN_LEFT | BTN_RIGHT);
    if (at && (at != 6 || !side)) return was & (BTN_DOWN | (at < 6 ? 63 : BTN_LEFT | BTN_RIGHT));
    int top[COLS], full[ROWS] = { 0 }, best = -99999, to_x = q->x, to_turn = q->turn, deep = 0;
    for (int x = 0; x < g->cols; x++) { top[x] = ROWS; for (int y = ROWS - 1; y >= 0; y--) if (g->cell[y][x]) { top[x] = y; full[y]++; } }
    for (int turn = 0; turn < 4; turn++) {
        int cx[4], cy[4], n = shapes[q->shape].n, left = 9, right = 0, size = shapes[q->shape].size;
        for (int i = 0; i < n; i++) { where(q->shape, turn, i, &cx[i], &cy[i]); if (cx[i] < left) left = cx[i]; if (cx[i] > right) right = cx[i]; }
        for (int x = -left; x + right < g->cols; x++) {
            int y = ROWS, v = 0, rows = 0;
            for (int i = 0; i < n; i++) if (top[x + cx[i]] - 1 - cy[i] < y) y = top[x + cx[i]] - 1 - cy[i];
            if (y < q->y && (x != q->x || turn != q->turn)) continue; // too high to get there
            for (int i = 0; i < n; i++) {
                int b = y + cy[i], under = 1, same = 0;
                v += b * 6;
                if (b < 0) { v -= 200; continue; }
                for (int j = 0; j < n; j++) { under &= !(cx[j] == cx[i] && cy[j] > cy[i]); same += cy[j] == cy[i]; }
                if (under) v -= (top[x + cx[i]] - 1 - b) * 30;
                rows += full[b] + same == g->cols;
            }
            int now_top[COLS], bump = 0; // how much bumpier it gets, with narrow gaps that only a long one could fill
            memcpy(now_top, top, sizeof now_top);
            for (int i = 0; i < n; i++) if (y + cy[i] < now_top[x + cx[i]]) now_top[x + cx[i]] = y + cy[i];
            for (int k = clampi(x + left - 1, 0, g->cols - 1); k <= clampi(x + right + 1, 0, g->cols - 1); k++)
                for (int was = 0; was < 2; was++) {
                    const int *h = was ? top : now_top;
                    int l = k ? h[k - 1] : -9, r = k < g->cols - 1 ? h[k + 1] : -9, sign = was ? -1 : 1; // the wall is high
                    if (k < g->cols - 1) bump += abs(h[k] - r) * sign;
                    if (h[k] - (l > r ? l : r) >= 2) bump += 3 * sign; // a well: lower than both sides
                }
            v = v * 4 / n - bump * 6 + (rows ? 60 : 0) - abs(x + size / 2 - q->home) * (high ? 1 : 4) - abs(x - q->x) * 3 - (turn != q->turn) * 4 + (int)luck(m, p, born * 128 + x * 4 + turn) % ((high ? 10 : 16) * (8 - form) / 8);
            for (int o = 0; o < MAXP; o++) if (o != p && m->here[o] && !g->piece[o].wait && g->piece[o].y > q->y && abs(g->piece[o].x - x) < 3) v -= 25; // someone else is already going there
            if (v > best) { best = v; to_x = x; to_turn = turn; deep = y; }
        }
    }
    if (side) return (side == BTN_RIGHT ? to_x - q->x : q->x - to_x) >= (at ? 3 : 5) ? side : 0; // a long way: keep holding it
    if (to_turn != q->turn) return ((to_turn - q->turn) & 3) < 3 ? BTN_A : BTN_B;
    if (to_x != q->x && fits(g, q, to_x > q->x ? 1 : -1, 0, q->turn)) return to_x > q->x ? BTN_RIGHT : BTN_LEFT;
    if (!high && age < 10 + g->people * 22 + slow * 8 + (int)luck(m, p, born + 1) % 60) return 0; // is this right?
    return deep > 4 && luck(m, p, born + 2) % 3 ? BTN_DOWN : BTN_UP;
}

// The results' fun line (0140): the most rows packed at once
static int fun(const void *state, const Match *m, char *t, int size) {
    const Stack *g = state;
    if (g->most < 2) return 0;
    if (g->most_by) snprintf(t, size, "%s packed %d rows at once!", names[m->who[g->most_by - 1]], g->most);
    else snprintf(t, size, "%d rows packed at once!", g->most);
    return 1;
}

static const Endless forever = { "Don't go over the top!", { "+: Move. Down: faster. Up: drop", "A: Turn. B: Turn back", "Over the top once: it ends!" }, "rows", 1, 1 };
const GameDef game_stack = { "Present Stack", "Fill rows with presents", { "+: Move. Down: faster. Up: drop", "A: Turn. B: Turn back", "Don't leave holes!" },
                             4, 1, SONG_HORSE, GAME(Stack), start, step, draw, TEAMS_NO, icon, demo, cpu, .endless = &forever,
                             .own = "rows", .fun = fun };
