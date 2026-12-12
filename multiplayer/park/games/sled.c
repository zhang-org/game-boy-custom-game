// Sled Race: everyone slides down the same long hill, side by side. First over the finish line wins.
// A jumps (hold it: higher). After a landing the next jump waits REST frames, so mashing A doesn't make you fly over everything.
// Landing on a downhill part (white snow) is fast. Stars and ice: fast. Logs and rocks: tumble. Snow piles: slow. Ramps: a big jump.
// Whoever is behind gets up to 12% more speed. Up to 10 people: each has a lane, yours in front; with more than 4 the lanes get thinner. It ends 12 seconds after the first finish. The results show each time and the gap to 1st.
// In teams (0142, .add_up): the race is the same, but your place over the line is points for your team (N people: 1st N, 2nd N-1 ... last 1; not over
// the line when it ends: 0), and the team with the most points wins. The room evens the teams with CPUs. Sleds are in the team's colors, and from the
// first finish on the team points show at the bottom left. Your own place ("3rd") and your time stay yours, and a best is still your own time.
#include "../park.h"

enum { LEN = 9600, NODES = LEN / 32 + 24, THINGS = 80, START_X = 64, // pixels; the hill has a height every 32 pixels
       LAST = 100 * 60, WAIT = 12 * 60, TUMBLE = 42, RAMP_W = 38, RAMP_H = 14, LANE = 13,
       REST = 10, MISS = 36 }; // MISS: in 100, how often a CPU forgets to jump
enum { LOG, ROCK, ICE, DRIFT, RAMP, STAR };
enum { W_NONE, W_FAST, W_OOF, W_DEEP, W_STAR };
typedef struct { int16_t x; uint8_t kind, size; } Thing; // size: width of ice, half the width of a snow pile, height of a star; 1: the second log of a pair
typedef struct {
    int32_t x, y, v, vy;        // y grows down; y is where the sled touches the snow
    int32_t ang;                // 256 is a full turn
    int32_t fin;                // the frame they finished, 0: not yet
    uint32_t got;               // stars taken, one bit each
    int16_t air, fast, down, safe, land, word_t; // frames: in the air, boost left, tumble left, can't be hit, since landing, word left
    uint8_t jumped, buffer, word, next, rolling; // next: the first thing that isn't far behind yet. rolling: on ice or in a snow pile
    int32_t key;                // the place: how far (still racing) or when they crossed the line (much bigger). Alone it is m->score
} Rider;
typedef struct {
    int16_t h[NODES];           // in quarter pixels
    Thing thing[THINGS];
    int32_t things, first;      // first: the frame of the first finish
    Rider r[MAXP];
} Sled;

// ---- the hill: a smooth line through (nearly) all heights
static int hill(const Sled *g, int x) {
    int i = clampi(x >> 13, 0, NODES - 3), t = (x & 8191) >> 3, u = 1024 - t;
    return g->h[i + 1] * 64 + ((u * u * (g->h[i] - g->h[i + 1]) + t * t * (g->h[i + 2] - g->h[i + 1])) >> 15);
}
static int slope(const Sled *g, int x) { // 256 is 45 degrees down
    int i = clampi(x >> 13, 0, NODES - 3), t = (x & 8191) >> 3;
    return ((g->h[i + 1] - g->h[i]) * (1024 - t) + (g->h[i + 2] - g->h[i + 1]) * t) >> 9;
}
static int lift(const Sled *g, int from, int x) { // how high a ramp is here
    for (int i = from; i < g->things && g->thing[i].x * ONE <= x; i++)
        if (g->thing[i].kind == RAMP && x < (g->thing[i].x + RAMP_W) * ONE) return (x - g->thing[i].x * ONE) / RAMP_W * RAMP_H;
    return 0;
}

static void put(Sled *g, int x, int kind, int size) { if (g->things < THINGS) g->thing[g->things++] = (Thing){ x, kind, size }; }

static void start(void *state, Match *m) {
    Sled *g = state;
    // the hill: down, sometimes flat, up, down, ... steeper later on
    int n = 0, y = 0, part = 0;
    while (n < NODES) {
        int hard = n * 4 / NODES, len, d;
        if (n < 8) { len = 8; d = 20; part = 2; }
        else if (n > LEN / 32 - 5) { len = NODES; d = 6; }
        else if (part == 0) { len = 4 + rnd(m, 3); d = 46 + rnd(m, 14) + hard * 5; }
        else if (part == 1) { len = 2 + rnd(m, 2); d = -16 - rnd(m, 10) - hard * 4; }
        else { len = 2 + rnd(m, 2); d = 12; }
        for (; len-- && n < NODES; n++) { g->h[n] = y; y += d; }
        part = part == 0 ? (rnd(m, 4) ? 1 : 2) : part == 1 && rnd(m, 3) == 0 ? 2 : 0;
    }
    // what is on it: closer together later on, never the same kind of surprise three times, and room to land after a ramp
    int x = 420, before = -1, count = 0, stars = 0;
    while (x < LEN - 260) {
        int hard = x * 4 / LEN, kind, star = count % 3 == 2, gap = 200 - hard * 16 + rnd(m, 60);
        do { int k = rnd(m, 100); kind = k < 32 ? LOG : k < 52 ? ROCK : k < 66 ? ICE : k < 80 ? DRIFT : RAMP; } while (kind == before);
        if (count == 0) kind = LOG;
        if (count == 1) kind = RAMP;
        if (x > LEN - 420 && kind == RAMP) kind = ICE;
        before = kind;
        count++;
        if (kind == ICE) { int w = 80 + rnd(m, 60); put(g, x, ICE, w); gap += w - 40; }
        else if (kind == DRIFT) put(g, x, DRIFT, 15 + hard * 2);
        else if (kind == RAMP) { put(g, x, RAMP, 0); gap += 150; }
        else put(g, x, kind, 0);
        if (star && stars < 32) { stars++; put(g, kind == RAMP ? x + RAMP_W + 50 : x + 4, STAR, kind == RAMP ? 56 : kind == ICE ? 14 : 34); }
        if (kind == LOG && hard >= 2 && rnd(m, 2)) { put(g, x + 34, LOG, 1); gap += 34; } // two logs: one high jump
        x += gap;
    }
    for (int p = 0; p < MAXP; p++) {
        Rider *r = &g->r[p];
        r->x = START_X * ONE; r->y = hill(g, r->x); r->land = 99;
        r->ang = slope(g, r->x) * 39 / 256;
    }
}

static void say(Rider *r, int word) { r->word = word; r->word_t = 50; }
static void tumble(Rider *r, Match *m, int p) {
    r->down = TUMBLE; r->safe = TUMBLE + 36; r->fast = r->buffer = r->air = r->ang = 0;
    r->v = r->v * 3 / 10;
    say(r, W_OOF); sfx(m, SFX_CRASH, p);
}
static void jump(Rider *r, Match *m, int p) { r->vy = r->vy / 2 - 660; r->air = 1; r->jumped = 1; r->buffer = 0; sfx(m, SFX_JUMP, p); }

static void move(Sled *g, Match *m, int p, int leader) {
    Rider *r = &g->r[p];
    int held = m->held[p], pressed = r->fin ? 0 : m->pressed[p];
    if (r->word_t) r->word_t--;
    if (r->safe) r->safe--;
    if (r->land < 99) r->land++;
    if (r->fast) r->fast--;
    if (r->buffer && (r->air || r->land >= REST)) r->buffer--; // pressed just before or after a landing: jumps as soon as the rest is over
    if (r->down) r->down--;
    else if (pressed & BTN_A) r->buffer = 8;
    // speed
    int s = slope(g, r->x), top = 590 + s * 3 / 4 + (r->fast ? 330 : 0), surface = 0;
    while (r->next < g->things && g->thing[r->next].x * ONE < r->x - 200 * ONE) r->next++;
    for (int i = r->next; i < g->things && g->thing[i].x * ONE < r->x + 30 * ONE && !r->air; i++) {
        const Thing *t = &g->thing[i];
        int dx = (r->x >> 8) - t->x;
        if (t->kind == ICE && dx >= 0 && dx < t->size) surface = ICE;
        if (t->kind == DRIFT && abs(dx) < t->size && !r->down) surface = DRIFT;
    }
    if (surface == ICE) { r->fast = r->fast < 24 ? 24 : r->fast; if (r->rolling != ICE) { say(r, W_FAST); sfx(m, SFX_GLINT, p); } }
    if (surface == DRIFT) { top = 200; r->fast = 0; if (r->rolling != DRIFT) { say(r, W_DEEP); sfx(m, SFX_SNOW_ROLL, p); } }
    r->rolling = surface;
    top += top * (clampi(leader - r->x, 0, 600 * ONE) / (50 * ONE)) / 100;
    if (r->down) top = 220;
    int brake = 8; // after the finish the winner slides furthest, so people don't stop on top of each other
    if (r->fin) { top = 0; for (int q = 0; q < MAXP; q++) if (g->r[q].fin && g->r[q].fin < r->fin) brake += 6; }
    if (r->air && !r->fast) ; // keeps its speed in the air
    else if (r->v < top) r->v = clampi(r->v + (r->fast ? 22 : 11), 0, top);
    else r->v = clampi(r->v - (surface == DRIFT ? 60 : brake), top, 4000);
    int before = r->x;
    r->x += r->v;

    // up and down
    int floor = hill(g, r->x) - lift(g, r->next, r->x);
    s = slope(g, r->x);
    if (!r->air) {
        for (int i = r->next; i < g->things && g->thing[i].x * ONE < r->x && !r->down; i++) {
            int lip = (g->thing[i].x + RAMP_W) * ONE;
            if (g->thing[i].kind == RAMP && before < lip && r->x >= lip) {
                r->vy = s * r->v / 512 - 900; r->air = 1; r->jumped = 1; r->buffer = 0; r->y -= 2 * ONE;
                sfx(m, SFX_CLIMB_ROCKET, p);
            }
        }
        if (!r->air) {
            if (r->y + r->vy + 50 < floor - 40 && r->v > 700 && !r->down) { r->air = 1; r->jumped = 0; } // over the top of a bump
            else { r->y = floor; r->vy = s * r->v / 256; r->ang = s * 39 / 256; }
        }
        if (!r->air && r->buffer && !r->down && r->land >= REST && floor == hill(g, r->x)) jump(r, m, p);
    } else if (!r->jumped && r->air < 8 && r->buffer) jump(r, m, p);
    if (r->air) {
        r->air++;
        r->vy += r->vy < 0 && held & BTN_A && !r->fin ? 28 : 50;
        r->y += r->vy;
        r->ang += clampi(s * 39 / 256 - r->ang, -5, 5);
        if (r->y >= floor) {
            int air = r->air;
            r->y = floor; r->vy = s * r->v / 256; r->air = 0; r->ang = s * 39 / 256;
            if (air > 12) {
                r->land = 0;
                if (s > 56) { r->fast = clampi(r->fast + 30, 0, 150); say(r, W_FAST); sfx(m, SFX_HB_GOOD, p); }
                else if (s < -24) { r->v = r->v * 17 / 20; sfx(m, SFX_BUMP, p); } // a small bump
                else sfx(m, SFX_LAND, p);
            }
        }
    }

    // logs, rocks and stars
    int up = (hill(g, r->x) - r->y) >> 8, star = 0;
    for (int i = 0; i < r->next; i++) star += g->thing[i].kind == STAR;
    for (int i = r->next; i < g->things && g->thing[i].x * ONE < r->x + 30 * ONE && !r->fin; i++) {
        const Thing *t = &g->thing[i];
        int dx = abs((r->x >> 8) - t->x);
        if (t->kind == STAR) {
            if (!(r->got >> star & 1) && dx < 15 && abs(up + 12 - t->size) < 20) {
                r->got |= 1u << star;
                r->fast = clampi(r->fast + 70, 0, 150);
                say(r, W_STAR); sfx(m, SFX_CATCH, p);
            }
            star++;
        } else if (!r->safe && ((t->kind == LOG && dx < 10 && up < 7) || (t->kind == ROCK && dx < 13 && up < 9))) tumble(r, m, p);
    }
    if (r->down) { r->air = 0; r->y = hill(g, r->x) - lift(g, r->next, r->x); }
}

static void step(void *state, Match *m) {
    Sled *g = state;
    int leader = 0, racing = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->r[p].x > leader) leader = g->r[p].x;
    for (int p = 0; p < MAXP; p++) {
        Rider *r = &g->r[p];
        if (!m->here[p]) continue;
        move(g, m, p, leader);
        if (!r->fin && r->x >= LEN * ONE) {
            r->fin = m->tick + 1; r->buffer = 0;
            m->shown[p] = r->fin; // the results: the time, and the gap to 1st (also in teams: a best is your own time)
            r->key = 100000000 - r->fin * 4096 + clampi((r->x - LEN * ONE) * 4095 / (r->v + 1), 0, 4095); // the same frame: who crossed the line first
            sfx(m, SFX_RECORD, p);
            if (!g->first) { g->first = r->fin; sfx(m, SFX_BELLS, EVERYONE); sfx(m, SFX_CHEER, p); }
        }
        racing += !r->fin;
        if (!r->fin) r->key = r->x >> 8;
        if (!m->teams) m->score[p] = r->key;
    }
    if (m->teams) { // teams (0142): a place over the line is points for your team, 1st of N gets N ... last 1; not over the line: 0
        for (int p = 0; p < MAXP; p++) {
            int n = 1;
            for (int q = 0; q < MAXP; q++) n += g->r[q].fin && g->r[q].key > g->r[p].key;
            m->own[p] = g->r[p].fin ? place_points(m, n) : 0;
        }
        team_sum(m);
    }
    int left = g->first ? g->first + WAIT - m->tick : 9999;
    if (racing && left <= 180 && left > 0 && left % 60 == 0) sfx(m, SFX_COUNTDOWN, EVERYONE);
    int last = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->r[p].fin > last) last = g->r[p].fin;
    if (left <= 0 || m->tick >= LAST || (!racing && m->tick > last + 100)) m->over = 1;
}

// ---- the picture
#define SNOW RGB(240, 248, 248)
static int wave(int x, int period, int high) { int t = ((x % period) + period) % period * 2; return (t < period ? t : 2 * period - t) * high / period; }

static void background(int cam, int tick) {
    static const uint16_t sky[] = { RGB(16, 16, 56), RGB(24, 24, 72), RGB(32, 40, 96), RGB(48, 56, 120), RGB(72, 80, 144) };
    for (int i = 0; i < 5; i++) rect(0, i * 22, GW, i == 4 ? 92 : 22, sky[i]);
    for (int i = 0; i < 4; i++) for (int x = i & 1; x < GW; x += 2) rect(x, i * 22 + 21, 1, 1, sky[i + 1]);
    for (int i = 0; i < 34; i++) {
        int x = (i * 83 + 31) % 240, y = 16 + i * 37 % 62;
        rect(x, y, 1, 1, (tick / 24 + i) % 7 ? RGB(168, 184, 232) : RGB(248, 248, 248));
    }
    disc(196, 36, 10, 10, RGB(120, 120, 168)); disc(196, 36, 9, 9, RGB(248, 240, 200)); disc(193, 33, 2, 2, RGB(224, 208, 160)); disc(199, 39, 1, 1, RGB(224, 208, 160));
    for (int x = 0; x < GW; x++) { // far mountains with snow on top, then a row of hills with pine trees
        int w = x + cam / 12, h = 14 + wave(w, 118, 44) + wave(w + 40, 46, 14) + wave(w, 11, 3), top = 122 - h, cap = h - 42 + wave(w, 9, 7);
        rect(x, top, 1, GH - top, (w % 118 + 118) % 118 < 59 ? RGB(64, 72, 128) : RGB(48, 56, 104));
        if (cap > 0) rect(x, top, 1, cap, (w % 118 + 118) % 118 < 59 ? RGB(200, 216, 248) : RGB(136, 152, 208));
        rect(x, top, 1, 1, RGB(32, 32, 80));
        w = x + cam / 4;
        h = 10 + wave(w, 190, 18) + wave(w, 71, 6);
        int tree = w / 13 * 7919 % 5, t = abs(w % 13 - 6);
        if (tree < 4) h += clampi(18 + tree * 3 - t * 4 + (t & 1), 0, 40);
        rect(x, 138 - h, 1, GH, RGB(24, 40, 80));
        if (tree < 4 && t < 2) rect(x, 138 - h, 1, 2, RGB(112, 136, 192));
    }
}

static const char *const sled_art[] = {
    "......................kkkk..",
    ".kkkkkkkkkkkkkkkkkkkkkXXXXk.",
    "kXwXXXXXwXXXXXwXXXXXwXXkkXXk",
    "kxxxxxxxxxxxxxxxxxxxxxk..kxk",
    ".kkkkkkkkkkkkkkkkkkkkk...kxk",
    "...kEk......kEk....kEk..kEk.",
    "..kkkkkkkkkkkkkkkkkkkkkkkEk.",
    ".kEEEEEEEEEEEEEEEEEEEEEEkk..",
    "..kkkkkkkkkkkkkkkkkkkkkkk...",
};
static const char *const rock_art[] = {
    "......kkkkkk........",
    "....kkwwwwwSkk......",
    "...kwwwwSSwwwSkk....",
    "..kwSSEEEESSEEeek...",
    "..kEEEEEEEEEEeeek...",
    ".kEEEEEeEEEEeeeekk..",
    ".kEEEEeeEEEeeeeeeek.",
    "kEEeEEEEEEEeeeeeeeek",
    "kEEEEEEEeeeeeekeeeek",
    "kEEeeEeeeeeekeeeeeek",
    ".kwSSwwSSkSSwwSSwwk.",
    "..wwwwwwwwwwwwwwww..",
};

// The sled and its rider in one piece, turned by angle. x, y is where the sled touches the snow.
static void rider(const Match *m, int p, int pose, int x, int y, int angle) {
    const Sheet *s = &art_people[m->who[p]];
    const uint16_t *px = s->px + pose * s->w * s->h;
    int si = isin(angle), co = icos(angle);
    for (int dy = -27; dy <= 27; dy++) for (int dx = -27; dx <= 27; dx++) {
        int lx = ((dx * co + dy * si + 128) >> 8) + 14, ly = ((dy * co - dx * si + 128) >> 8) - 12, c = -1; // 0, 0 is the middle of the sled's bottom
        if (lx < 0 || lx >= 28 || ly < -36 || ly >= 0) continue;
        char k = ly >= -9 ? sled_art[ly + 9][lx] : '.';
        if (k != '.') c = k == 'X' ? color_of(m, p) : k == 'x' ? shade_of(m, p) : k == 'k' ? RGB(32, 24, 40) : k == 'w' ? RGB(248, 248, 248) : RGB(176, 184, 200);
        else if (ly < -6 && lx >= 4 && lx < 20 && px[(ly + 37) * 16 + lx - 4] != CLEAR) c = px[(ly + 37) * 16 + lx - 4];
        if (c >= 0) rect(x + dx, y - 12 + dy, 1, 1, c);
    }
}

// A small triangle that points left, right, up or down (0 to 3)
static void pointer(int x, int y, int way, int color) {
    for (int edge = 1; edge >= 0; edge--) for (int i = -edge; i < 5 + edge; i++) {
        int half = i + edge, d = way & 1 ? 2 - i : i - 2, c = edge ? RGB(32, 24, 40) : color;
        if (way < 2) rect(x + d, y - half, 1, half * 2 + 1, c); else rect(x - half, y + d, half * 2 + 1, 1, c);
    }
}

static int place(const Sled *g, const Match *m, int p) { int n = 1; for (int q = 0; q < MAXP; q++) n += m->here[q] && g->r[q].key > g->r[p].key; return n; } // your own place in the race, also in teams
// Teams (0142): the teams' points so far, a red and a blue box with the numbers, from x on
static void team_score(const Match *m, int x, int cy) {
    int total[2] = { 0, 0 };
    char t[8];
    for (int p = 0; p < MAXP; p++) total[m->team[p] & 1] = m->score[p]; // team_sum() gave every seat its team's points
    for (int b = 0; b < 2; b++) {
        snprintf(t, sizeof t, "%d", total[b]);
        int w = text_width(t) + 8;
        rect(x - 1, cy - 8, w + 2, 16, RGB(32, 24, 40)); rect(x, cy - 7, w, 14, b ? RGB(56, 112, 232) : RGB(224, 56, 56)); text(x + w / 2, cy, t, WHITE);
        x += w + 2;
        if (!b) { text(x + 4, cy, "-", WHITE); x += 10; }
    }
}

static void draw(const void *state, const Match *m, int me) {
    const Sled *g = state;
    static const char *const words[] = { "", "Fast!", "Oof!", "Deep snow!", "Star! Fast!" };
    int eye = me, lane[MAXP], lanes = 0;
    if (me < 0 || !m->here[me]) { // only watching: look at the leader
        eye = -1;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && (eye < 0 || g->r[p].key > g->r[eye].key)) eye = p;
        if (eye < 0) eye = 0;
    }
    // you are always in front, the others behind you
    lane[lanes++] = eye;
    for (int p = 0; p < MAXP; p++) if (p != eye && m->here[p]) lane[lanes++] = p;
    // up to 4 lanes are LANE deep; with more they get thinner, so 10 still fit, and the whole hill sits a little lower
    int wide = clampi(m->players, 2, MAXP), dl = wide <= 4 ? LANE : clampi(78 / (wide - 1), 8, LANE), back = (wide - 1) * dl, sx = wide > 6 ? 4 : 3; // sx: with many lanes each one further right, so a pack at the start or a log reads as a slanted line, not one pile
    int base = 132 + clampi((back - 3 * LANE) / 2, 0, 10);
    const Rider *my = &g->r[eye];
    int cam = (my->x >> 8) - 58, x8 = my->x;
    int cam_y = ((hill(g, x8 - 40 * ONE) + hill(g, x8) + hill(g, x8 + 80 * ONE) + hill(g, x8 + 170 * ONE)) >> 10) - base;
    if ((my->y >> 8) - cam_y < 56) cam_y = (my->y >> 8) - 56;
    if (my->down > TUMBLE - 12) cam_y += my->down / 2 % 2 * 3 - 1;
    background(cam, m->tick);

    // the ground for every column, from a little left of the screen on (lanes further back are moved right)
    enum { EDGE = 4 * MAXP }; // room for the lanes further back, moved right
    int16_t top[GW + EDGE], up[GW + EDGE];
    uint16_t color[GW + EDGE];
    for (int i = 0; i < GW + EDGE; i++) {
        int x = (cam + i - EDGE) * ONE, s = slope(g, x);
        top[i] = (hill(g, x) >> 8) - cam_y; up[i] = 0;
        color[i] = s > 56 ? SNOW : s > 30 ? RGB(224, 236, 248) : s > 2 ? RGB(208, 224, 248) : s > -24 ? RGB(192, 212, 248) : RGB(160, 188, 240);
    }
    for (int k = 0; k < g->things; k++) {
        const Thing *t = &g->thing[k];
        int w = t->kind == ICE ? t->size : t->kind == RAMP ? RAMP_W : 0;
        for (int j = 0; j < w; j++) {
            int i = t->x + j - cam + EDGE;
            if (i < 0 || i >= GW + EDGE) continue;
            if (t->kind == RAMP) { up[i] = 1 + j * RAMP_H / RAMP_W; color[i] = j > RAMP_W - 4 ? RGB(248, 224, 48) : j / 6 & 1 ? RGB(232, 48, 48) : RGB(248, 248, 248); }
            else color[i] = j < 2 || j >= w - 2 ? RGB(64, 144, 208) : (j + t->x) % 23 < 3 || (j + t->x) % 23 == 5 ? RGB(224, 248, 248) : RGB(120, 208, 240);
        }
    }
    // trees along the back
    for (int i = (cam - 60) / 64; i <= (cam + 300) / 64; i++) {
        int kind = (i * 7919 + 13) % 11, x = i * 64 + kind * 3;
        if (i < 0 || kind > 7 || abs(x - LEN) < 70 || abs(x - START_X - 18) < 40) continue;
        sprite(&art_obstacles, kind == 7 ? 4 : kind & 1, x - cam + wide * sx, (hill(g, x * ONE) >> 8) - cam_y - back - dl - 11, 0);
    }
    // the finish: an arch behind the lanes (with many lanes the back ones cover its feet, so the sign stays below the top line)
    int fx = LEN - cam + wide * sx;
    if (fx > -60 && fx < 300) {
        int y = (hill(g, LEN * ONE) >> 8) - cam_y - clampi(back + dl, 0, 4 * LANE);
        for (int i = -1; i <= 1; i += 2) { rect(fx + i * 32 - 2, y - 44, 5, 52, RGB(32, 24, 40)); for (int j = 0; j < 50; j++) rect(fx + i * 32 - 1, y - 43 + j, 3, 1, j / 5 & 1 ? RGB(232, 48, 48) : RGB(248, 248, 248)); }
        rect(fx - 37, y - 58, 75, 21, RGB(32, 24, 40)); rect(fx - 36, y - 57, 73, 19, RGB(176, 24, 40));
        for (int i = 0; i < 18; i++) { rect(fx - 36 + i * 4, y - 57, 4, 2, i & 1 ? RGB(32, 24, 40) : RGB(248, 248, 248)); rect(fx - 36 + i * 4, y - 40, 4, 2, i & 1 ? RGB(248, 248, 248) : RGB(32, 24, 40)); }
        text(fx, y - 47, "FINISH", WHITE);
        for (int i = 0; i < 7; i++) disc(fx - 33 + i * 11, y - 36, 1, 1, (m->tick / 12 + i) % 3 ? RGB(248, 200, 32) : RGB(96, 224, 96));
    }

    // lane by lane, from the back to the front
    struct { int x, y, way, color; } far[MAXP]; // arrows to people out of the picture, drawn after all lanes
    int fars = 0;
    for (int k = wide - 1; k >= 0; k--) {
        int shift = k * sx - cam, deep = k * dl;
        for (int x = 0; x < GW; x++) {
            int i = x - k * sx + EDGE, y = top[i] - deep;
            rect(x, y - dl - up[i], 1, dl + 2, color[i]);
            if (up[i]) rect(x, y + 2 - up[i], 1, up[i], RGB(80, 40, 16)); // the end of a ramp: wood, not a hole you look through
            if (k == wide - 1) rect(x, y - dl - up[i], 1, 1, up[i] ? RGB(32, 24, 40) : RGB(136, 168, 216));
            else if (!up[i] && (x + cam) % 8 < 4) rect(x, y - dl, 1, 1, RGB(160, 188, 232)); // the line between two lanes
            if (k) continue;
            if (up[i]) rect(x, y - up[i], 1, up[i] + 1, (x + cam) % 5 ? RGB(152, 88, 40) : RGB(80, 40, 16));
            rect(x, y + 1, 1, 4, RGB(184, 208, 248)); // the snow below
            rect(x, y + 5, 1, 12, RGB(136, 168, 224)); rect(x, y + 17 + (x + cam) / 3 % 2, 1, GH, RGB(96, 128, 192));
            rect(x, y, 1, 1, RGB(96, 120, 184));
        }
        if (!k) for (int i = cam / 23; i <= (cam + GW) / 23; i++) { // specks in the snow below
            int x = i * 23 + i * 7 % 11, y = (hill(g, x * ONE) >> 8) - cam_y + 22 + i * 29 % 43;
            rect(x - cam, y, 2 + i % 3, 1, RGB(128, 160, 216));
        }
        for (int j = 0; j < 2; j++) { // start and finish line
            int wx = j ? LEN : START_X + 18, x = wx + shift, y = (hill(g, wx * ONE) >> 8) - cam_y - deep;
            for (int i = 0; i < dl; i++) for (int c = 0; c < 3; c++) rect(x + c * 4 + i / 4, y - i, 4, 1, (i / 4 + c + k) & 1 ? RGB(32, 24, 40) : j ? RGB(248, 248, 248) : RGB(232, 48, 48));
        }
        int star = 0, p = k < lanes ? lane[k] : -1;
        if (p >= 0 && m->here[p] && g->r[p].air) for (int i = -10; i <= 10; i++) { // the shadow of someone in the air: on the snow, under logs and rocks
            int x = (g->r[p].x >> 8) + shift + 1 + i, c = x - k * sx + EDGE;
            if (x >= 0 && x < GW && c >= 0 && c < GW + EDGE && (g->r[p].y >> 8) - cam_y - deep - 4 >= 30) shade(x, top[c] - up[c] - deep - 5, 1, abs(i) < 7 ? 3 : 2, RGB(40, 56, 112), 14);
        }
        for (int i = 0; i < g->things; i++) {
            const Thing *t = &g->thing[i];
            int x = t->x + shift, n = star;
            star += t->kind == STAR;
            if (x < -40 || x > GW + 40) continue;
            int y = (hill(g, t->x * ONE) >> 8) - cam_y - deep;
            if (t->kind == LOG) {
                static const uint16_t bark[13] = { RGB(32, 24, 40), RGB(240, 248, 248), RGB(208, 152, 88), RGB(208, 152, 88), RGB(176, 112, 56), RGB(176, 112, 56), RGB(152, 88, 40), RGB(152, 88, 40),
                                                   RGB(128, 72, 32), RGB(112, 56, 24), RGB(80, 40, 16), RGB(80, 40, 16), RGB(32, 24, 40) };
                for (int d = dl; d >= 0; d--) for (int c = 0; c < 13; c++) rect(x - 6 + c + d / 4, y - d - 7, 1, 1, (c == 5 || c == 8) && (d + c + k * 3) % 6 < 2 ? bark[10] : bark[c]);
                if (k == 0) { disc(x, y - 6, 6, 6, RGB(32, 24, 40)); disc(x, y - 6, 5, 5, RGB(232, 184, 120)); ellipse(x, y - 6, 3, 3, RGB(176, 112, 56)); rect(x, y - 6, 1, 1, RGB(128, 72, 32)); }
            } else if (t->kind == ROCK) art(rock_art, 12, x + 2, y - 9, 0);
            else if (t->kind == DRIFT) {
                int w = t->size;
                for (int j = 0; j < 3; j++) { // three soft bumps
                    int bx = x + 1 + (j == 2 ? 0 : j ? w / 2 : -w / 2), r = j == 2 ? w * 2 / 3 : w / 2;
                    disc(bx, y - 5, r + 1, j == 2 ? 10 : 7, RGB(88, 120, 192)); disc(bx, y - 5, r, j == 2 ? 9 : 6, RGB(160, 188, 240)); disc(bx - 1, y - 7, r - 3, j == 2 ? 6 : 3, RGB(248, 248, 248));
                }
                rect(x - w - 1, y - 2, w * 2 + 4, 3, RGB(160, 188, 240));
            } else if (t->kind == STAR && k == 0 && !(g->r[eye].got >> n & 1)) sprite(&art_ornaments, 21, x, y - t->size - 4 + isin(m->tick * 4) / 100, 0);
        }
        if (p < 0 || !m->here[p]) continue;
        const Rider *r = &g->r[p];
        int x = (r->x >> 8) + shift + 1, y = (r->y >> 8) - cam_y - deep - 4, snow = ((hill(g, r->x) - lift(g, r->next, r->x)) >> 8) - cam_y - deep - 4;
        int side = x < -14 || x > GW + 14, out = side || y < 30 || y > GH + 16;
        if (side) { // at the height of the lane, moved down a step while it would cover another arrow on that side
            int at = clampi(top[x < 0 ? EDGE : GW + EDGE - 1] - deep - 14, 22, 156);
            for (int tries = 0; tries < MAXP; tries++) {
                int hit = 0;
                for (int i = 0; i < fars; i++) hit |= far[i].way == (x > 0) && abs(far[i].y - at) < 12;
                if (!hit) break;
                at = at + 12 > 156 ? 22 : at + 12;
            }
            far[fars].x = x < 0 ? 5 : GW - 6; far[fars].y = at; far[fars].way = x > 0; far[fars++].color = color_of(m, p);
        } else if (out) {
            int at = y < 30 ? 19 : 154;
            for (int i = 0; i < fars; i++) if (far[i].way == (y < 30 ? 2 : 3) && abs(far[i].x - x) < 13) at += y < 30 ? 9 : -9;
            at = clampi(at, 19, 154);
            far[fars].x = x; far[fars].y = at; far[fars].way = y < 30 ? 2 : 3; far[fars++].color = color_of(m, p);
        }
        if (!out) {
            if (r->fast) for (int i = 0; i < 4; i++) { // speed lines
                int l = 10 + (m->tick * 5 + i * 13) % 14;
                rect(x - 18 - l, y - 3 - i * 6, l, i & 1 ? 1 : 2, i == 1 || i == 2 ? color_of(m, p) : RGB(248, 232, 120));
            }
            if (r->down) {
                int t = TUMBLE - r->down;
                rider(m, p, MAN_SIDE_SIT, x, snow - t * r->down / 34, t * 256 / TUMBLE);
                for (int i = 0; i < 5; i++) sprite(&art_puff, clampi(t / 14, 0, 2), x - 14 + i * 8 + (i - 2) * t / 5, snow - 2 - (i * 5 % 4 + 1) * t * r->down / 120, i & 1);
            } else {
                if (!(r->safe / 3 & 1)) rider(m, p, r->fin ? MAN_CHEER : MAN_SIDE_SIT, x, y - (r->fin && r->v < 100 ? m->tick / 8 % 2 * 2 : 0), (r->ang + 2) & ~3);
                if (r->land < 18) for (int i = 0; i < 4; i++) sprite(&art_puff, r->land / 6, x + (i < 2 ? -1 : 1) * (10 + r->land / (1 + i % 2)), snow - 2 - i % 2 * r->land / 3, i > 1);
                if (!r->air && r->v > 300) for (int i = 0; i < (r->rolling == DRIFT || r->fast ? 4 : 2); i++) {
                    int t = (m->tick + i * 5) % 18;
                    sprite(&art_puff, t / 6, x - 14 - t, snow - 1 - t * (i + 1) / 10, i & 1);
                }
            }
        }
        if (p != me || out) continue;
        // below your sled, where nobody else is
        int wx = clampi(x, 64, 176), wy = clampi(snow + 22, 60, 156);
        if (r->air && r->air < 24 && r->vy < -300 && m->tick < 20 * 60 && r->jumped && !(m->held[me] & BTN_A)) text(x, wy, "Hold A: higher!", WHITE); // a hint, only early in the race
        else if (r->word_t) text(wx, wy, words[r->word], r->word == W_OOF || r->word == W_DEEP ? WHITE : YELLOW);
        else pointer(x, snow + 12 + (m->tick / 16 & 1), 2, RGB(248, 224, 48));
    }

    for (int i = 0; i < fars; i++) pointer(far[i].x, far[i].y, far[i].way, far[i].color);

    // top: how far everyone is
    rect(8, 5, 224, 6, RGB(32, 24, 40)); rect(9, 6, 222, 4, RGB(208, 224, 248));
    for (int i = 0; i < 8; i++) rect(226 + i % 2 * 3, 1 + i / 2 * 3, 3, 3, (i + i / 2) & 1 ? RGB(32, 24, 40) : RGB(248, 248, 248));
    for (int k = lanes - 1; k >= 0; k--) {
        int p = lane[k], x = 12 + clampi((g->r[p].x >> 8) - START_X, 0, LEN - START_X) * 212 / (LEN - START_X);
        if (!m->here[p]) continue;
        disc(x, 8, p == me ? 5 : 4, p == me ? 5 : 4, p == me ? RGB(248, 248, 248) : RGB(32, 24, 40)); disc(x, 8, 3, 3, color_of(m, p));
    }
    // bottom: your place
    if (me >= 0 && m->here[me]) {
        char nth[8]; int n = place(g, m, me);
        snprintf(nth, sizeof nth, "%d%s", n, n == 1 ? "st" : n == 2 ? "nd" : n == 3 ? "rd" : "th");
        if (my->fin) { char t[30]; int c = my->fin * 100 / 60, w; snprintf(t, sizeof t, "%s!  %d.%02d s", nth, c / 100, c % 100); w = text_width(t) / 2; text(clampi(fx + 42 + w, 120, GW - 2 - w), 30, t, YELLOW); } // never over the FINISH sign
        else if (m->tick > 60) text(222, 172, nth, n == 1 ? YELLOW : WHITE);
    }
    int left = g->first ? (g->first + WAIT - m->tick + 59) / 60 : 99;
    if (left <= WAIT / 60 && left > 0 && !m->over) { char t[20]; snprintf(t, sizeof t, "Ends in %d", left); text(150, 172, t, WHITE); }
    if (m->teams && g->first) team_score(m, 6, 171); // from the first finish on: the points over the line so far
}

// ---- the game picker and the how-to
static void icon(int x, int y, int tick) { // a big red sled jumps over a log on a steep hill, up to a star
    int k = tick % 80, up = k > 18 && k < 58 ? (k - 18) * (58 - k) / 64 : 0, log = 62 - k;
    rect(x, y, 48, 32, RGB(40, 56, 128));
    rect(x + 42, y + 4, 2, 2, 0xFFFF); rect(x + 35, y + 9, 1, 1, 0xFFFF); rect(x + 6, y + 3, 1, 1, 0xFFFF);
    for (int i = 0; i < 48; i++) { int g = y + 21 + i / 6; rect(x + i, g, 1, y + 32 - g, 0xFFFF); if ((i + k) % 16 < 6) rect(x + i, g + 2, 1, 1, RGB(160, 188, 240)); }
    for (int i = -4; i <= 4; i++) if (log + i >= 0 && log + i < 48) { // the log's round end
        int h = abs(i) == 4 ? 2 : abs(i) == 3 ? 3 : 4, cy = y + 18 + clampi(log, 0, 47) / 6;
        rect(x + log + i, cy - h, 1, h * 2 + 1, RGB(32, 24, 40));
        if (abs(i) < 4) rect(x + log + i, cy - h + 1, 1, h * 2 - 1, abs(i) < 2 ? RGB(176, 112, 56) : RGB(232, 184, 120));
    }
    if (k < 40) { int t = k / 6 & 1, c = RGB(248, 208, 48); rect(x + 30, y + 4 - t, 1, 7 + t * 2, c); rect(x + 27 - t, y + 7, 7 + t * 2, 1, c); rect(x + 29, y + 6, 3, 3, c); } // a star to grab, gone once the sled is up
    int sx = x + 3, sy = y + 16 - up;
    sprite(&art_mini[CHARLY], MINI_SIDE, sx + 12, sy - 3, 0);
    rect(sx + 5, sy + 1, 16, 4, RGB(32, 24, 40)); // the board hides the legs
    for (int j = 0; j < 9; j++) for (int i = 0; i < 28; i++) {
        char c = sled_art[j][i];
        if (c != '.') rect(sx + i, sy + j, 1, 1, c == 'X' || c == 'w' ? RGB(240, 56, 56) : c == 'x' ? RGB(176, 24, 40) : c == 'k' ? RGB(32, 24, 40) : RGB(200, 208, 224));
    }
}
static int demo(const void *state, const Match *m, int p, int line) {
    const Sled *g = state;
    const Rider *r = &g->r[p];
    int near = 999, held = m->held[p] & BTN_A, jump;
    for (int i = r->next; i < g->things; i++) {
        int kind = g->thing[i].kind, d = g->thing[i].x - (kind == DRIFT ? g->thing[i].size : 0) - (r->x >> 8);
        if (kind != ICE && kind != RAMP && kind != STAR && d > 0 && d < near) near = d;
    }
    jump = near < 16 + r->v / 40 + p * 2; // over the next log, rock or snow pile
    if (line == 1 && near > 130 && r->land > 20 + p * 6) jump = 1; // big hops in the free stretches, to show off holding A
    if (!r->air) return jump && !r->down && !held ? BTN_A : 0;
    return line != 0 && r->vy < 0 ? held : 0; // line 0: short taps. Otherwise: hold it on the way up
}

// A CPU jumps a bit early or late, holds A for a random time, and forgets quite a few logs (about a third), so a first-time player beats it about half the time.
// Its form (0144, cpu_form -2 to 2, in place of its own skill luck): each step forgets 4 in 100 fewer or more logs (31.5 in 100 at 0, as the average was)
// Now and then it hops in a free stretch for nothing. Well ahead of the others it takes it easy.
// "Luck" comes from the hill (new every race, and the same all race long: step() never calls rnd()), the seat and what is next on it
static int luck(uint32_t seed, int a, int b, int n) { uint32_t h = (seed ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
static int cpu(const void *state, const Match *m, int p) {
    const Sled *g = state;
    const Rider *r = &g->r[p];
    uint32_t race = (uint32_t)g->h[NODES - 1] * 31 + g->thing[2].x * 7919u + g->thing[9].x * 104729u + p * 1299709u;
    int next = r->next, near = 999, x = r->x >> 8, jump = 0, others = 0, rest = 0, held = m->held[p] & BTN_A;
    if (r->fin) return 0;
    for (; next < g->things; next++) { // the next log, rock or snow pile
        int kind = g->thing[next].kind;
        if (kind != ICE && kind != RAMP && kind != STAR && g->thing[next].x - (kind == DRIFT ? g->thing[next].size : 0) > x) { near = g->thing[next].x - (kind == DRIFT ? g->thing[next].size : 0) - x; break; }
    }
    for (int q = 0; q < MAXP; q++) if (q != p && m->here[q]) { others++; rest += (g->r[q].x >> 8) - x; }
    int easy = rest < -40 * others, miss = luck(race, next, 2, 100) * 2 < 2 * MISS - 9 - cpu_form(m, p) * 8 + easy * 30, lead = 16 + r->v / 40 + luck(race, next, 3, 31) - 14; // sometimes asleep, sometimes too early or late
    if (near < lead && (!miss || near < 4)) jump = 1;
    if (luck(race, next, 4, 100) < 8 && near > 175 + luck(race, next, 5, 50) && r->land > 16 + luck(race, next, 6, 30) && m->tick > 60) jump = 1; // a hop for nothing
    if (!r->air) return !r->down && (held ? r->buffer > 0 : jump && r->land >= 6) ? BTN_A : 0;
    return r->air < 4 + luck(race, next, 9, 14) ? held : 0; // hold it a while to go higher, then let go
}

// The results page's fun line (0140): who took the most stars (counted from the stars' bits, nothing new in the state)
static int fun(const void *state, const Match *m, char *t, int size) {
    const Sled *g = state;
    int best = -1, most = 0, tie = 0;
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int n = __builtin_popcount(g->r[p].got);
        if (n > most) { most = n; best = p; tie = 0; } else if (n == most) tie = 1;
    }
    if (best < 0 || most < 2 || tie) return 0;
    snprintf(t, size, "Most stars: %s, %d", names[m->who[best]], most);
    return 1;
}

const GameDef game_sled = { "Sled Race", "First one down the hill wins!", { "A: Jump over logs and rocks", "Hold A: Jump higher", "Stars and ice: go faster!" },
                            MAXP, 0, SONG_SLED, GAME(Sled), start, step, draw, TEAMS_CAN, icon, demo, cpu, .shows = SHOWS_TIME, .unused = BTN_B,
                            .best = BEST_SHOWN, .fun = fun, .own = "points", .add_up = 1, .team_goal = "Places become team points!" };
