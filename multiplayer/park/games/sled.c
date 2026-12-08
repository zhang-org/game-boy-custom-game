// Sled Race: everyone slides down the same long hill, side by side. First over the finish line wins.
// A jumps (hold it: higher). A again in the air does a flip: landing it is a boost, landing it not even
// 60% done is a flop: a bit slower, never a tumble. A press too close to landing is not a flip at all (it is the next jump).
// Tapping A again while the flip still turns: no boost, so hammering A doesn't beat good timing. A flip also keeps you up like holding A.
// After a landing the next jump waits REST frames, so a masher hops less and meets logs and rocks like everyone else (masher vs 3 skilled bots: 51% of wins before, 19% after).
// B throws a snowball at the next person in front of you: splat, they slow down. Being in the air when it lands dodges it. Every 7 seconds you have a new one, in last place every 4.
// Landing on a downhill part (white snow) is fast. Stars and ice: fast. Logs and rocks: tumble. Snow piles: slow. Ramps: a big jump.
// Whoever is behind gets up to 12% more speed. It ends 12 seconds after the first finish.
#include "../park.h"

enum { LEN = 9600, NODES = LEN / 32 + 24, THINGS = 80, START_X = 64, // pixels; the hill has a height every 32 pixels
       LAST = 100 * 60, WAIT = 12 * 60, TUMBLE = 42, RAMP_W = 38, RAMP_H = 14, LANE = 13,
       REST = 10, FLY = 60, MAKE = 7 * 60, MAKE_LAST = 4 * 60, CALM = 180 }; // frames: a snowball flies, a new one is ready, no new one is thrown at you after a splat
enum { LOG, ROCK, ICE, DRIFT, RAMP, STAR };
enum { W_NONE, W_FAST, W_FLIP, W_DOUBLE, W_OOF, W_DEEP, W_SPLAT, W_HIT, W_DODGE, W_FIRST, W_FLOP, W_WILD };
typedef struct { int16_t x; uint8_t kind, size; } Thing; // size: width of ice, half the width of a snow pile, height of a star; 1: the second log of a pair
typedef struct {
    int32_t x, y, v, vy;        // y grows down; y is where the sled touches the snow
    int32_t ang;                // 256 is a full turn
    int32_t fin;                // the frame they finished, 0: not yet
    uint32_t got;               // stars taken, one bit each
    int16_t air, fast, down, safe, land, word_t; // frames: in the air, boost left, tumble left, can't be hit, since landing, word left
    int16_t make, ball, calm;   // frames: until you can throw, until a snowball lands on you (0: none), nobody can throw at you
    int16_t flip;               // how much of the turn is left
    uint8_t jumped, buffer, flips, from, to, wild, word, next, rolling; // from: who threw it. to: who you threw at. wild: hammered A during a flip. next: the first thing that isn't far behind yet. rolling: on ice or in a snow pile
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
        r->x = START_X * ONE; r->y = hill(g, r->x); r->make = 240; r->land = 99;
        r->ang = slope(g, r->x) * 39 / 256;
    }
}

static void say(Rider *r, int word) { r->word = word; r->word_t = 50; }
static void tumble(Rider *r, Match *m, int p) {
    r->down = TUMBLE; r->safe = TUMBLE + 36; r->fast = r->buffer = r->air = r->ang = r->flip = r->flips = r->wild = 0;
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
    if (r->calm) r->calm--;
    if (r->make && !--r->make && !r->fin) sfx(m, SFX_CONFIRM, p);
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
        r->vy += r->vy < 0 && (held & BTN_A || r->flip) && !r->fin ? 28 : 50;
        r->y += r->vy;
        r->ang += clampi(s * 39 / 256 - r->ang, -5, 5);
        int fall = r->vy - s * r->v / 256, soon = floor - r->y < fall * 18 + 8100; // lands within 18 frames: too late to finish a flip, so A is for the next jump instead (no flop by a late press)
        if (r->flip > 80 && pressed & BTN_A) r->wild = 1;
        if (r->flip) { r->flip = clampi(r->flip - 9, 0, 256); if (!r->flip) r->flips++; }
        else if (r->buffer && !soon && r->air > 3) { r->flip = 256; r->buffer = 0; sfx(m, SFX_WHOOSH, p); }
        if (r->y >= floor) {
            int flips = r->flips + (r->flip > 0), air = r->air, flop = r->flip > 100, wild = r->wild;
            r->y = floor; r->vy = s * r->v / 256; r->air = r->flip = r->flips = r->wild = 0; if (air > 12) r->land = 0;
            if (flop) { r->v = r->v * 7 / 10; r->fast = r->land = 0; r->ang = s * 39 / 256; say(r, W_FLOP); sfx(m, SFX_BUMP, p); }
            else {
                r->ang = s * 39 / 256;
                if (air > 12) {
                    r->land = 0;
                    if (flips && wild) { say(r, W_WILD); sfx(m, SFX_LAND, p); }
                    else if (flips) { r->fast = clampi(r->fast + flips * 45, 0, 150); say(r, flips > 1 ? W_DOUBLE : W_FLIP); sfx(m, SFX_PERFECT, p); }
                    if (s > 56) { r->fast = clampi(r->fast + 30, 0, 150); if (!flips) { say(r, W_FAST); sfx(m, SFX_HB_GOOD, p); } }
                    else if (s < -24 && !flips) { r->v = r->v * 17 / 20; sfx(m, SFX_BUMP, p); } // a small bump
                    else if (!flips) sfx(m, SFX_LAND, p);
                }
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
                say(r, W_FAST); sfx(m, SFX_CATCH, p);
            }
            star++;
        } else if (!r->safe && ((t->kind == LOG && dx < 10 && up < 7) || (t->kind == ROCK && dx < 13 && up < 9))) tumble(r, m, p);
    }
    if (r->down) { r->air = 0; r->y = hill(g, r->x) - lift(g, r->next, r->x); }
}

// B: at the nearest person in front who has no snowball coming yet
static void throw_ball(Sled *g, Match *m, int p) {
    Rider *r = &g->r[p];
    int to = -1, front = 0, seat = rnd(m, MAXP); // two people at the same spot: either one
    for (int i = 0; i < MAXP; i++) {
        int q = (seat + i) % MAXP;
        const Rider *o = &g->r[q];
        if (!m->here[q] || o->x < r->x + ONE) continue;
        front = 1;
        if (!o->fin && !o->ball && !o->calm && (to < 0 || o->x < g->r[to].x)) to = q;
    }
    if (!front) say(r, W_FIRST);
    if (to < 0) { sfx(m, SFX_EMPTY, p); return; }
    g->r[to].ball = FLY; g->r[to].from = p; r->to = to;
    r->make = MAKE_LAST;
    for (int q = 0; q < MAXP; q++) if (m->here[q] && g->r[q].x < r->x) r->make = MAKE;
    sfx(m, SFX_CAST, p); sfx(m, SFX_CAST, to);
}
static void fly(Sled *g, Match *m, int p) {
    Rider *r = &g->r[p], *o = &g->r[r->from];
    if (!r->ball || --r->ball || r->fin) return;
    if (r->air) { r->calm = CALM / 2; say(r, W_DODGE); sfx(m, SFX_POINT, p); sfx(m, SFX_MISS, r->from); return; }
    r->calm = CALM;
    if (!r->down) { r->v /= 2; r->fast = 0; say(r, W_SPLAT); }
    sfx(m, SFX_SNOWED, p);
    say(o, W_HIT); sfx(m, SFX_POINT, r->from);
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
            m->score[p] = 100000000 - r->fin * 4096 + clampi((r->x - LEN * ONE) * 4095 / (r->v + 1), 0, 4095); // the same frame: who crossed the line first
            sfx(m, SFX_RECORD, p);
            if (!g->first) { g->first = r->fin; sfx(m, SFX_BELLS, EVERYONE); sfx(m, SFX_CHEER, p); }
        }
        racing += !r->fin;
        if (!r->fin) m->score[p] = r->x >> 8;
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) fly(g, m, p);
    int off = rnd(m, MAXP); // who throws first in the same frame is random, so seats don't decide
    for (int i = 0; i < MAXP; i++) { int p = (off + i) % MAXP; if (m->here[p] && m->pressed[p] & BTN_B && !g->r[p].make && !g->r[p].fin && !g->r[p].down) throw_ball(g, m, p); }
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
        if (k != '.') c = k == 'X' ? seat_color[p] : k == 'x' ? seat_shade[p] : k == 'k' ? RGB(32, 24, 40) : k == 'w' ? RGB(248, 248, 248) : RGB(176, 184, 200);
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

static int place(const Match *m, int p) { int n = 1; for (int q = 0; q < MAXP; q++) n += m->here[q] && m->score[q] > m->score[p]; return n; }

static void draw(const void *state, const Match *m, int me) {
    const Sled *g = state;
    static const char *const words[] = { "", "Fast!", "Flip!", "Double flip!", "Oof!", "Deep snow!", "", "", "Dodged!", "You're in front!", "Flop!", "Too wild! Tap A once" };
    static const char *const places[] = { "", "1st", "2nd", "3rd", "4th" };
    int eye = me, lane[4], lanes = 0;
    if (me < 0 || !m->here[me]) { // only watching: look at the leader
        eye = -1;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && (eye < 0 || m->score[p] > m->score[eye])) eye = p;
        if (eye < 0) eye = 0;
    }
    // you are always in front, the others behind you
    lane[lanes++] = eye;
    for (int p = 0; p < MAXP && lanes < 4; p++) if (p != eye && m->here[p]) lane[lanes++] = p;
    int wide = clampi(m->players, 2, 4);
    const Rider *my = &g->r[eye];
    int cam = (my->x >> 8) - 58, x8 = my->x;
    int cam_y = ((hill(g, x8 - 40 * ONE) + hill(g, x8) + hill(g, x8 + 80 * ONE) + hill(g, x8 + 170 * ONE)) >> 10) - 132;
    if ((my->y >> 8) - cam_y < 56) cam_y = (my->y >> 8) - 56;
    if (my->down > TUMBLE - 12) cam_y += my->down / 2 % 2 * 3 - 1;
    background(cam, m->tick);

    // the ground for every column, from a little left of the screen on (lanes further back are moved right)
    enum { EDGE = 12 };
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
        int sx = x - cam + wide * 3;
        sprite(&art_obstacles, kind == 7 ? 4 : kind & 1, sx, (hill(g, x * ONE) >> 8) - cam_y - wide * LANE - 11, 0);
    }
    // the finish: an arch behind the lanes
    int fx = LEN - cam + wide * 3;
    if (fx > -60 && fx < 300) {
        int y = (hill(g, LEN * ONE) >> 8) - cam_y - wide * LANE;
        for (int i = -1; i <= 1; i += 2) { rect(fx + i * 32 - 2, y - 44, 5, 52, RGB(32, 24, 40)); for (int j = 0; j < 50; j++) rect(fx + i * 32 - 1, y - 43 + j, 3, 1, j / 5 & 1 ? RGB(232, 48, 48) : RGB(248, 248, 248)); }
        rect(fx - 37, y - 58, 75, 21, RGB(32, 24, 40)); rect(fx - 36, y - 57, 73, 19, RGB(176, 24, 40));
        for (int i = 0; i < 18; i++) { rect(fx - 36 + i * 4, y - 57, 4, 2, i & 1 ? RGB(32, 24, 40) : RGB(248, 248, 248)); rect(fx - 36 + i * 4, y - 40, 4, 2, i & 1 ? RGB(248, 248, 248) : RGB(32, 24, 40)); }
        text(fx, y - 47, "FINISH", WHITE);
        for (int i = 0; i < 7; i++) disc(fx - 33 + i * 11, y - 36, 1, 1, (m->tick / 12 + i) % 3 ? RGB(248, 200, 32) : RGB(96, 224, 96));
    }

    // lane by lane, from the back to the front
    struct { int x, y, way, color; } far[4]; // arrows to people out of the picture, drawn after all lanes
    int fars = 0;
    for (int k = wide - 1; k >= 0; k--) {
        int shift = k * 3 - cam, deep = k * LANE;
        for (int x = 0; x < GW; x++) {
            int i = x - k * 3 + EDGE, y = top[i] - deep;
            rect(x, y - LANE - up[i], 1, LANE + 2, color[i]);
            if (up[i]) rect(x, y + 2 - up[i], 1, up[i], RGB(80, 40, 16)); // the end of a ramp: wood, not a hole you look through
            if (k == wide - 1) rect(x, y - LANE - up[i], 1, 1, up[i] ? RGB(32, 24, 40) : RGB(136, 168, 216));
            else if (!up[i] && (x + cam) % 8 < 4) rect(x, y - LANE, 1, 1, RGB(160, 188, 232)); // the line between two lanes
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
            for (int i = 0; i < LANE; i++) for (int c = 0; c < 3; c++) rect(x + c * 4 + i / 4, y - i, 4, 1, (i / 4 + c + k) & 1 ? RGB(32, 24, 40) : j ? RGB(248, 248, 248) : RGB(232, 48, 48));
        }
        int star = 0, p = k < lanes ? lane[k] : -1;
        if (p >= 0 && m->here[p] && g->r[p].air) for (int i = -10; i <= 10; i++) { // the shadow of someone in the air: on the snow, under logs and rocks
            int x = (g->r[p].x >> 8) + shift + 1 + i, c = x - k * 3 + EDGE;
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
                for (int d = LANE; d >= 0; d--) for (int c = 0; c < 13; c++) rect(x - 6 + c + d / 4, y - d - 7, 1, 1, (c == 5 || c == 8) && (d + c + k * 3) % 6 < 2 ? bark[10] : bark[c]);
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
        if (side) { // every lane keeps its own height, so the arrows never cover each other
            far[fars].x = x < 0 ? 5 : GW - 6; far[fars].y = clampi(top[x < 0 ? EDGE : GW + EDGE - 1] - deep - 14, 24 + (3 - k) * 14, 150 - k * 14); far[fars].way = x > 0; far[fars++].color = seat_color[p];
        } else if (out) {
            int at = y < 30 ? 19 : 154;
            for (int i = 0; i < fars; i++) if (far[i].way == (y < 30 ? 2 : 3) && abs(far[i].x - x) < 13) at += y < 30 ? 9 : -9;
            far[fars].x = x; far[fars].y = at; far[fars].way = y < 30 ? 2 : 3; far[fars++].color = seat_color[p];
        }
        if (!out) {
            if (r->fast) for (int i = 0; i < 4; i++) { // speed lines
                int l = 10 + (m->tick * 5 + i * 13) % 14;
                rect(x - 18 - l, y - 3 - i * 6, l, i & 1 ? 1 : 2, i == 1 || i == 2 ? seat_color[p] : RGB(248, 232, 120));
            }
            if (r->down) {
                int t = TUMBLE - r->down;
                rider(m, p, MAN_SIDE_SIT, x, snow - t * r->down / 34, t * 256 / TUMBLE);
                for (int i = 0; i < 5; i++) sprite(&art_puff, clampi(t / 14, 0, 2), x - 14 + i * 8 + (i - 2) * t / 5, snow - 2 - (i * 5 % 4 + 1) * t * r->down / 120, i & 1);
            } else {
                if (!(r->safe / 3 & 1)) rider(m, p, r->fin ? MAN_CHEER : MAN_SIDE_SIT, x, y - (r->fin && r->v < 100 ? m->tick / 8 % 2 * 2 : 0), (r->ang - 256 * (r->flip > 0) + r->flip + 2) & ~3);
                if (r->land < 18) for (int i = 0; i < 4; i++) sprite(&art_puff, r->land / 6, x + (i < 2 ? -1 : 1) * (10 + r->land / (1 + i % 2)), snow - 2 - i % 2 * r->land / 3, i > 1);
                if (!r->air && r->v > 300) for (int i = 0; i < (r->rolling == DRIFT || r->fast ? 4 : 2); i++) {
                    int t = (m->tick + i * 5) % 18;
                    sprite(&art_puff, t / 6, x - 14 - t, snow - 1 - t * (i + 1) / 10, i & 1);
                }
            }
            if (r->calm > CALM - 30) for (int i = 0; i < 3; i++) sprite(&art_splat, clampi((CALM - r->calm) / 10, 0, 2), x - 8 + i * 8, y - 14 - i % 2 * 12, i & 1);
        }
        for (int j = 0; j < lanes; j++) { // snowballs on their way, from where they were thrown: in front of the lane they fly over now
            const Rider *to = &g->r[lane[j]], *o = &g->r[to->from];
            if (!to->ball || !m->here[lane[j]] || !m->here[to->from]) continue;
            int back = 0, tx = (to->x >> 8) - cam + j * 3 + 1, ty = (to->y >> 8) - cam_y - j * LANE - 4;
            for (int i = 0; i < lanes; i++) if (lane[i] == to->from) back = i;
            if ((j * FLY + (back - j) * to->ball) / FLY != k || tx < -14 || tx > GW + 14 || ty < 30 || ty > GH + 16) continue;
            int off = clampi((o->x - to->x) >> 8, -110, -20) * to->ball / FLY, bx = tx + off; // it follows the hill, so it never dips into the snow
            int by = ((hill(g, to->x + off * ONE) - lift(g, to->next, to->x) / FLY * (FLY - to->ball)) >> 8) - cam_y - j * LANE - 16 - (back - j) * LANE * to->ball / FLY - to->ball * (FLY - to->ball) / 22;
            disc(bx, by, 6, 6, RGB(32, 24, 40)); disc(bx, by, 5, 5, RGB(184, 208, 248)); disc(bx - 1, by - 1, 3, 3, RGB(248, 248, 248));
        }
        if (p != me || out) continue;
        // below your sled, where nobody else is
        int wx = clampi(x, 64, 176), wy = clampi(snow + 22, 60, 154);
        char t[40];
        snprintf(t, sizeof t, r->word == W_SPLAT ? "Splat! By %s" : r->word == W_HIT ? "You hit %s!" : "%s", r->word == W_SPLAT ? names[m->who[r->from]] : r->word == W_HIT ? names[m->who[r->to]] : words[r->word]);
        if (r->ball && !r->fin && !r->down && r->ball < 36 && !r->air) text(x, wy, "Jump!", r->ball / 4 & 1 ? RED : YELLOW);
        else if (r->air && r->air < 24 && r->vy < -300 && m->tick < 20 * 60 && !r->flip && !r->flips && r->jumped) text(x, wy, "A: Flip!", WHITE); // a hint, only early in the race
        else if (r->word_t) text(wx, wy, t, r->word == W_OOF || r->word == W_SPLAT || r->word == W_FLOP || r->word == W_WILD || r->word == W_DEEP ? WHITE : YELLOW);
        else pointer(x, snow + 12 + (m->tick / 16 & 1), 2, RGB(248, 224, 48));
    }

    for (int i = 0; i < fars; i++) pointer(far[i].x, far[i].y, far[i].way, far[i].color);

    // top: how far everyone is
    rect(8, 5, 224, 6, RGB(32, 24, 40)); rect(9, 6, 222, 4, RGB(208, 224, 248));
    for (int i = 0; i < 8; i++) rect(226 + i % 2 * 3, 1 + i / 2 * 3, 3, 3, (i + i / 2) & 1 ? RGB(32, 24, 40) : RGB(248, 248, 248));
    for (int k = lanes - 1; k >= 0; k--) {
        int p = lane[k], x = 12 + clampi((g->r[p].x >> 8) - START_X, 0, LEN - START_X) * 212 / (LEN - START_X);
        if (!m->here[p]) continue;
        disc(x, 8, p == me ? 5 : 4, p == me ? 5 : 4, p == me ? RGB(248, 248, 248) : RGB(32, 24, 40)); disc(x, 8, 3, 3, seat_color[p]);
    }
    // bottom: your place and your snowball, which grows until you can throw it
    if (me >= 0 && m->here[me]) {
        int size = 6 - my->make * 5 / MAKE, ready = !my->make && !my->fin;
        disc(14, 170, 8, 8, RGB(32, 24, 40)); disc(14, 170, 7, 7, RGB(56, 72, 136));
        disc(14, 170, size, size, ready ? RGB(248, 248, 248) : RGB(152, 176, 224));
        if (ready && place(m, me) > 1) text_at(27, 172, "B: Throw", m->tick / 16 & 1 ? YELLOW : WHITE);
        if (my->fin) { char t[30]; int c = (100000000 - m->score[me]) / 4096 * 100 / 60, w; snprintf(t, sizeof t, "%s!  %d.%02d s", places[clampi(place(m, me), 1, 4)], c / 100, c % 100); w = text_width(t) / 2; text(clampi(fx + 42 + w, 120, GW - 2 - w), 30, t, YELLOW); } // never over the FINISH sign
        else if (m->tick > 60) text(222, 172, places[clampi(place(m, me), 1, 4)], place(m, me) == 1 ? YELLOW : WHITE);
    }
    int left = g->first ? (g->first + WAIT - m->tick + 59) / 60 : 99;
    if (left <= WAIT / 60 && left > 0 && !m->over) { char t[20]; snprintf(t, sizeof t, "Ends in %d", left); text(150, 172, t, WHITE); }
}

// ---- the game picker and the how-to
static void icon(int x, int y, int tick) { // a big red sled jumps over a log on a steep hill
    int k = tick % 80, up = k > 18 && k < 58 ? (k - 18) * (58 - k) / 64 : 0, log = 62 - k;
    rect(x, y, 48, 32, RGB(40, 56, 128));
    rect(x + 42, y + 4, 2, 2, 0xFFFF); rect(x + 35, y + 9, 1, 1, 0xFFFF); rect(x + 6, y + 3, 1, 1, 0xFFFF);
    for (int i = 0; i < 48; i++) { int g = y + 21 + i / 6; rect(x + i, g, 1, y + 32 - g, 0xFFFF); if ((i + k) % 16 < 6) rect(x + i, g + 2, 1, 1, RGB(160, 188, 240)); }
    for (int i = -4; i <= 4; i++) if (log + i >= 0 && log + i < 48) { // the log's round end
        int h = abs(i) == 4 ? 2 : abs(i) == 3 ? 3 : 4, cy = y + 18 + clampi(log, 0, 47) / 6;
        rect(x + log + i, cy - h, 1, h * 2 + 1, RGB(32, 24, 40));
        if (abs(i) < 4) rect(x + log + i, cy - h + 1, 1, h * 2 - 1, abs(i) < 2 ? RGB(176, 112, 56) : RGB(232, 184, 120));
    }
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
    int b = 0, jump = line < 0 && r->ball && r->ball < 14, near = 999, lead = (r->x - g->r[0].x) >> 8; // jump: out of the way of a snowball
    for (int i = r->next; i < g->things; i++) {
        int d = g->thing[i].x - (r->x >> 8);
        if (g->thing[i].kind != ICE && g->thing[i].kind != RAMP && g->thing[i].kind != STAR && d > 0 && d < near) near = d;
    }
    if (near < 16 + r->v / 40) jump = 1;
    // the others stay a little ahead of seat 0, so it has someone to throw at: at first seat 0 hops (slow), they just slide. On line 2 they stay on the snow: splat
    int flip = p ? m->tick > 150 && line != 2 && lead < 45 + p * 30 : line == 1 || (line < 0 && m->tick % 540 > 360);
    if (flip ? near > 230 && r->land > 12 + p * 5 : near > 110 && !p && line < 1 && m->tick % 540 < 180 && r->land > 30) jump = 1;
    if (!r->air) { if (jump && !(m->held[p] & BTN_A)) b = BTN_A; }
    else if (r->flip || r->vy < -250) b = m->held[p] & BTN_A; // hold it
    else if (flip && !r->flips && !(m->held[p] & BTN_A)) b = BTN_A;
    if (!r->make && !r->down && m->tick % 24 < 6 && (p ? line < 0 : line < 0 || line == 2)) b |= BTN_B;
    return b;
}

// A CPU jumps a bit early or late, and forgets some logs. In some of the free stretches it hops and flips. Well ahead of the others it takes it easy.
// It sees about half of the snowballs coming.
// "Luck" comes from the hill (new every race; m->seed changes every frame) and from what is next on it
static int luck(uint32_t seed, int a, int b, int n) { uint32_t h = (seed ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
static int cpu(const void *state, const Match *m, int p) {
    const Sled *g = state;
    const Rider *r = &g->r[p];
    uint32_t race = (uint32_t)g->h[NODES - 1] * 31 + g->thing[2].x * 7919u + g->thing[9].x * 104729u + p * 1299709u;
    int b = 0, next = r->next, near = 999, x = r->x >> 8, jump = 0, ahead = 0, others = 0, rest = 0, held = m->held[p] & BTN_A;
    if (r->fin) return 0;
    for (; next < g->things; next++) { // the next log, rock or snow pile
        int kind = g->thing[next].kind;
        if (kind != ICE && kind != RAMP && kind != STAR && g->thing[next].x - (kind == DRIFT ? g->thing[next].size : 0) > x) { near = g->thing[next].x - (kind == DRIFT ? g->thing[next].size : 0) - x; break; }
    }
    for (int q = 0; q < MAXP; q++) if (q != p && m->here[q]) { others++; rest += (g->r[q].x >> 8) - x; }
    int easy = rest < -50 * others, skill = luck(race, 1, 1, 5), miss = luck(race, next, 2, 100) < 29 - skill * 3 + easy * 12, lead = 16 + r->v / 40 + luck(race, next, 3, 27) - 12; // sometimes asleep, sometimes too early or late
    if (near < lead && (!miss || near < 6)) jump = 1;
    int keen = luck(race, next, 4, 100) < 4 + skill * 9 && !easy; // hops and flips before this one
    if (keen && near > 175 + luck(race, next, 5, 50) && r->land > 16 + luck(race, next, 6, 30) && m->tick > 60) jump = 1;
    if (r->ball && r->ball < 9 + luck(race, r->from + m->tick / 600, 7, 12) && luck(race, r->from + m->tick / 600, 8, 10) < 4) jump = 1;
    if (!r->air) b = !r->down && (held ? r->buffer > 0 : jump && r->land >= 6) ? BTN_A : 0;
    else { // hold it to go higher, let go, and one tap for the flip
        int up = 11 + luck(race, next, 9, 7), tap = up + 5 + luck(race, next, 10, 5);
        b = r->air < up ? held : (keen || luck(race, next, 11, 100) < 14 + skill * 7) && r->air >= tap && r->air < tap + 7 && !r->flips && (held || !r->flip) ? BTN_A : 0;
    }
    for (int q = 0; q < MAXP; q++) if (q != p && m->here[q] && !g->r[q].fin && !g->r[q].ball && !g->r[q].calm && g->r[q].x > r->x + 8 * ONE) ahead = 1;
    if (ahead && !r->make && !r->down && m->tick % 48 < 7 && luck(race, m->tick / 48, 12, 3) == 0) b |= BTN_B;
    return b;
}

const GameDef game_sled = { "Sled Race", "First one down the hill wins!", { "A: Jump over logs and rocks", "A: Tap once in the air: a flip!", "B: Snowball whoever is ahead" },
                            4, 0, SONG_SLED, GAME(Sled), start, step, draw, TEAMS_NO, icon, demo, cpu };
