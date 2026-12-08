// Ice Bumpers: everyone slides over a frozen pond in a rubber tube. Bump the others into the water. Last one on the ice wins.
// A is a dash: it knocks others far away, and needs 1.2 seconds to fill up again (the tube gets its color back).
// The edge of the ice cracks, blinks and falls in five steps, until there is room for only one.
// A point for everyone you outlast. Falling within 0.2 seconds of each other counts as the same moment.
// 2 players: first to 3 rounds (at most 5). 3 or 4: 4 rounds. 5 to 8: 3 rounds.
// The pond is a real circle in the rules, so every seat is equal. Only the picture is flattened.
#include "../park.h"

enum { U = 4096,                // one pixel
       RAD = 11,                // a tube
       THRUST = 190, DASH = U * 22 / 10, KNOCK = U * 5 / 10, TOP = U * 4,
       HOT = 18, COOL = 72,     // frames: a dash hits hard, until the next dash
       STEPS = 5, WARN = 110, SAME = 12, CY = 99 };
enum { READY, PLAY, END };
typedef struct {
    int32_t x, y, vx, vy;       // from the middle of the pond
    int32_t dir;                // where they look, as an angle
    int32_t cool, hot, hit;     // frames left
    int32_t out;                // the frame they fell, 0: still on the ice
    int32_t total, won;         // points before this round, points this round
    int32_t playing;
} Tube;
typedef struct { int32_t x, y, t, big; } Bang;
typedef struct {
    Tube tube[MAXP];
    Bang bang[8];
    int32_t next_bang, round, phase, t, fallen, last_out, size;
} Bumpers;

static int rounds(const Match *m) { return m->players <= 2 ? 5 : m->players <= 4 ? 4 : 3; }
static int length(const Match *m) { return m->players <= 2 ? 900 : m->players <= 4 ? 1140 : 1440; }
static int radius(const Bumpers *g, int fallen) { return g->size - (g->size - 8) * fallen / STEPS; }
static int fall_time(const Match *m, int step) { return length(m) * (step + 2) / (STEPS + 1); } // when step 0, 1, ... falls

static void next_round(Bumpers *g, Match *m) {
    int order[MAXP], n = 0, turn = rnd(m, 256);
    g->phase = READY;
    g->t = g->fallen = g->last_out = 0;
    memset(g->bang, 0, sizeof g->bang);
    for (int p = 0; p < MAXP; p++) {
        int total = m->score[p];
        g->tube[p] = (Tube){ .total = total, .playing = m->here[p] };
        if (m->here[p]) order[n++] = p;
    }
    for (int i = n - 1; i > 0; i--) { int j = rnd(m, i + 1), o = order[i]; order[i] = order[j]; order[j] = o; }
    for (int i = 0; i < n; i++) { // a circle, everyone looks at the middle
        Tube *a = &g->tube[order[i]];
        int angle = turn + i * 256 / n, far = g->size * 62 / 100;
        a->x = icos(angle) * far * (U / 256);
        a->y = isin(angle) * far * (U / 256);
        a->dir = (angle + 128) & 255;
    }
}
static void start(void *state, Match *m) {
    Bumpers *g = state;
    g->size = 56 + 6 * clampi(m->players, 2, 8);
    next_round(g, m);
    g->phase = PLAY; // the shared countdown was enough
}

static void bang(Bumpers *g, int x, int y, int big) { g->bang[g->next_bang++ & 7] = (Bang){ x, y, g->t, big }; g->next_bang &= 7; }

static void controls(Bumpers *g, Match *m) {
    for (int p = 0; p < MAXP; p++) {
        Tube *a = &g->tube[p];
        if (a->hit) a->hit--;
        if (a->hot) a->hot--;
        if (a->cool && !--a->cool && !a->out) sfx(m, SFX_GLINT, p);
        if (!a->playing || a->out) continue;
        int h = m->held[p], dx = !!(h & BTN_RIGHT) - !!(h & BTN_LEFT), dy = !!(h & BTN_DOWN) - !!(h & BTN_UP);
        if (dx || dy) {
            a->dir = dx ? dy ? dx > 0 ? dy > 0 ? 32 : 224 : dy > 0 ? 96 : 160 : dx > 0 ? 0 : 128 : dy > 0 ? 64 : 192;
            a->vx += icos(a->dir) * THRUST / 256;
            a->vy += isin(a->dir) * THRUST / 256;
        }
        if (m->pressed[p] & BTN_A && !a->cool) {
            a->vx += icos(a->dir) * (DASH / 256);
            a->vy += isin(a->dir) * (DASH / 256);
            a->cool = COOL;
            a->hot = HOT;
            sfx(m, SFX_WHOOSH, p);
        }
    }
}

// Everyone against everyone, from where they are now. The changes are added up and used together, so no seat goes first.
static void collide(Bumpers *g, Match *m) {
    int px[MAXP] = { 0 }, py[MAXP] = { 0 }, ix[MAXP] = { 0 }, iy[MAXP] = { 0 }, done[MAXP] = { 0 };
    for (int p = 0; p < MAXP; p++) for (int q = p + 1; q < MAXP; q++) {
        Tube *a = &g->tube[p], *b = &g->tube[q];
        if (!a->playing || !b->playing || a->out || b->out) continue;
        int dx = b->x - a->x, dy = b->y - a->y;
        if (abs(dx) >= 2 * RAD * U || abs(dy) >= 2 * RAD * U) continue;
        int d = isqrt((int64_t)dx * dx + (int64_t)dy * dy);
        if (d >= 2 * RAD * U) continue;
        int nx = d ? dx * 256LL / d : 256, ny = d ? dy * 256LL / d : 0, apart = (2 * RAD * U - d) / 2;
        px[p] -= apart / 256 * nx; py[p] -= apart / 256 * ny;
        px[q] += apart / 256 * nx; py[q] += apart / 256 * ny;
        int va = (a->vx * nx + a->vy * ny) / 256, vb = (b->vx * nx + b->vy * ny) / 256, v = va - vb; // speed toward each other
        if (v <= 0) continue;
        int hard_a = a->hot && va > U / 2, hard_b = b->hot && -vb > U / 2; // who rams whom
        int to_b = v * 15 / 16 + hard_a * KNOCK, to_a = v * 15 / 16 + hard_b * KNOCK;
        if (hard_a && !hard_b) to_a = to_a * 3 / 4; // you keep rolling a little
        if (hard_b && !hard_a) to_b = to_b * 3 / 4;
        ix[p] -= to_a / 16 * nx / 16; iy[p] -= to_a / 16 * ny / 16;
        ix[q] += to_b / 16 * nx / 16; iy[q] += to_b / 16 * ny / 16;
        if (hard_a) { b->hit = 34; done[p] = 1; }
        if (hard_b) { a->hit = 34; done[q] = 1; }
        if (hard_a || hard_b) { sfx(m, SFX_SMASH, p); sfx(m, SFX_SMASH, q); }
        else if (v > U / 2) { sfx(m, SFX_BOUNCE, p); sfx(m, SFX_BOUNCE, q); }
        if (v > U / 2) bang(g, (a->x + b->x) / 2, (a->y + b->y) / 2, hard_a || hard_b);
    }
    for (int p = 0; p < MAXP; p++) {
        Tube *a = &g->tube[p];
        a->x += px[p]; a->y += py[p];
        a->vx += ix[p]; a->vy += iy[p];
        if (done[p]) a->hot = 0;
        int v = isqrt((int64_t)a->vx * a->vx + (int64_t)a->vy * a->vy);
        if (v > TOP) { a->vx = (int64_t)a->vx * TOP / v; a->vy = (int64_t)a->vy * TOP / v; }
    }
}

static int off_ice(const Bumpers *g, const Tube *a) {
    int64_t r = (radius(g, g->fallen) + 2) * U;
    return (int64_t)a->x * a->x + (int64_t)a->y * a->y > r * r;
}

static void step(void *state, Match *m) {
    Bumpers *g = state;
    g->t++;
    if (count_here(m) < 2) { m->over = 1; return; }
    if (g->phase == READY) {
        if (g->t >= 75) { g->phase = PLAY; g->t = 0; sfx(m, SFX_GO, EVERYONE); }
        return;
    }
    if (g->phase == END) {
        for (int p = 0; p < MAXP; p++) { // the winner slides to a stop, and can't fall in anymore
            Tube *a = &g->tube[p], old = *a;
            if (!a->playing || a->out) continue;
            a->x += a->vx; a->y += a->vy;
            a->vx -= a->vx / 8; a->vy -= a->vy / 8;
            if (off_ice(g, a)) { a->x = old.x; a->y = old.y; a->vx = a->vy = 0; }
        }
        if (g->t < 105) return;
        int done = ++g->round >= rounds(m);
        if (m->players <= 2) for (int p = 0; p < MAXP; p++) if (m->score[p] >= 3) done = 1;
        if (done) { g->round--; m->over = 1; }
        else next_round(g, m);
        return;
    }
    controls(g, m);
    collide(g, m);
    if (g->fallen < STEPS) {
        int left = fall_time(m, g->fallen) - g->t;
        if (left == WARN) sfx(m, SFX_RUMBLE, EVERYONE);
        if (left <= 0) { g->fallen++; sfx(m, SFX_CRUMBLE, EVERYONE); }
    }
    int alive = 0;
    for (int p = 0; p < MAXP; p++) {
        Tube *a = &g->tube[p];
        if (!a->playing || a->out) continue;
        a->x += a->vx; a->y += a->vy;
        int drag = a->hot ? 18 : 48;
        a->vx -= a->vx / drag; a->vy -= a->vy / drag;
        if (!m->here[p] || off_ice(g, a)) {
            a->out = g->last_out = g->t;
            sfx(m, SFX_SPLASH, EVERYONE);
            if (m->here[p]) sfx(m, SFX_HURT, p);
        } else alive++;
    }
    for (int p = 0; p < MAXP; p++) { // the score is always right, also in the middle of a round
        Tube *a = &g->tube[p];
        if (!a->playing) continue;
        a->won = 0;
        for (int q = 0; q < MAXP; q++) {
            const Tube *b = &g->tube[q];
            if (b->playing && b->out && (a->out ? a->out : g->t) - b->out >= SAME) a->won++;
        }
        m->score[p] = a->total + a->won;
    }
    if ((alive <= 1 && g->t - g->last_out >= SAME) || g->t > length(m) + 120) {
        g->phase = END;
        g->t = 0;
        for (int p = 0; p < MAXP; p++) if (g->tube[p].playing && !g->tube[p].out) sfx(m, SFX_BELLS, EVERYONE);
    }
}

// ---- the picture
#define WATER RGB(16, 32, 80)
#define WAVE RGB(40, 72, 136)
#define FOAM RGB(144, 200, 240)
#define ICE RGB(200, 232, 248)
#define ICE_EDGE RGB(88, 144, 200)
#define CRACK RGB(72, 120, 184)
#define SNOW RGB(240, 248, 248)
#define SNOW_DIM RGB(168, 192, 224)
static int flat(int y) { return y * 11 / 16; }
static int sx(int x) { return 120 + (x >> 12); }
static int sy(int y) { return CY + (int)((int64_t)y * 11 / 16 >> 12); }

// Half of a tube: the back goes behind the person, the front over their legs. full: 0 to 256, how much of the dash is back.
static void tube(int cx, int cy, int p, int front, int spin, int full, int flash) {
    for (int y = front ? 0 : -8; y <= (front ? 10 : -1); y++) for (int x = -12; x <= 12; x++) {
        int out = x * x * 81 + y * y * 144, low = x * x * 81 + (y - 2) * (y - 2) * 144, in = x * x * 16 + (y + 1) * (y + 1) * 36, c;
        if (out > 11800 && (y < 0 || low > 11800)) continue;
        if (in < 16 * 36) c = RGB(32, 40, 72);                                  // the hole
        else if ((y >= 0 ? low : out) > 9700) c = RGB(16, 24, 48);             // the outline
        else if (out > 8300 && y > 0) c = seat_shade[p];                        // the side
        else {
            int a = iatan(y * 3, x * 2);
            c = ((a + 64) & 255) >= full ? seat_shade[p] : flash ? RGB(248, 248, 248) : ((a + spin) & 63) < 18 ? RGB(248, 248, 248) : seat_color[p];
        }
        rect(cx + x, cy + y, 1, 1, c);
    }
}

static void rider(const Bumpers *g, const Match *m, int p, int me) {
    const Tube *a = &g->tube[p];
    int x = sx(a->x), y = sy(a->y), win = g->phase == END, side = a->dir != 64 && a->dir != 192;
    int f = win ? MINI_CHEER : a->hit ? MINI_HIT : side && g->phase == PLAY && (a->dir + 32) % 128 <= 64 ? MINI_SIDE : a->dir > 128 ? MINI_UP : MINI_DOWN;
    int hop = win ? abs(isin(g->t * 6)) / 50 : a->hit > 24 ? 34 - a->hit : a->hit > 14 ? a->hit - 14 : 0;
    if (a->hit) x += a->hit / 2 % 2;
    if (a->hot) for (int i = 1; i < 4; i++) // snow behind a dash
        sprite(&art_puff, i - 1, x - icos(a->dir) * i * 7 / 256, y + 4 - flat(isin(a->dir) * i * 7 / 256), 0);
    disc(x, y + 5, 12, 7, CRACK);
    y -= hop / 2;
    int full = 256 - a->cool * 256 / COOL, flash = a->hot > HOT - 5, spin = (a->x + a->y) / U * 3;
    tube(x, y, p, 0, spin, full, flash);
    sprite(&art_mini[m->who[p]], f, x, y - 6, a->dir > 64 && a->dir < 192);
    tube(x, y, p, 1, spin, full, flash);
    if (a->hit) for (int i = 0; i < 3; i++) { // dizzy stars
        int t = a->hit * 8 + i * 85, u = x + icos(t) * 10 / 256, v = y - 14 + isin(t) * 3 / 256;
        rect(u - 1, v, 3, 1, RGB(248, 224, 48)); rect(u, v - 1, 1, 3, RGB(248, 224, 48));
    }
    if (p == me) sprite(&art_arrow, m->tick / 16 & 1, x, y - 21, 0);
}

static void draw(const void *state, const Match *m, int me) {
    const Bumpers *g = state;
    char t[40];
    int r = radius(g, g->fallen), n = 0;
    int since = g->phase == PLAY && g->fallen ? g->t - fall_time(m, g->fallen - 1) : 999;
    int shake = since < 14 ? (since & 2) - 1 : 0, cx = 120 + shake;
    // water
    fill(WATER);
    for (int i = 0; i < 66; i++) {
        int x = (i * 73 + m->tick / 12 * (i % 3 ? 1 : -1) + 480) % 256 - 8, y = 16 + i * 5 / 2;
        rect(x, y, 5 + i % 4, 1, WAVE); rect(x + 2, y + 1, 3 + i % 3, 1, RGB(24, 48, 104));
    }
    // snowy corners, where people dry off
    for (int i = 0; i < 4; i++) {
        int x = i & 1 ? 239 : 0, y = i & 2 ? 182 : 16;
        disc(x, y + 3, 50, 34, RGB(8, 16, 48)); disc(x, y + 2, 49, 33, SNOW_DIM); disc(x, y, 48, 32, SNOW);
    }
    sprite(&art_obstacles, 0, 3, 24, 0); sprite(&art_obstacles, 1, 236, 24, 0);
    // the piece that just fell, floating away
    if (since < 50) for (int i = 0; i < 22; i++) {
        int a = i * 256 / 22, far = (r + radius(g, g->fallen - 1)) / 2 + since / 8 + i % 3 * 3, s = (50 - since) * (7 + i % 3) / 50;
        int x = cx + icos(a) * far / 256, y = CY + 3 + flat(isin(a) * far / 256) + since / 10;
        disc(x, y + 1, s, flat(s), ICE_EDGE); disc(x, y, s, flat(s), ICE);
    }
    // the ice: foam, a thick edge, the top, and lines where it will break
    int foam = m->tick / 20 % 3;
    ellipse(cx, CY + 4, r + 4 + foam, flat(r) + 3 + foam, WAVE);
    disc(cx, CY + 6, r + 1, flat(r) + 1, RGB(8, 16, 48)); disc(cx, CY + 4, r + 1, flat(r) + 1, ICE_EDGE); disc(cx, CY, r + 1, flat(r) + 1, SNOW);
    int left = g->fallen < STEPS ? fall_time(m, g->fallen) - g->t : 9999, warn = g->phase == PLAY && left <= WARN;
    int blink = warn && left / (left > 50 ? 10 : 5) % 2;
    disc(cx, CY, r - 1, flat(r) - 1, blink ? RGB(248, 160, 152) : warn ? RGB(168, 208, 240) : ICE);
    if (warn) {
        int in = radius(g, g->fallen + 1);
        for (int i = 0; i < 18; i++) { // the cracks grow from the outside
            int a = i * 256 / 18 + i % 3 * 3, ox = 0, oy = 0, reach = clampi((WARN - left) / 8, 1, 4);
            for (int k = 0; k <= reach; k++) {
                int far = r - (r - in) * k / 4, b = a + (k & 1 ? 4 : -2), x = cx + icos(b) * far / 256, y = CY + flat(isin(b) * far / 256);
                if (k) { line(ox, oy, x, y, CRACK); line(ox, oy + 1, x, y + 1, SNOW); }
                ox = x; oy = y;
            }
        }
        disc(cx, CY, in, flat(in), ICE);
        ellipse(cx, CY, in, flat(in), CRACK);
    }
    for (int i = g->fallen + 1 + warn; i <= STEPS; i++) ellipse(cx, CY, radius(g, i), flat(radius(g, i)), RGB(168, 208, 240));
    for (int i = 0; i < 9; i++) { // shine and skate marks
        int a = i * 101, far = 14 + i * 37 % 88, x = cx + icos(a) * far / 256, y = CY + flat(isin(a) * far / 256);
        if (far + 12 < (warn ? radius(g, g->fallen + 1) : r)) { line(x - 4, y + 2, x + 4, y - 2, SNOW); line(x - 1, y + 3, x + 4, y, SNOW); }
    }
    // splashes
    for (int p = 0; p < MAXP; p++) {
        const Tube *a = &g->tube[p];
        int s = g->phase == END ? g->t + 12 : g->t - a->out, x = sx(a->x), y = sy(a->y) + 3;
        if (g->phase == END) s += g->last_out - a->out;
        if (!a->playing || !a->out || s > 50) continue;
        ellipse(x, y, 6 + s / 3, 4 + s / 5, FOAM); ellipse(x, y, 3 + s / 4, 2 + s / 6, WAVE);
        if (s < 12) tube(x, y + s / 2, p, 0, 0, 256, 0);
        if (s < 26) for (int i = 0; i < 9; i++) {
            int u = x + (i - 4) * s / 4, v = y - s * (3 + i % 3) / 3 + s * s / 14;
            disc(u, v, 2, 2, i % 2 ? FOAM : SNOW);
        }
    }
    // people on the ice, the ones in front last
    uint8_t drawn[MAXP] = { 0 };
    for (;;) {
        int best = -1;
        for (int p = 0; p < MAXP; p++) if (g->tube[p].playing && !g->tube[p].out && !drawn[p] && m->here[p] && (best < 0 || g->tube[p].y < g->tube[best].y)) best = p;
        if (best < 0) break;
        drawn[best] = 1;
        rider(g, m, best, me);
    }
    for (int i = 0; i < 8; i++) {
        const Bang *b = &g->bang[i];
        int s = g->t - b->t;
        if (g->phase != PLAY || !b->t || s < 0 || s >= (b->big ? 15 : 9)) continue;
        if (b->big) sprite(&art_splat, s / 5, sx(b->x), sy(b->y) - 4, 0);
        else sprite(&art_puff, s / 3, sx(b->x), sy(b->y) - 2, 0);
    }
    // everyone who is out, in the corners. A: jump
    for (int p = 0, i = 0; p < MAXP; p++) {
        const Tube *a = &g->tube[p];
        if (!a->playing) continue;
        int spot = i++, right = spot & 1, low = spot >> 1 & 1, near = spot >> 2;
        int s = g->phase == END ? g->t + 12 + g->last_out - a->out : g->t - a->out;
        if (!a->out || !m->here[p] || s < 30) continue;
        int x = near ? 11 : 31, y = low ? near ? 157 : 168 : near ? 36 : 27;
        mini(m, p, m->held[p] & BTN_A ? MINI_CHEER : MINI_DOWN, right ? 239 - x : x, y - (m->held[p] & BTN_A ? m->tick / 6 % 2 * 3 : 0), 0, me);
    }
    for (int p = 0; p < MAXP; p++) { // "Out!" over everything
        const Tube *a = &g->tube[p];
        int s = g->phase == END ? g->t + 12 + g->last_out - a->out : g->t - a->out;
        if (a->playing && a->out && m->here[p] && s < 50) text(clampi(sx(a->x), 18, 222), clampi(sy(a->y) - 8 - s / 4, 24, 168), "Out!", p == me ? RED : WHITE);
    }
    // the score
    rect(0, 0, GW, 15, RGB(16, 24, 48)); rect(0, 15, GW, 1, RGB(88, 144, 200));
    for (int p = 0; p < MAXP; p++) n += g->tube[p].playing;
    for (int p = 0, i = 0; p < MAXP; p++) {
        const Tube *a = &g->tube[p];
        if (!a->playing) continue;
        int x = 120 + (i++ * 2 - n + 1) * 14;
        if (p == me) { rect(x - 13, 1, 26, 13, RGB(56, 72, 120)); frame(x - 13, 1, 26, 13, RGB(248, 224, 48)); }
        disc(x - 6, 7, 4, 4, a->out ? seat_shade[p] : seat_color[p]);
        if (a->out) { line(x - 9, 4, x - 3, 10, RGB(248, 248, 248)); line(x - 3, 4, x - 9, 10, RGB(248, 248, 248)); }
        else disc(x - 6, 7, 1, 1, RGB(16, 24, 48));
        snprintf(t, sizeof t, "%d", (int)m->score[p]);
        text(x + 6, 8, t, p == me ? YELLOW : WHITE);
    }
    if (g->phase == READY) {
        snprintf(t, sizeof t, g->round == rounds(m) - 1 ? "Last round!" : "Round %d", (int)g->round + 1);
        text_big(120, 32, t, YELLOW, 2);
    } else if (g->phase == END) {
        int winner = -1, on_ice = 0;
        for (int p = 0; p < MAXP; p++) if (g->tube[p].playing && !g->tube[p].out && m->here[p]) { winner = p; on_ice++; }
        if (on_ice != 1) winner = -1; // nobody, or the time was up
        if (winner >= 0) snprintf(t, sizeof t, winner == me ? "You win!" : "%s wins!", names[m->who[winner]]);
        text_big(120, 31, winner >= 0 ? t : "Draw!", YELLOW, 2);
        if (me >= 0 && g->tube[me].playing && g->tube[me].won) {
            snprintf(t, sizeof t, "You: +%d", (int)g->tube[me].won);
            text(120, 152, t, WHITE);
        }
    }
}

const GameDef game_bumpers = { "Ice Bumpers", "Bump the others off the ice", { "+: Slide", "A: Dash and knock them away", "The ice gets smaller. Stay on it!" },
                               8, 0, SONG_SLED, GAME(Bumpers), start, step, draw };
