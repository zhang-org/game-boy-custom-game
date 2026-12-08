// Light Trails: everyone keeps running and leaves a string of Christmas lights. Touch a string (your own too) or the
// fence and you're out. A point for everyone you outlast.
// - Turn in four directions on a grid. A hops over a string (then it recharges), B sprints while the energy lasts.
// - Strings have small gaps. The string of someone who is out blinks and goes off after a second.
// - The fence closes in later, so a round always ends. 2 people: first to 3 wins. More: 3 rounds.
// - Kind to thumbs and Wi-Fi: after a bump you still have GRACE frames to turn or hop, a turn that is a bit too early
//   waits until there's room, and people who are out within TIE frames of each other tie.
#include "../park.h"

enum { W = 56, H = 36, CELL = 4, LEFT = 8, TOP = 17 };  // the grid, and where it is on the screen
enum { STEP = 1024, GRACE = 7, TIE = 10, WAIT = 14, AIR = 4, HOP_WAIT = 300, ENERGY = 90 * 4, OFF = 60 };
enum { SHUT = 12 * 60, LOOK_TIME = 80, END_TIME = 130, LAST_START = 70 * 60 }; // with 2 people, no new round after LAST_START
enum { RUN, LOOK, END };
enum { RIGHT, DOWN, WEST, UP, NONE = 9 };               // d ^ 2 is the opposite of d
static const int DX[4] = { 1, 0, -1, 0 }, DY[4] = { 0, 1, 0, -1 };

typedef struct {
    int32_t phase, t, wait, round;      // t: frames of running this round
    int16_t out[MAXP];                  // the frame they went out, 0: still in
    int16_t prog[MAXP];                 // on the way to the next cell, 0 to STEP
    int16_t hop[MAXP], energy[MAXP];    // frames until the next hop; sprint energy
    int16_t total[MAXP];                // points of the earlier rounds
    uint8_t in[MAXP];                   // plays this round
    uint8_t x[MAXP], y[MAXP], dir[MAXP], came[MAXP]; // came: the direction they entered this cell
    uint8_t want[MAXP], then[MAXP], keep[MAXP];      // the next turn, the one after it, and how long they're remembered
    uint8_t stuck[MAXP], air[MAXP], extra[MAXP], len[MAXP];
    uint8_t grid[H][W];                 // 0, or seat + 1, the direction in (<< 4) and out (<< 6)
} Lights;

static int close_time(const Match *m) { return (m->players < 3 ? 10 : 16) * 60; }
// the fence: how many cells are closed on the left and right, and at the top and bottom
static void fence(const Match *m, int t, int *fx, int *fy) {
    int w = m->players < 3 ? 22 : m->players < 5 ? 25 : 28, h = m->players < 3 ? 14 : m->players < 5 ? 16 : 18;
    int shut = clampi(t - close_time(m), 0, SHUT);
    *fx = W / 2 - w + w * shut / SHUT;
    *fy = H / 2 - h + h * shut / SHUT;
}

static void next_round(Lights *g, Match *m) {
    int seat[MAXP], n = 0, fx, fy;
    memset(g->grid, 0, sizeof g->grid);
    g->t = g->wait = 0;
    for (int p = 0; p < MAXP; p++) {
        g->in[p] = m->here[p];
        if (m->here[p]) seat[n++] = p;
    }
    for (int i = n - 1; i > 0; i--) { int j = rnd(m, i + 1), s = seat[i]; seat[i] = seat[j]; seat[j] = s; }
    // a ring around the middle, everyone running around it the same way
    fence(m, 0, &fx, &fy);
    int turn = rnd(m, 256), mirror = rnd(m, 2);
    for (int i = 0; i < n; i++) {
        int p = seat[i], a = (turn + i * 256 / n) & 255;
        int x = (W / 2 - fx) * 5 / 8 * icos(a) / 256, y = (H / 2 - fy) * 5 / 8 * isin(a) / 256, d = ((a + 76) >> 6) & 3;
        if (mirror) { x = -x; if (!(d & 1)) d ^= 2; }
        g->x[p] = W / 2 + x - (x < 0);
        g->y[p] = H / 2 + y - (y < 0);
        g->dir[p] = g->came[p] = d;
        g->want[p] = g->then[p] = NONE;
        g->out[p] = g->prog[p] = g->hop[p] = 0;
        g->energy[p] = ENERGY;
        g->stuck[p] = g->air[p] = g->extra[p] = g->len[p] = g->keep[p] = 0;
    }
}
static void start(void *state, Match *m) { next_round(state, m); } // the countdown already shows where you are: run at GO

static int running(const Lights *g, int p) { return g->in[p] && !g->out[p]; }
static int inside(const Lights *g, const Match *m, int x, int y) {
    int fx, fy;
    fence(m, g->t, &fx, &fy);
    return x >= fx && x < W - fx && y >= fy && y < H - fy;
}
static int taken(const Lights *g, int p, int x, int y) { // by a string or someone's feet
    if (g->grid[y][x]) return 1;
    for (int q = 0; q < MAXP; q++) if (q != p && running(g, q) && !g->air[q] && g->x[q] == x && g->y[q] == y) return 1;
    return 0;
}
static int can_go(const Lights *g, const Match *m, int p, int d) {
    int x = g->x[p] + DX[d], y = g->y[p] + DY[d];
    return inside(g, m, x, y) && (g->air[p] || !taken(g, p, x, y));
}

static int points(const Lights *g, int p) { // how many they outlasted this round
    int n = 0;
    for (int q = 0; q < MAXP; q++) if (g->in[p] && q != p && g->in[q] && g->out[q] && (!g->out[p] || g->out[q] + TIE < g->out[p])) n++;
    return n;
}

static void buttons(Lights *g, Match *m, int p) {
    static const uint8_t pad[4] = { BTN_RIGHT, BTN_DOWN, BTN_LEFT, BTN_UP };
    if (g->keep[p] && !--g->keep[p]) g->want[p] = g->then[p] = NONE;
    for (int d = 0; d < 4; d++) {
        if (!(m->pressed[p] & pad[d])) continue;
        if (g->want[p] == NONE) { if ((d ^ g->dir[p]) & 1) { g->want[p] = d; g->keep[p] = WAIT; } }
        else if ((d ^ g->want[p]) & 1) { g->then[p] = d; g->keep[p] = WAIT; }
        else { g->want[p] = d; g->then[p] = NONE; g->keep[p] = WAIT; } // changed their mind
    }
}

static void run(Lights *g, Match *m) {
    uint8_t go[MAXP] = {0}, dead[MAXP] = {0}, tx[MAXP], ty[MAXP];
    int t = ++g->t, pace = t < 60 ? 110 + t * 7 / 4 : clampi(215 + (t - 60) / 14, 215, 280); // a slow start, then a bit faster (50 to 66 pixels a second)
    if (t == close_time(m)) sfx(m, SFX_RUMBLE, EVERYONE);
    for (int p = 0; p < MAXP; p++) {
        if (g->in[p] && g->out[p] && t == g->out[p] + OFF) // their lights go off
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if ((g->grid[y][x] & 15) == p + 1) g->grid[y][x] = 0;
        if (!running(g, p)) continue;
        if (!m->here[p]) { dead[p] = 1; continue; }
        buttons(g, m, p);
        if (g->hop[p] && !--g->hop[p]) sfx(m, SFX_GLINT, p);
        if ((m->pressed[p] & BTN_A) && !g->hop[p]) { g->air[p] = AIR; g->extra[p] = 0; g->hop[p] = HOP_WAIT; sfx(m, SFX_JUMP, p); }
        int speed = pace;
        if (!(m->held[p] & BTN_B)) g->energy[p] = clampi(g->energy[p] + 1, 0, ENERGY);
        else if (g->energy[p] >= 4) {
            if (m->pressed[p] & BTN_B) sfx(m, SFX_WHOOSH, p);
            g->energy[p] -= 4;
            speed = pace * 8 / 5;
        }
        g->prog[p] += speed;
    }
    // where everyone wants to go, all from the same picture, so the order of the seats doesn't matter
    for (int p = 0; p < MAXP; p++) {
        if (!running(g, p) || dead[p] || g->prog[p] < STEP) continue;
        if (g->want[p] != NONE && (can_go(g, m, p, g->want[p]) || !can_go(g, m, p, g->dir[p]))) {
            g->dir[p] = g->want[p];
            g->want[p] = g->then[p];
            g->then[p] = NONE;
            g->keep[p] = g->want[p] == NONE ? 0 : WAIT;
        }
        tx[p] = g->x[p] + DX[g->dir[p]];
        ty[p] = g->y[p] + DY[g->dir[p]];
        go[p] = can_go(g, m, p, g->dir[p]) ? 1 : 2; // 2: bump
    }
    for (int p = 0; p < MAXP; p++) for (int q = 0; q < p; q++) // two for the same cell: both bump
        if (go[p] && go[q] && !g->air[p] && !g->air[q] && tx[p] == tx[q] && ty[p] == ty[q]) go[p] = go[q] = 2;
    for (int p = 0; p < MAXP; p++) {
        if (go[p] == 2) {
            g->prog[p] = STEP;
            if (++g->stuck[p] > GRACE) dead[p] = 1;
        } else if (go[p]) {
            g->len[p] = (g->len[p] + 1) % 25;
            if (!g->air[p] && g->len[p] > 3) g->grid[g->y[p]][g->x[p]] = (p + 1) | g->came[p] << 4 | g->dir[p] << 6;
            g->x[p] = tx[p];
            g->y[p] = ty[p];
            g->came[p] = g->dir[p];
            g->prog[p] = g->stuck[p] ? 0 : g->prog[p] - STEP;
            g->stuck[p] = 0;
        }
    }
    for (int p = 0; p < MAXP; p++) { // landing; on top of a string the hop goes on a little
        if (go[p] != 1 || !g->air[p] || --g->air[p]) continue;
        if (!taken(g, p, g->x[p], g->y[p])) sfx(m, SFX_LAND, p);
        else if (g->extra[p] < 3) { g->extra[p]++; g->air[p] = 1; }
        else dead[p] = 1;
    }
    // ran into each other: both out
    uint8_t both[MAXP] = {0};
    for (int p = 0; p < MAXP; p++) for (int q = 0; q < MAXP; q++)
        if (dead[p] && m->here[p] && go[p] == 2 && go[q] == 2 && !g->air[p] && !g->air[q] &&
            ((tx[p] == g->x[q] && ty[p] == g->y[q] && tx[q] == g->x[p] && ty[q] == g->y[p]) || (p != q && tx[p] == tx[q] && ty[p] == ty[q] && !taken(g, p, tx[p], ty[p])))) both[q] = 1;
    int left = 0, last = 0, crash = 0;
    for (int p = 0; p < MAXP; p++) {
        if (running(g, p) && (dead[p] || both[p])) {
            g->out[p] = t;
            g->air[p] = 0;
            if (!crash++) sfx(m, SFX_CRASH, EVERYONE);
            sfx(m, SFX_HURT, p);
        }
        left += running(g, p);
        if (g->in[p] && g->out[p] > last) last = g->out[p];
    }
    if (left <= 1 && t > last + TIE + 2) {
        g->phase = END;
        for (int p = 0; p < MAXP; p++) if (running(g, p)) { g->air[p] = 0; sfx(m, SFX_RECORD, p); }
    }
}

static void step(void *state, Match *m) {
    Lights *g = state;
    if (g->phase == RUN) {
        run(g, m);
        for (int p = 0; p < MAXP; p++) m->score[p] = g->total[p] + points(g, p);
    } else if (g->phase == LOOK) {
        for (int p = 0; p < MAXP; p++) if (running(g, p)) { buttons(g, m, p); if (g->keep[p]) g->keep[p] = WAIT; } // a first turn may be chosen already
        if (++g->wait >= LOOK_TIME) { g->phase = RUN; sfx(m, SFX_GO, EVERYONE); }
    } else if (++g->wait >= END_TIME && !m->over) {
        int best = 0, done;
        for (int p = 0; p < MAXP; p++) { g->total[p] = m->score[p]; if (m->score[p] > best) best = m->score[p]; }
        done = m->players < 3 ? best >= 3 || g->round >= 6 || m->tick > LAST_START : g->round >= 2;
        if (done || count_here(m) < 2) { m->over = 1; return; }
        g->round++;
        g->phase = LOOK;
        next_round(g, m);
        sfx(m, SFX_COUNTDOWN, EVERYONE);
    }
}

// ---- the picture
#define SNOW RGB(96, 120, 184)
#define SNOW_DARK RGB(80, 104, 168)
#define SNOW_LIGHT RGB(128, 152, 208)
#define WOODS RGB(32, 40, 88)
#define WIRE RGB(16, 32, 40)

static const char *const tree[] = {
    "....w....", "...wSk...", "..kwGgk..", "..wGGgk..", ".kGGgggk.", "..wwGgk..", ".wGGGggk.", "kGGGggggk", ".kkknkkk.", "...knk...",
};

static void bulb(int x, int y, int color, int dark, int shine) { // x, y: the middle
    rect(x - 2, y - 1, 5, 3, WIRE);
    rect(x - 1, y - 2, 3, 5, WIRE);
    rect(x - 1, y - 1, 3, 3, color);
    if (shine == 0) rect(x - 1, y - 1, 2, 2, RGB(255, 255, 255));
    else if (shine == 1) { rect(x - 1, y + 1, 3, 1, dark); rect(x + 1, y, 1, 1, dark); }
    else rect(x - 1, y - 1, 1, 1, RGB(255, 255, 255));
}
static void wire(int x, int y, int side) { // from the middle of a cell to one side
    if (side == RIGHT) rect(x, y, 3, 1, WIRE);
    else if (side == DOWN) rect(x, y, 1, 3, WIRE);
    else if (side == WEST) rect(x - 1, y, 2, 1, WIRE);
    else rect(x, y - 1, 1, 2, WIRE);
}

static void draw_field(const Lights *g, const Match *m, int ox, int oy) {
    int fx, fy;
    fence(m, g->t, &fx, &fy);
    int x0 = ox + fx * CELL, y0 = oy + fy * CELL, w = (W - 2 * fx) * CELL, h = (H - 2 * fy) * CELL;
    fill(WOODS);
    for (int i = 0; i < 130; i++) rect(i * 89 % 240, 14 + i * 53 % 152, 1 + i % 2, 1, RGB(56, 72, 128));
    for (int r = 0; r < 14; r++) for (int c = 0; c < 18; c++) { // trees wherever the fence leaves room
        int x = c * 14 + r % 2 * 7 + c * r % 3, y = 20 + r * 11;
        if (y < 165 && (x + 5 < x0 - 4 || x - 5 > x0 + w + 4 || y + 5 < y0 - 4 || y - 5 > y0 + h + 4)) art(tree, 10, x, y, 0);
    }
    if (w > 0 && h > 0) {
        rect(x0 - 5, y0 - 5, w + 10, h + 10, RGB(24, 16, 32)); // the fence: rails, then posts with snow on top
        rect(x0 - 4, y0 - 4, w + 8, h + 8, RGB(168, 104, 56));
        rect(x0 - 2, y0 - 2, w + 4, h + 4, RGB(104, 56, 32));
        for (int x = x0 - 4; x < x0 + w + 4; x += 8) for (int s = 0; s < 2; s++) { int y = s ? y0 + h : y0 - 5; rect(x, y, 4, 5, RGB(104, 56, 32)); rect(x, y, 4, 2, RGB(240, 248, 255)); }
        for (int y = y0 + 4; y < y0 + h; y += 8) for (int s = 0; s < 2; s++) { int x = s ? x0 + w : x0 - 4; rect(x, y, 4, 4, RGB(104, 56, 32)); rect(x, y, 4, 2, RGB(240, 248, 255)); }
        rect(x0, y0, w, h, SNOW);
        for (int i = 0; i < 150; i++) { // little dents and sparkles
            int x = ox + i * 97 % (W * CELL - 4), y = oy + i * 61 % (H * CELL - 2);
            if (x < x0 || y < y0 || x + 4 > x0 + w || y + 2 > y0 + h) continue;
            if (i % 3) rect(x, y, 3, 1, SNOW_DARK); else rect(x, y, 2, 1, SNOW_LIGHT);
        }
        if (g->t > close_time(m) - 90 && m->tick / 8 % 2) { frame(x0, y0, w, h, RGB(248, 64, 56)); frame(x0 + 1, y0 + 1, w - 2, h - 2, RGB(248, 64, 56)); }
    }
    // the strings: first the glow on the snow, then wire, then bulbs
    for (int pass = 0; pass < 3; pass++) for (int y = fy; y < H - fy; y++) for (int x = fx; x < W - fx; x++) {
        int c = g->grid[y][x], p = (c & 15) - 1, cx = ox + x * CELL + 1, cy = oy + y * CELL + 1;
        if (!c) continue;
        int lit = !g->out[p] || m->tick / 5 % 2;
        if (pass == 1) { wire(cx, cy, (c >> 4 & 3) ^ 2); wire(cx, cy, c >> 6); }
        else if ((x + y) & 1) continue;
        else if (pass == 0) { if (lit) shade(cx - 4, cy - 4, 9, 9, seat_color[p], 9); }
        else bulb(cx, cy, lit ? seat_color[p] : RGB(56, 64, 88), seat_shade[p], lit ? (x * 5 + y * 3 + m->tick / 14) & 3 : 3);
    }
}

static void bar(int x, int y, int w, int now, int full, int color) {
    rect(x - 1, y - 1, w + 2, 4, RGB(16, 16, 32));
    rect(x, y, w, 2, RGB(72, 80, 120));
    rect(x, y, w * clampi(now, 0, full) / full, 2, color);
}

// like mini(), but with a smaller ring, and a bulb on the exact spot that touches things
static void runner(const Match *m, int p, int frame, int x, int y, int up, int flip, int me) {
    ellipse(x, y + 1 - up, 7, 3, seat_shade[p]);
    ellipse(x, y - up, 7, 3, seat_color[p]);
    sprite(&art_mini[m->who[p]], frame, x, y - 6 - up, flip);
    if (!up) bulb(x, y, seat_color[p], seat_shade[p], m->tick / 6 % 2 * 2);
    if (p == me) sprite(&art_arrow, m->tick / 16 & 1, x, y - 20 - up, 0);
}

static void draw_person(const Lights *g, const Match *m, int p, int ox, int oy, int me) {
    static const int look[4] = { MINI_SIDE, MINI_DOWN, MINI_SIDE, MINI_UP };
    int d = g->dir[p], cx = ox + g->x[p] * CELL + 1, cy = oy + g->y[p] * CELL + 1, go = g->stuck[p] ? 2 : g->prog[p] * CELL / STEP;
    int x = cx + DX[d] * go, y = cy + DY[d] * go, up = 0;
    if (g->out[p]) {
        int age = g->t - g->out[p] + (g->phase == END ? g->wait : 0);
        if (age > 90) return;
        if (age < 18) sprite(&art_splat, age / 6, x, y - 3, 0);
        if (age < OFF || age / 4 % 2) mini(m, p, age < 10 ? MINI_HIT : MINI_LYING, x, y - 4 - (age < 10 ? isin(age * 12) / 40 : 0), d == WEST, -1);
        return;
    }
    if (!g->air[p] && (g->len[p] + 1) % 25 > 3 && g->phase != LOOK && g->t) { wire(cx, cy, g->came[p] ^ 2); line(cx, cy, x, y, WIRE); }
    if (g->air[p]) {
        int full = AIR * STEP, now = g->extra[p] ? full / 2 : (AIR - g->air[p]) * STEP + g->prog[p];
        up = 3 + 9 * (now / 64) * ((full - now) / 64) / (32 * 32);
        disc(x, y + 1, 5, 2, RGB(48, 64, 120));
    }
    if (g->phase == END) { runner(m, p, MINI_CHEER, x, y, abs(isin(g->wait * 6)) / 48, 0, me); return; }
    int moving = g->phase == RUN && g->t, sprint = moving && (m->held[p] & BTN_B) && g->energy[p] >= 4;
    if (sprint || (g->air[p] && up < 6)) for (int i = 0; i < 2; i++) // snow behind the shoes
        sprite(&art_puff, (m->tick / 3 + i) % 3, x - DX[d] * (6 + i * 5), y - DY[d] * (6 + i * 5), 0);
    runner(m, p, look[d] + (moving && !up ? walk_frame(m->tick * (sprint ? 2 : 1)) : up ? 1 : 0), x, y, up, d == WEST, me);
    if (!moving) for (int i = 0; i < 3; i++) { // where you'll run
        int far = 11 + i * 5 + (p == me ? m->tick / 8 % 3 : 0);
        rect(x + DX[d] * far - 1, y + DY[d] * far - 1, 3, 3, WIRE);
        rect(x + DX[d] * far - (p == me), y + DY[d] * far - (p == me), p == me ? 2 : 1, p == me ? 2 : 1, p == me ? RGB(255, 255, 255) : seat_color[p]);
    }
    if (p == me && g->hop[p] && moving) bar(x - 5, y + 6, 10, HOP_WAIT - g->hop[p], HOP_WAIT, RGB(248, 216, 64)); // the hop is recharging
    if (sprint && p == me) bar(x - 5, y + 9, 10, g->energy[p], ENERGY, RGB(80, 232, 248));
}

static void draw(const void *state, const Match *m, int me) {
    const Lights *g = state;
    char t[40];
    int ox = LEFT, oy = TOP, n = 0, i = 0;
    for (int p = 0; p < MAXP; p++) {
        if (g->phase == RUN && g->in[p] && g->out[p] && g->t - g->out[p] < 8) oy = TOP + g->t % 2; // a little shake
        n += m->here[p];
    }
    draw_field(g, m, ox, oy);

    // top: everyone's points; a bulb goes dark when they're out
    rect(0, 0, GW, 12, RGB(16, 16, 40));
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int wide = n < 4 ? 80 : 240 / n, x = 120 - n * wide / 2 + i++ * wide, on = running(g, p);
        if (n < 4) snprintf(t, sizeof t, "%s %d", names[m->who[p]], (int)m->score[p]); else snprintf(t, sizeof t, "%d", (int)m->score[p]);
        x += (wide - text_width(t) - 9) / 2;
        if (p == me) rect(x - 3, 11, text_width(t) + 14, 1, RGB(248, 216, 64));
        disc(x + 3, 6, 3, 3, on ? seat_color[p] : RGB(56, 64, 88));
        if (on) rect(x + 2, 4, 2, 2, RGB(255, 255, 255));
        text_at(x + 9, 6, t, p == me ? YELLOW : WHITE);
    }
    // bottom: your hop and sprint
    rect(0, 167, GW, 13, RGB(16, 16, 40));
    int warn = g->t - close_time(m);
    if (g->phase == RUN && warn > -60 && warn < 80) text(120, 173, "The fence closes in!", warn / 8 % 2 ? YELLOW : RED);
    else if (me >= 0 && running(g, me)) {
        text_at(22, 173, g->hop[me] ? "A: wait" : "A: Hop!", g->hop[me] ? WHITE : YELLOW);
        bar(68, 173, 40, HOP_WAIT - g->hop[me], HOP_WAIT, RGB(248, 216, 64));
        text_at(128, 173, "B: Sprint", WHITE);
        bar(184, 173, 40, g->energy[me], ENERGY, RGB(80, 232, 248));
    } else if (me >= 0 && g->in[me] && g->phase == RUN) text(120, 173, m->players > 2 && g->round == 2 ? "Out! Who will be last?" : "Out! Back in the next round", WHITE);

    for (int y = 0; y < H; y++) for (int p = 0; p < MAXP; p++) if (g->in[p] && g->y[p] == y && p != me) draw_person(g, m, p, ox, oy, me);
    if (me >= 0 && g->in[me]) draw_person(g, m, me, ox, oy, me);
    for (int p = 0; p < MAXP; p++) {
        int age = g->t - g->out[p] + (g->phase == END ? g->wait : 0);
        if (g->in[p] && g->out[p] && age < 50) text(ox + g->x[p] * CELL, clampi(oy + g->y[p] * CELL - 18 - age / 8, 24, 160), "Out!", p == me ? YELLOW : WHITE);
    }

    if (g->phase == LOOK) {
        snprintf(t, sizeof t, m->players < 3 ? "Round %d" : "Round %d of 3", (int)g->round + 1);
        text_big(120, 88, t, YELLOW, 1 + (m->players < 3));
    } else if (g->phase == END && !m->over) {
        int won = -1, y = 88;
        for (int p = 0; p < MAXP; p++) if (running(g, p)) won = p;
        if (won >= 0) { snprintf(t, sizeof t, won == me ? "You win!" : "%s wins!", names[m->who[won]]); if (abs(TOP + g->y[won] * CELL - 88) < 30) y = g->y[won] > H / 2 ? 48 : 128; }
        else strcpy(t, "A tie!");
        text_big(120, y, t, YELLOW, 2);
    }
}

const GameDef game_lights = { "Light Trails", "Don't touch the lights or fence!", { "+: Turn. You run by yourself", "A: Hop over a string of lights", "B: Hold to sprint" },
                              8, 0, SONG_FLAPPY, GAME(Lights), start, step, draw };
