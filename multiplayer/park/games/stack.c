// Present Stack (together): everyone drops their own wrapped presents into the same sleigh, all at the same time.
// A full row gets packed into Santa's bag. Pack 8 + 2 rows per player within 2 minutes.
// - Falling presents pass through each other. When one lands, falling ones that overlap it are pushed up.
// - Stack over the top: "Whoops!", the top 5 rows fall off and 10 seconds are lost. Never game over.
// - Elves help: every few seconds one puts a small present in a hole that is covered from above.
// - Stars: half the goal 1, the goal 2, the goal with 30 seconds left 3. If someone leaves, the rest of the goal shrinks.
#include "../park.h"

enum { ROWS = 15, COLS = 20, CELL = 9, TOP = 16, TIME = 120 * 60, FAST = 30 * 60, LOST = 10 * 60, FLASH = 26, FLY = 40, SPILL = 60, WAIT = 14, LOCK = 30, SAFE = 300 };
enum { SHAPES = 8, BOW = 256, ELF = 11 };
// A cell in the sleigh: 0 is empty, else seat + 1 (ELF: from an elf), plus the sides where its present goes on (16 left, 32 right, 64 up, 128 down), plus BOW.
typedef struct { int32_t x, y, shape, turn, next, fall, lock, moves, repeat, wait, home, soft; } Piece; // wait: frames until the next one appears
typedef struct { int32_t t, x, y, w, from; } Landing; // the last landing, for the picture
typedef struct { int32_t t, y, seat; } Packed;
typedef struct {
    int32_t cols, goal, packed, people;
    int32_t time, done;             // frames used (with the lost ones); done counts up once the goal is reached
    int32_t whoops, fined, cheer;   // ticks of the last ones, 0: never
    int32_t combo;                  // rows packed at once
    int32_t elf, elf_x, elf_y;      // tick and place of the last elf present
    uint16_t cell[ROWS][COLS], spilled[5][COLS];
    uint8_t flash[ROWS];
    Piece piece[MAXP];
    Landing landing[MAXP];
    Packed last[4];
    int32_t next_last;
} Stack;

// Our presents. size: the square they turn in
static const struct { int8_t size, n, at[4][2]; } shapes[SHAPES] = {
    { 2, 2, { { 0, 0 }, { 1, 0 } } },                           // 2 in a row
    { 3, 3, { { 1, 1 }, { 0, 1 }, { 2, 1 } } },                 // 3 in a row
    { 2, 3, { { 0, 1 }, { 0, 0 }, { 1, 1 } } },                 // small corner
    { 4, 4, { { 1, 1 }, { 0, 1 }, { 2, 1 }, { 3, 1 } } },       // 4 in a row
    { 2, 4, { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } } },       // square
    { 3, 4, { { 0, 1 }, { 0, 0 }, { 1, 1 }, { 2, 1 } } },       // long corners
    { 3, 4, { { 2, 1 }, { 2, 0 }, { 1, 1 }, { 0, 1 } } },
    { 3, 4, { { 1, 1 }, { 1, 0 }, { 0, 1 }, { 2, 1 } } },       // with a bump
};
static const int8_t lucky[16] = { 0, 0, 0, 1, 1, 2, 2, 2, 3, 3, 4, 4, 5, 6, 7, 7 }; // how often each comes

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

static int pick(Match *m, int not_this) { int s = lucky[rnd(m, 16)]; return s == not_this ? lucky[rnd(m, 16)] : s; }
static void unstick(Stack *g, Piece *p) { // up, until it is free
    if (p->wait || fits(g, p, 0, 0, p->turn)) return;
    while (!fits(g, p, 0, 0, p->turn)) p->y--;
    p->lock = 0;
}
static void appear(Stack *g, Match *m, Piece *p) {
    p->shape = p->next;
    p->next = pick(m, p->shape);
    p->turn = p->fall = p->lock = p->moves = p->wait = p->soft = 0; // soft: DOWN counts only after it was let go once
    p->x = clampi(p->home - shapes[p->shape].size / 2, 0, g->cols - shapes[p->shape].size);
    p->y = shapes[p->shape].n > 2 && shapes[p->shape].at[0][1] == 1 && (p->shape == 1 || p->shape == 3) ? -1 : 0; // flat ones start in the top row
    unstick(g, p);
}
static void start(void *state, Match *m) {
    Stack *g = state;
    int n = count_here(m), k = 0;
    if (n < 1) n = 1;
    g->people = n;
    g->cols = clampi(8 + 3 * n, 11, COLS);
    g->goal = 8 + 2 * n;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) {
        g->piece[p].home = g->cols * (2 * k++ + 1) / (2 * n);
        g->piece[p].next = pick(m, -1);
        appear(g, m, &g->piece[p]);
    }
}

static void whoops(Stack *g, Match *m) {
    memcpy(g->spilled, g->cell, sizeof g->spilled);
    memset(g->cell, 0, sizeof g->spilled);
    memset(g->flash, 0, 5);
    for (int x = 0; x < g->cols; x++) g->cell[5][x] &= (uint16_t)~64;
    g->whoops = m->tick + 1;
    if (!g->done && (!g->fined || m->tick - g->fined > SAFE)) { g->fined = m->tick + 1; g->time += LOST; } // not twice in a few seconds
    sfx(m, SFX_CRASH, EVERYONE);
}
static void full_rows(Stack *g, Match *m) {
    int rows = 0;
    for (int y = 0; y < ROWS; y++) {
        int full = !g->flash[y];
        for (int x = 0; x < g->cols && full; x++) full = g->cell[y][x] != 0;
        if (!full) continue;
        g->flash[y] = FLASH;
        rows++;
    }
    if (rows) {
        int before = g->packed;
        g->packed += rows;
        g->combo = rows;
        g->cheer = m->tick + 1;
        if (!g->done && g->packed >= g->goal) { g->done = 1; sfx(m, SFX_RECORD, EVERYONE); }
        else sfx(m, before * 2 < g->goal && g->packed * 2 >= g->goal ? SFX_POINT : rows > 1 ? SFX_PERFECT : SFX_BELLS, EVERYONE);
    }
}
static void land(Stack *g, Match *m, int seat, int from) {
    Piece *p = &g->piece[seat];
    int over = 0, left = COLS, right = 0, low = 0;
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
    full_rows(g, m);
    if (over) whoops(g, m);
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

static void elf(Stack *g, Match *m) { // fills a covered hole in the row that is closest to full
    int best = COLS, bx = 0, by = 0;
    uint8_t covered[COLS] = { 0 };
    for (int y = 0; y < ROWS; y++) {
        int empty = 0, hole = -1;
        for (int x = 0; x < g->cols; x++) {
            if (g->cell[y][x]) covered[x] = 1;
            else { empty++; if (covered[x]) hole = x; }
        }
        if (hole >= 0 && empty <= best) { best = empty; bx = hole; by = y; }
    }
    if (best == COLS) return;
    g->cell[by][bx] = ELF | BOW;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && !g->piece[p].wait && !fits(g, &g->piece[p], 0, 0, g->piece[p].turn)) { g->cell[by][bx] = 0; return; } // someone is just sliding in there
    g->elf = m->tick + 1; g->elf_x = bx; g->elf_y = by;
    if (g->cols < COLS) sfx(m, SFX_GLINT, EVERYONE); // with 4 players they come too often for a sound
    full_rows(g, m);
}

static void steer(Stack *g, Match *m, int seat) {
    Piece *p = &g->piece[seat];
    int held = m->held[seat], hit = m->pressed[seat], side = held & (BTN_LEFT | BTN_RIGHT), moved = 0;
    int dir = side == BTN_LEFT ? -1 : side == BTN_RIGHT ? 1 : 0;
    if (!(held & BTN_DOWN)) p->soft = 1; // a thumb still down from the last present does not rush this one
    int down = held & BTN_DOWN && p->soft;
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
        for (int i = 0; i < 9; i++) if (fits(g, p, kick[i][0], kick[i][1], turn)) {
            p->x += kick[i][0]; p->y += kick[i][1]; p->turn = turn;
            moved = 1;
            sfx(m, SFX_FLAP, seat);
            break;
        }
    }
    if (hit & BTN_UP && !side) { // not with left or right: that's a thumb that slipped
        int from = p->y;
        while (fits(g, p, 0, 1, p->turn)) p->y++;
        land(g, m, seat, from);
        return;
    }
    if (!fits(g, p, 0, 1, p->turn)) { // it lies on something: a moment to still slide it
        if (moved && p->moves < 10) { p->moves++; p->lock = 0; }
        p->lock += down ? 3 : 1;
        p->fall = 0;
        if (p->lock >= LOCK) land(g, m, seat, p->y);
        return;
    }
    p->lock = 0; // it is in the air again (the row below it was packed)
    int speed = down ? 3 : 26 - clampi(m->tick / 600, 0, 12);
    if (++p->fall >= speed) { p->fall = 0; p->y++; }
}

static void step(void *state, Match *m) {
    Stack *g = state;
    int people = count_here(m);
    if (people < g->people && people > 0) {
        int left = g->goal - g->packed;
        if (left > 0) g->goal = g->packed + (left * people + g->people - 1) / g->people; // a smaller rest for fewer people
        g->people = people;
    }
    for (int y = 0; y < ROWS; y++) if (g->flash[y] && --g->flash[y] == 0) {
        pack_row(g, m, y);
        for (int p = 0; p < MAXP; p++) if (m->here[p]) unstick(g, &g->piece[p]);
    }
    if (g->done) { if (++g->done > 80) m->over = 1; }
    else {
        for (int p = 0; p < MAXP && !g->done; p++) if (m->here[p]) steer(g, m, p);
        int every = g->cols <= 14 ? 420 : g->cols <= 17 ? 210 : 120; // a wider sleigh is harder: more elves
        if (!g->done && m->tick % every == every - 1) elf(g, m);
        if (!g->done) {
            g->time++;
            int left = TIME - g->time;
            if (left <= 0) { g->time = TIME; m->over = 1; }
            else if (left <= 600 && left % 60 == 0) sfx(m, SFX_COUNTDOWN, EVERYONE);
        }
    }
    m->stars = g->packed >= g->goal ? TIME - g->time >= FAST ? 3 : 2 : g->packed * 2 >= g->goal;
}

// ---- the picture
static void draw_cell(int x, int y, int v, int s) { // s: 9 in the sleigh, 5 for "next"
    int seat = (v & 15) - 1, elf = seat == ELF - 1, dark = RGB(24, 16, 40), in = s - 1, mid = in / 2 - 1, w = s > 5 ? 2 : 1;
    int ribbon = seat == 3 || seat == 5 || seat == 7 ? seat == 3 ? RGB(216, 40, 48) : RGB(255, 255, 255) : RGB(255, 232, 136);
    int color = elf ? RGB(224, 248, 232) : seat_color[seat], low = elf ? RGB(128, 184, 160) : seat_shade[seat];
    if (elf) ribbon = RGB(24, 152, 72);
    if (s <= 5) mid = 1;
    if (!(v & 240)) v |= BOW; // a piece that was cut off gets its own bow
    rect(x, y, s, s, color);
    if (!(v & 64)) shade(x, y, s, 1, RGB(255, 255, 255), 16);
    if (!(v & 16)) shade(x, y, 1, s, RGB(255, 255, 255), 12);
    if (!(v & 128)) rect(x, y + in - 1, s, 1, low);
    if (v & (16 | BOW)) rect(x, y + mid, mid + w, w, ribbon);
    if (v & (32 | BOW)) rect(x + mid, y + mid, s - mid, w, ribbon);
    if (v & (64 | BOW)) rect(x + mid, y, w, mid + w, ribbon);
    if (v & (128 | BOW)) rect(x + mid, y + mid, w, s - mid, ribbon);
    if (!(v & 128)) rect(x, y + in, s, 1, dark);
    if (!(v & 32)) rect(x + in, y, 1, s, dark);
    if (v & BOW && s > 5) { // two loops and a knot
        rect(x + 1, y + 2, 2, 2, ribbon); rect(x + 5, y + 2, 2, 2, ribbon);
        rect(x + 3, y + 3, 2, 2, low);
    }
}
static void draw_piece(const Piece *p, int seat, int x0, int y0, int dy, int how) { // how: 0 whole, 1 mine (white edge), 2 ghost
    static const int8_t side[4][5] = { { 16, 0, 0, 1, CELL }, { 32, CELL - 1, 0, 1, CELL }, { 64, 0, 0, CELL, 1 }, { 0, 0, CELL - 1, CELL, 1 } };
    for (int i = 0; i < shapes[p->shape].n; i++) {
        int x, y, v = look(p, seat, i);
        where(p->shape, p->turn, i, &x, &y);
        y += p->y + dy;
        if (y < 0) continue;
        x = x0 + (p->x + x) * CELL; y = y0 + y * CELL;
        if (how < 2) draw_cell(x, y, v, CELL);
        else shade(x, y, CELL, CELL, seat_color[seat], 9);
        if (how) for (int e = 0; e < 4; e++) if (!(v & (e == 3 ? 128 : side[e][0]))) rect(x + side[e][1], y + side[e][2], side[e][3], side[e][4], how == 1 ? RGB(255, 255, 255) : seat_color[seat]);
    }
}
static void small_star(int x, int y, int on) {
    static const char *const lit[] = { "...k...", "..kYk..", "kkkYkkk", "kYYYYYk", ".kYYYk.", "kYYkYYk", "kkk.kkk" }, *const off[] = { "...k...", "..kek..", "kkkekkk", "keeeeek", ".keeek.", "keekeek", "kkk.kkk" };
    art(on ? lit : off, 7, x, y, 0);
}

static void draw(const void *state, const Match *m, int me) {
    const Stack *g = state;
    char t[40];
    int W = g->cols * CELL, H = ROWS * CELL, x0 = 120 - W / 2, y0 = TOP, now = m->tick + 1, base = TOP + H;
    int since = g->whoops ? now - g->whoops : 9999;
    if (since < 24) x0 += (since / 2 & 1 ? 1 : -1) * (24 - since) / 8;
    backdrop(&art_night, 0, 0);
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
        for (int x = 0; x < g->cols; x++) if (g->cell[y][x]) draw_cell(x0 + x * CELL, y0 + y * CELL, g->cell[y][x], CELL);
        if (g->flash[y]) { // a white flash, from the middle to the sides
            int k = FLASH - g->flash[y], half = clampi(k * W / 20, 0, W / 2);
            shade(x0 + W / 2 - half, y0 + y * CELL, half * 2, CELL, RGB(255, 255, 255), k / 3 & 1 ? 30 : 18);
        }
    }
    if (g->elf && now - g->elf < 30) { // sparkles around an elf's present
        int k = now - g->elf, x = x0 + g->elf_x * CELL + 4, y = y0 + g->elf_y * CELL + 4;
        for (int i = 0; i < 8; i++) { int d = 3 + k / 3; rect(x + icos(i * 32 + k * 2) * d / 256, y + isin(i * 32 + k * 2) * d / 256, 2, 2, i & 1 ? RGB(255, 255, 255) : RGB(120, 248, 144)); }
        if (k < 12 && k / 3 & 1) rect(x - 4, y - 4, CELL, CELL, RGB(255, 255, 255));
    }
    // danger: a red glow at the top when the stack is high
    int high = 0;
    for (int y = 0; y < 4; y++) for (int x = 0; x < g->cols; x++) high |= g->cell[y][x];
    if (high) shade(x0, y0, W, 5, RGB(255, 48, 48), 10 + (now / 8 & 1) * 10);

    if (me >= 0 && m->here[me] && !g->piece[me].wait && !g->done) {
        int dy = 0;
        while (fits(g, &g->piece[me], 0, dy + 1, g->piece[me].turn)) dy++;
        if (dy) draw_piece(&g->piece[me], me, x0, y0, dy, 2);
    }
    for (int p = 0; p < MAXP; p++) { // where things just landed
        const Landing *l = &g->landing[p];
        int k = l->t ? now - l->t : 99, x = x0 + l->x * CELL, y = y0 + (l->y + 1) * CELL;
        if (k < 8 && l->from + 1 < l->y) { int top = y0 + clampi(l->from, 0, ROWS) * CELL; shade(x, top, l->w * CELL, clampi(y - top, 0, H), RGB(255, 255, 255), 12 - k * 3 / 2); }
        if (k < 15) { sprite(&art_puff, k / 5, x - k / 3, y - 3, 1); sprite(&art_puff, k / 5, x + l->w * CELL + k / 3, y - 3, 0); }
    }
    for (int k = 0; k < 2; k++) for (int p = 0; p < MAXP; p++)  // mine on top
        if (m->here[p] && (p == me) == k && !g->piece[p].wait && !g->done) draw_piece(&g->piece[p], p, x0, y0, 0, k);

    // the top rows that fell off
    if (since < SPILL) for (int y = 0; y < 5; y++) for (int x = 0; x < g->cols; x++) if (g->spilled[y][x]) {
        int out = x * 2 < g->cols ? -1 : 1;
        draw_cell(x0 + x * CELL + out * since * (2 + (x * 5 + y * 3) % 4) / 2, y0 + y * CELL - since * 2 + since * since / (10 + (x + y) % 3), (g->spilled[y][x] & 15) | BOW, CELL);
    }

    // left: who has which color. Below you: your next present
    int y = 32, side = (120 - W / 2 - 4) / 2;
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int happy = (g->cheer && now - g->cheer < 50) || g->done;
        mini(m, p, since < 50 ? MINI_HIT : happy ? MINI_CHEER : MINI_DOWN, side, y - (happy ? now / 6 & 1 : 0) * 2, 0, me);
        if (p == me) {
            Piece next = { .shape = g->piece[p].next };
            int up = next.shape == 1 || next.shape == 3;
            text_at(clampi(side - text_width("Next") / 2, 1, 60), y + 18, "Next", WHITE);
            for (int i = 0; i < shapes[next.shape].n; i++) {
                int a, b;
                where(next.shape, 0, i, &a, &b);
                draw_cell(side - shapes[next.shape].size * 5 / 2 + a * 5, y + 26 + (b - up) * 5, look(&next, p, i), 5);
            }
            y += 18;
        }
        y += 33;
    }

    // right: the meter with its two stars, and Santa's bag that gets fuller
    int right = 226, full = clampi(g->packed, 0, g->goal), mh = 78, my = 26, part = mh * full / g->goal;
    rect(right - 5, my - 2, 10, mh + 4, dark); rect(right - 4, my - 1, 8, mh + 2, RGB(232, 240, 255)); rect(right - 3, my, 6, mh, RGB(40, 48, 96));
    rect(right - 3, my + mh - part, 6, part, RGB(56, 200, 88)); rect(right - 2, my + mh - part, 1, part, RGB(176, 248, 168));
    small_star(right, my + mh / 2, g->packed * 2 >= g->goal);
    small_star(right, my, g->packed >= g->goal);
    int r = 7 + 4 * full / g->goal, gulp = 0;
    for (int i = 0; i < 4; i++) if (g->last[i].t && now - g->last[i].t >= FLY - 8 && now - g->last[i].t < FLY + 4) gulp = 1;
    int by = 150 - r, rw = r + gulp, cloth = RGB(192, 48, 56); // a sack with a fur edge, and presents that look out
    if (full) sprite(&art_present, 0, right - (full * 2 > g->goal ? 3 : 0), by - r - 5, 0);
    if (full * 2 > g->goal) sprite(&art_present, 1, right + 4, by - r - 4, 0);
    disc(right, by, rw + 1, r + 1, dark); rect(right - rw - 1, by, rw * 2 + 3, r + 2, dark);
    disc(right, by, rw, r, cloth); rect(right - rw, by, rw * 2 + 1, r + 1, cloth);
    rect(right + rw - 2, by, 3, r + 1, wine); rect(right - rw, by + r - 1, rw * 2 + 1, 2, wine);
    rect(right - rw + 2, by - 1, 1, r - 2, RGB(240, 112, 112));
    rect(right - 8, by - r - 1, 17, 6, dark); rect(right - 7, by - r, 15, 4, RGB(255, 255, 255)); rect(right - 7, by - r + 3, 15, 1, RGB(184, 208, 232));
    for (int i = 0; i < 4; i++) { // packed rows fly into it
        const Packed *q = &g->last[i];
        int k = q->t ? now - q->t : 99;
        if (k < FLY + 4) for (int j = 0; j < 8; j++) {
            int f = clampi(k * 5 / 4 - (7 - j), 0, FLY), sx = x0 + W * (2 * j + 1) / 16, sy = y0 + q->y * CELL + 4;
            if (f >= FLY) continue;
            sprite(&art_present, (q->seat + j) % 3, sx + (right - sx) * f / FLY, sy + (by - r - 4 - sy) * f / FLY - isin(f * 128 / FLY) * 22 / 256, 0);
        }
    }

    // the top line
    snprintf(t, sizeof t, "Rows %d/%d", g->packed, g->goal);
    text_at(4, 8, t, g->packed >= g->goal ? GREEN : WHITE);
    int left = (TIME - g->time + 59) / 60;
    snprintf(t, sizeof t, "%d:%02d", left / 60, left % 60);
    text_at(236 - text_width(t), 8, t, (g->fined && now - g->fined < 90 && now / 6 & 1) || left <= 10 ? RED : WHITE);
    if (left * 60 >= FAST && !g->done) for (int i = 0; i < 3; i++) small_star(190 - i * 8, 7, 1); // still time for three stars
    if (g->done) shade(x0, 48, W, 30, dark, 24);
    if (g->done) text_big(120, 70 - clampi(g->done, 0, 10), "All packed!", YELLOW, 2);
    else if (since < 80) text(120, 8, now - g->fined < 80 ? "Whoops! -10 sec" : "Whoops!", RED);
    else if (g->cheer && now - g->cheer < 50) text(120, 8, g->combo > 2 ? "Super pack!" : g->combo == 2 ? "Double!" : "Packed!", YELLOW);
}

const GameDef game_stack = { "Present Stack", "Fill whole rows with presents", { "+: Move. Down: faster. Up: drop", "A: Turn. B: Turn back", "Elves help to fill hidden holes" },
                             4, 1, SONG_CLIMB_GIFT, GAME(Stack), start, step, draw };
