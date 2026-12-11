// Snowman Defense (together, + endless): grumpy yetis waddle in from the edge of the yard to knock over the big snowman.
// +: walk. A: throw a snowball the way you face (holding A keeps throwing); a yeti nearly in line is aimed at by itself.
// A snowball stops a yeti for a moment and pushes it back. Yetis take 2 hits, little ones 1 (but they're quicker), big ones 4.
// A yeti that reaches the snowman winds up for a moment (a "!"), then knocks off one of the snowman's 5 hearts and runs off.
// Hit it while it winds up and the heart is saved. Five waves, each a little bigger. Stars: the hearts that are left.
// Players are never hurt: the hard part is that yetis come from every side, so the crowd has to spread out.
// More people get more yetis, a little quicker, so 10 people find it about as hard as 2 (endless just grows with the crowd).
// The yard grows with more people (a camera follows you), so the yetis come from farther away. Friends, yetis and the
// snowman that are off the picture show at its edge.
// At the end everyone's hits show on the picture, best first (the results page has only the stars).
// Endless: waves keep coming, bigger and quicker, until the snowman falls. Every third wave gives it a heart back.
#include "../park.h"

enum { YETIS = 36, BALLS = 40, FXS = 24, HEARTS = 5, WAVES = 5 };
enum { WALK = 300, WALK_DIAG = 212, COOL = 20, BALL_SPEED = 768, LIFE = 37, RANGE = 110,  // speeds in 1/256 pixel a frame, times in frames
       WARN = 60, BONK = 50, DAZE = 26, BREAK = 150, FIRST_BREAK = 90, END = 230, TALLY = 40, SHAKE = 24 }; // END: the last picture, with everyone's hits from TALLY on
enum { LAZY_SEE = 4, LAZY_DAWDLE = 3, LAZY_LOOK = 2 }; // a CPU in a big crowd, for each person over 4: frames slower to see, % more dawdling and not looking
enum { NONE, NORMAL, LITTLE, BIG };
enum { BREATHER, FIGHT };
enum { FX_PUFF = 1, FX_SPLAT, FX_POP, FX_LOST, FX_GOT };

typedef struct { int32_t x, y; int16_t dir, cool, throw, moving, look, flip, zero[2]; } Man; // x, y: the middle of the person. dir 0 to 7: right, down right, down, ...
typedef struct { int32_t x, y; int16_t kind, hp, wait, daze, bonk, flash, age, by; } Yeti;     // x, y: the feet. wait: still a rumbling snow pile
typedef struct { int32_t x, y; int16_t vx, vy, left, by; } Ball;                              // x, y: on the ground; it's drawn higher up
typedef struct { int16_t x, y, kind, t, by, zero; } Fx;
typedef struct {
    int32_t w, h, sx, sy;               // the yard, and the snowman's feet in it
    int32_t wave, done, hearts, phase, timer, to_spawn, next_spawn, spawned, ending, won, shake, next_fx, last_side;
    int32_t gave_heart, last_hop;       // endless: the snowman got a heart back after this wave (it wasn't full). The tick of the last pop sound
    Man man[MAXP];
    Yeti yeti[YETIS];
    Ball ball[BALLS];
    Fx fx[FXS];
} Defense;

static const uint8_t keys[8] = { BTN_RIGHT, BTN_RIGHT | BTN_DOWN, BTN_DOWN, BTN_DOWN | BTN_LEFT, BTN_LEFT, BTN_LEFT | BTN_UP, BTN_UP, BTN_UP | BTN_RIGHT };
static int crowd(const Match *m) { int n = count_here(m); return n < 1 ? 1 : n; }
static void effect(Defense *g, int kind, int x, int y, int by) {
    g->fx[g->next_fx] = (Fx){ x, y, kind, 1, by, 0 };
    g->next_fx = (g->next_fx + 1) % FXS;
}
// inside an ellipse around the snowman's feet
static int near_snowman(const Defense *g, int x, int y, int rx, int ry) {
    int64_t dx = x - g->sx, dy = y - g->sy;
    return dx * dx * ry * ry + dy * dy * rx * rx < (int64_t)rx * rx * ry * ry;
}

// ---- the waves
// More people make it easier, so the normal version sends more and quicker yetis with more people:
// 10 people should find it about as hard as 2 do. With 2 it is the same as before. Endless grows with the crowd as before.
static int many(const Match *m) { int n = crowd(m); return m->endless ? 2 * n + 1 : n <= 6 ? 3 * n - 1 : 17 + 7 * (n - 6) / 4; } // 5 with 2 people
static int wave_size(const Defense *g, const Match *m) {
    static const uint8_t base[WAVES] = { 3, 4, 6, 7, 9 };
    int w = g->wave, b = m->endless ? 3 + w + w * w / 20 : base[clampi(w, 0, WAVES - 1)];
    return b * many(m) / 5;
}
static int wave_gap(const Defense *g, const Match *m) { // frames between two yetis
    int w = g->wave, f = m->endless ? clampi(180 - 10 * w, 30, 180) : 180 - 15 * w;
    return f * 5 / many(m);
}
static int pace(const Defense *g, const Match *m) { // in percent
    int w = g->wave, more = m->endless ? 0 : clampi(crowd(m) - 2, 0, 4) * 3; // a little quicker with more people
    return m->endless ? 100 + 4 * w + w * w / 5 : 100 + 5 * w + more;
}
static int kind_for(const Defense *g, const Match *m, int i) {
    int w = g->wave;
    if (m->endless) {
        int every = clampi(6 - w / 4, 2, 6);
        if (w >= 3 && i % every == every - 1) return BIG;
        if (w >= 2 && i % (w >= 8 ? 2 : 3) == 1) return LITTLE;
        return NORMAL;
    }
    if (w == 2) return i % 3 == 2 ? LITTLE : NORMAL;
    if (w == 3) return i % 4 == 3 ? BIG : NORMAL;
    if (w == 4) return i % 5 == 4 ? BIG : i % 3 == 1 ? LITTLE : NORMAL;
    return NORMAL;
}
static int full_hp(int kind) { return kind == BIG ? 4 : kind == LITTLE ? 1 : 2; }
static int speed_of(const Defense *g, const Match *m, int kind) { return (kind == BIG ? 50 : kind == LITTLE ? 108 : 70) * pace(g, m) / 100; }

static void spawn(Defense *g, Match *m) {
    Yeti *y = NULL;
    for (int i = 0; i < YETIS && !y; i++) if (!g->yeti[i].kind) y = &g->yeti[i];
    if (!y) { g->next_spawn = 20; return; } // too many: a moment later
    // a random place on the edge, on another side than the last one
    int side, at, x, yy;
    do side = rnd(m, 4); while (side == g->last_side && rnd(m, 4));
    g->last_side = side;
    if (side & 1) { at = 14 + rnd(m, g->h - 28); x = side == 1 ? 6 : g->w - 6; yy = at; }
    else { at = 14 + rnd(m, g->w - 28); yy = side == 0 ? 10 : g->h - 4; x = at; }
    *y = (Yeti){ x * ONE, yy * ONE, kind_for(g, m, g->spawned), 0, WARN, 0, 0, 0, 0, -1 };
    y->hp = full_hp(y->kind);
    g->spawned++;
    g->to_spawn--;
    g->next_spawn = wave_gap(g, m);
}
static int yetis_left(const Defense *g) { int n = g->to_spawn; for (int i = 0; i < YETIS; i++) n += !!g->yeti[i].kind; return n; }

static void start(void *state, Match *m) {
    Defense *g = state;
    int n = m->players;
    g->w = n <= 4 ? 224 : n <= 6 ? 288 : n <= 8 ? 336 : 384;
    g->h = n <= 4 ? 140 : n <= 6 ? 200 : n <= 8 ? 232 : 260;
    g->sx = g->w / 2; g->sy = g->h / 2 + 14;
    g->hearts = HEARTS;
    g->phase = BREATHER; g->timer = FIRST_BREAK; g->last_side = -1;
    int k = 0, all = 0;
    for (int p = 0; p < MAXP; p++) all += !!m->here[p];
    for (int p = 0; p < MAXP; p++) { // in a ring around the snowman
        if (!m->here[p]) continue;
        int a = 64 + 128 / (all > 1 ? all : 2) + k++ * 256 / (all ? all : 1);
        Man *u = &g->man[p];
        u->x = (g->sx + icos(a) * 44 / 256) * ONE; u->y = (g->sy - 7 + isin(a) * 30 / 256) * ONE;
        u->dir = ((a + 16) & 255) / 32;
        u->look = 0;
    }
    m->stars = 3;
}

// ---- people
static int blocked(const Defense *g, int x, int y) { // the feet can't go there
    return x < 8 || x > g->w - 8 || y < 6 || y > g->h - 3 || near_snowman(g, x, y, 15, 7);
}
static int aim(const Defense *g, const Man *u) { // the way a snowball flies now: a yeti nearly in line is aimed at
    int angle = u->dir * 32, best = 1 << 30, a = angle, x = u->x / ONE, y = u->y / ONE + 7;
    for (int i = 0; i < YETIS; i++) {
        const Yeti *t = &g->yeti[i];
        if (!t->kind || t->wait) continue;
        int dx = t->x / ONE - x, dy = t->y / ONE - y, d = isqrt(dx * dx + dy * dy), to = iatan(dy, dx), off = abs((int8_t)(to - angle));
        if (d < RANGE + 6 && off <= (d < 30 ? 36 : 22) && off * 4 + d / 4 < best) { best = off * 4 + d / 4; a = to; }
    }
    return a;
}
static void walk(Defense *g, Match *m, int p) {
    Man *u = &g->man[p];
    int b = m->held[p], dx = !!(b & BTN_RIGHT) - !!(b & BTN_LEFT), dy = !!(b & BTN_DOWN) - !!(b & BTN_UP);
    if (u->cool) u->cool--;
    if (u->throw) u->throw--;
    u->moving = dx || dy;
    if (u->moving) {
        u->dir = ((iatan(dy, dx) + 16) & 255) / 32;
        u->look = dx ? 2 : dy < 0;
        if (dx) u->flip = dx < 0;
        int v = dx && dy ? WALK_DIAG : WALK, x = u->x + dx * v, y = u->y + dy * v;
        if (!blocked(g, x / ONE, u->y / ONE + 7)) u->x = x;
        if (!blocked(g, u->x / ONE, y / ONE + 7)) u->y = y;
    }
    if (b & BTN_A && !u->cool && !g->ending) { // throw
        Ball *s = NULL;
        for (int i = 0; i < BALLS && !s; i++) if (!g->ball[i].left) s = &g->ball[i];
        if (!s) return;
        int a = aim(g, u);
        *s = (Ball){ u->x, u->y + 7 * ONE, icos(a) * BALL_SPEED / 256, isin(a) * BALL_SPEED / 256, LIFE, p };
        u->cool = COOL; u->throw = 10;
        int d = ((a + 16) & 255) / 32; // turn to where it flies
        u->look = d == 2 ? 0 : d == 6 ? 1 : 2;
        if (u->look == 2) u->flip = d >= 3 && d <= 5;
        sfx(m, SFX_WHOOSH, p);
    }
}
static void apart(Defense *g, const Match *m) { // people in one place slowly slide apart, so everyone stays easy to see
    for (int p = 0; p < MAXP; p++)
        for (int q = p + 1; q < MAXP; q++) {
            Man *a = &g->man[p], *b = &g->man[q];
            int dx = b->x - a->x, dy = b->y - a->y;
            if (!m->here[p] || !m->here[q] || abs(dx) >= 10 * ONE || abs(dy) >= 8 * ONE) continue;
            int x = dx < 0 ? -80 : 80, y = dy < 0 ? -40 : dy > 0 ? 40 : 0;
            if (!blocked(g, (a->x - x) / ONE, (a->y - y) / ONE + 7)) { a->x -= x; a->y -= y; }
            if (!blocked(g, (b->x + x) / ONE, (b->y + y) / ONE + 7)) { b->x += x; b->y += y; }
        }
}

// ---- yetis and snowballs
static void hit(Defense *g, Match *m, Yeti *y, int by) {
    if (by >= 0 && by < MAXP) m->own[by]++; // every snowball that hits counts, for the results
    y->flash = 10;
    y->bonk = 0; // saved!
    y->daze = y->kind == BIG ? DAZE * 2 / 3 : DAZE;
    int a = iatan(y->y - g->sy * ONE, y->x - g->sx * ONE), back = y->kind == BIG ? 5 : 9; // pushed back, away from the snowman
    y->x = clampi(y->x + icos(a) * back, 6 * ONE, (g->w - 6) * ONE);
    y->y = clampi(y->y + isin(a) * back, 10 * ONE, (g->h - 4) * ONE);
    if (--y->hp > 0) { sfx(m, SFX_BUMP, by); return; }
    effect(g, FX_POP, y->x / ONE, y->y / ONE, by);
    effect(g, FX_GOT, y->x / ONE, y->y / ONE, by);
    sfx(m, SFX_POINT, by);
    y->kind = NONE;
}
static void step_yeti(Defense *g, Match *m, Yeti *y) {
    if (y->flash) y->flash--;
    if (y->wait) {
        if (--y->wait == 0) { // the pop sound at most once a second: with many people yetis pop all the time (the shaking pile already warns)
            effect(g, FX_PUFF, y->x / ONE, y->y / ONE, -1);
            if (!g->last_hop || m->tick - g->last_hop >= 60) { g->last_hop = m->tick; sfx(m, SFX_HOP, EVERYONE); }
        }
        return;
    }
    y->age++;
    if (y->daze) { y->daze--; return; }
    if (y->bonk) {
        if (++y->bonk < BONK) return;
        // the heart is gone, and the yeti runs off laughing
        g->hearts--; g->shake = SHAKE;
        effect(g, FX_LOST, g->sx, g->sy - 60, -1);
        effect(g, FX_POP, y->x / ONE, y->y / ONE, -1);
        sfx(m, SFX_CRUMBLE, EVERYONE);
        y->kind = NONE;
        return;
    }
    int dx = g->sx * ONE - y->x, dy = g->sy * ONE - y->y, a = iatan(dy / 16, dx / 16), v = speed_of(g, m, y->kind);
    if (near_snowman(g, y->x / ONE, y->y / ONE, 26, 18)) { y->bonk = 1; sfx(m, SFX_TICK, EVERYONE); return; }
    y->x += icos(a) * v / 256; y->y += isin(a) * v / 256;
}
static void yetis_apart(Defense *g) {
    for (int i = 0; i < YETIS; i++)
        for (int j = i + 1; j < YETIS; j++) {
            Yeti *a = &g->yeti[i], *b = &g->yeti[j];
            if (!a->kind || !b->kind || a->wait || b->wait) continue;
            int dx = b->x - a->x, dy = b->y - a->y, r = (a->kind == BIG || b->kind == BIG ? 16 : 11) * ONE;
            if (abs(dx) >= r || abs(dy) >= r * 2 / 3) continue;
            int x = dx < 0 ? -40 : 40, yy = dy < 0 ? -20 : 20;
            if (!a->bonk) { a->x -= x; a->y -= yy; }
            if (!b->bonk) { b->x += x; b->y += yy; }
        }
}
static void step_ball(Defense *g, Match *m, Ball *s) {
    s->x += s->vx; s->y += s->vy;
    int x = s->x / ONE, y = s->y / ONE;
    for (int i = 0; i < YETIS; i++) {
        Yeti *t = &g->yeti[i];
        int r = t->kind == BIG ? 14 : t->kind == LITTLE ? 8 : 10;
        if (!t->kind || t->wait || abs(t->x / ONE - x) >= r || abs(t->y / ONE - y) >= r * 3 / 4 + 2) continue;
        effect(g, FX_SPLAT, x, y, s->by);
        hit(g, m, t, s->by);
        s->left = 0;
        return;
    }
    if (--s->left == 0 || x < -4 || y < -4 || x > g->w + 4 || y > g->h + 4) { s->left = 0; effect(g, FX_SPLAT, x, y, s->by); }
}

static int score_stars(const Defense *g) { return g->hearts <= 0 ? 0 : g->hearts >= HEARTS ? 3 : g->hearts >= 3 ? 2 : 1; }
static void step(void *state, Match *m) {
    Defense *g = state;
    for (int i = 0; i < FXS; i++) if (g->fx[i].t && ++g->fx[i].t > 60) g->fx[i].t = 0;
    if (g->shake) g->shake--;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) walk(g, m, p);
    apart(g, m);
    for (int i = 0; i < BALLS; i++) if (g->ball[i].left) step_ball(g, m, &g->ball[i]);
    if (g->ending) {
        if (++g->ending > END) m->over = 1;
        return;
    }
    for (int i = 0; i < YETIS; i++) if (g->yeti[i].kind) step_yeti(g, m, &g->yeti[i]);
    yetis_apart(g);
    if (g->hearts <= 0) { // the snowman falls
        g->hearts = 0; g->ending = 1;
        m->stars = 0;
        sfx(m, SFX_AWW, EVERYONE);
        return;
    }
    if (g->phase == BREATHER) {
        if (--g->timer > 0) return;
        g->phase = FIGHT;
        g->to_spawn = wave_size(g, m); g->spawned = 0; g->next_spawn = 20;
        sfx(m, SFX_WHISTLE, EVERYONE);
        return;
    }
    if (g->to_spawn > 0 && --g->next_spawn <= 0) spawn(g, m);
    if (yetis_left(g)) return;
    // the wave is over
    g->done = ++g->wave;
    if (m->endless) m->points = g->done;
    if (!m->endless && g->wave >= WAVES) {
        g->won = 1; g->ending = 1;
        m->stars = score_stars(g);
        sfx(m, SFX_CHEER, EVERYONE);
        return;
    }
    g->phase = BREATHER; g->timer = BREAK;
    g->gave_heart = m->endless && g->wave % 3 == 0 && g->hearts < HEARTS;
    if (g->gave_heart) { g->hearts++; effect(g, FX_LOST, g->sx, g->sy - 60, -2); sfx(m, SFX_RESCUE, EVERYONE); }
    else sfx(m, SFX_BELLS, EVERYONE);
    m->stars = score_stars(g);
}

// ---- the picture
// Everyone's hits, best first (equal ones by seat), in one or two columns under "Saved!"
static void draw_hits(const Match *m, int me) {
    int list[MAXP], k = 0;
    char t[16];
    for (int p = 0; p < MAXP; p++) if (m->here[p]) {
        int at = k++;
        while (at > 0 && m->own[list[at - 1]] < m->own[p]) { list[at] = list[at - 1]; at--; }
        list[at] = p;
    }
    if (!k) return;
    int two = k > 5, rows = two ? (k + 1) / 2 : k, w = two ? 112 : 140, top = 88;
    shade(two ? 6 : 50, top - 2, two ? 228 : 140, rows * 15 + 4, RGB(24, 32, 72), 26);
    for (int i = 0; i < k; i++) {
        int p = list[i], x = two ? 8 + i / rows * 116 : 50, y = top + 7 + i % rows * 15;
        if (p == me) rect(x, y - 7, w - 4, 14, RGB(96, 80, 24));
        sprite(&art_mini[m->who[p]], MINI_DOWN, x + 8, y - 1, 0);
        text_at(x + 18, y, names[m->who[p]], p == me ? YELLOW : WHITE);
        snprintf(t, sizeof t, m->own[p] == 1 ? "%d hit" : "%d hits", (int)m->own[p]);
        text_at(x + w - 8 - text_width(t), y, t, WHITE);
    }
}
static unsigned hash(int x, int y) { unsigned h = x * 374761393u + y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
// Yetis are drawn here and not with art(), so they can be bigger and flash
static const char *const yeti_px[2][17] = {
    { ".....kkkkkk.....", "...kkwwwwwwkk...", "..kwwwwwwwwwwk..", "..kwkkkwwkkkwk..", "..kksssssssskk..", "..ksskssssksk...",
      "..kssssssssssk..", "..ksssbbbbsssk..", ".kwkssssssssskk.", "kwwwkkkkkkkkwwwk", "kwwwwwwwwwwwwwwk", "kwEkwwwwwwwwkEwk",
      "ksk.kwwwwwwwk.sk", ".k..kwwwwwwwk..k", "....kwwkkkwwk...", "...kssk..ksskk..", "...kkkk...kkkk.." },
    { ".....kkkkkk.....", "...kkwwwwwwkk...", "..kwwwwwwwwwwk..", "..kwkkkwwkkkwk..", "..kksssssssskk..", "..ksskssssksk...",
      "..kssssssssssk..", "..ksssbbbbsssk..", ".kwkssssssssskk.", "kwwwkkkkkkkkwwwk", "kwwwwwwwwwwwwwwk", "kwEkwwwwwwwwkEwk",
      "ksk.kwwwwwwwk.sk", ".k..kwwwwwwwk..k", "....kwwkkkwwk...", "....kssk.kssk...", "....kkkk.kkkk..." } };
static const char *const little_px[2][13] = {
    { "...kkkkkk...", "..kwwwwwwk..", ".kwkkwwkkwk.", ".kksssssskk.", ".ksksssskskk", ".kssbbbbssk.", "kwkkssssk.wk",
      "kwwwkkkkwwwk", "ksEwwwwwwEsk", ".k.kwwwwk.k.", "...kwkkwk...", "..kssk.kssk.", "..kkkk.kkkk." },
    { "...kkkkkk...", "..kwwwwwwk..", ".kwkkwwkkwk.", ".kksssssskk.", ".ksksssskskk", ".kssbbbbssk.", "kwkkssssk.wk",
      "kwwwkkkkwwwk", "ksEwwwwwwEsk", ".k.kwwwwk.k.", "...kwkkwk...", "...kssk.kssk", "...kkkk.kkkk" } };
static void yeti_art(const char *const *rows, int n, int cx, int top, int zoom, int flip, int flat) {
    int w = strlen(rows[0]);
    for (int r = 0; r < n; r++)
        for (int c = 0; c < w; c++) {
            char k = rows[r][flip ? w - 1 - c : c];
            int col = k == 'k' ? RGB(32, 24, 48) : k == 'w' ? RGB(248, 248, 248) : k == 'E' ? RGB(192, 200, 224) : k == 's' ? RGB(112, 152, 216) : k == 'b' ? RGB(24, 40, 104) : -1;
            if (col < 0) continue;
            if (flat >= 0 && k != 'k') col = flat;
            rect(cx - w * zoom / 2 + c * zoom, top + r * zoom, zoom, zoom, col);
        }
}
static void draw_yeti(const Defense *g, const Match *m, const Yeti *y, int x, int yy) { // x, yy: the feet on the screen
    if (y->wait) { // a snow pile that shakes more and more
        int shake = y->wait < WARN / 2 && m->tick / 2 & 1 ? 1 : 0, r = 7 + (WARN - y->wait) / 12;
        disc(x + shake, yy - 2, r + 1, r / 2 + 2, RGB(96, 120, 176));
        disc(x + shake, yy - 3, r, r / 2 + 1, RGB(248, 248, 248));
        disc(x + shake - 2, yy - 4, r / 2, r / 4 + 1, RGB(216, 228, 248));
        if (y->wait < WARN / 2 && m->tick / 6 & 1) text(x, yy - 16, "!", RED);
        return;
    }
    int step = y->daze || y->bonk ? 0 : y->age / 10 & 1, flip = y->x / ONE > g->sx, flat = y->flash & 2 ? RGB(232, 72, 72) : -1;
    int bob = y->bonk ? (y->bonk / 5 & 1) * 2 : step, top;
    disc(x, yy, y->kind == BIG ? 12 : y->kind == LITTLE ? 6 : 8, y->kind == BIG ? 4 : 3, RGB(136, 160, 208));
    if (y->kind == LITTLE) { top = yy - 13 - bob; yeti_art(little_px[step], 13, x, top, 1, flip, flat); }
    else if (y->kind == BIG) { top = yy - 26 - bob; yeti_art(little_px[step], 13, x, top, 2, flip, flat); }
    else { top = yy - 17 - bob; yeti_art(yeti_px[step], 17, x, top, 1, flip, flat); }
    int full = full_hp(y->kind);
    if (full > 1) for (int i = 0; i < full; i++) { // its hits left, as little dots over its head
        int dx = x - (full - 1) * 3 + i * 6;
        rect(dx - 2, top - 7, 5, 4, RGB(32, 24, 48));
        rect(dx - 1, top - 6, 3, 2, i < y->hp ? RGB(232, 48, 48) : RGB(176, 184, 200));
    }
    if (y->daze) for (int i = 0; i < 3; i++) { // stars go round its head
        int a = m->tick * 6 + i * 85;
        rect(x + icos(a) * 8 / 256 - 1, top + 2 + isin(a) * 3 / 256, 2, 2, RGB(248, 224, 48));
    }
    if (y->bonk && (y->bonk < BONK - 16 || m->tick / 3 & 1)) { // about to hit the snowman
        disc(x, top - 12, 6, 6, RGB(144, 16, 32)); disc(x, top - 12, 5, 5, RGB(248, 224, 48));
        rect(x - 1, top - 16, 2, 5, RGB(144, 16, 32)); rect(x - 1, top - 9, 2, 2, RGB(144, 16, 32));
    }
}
// The big snowman. It loses a piece with every heart: the hat, an arm, the other arm, the scarf. At 0 it falls over
static void draw_snowman(const Defense *g, const Match *m, int x, int y, int cheer) { // x, y: its feet
    int h = g->hearts, ink = RGB(40, 56, 104), snow = RGB(248, 248, 248), pale = RGB(200, 216, 240), stick = RGB(112, 64, 24), coal = RGB(32, 24, 40);
    disc(x, y, 18, 5, RGB(136, 160, 208));
    if (g->shake) x += (g->shake & 2 ? 2 : -2) * g->shake / 12;
    if (h <= 0) { // fallen over
        disc(x, y - 9, 14, 10, ink); disc(x, y - 9, 13, 9, snow); disc(x - 3, y - 12, 8, 5, snow);
        disc(x + 20, y + 2, 10, 8, ink); disc(x + 20, y + 2, 9, 7, snow);
        disc(x - 22, y + 4, 8, 7, ink); disc(x - 22, y + 4, 7, 6, snow);
        rect(x - 25, y + 2, 2, 2, coal); rect(x - 20, y + 2, 2, 2, coal); rect(x - 29, y + 4, 5, 2, RGB(248, 144, 32));
        rect(x + 30, y - 9, 3, 13, coal); rect(x + 33, y - 7, 11, 9, coal); rect(x + 34, y - 7, 2, 9, RGB(232, 48, 48));
        return;
    }
    int wobble = 0;
    for (int i = 0; i < YETIS; i++) if (g->yeti[i].kind && g->yeti[i].bonk > BONK - 12) wobble = m->tick & 2 ? 1 : -1;
    int tilt = h == 1 ? 3 : 0, bx = x + wobble, mx = bx + tilt / 2, hx = bx + tilt, up = cheer ? (m->tick / 8 & 1) * 2 : 0;
    // bottom, middle, head
    disc(bx, y - 12, 15, 13, ink); disc(bx, y - 12, 14, 12, snow); disc(bx + 4, y - 9, 8, 7, pale); disc(bx - 3, y - 15, 8, 6, snow);
    // arms
    if (h >= 3) { line(mx - 9, y - 30, mx - 22, y - 38 - up, stick); line(mx - 9, y - 29, mx - 22, y - 37 - up, stick); line(mx - 18, y - 36 - up, mx - 21, y - 42 - up, stick); }
    if (h >= 4) { line(mx + 9, y - 30, mx + 22, y - 38 - up, stick); line(mx + 9, y - 29, mx + 22, y - 37 - up, stick); line(mx + 18, y - 36 - up, mx + 21, y - 42 - up, stick); }
    disc(mx, y - 31, 11, 10, ink); disc(mx, y - 31, 10, 9, snow); disc(mx + 3, y - 29, 6, 5, pale); disc(mx - 2, y - 33, 6, 5, snow);
    for (int i = 0; i < 3; i++) rect(mx - 1, y - 36 + i * 5, 2, 2, coal);
    disc(hx, y - 47, 9, 8, ink); disc(hx, y - 47, 8, 7, snow); disc(hx + 2, y - 45, 5, 4, pale); disc(hx - 1, y - 48, 5, 4, snow);
    rect(hx - 4, y - 50, 2, 2, coal); rect(hx + 2, y - 50, 2, 2, coal);
    for (int i = 0; i < 6; i++) rect(hx + 1 + i, y - 47 + i / 3, 1, 2 - i / 3, RGB(248, 144, 32)); // carrot
    for (int i = 0; i < 4; i++) rect(hx - 3 + i * 2, y - 43 + (i == 0 || i == 3 ? 0 : 1), 1, 1, coal); // smile
    if (h >= 2) { // scarf
        rect(hx - 9, y - 41, 17, 4, RGB(144, 16, 32)); rect(hx - 8, y - 41, 15, 3, RGB(232, 48, 48));
        for (int i = 0; i < 4; i++) rect(hx - 6 + i * 4, y - 41, 1, 3, RGB(248, 248, 248));
        rect(hx + 3, y - 38, 4, 9, RGB(144, 16, 32)); rect(hx + 4, y - 38, 2, 8, RGB(232, 48, 48));
    }
    if (h >= 5) { // top hat
        rect(hx - 10, y - 55, 20, 3, coal); rect(hx - 7, y - 68, 14, 14, coal); rect(hx - 6, y - 58, 12, 3, RGB(232, 48, 48));
        rect(hx - 5, y - 67, 2, 8, RGB(72, 64, 88));
    }
}
static void draw_dropped(const Defense *g, int x, int y) { // what the snowman lost, in the snow next to it
    int h = g->hearts, stick = RGB(112, 64, 24);
    if (h < 5 && h > 0) { rect(x - 34, y - 3, 14, 3, RGB(32, 24, 40)); rect(x - 31, y - 12, 9, 10, RGB(32, 24, 40)); rect(x - 30, y - 6, 7, 2, RGB(232, 48, 48)); }
    if (h < 4 && h > 0) { line(x + 22, y + 4, x + 36, y + 1, stick); line(x + 30, y + 2, x + 33, y - 2, stick); }
    if (h < 3 && h > 0) { line(x - 30, y + 7, x - 17, y + 9, stick); line(x - 26, y + 8, x - 28, y + 4, stick); }
    if (h < 2 && h > 0) { rect(x + 18, y - 6, 12, 3, RGB(144, 16, 32)); rect(x + 19, y - 6, 10, 2, RGB(232, 48, 48)); }
}
static void draw_ball(const Ball *s, int ox, int oy) {
    int x = ox + s->x / ONE, y = oy + s->y / ONE, up = 8 + (LIFE - s->left) * s->left / 120;
    disc(x, y, 3, 1, RGB(136, 160, 208));
    sprite(&art_snowball, 0, x, y - up, 0);
}
static void draw_man(const Defense *g, const Match *m, int p, int x, int y, int me) {
    const Man *u = &g->man[p];
    int f = u->look == 2 ? MINI_SIDE : u->look ? MINI_UP : MINI_DOWN;
    if (g->ending && g->won) f = MINI_CHEER;
    else if (u->throw) f = (u->throw > 5 ? MINI_WINDUP : MINI_THROW) + (u->look == 2 ? 2 : u->look);
    else if (u->moving) f += walk_frame(m->tick);
    int up = g->ending && g->won ? (g->ending / 6 + p) % 2 * 3 : 0;
    mini(m, p, f, x, y - up, (u->look == 2 || u->throw) && u->flip, me);
}
static void pointer(int x, int y, int angle, int color) { // a small arrow
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 8; i++) { int r = (7 - i) / 2 + !pass; disc(x + icos(angle) * i / 256, y + isin(angle) * i / 256, r, r, pass ? color : RGB(32, 24, 40)); }
}
static int seen(int x, int y) { return x > -4 && x < GW + 4 && y > 16 && y < GH + 4; }
// Who and what is off the picture: friends as a face in their color, yetis as a red arrow, the snowman as a white one
static void draw_edges(const Defense *g, const Match *m, int me, int ox, int oy) {
    int bx[12], by[12], n = 0, tried = me >= 0 ? 1 << me : 0;
    // the snowman
    int sx = ox + g->sx, sy = oy + g->sy - 30;
    if (!seen(sx, sy + 20) && !seen(sx, sy - 20)) {
        int x = clampi(sx, 14, GW - 15), y = clampi(sy, 30, GH - 14), a = iatan(sy - y, sx - x);
        pointer(x + icos(a) * 7 / 256, y + isin(a) * 7 / 256, a, RGB(248, 248, 248));
        disc(x, y, 9, 9, RGB(32, 24, 40)); disc(x, y, 8, 8, RGB(64, 120, 240));
        disc(x, y + 3, 4, 3, RGB(248, 248, 248)); disc(x, y - 3, 3, 3, RGB(248, 248, 248)); rect(x - 3, y - 7, 6, 2, RGB(32, 24, 40));
        bx[n] = x; by[n++] = y;
    }
    // yetis
    for (int i = 0; i < YETIS; i++) {
        const Yeti *t = &g->yeti[i];
        int px = ox + t->x / ONE, py = oy + t->y / ONE - 8, clear = 1;
        if (!t->kind || seen(px, py) || n >= 12) continue;
        int x = clampi(px, 6, GW - 7), y = clampi(py, 21, GH - 6), a = iatan(py - y, px - x);
        for (int k = 0; k < n; k++) if (abs(bx[k] - x) < 9 && abs(by[k] - y) < 9) clear = 0;
        if (!clear) continue;
        bx[n] = x; by[n++] = y;
        if (t->wait) { if (m->tick / 8 & 1) disc(x, y, 3, 3, RGB(232, 48, 48)); continue; }
        pointer(x - icos(a) * 3 / 256, y - isin(a) * 3 / 256, a, RGB(232, 48, 48));
    }
    // friends: the nearest 4
    for (int k = 0; k < 4; k++) {
        int best = -1, near = 1 << 30, clear = 1;
        for (int p = 0; p < MAXP; p++) {
            int px = ox + g->man[p].x / ONE, py = oy + g->man[p].y / ONE, d = (px - 120) * (px - 120) + (py - 97) * (py - 97);
            if (tried >> p & 1 || !m->here[p] || seen(px, py) || d > near) continue;
            best = p; near = d;
        }
        if (best < 0) return;
        tried |= 1 << best;
        int px = ox + g->man[best].x / ONE, py = oy + g->man[best].y / ONE, x = clampi(px, 15, GW - 16), y = clampi(py, 31, GH - 15), a = iatan(py - y, px - x);
        for (int i = 0; i < n; i++) if (abs(bx[i] - x) < 17 && abs(by[i] - y) < 17) clear = 0;
        if (!clear || n >= 12) { k--; continue; }
        bx[n] = x; by[n++] = y;
        pointer(x + icos(a) * 6 / 256, y + isin(a) * 6 / 256, a, color_of(m, best));
        disc(x, y, 9, 9, RGB(32, 24, 40)); disc(x, y, 8, 8, color_of(m, best));
        Sheet head = art_mini[m->who[best]];
        head.h = 11;
        sprite(&head, 0, x, y, 0);
    }
}
static void draw_yard(const Defense *g, int ox, int oy, int tick) {
    const int snow = RGB(224, 232, 248), white = RGB(248, 248, 248), pale = RGB(192, 208, 240), bank = RGB(176, 196, 232);
    static const uint16_t bulbs[4] = { RGB(232, 48, 48), RGB(248, 208, 48), RGB(48, 168, 72), RGB(64, 120, 240) };
    fill(bank);
    for (int cy = (-oy) / 14 - 1; cy <= (GH - oy) / 14 + 1; cy++) for (int cx = (-ox) / 14 - 1; cx <= (GW - ox) / 14 + 1; cx++) { // snow outside, with trees
        unsigned h = hash(cx, cy + 50);
        int x = cx * 14 + h % 13, y = cy * 14 + h / 16 % 13;
        if (x > -30 && y > -30 && x < g->w + 30 && y < g->h + 30) continue;
        rect(ox + x, oy + y, 1, 1, white);
    }
    rect(ox - 4, oy - 4, g->w + 8, g->h + 8, white); rect(ox - 2, oy - 2, g->w + 4, g->h + 4, pale); rect(ox, oy, g->w, g->h, snow);
    for (int cy = (-oy) / 12 - 1; cy <= (GH - oy) / 12; cy++) for (int cx = (-ox) / 12 - 1; cx <= (GW - ox) / 12; cx++) { // specks and drifts
        unsigned h = hash(cx, cy);
        int x = cx * 12 + h % 11, y = cy * 12 + h / 16 % 11;
        if (x < 2 || y < 2 || x > g->w - 10 || y > g->h - 4) continue;
        rect(ox + x, oy + y, 1, 1, h & 4096 ? white : pale);
        if (h >> 20 < 260) { rect(ox + x, oy + y, 7, 1, pale); rect(ox + x + 1, oy + y - 1, 5, 1, white); }
    }
    // a path round the snowman: where the yetis stop
    for (int i = 0; i < 64; i++) {
        int a = i * 4, x = ox + g->sx + icos(a) * 27 / 256, y = oy + g->sy + isin(a) * 19 / 256;
        if (i & 1) rect(x - 1, y, 3, 1, RGB(168, 188, 228));
    }
    // trees around the yard: on its edge, never in the way
    for (int x = -10; x < g->w + 20; x += 30) sprite(&art_obstacles, hash(x, 1) & 1, ox + x, oy - 22 - (int)(hash(x, 2) % 4), 0);
    for (int y = 14; y < g->h; y += 34) { sprite(&art_obstacles, hash(y, 3) & 1, ox - 20, oy + y, 0); sprite(&art_obstacles, hash(y, 4) & 1, ox + g->w + 20, oy + y, 0); }
    for (int x = 4; x < g->w; x += 40) { static const uint8_t low[4] = { 2, 5, 3, 6 }; sprite(&art_obstacles, low[hash(x, 5) & 3], ox + x, oy + g->h + 10, 0); }
    for (int x = 0; x <= g->w; x++) { // fairy lights along the top
        int sag = x % 28, y = oy - 6 + (sag * (28 - sag)) / 56;
        rect(ox + x, y, 1, 1, RGB(40, 56, 88));
        if (x % 14 == 7) { int c = (x / 14 + tick / 30) & 3; rect(ox + x - 1, y + 1, 3, 3, RGB(40, 56, 88)); rect(ox + x - 1, y + 1, 2, 2, bulbs[c]); }
    }
}

static void draw(const void *state, const Match *m, int me) {
    const Defense *g = state;
    char t[48];
    if (me >= 0 && !m->here[me]) me = -1;
    int big = g->w > 224, x = g->sx, y = g->sy - 20, ox = (GW - g->w) / 2, oy = 30;
    if (me >= 0) { x = g->man[me].x / ONE; y = g->man[me].y / ONE; }
    if (big) { ox = clampi(120 - x, GW - g->w - 14, 14); oy = clampi(100 - y, GH - g->h - 10, 34); }
    draw_yard(g, ox, oy, m->tick);
    draw_dropped(g, ox + g->sx, oy + g->sy);
    // everything with height, the far ones first: the snowman, yetis, people, snowballs
    struct { int y, what; } list[1 + YETIS + MAXP + BALLS], one;
    int n = 0;
    list[n].y = g->sy; list[n++].what = 0;
    for (int i = 0; i < YETIS; i++) if (g->yeti[i].kind) { list[n].y = g->yeti[i].y / ONE - (g->yeti[i].wait ? 6 : 0); list[n++].what = 100 + i; }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) { list[n].y = g->man[p].y / ONE + 7; list[n++].what = 200 + p; }
    for (int i = 0; i < BALLS; i++) if (g->ball[i].left) { list[n].y = g->ball[i].y / ONE; list[n++].what = 300 + i; }
    for (int i = 1; i < n; i++) { one = list[i]; int j = i; for (; j && list[j - 1].y > one.y; j--) list[j] = list[j - 1]; list[j] = one; }
    for (int i = 0; i < n; i++) {
        int k = list[i].what;
        if (k >= 300) draw_ball(&g->ball[k - 300], ox, oy);
        else if (k >= 200) draw_man(g, m, k - 200, ox + g->man[k - 200].x / ONE, oy + g->man[k - 200].y / ONE, me);
        else if (k >= 100) draw_yeti(g, m, &g->yeti[k - 100], ox + g->yeti[k - 100].x / ONE, oy + g->yeti[k - 100].y / ONE);
        else draw_snowman(g, m, ox + g->sx, oy + g->sy, g->won);
    }
    // a yeti behind the snowman still shows its "!"
    for (int i = 0; i < YETIS; i++) {
        const Yeti *u = &g->yeti[i];
        if (u->kind && u->bonk && u->y / ONE < g->sy && (u->bonk < BONK - 16 || m->tick / 3 & 1)) {
            int bx = ox + u->x / ONE, by = oy + u->y / ONE - (u->kind == BIG ? 26 : u->kind == LITTLE ? 13 : 17) - 12;
            disc(bx, by, 6, 6, RGB(144, 16, 32)); disc(bx, by, 5, 5, RGB(248, 224, 48)); rect(bx - 1, by - 4, 2, 5, RGB(144, 16, 32)); rect(bx - 1, by + 3, 2, 2, RGB(144, 16, 32));
        }
    }
    if (me >= 0) sprite(&art_arrow, m->tick / 16 & 1, ox + g->man[me].x / ONE, clampi(oy + g->man[me].y / ONE - 14, 20, GH), 0); // yours is never hidden, nor over the bar
    for (int i = 0; i < FXS; i++) {
        const Fx *f = &g->fx[i];
        int fx = ox + f->x, fy = oy + f->y, ago = f->t - 1;
        if (!f->t) continue;
        if (f->kind == FX_PUFF && ago < 15) sprite(&art_puff, ago / 5, fx, fy - 6 - ago / 4, 0);
        else if (f->kind == FX_SPLAT && ago < 12) sprite(&art_splat, ago / 4, fx, fy - 8, 0);
        else if (f->kind == FX_POP && ago < 18) for (int k = 0; k < 6; k++) sprite(&art_puff, ago / 6, fx + icos(k * 43) * (4 + ago) / 256, fy - 8 + isin(k * 43) * (4 + ago) * 2 / 3 / 256 - ago / 4, 0);
        else if (f->kind == FX_GOT && ago < 36 && f->by == me && me >= 0) text(fx, fy - 26 - ago / 4, "Got it!", YELLOW);
        else if (f->kind == FX_LOST && ago < 50) text(fx, fy - ago / 3, f->by == -2 ? "+1 heart" : "-1 heart", f->by == -2 ? GREEN : RED);
    }
    // gentle snowfall
    for (int i = 0; i < 16; i++) {
        int fx = (i * 73 + m->tick / (1 + i % 2) - ox / 2 + 960) % GW, fy = (i * 47 + m->tick / (1 + i % 3) - oy / 2 + 960) % GH;
        rect(fx, fy, 1 + (i % 4 == 0), 1, RGB(248, 248, 248));
    }
    if (big) draw_edges(g, m, me, ox, oy);
    // the bar at the top: the snowman's hearts, the wave, the yetis still to come
    rect(0, 0, GW, 14, RGB(24, 32, 72)); rect(0, 13, GW, 1, RGB(96, 136, 208));
    for (int i = 0; i < HEARTS; i++) { if (i < g->hearts) sprite(&art_heart, 0, 10 + i * 13, 7, 0); else sprite_flat(&art_heart, 0, 10 + i * 13, 7, 0, RGB(64, 72, 112)); }
    if (m->endless) snprintf(t, sizeof t, "Wave %d", (int)g->wave + 1);
    else snprintf(t, sizeof t, "Wave %d of %d", clampi(g->wave + 1, 1, WAVES), WAVES);
    text(124, 7, t, WHITE);
    int left = g->phase == FIGHT ? yetis_left(g) : 0;
    if (left) {
        snprintf(t, sizeof t, "%d", left);
        int r = GW - 4 - text_width(t);
        text_at(r, 7, t, WHITE);
        yeti_art(little_px[0], 7, r - 9, 2, 1, 0, -1);
    }
    // the news in the middle
    int cy = 66;
    if (g->ending) {
        if (!m->over) text_big(120, cy, g->won ? "Saved!" : "Oh no!", g->won ? YELLOW : RED, 2);
        if (g->ending >= TALLY && !m->over) draw_hits(m, me);
    } else if (g->phase == BREATHER && (g->wave || m->tick >= 20)) {
        cy = oy + g->sy < 125 ? 141 : 33; // away from the snowman (its hat is 68 above its feet), and below the lights at the top
        snprintf(t, sizeof t, "Wave %d", (int)g->wave + 1);
        text_big(120, cy, !m->endless && g->wave == WAVES - 1 ? "Last wave!" : t, YELLOW, 2);
        const char *say = !g->wave ? "Yetis from every side!" : g->gave_heart ? "+1 heart for the snowman!" : g->wave == 2 ? "Little yetis are quick!" : g->wave == 3 ? "Big yetis take 4 hits!" : "Well done!";
        int w = text_width(say) + 10;
        shade(120 - w / 2, cy + 9, w, 13, RGB(24, 32, 72), 18);
        text(120, cy + 15, say, g->gave_heart ? GREEN : WHITE);
    }
}

// ---- for the menus
static void icon(int x, int y, int tick) { // a yeti waddles to the snowman, and a snowball pops it
    int t = tick % 90, k = t < 60 ? t : 60;
    rect(x, y, 48, 32, RGB(224, 232, 248));
    rect(x, y, 48, 9, RGB(64, 112, 208));
    for (int i = 0; i < 7; i++) rect(x + (i * 13 + 3) % 47, y + (i * 5 + tick / 8) % 8, 1, 1, RGB(200, 220, 248));
    // the snowman, on the right
    disc(x + 38, y + 24, 7, 6, RGB(40, 56, 104)); disc(x + 38, y + 24, 6, 5, RGB(248, 248, 248));
    disc(x + 38, y + 15, 5, 4, RGB(40, 56, 104)); disc(x + 38, y + 15, 4, 3, RGB(248, 248, 248));
    rect(x + 33, y + 10, 10, 2, RGB(32, 24, 40)); rect(x + 35, y + 5, 6, 6, RGB(32, 24, 40));
    rect(x + 36, y + 14, 1, 1, RGB(32, 24, 40)); rect(x + 39, y + 14, 1, 1, RGB(32, 24, 40)); rect(x + 40, y + 15, 3, 1, RGB(248, 144, 32));
    // the yeti, from the left, and the snowball from the bottom
    if (t < 66) yeti_art(little_px[t / 8 & 1], 13, x + 6 + k / 5, y + 14, 1, 0, t >= 58 && t / 2 & 1 ? RGB(232, 72, 72) : -1);
    else if (t < 80) sprite(&art_puff, (t - 66) / 5, x + 18, y + 20, 0);
    if (t >= 36 && t < 58) { int b = t - 36; sprite(&art_snowball, 0, x + 30 - b * 12 / 22, y + 31 - b * 17 / 22, 0); }
}

// ---- CPU players and the how-to page
static unsigned luck(const Match *m, int p, unsigned what, unsigned when) { // 0 to 99. The same numbers give the same luck, all game long
    unsigned game = m->luck, h = what * 0x9E3779B1u ^ (when + 1) * 0x85EBCA6Bu ^ (game * 10 + p + 1) * 0xC2B2AE35u;
    h = (h ^ h >> 15) * 0x2C1B3C6Du; h = (h ^ h >> 12) * 0x297A2D39u;
    return (h ^ h >> 15) % 100;
}
static int go(int dx, int dy) { return (dx > 4 ? BTN_RIGHT : dx < -4 ? BTN_LEFT : 0) | (dy > 3 ? BTN_DOWN : dy < -3 ? BTN_UP : 0); }
static int home_angle(const Match *m, int p) { // everyone looks after their own part of the yard
    int k = 0, n = 0;
    for (int q = 0; q < MAXP; q++) if (m->here[q]) { if (q < p) k++; n++; }
    return 64 + 128 / (n > 1 ? n : 2) + k * 256 / (n ? n : 1);
}
// good: 1 on the how-to page, 0 for a CPU, which is slow to see, often picks a far yeti, misses and dawdles
static int defend(const Defense *g, const Match *m, int p, int good) {
    const Man *u = &g->man[p];
    int x = u->x / ONE, y = u->y / ONE + 7, home = home_angle(m, p), best = -1, low = 1 << 30, now = m->tick / 40;
    int few = m->players <= 4; // with few people a CPU teammate tries a bit harder, so it isn't worse than a first-timer
    int lazy = good ? 0 : clampi(crowd(m) - 4, 0, 6); // in a big crowd a CPU is slower to see and dawdles more, so a room filled with CPUs isn't easier than people
    for (int i = 0; i < YETIS; i++) {
        const Yeti *t = &g->yeti[i];
        if (!t->kind || t->wait) continue;
        if (!good && t->age < (few ? 10 + (int)luck(m, p, 50 + i, t->x / ONE) / 3 : 20 + LAZY_SEE * lazy + (int)luck(m, p, 50 + i, t->x / ONE))) continue; // hasn't seen it yet
        int sx = t->x / ONE - g->sx, sy = t->y / ONE - g->sy, ds = isqrt(sx * sx + sy * sy), dm = abs(t->x / ONE - x) + abs(t->y / ONE - y);
        int side = abs((int8_t)(iatan(sy, sx) - home));
        int v = ds + dm / 2 + side / 2 + (t->bonk ? -60 : 0) + (good ? 0 : (int)luck(m, p, 60 + i, now) * 3 / 2);
        if (v < low) { low = v; best = i; }
    }
    if (best < 0) { // back to its part of the yard, and wait there
        int hx = g->sx + icos(home) * 46 / 256 - x, hy = g->sy + isin(home) * 32 / 256 - y;
        if (!good && luck(m, p, 70, now) < 40) return 0;
        return go(hx, hy);
    }
    const Yeti *t = &g->yeti[best];
    int tx = t->x / ONE, ty = t->y / ONE, dx = tx - x, dy = ty - y, d = isqrt(dx * dx + dy * dy);
    if (d < RANGE - (good ? 20 : 40) || (t->bonk && d < RANGE)) { // near enough: turn to it and throw
        int to = iatan(dy, dx), want = ((to + 16) & 255) / 32;
        if (!good) want = (want + (luck(m, p, 80, now) < (few ? 8u : 20u) ? luck(m, p, 81, now) & 1 ? 1 : 7 : 0)) & 7; // looks the wrong way
        if (u->dir != want) return keys[want];
        if (!good && luck(m, p, 82, m->tick / 8) < (few ? 15u : 30u + LAZY_DAWDLE * (unsigned)lazy)) return 0; // dawdles
        return BTN_A;
    }
    // walk out to meet it, between it and the snowman
    int sx = tx - g->sx, sy = ty - g->sy, ds = isqrt(sx * sx + sy * sy) + 1, r = clampi(ds - 60, 30, 400);
    return go(g->sx + sx * r / ds - x, g->sy + sy * r / ds - y);
}
static int cpu(const void *state, const Match *m, int p) {
    const Defense *g = state;
    if (g->ending) return 0;
    if ((m->tick + p * 3) % 8) return m->held[p]; // it looks again a few times a second and holds its buttons until then
    if (luck(m, p, 1, m->tick / 8) < 10u + LAZY_LOOK * (unsigned)clampi(crowd(m) - 4, 0, 6)) return 0; // a moment of not looking (more often in a big crowd)
    return defend(g, m, p, 0);
}
static int demo(const void *state, const Match *m, int p, int line) {
    const Defense *g = state;
    if (g->ending) return 0;
    if (line == 0 && p == 0) { // walks a little square
        static const uint8_t square[4] = { BTN_RIGHT, BTN_DOWN, BTN_LEFT, BTN_UP };
        return square[m->tick / 30 & 3];
    }
    if ((m->tick + p * 3) % 6) return m->held[p];
    return defend(g, m, p, 1);
}

static const Endless forever = { "Stop wave after wave!", { "+: Walk to the yetis", "A: Throw. Hold A: keep throwing", "Every 3rd wave: +1 heart!" }, "waves", 1, 0 };
const GameDef game_defense = { "Snowman Defense", "Keep the snowman standing!", { "+: Walk to the yetis", "A: Throw. Hold A: keep throwing", "5 waves. Keep its 5 hearts!" },
                             10, 1, SONG_CATCH, GAME(Defense), start, step, draw, TEAMS_NO, icon, demo, cpu, &forever, .unused = BTN_B, .own = "hits" };
