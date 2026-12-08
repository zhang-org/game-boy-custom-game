// Giant Snowball: everyone together rolls one huge snowball down a twisty mountain path to the village.
// Walk against the ball to push it. Hold A next to it to slow it down, or to pull it with you. B throws a snowball that breaks
// logs and ice and puts out fires. Heaps of snow make the ball bigger; hitting things, fires and falls make it smaller.
// Over an edge without a bank: a new ball, a bit smaller, at the last flag.
// Stars: 1 for reaching the ice slide, 2 for the village, 3 for the village with a big ball. Time limit 3 minutes.
#include "../park.h"

enum { F = 4096 };                                  // the ball counts in 1/4096 pixel, people in 1/256 (ONE)
enum { LIMIT = 180 * 60, SLEEP = 45 * 60, GOAL_X = 160, GOAL_Y = 2996, END_Y = 3056, SMALL = 12, START = 14, BIG = 22, HUGE_R = 28 };
enum { ROLL, FALL, DROP, HOME };                    // what the ball is doing
enum { FALL_T = 90, DROP_T = 100, HOME_T = 210, FLAT_T = 60, SAFE_T = 100 };
enum { SAY_NONE, SAY_OHNO, SAY_FLAG, SAY_HEAVE, SAY_BIG, SAY_CAREFUL, SAY_PUSH };

// ---- the course. Each row holds from its y to the next one: the path's left and right side, what it is like, and where it pulls
enum { LE = 1, RE = 2, BRIDGE = 4, ICE = 8, SOFT = 16 };    // LE, RE: no bank on the left, right
typedef struct { int16_t y, side[2]; uint8_t is; int16_t gx, gy; } Part;
static const Part part[] = {
    {    0, { 140, 260 }, 0, 0, 0 },                        // 1 the meadow: learn to push
    {  190, { 140, 260 }, 0, 0, 14 },
    {  320, { 205, 315 }, 0, 0, 0 },
    {  470, { 185, 290 }, LE, -16, 10 },                    // 2 the ledge: it leans to the edge
    {  620, {  70, 190 }, LE, -16, 0 },
    {  700, {  40, 160 }, LE, 0, 0 },
    {  800, {  40, 160 }, LE | RE, 0, 0 },
    {  880, {  30, 170 }, LE | RE, 0, 0 },                  // 3 the two bridges
    {  930, {  74, 126 }, LE | RE | BRIDGE, 0, 0 },
    { 1060, {  74, 126 }, LE | RE, 0, 0 },
    { 1105, {  40, 180 }, LE | RE, 0, 0 },
    { 1180, {  50, 180 }, LE | RE, 0, 0 },
    { 1225, { 108, 160 }, LE | RE | BRIDGE, 0, 0 },
    { 1360, { 164, 216 }, LE | RE, 0, 0 },
    { 1410, { 120, 260 }, 0, 0, 0 },
    { 1490, { 130, 250 }, ICE, 0, 44 },                     // 4 the ice slide
    { 1640, { 215, 325 }, ICE, 0, 44 },
    { 1770, { 200, 310 }, ICE | LE, -4, 40 },
    { 1930, {  90, 210 }, LE, 0, 0 },
    { 2060, {  80, 220 }, 0, 0, 0 },
    { 2120, {  70, 250 }, SOFT, 0, 0 },                     // 5 deep snow and campfires
    { 2280, {  90, 280 }, SOFT, 0, 0 },
    { 2380, { 130, 250 }, 0, 0, 0 },
    { 2450, { 125, 235 }, 0, 0, 90 },                       // 6 the last hill
    { 2560, { 180, 290 }, LE, 0, 60 },
    { 2690, { 105, 215 }, LE | RE, 0, 0 },
    { 2770, { 130, 192 }, LE | RE | BRIDGE, 0, 0 },
    { 2860, { 130, 192 }, 0, 0, 0 },
    { 2910, {  85, 235 }, 0, 0, 0 },
    { 3300, {  85, 235 }, 0, 0, 0 }, { 3301, { 85, 235 }, 0, 0, 0 },
};
enum { PARTS = sizeof part / sizeof *part - 1 };
static const int16_t flag_y[] = { 110, 480, 870, 1140, 1430, 2080, 2420 };
enum { FLAGS = 7, ICE_FLAG = 4 };

enum { LOG, ROCK, FIRE };
static const struct { int16_t x, y, kind; } thing[] = {
    { 250, 292, LOG }, { 234, 386, LOG }, { 282, 386, LOG }, // first one alone, to learn B
    { 132, 600, ROCK }, { 72, 752, LOG }, { 102, 752, LOG }, { 132, 752, LOG },
    { 112, 1144, ROCK }, { 215, 1462, ROCK },
    { 246, 1640, ROCK }, { 284, 1772, ROCK }, { 150, 1960, ROCK },
    { 130, 2170, FIRE }, { 196, 2200, FIRE }, { 150, 2262, FIRE }, { 238, 2282, FIRE }, { 162, 2350, LOG }, { 198, 2350, LOG }, { 234, 2350, LOG },
    { 226, 2600, ROCK }, { 160, 2940, FIRE },
};
enum { THINGS = sizeof thing / sizeof *thing };
// heaps of snow, in little fields of w by h
static const struct { int16_t x, y, w, h; } field[] = {
    { 186, 190, 2, 5 }, { 285, 300, 2, 3 }, { 222, 420, 3, 2 }, { 160, 520, 2, 3 }, { 64, 670, 2, 4 }, { 120, 800, 2, 3 }, { 60, 1112, 2, 4 }, { 146, 1112, 2, 3 },
    { 150, 1420, 2, 4 }, { 236, 1570, 2, 3 }, { 292, 1610, 2, 4 }, { 222, 1700, 2, 4 }, { 118, 1905, 2, 5 }, { 180, 2000, 2, 4 }, { 92, 2150, 2, 5 }, { 160, 2205, 2, 3 },
    { 226, 2200, 2, 4 }, { 120, 2300, 2, 4 }, { 180, 2296, 2, 3 }, { 150, 2470, 2, 4 }, { 256, 2570, 2, 3 }, { 150, 2680, 2, 4 },
};
enum { FIELDS = sizeof field / sizeof *field, HEAP = 15, GROW = 60 };   // GROW: pixels / 256 for one heap

typedef struct { int32_t x, y, dir, flat, safe, wait, away, hold, push, moving; } Man;   // dir: 0 down, 1 up, 2 right, 3 left
typedef struct { int32_t x, y, vx, vy, left; } Shot;
typedef struct { int16_t x, y, kind, t; } Fx;                           // kind 0 puff, 1 splat, 2 steam, 3 chip
typedef struct {
    int32_t mode, t, x, y, vx, vy, r, ax, ay;       // the ball; r in 1/256 pixel, ax and ay: how far it has rolled (1/256 of an angle)
    int32_t flag, far, hurt, edge, shake;           // last flag, furthest y, can't be hit again yet, about to fall, the screen shakes
    int32_t sx, sy, still, idle;                    // for the nudge when it is stuck, and the end when nobody plays
    int32_t cx, cy, say, say_t, next_fx, big;       // the camera's middle in 1/16 pixel
    int32_t grown, help;  // help: falls since the last flag; every fall makes the next try a bit easier
    uint32_t eaten[FIELDS];
    uint8_t hp[THINGS];
    uint8_t shaking[THINGS];
    Man man[MAXP];
    Shot shot[8];
    Fx fx[16];
    int16_t track[48][2];
    int32_t tracks;
} Big;

// ---- the path
static int part_at(int y) { int i = 0; while (i < PARTS - 1 && y >= part[i + 1].y) i++; return i; }
static int edge_in(int i, int y16, int side) { // in 1/16 pixel, a smooth curve between two rows
    const Part *a = &part[i], *b = a + 1;
    int t = clampi((y16 - a->y * 16) * 16 / (b->y - a->y), 0, 256), s = t * t * (768 - 2 * t) >> 16;
    return a->side[side] * 16 + (b->side[side] - a->side[side]) * s / 16;
}
static int edge_at(int y, int side) { return edge_in(part_at(y), y * 16, side) >> 4; }
static int middle(int y) { return (edge_at(y, 0) + edge_at(y, 1)) / 2; }

static void puff(Big *g, int x, int y, int kind) { g->fx[g->next_fx++ & 15] = (Fx){ x, y, kind, 1 }; g->next_fx &= 15; }
static void say(Big *g, int what) { g->say = what; g->say_t = 80; }

static void beside(Big *g, Man *q, int nth, int count) { // back next to the ball: above it, side by side
    int y = clampi(g->y / F - (g->r >> 8) - 12, 24, END_Y - 8), x = g->x / F + (nth * 2 + 1 - count) * 9;
    q->x = clampi(x, edge_at(y, 0) + 7, edge_at(y, 1) - 7) * ONE;
    q->y = y * ONE;
    q->dir = q->flat = q->away = q->hold = 0;
    q->safe = 20;
    puff(g, q->x / ONE, y, 0);
}
static void everyone_beside(Big *g, const Match *m) { for (int p = 0, n = 0; p < MAXP; p++) if (m->here[p]) beside(g, &g->man[p], n++, count_here(m)); }

static void new_ball(Big *g) {
    int y = flag_y[g->flag];
    g->x = middle(y) * F; g->y = y * F;
    g->vx = g->vy = g->edge = g->still = 0;
    g->sx = g->x; g->sy = g->y;
    g->tracks = 0;
}
static void start(void *state, Match *m) {
    Big *g = state;
    g->r = START * 256;
    new_ball(g);
    g->cx = g->x / 256; g->cy = (flag_y[0] + 14) * 16;
    everyone_beside(g, m);
    memset(g->fx, 0, sizeof g->fx);
    g->say = SAY_PUSH; g->say_t = 600; // until the ball rolls
    for (int i = 0; i < THINGS; i++) g->hp[i] = thing[i].kind == FIRE ? 2 : 2 + (m->players + 1) / 2;
}

static void smaller(Big *g, int by) { g->r = g->r - by < SMALL * 256 ? SMALL * 256 : g->r - by; }

static void hit_thing(Big *g, Match *m, int i) {
    if (!g->hp[i]) return;
    g->hp[i]--;
    g->shaking[i] = 10;
    int x = thing[i].x, y = thing[i].y, fire = thing[i].kind == FIRE;
    puff(g, x, y - 4, fire ? 2 : 1);
    if (!g->hp[i]) {
        for (int k = 0; k < 4; k++) puff(g, x + (k & 1 ? 8 : -8), y + (k & 2 ? 4 : -8), fire ? 2 : 3);
        sfx(m, fire ? SFX_SPLASH : SFX_SMASH, EVERYONE);
    }
}

// ---- one frame of the ball against the path's sides. Banks stop it; over an open side it falls
static void sides(Big *g, Match *m) {
    int r = g->r >> 4, x = g->x >> 8, y = g->y >> 8; // all in 1/16 pixel here
    int lip = 5 * 16 + (r - SMALL * 16) / 2;    // a bigger ball falls sooner
    g->edge = 0;
    for (int side = 0; side < 2; side++) {
        int best[2] = { 1 << 20, 1 << 20 }, bx[2] = { 0, 0 }, by[2] = { 0, 0 }; // the nearest bank and the nearest open side
        int k = (y - r) / 128, last = (y + r) / 128, i = part_at(k * 8), x0 = edge_in(i, k * 128, side);
        if (k < 0) k = 0;
        for (; k <= last; k++) {
            int open = (part[i].is & (side ? RE : LE)) != 0;
            while (i < PARTS - 1 && (k + 1) * 8 >= part[i + 1].y) i++;
            int x1 = edge_in(i, (k + 1) * 128, side), dx = x1 - x0, dy = 128;
            int t = clampi((int)(((int64_t)(x - x0) * dx + (int64_t)(y - k * 128) * dy) * 256 / (dx * dx + dy * dy)), 0, 256);
            int px = x0 + dx * t / 256, py = k * 128 + dy * t / 256, d = isqrt((int64_t)(px - x) * (px - x) + (int64_t)(py - y) * (py - y));
            if (d < best[open]) { best[open] = d; bx[open] = px; by[open] = py; }
            x0 = x1;
        }
        int at = edge_in(part_at(y >> 4), y, side), outside = side ? x > at : x < at;
        for (int open = 0; open < 2; open++) {
            if (best[open] >= 1 << 20) continue;
            int d = best[open], nx = side ? -256 : 256, ny = 0;  // n points back to the path
            if (d > 8) { nx = (x - bx[open]) * 256 / d; ny = (y - by[open]) * 256 / d; if (outside) { nx = -nx; ny = -ny; } }
            if (outside) d = -d;
            if (open) {
                if (outside && best[0] < best[1]) continue; // it is in a bank, not over the edge
                if (d < lip) { g->mode = FALL; g->t = 0; g->help++; g->vx = -nx * 8; g->vy = -ny * 8; say(g, SAY_OHNO); sfx(m, SFX_BALL_FALL, EVERYONE); return; }
                if (d < lip + 9 * 16) { g->edge = 1; g->vx -= nx * 30 / 256; g->vy -= ny * 30 / 256; }
            } else if (d < r && (!outside || best[0] <= best[1])) {
                g->x += nx * (r - d); g->y += ny * (r - d);
                int v = (g->vx * nx + g->vy * ny) / 256;
                if (v < 0) { g->vx -= nx * v / 256 * 3 / 2; g->vy -= ny * v / 256 * 3 / 2; }
                if (v < -F * 3 / 4) { sfx(m, SFX_BUMP, EVERYONE); puff(g, bx[0] >> 4, by[0] >> 4, 0); g->shake = 6; }
                x = g->x >> 8; y = g->y >> 8;
            }
        }
    }
}

// ---- people
static const int way[4][2] = { { 0, 1 }, { 0, -1 }, { 1, 0 }, { -1, 0 } };
static void throw_ball(Big *g, Match *m, int p) {
    Man *q = &g->man[p];
    int x = q->x / ONE, y = q->y / ONE, best = 96, ax = way[q->dir][0] * 256, ay = way[q->dir][1] * 256;
    for (int i = 0; i < THINGS; i++) { // helps you aim at the nearest thing that isn't behind you
        int dx = thing[i].x - x, dy = thing[i].y - y;
        if (!g->hp[i] || abs(dy) > 96 || abs(dx) > 96) continue;
        int d = isqrt(dx * dx + dy * dy) + 1;
        if (d < best && dx * way[q->dir][0] + dy * way[q->dir][1] >= -8) { best = d; ax = dx * 256 / d; ay = dy * 256 / d; }
    }
    for (int i = 0; i < 8; i++) if (!g->shot[i].left) { g->shot[i] = (Shot){ q->x, q->y - 4 * ONE, ax * 3, ay * 3, 34 }; break; }
    q->wait = 22;
    sfx(m, SFX_WHOOSH, p);
}

static void move_people(Big *g, Match *m) {
    static const int strong[5] = { 256, 256, 220, 160, 125 }; // one person's part of the work. Only people who work count, so someone who just watches costs little
    int here = count_here(m), work = 0, r = g->r >> 8, rolling = g->mode == ROLL, fx = 0, fy = 0, holds = 0, pushing = 0, nth = 0;
    int vx0 = g->vx, vy0 = g->vy;
    for (int p = 0; p < MAXP; p++) {
        Man *q = &g->man[p];
        if (!m->here[p]) continue;
        nth++;
        q->push = q->hold = q->moving = 0;
        if (q->wait) q->wait--;
        if (q->safe) q->safe--;
        if (g->mode == HOME) { // everyone to a place next to the snowman
            q->x += (GOAL_X + (nth & 1 ? -1 : 1) * (nth > 2 ? 62 : 44)) * 16 - q->x / 16;
            q->y += (GOAL_Y + (nth > 2 ? 8 : 24)) * 16 - q->y / 16;
            q->flat = 0;
            continue;
        }
        if (q->flat) { if (!--q->flat) sfx(m, SFX_JUMP, p); }
        else {
            int b = m->held[p], dx = !!(b & BTN_RIGHT) - !!(b & BTN_LEFT), dy = !!(b & BTN_DOWN) - !!(b & BTN_UP), len = dx && dy ? 181 : 256;
            int bx = g->x / 16 - q->x, by = g->y / 16 - q->y, d = isqrt((int64_t)bx * bx + (int64_t)by * by) + 1, near = d < (r + 13) * ONE && rolling;
            int nx = bx * 256 / d, ny = by * 256 / d, speed = part[part_at(q->y / ONE)].is & SOFT ? 250 : 300;
            q->hold = (b & BTN_A) && near;
            if (dy) q->dir = dy < 0; else if (dx) q->dir = dx > 0 ? 2 : 3;
            q->moving = dx || dy;
            if (q->hold) {
                int low = part[part_at(g->y / F)].gx * -nx + part[part_at(g->y / F)].gy * -ny > 0; // on the low side: twice as strong
                holds += low ? 2 : 1;
                work += q->moving;
                fx += dx * len * 2 / 3; fy += dy * len * 2 / 3;
                q->x += vx0 / 16 + dx * len * 60 / 256; q->y += vy0 / 16 + dy * len * 60 / 256; // goes along with the ball
                if (d > (r + 9) * ONE) { q->x += nx * 2; q->y += ny * 2; }
                q->dir = abs(nx) > abs(ny) ? nx > 0 ? 2 : 3 : ny < 0;
            } else { q->x += dx * len * speed / 256; q->y += dy * len * speed / 256; }
            if ((m->pressed[p] & BTN_B) && !q->wait) throw_ball(g, m, p);
            // against the ball
            bx = g->x / 16 - q->x; by = g->y / 16 - q->y; d = isqrt((int64_t)bx * bx + (int64_t)by * by) + 1;
            nx = bx * 256 / d; ny = by * 256 / d;
            int touch = (r + 6) * ONE;
            if (rolling && d < touch) { // safe: can't be run over, but can do everything else
                int into = (dx * nx + dy * ny) * len / 256, at_me = -(vx0 * nx + vy0 * ny) / 256;
                if (into > 60 && !q->hold) {
                    fx += (nx + dx * len) / 2 * into / 256; fy += (ny + dy * len) / 2 * into / 256;
                    q->push = 1; pushing++; work++;
                }
                int out = touch - d > 3 * ONE ? 3 * ONE : touch - d;
                q->x -= nx * out / 256; q->y -= ny * out / 256;
                if (at_me > (q->hold ? 5 * F / 2 : F * 4 / 5) && into > -100) d = 0;    // run over
            }
            for (int i = 0; i < THINGS; i++) if (g->hp[i] && thing[i].kind == ROCK && abs(thing[i].y * ONE - q->y) < 14 * ONE) {
                int ox = q->x - thing[i].x * ONE, oy = q->y - thing[i].y * ONE, o = isqrt((int64_t)ox * ox + (int64_t)oy * oy) + 1;
                if (o < 14 * ONE) { q->x += (int64_t)ox * (14 * ONE - o) / o; q->y += (int64_t)oy * (14 * ONE - o) / o; }
            }
            for (int o = 0; o < MAXP; o++) if (o != p && m->here[o] && !g->man[o].flat) { // softly apart, so that you can see everyone
                int ox = q->x - g->man[o].x, oy = q->y - g->man[o].y;
                if (abs(ox) < 11 * ONE && abs(oy) < 7 * ONE) q->x += ox > 0 || (!ox && p > o) ? 90 : -90;
            }
            q->y = clampi(q->y, 22 * ONE, END_Y * ONE);
            int i = part_at(q->y / ONE), lo = edge_in(i, q->y / 16, 0) * 16 + 5 * ONE, hi = edge_in(i, q->y / 16, 1) * 16 - 5 * ONE;
            q->x = clampi(q->x, lo, hi);
            if (rolling && !q->safe) { // no room left between the ball and the side
                bx = g->x / 16 - q->x; by = g->y / 16 - q->y;
                if (!d || isqrt((int64_t)bx * bx + (int64_t)by * by) < (r - 6) * ONE) {
                    q->flat = FLAT_T; q->safe = SAFE_T; q->hold = q->push = 0;
                    sfx(m, SFX_SMASH, p);
                    puff(g, q->x / ONE, q->y / ONE, 0);
                }
            }
        }
        // left behind: back beside the ball
        int off = abs(q->x / 16 - g->cx) > 110 * 16 || q->y / 16 < g->cy - 60 * 16 || q->y / 16 > g->cy + 82 * 16; // under the top bar, or below the picture
        q->away = off && rolling ? q->away + 1 : 0;
        if (q->away > 40) { beside(g, q, nth - 1, here); sfx(m, SFX_JUMP, p); }
    }
    if (!rolling) return;
    int heavy = 92 * 38 * 256 / (g->r + 24 * 256);   // a bigger ball is slower to push
    int w = strong[clampi(work, 1, 4)], brake = holds * (g->edge ? 2 : 1) - pushing; // one who holds can't stop everyone who pushes. At an edge holding counts double
    g->vx += fx * w / 256 * heavy / 256; g->vy += fy * w / 256 * heavy / 256;
    if (brake > 0) { brake = clampi(brake * 12, 0, 48); g->vx -= g->vx / 256 * brake; g->vy -= g->vy / 256 * brake; }
    // 4 seconds of pushing without getting anywhere: a nudge to the middle
    if (abs(g->x - g->sx) > 8 * F || abs(g->y - g->sy) > 8 * F) { g->sx = g->x; g->sy = g->y; g->still = 0; }
    else if (pushing || g->edge || (holds && (fx || fy))) g->still++;
    if (g->still > 240) {
        int y = g->y / F;
        g->still = 0;
        g->vx = clampi(middle(y + 8) - g->x / F, -20, 20) * F / 14; g->vy = y < END_Y - 60 ? F / 2 : 0;
        for (int i = 0; i < THINGS; i++) if (abs(thing[i].x - g->x / F) < r + 22 && abs(thing[i].y - y) < r + 22) hit_thing(g, m, i);
        say(g, SAY_HEAVE);
        sfx(m, SFX_BOUNCE, EVERYONE);
    }
}

static void roll_ball(Big *g, Match *m) {
    int i = part_at(g->y / F), is = part[i].is, slow = is & ICE ? 100 : is & SOFT ? 32 : 40, r = g->r >> 8;
    g->vx += part[i].gx; g->vy += part[i].gy;
    g->vx -= g->vx / slow; g->vy -= g->vy / slow;
    if (is & BRIDGE) g->vx -= g->vx / 12;               // the planks keep it straight
    g->vx += clampi(middle(g->y / F + 12) - g->x / F, -12, 12) * clampi(g->help, 0, 4) * 3; // after a fall
    int v = isqrt((int64_t)g->vx * g->vx + (int64_t)g->vy * g->vy);
    if (v > 5 * F / 2) { g->vx = (int64_t)g->vx * (5 * F / 2) / v; g->vy = (int64_t)g->vy * (5 * F / 2) / v; }
    g->x += g->vx; g->y += g->vy;
    if (g->y < (22 + r) * F) { g->y = (22 + r) * F; g->vy = 0; }
    g->ax += g->vx / 16 * 41 / r; g->ay += g->vy / 16 * 41 / r;
    if (v > F * 4 / 5 && m->tick % 35 == 0) sfx(m, SFX_BALL_ROLL, EVERYONE); // it is 35 frames long
    if (g->say == SAY_PUSH && abs(g->y / F - flag_y[0]) + abs(g->x / F - middle(flag_y[0])) > 10) g->say_t = 0;
    if (v > F * 2 / 5 && m->tick % 14 == 0) puff(g, g->x / F - g->vx * r / v, g->y / F - g->vy * r / v + 2, 0);
    if (m->tick % 8 == 0 && v > F / 8) { g->track[g->tracks % 48][0] = g->x / F; g->track[g->tracks % 48][1] = g->y / F; g->tracks++; }
    if (g->hurt) g->hurt--;

    int x = g->x / F, y = g->y / F;
    for (i = 0; i < THINGS; i++) {
        int dx = x - thing[i].x, dy = y - thing[i].y, reach = r + (thing[i].kind == FIRE ? 0 : 9);
        if (!g->hp[i] || abs(dx) > reach || abs(dy) > reach) continue;
        int d = isqrt(dx * dx + dy * dy);
        if (d >= reach) continue;
        if (thing[i].kind == FIRE) { // melts, and after that the fire is out
            if (g->hurt) continue;
            smaller(g, 320); g->hurt = 16;
            hit_thing(g, m, i);
            sfx(m, SFX_SPLASH, EVERYONE);
            continue;
        }
        if (!d) { d = 1; dy = -1; }
        int nx = dx * 256 / d, ny = dy * 256 / d, at = (g->vx * nx + g->vy * ny) / 256;
        g->x += nx * (reach - d) * 8; g->y += ny * (reach - d) * 8;
        if (at >= 0) continue;
        g->vx -= nx * at / 256 * 3 / 2; g->vy -= ny * at / 256 * 3 / 2;
        if (at < -F / 4 && !g->hurt) { // a real bump: the ball loses snow, the thing breaks a bit
            smaller(g, 130); g->hurt = 40; g->shake = 10;
            hit_thing(g, m, i);
            sfx(m, SFX_CRASH, EVERYONE);
            puff(g, x - nx * r / 256, y - ny * r / 256, 1);
        }
    }
    for (i = 0; i < FIELDS; i++) {
        if (y + r < field[i].y - 8 || y - r > field[i].y + field[i].h * HEAP) continue;
        for (int k = 0; k < field[i].w * field[i].h; k++) {
            int dx = field[i].x + k % field[i].w * HEAP + k / field[i].w % 2 * 5 - x, dy = field[i].y + k / field[i].w * HEAP - y;
            if (g->eaten[i] >> k & 1 || dx * dx + dy * dy > r * r) continue;
            g->eaten[i] |= 1u << k;
            if (g->r < HUGE_R * 256) g->r += GROW;
            g->grown = 12;
            if (k % 2 == 0) sfx(m, SFX_SNOW_ROLL, EVERYONE);
        }
    }
    if (g->r >= BIG * 256 && !g->big) { g->big = 1; say(g, SAY_BIG); sfx(m, SFX_PERFECT, EVERYONE); }
    if (g->r < (BIG - 1) * 256) g->big = 0;
    int was = g->edge;
    sides(g, m);
    if (g->mode == ROLL && g->edge && !was && g->say_t < 30) { say(g, SAY_CAREFUL); sfx(m, SFX_MISS, EVERYONE); }

    y = g->y / F;
    if (g->mode != ROLL) return;
    if (y > g->far) g->far = y;
    if (g->flag + 1 < FLAGS && y >= flag_y[g->flag + 1]) { g->flag++; g->help = 0; say(g, SAY_FLAG); sfx(m, SFX_BELLS, EVERYONE); }
    if (y >= GOAL_Y - 20) { g->mode = HOME; g->t = 0; g->far = GOAL_Y; sfx(m, SFX_RECORD, EVERYONE); }
}

static void step(void *state, Match *m) {
    Big *g = state;
    g->t++;
    if (g->say_t) g->say_t--;
    if (g->shake) g->shake--;
    if (g->grown) g->grown--;
    for (int i = 0; i < 16; i++) if (g->fx[i].t && ++g->fx[i].t > 24) g->fx[i].t = 0;
    for (int i = 0; i < THINGS; i++) if (g->shaking[i]) g->shaking[i]--;
    g->idle++;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && m->held[p]) g->idle = 0;

    move_people(g, m);
    for (int i = 0; i < 8; i++) {
        Shot *s = &g->shot[i];
        if (!s->left) continue;
        s->x += s->vx; s->y += s->vy;
        if (!--s->left) { puff(g, s->x / ONE, s->y / ONE, 0); continue; }
        for (int k = 0; k < THINGS; k++) {
            int dx = s->x / ONE - thing[k].x, dy = s->y / ONE - thing[k].y + 3;
            if (g->hp[k] && dx * dx + dy * dy < 130) { hit_thing(g, m, k); sfx(m, SFX_BUMP, EVERYONE); s->left = 0; break; }
        }
    }
    if (g->mode == ROLL) roll_ball(g, m);
    else if (g->mode == FALL) {
        g->x += g->vx; g->y += g->vy; g->vy += 60;
        g->ay += 300;
        if (g->t >= FALL_T) {
            smaller(g, 2 * 256);
            new_ball(g);
            everyone_beside(g, m);
            g->mode = DROP; g->t = 0;
        }
    } else if (g->mode == DROP) {
        if (g->t == DROP_T - 1) { sfx(m, SFX_LAND, EVERYONE); g->shake = 10; for (int k = -1; k < 2; k++) puff(g, g->x / F + k * 12, g->y / F + 10, 0); }
        if (g->t >= DROP_T) { g->mode = ROLL; g->t = 0; }
    } else { // home: it rolls to its place and becomes a snowman
        int dx = GOAL_X * F - g->x, dy = GOAL_Y * F - g->y;
        g->x += dx / 20; g->y += dy / 20;
        g->ax += dx / 20 / 16 * 41 / (g->r >> 8); g->ay += dy / 20 / 16 * 41 / (g->r >> 8);
        if (g->t == 70 || g->t == 100) { sfx(m, SFX_LAND, EVERYONE); g->shake = 6; }
        if (g->t == 120) sfx(m, SFX_CHEER, EVERYONE);
        if (g->t >= HOME_T) m->over = 1;
    }
    int tx = g->x / 256, ty = g->mode == FALL ? g->cy : g->y / 256 + (g->mode == HOME ? -34 * 16 : 16 * 16);
    g->cx += (tx - g->cx) / 14; g->cy += (ty - g->cy) / 14;

    m->stars = g->mode == HOME ? g->r >= BIG * 256 ? 3 : 2 : g->flag >= ICE_FLAG;
    for (int p = 0; p < MAXP; p++) m->score[p] = g->far;
    if ((m->tick >= LIMIT && g->mode != HOME) || g->idle >= SLEEP) m->over = 1;
}

// ---- the picture
static unsigned mess(int a, int b) { unsigned h = a * 374761393u + b * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }

static void the_ball(const Big *g, int ox, int oy);
static int deep_down(const Big *g) { // a falling ball that is clear of the edge is below the land: from then on the land hides it
    int r = g->r >> 8;
    return g->mode == FALL && g->t * (38 + r) >= (5 + (r - SMALL) / 2 + r) * 76;
}
static void ground(const Big *g, int ox, int oy) { // ox, oy: what is at the top left
    enum { DEEP = 26, VOID = -9999 };
    const int snow = RGB(232, 240, 248), bank = RGB(192, 212, 240);
    int land[2][GH + DEEP], i = part_at(oy - DEEP), any = 0;
    // how far the land reaches on both sides, for every row. A bank goes on for ever
    for (int k = 0; k < GH + DEEP; k++) {
        int y = oy - DEEP + k;
        while (i < PARTS - 1 && y >= part[i + 1].y) i++;
        int is = part[i].is;
        land[0][k] = is & LE ? edge_in(i, y * 16, 0) / 16 - ox : -4000;
        land[1][k] = is & RE ? edge_in(i, y * 16, 1) / 16 - ox : 4000;
        if (is & (LE | RE)) any = 1;
        if (is & BRIDGE) land[0][k] += 9000; // no rock under a bridge
    }
    if (any) { // far below: a dark valley with little trees
        rect(0, 0, GW, GH, RGB(40, 56, 112));
        for (int k = 0; k < 46; k++) {
            unsigned h = mess(k, 7);
            int x = (int)((h % 280 + 2800 - ox / 3) % 280) - 20, y = (int)(((h >> 10) % 220 + 22000 - oy / 3) % 220) - 20;
            if (k < 8) { disc(x, y, 22, 6, RGB(56, 80, 144)); continue; }
            for (int j = 0; j < 7; j++) rect(x - j / 2, y + j, j / 2 * 2 + 1, 1, j < 2 ? RGB(128, 160, 208) : RGB(32, 72, 96));
        }
    }
    for (int sy = 0; any && sy < GH; sy++) { // the rock wall under the land above this row: dark at the bottom
        static const int deep[3] = { DEEP, 15, 4 }, tone[3] = { RGB(56, 64, 112), RGB(88, 100, 152), RGB(152, 176, 224) };
        for (int b = 0, k = sy + DEEP; b < 3; b++) {
            int lo = 4000, hi = -4000;
            for (int d = 1; d <= deep[b]; d++) { int l = land[0][k - d]; if (l < 4000) { if (l < lo) lo = l; if (land[1][k - d] > hi) hi = land[1][k - d]; } }
            if (lo < hi) { lo = clampi(lo, 0, GW); hi = clampi(hi, 0, GW); rect(lo, sy, hi - lo, 1, tone[b]); }
        }
    }
    if (deep_down(g)) the_ball(g, ox, oy);
    i = part_at(oy);
    for (int sy = 0; sy < GH; sy++) {
        int y = oy + sy, k = sy + DEEP;
        while (i < PARTS - 1 && y >= part[i + 1].y) i++;
        int is = part[i].is, L = edge_in(i, y * 16, 0) / 16 - ox, R = edge_in(i, y * 16, 1) / 16 - ox;
        if (is & BRIDGE) {
            int plank = y % 9;
            rect(L, sy, R - L, 1, plank == 0 ? RGB(72, 40, 24) : plank == 1 ? RGB(208, 152, 88) : y / 9 % 2 ? RGB(168, 104, 56) : RGB(152, 92, 48));
            if (plank > 2 && plank < 6) { rect(L + 8, sy, 5, 1, RGB(224, 232, 248)); rect(R - 14 + (y / 9 % 3), sy, 6, 1, RGB(224, 232, 248)); }
            for (int s = 0; s < 2; s++) { int x = s ? R - 2 : L; rect(x - 1, sy, 4, 1, RGB(64, 32, 24)); rect(x, sy, 2, 1, y % 27 < 5 ? RGB(248, 240, 208) : RGB(200, 48, 48)); }
            continue;
        }
        int path = is & ICE ? RGB(168, 224, 248) : is & SOFT ? RGB(216, 220, 248) : snow;
        if (!(is & LE)) rect(0, sy, clampi(L, 0, GW), 1, bank);
        if (!(is & RE)) rect(clampi(R, 0, GW), sy, GW - clampi(R, 0, GW), 1, bank);
        for (int s = 0; s < 2; s++) { // where a bank begins below an open side: a white top with a dark line
            int lines = 0, open = s ? RE : LE;
            for (int d = 1; d < 5 && !(is & open); d++) if (abs(land[s][k - d]) != 4000) { lines = d; break; }
            if (lines) rect(s ? clampi(R, 0, GW) : 0, sy, s ? GW - clampi(R, 0, GW) : clampi(L, 0, GW), 1, lines == 1 ? RGB(72, 88, 152) : RGB(252, 252, 255));
        }
        rect(L, sy, R - L, 1, path);
        if (is & ICE) { int s = (y * 2 + 10000) % 90; rect(L + (R - L) * s / 120, sy, 9, 1, RGB(216, 244, 255)); rect(L + (R - L) * s / 120 + 13, sy, 3, 1, RGB(216, 244, 255)); }
        // the sides: a white bank with a blue shadow, or a thin hard edge
        if (is & LE) { rect(L, sy, 2, 1, RGB(72, 88, 152)); rect(L + 2, sy, 2, 1, RGB(255, 255, 255)); }
        else { rect(L - 7, sy, 5, 1, RGB(252, 252, 255)); rect(L - 2, sy, 2, 1, RGB(104, 128, 192)); rect(L, sy, 4, 1, RGB(176, 200, 232)); }
        if (is & RE) { rect(R - 2, sy, 2, 1, RGB(72, 88, 152)); rect(R - 4, sy, 2, 1, RGB(255, 255, 255)); }
        else { rect(R + 2, sy, 5, 1, RGB(252, 252, 255)); rect(R, sy, 2, 1, RGB(104, 128, 192)); rect(R - 2, sy, 2, 1, RGB(176, 200, 232)); }
    }
}

static void on_land(int x, int y, int rx, int ry, int color, int ox, int oy) { // a shadow or a light on the ground: not in the air beside an open side
    for (int dy = -ry; dy <= ry; dy++) {
        int w = isqrt(rx * rx * (ry * ry - dy * dy) / (ry * ry)), lo = x - w, hi = x + w + 1, at = y + dy < 0 ? 0 : y + dy, is = part[part_at(at)].is;
        if (is & LE && lo < edge_at(at, 0)) lo = edge_at(at, 0);
        if (is & RE && hi > edge_at(at, 1)) hi = edge_at(at, 1);
        if (lo < hi) rect(lo - ox, y + dy - oy, hi - lo, 1, color);
    }
}

static void arrows(const Match *m, int ox, int oy) { // a hill: arrows that move the way it pulls. And dots in the snow
    for (int y = (oy / 22) * 22; y < oy + GH + 22; y += 22) {
        const Part *a = &part[part_at(y)];
        int L = edge_at(y, 0), R = edge_at(y, 1);
        if (y < 0 || a->is & BRIDGE) continue;
        for (int k = 0; k < 3; k++) {
            unsigned h = mess(y, k);
            int x = L + 10 + h % (R - L - 20) - ox, sy = y + (h >> 12) % 20 - oy;
            if (x < edge_at(sy + oy, 0) - ox + 5 || x > edge_at(sy + oy, 1) - ox - 8) continue;
            if (a->is & SOFT) { disc(x, sy, 5, 2, RGB(184, 192, 232)); disc(x, sy + 1, 4, 1, RGB(240, 244, 255)); }
            else if (!(a->is & ICE)) { rect(x, sy, 3, 1, RGB(200, 216, 240)); rect(x + 1, sy + 1, 3, 1, RGB(200, 216, 240)); }
        }
        if (abs(a->gx) < 12 && a->gy < 25) continue;
        int go = m->tick / 5 % 22, side = abs(a->gx) > a->gy;
        for (int k = 1; k < 4; k++) {
            int x = L + (R - L) * k / 4 - ox - (side ? go - 11 : 0), sy = y - oy + (side ? k * 7 % 11 : go);
            if (x < edge_at(sy + oy, 0) - ox + 8 || x > edge_at(sy + oy, 1) - ox - 10) continue;
            for (int j = 0; j < 5; j++) {
                if (side) { rect(x + j, sy - j, 2, 1, RGB(120, 160, 224)); rect(x + j, sy + j, 2, 1, RGB(120, 160, 224)); }
                else { rect(x - j, sy - j, 1, 2, RGB(96, 152, 224)); rect(x + j, sy - j, 1, 2, RGB(96, 152, 224)); }
            }
        }
    }
}

static void house(int x, int y, int wall, int dark) { // x: middle, y: the ground
    rect(x - 19, y - 23, 38, 24, RGB(48, 24, 32)); rect(x - 18, y - 22, 36, 22, wall); rect(x - 18, y - 22, 36, 3, dark);
    rect(x + 8, y - 48, 8, 14, RGB(48, 24, 32)); rect(x + 9, y - 46, 6, 12, RGB(168, 72, 56)); rect(x + 7, y - 49, 10, 3, RGB(255, 255, 255));
    for (int j = 0; j < 19; j++) { rect(x - 5 - j, y - 41 + j, 11 + 2 * j, 1, RGB(64, 80, 136)); rect(x - 4 - j, y - 41 + j, 9 + 2 * j, 1, j < 13 ? RGB(248, 252, 255) : RGB(184, 208, 240)); }
    rect(x - 5, y - 14, 10, 14, RGB(64, 32, 24)); rect(x - 4, y - 13, 8, 13, RGB(136, 64, 40)); rect(x + 2, y - 7, 1, 2, RGB(248, 224, 48));
    for (int s = -1; s < 2; s += 2) { rect(x + s * 12 - 4, y - 16, 8, 9, RGB(64, 32, 24)); rect(x + s * 12 - 3, y - 15, 6, 7, RGB(255, 224, 96)); rect(x + s * 12, y - 15, 1, 7, RGB(168, 96, 32)); }
}

static void scenery(int ox, int oy) {
    for (int y = (oy / 34) * 34; y < oy + GH + 40; y += 34) for (int side = 0; side < 2; side++) {
        int open = side ? RE : LE, s = side ? 1 : -1, x = side ? -9999 : 9999;
        if (y < 0 || y > GOAL_Y - 80) continue;
        for (int d = -34; d <= 14; d += 8) { // the whole tree must stand on the bank, clear of the path
            int yy = y + d < 0 ? 0 : y + d, e = edge_at(yy, side);
            if (part[part_at(yy)].is & open) { x = 9999; break; }
            if (side ? e > x : e < x) x = e;
        }
        if (abs(x) == 9999) continue;
        for (int k = 0; k < 3; k++) {
            unsigned h = mess(y + k, side);
            sprite(&art_obstacles, h % 9 == 0 ? 5 : h >> 8 & 1, x + s * (24 + k * 34 + (int)(h % 9)) - ox, y - 12 + (int)(h >> 5) % 12 - oy, h >> 3 & 1);
        }
    }
    if (oy + GH < GOAL_Y - 110) return;
    house(GOAL_X - 100 - ox, GOAL_Y - 24 - oy, RGB(232, 120, 88), RGB(176, 72, 56)); house(GOAL_X + 102 - ox, GOAL_Y - 24 - oy, RGB(112, 168, 224), RGB(64, 112, 176));
    house(GOAL_X - 104 - ox, GOAL_Y + 40 - oy, RGB(240, 208, 120), RGB(192, 144, 64)); house(GOAL_X + 104 - ox, GOAL_Y + 40 - oy, RGB(152, 208, 136), RGB(88, 152, 88));
    for (int k = 0; k < 2; k++) sprite(&art_obstacles, k, GOAL_X + (k ? 98 : -98) - ox, GOAL_Y + 64 - oy, 0);
    // the place for the snowman
    for (int k = 0; k < 2; k++) ellipse(GOAL_X - ox, GOAL_Y + 12 - oy, 34 - k, 17 - k, RGB(232, 48, 48));
    ellipse(GOAL_X - ox, GOAL_Y + 12 - oy, 31, 15, RGB(48, 168, 72));
}

enum { GATE_Y = GOAL_Y - 60, GATE_W = 80 }; // the posts stand on the banks, so nothing rolls through them
static void gate(const Match *m, int ox, int oy) { // a string of lights over the way in
    static const uint16_t lamp[4] = { RGB(248, 64, 64), RGB(255, 224, 64), RGB(64, 208, 96), RGB(96, 160, 255) };
    int y = GATE_Y - 40 - oy;
    if (y > GH) return;
    for (int s = -1; s < 2; s += 2) rect(GOAL_X + s * GATE_W - 1 - ox, y, 3, 40, RGB(96, 48, 32));
    for (int x = -GATE_W, px = 0, py = 0; x <= GATE_W; x += 4) {
        int yy = y + (GATE_W * GATE_W - x * x) / 530;
        if (x > -GATE_W) line(px, py, GOAL_X + x - ox, yy, RGB(40, 40, 64));
        px = GOAL_X + x - ox; py = yy;
        if ((x + GATE_W) % 12 == 8) disc(px, yy + 2, 1, 2, lamp[((x + GATE_W) / 12 + m->tick / 20) & 3]);
    }
}

static void pole(const Match *m, int i, int side, int ox, int oy) { // a candy cane pole with a flag
    int y = flag_y[i] - oy, x = edge_at(flag_y[i], side) + (side ? -5 : 5) - ox;
    if (y < -10 || y > GH + 40) return;
    rect(x - 2, y - 27, 4, 28, RGB(48, 24, 40));
    for (int j = 0; j < 26; j++) rect(x - 1, y - 26 + j, 2, 1, j / 3 & 1 ? RGB(232, 48, 48) : RGB(255, 255, 255));
    for (int j = 0; j < 11; j++) { int w = 13 - abs(j - 5) * 2, up = (m->tick / 10 + j) & 1 && w > 5; rect(side ? x - 2 - w : x + 2, y - 27 + j, w - up, 1, j == 0 || j == 10 ? RGB(16, 88, 40) : RGB(48, 176, 80)); }
}

static void heaps(const Big *g, int ox, int oy) {
    for (int i = 0; i < FIELDS; i++) for (int k = 0; k < field[i].w * field[i].h; k++) {
        int x = field[i].x + k % field[i].w * HEAP + k / field[i].w % 2 * 5 - ox, y = field[i].y + k / field[i].w * HEAP - oy;
        if (g->eaten[i] >> k & 1 || y < -8 || y > GH + 8) continue;
        disc(x, y + 2, 8, 4, RGB(96, 128, 200)); disc(x, y, 7, 5, RGB(168, 196, 240)); disc(x - 1, y - 1, 5, 3, RGB(255, 255, 255));
    }
}

static const char *const log_art[] = {
    "......kkkkkkkkkkkkkkkkkkkkkkk...",
    "....kkwwwwwwwSwwwwwwwwwwSwwwwkk.",
    "...kwwwwwwwwwwwwSwwwwwwwwwwwwtkk",
    "..kNNwwNNNwwwwNNNNwwwNNNNwwttTtk",
    "..kNNNNNNNNNNNNNNNNNNNNNNktTTTtk",
    "..kNNnnNNNNNNNnnnNNNNNNNNktTttTk",
    "..kNNNNNNNnNNNNNNNNNnnNNNktTtTtk",
    "..knnNNNNNNNNNNNNNNNNNNNNktTTTtk",
    "...knnnnnnNNNnnnnnnnNNnnnnktttk.",
    "....kkkkkkkkkkkkkkkkkkkkkkkkkk.." };
static const char *const ice_art[] = {
    ".........kkkk...........", ".......kkCwwCkk.........", "......kCCwwCCCck..kk....", ".....kCCwwCCCBck.kCCk...", "....kCCCwCCCCBckkCwCck..", "....kCCwwCCCBBckCwwCck..",
    "...kCCCwCCCCBBcCCwCBck..", "...kCCwwCCCCBBcCwwCBck..", "..kCCCwCCCCBBBcCwCCBBck.", "..kCCwwCCCCBBccCwCCBBck.", ".kCCCwCCCCBBBccCCCBBBck.", ".kCCCwCCCCBBBccCCCBBBcck",
    ".kCCCCCCCBBBBccCCBBBBcck", ".kcCCCCBBBBBcccBBBBBccck", ".kccBBBBBBBcccccBBBcccck", "..kkccccccccccccccccckk.", "....kkkkkkkkkkkkkkkkk..." };
static const char *const fire_art[2][14] = { {
    ".......R......", "......RR......", "..R...ROR.....", "..RR.ROOR..R..", "..ROROOOR.RR..", "...ROOYOORRR..", "..ROOYYOOOOR..", "..ROYYYYYOOR..", "..ROYwwYYYOR..", "...RYwwwYOR...", ".nNNOYwYONNn..", "nNtnnNNNnntNn.", ".nNNNNnnNNNNn.", "..nnnnnnnnnn.." }, {
    "......R.......", "......RR..R...", ".....ROR..R...", ".R...ROOR.RR..", ".RR.ROOOROOR..", ".RORROYOOOR...", "..ROOOYYOOR...", "..ROOYYYYOOR..", "..ROYYwwYYOR..", "...ROYwwwYR...", ".nNNOYwYONNn..", "nNtnnNNNnntNn.", ".nNNNNnnNNNNn.", "..nnnnnnnnnn.." } };
static void one_thing(const Big *g, const Match *m, int i, int ox, int oy) {
    int x = thing[i].x - ox, y = thing[i].y - oy;
    if (y < -20 || y > GH + 20 || (g->mode == HOME && i == THINGS - 1)) return; // no fire behind the snowman's head
    if (!g->hp[i]) return;
    if (g->shaking[i]) x += g->shaking[i] / 2 % 2 ? 1 : -1;
    if (thing[i].kind == FIRE) art(fire_art[m->tick / 8 & 1], 14, x, y - 3, 0);
    else if (thing[i].kind == LOG) art(log_art, 10, x, y, 0);
    else art(ice_art, 17, x, y - 2, i & 1);
}
static void under_things(const Big *g, const Match *m, int ox, int oy) { // their shadows, the light of a fire and what is left of it: under everyone's feet
    for (int i = 0; i < THINGS; i++) {
        int x = thing[i].x, y = thing[i].y;
        if (y - oy < -20 || y - oy > GH + 20 || (g->mode == HOME && i == THINGS - 1)) continue;
        if (thing[i].kind == FIRE && !g->hp[i]) { disc(x - ox, y + 3 - oy, 8, 3, RGB(88, 88, 104)); rect(x - 5 - ox, y + 2 - oy, 9, 2, RGB(40, 32, 40)); }
        else if (!g->hp[i]) continue;
        else if (thing[i].kind == FIRE) { disc(x - ox, y + 2 - oy, 17 + m->tick / 8 % 2, 10, RGB(255, 232, 184)); disc(x - ox, y + 3 - oy, 11, 6, RGB(255, 208, 128)); }
        else if (thing[i].kind == LOG) on_land(x, y + 5, 16, 4, RGB(160, 184, 224), ox, oy);
        else on_land(x, y + 6, 13, 5, RGB(144, 176, 224), ox, oy);
    }
    for (int i = 2; i < FLAGS * 2; i++) on_land(edge_at(flag_y[i / 2], i & 1) + (i & 1 ? -5 : 5), flag_y[i / 2], 4, 2, RGB(160, 184, 224), ox, oy);
}

static const char *const hat_art[] = { "....kkkkkk....", "...kkeekkkk...", "...kkekkkkk...", "...kkekkkkk...", "...kRRRRRRk...", "...krRRRRrk...", "kkkkkkkkkkkkkk", ".kkkkkkkkkkkk." };
static const char *const twig_art[] = { "n......n..", "nn....nn..", ".nn..nN...", "..nNnN....", "...nNn..nn", "....nNnnn.", ".....nNn..", "......nN..", ".......nn." };
static const char *const glove_art[] = { "..kkkk..", ".kRRRRk.", ".kRRRRkk", ".kRRRRRk", ".krRRRkk", ".kwwwwk.", ".kwwwwk.", "..kkkk.." };
static const char *const carrot_art[] = { "kkk.......", "kOOkkk....", "kOOOOOkkk.", "koOOOOOOOk", "kooookkkk.", "kkkk......" };

// A round ball with blue-white lumps and lost things that roll around with it.
static void snowball(int x, int y, int r, int ax, int ay, int things) {
    static const uint8_t lump[18][3] = { { 0, 0, 5 }, { 30, 40, 3 }, { 226, 24, 4 }, { 10, 80, 4 }, { 40, 100, 5 }, { 220, 90, 3 }, { 246, 128, 5 }, { 24, 150, 3 }, { 214, 150, 4 },
                                         { 44, 190, 4 }, { 0, 186, 3 }, { 226, 206, 5 }, { 18, 226, 4 }, { 200, 240, 3 }, { 52, 244, 3 }, { 240, 60, 3 }, { 206, 50, 3 }, { 8, 110, 2 } };
    static const struct { uint8_t ax, ay, rows, small; const char *const *art; } lost[5] = { { 24, 30, 8, 0, hat_art }, { 232, 84, 9, 1, twig_art }, { 18, 130, 8, 0, glove_art }, { 222, 172, 6, 0, carrot_art }, { 36, 214, 9, 0, twig_art } };
    disc(x, y, r + 1, r + 1, RGB(40, 48, 96));
    disc(x, y, r, r, RGB(120, 152, 216));
    disc(x - r / 12, y - r / 10, r * 11 / 12, r * 10 / 11, RGB(176, 204, 244));
    disc(x - r / 6, y - r / 5, r * 3 / 4, r * 3 / 4, RGB(224, 236, 252));
    disc(x - r / 4, y - r / 3, r / 2, r * 4 / 9, RGB(255, 255, 255));
    for (int i = 0; i < 18; i++) {
        int a = lump[i][0] + ax, b = lump[i][1] + ay, ca = icos(a), z = ca * icos(b) / 256, px = isin(a), py = ca * -isin(-b) / 256;
        if (z < 70) continue;
        int w = lump[i][2] * r / 24, c = px + py > 130 ? RGB(88, 120, 192) : px + py > -90 ? RGB(144, 176, 232) : RGB(192, 212, 244), X = x + px * (r - 2) / 256, Y = y + py * (r - 2) / 256;
        disc(X, Y, w * (abs(ca) + 40) / 296, w * z / 256, c);
        if (w > 2 && z > 130) rect(X - w / 2, Y + w * z / 256, w, 1, px + py > 130 ? RGB(152, 184, 232) : RGB(255, 255, 255));
    }
    for (int i = 0; i < things; i++) {
        int a = lost[i].ax + ax, b = lost[i].ay + ay, ca = icos(a), z = ca * icos(b) / 256;
        if (z > 60) art(lost[i].art, lost[i].rows, x + isin(a) * (r - 1) / 256, y + ca * isin(b) / 256 * (r - 1) / 256, i & 1);
    }
}

static void the_ball(const Big *g, int ox, int oy) {
    int x = g->x / F - ox, y = g->y / F - oy, r = g->r >> 8, up = r / 5;
    if (g->mode == FALL) { // smaller and smaller, down into the valley
        int s = r * (FALL_T - 14 - g->t) / (FALL_T - 14);
        if (s > 2) snowball(x, y - up, s, g->ax >> 8, g->ay >> 8, 5); else if (g->t < FALL_T - 2) sprite(&art_splat, clampi((g->t - FALL_T + 22) / 7, 0, 2), x, y, 0);
        return;
    }
    if (g->mode == DROP) { int left = DROP_T - g->t; up += left * left / 24; }
    if (g->grown > 6) r++;
    if (g->edge && g->mode == ROLL) x += g->still / 3 % 2 ? 1 : -1;
    snowball(x, y - up, r, g->ax >> 8, g->ay >> 8, 5);
    if (g->mode != HOME) return;
    // the snowman: first the middle, then the head falls on it
    int top = y - up, r2 = r * 2 / 3, r3 = r / 2;
    if (g->t > 45) {
        int fall = clampi(70 - g->t, 0, 25), yy = top - r - r2 / 2 - fall * fall / 4;
        snowball(x, yy, r2, 128, 100, 0);
        for (int k = 0; k < 2; k++) disc(x, yy - 4 + k * 8, 1, 1, RGB(32, 24, 40));
        for (int s = -1; s < 2; s += 2) { line(x + s * r2, yy, x + s * (r2 + 13), yy - 8, RGB(80, 40, 16)); line(x + s * r2, yy + 1, x + s * (r2 + 13), yy - 7, RGB(120, 64, 32)); line(x + s * (r2 + 8), yy - 5, x + s * (r2 + 11), yy + 1, RGB(80, 40, 16)); }
    }
    if (g->t > 75) {
        int fall = clampi(100 - g->t, 0, 25), yy = top - r - r2 * 3 / 2 - r3 / 2 - fall * fall / 4;
        disc(x, yy, r3 + 1, r3 + 1, RGB(40, 48, 96)); disc(x, yy, r3, r3, RGB(184, 208, 244)); disc(x - 1, yy - 1, r3 - 2, r3 - 2, RGB(250, 252, 255));
        rect(x - 4, yy - 4, 2, 3, RGB(32, 24, 40)); rect(x + 3, yy - 4, 2, 3, RGB(32, 24, 40));
        art(carrot_art, 6, x + 4, yy + 1, 0);
        rect(x - 3, yy + 5, 6, 1, RGB(32, 24, 40));
        rect(x - r3, yy + r3 - 1, r3 * 2 + 1, 4, RGB(48, 168, 72)); rect(x + 3, yy + r3, 4, 9, RGB(32, 128, 56));
        art(hat_art, 8, x, yy - r3 - 2, 0);
    }
}

static int on_log(const Big *g, const Man *q) { // the log someone hops over, or -1
    for (int i = 0; i < THINGS; i++) if (g->hp[i] && thing[i].kind == LOG && abs(thing[i].x - q->x / ONE) < 16 && abs(thing[i].y - q->y / ONE) < 8) return i;
    return -1;
}
static int hop(const Big *g, int p) { // how high someone is off the ground
    const Man *q = &g->man[p];
    return q->flat ? 0 : (g->mode == HOME ? abs(isin(g->t * 6 + p * 40)) * 5 / 256 : 0) + (on_log(g, q) >= 0 ? 6 : 0);
}
static void one_man(const Big *g, const Match *m, int p, int ox, int oy) {
    const Man *q = &g->man[p];
    int x = q->x / ONE - ox, y = q->y / ONE - oy - 5, side = q->dir > 1, base = side ? MINI_SIDE : q->dir ? MINI_UP : MINI_DOWN, f = base, kind = side ? 2 : q->dir;
    if (q->flat) { // a pancake: the lower half of them, with a dent in the snow
        disc(x, y + 6, 12, 5, RGB(144, 176, 224)); disc(x, y + 6, 9, 3, color_of(m, p));
        sprite(&art_mini[m->who[p]], MINI_LYING, x, y + 3, 0);
        for (int k = 0; k < 3; k++) { int a = m->tick * 5 + k * 85; rect(x + icos(a) * 9 / 256, y - 6 + isin(a) * 3 / 256, 2, 2, RGB(248, 200, 32)); }
        return;
    }
    if (g->mode == HOME) f = MINI_CHEER;
    else if (q->wait > 10) f = MINI_THROW + kind;
    else if (q->hold) { f = MINI_WINDUP + kind; x += m->tick / 4 & 1; }
    else if (q->moving) f += walk_frame(q->push ? m->tick / 2 * 3 : m->tick);
    y -= hop(g, p);
    mini(m, p, f, x, y, q->dir == 3, -1); // the arrow comes later
    if (q->hold) for (int s = -1; s < 2; s += 2) line(x + s * 9, y - 9, x + s * 12, y - 12, RGB(232, 48, 48));
}

static void one_shot(const Big *g, int i, int ox, int oy) { int x = g->shot[i].x / ONE - ox, y = g->shot[i].y / ONE - oy; disc(x, y, 3, 3, RGB(56, 72, 136)); disc(x, y, 2, 2, RGB(255, 255, 255)); }
static void one_puff(const Fx *f, int ox, int oy) { for (int s = -1; s < 2; s++) sprite(&art_puff, f->t / 9, f->x - ox + s * (3 + f->t / 3), f->y - oy - f->t / 5 + abs(s) * 2, 0); }

static void draw(const void *state, const Match *m, int me) {
    const Big *g = state;
    int ox = g->cx / 16 - GW / 2, oy = g->cy / 16 - GH / 2 - 4, behind = g->y / F;
    char t[24];
    if (oy > END_Y + 44 - GH) oy = END_Y + 44 - GH;
    if (g->shake) oy += g->shake / 2 % 2 * 2 - 1;
    ground(g, ox, oy);
    for (int k = 1; k <= 48 && k <= g->tracks; k++) { // the ball's track
        const int16_t *a = g->track[(g->tracks - k) % 48];
        if (!(part[part_at(a[1])].is & (BRIDGE | ICE))) on_land(a[0], a[1] + 5, (g->r >> 8) * 5 / 8, 4, RGB(208, 222, 244), ox, oy);
    }
    arrows(m, ox, oy);
    under_things(g, m, ox, oy);
    heaps(g, ox, oy);
    for (int i = 0; i < 8; i++) if (g->shot[i].left) on_land(g->shot[i].x / ONE, g->shot[i].y / ONE + 8, 2, 1, RGB(144, 176, 224), ox, oy);
    scenery(ox, oy);
    int size = g->r >> 8;
    if (g->mode != FALL) on_land(g->x / F + 2, behind + size * 2 / 3, size * 12 / 13, size / 2, RGB(112, 144, 200), ox, oy);
    // everything that stands, from far to near. At the same y: things, people, the ball, snowballs, puffs
    enum { POLE = THINGS, MAN = POLE + FLAGS * 2, BALL = MAN + MAXP, SHOT, PUFF = SHOT + 8, GATE = PUFF + 16 };
    int key[GATE + 1], n = 0;
    for (int i = 0; i <= GATE; i++) {
        int y = behind, sub = 0, k;
        if (i < POLE) y = thing[i].y;
        else if (i < MAN) { if (i < POLE + 2) continue; y = flag_y[(i - POLE) / 2]; }
        else if (i < BALL) {
            const Man *q = &g->man[i - MAN];
            if (!m->here[i - MAN]) continue;
            int l = on_log(g, q);
            y = q->y / ONE; sub = 9;
            if (q->flat) { if (y >= behind && y - behind < size + 12 && abs(q->x / ONE - g->x / F) < size + 14) y = behind - 1; } // the ball rolls over them
            else if (l >= 0 && y < thing[l].y) { sub = 8 - (thing[l].y - y); y = thing[l].y; } // on the log, and still in order
        } else if (i == BALL) { if (deep_down(g)) continue; sub = 10; }
        else if (i < PUFF) {
            const Shot *s = &g->shot[i - SHOT];
            if (!s->left) continue;
            y = s->y / ONE + 4; sub = 11;
            if (g->mode == ROLL && y < behind && behind - y < size * 6 / 5 + 8 && abs(s->x / ONE - g->x / F) < size + 4) y = behind; // it flies over the ball
        } else if (i < GATE) {
            const Fx *f = &g->fx[i - PUFF];
            if (!f->t || f->kind) continue;
            y = f->y; sub = 12;
        } else y = GATE_Y;
        int at = (y * 16 + sub) * 256 + i;
        for (k = n++; k && key[k - 1] > at; k--) key[k] = key[k - 1];
        key[k] = at;
    }
    for (int k = 0; k < n; k++) {
        int i = key[k] & 255;
        if (i < POLE) one_thing(g, m, i, ox, oy);
        else if (i < MAN) pole(m, (i - POLE) / 2, (i - POLE) & 1, ox, oy);
        else if (i < BALL) one_man(g, m, i - MAN, ox, oy);
        else if (i == BALL) the_ball(g, ox, oy);
        else if (i < PUFF) one_shot(g, i - SHOT, ox, oy);
        else if (i < GATE) one_puff(&g->fx[i - PUFF], ox, oy);
        else gate(m, ox, oy);
    }
    if (me >= 0 && m->here[me]) sprite(&art_arrow, m->tick / 16 & 1, g->man[me].x / ONE - ox, g->man[me].y / ONE - oy - 19 - hop(g, me), 0); // never behind anything
    for (int i = 0; i < 16; i++) {
        const Fx *f = &g->fx[i];
        int x = f->x - ox, y = f->y - oy;
        if (!f->t) continue;
        if (f->kind == 1 && f->t < 21) sprite(&art_splat, f->t / 7, x, y, 0);
        if (f->kind == 2) { disc(x - 3, y - f->t, 3 + f->t / 8, 3, RGB(216, 224, 240)); disc(x + 4, y - 4 - f->t * 3 / 4, 3, 2 + f->t / 8, RGB(240, 244, 255)); }
        if (f->kind == 3) for (int k = 0; k < 3; k++) rect(x + (k - 1) * f->t / 2, y - f->t + f->t * f->t / 14 + k * 3, 3, 3, k == 1 ? RGB(152, 88, 40) : RGB(144, 208, 240));
    }
    // the top: how big, how far, how long
    rect(0, 0, GW, 14, RGB(24, 32, 72)); rect(0, 14, GW, 1, RGB(96, 128, 208));
    int r = g->r >> 8, full = (g->r - SMALL * 256) * 54 / ((HUGE_R - SMALL) * 256), want = (BIG - SMALL) * 54 / (HUGE_R - SMALL);
    disc(9, 7, 5, 5, RGB(255, 255, 255)); disc(10, 8, 3, 3, RGB(208, 224, 248));
    rect(18, 4, 56, 7, RGB(120, 144, 208)); rect(19, 5, 54, 5, RGB(16, 24, 48)); rect(19, 5, clampi(full, 1, 54), 5, r >= BIG ? RGB(248, 216, 48) : g->grown ? RGB(255, 255, 255) : RGB(136, 200, 255));
    rect(19 + want, 2, 2, 11, RGB(248, 216, 48));
    sprite(&art_ornaments, 21, 84, 7, 0);
    rect(98, 7, 92, 1, RGB(120, 144, 208));
    for (int i = 1; i < FLAGS; i++) { int x = 98 + flag_y[i] * 92 / GOAL_Y; rect(x, 3, 1, 5, RGB(240, 240, 248)); rect(x + 1, 3, 3, 3, i <= g->flag ? RGB(64, 208, 96) : RGB(120, 128, 160)); }
    rect(190, 5, 7, 5, RGB(232, 120, 88)); for (int j = 0; j < 4; j++) rect(193 - j, 2 + j, 1 + 2 * j, 1, RGB(255, 255, 255));
    disc(98 + clampi(behind, 0, GOAL_Y) * 92 / GOAL_Y, 8, 3, 3, RGB(255, 255, 255));
    int left = clampi((LIMIT - m->tick + 59) / 60, 0, 180);
    snprintf(t, sizeof t, "%d:%02d", left / 60, left % 60);
    text(220, 7, t, left <= 20 ? RED : WHITE);
    if (g->mode == HOME) { if (g->t > 110) { box(56, 17, 128, 24); text(120, 29, g->r >= BIG * 256 ? "Giant snowman!" : "A snowman!", DARK); } }
    else if (g->say_t) {
        static const char *const words[] = { "", "Oh no!", "New flag!", "Heave-ho!", "So big!", "Hold A! Pull back!", "Walk into the ball!" };
        int big = g->say == SAY_OHNO;
        int w = text_width(words[g->say]) * (big ? 2 : 1), h = big ? 30 : 16, y = GH - 6 - h; // at the bottom: people are mostly above the ball
        rect(120 - w / 2 - 6, y, w + 12, h, RGB(24, 32, 72));
        frame(120 - w / 2 - 6, y, w + 12, h, RGB(120, 152, 224));
        text_big(120, y + h / 2, words[g->say], g->say == SAY_BIG || g->say == SAY_FLAG ? YELLOW : WHITE, big ? 2 : 1);
    }
}

static void icon(int x, int y, int tick) { // someone rolls a ball much bigger than they are
    int step = tick / 6 & 1;
    rect(x, y, 48, 32, RGB(48, 96, 184));
    for (int i = 0; i < 7; i++) rect(x + (i * 19 + 4) % 46, y + (i * 11 + tick / 8) % 24, 1, 1, 0xFFFF);
    for (int i = 0; i < 48; i++) rect(x + i, y + 25 + i / 12, 1, 7 - i / 12, RGB(232, 240, 248));
    disc(x + 31, y + 28, 11, 2, RGB(144, 176, 224));
    snowball(x + 31, y + 15 + step, 13, tick * 2, 20, 0);
    sprite(&art_mini[ADAM], MINI_SIDE + walk_frame(tick), x + 11, y + 19, 0);
}

// Everyone walks to a place behind the ball and pushes it along the path
static int demo(const void *state, const Match *m, int p, int line) {
    const Big *g = state;
    const Man *q = &g->man[p];
    int bx = g->x / F, by = g->y / F, r = g->r >> 8, x = q->x / ONE, y = q->y / ONE, t = m->tick % 180, off = middle(by + 20) - bx, next = -1, b = 0;
    if (g->mode != ROLL || q->flat) return 0;
    for (int i = 0; i < THINGS; i++) if (g->hp[i] && next < 0 && thing[i].y > by && thing[i].y < by + 96 && abs(thing[i].x - bx) < (line == 2 ? 60 : r + 14)) next = i;
    int near = isqrt((bx - x) * (bx - x) + (by - y) * (by - y)) < r + 12, at_edge = g->edge && near && line != 2;
    if (at_edge) return BTN_A | (off > 0 ? BTN_RIGHT : BTN_LEFT);
    if (line == 1 && near) return t < 60 ? BTN_A : t < 172 ? BTN_A | (t < 135 ? BTN_UP : BTN_RIGHT) : 0; // holds it, then pulls it around
    if (next >= 0 && line && line != 1) { // throw. Too far away: walk there, or push the ball closer
        int dx = thing[next].x - x, dy = thing[next].y - y, far = dx * dx + dy * dy > 84 * 84;
        if (dy < 4) return BTN_UP;
        if (far && !near) return (abs(dx) > 8 ? dx > 0 ? BTN_RIGHT : BTN_LEFT : 0) | (dy > 40 ? BTN_DOWN : 0);
        if (!far) return q->dir ? BTN_DOWN : (m->tick + p * 13) % (!p ? 38 : line < 0 ? 76 : 170) < 8 ? BTN_B : 0;
    }
    int dir = off > 6 ? 1 : off < -6 ? -1 : 0, dx = bx - x, dy = by - y, a = 192 - dir * 32 + (p * 2 - 3) * 10, tx = bx + icos(a) * (r + 5) / 256, ty = by + isin(a) * (r + 5) / 256;
    if (near && dx * dir + dy > r / 2 && dx * dir > -8) return (dy > 4 ? BTN_DOWN : 0) | (abs(dx) * 2 < dy ? 0 : dx > 0 ? BTN_RIGHT : BTN_LEFT); // against it
    if (dy < r / 2) { tx = bx + (dx > 0 ? -r - 14 : r + 14); ty = by - r - 10; } // around it first
    if (abs(tx - x) > 3) b |= tx > x ? BTN_RIGHT : BTN_LEFT;
    if (abs(ty - y) > 3) b |= ty > y ? BTN_DOWN : BTN_UP;
    return b;
}

// ---- a CPU player: pushes from behind, steers along the path, holds the ball back at an open side, breaks what is in the way and waits for people who stand still
enum { REST = 130, REST_EVERY = 240 };
static int luck(const Match *m, int p, int k, int n) { return mess(m->seed % 65521 + p * 977, k) % n; }
static int toward(int d, int held, int less, int more) { return d > (held & more ? 2 : 7) ? more : d < -(held & less ? 2 : 7) ? less : 0; } // what you press already, you press a bit longer: no trembling
static int cpu(const void *state, const Match *m, int p) {
    const Big *g = state;
    const Man *q = &g->man[p];
    int bx = g->x / F, by = g->y / F, r = g->r >> 8, x = q->x / ONE, y = q->y / ONE, held = m->held[p], block = -1, nth = 0, idle = 0, works = 0;
    if (g->mode != ROLL || q->flat || m->tick < 40 + luck(m, p, 1, 40)) return 0;
    int dx = bx - x, dy = by - y, d = isqrt(dx * dx + dy * dy), near = d < r + 12, soon = by + g->vy * 24 / F, sx = bx + g->vx * 24 / F;
    int lip = 5 + (r - SMALL) / 2 + (held & BTN_A ? 19 : 12);
    if (lip > (edge_at(by, 1) - edge_at(by, 0)) / 2 - 8) lip = (edge_at(by, 1) - edge_at(by, 0)) / 2 - (held & BTN_A ? 4 : 8); // a bridge is narrow
    // too close to an open side, now or soon: hold it and pull it back. Sometimes seen late
    if (g->edge || held & BTN_A || luck(m, p, m->tick / 30, 4)) for (int side = 0; side < 2; side++) {
        int to = side ? -1 : 1, room = (sx - edge_at(soon, side)) * to, now = (bx - edge_at(by, side)) * to;
        if (!(part[part_at(by)].is & (side ? RE : LE)) || (room >= lip && now >= lip) || (bx - middle(by)) * to > -4) continue;
        if (near) return BTN_A | (to > 0 ? BTN_RIGHT : BTN_LEFT);
    }
    for (int i = 0; i < THINGS && block < 0; i++) if (g->hp[i] && thing[i].y > by && thing[i].y < by + 100 && abs(thing[i].x - bx - (middle(thing[i].y) - middle(by)) / 2) < r + 18) block = i;
    for (int o = 0; o < MAXP; o++) if (m->here[o]) {
        nth += o < p;
        works |= m->held[o] && !(m->held[o] & BTN_A);
        idle |= o != p && !m->held[o] && !g->man[o].flat && !g->man[o].wait;
    }
    if (block >= 0) {
        int tx = thing[block].x - x, ty = thing[block].y - y, beat = 34 + luck(m, p, 2, 14);
        if (ty > 6 && tx * tx + ty * ty < 86 * 86) {
            if ((m->tick + luck(m, p, 3, beat)) % beat < 6) return q->dir ? BTN_DOWN : BTN_B;
            if (thing[block].y - by < r + 36) return q->dir ? BTN_DOWN : 0; // not against it
        }
    } else if (m->tick % REST_EVERY < REST && idle && (m->tick % REST_EVERY < 5 || !works)) return 0; // all CPUs at once. As soon as someone does something, they help
    // which way the ball should go
    int off = middle(by + 26) + luck(m, p, m->tick / 90, 9) - 4 - bx - g->vx * 14 / F, way = held & BTN_DOWN ? toward(off, held, BTN_LEFT, BTN_RIGHT) : off > 5 ? BTN_RIGHT : off < -5 ? BTN_LEFT : 0;
    int dir = way == BTN_RIGHT ? 1 : way == BTN_LEFT ? -1 : 0;
    if (d < r + 10 && dy > 0 && dy + dx * dir > (r + 6) * (q->push && held & BTN_DOWN && (held & (BTN_LEFT | BTN_RIGHT)) == way ? 5 : dir ? 11 : 8) / 10) return BTN_DOWN | way; // against it
    // to a place behind it, around it if it is in between
    int a = 192 - dir * 32 + (nth * 2 + 1 - count_here(m)) * 9, tx = bx + icos(a) * (r + 5) / 256, ty = by + isin(a) * (r + 5) / 256;
    if (dy < r / 3) { tx = bx + (dx > 0 ? -r - 16 : r + 16); ty = by - r - 8; if (abs(dx) < r + 6) ty = y; }
    int b = toward(tx - x, held, BTN_LEFT, BTN_RIGHT) | toward(ty - y, held, BTN_UP, BTN_DOWN);
    return b ? b : BTN_DOWN | way;
}

const GameDef game_bigball = { "Giant Snowball", "Roll it to the village", { "+: Walk against the ball to push", "A: Hold it back, or pull it", "B: Break logs, ice and fires" },
                               4, 1, SONG_BIGBALL, GAME(Big), start, step, draw, TEAMS_NO, icon, demo, .cpu = cpu };
