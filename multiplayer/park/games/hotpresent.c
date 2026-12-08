// Hot Present: someone holds a ticking present. Touch somebody to pass it on, or press A to throw it on its ribbon (a miss
// comes back to you). It ticks faster and gets redder, then POP: whoever has it loses a heart, and without hearts you're out.
// You can't give it straight back to the person you got it from for 1 second. Last one in wins.
// 2 players have 3 hearts (best of 5), 3 or 4 players have 2, more have 1. Big groups start with 2 or 3 presents, which pop
// together, until 4 or fewer people are left. Out: walk along the fence and roll snowballs down the yard. They make the
// people they hit slow for a moment. A dash shakes the snow off, or smashes the ball.
#include "../park.h"

enum { DROP, RUN, POP, WIN };                                   // the present falls to its holder, the chase, the bang, the end
enum { DROP_T = 80, POP_T = 75, WIN_T = 110, LIE = 50, WALK = 40 };
enum { SPEED = 310, FAST = 375, DASH_SPEED = 760, DASH_T = 11, DASH_WAIT = 130 };
enum { THROW_T = 16, THROW_SPEED = 900, THROW_WAIT = 25, TOUCH = 13, STUN = 24, SAFE = 60, STONES = 4, TOP = 25, MIDDLE = 108, BOXES = 3 };
enum { ROLL = 600, SNOWED = 50, SNOW_SAFE = 70 };                // the snowballs: speed, how long you are slow, then how long no ball can slow you
typedef struct {
    int32_t x, y, dir;          // feet, in ONEs; dir is an angle
    int32_t lives, out;         // out: the round they went out, 0: still in
    int16_t moving, dash, wait, stun, had, down, cheer; // frames left, except had: how often they started with it. down: frames since they were popped, 0: never
    int16_t snow;               // counts down: slow while it is over SNOW_SAFE
    int16_t splat;              // frames left of the splat where their snowball broke
    int32_t ball, ball_x, ball_y; // out: their snowball. ball: 1 while it rolls
} Guy;
typedef struct {
    int32_t on, holder, from, safe;     // from can't get it back while safe counts down
    int32_t flying, wait, x, y, dx, dy; // flying: frames since the throw, 0: in their hands
} Present;
typedef struct {
    Guy guy[MAXP];
    Present box[BOXES];
    int32_t phase, t, round, fuse, panic, extra, beat; // fuse: when it pops; panic: when the last, fastest ticking starts
    int32_t hw, hh, layout;
} Hot;

static int alive(const Hot *g, const Match *m, int p) { return m->here[p] && g->guy[p].lives > 0; }
static int holding(const Hot *g, int p) { // 0: no, 1 to 3: which present
    for (int i = 0; i < BOXES; i++) if (g->box[i].on && g->box[i].holder == p) return i + 1;
    return 0;
}
static int left(const Hot *g, const Match *m) { int n = 0; for (int p = 0; p < MAXP; p++) n += alive(g, m, p); return n; }
static int roll_wait(const Hot *g, const Match *m) { return 100 + 25 * (count_here(m) - left(g, m)); } // more people at the fence, fewer balls each

// Trees and snowmen: the same on both sides. x, y in pixels, where they touch the ground.
static void stone(const Hot *g, int i, int *x, int *y) {
    static const int8_t at[3][STONES][2] = { { { -50, -45 }, { 50, -45 }, { -50, 45 }, { 50, 45 } }, { { -56, 0 }, { 56, 0 }, { 0, -45 }, { 0, 45 } },
                                             { { -60, -35 }, { 60, 35 }, { -20, 30 }, { 20, -30 } } }; // percent of the yard's half size
    *x = 120 + at[g->layout][i][0] * g->hw / 100;
    *y = MIDDLE + at[g->layout][i][1] * g->hh / 100;
}

static void scores(const Hot *g, Match *m) {
    for (int p = 0; p < MAXP; p++) m->score[p] = g->guy[p].lives > 0 ? 20 + g->guy[p].lives : g->guy[p].out;
}

// Someone who started with it least often
static int pick(Hot *g, Match *m) {
    int least = 999, n = 0;
    for (int p = 0; p < MAXP; p++) {
        if (!alive(g, m, p) || holding(g, p)) continue;
        if (g->guy[p].had < least) { least = g->guy[p].had; n = 0; }
        n += g->guy[p].had == least;
    }
    if (!n) return -1;
    n = rnd(m, n);
    for (int p = 0; p < MAXP; p++) if (alive(g, m, p) && !holding(g, p) && g->guy[p].had == least && !n--) { g->guy[p].had++; return p; }
    return -1;
}
static void new_holder(Hot *g, Match *m, Present *b) {
    memset(b, 0, sizeof *b);
    int p = pick(g, m);
    if (p >= 0) { b->on = 1; b->holder = p; }
}
static void next_round(Hot *g, Match *m) {
    g->phase = DROP;
    g->t = g->extra = g->beat = 0;
    int low = m->players >= 7 ? 300 : 330; // big groups: shorter rounds, so the first ones out don't watch for long
    g->fuse = m->players >= 7 ? 360 + rnd(m, 150) - g->round * 25 : m->players >= 4 ? 420 + rnd(m, 180) - g->round * 30 : 600 + rnd(m, 300) - g->round * 45; // 5 to 15 seconds, shorter each round
    if (g->fuse < low) g->fuse = low;
    g->panic = g->fuse - 100 - rnd(m, 120);
    g->round++;
    int n = left(g, m), boxes = m->players < 6 || n <= 4 ? 1 : n < 9 ? 2 : 3;
    for (int i = 0; i < BOXES; i++) g->box[i].on = 0;
    for (int i = 0; i < boxes; i++) new_holder(g, m, &g->box[i]);
}

static void start(void *state, Match *m) {
    Hot *g = state;
    g->hw = clampi(80 + m->players * 4, 80, 114);
    g->hh = clampi(45 + m->players * 2, 46, 62);
    g->layout = rnd(m, 3);
    int n = 0, turn = rnd(m, 256);
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        Guy *u = &g->guy[p];
        int a = (turn + n++ * 256 / m->players) & 255;
        u->x = 120 * ONE + icos(a) * g->hw * 80 / 100;
        u->y = MIDDLE * ONE + isin(a) * g->hh * 80 / 100;
        for (int i = 0; i < STONES; i++) { // not inside a tree
            int x, y;
            stone(g, i, &x, &y);
            if (abs(u->x / ONE - x) < 14 && abs(u->y / ONE - y) < 14) u->y += u->y / ONE < MIDDLE ? 15 * ONE : -15 * ONE;
        }
        u->dir = (a + 128) & 255;
        u->lives = m->players <= 2 ? 3 : m->players <= 4 ? 2 : 1;
    }
    next_round(g, m);
    scores(g, m);
}

static void walk(Hot *g, Match *m, int p) {
    Guy *u = &g->guy[p];
    int b = m->held[p], dx = !!(b & BTN_RIGHT) - !!(b & BTN_LEFT), dy = !!(b & BTN_DOWN) - !!(b & BTN_UP);
    if (u->wait) u->wait--;
    if (u->cheer) u->cheer--;
    if (u->snow) u->snow--;
    if (u->down && u->down < 1000) u->down++;
    if (u->lives <= 0) { // at the fence
        if (u->down < LIE + WALK) return;
        u->moving = dx != 0;
        u->x = clampi(u->x + dx * 384, (128 - g->hw) * ONE, (112 + g->hw) * ONE);
        if (dx) u->dir = dx > 0 ? 0 : 128;
        if ((m->pressed[p] & BTN_A) && !u->wait && !u->ball && g->phase == RUN) {
            u->ball = 1; u->ball_x = u->x; u->ball_y = (TOP + 6) * ONE;
            u->wait = roll_wait(g, m);
            sfx(m, SFX_SNOW_ROLL, p);
        }
        return;
    }
    u->moving = 0;
    if (u->down && u->down < LIE) return;
    if (u->stun) { u->stun--; return; }
    if (dx || dy) { u->dir = iatan(dy, dx); u->moving = 1; }
    if ((m->pressed[p] & BTN_B) && !u->wait) { u->dash = DASH_T; u->wait = DASH_WAIT; u->snow = clampi(u->snow, 0, SNOW_SAFE); sfx(m, SFX_WHOOSH, p); }
    int speed = u->dash ? DASH_SPEED : !u->moving ? 0 : g->phase == RUN && holding(g, p) ? FAST : SPEED;
    if (u->snow > SNOW_SAFE && !u->dash) speed /= 2;
    if (u->dash) u->dash--;
    u->x += icos(u->dir) * speed / 256;
    u->y += isin(u->dir) * speed / 256;
    for (int i = 0; i < STONES; i++) {
        int x, y;
        stone(g, i, &x, &y);
        int ex = u->x - x * ONE, ey = u->y - y * ONE, r = 12 * ONE;
        if (abs(ex) >= r || abs(ey) >= r) continue;
        int d = isqrt((int64_t)ex * ex + (int64_t)ey * ey);
        if (d >= r) continue;
        if (!d) { ex = d = 1; }
        u->x = x * ONE + ex * r / d;
        u->y = y * ONE + ey * r / d;
    }
    u->x = clampi(u->x, (120 - g->hw + 8) * ONE, (120 + g->hw - 8) * ONE);
    u->y = clampi(u->y, (MIDDLE - g->hh + 8) * ONE, (MIDDLE + g->hh - 7) * ONE);
}

// Everyone's snowball rolls down the yard until it hits a person, a tree or the fence
static void snowballs(Hot *g, Match *m) {
    for (int q = 0; q < MAXP; q++) {
        Guy *o = &g->guy[q];
        if (o->splat) o->splat--;
        if (!o->ball) continue;
        o->ball_y += ROLL;
        int x = o->ball_x / ONE, y = o->ball_y / ONE, stop = y > MIDDLE + g->hh - 3;
        if (y < MIDDLE - g->hh + 4) continue; // still over the fence
        for (int i = 0; i < STONES; i++) { int sx, sy; stone(g, i, &sx, &sy); stop |= abs(x - sx) < 12 && abs(y - sy) < 8; }
        for (int p = 0; p < MAXP && g->phase == RUN; p++) {
            Guy *u = &g->guy[p];
            if (!alive(g, m, p) || abs(u->x / ONE - x) >= 12 || abs(u->y / ONE - y) >= 9) continue;
            stop = 1;
            if (u->dash || u->snow) continue;
            u->snow = SNOWED + SNOW_SAFE;
            o->cheer = 40;
            sfx(m, SFX_BUMP, p); sfx(m, SFX_POINT, q);
        }
        if (stop) { o->ball = 0; o->splat = 15; }
    }
}

static void present(Hot *g, Match *m, Present *b) {
    Guy *h = &g->guy[b->holder];
    if (b->safe) b->safe--;
    if (b->wait) b->wait--;
    if (b->flying) {
        b->flying++;
        if (b->flying <= THROW_T) {
            b->x += b->dx; b->y += b->dy;
            int px = b->x / ONE, py = b->y / ONE, hit = abs(px - 120) > g->hw - 4 || abs(py - MIDDLE) > g->hh - 2;
            for (int i = 0; i < STONES; i++) { int x, y; stone(g, i, &x, &y); hit |= abs(px - x) < 9 && abs(py - y) < 9; }
            if (hit) b->flying = THROW_T;
        } else { // the ribbon pulls it back
            int n = THROW_T * 2 + 1 - b->flying;
            if (n <= 0) { b->flying = 0; b->wait = THROW_WAIT; }
            else { b->x += (h->x - b->x) / n; b->y += (h->y - b->y) / n; }
        }
    } else if ((m->pressed[b->holder] & BTN_A) && !h->stun && !b->wait) {
        b->flying = 1;
        b->x = h->x; b->y = h->y;
        b->dx = icos(h->dir) * THROW_SPEED / 256; b->dy = isin(h->dir) * THROW_SPEED / 256;
        sfx(m, SFX_CAST, b->holder);
    }
    if (!b->flying) { b->x = h->x; b->y = h->y; if (h->stun) return; }
    int best = TOUCH * TOUCH * 16, to = -1; // the nearest person it touches, in quarter pixels
    for (int i = 0; i < MAXP; i++) {
        int p = (i + m->tick) % MAXP; // nobody always goes first
        if (!alive(g, m, p) || holding(g, p) || (b->safe && p == b->from)) continue;
        int dx = (g->guy[p].x - b->x) / 64, dy = (g->guy[p].y - b->y) / 64;
        if (dx * dx + dy * dy < best) { best = dx * dx + dy * dy; to = p; }
    }
    if (to < 0) return;
    sfx(m, SFX_CATCH, b->holder);
    sfx(m, SFX_HURT, to);
    b->from = b->holder; b->holder = to;
    b->safe = SAFE; b->flying = b->wait = 0;
    g->guy[to].stun = STUN; g->guy[to].dash = 0;
    b->x = g->guy[to].x; b->y = g->guy[to].y;
    if (g->fuse - g->t < 45 && g->extra < 3) { g->fuse = g->t + 60; g->extra++; } // a pass at the last moment is seen before the pop
}

static int heat(const Hot *g) { return g->phase != RUN ? 0 : g->t >= g->panic ? 3 : g->t * 3 / g->panic; }

static void step(void *state, Match *m) {
    Hot *g = state;
    static const uint8_t beats[4] = { 50, 32, 20, 10 };
    g->t++;
    for (int p = 0; p < MAXP; p++) {
        if (m->here[p]) walk(g, m, p);
        else if (g->guy[p].lives > 0) { g->guy[p].lives = 0; g->guy[p].out = g->round; } // left: out, like a pop this round
    }
    snowballs(g, m);
    int n = left(g, m);
    if (g->phase == WIN) { if (g->t >= WIN_T) m->over = 1; }
    else if (n <= 1 && g->phase != POP) { g->phase = WIN; g->t = 0; memset(g->box, 0, sizeof g->box); sfx(m, SFX_RECORD, EVERYONE); }
    else if (g->phase == POP) {
        if (g->t >= POP_T) { if (n > 1) next_round(g, m); else { g->phase = WIN; g->t = 0; sfx(m, SFX_RECORD, EVERYONE); } }
    } else {
        int boxes = 0; // people left: always fewer presents than people, so somebody stays in
        for (int i = 0; i < BOXES; i++) boxes += g->box[i].on;
        for (int i = 0; i < BOXES; i++) if (boxes >= n && g->box[i].on && !alive(g, m, g->box[i].holder)) { g->box[i].on = 0; boxes--; }
        for (int i = BOXES - 1; i > 0; i--) if (boxes >= n && g->box[i].on) { g->box[i].on = 0; boxes--; }
        for (int i = 0; i < BOXES; i++) if (g->box[i].on && !alive(g, m, g->box[i].holder)) { // they left
            new_holder(g, m, &g->box[i]);
            if (g->phase == RUN && g->fuse - g->t < 240) g->fuse = g->t + 240; // time to pass it on
        }
        if (g->phase == DROP) {
            if (g->t == DROP_T - 40) for (int i = 0; i < BOXES; i++) if (g->box[i].on) sfx(m, SFX_GLINT, g->box[i].holder);
            if (g->t >= DROP_T) { g->phase = RUN; g->t = 0; sfx(m, SFX_GO, EVERYONE); }
        } else {
            for (int i = 0; i < BOXES; i++) { Present *b = &g->box[(i + m->tick) % BOXES]; if (b->on) present(g, m, b); }
            if (++g->beat >= beats[heat(g)]) { g->beat = 0; sfx(m, heat(g) == 3 ? SFX_COUNTDOWN : SFX_SELECT, EVERYONE); }
            if (g->t >= g->fuse) {
                g->phase = POP; g->t = 0;
                sfx(m, SFX_SMASH, EVERYONE);
                for (int i = 0; i < BOXES; i++) {
                    if (!g->box[i].on) continue;
                    int p = g->box[i].holder;
                    Guy *u = &g->guy[p];
                    g->box[i].x = u->x; g->box[i].y = u->y; g->box[i].flying = 0;
                    u->down = 1; u->stun = u->dash = 0;
                    sfx(m, SFX_WIPEOUT, p);
                    if (--u->lives <= 0) { u->out = g->round; u->wait = 0; }
                }
            }
        }
    }
    scores(g, m);
}

// ---- the picture
static const char *const heart[] = { ".kk.kk.", "kRRkRRk", "kRwRRRk", "kRRRRrk", ".kRRrk.", "..krk..", "...k..." };
static const char *const no_heart[] = { ".kk.kk.", "keekeek", "keeeeek", "keeeeek", ".keeek.", "..kek..", "...k..." };

static const char *const snow_hat[] = { "....kkkkk....", "..kkwwwwwkk..", ".kwwwwwwwwsk.", "kwwwwwwwwwssk", "kwwskwwskwssk", ".kkk.kkk.kkk." };

static void fence(int x, int y, int w, int tick, int lights) {
    static const uint16_t bulbs[4] = { RGB(248, 64, 64), RGB(248, 216, 56), RGB(72, 208, 88), RGB(80, 160, 248) };
    rect(x, y - 7, w, 4, RGB(64, 36, 32)); rect(x, y - 6, w, 2, RGB(176, 112, 64));
    for (int i = 0; i * 14 <= w; i++) {
        int px = x + i * 14 + (w % 14) / 2;
        rect(px - 3, y - 11, 6, 12, RGB(64, 36, 32)); rect(px - 2, y - 10, 4, 10, RGB(200, 136, 80)); rect(px + 1, y - 10, 1, 10, RGB(144, 88, 48));
        rect(px - 3, y - 12, 6, 3, RGB(248, 252, 248));
        if (!lights || px + 8 > x + w) continue;
        int on = (tick / 24 + i) % 2;
        rect(px + 5, y - 4, 4, 4, RGB(32, 40, 72)); rect(px + 6, y - 3, 2, 2, on ? bulbs[i % 4] : RGB(120, 120, 136));
    }
}

static void draw_present(const Hot *g, const Match *m, int i, int x, int y) {
    int h = heat(g), red = h == 3 ? m->tick / 4 % 2 : h && m->tick / (h == 2 ? 8 : 14) % 2;
    if (h == 3) { x += m->tick / 2 % 2 * 2 - 1; }
    if (h) { // the glow
        int c = h == 1 ? RGB(248, 176, 48) : h == 2 ? RGB(248, 112, 32) : RGB(248, 32, 32);
        for (int d = 1; d <= (h == 3 && !red ? 2 : 1); d++) {
            sprite_flat(&art_present, i, x - d, y, 0, c); sprite_flat(&art_present, i, x + d, y, 0, c);
            sprite_flat(&art_present, i, x, y - d, 0, c); sprite_flat(&art_present, i, x, y + d, 0, c);
        }
    }
    if (red && h == 3) { sprite_flat(&art_present, i, x, y, 0, RGB(248, 120, 72)); rect(x - 1, y - 4, 2, 10, RGB(255, 248, 176)); rect(x - 5, y + 1, 10, 2, RGB(255, 248, 176)); }
    else sprite(&art_present, i, x, y, 0);
    int s = m->tick / 3 % 3; // the spark on top
    if (g->phase == RUN) { rect(x - 1, y - 10 - s % 2, 3, 3, RGB(248, 128, 32)); rect(x, y - 10 - s, 1, 2, RGB(255, 248, 160)); }
}

static void draw_guy(const Hot *g, const Match *m, int p, int me, int sh) {
    const Guy *u = &g->guy[p];
    int x = u->x / ONE, y = u->y / ONE + sh - 5, d = (u->dir + 16) / 32 & 7, flip = d >= 3 && d <= 5;
    int f = d == 2 ? MINI_DOWN : d == 6 ? MINI_UP : MINI_SIDE, hold = g->phase == RUN && holding(g, p);
    if (u->lives <= 0) { // out: lie there, then hop to the fence
        int k = clampi(u->down - LIE, 0, WALK);
        y = (y * (WALK - k) + TOP * k) / WALK - isin(k * 128 / WALK) * 14 / 256;
        if (k == WALK && !u->moving) f = MINI_DOWN;
    }
    if (u->down && u->down < LIE) f = MINI_LYING;
    else if (u->stun) { f = MINI_HIT; y -= u->stun > STUN / 2 ? 2 : 0; }
    else if (u->cheer || (g->phase == WIN && u->lives > 0)) { f = MINI_CHEER; y -= m->tick / 6 % 2 * 3; }
    else if (u->moving) f += walk_frame(m->tick);
    if (hold) { // a red ring on the ground
        int r = 11 + m->tick / 8 % 2;
        disc(x, y + 6, r, 6, RGB(248, 96, 80)); ellipse(x, y + 6, r, 6, RGB(176, 16, 32));
    }
    if (u->dash) for (int i = 1; i < 4; i++) sprite(&art_puff, i - 1, x - icos(u->dir) * i * 7 / 256, y + 5 - isin(u->dir) * i * 7 / 256, 0);
    mini(m, p, f, x, y, flip, me);
    if (u->down && u->down < LIE) for (int i = 0; i < 3; i++) { // dizzy
        int a = m->tick * 5 + i * 85;
        rect(x + icos(a & 255) * 9 / 256 - 1, y - 9 + isin(a & 255) * 3 / 256, 3, 3, RGB(152, 96, 0)); rect(x + icos(a & 255) * 9 / 256, y - 9 + isin(a & 255) * 3 / 256, 1, 1, RGB(255, 240, 80));
    }
    if (u->lives > 0 && u->snow > SNOW_SAFE) art(snow_hat, 6, x, y - 7, 0);
    if (u->lives <= 0 && u->cheer) art(heart, 7, x + 11, y + 3 - (40 - u->cheer) / 6, 0);
    if (p == me && u->lives > 0 && u->wait) { // the dash comes back
        rect(x - 8, y + 13, 16, 4, RGB(32, 40, 72)); rect(x - 7, y + 14, 14 * (DASH_WAIT - u->wait) / DASH_WAIT, 2, RGB(80, 208, 248));
    }
}

static void draw(const void *state, const Match *m, int me) {
    const Hot *g = state;
    char t[40];
    int sh = g->phase == POP && g->t < 20 ? (g->t / 2 % 2 * 2 - 1) * (g->t < 10 ? 3 : 1) : 0;
    int x0 = 120 - g->hw, y0 = MIDDLE - g->hh + sh, w = g->hw * 2, h = g->hh * 2;
    // the snow: blue outside, bright in the yard
    fill(RGB(152, 184, 224));
    for (int i = 0; i < 60; i++) rect(i * 83 % 240, 18 + i * 47 % 162, 2 + i % 3, 1, RGB(184, 208, 240));
    rect(x0, y0, w, h + 2, RGB(232, 244, 248));
    rect(x0, y0, w, 4, RGB(184, 208, 240));
    for (int i = 0; i < 70; i++) {
        int x = x0 + 6 + i * 89 % (w - 14), y = y0 + 8 + i * 53 % (h - 12);
        rect(x, y, 3 + i % 3, 1, RGB(200, 220, 240)); if (i % 4 == 0) rect(x + 1, y - 1, 2, 1, RGB(255, 255, 255));
    }
    if (g->hw < 108) for (int i = 0; i < 4; i++) sprite(&art_obstacles, i % 2, i < 2 ? (x0 - 8) / 2 : 240 - (x0 - 8) / 2, (i % 2 ? 130 : 70), i > 1);
    for (int i = 0; i * 14 < h; i++) for (int s = 0; s < 2; s++) { // the sides
        int x = s ? x0 + w : x0 - 4, y = y0 + i * 14;
        rect(x, y, 4, 13, RGB(64, 36, 32)); rect(x + 1, y + 2, 2, 10, RGB(200, 136, 80)); rect(x, y - 1, 4, 3, RGB(248, 252, 248));
    }
    for (int i = 0; i <= MAXP; i++) { // the people at the fence, you in front
        int p = i < MAXP ? i : me;
        if (p >= 0 && (p == me) == (i == MAXP) && m->here[p] && g->guy[p].lives <= 0 && g->guy[p].down >= LIE + WALK) draw_guy(g, m, p, me, 0);
    }
    if (me >= 0 && m->here[me] && g->guy[me].lives <= 0 && g->guy[me].down >= LIE + WALK && g->phase == RUN) // where your snowball will roll, pale until the next one is ready
        for (int y = y0 + 8 + m->tick / 4 % 10; y < y0 + h - 4; y += 10) { int x = g->guy[me].x / ONE; rect(x - 1, y, 3, 4, g->guy[me].wait ? RGB(176, 200, 232) : color_of(m, me)); }
    fence(x0 - 4, y0 + 2, w + 8, m->tick, 1);
    // who gets it next: a ring on the ground
    if (g->phase == DROP) for (int i = 0; i < BOXES; i++) if (g->box[i].on) {
        const Guy *u = &g->guy[g->box[i].holder];
        int r = 12 + clampi(DROP_T - g->t, 0, 40) / 3;
        ellipse(u->x / ONE, u->y / ONE + 1, r, r / 2, RGB(216, 32, 40)); ellipse(u->x / ONE, u->y / ONE + 1, r - 1, r / 2 - 1, RGB(216, 32, 40));
    }
    // people and trees, the far ones first
    for (int y = y0 - 2; y <= y0 + h + 6; y++) {
        for (int i = 0; i < STONES; i++) {
            int sx, sy;
            stone(g, i, &sx, &sy);
            if (sy + sh != y) continue;
            disc(sx, y + 2, 12, 4, RGB(184, 208, 240));
            sprite(&art_obstacles, (i + g->layout) % 2 ? 4 : i / 2, sx, y - 10, 0);
        }
        for (int p = 0; p < MAXP; p++)
            if (m->here[p] && g->guy[p].y / ONE + sh == y && (g->guy[p].lives > 0 || g->guy[p].down < LIE + WALK)) draw_guy(g, m, p, me, sh);
    }
    fence(x0 - 4, y0 + h + 8, w + 8, m->tick, 0);
    for (int p = 0; p < MAXP; p++) { // the snowballs
        const Guy *u = &g->guy[p];
        int x = u->ball_x / ONE, y = u->ball_y / ONE + sh, over = clampi(y0 + 10 - y, 0, 12); // a hop over the fence
        if (u->splat) sprite(&art_splat, clampi(2 - u->splat / 5, 0, 2), x, y - 5, 0);
        if (!u->ball) continue;
        if (!over) { rect(x - 4, y - 22, 2, 14, RGB(184, 208, 240)); rect(x + 3, y - 18, 2, 10, RGB(184, 208, 240)); disc(x, y + 1, 7, 3, RGB(152, 184, 224)); }
        y -= 5 + over;
        disc(x, y, 7, 7, RGB(48, 56, 104)); disc(x, y, 6, 6, RGB(184, 208, 240)); disc(x - 1, y - 1, 5, 5, RGB(255, 255, 255));
        rect(x - 2, y - 4 + m->tick / 3 % 4 * 2, 3, 2, RGB(152, 184, 224)); // it rolls
    }
    for (int i = 0; i < BOXES; i++) {
        const Present *b = &g->box[i];
        if (!b->on) continue;
        const Guy *u = &g->guy[b->holder];
        int x = u->x / ONE, y = u->y / ONE;
        if (g->phase == DROP) {
            int k = DROP_T - g->t;
            draw_present(g, m, i, x, y - 20 - k * k / 20);
        } else if (g->phase == RUN && b->flying) {
            int bx = b->x / ONE, by = b->y / ONE - 6;
            disc(bx, by + 10, 5, 2, RGB(152, 184, 224));
            line(x, y - 7, bx, by, RGB(176, 16, 32)); line(x, y - 6, bx, by + 1, RGB(248, 88, 88));
            draw_present(g, m, i, bx, by);
        } else if (g->phase == RUN) {
            draw_present(g, m, i, x, y - 20 - (u->stun ? u->stun / 2 : 0));
            if (b->holder == me) sprite(&art_arrow, 0, x, y - 37 - m->tick / 8 % 2, 0);
            if (u->stun) sprite(&art_pp_burst, u->stun < STUN / 2, x, y - 8, 0);
        } else if (g->phase == POP) { // the bang: a ring, snow and confetti
            static const uint16_t paper[5] = { RGB(232, 40, 48), RGB(248, 208, 48), RGB(56, 184, 80), RGB(64, 136, 240), RGB(255, 255, 255) };
            x = b->x / ONE; y = b->y / ONE - 6;
            if (g->t < 6) { disc(x, y, 10 + g->t * 4, 10 + g->t * 4, RGB(248, 144, 40)); disc(x, y, 6 + g->t * 3, 6 + g->t * 3, RGB(255, 248, 176)); }
            else if (g->t < 16) for (int r = 0; r < 3; r++) ellipse(x, y, 16 + g->t * 2 + r, 16 + g->t * 2 + r, r == 1 ? RGB(255, 248, 176) : RGB(248, 144, 40));
            if (g->t < 55) for (int k = 0; k < 28; k++) {
                int a = k * 73 & 255, far = (12 + k * 7 % 30) * clampi(g->t * 2, 0, 40) / 40;
                int cx = x + icos(a) * far / 256, cy = y + isin(a) * far / 256 - isin(clampi(g->t * 3, 0, 128)) * 12 / 256 + g->t * g->t / 250;
                rect(cx - 1, cy - 1, 4, 4, RGB(48, 48, 80)); rect(cx, cy, 2, 2, paper[k % 5]);
            }
            if (g->t > 5) text(clampi(x, 24, 216), y - 18 - clampi(g->t / 4, 0, 8), g->guy[b->holder].lives > 0 ? "Pop!" : "Out!", RED);
        }
    }
    // the top line
    rect(0, 0, 240, 15, RGB(32, 40, 80)); rect(0, 15, 240, 1, RGB(16, 20, 48));
    int has = me >= 0 && holding(g, me), ink = WHITE;
    const char *s = "Watch out!";
    if (g->phase == WIN) {
        s = "Finished!";
        for (int p = 0; p < MAXP; p++) if (alive(g, m, p)) { snprintf(t, sizeof t, p == me ? "You win!" : "%s wins!", names[m->who[p]]); s = t; }
        ink = YELLOW;
    } else if (g->phase == POP) { s = "POP!"; ink = YELLOW; }
    else if (me < 0) s = "Who will hold it last?";
    else if (g->guy[me].lives <= 0) s = "A: Roll a snowball!";
    else if (has) { s = g->phase == DROP ? "It's coming to you!" : "Pass it on!  A: Throw"; ink = m->tick / 10 % 2 ? YELLOW : WHITE; }
    else if (g->phase == RUN && g->guy[me].snow > SNOW_SAFE) s = "Brrr!   B: Shake it off";
    else if (g->phase == RUN) s = "Run away!   B: Dash";
    text(120, 8, s, ink);
    if (m->players > 4) { snprintf(t, sizeof t, "%d in", left(g, m)); text_at(206, 8, t, WHITE); }
    else { // hearts at the bottom
        int n = 0, lives = m->players <= 2 ? 3 : 2, all = count_here(m);
        for (int p = 0; p < MAXP; p++) {
            if (!m->here[p]) continue;
            int x = 120 + (n++ * 2 - all + 1) * 29 - 27;
            rect(x, 168, 54, 12, RGB(32, 40, 80)); rect(x, 168, 3, 12, seat_color[p]);
            sprite(&art_mini[m->who[p]], MINI_DOWN, x + 13, 170, 0);
            for (int i = 0; i < lives; i++) art(i < g->guy[p].lives ? heart : no_heart, 7, x + 27 + i * 9, 174, 0);
        }
    }
}

const GameDef game_hotpresent = { "Hot Present", "Don't be holding it when it pops!", { "+: Touch someone to pass it", "A: Throw it. Out? Roll snowballs!", "B: Dash. Last one in wins!" },
                                  10, 0, SONG_HORSE, GAME(Hot), start, step, draw };
