// Cookie Kitchen (together): a calm kitchen for up to 10 cooks. Take dough from a bowl, cut it on a board (A three
// times), put it in an oven (it bakes by itself, and if it stays in too long it burns: a burnt cookie just goes in the
// bin, nothing catches fire), ice it in the color on the order and hand it in at the window. B is a short dash (then a
// little rest). Orders come slowly and never run out of time: the first half minute only white, then red, then green too.
// 2:30 to make as many as you can. The kitchen gets bigger with more people (more ovens, boards and bowls), and the camera
// follows you. Every game is one of three kitchens, picked at random, a step harder each (decision 0132):
//   1. Star Cookies: as above.
//   2. Gingerbread: some orders are gingerbread men. Take dough, A at a ginger jar, then cut, bake and ice as usual.
//   3. Two Rooms: gingerbread too, and a counter splits the kitchen. Dough, ginger and boards are on the left, ovens,
//      icing and the window on the right, and the cooks start half on each side: hand things over the middle counter.
// The stars to reach are lower in the harder kitchens. A second A within 0.4 s on the spot where you just put something
// down (or took it) does nothing, so mashing A never takes a cookie straight back out of the oven.
// CPU cooks stand around more with more people (0137), so one person with CPUs doesn't always get 3 stars (measured with a
// weak player and CPUs: 3 stars in about 55-90% of games with 3 to 10 people, was 85-100%). The star goals are the same.
#include "../park.h"

enum { CELL = 16, MW = 25, MH = 13, TICKETS = 6, FXS = 8, NOBODY = -1, SIZES = 4 };
enum { WALK = 288, TIME = 150 * 60, BAKE = 300, BURN = 600, WARN = 180, CHOPS = 3, TOP = 34, HW = 5, HH = 4, NEAR = 9 * ONE, SAY = 150 };
enum { SLIP = 3 }; // pixels a cook walking straight into a corner may slip round it
enum { DASH = 10, REST = 30, RUSH = WALK * 5 / 2, NAME = 210, SWAP = 24 }; // a dash: 10 frames at 2.5 times walking, then 30 frames before the next. NAME: how long the kitchen's name shows
enum { NONE, DOUGH, CUT, BAKED, BURNT, ICED }; // what a cook holds or a counter has. ICED has a color: 0 white, 1 red, 2 green
enum { STARS, GINGER, SPLIT };                 // the three kitchens
enum { HINT_NONE, HINT_NEXT, HINT_ORDER, HINT_TAKEN, HINT_DONE, HINT_JAR };

typedef struct { uint8_t kind, color, ginger, pad; int16_t t; } Item; // ginger: a gingerbread man. t: chops on a board, or how long it has been in the oven. pad: in an oven, 1 + the seat of the cook who put it in
typedef struct {
    int32_t x, y;               // the middle of the feet
    int8_t dir, walking;        // dir 0 right, 1 down, 2 left, 3 up
    int16_t act;                // the tick of the last thing done with A
    Item hold;
    int16_t hint, hint_at, made, dash_at; // dash_at: the tick the last dash began
    int16_t swap_at; uint8_t swap_x, swap_y; // when and where you last put something down or took it: a quick second A there does nothing,
} Cook;                                      // so mashing A doesn't take a cookie straight back out of the oven
typedef struct { uint8_t color, ginger; int16_t at; } Order;
typedef struct { int16_t x, y, at, kind; } Fx;
typedef struct {
    Cook cook[MAXP];
    Item cell[MH][MW];          // what lies on each counter, board, oven
    Order order[TICKETS];
    Fx fx[FXS];
    int16_t kind, map, w, h, mid, orders, wait, done, next_fx, burnt; // kind: STARS, GINGER or SPLIT. mid: the middle counter's column in Two Rooms, else 0. burnt: cookies that burnt, for the results (0140)
} Kitchen;

// ---- the kitchens: # counter, . floor, d dough, g ginger jar, c cutting board, o oven, 1 2 3 icing (white, red, green), w window, t bin,
// p the middle counter in Two Rooms. Each kitchen comes in four sizes: 2 to 4 people, 5 and 6, 7 and 8, 9 and 10
static const char *const maps[3 * SIZES][MH] = {
    { "##o#o#o###ww###", // Star Cookies
      "d.............1",
      "d.............2",
      "#.............3",
      "c....#####....#",
      "c.............#",
      "#.............#",
      "#.............t",
      "###############" },
    { "##o#o#o#o###ww#####",
      "d.................1",
      "d.................2",
      "#.................3",
      "c.....###.###.....#",
      "c.................t",
      "t.....###.###.....#",
      "c.................1",
      "d.................2",
      "d.................3",
      "###o#o#o####ww#####" },
    { "##o#o#o#o####ww#######",
      "d....................1",
      "d....................2",
      "#....................3",
      "c.....####..####.....#",
      "c....................#",
      "t....................t",
      "c.....####..####.....#",
      "c....................1",
      "d....................2",
      "d....................3",
      "###o#o#o#o####ww######" },
    { "##o#o#o#o#o####ww########",
      "d.......................1",
      "d.......................2",
      "#.......................3",
      "c......####...####......#",
      "c.......................#",
      "t.......................t",
      "c......####...####......#",
      "c.......................#",
      "#.......................1",
      "d.......................2",
      "d.......................3",
      "###o#o#o#o#o####ww#######" },
    { "##o#o#o###ww###", // Gingerbread: the same with ginger jars
      "d.............1",
      "d.............2",
      "g.............3",
      "c....#####....#",
      "c.............#",
      "g.............#",
      "#.............t",
      "###############" },
    { "##o#o#o#o###ww#####",
      "d.................1",
      "d.................2",
      "g.................3",
      "c.....###.###.....#",
      "c.................t",
      "t.....###.###.....#",
      "c.................1",
      "d.................2",
      "d.................3",
      "#g#o#o#o####ww#####" },
    { "##o#o#o#o####ww#######",
      "d....................1",
      "d....................2",
      "g....................3",
      "c.....####..####.....#",
      "c....................#",
      "t....................t",
      "c.....####..####.....#",
      "c....................1",
      "d....................2",
      "d....................3",
      "#g#o#o#o#o####ww######" },
    { "##o#o#o#o#o####ww########",
      "d.......................1",
      "d.......................2",
      "g.......................3",
      "c......####...####......#",
      "c.......................#",
      "t.......................t",
      "c......####...####......#",
      "c.......................#",
      "g.......................1",
      "d.......................2",
      "d.......................3",
      "#g#o#o#o#o#o####ww#######" },
    { "#d#g#d##o#o#ww#", // Two Rooms: dough, ginger and boards left; ovens, icing and the window right
      "c......p......1",
      "c......p......2",
      "#......p......3",
      "c......p......#",
      "#......p......#",
      "t......p......#",
      "#......p......t",
      "#########o#o###" },
    { "#d#g#d#d##o#o#o#ww#",
      "c........p........1",
      "c........p........2",
      "#........p........3",
      "c........p........#",
      "t........p........t",
      "c........p........#",
      "g........p........1",
      "c........p........2",
      "d........p........3",
      "###########o#o#o###" },
    { "#d#g#d#d###o#o#o#ww##",
      "c.........p.........1",
      "c.........p.........2",
      "#.........p.........3",
      "c.........p.........#",
      "g.........p.........#",
      "t.........p.........t",
      "c.........p.........#",
      "c.........p.........1",
      "#.........p.........2",
      "d.........p.........3",
      "#d#g#######o#o#o#o###" },
    { "#d#g#d#d#g###o#o#o#o#ww##",
      "c...........p...........1",
      "c...........p...........2",
      "#...........p...........3",
      "c...........p...........#",
      "g...........p...........#",
      "t...........p...........t",
      "c...........p...........#",
      "c...........p...........#",
      "#...........p...........1",
      "d...........p...........2",
      "d...........p...........3",
      "#d#g#########o#o#o#o#o###" },
};
static const uint8_t map_w[SIZES] = { 15, 19, 22, 25 }, map_h[SIZES] = { 9, 11, 12, 13 }, split_w[SIZES] = { 15, 19, 21, 25 }, split_mid[SIZES] = { 7, 9, 10, 12 };
static const char *const kitchen_names[3] = { "Kitchen 1: Star Cookies", "Kitchen 2: Gingerbread", "Kitchen 3: Two Rooms" };
static const char *const kitchen_tips[3] = { "Dough, cut, bake, ice, hand in", "Gingerbread: dough + a ginger jar", "Hand things over the middle!" };
static const int8_t step_x[4] = { 1, 0, -1, 0 }, step_y[4] = { 0, 1, 0, -1 };

static char at(const Kitchen *g, int cx, int cy) { return cx < 0 || cy < 0 || cx >= g->w || cy >= g->h ? '#' : maps[g->map][cy][cx]; }
static int floor_at(const Kitchen *g, int cx, int cy) { return at(g, cx, cy) == '.'; }
static int holds(char k) { return k == '#' || k == 'c' || k == 'o' || k == 'p'; } // places where something can lie
static int open_px(const Kitchen *g, int x, int y) { // the feet are all on the floor
    return x >= HW && y >= HH && floor_at(g, (x - HW) / CELL, (y - HH) / CELL) && floor_at(g, (x + HW - 1) / CELL, (y - HH) / CELL)
        && floor_at(g, (x - HW) / CELL, (y + HH - 1) / CELL) && floor_at(g, (x + HW - 1) / CELL, (y + HH - 1) / CELL);
}
static int side_of(const Kitchen *g, const Cook *c) { return g->mid && c->x / ONE / CELL > g->mid; } // Two Rooms: 0 left, 1 right
static int my_part(const Kitchen *g, int side, int kind) { // can this side of the kitchen do the next step for it? Otherwise: over the middle
    if (!g->mid || kind == BURNT) return 1;            // both rooms have a bin
    return side ? kind != DOUGH : kind == DOUGH;
}
static int cap(const Match *m) { // orders at once: one more spot opens every 15 seconds, up to a top that grows with the cooks
    int n = m->players, top = n <= 2 ? 2 : n <= 4 ? 3 : n <= 6 ? 4 : n <= 8 ? 5 : 6;
    int now = 3 + m->tick / 900;
    return now < top ? now : top;
}
static int goal(const Kitchen *k, const Match *m, int star) { // cookies for 1, 2 and 3 stars
    // More cooks make more cookies, so the orders to fill grow with them (0130: 10 people find it as hard as 2). Star
    // Cookies is as in version 13. Gingerbread takes a step more and Two Rooms a hand-over (and with few people each
    // side waits for the other), so they ask for less: bot teams reach each star about as often as in Star Cookies
    static const uint8_t g[3][11][3] = {
        { { 3, 6, 9 }, { 3, 6, 9 }, { 5, 9, 14 }, { 8, 12, 16 }, { 10, 14, 19 }, { 11, 15, 19 }, { 13, 16, 20 }, { 15, 18, 22 }, { 16, 19, 23 }, { 16, 19, 23 }, { 17, 20, 24 } },
        { { 3, 6, 9 }, { 3, 6, 9 }, { 3, 6, 11 }, { 5, 10, 14 }, { 7, 11, 17 }, { 10, 14, 18 }, { 12, 15, 19 }, { 14, 17, 21 }, { 15, 18, 22 }, { 15, 18, 22 }, { 16, 19, 23 } },
        { { 2, 4, 7 }, { 2, 4, 7 }, { 2, 4, 7 }, { 3, 6, 10 }, { 4, 7, 12 }, { 7, 11, 17 }, { 7, 11, 17 }, { 10, 15, 20 }, { 10, 15, 20 }, { 12, 17, 22 }, { 12, 17, 23 } } };
    return g[clampi(k->kind, 0, 2)][clampi(m->players, 0, 10)][star];
}
static int colors_now(const Match *m) { return m->tick < 1800 ? 1 : m->tick < 4200 ? 2 : 3; }
static void target(const Cook *c, int *tx, int *ty) { // the cell in front of you
    *tx = c->x / ONE / CELL + step_x[c->dir]; *ty = c->y / ONE / CELL + step_y[c->dir];
}
static int ordered(const Kitchen *g, int color, int ginger) { for (int i = 0; i < g->orders; i++) if (g->order[i].color == color && g->order[i].ginger == ginger) return i; return -1; }

static void start(void *state, Match *m) {
    Kitchen *g = state;
    int n = m->players, seats[MAXP], k = 0, size = n <= 4 ? 0 : n <= 6 ? 1 : n <= 8 ? 2 : 3;
    g->kind = rnd(m, 3);
    g->map = g->kind * SIZES + size;
    g->w = g->kind == SPLIT ? split_w[size] : map_w[size]; g->h = map_h[size];
    g->mid = g->kind == SPLIT ? split_mid[size] : 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) seats[k++] = p;
    for (int i = k - 1; i > 0; i--) { int j = rnd(m, i + 1), s = seats[i]; seats[i] = seats[j]; seats[j] = s; }
    int row = g->h / 2 + (size == 0 && !g->mid);
    for (int i = 0; i < k; i++) {
        Cook *c = &g->cook[seats[i]];
        if (g->mid) { // half on each side, in the middle of their room
            int side = !(i & 1), in = (k + side) / 2, j = i / 2, middle = side ? (g->mid + g->w) * CELL / 2 : (g->mid + 1) * CELL / 2;
            c->x = (middle + (j * 2 - (in - 1)) * 9) * ONE;
        } else c->x = (g->w * CELL / 2 + (i * 2 - (k - 1)) * 9) * ONE;
        c->y = (row * CELL + 8) * ONE;
        c->dir = 3;
        c->act = -100; c->hint_at = -1000; c->dash_at = -100; c->swap_at = -100;
    }
    g->order[g->orders++] = (Order){ 0, 0, 0 };
    g->order[g->orders++] = (Order){ 0, g->kind != STARS, 0 }; // in the gingerbread kitchens, a gingerbread man right away
    g->wait = 240;
}

// ---- walking
static int try_x(const Kitchen *g, Cook *c, int dx) { if (!dx || !open_px(g, (c->x + dx) / ONE, c->y / ONE)) return 0; c->x += dx; return 1; }
static int try_y(const Kitchen *g, Cook *c, int dy) { if (!dy || !open_px(g, c->x / ONE, (c->y + dy) / ONE)) return 0; c->y += dy; return 1; }
static int walk(const Kitchen *g, Cook *c, int dx, int dy) {
    int moved = try_x(g, c, dx) | try_y(g, c, dy);
    if (moved || (dx != 0) == (dy != 0)) return moved;
    int x = c->x / ONE, y = c->y / ONE, sx = dx > 0 ? 1 : dx < 0 ? -1 : 0, sy = dy > 0 ? 1 : dy < 0 ? -1 : 0;
    // Blocked means you stop (0134): only a cook who is caught by the very edge of a corner, at most SLIP pixels, slips
    // round it, so a gap or a doorway is still easy to walk into. It was 7 pixels, nearly the whole cook, which slid you along counters
    for (int s = 1; s <= SLIP; s++) for (int k = -1; k <= 1; k += 2) {
        if (dx && open_px(g, x, y + k * s) && open_px(g, x + sx, y + k * s)) return try_y(g, c, k * abs(dx));
        if (dy && open_px(g, x + k * s, y) && open_px(g, x + k * s, y + sy)) return try_x(g, c, k * abs(dy));
    }
    return 0;
}

static void say(Kitchen *g, const Match *m, int p, int hint) { g->cook[p].hint = hint; g->cook[p].hint_at = m->tick; }
static void effect(Kitchen *g, const Match *m, int x, int y, int kind) { g->fx[g->next_fx] = (Fx){ x, y, m->tick + 1, kind }; g->next_fx = (g->next_fx + 1) % FXS; }

static void swapped(Cook *c, const Match *m, int x, int y) { c->swap_at = m->tick; c->swap_x = x; c->swap_y = y; }

// ---- A: take, put down, cut, add ginger, ice, hand in
static void use(Kitchen *g, Match *m, int p) {
    Cook *c = &g->cook[p];
    Item *h = &c->hold;
    int tx, ty;
    target(c, &tx, &ty);
    char k = at(g, tx, ty);
    if (k == '.' || tx < 0 || ty < 0 || tx >= g->w || ty >= g->h) return;
    Item *on = &g->cell[ty][tx];
    int again = m->tick - c->swap_at < SWAP && c->swap_x == tx && c->swap_y == ty;
    c->act = m->tick;
    if (!h->kind) {
        if (k == 'd') { *h = (Item){ DOUGH, 0, 0, 0, 0 }; sfx(m, SFX_SELECT, p); say(g, m, p, HINT_NEXT); }
        else if (k == 'g') { say(g, m, p, HINT_JAR); c->act = -100; }
        else if (k == 'c' && on->kind == DOUGH) {
            if (++on->t >= CHOPS) { on->kind = CUT; on->t = 0; sfx(m, SFX_HB_GOOD, p); }
            else sfx(m, SFX_CHOMP, p);
        } else if (on->kind && again) c->act = -100;
        else if (on->kind) { *h = *on; *on = (Item){ 0 }; sfx(m, SFX_SELECT, p); say(g, m, p, HINT_NEXT); swapped(c, m, tx, ty); }
        else c->act = -100;
        return;
    }
    if (k == 't') { *h = (Item){ 0 }; sfx(m, SFX_LAND, p); return; } // a soft thud: binning is not a mistake
    if (k == 'g') {
        if (h->kind == DOUGH && !h->ginger) { h->ginger = 1; sfx(m, SFX_POINT, p); say(g, m, p, HINT_NEXT); }
        else { say(g, m, p, HINT_JAR); c->act = -100; }
        return;
    }
    if (k == 'w') {
        int i = h->kind == ICED ? ordered(g, h->color, h->ginger) : -1;
        if (i < 0) { say(g, m, p, h->kind == ICED ? HINT_ORDER : HINT_NEXT); sfx(m, SFX_ORDER_FAIL, p); c->act = -100; return; }
        for (; i < g->orders - 1; i++) g->order[i] = g->order[i + 1];
        g->orders--;
        g->done++; c->made++;
        m->own[p] = c->made; // each cook's cookies served, for the results (0140)
        *h = (Item){ 0 };
        effect(g, m, tx * CELL + 8, ty * CELL, 0);
        sfx(m, SFX_ORDER_OK, EVERYONE);
        if (g->done == goal(g, m, 0) || g->done == goal(g, m, 1) || g->done == goal(g, m, 2)) sfx(m, SFX_CHEER, EVERYONE);
        return;
    }
    if (k >= '1' && k <= '3') {
        if (h->kind == BAKED) { h->kind = ICED; h->color = k - '1'; sfx(m, SFX_POINT, p); say(g, m, p, HINT_NEXT); }
        else if (h->kind == ICED) { h->color = k - '1'; sfx(m, SFX_POINT, p); } // another color: just ice it again
        else { say(g, m, p, HINT_NEXT); c->act = -100; }
        return;
    }
    if (holds(k)) {
        if (again) { c->act = -100; return; }
        if (on->kind) { say(g, m, p, HINT_TAKEN); c->act = -100; return; }
        if ((k == 'c' && h->kind != DOUGH) || (k == 'o' && h->kind != CUT)) { say(g, m, p, HINT_NEXT); c->act = -100; return; }
        *on = *h; on->t = 0; on->pad = p + 1; // pad: who put it there, so only they hear the oven
        *h = (Item){ 0 };
        sfx(m, k == 'o' ? SFX_DOOR : SFX_LAND, p);
        swapped(c, m, tx, ty);
        return;
    }
    c->act = -100;
}

static void step(void *state, Match *m) {
    Kitchen *g = state;
    for (int p = 0; p < MAXP; p++) {
        Cook *c = &g->cook[p];
        if (!m->here[p]) { c->hold = (Item){ 0 }; continue; }
        int b = m->held[p], dx = !!(b & BTN_RIGHT) - !!(b & BTN_LEFT), dy = !!(b & BTN_DOWN) - !!(b & BTN_UP);
        if (dx && !dy) c->dir = dx > 0 ? 0 : 2;
        else if (dy && !dx) c->dir = dy > 0 ? 1 : 3;
        else if (dx && dy && !(c->dir == (dx > 0 ? 0 : 2) || c->dir == (dy > 0 ? 1 : 3))) c->dir = dx > 0 ? 0 : 2;
        if ((m->pressed[p] & BTN_B) && m->tick - c->dash_at >= DASH + REST) { c->dash_at = m->tick; sfx(m, SFX_WHOOSH, p); }
        int dashing = m->tick - c->dash_at < DASH;
        if (dashing && !dx && !dy) { dx = step_x[c->dir]; dy = step_y[c->dir]; } // a dash without a direction goes where you face
        int fast = dashing ? RUSH : WALK, speed = dx && dy ? fast * 181 / 256 : fast;
        c->walking = walk(g, c, dx * speed, dy * speed);
        if (m->pressed[p] & BTN_A) use(g, m, p);
    }
    for (int a = 0; a < MAXP; a++) for (int b = a + 1; b < MAXP; b++) { // cooks don't stand inside each other: they nudge apart, slowly
        if (!m->here[a] || !m->here[b]) continue;
        Cook *A = &g->cook[a], *B = &g->cook[b];
        int dx = B->x - A->x, dy = B->y - A->y;
        if (abs(dx) >= NEAR || abs(dy) >= NEAR) continue;
        int d = isqrt((int64_t)dx * dx + (int64_t)dy * dy);
        if (d >= NEAR) continue;
        int ux = d ? dx * 64 / d : 64, uy = d ? dy * 64 / d : 0, push = (NEAR - d) / 4 + 16; // ux, uy: a direction, 64 long
        try_x(g, A, -ux * push / 64); try_y(g, A, -uy * push / 64);
        try_x(g, B, ux * push / 64); try_y(g, B, uy * push / 64);
    }
    for (int y = 0; y < g->h; y++) for (int x = 0; x < g->w; x++) { // the ovens
        Item *o = &g->cell[y][x];
        if (at(g, x, y) != 'o' || !o->kind || o->kind == BURNT) continue;
        o->t++;
        int cook = o->pad && m->here[o->pad - 1] ? o->pad - 1 : -1; // "ready" and "burnt" only for the cook who put it in
        if (o->kind == CUT && o->t >= BAKE) { o->kind = BAKED; if (cook >= 0) sfx(m, SFX_GLINT, cook); }
        else if (o->kind == BAKED && o->t >= BAKE + BURN) { o->kind = BURNT; g->burnt++; if (cook >= 0) sfx(m, SFX_MISS, cook); effect(g, m, x * CELL + 8, y * CELL, 1); }
    }
    if (g->orders < cap(m) && --g->wait <= 0) { // a new order, now and then. In the gingerbread kitchens 2 in 5 are gingerbread men
        int color = rnd(m, colors_now(m)), ginger = g->kind != STARS && rnd(m, 5) < 2;
        g->order[g->orders++] = (Order){ color, ginger, m->tick };
        g->wait = (300 - m->tick * 100 / TIME) * 4 / (m->players + 2); // more cooks, more orders
        sfx(m, SFX_BELLS, EVERYONE);
    }
    m->stars = g->done >= goal(g, m, 2) ? 3 : g->done >= goal(g, m, 1) ? 2 : g->done >= goal(g, m, 0);
    if (m->tick + 1 >= TIME) m->over = 1;
}

// ---- drawing
static unsigned hash(int x, int y) { unsigned h = x * 374761393u + y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static const uint16_t icing[3] = { RGB(248, 248, 248), RGB(232, 48, 48), RGB(48, 168, 72) };
static void cookie(int kind, int color, int ginger, int cx, int cy) { // a star cookie or a gingerbread man, 11 pixels
    static const char *const man[11] = {
        "....EEE....",
        "...EFFFE...",
        "...EIFIE...",
        "....EFE....",
        ".EEEFFFEEE.",
        "EFIFFIFFIFE",
        ".EEEFIFEEE.",
        "...EFFFE...",
        "..EFFEFFE..",
        "..EIE.EIE..",
        "..EE...EE.." };
    static const char *const star[11] = {
        ".....E.....",
        "....EFE....",
        "....EIE....",
        "EEEEFIFEEEE",
        "EFIIIIIIIFE",
        ".EFIIIIIFE.",
        "..EFIIIFE..",
        "..EIIFIIE..",
        ".EIIFEFIIE.",
        ".EFE...EFE.",
        ".EE.....EE." };
    const char *const *shape = ginger ? man : star;
    char rows[11][12];
    const char *ptr[11];
    char e = kind == CUT ? ginger ? 'N' : 't' : kind == BURNT ? 'k' : 'n', f = kind == CUT ? ginger ? 't' : 'T' : kind == BURNT ? 'n' : ginger ? 'o' : 'N',
         i = kind == ICED ? "wRG"[color % 3] : f;
    for (int y = 0; y < 11; y++) {
        for (int x = 0; x < 12; x++) { char s = shape[y][x]; rows[y][x] = s == 'E' ? e : s == 'F' ? f : s == 'I' ? i : s; }
        ptr[y] = rows[y];
    }
    art(ptr, 11, cx, cy, 0);
}
static void dough(int cx, int cy, int t, int ginger) { // a ball of dough, flatter with every chop. Gingerbread dough is brown
    disc(cx, cy + 1, 5 + t, 4 - t / 2, ginger ? RGB(104, 52, 24) : RGB(152, 88, 40)); disc(cx, cy, 5 + t, 4 - t / 2, ginger ? RGB(192, 120, 64) : RGB(240, 208, 160));
    rect(cx - 2, cy - 2 + t / 2, 2, 1, ginger ? RGB(232, 176, 120) : RGB(255, 248, 232));
}
static void item(const Item *it, int cx, int cy) {
    if (it->kind == DOUGH) dough(cx, cy, it->t, it->ginger);
    else if (it->kind) cookie(it->kind, it->color, it->ginger, cx, cy);
}
static void counter(int x, int y) {
    rect(x, y, CELL, CELL, RGB(128, 72, 40)); rect(x, y, CELL, 12, RGB(208, 156, 100)); rect(x, y, CELL, 1, RGB(236, 196, 140));
    rect(x + 15, y + 1, 1, 11, RGB(184, 132, 80)); rect(x, y + 12, CELL, 1, RGB(96, 52, 28));
}
static void draw_cell(const Kitchen *g, const Match *m, int cx, int cy, int x, int y) {
    char k = at(g, cx, cy);
    const Item *it = &g->cell[cy][cx];
    int now = m->tick;
    if (k == '.') { rect(x, y, CELL, CELL, (cx + cy) & 1 ? RGB(224, 208, 184) : RGB(240, 230, 210)); return; }
    if (k == 'o') { // an oven: the window glows while it bakes
        rect(x, y, CELL, CELL, RGB(40, 40, 56)); rect(x + 1, y, 14, 15, RGB(88, 92, 112)); rect(x + 1, y, 14, 1, RGB(144, 148, 168));
        rect(x + 3, y + 5, 10, 8, RGB(32, 24, 40));
        int glow = it->kind == CUT || it->kind == BAKED;
        if (glow) rect(x + 4, y + 6, 8, 6, it->kind == BAKED ? RGB(248, 200, 72) : now / 8 & 1 ? RGB(240, 120, 32) : RGB(216, 96, 24));
        if (it->kind) cookie(it->kind, it->color, it->ginger, x + 8, y + 9);
        rect(x + 2, y + 2, 12, 2, RGB(32, 24, 40));
        if (it->kind == CUT) rect(x + 2, y + 2, 12 * it->t / BAKE, 2, RGB(248, 160, 48)); // how far it is
        else if (it->kind == BAKED) rect(x + 2, y + 2, 12, 2, it->t >= BAKE + BURN - WARN && now / 6 & 1 ? RGB(232, 48, 48) : RGB(72, 216, 96));
        if (it->kind == BAKED && it->t >= BAKE + BURN - WARN && now / 6 & 1) frame(x, y, CELL, CELL, RGB(232, 48, 48));
        if (it->kind == BURNT) for (int i = 0; i < 2; i++) { int f = (now / 6 + i * 9) % 18; sprite(&art_puff, f / 6, x + 5 + i * 6, y - 1 - f / 2, 0); } // smoke, no fire
        return;
    }
    if (k == 'w') { // the window out to the snowy night, with a bell
        rect(x, y, CELL, CELL, RGB(152, 40, 48)); rect(x + 2, y + 1, 12, 10, RGB(24, 40, 96));
        for (int i = 0; i < 3; i++) rect(x + 3 + (int)(hash(cx * 3 + i, 1) % 10), y + 2 + (int)(hash(cx, i) + now / 20) % 8, 1, 1, RGB(248, 248, 248));
        rect(x, y + 11, CELL, 5, RGB(208, 156, 100)); rect(x, y + 11, CELL, 1, RGB(236, 196, 140)); rect(x, y + 15, CELL, 1, RGB(96, 52, 28));
        if (!(cx & 1) || at(g, cx - 1, cy) != 'w') { static const char *const bell[] = { "..y..", ".yYy.", ".YYY.", "yYYYy", "..n.." }; art(bell, 5, x + (at(g, cx - 1, cy) == 'w' ? 0 : 8), y + 4, 0); }
        return;
    }
    if (k == 'p') { // the middle counter in Two Rooms: a light stone top you reach from both sides
        rect(x, y, CELL, CELL, RGB(96, 100, 120)); rect(x, y, CELL, 12, RGB(208, 212, 224)); rect(x, y, CELL, 1, RGB(240, 240, 248)); rect(x, y + 12, CELL, 1, RGB(64, 68, 88));
        rect(x, y, 1, 12, RGB(168, 172, 192)); rect(x + 15, y, 1, 12, RGB(168, 172, 192));
        if (!it->kind) { rect(x + 3, y + 6, 10, 1, RGB(160, 164, 184)); rect(x + 4, y + 5, 1, 3, RGB(160, 164, 184)); rect(x + 11, y + 5, 1, 3, RGB(160, 164, 184)); } // a two-way arrow
        else item(it, x + 8, y + 6);
        return;
    }
    counter(x, y);
    if (k == 'g') { // a jar of ginger
        rect(x + 4, y + 2, 8, 10, RGB(64, 72, 88)); rect(x + 5, y + 3, 6, 8, RGB(200, 216, 232)); rect(x + 5, y + 6, 6, 5, RGB(176, 96, 40));
        rect(x + 4, y + 1, 8, 2, RGB(232, 48, 48)); rect(x + 6, y + 7, 4, 2, RGB(248, 224, 160));
    } else if (k == 'd') { // a bowl of dough
        disc(x + 8, y + 7, 7, 5, RGB(96, 104, 120)); disc(x + 8, y + 6, 6, 4, RGB(176, 184, 200));
        disc(x + 6, y + 5, 3, 2, RGB(240, 208, 160)); disc(x + 10, y + 6, 3, 2, RGB(232, 196, 144)); rect(x + 5, y + 4, 2, 1, RGB(255, 248, 232));
    } else if (k == 'c') { // a cutting board, with the star cutter while it's empty
        rect(x + 1, y + 2, 14, 9, RGB(152, 96, 48)); rect(x + 2, y + 2, 12, 8, RGB(232, 196, 136));
        if (!it->kind) { static const char *const star[] = { "..R..", "RRRRR", ".RRR.", "R...R" }; art(star, 4, x + 8, y + 6, 0); }
        if (it->kind == DOUGH) for (int i = 0; i < CHOPS; i++) rect(x + 3 + i * 4, y + 12, 3, 2, i < it->t ? RGB(72, 216, 96) : RGB(64, 40, 24)); // chops so far
    } else if (k >= '1' && k <= '3') { // a bowl of icing
        disc(x + 8, y + 7, 7, 5, RGB(24, 48, 128)); disc(x + 8, y + 6, 6, 4, RGB(64, 120, 240)); disc(x + 8, y + 6, 4, 3, icing[k - '1']);
        rect(x + 11, y + 1, 1, 5, RGB(176, 184, 200));
    } else if (k == 't') { // the bin
        rect(x + 3, y + 3, 10, 9, RGB(64, 72, 88)); rect(x + 4, y + 3, 8, 8, RGB(128, 136, 152)); rect(x + 2, y + 1, 12, 3, RGB(88, 96, 112));
        rect(x + 6, y, 4, 1, RGB(88, 96, 112)); rect(x + 6, y + 5, 1, 5, RGB(96, 104, 120)); rect(x + 9, y + 5, 1, 5, RGB(96, 104, 120));
    }
    if (holds(k) && k != 'o' && it->kind) item(it, x + 8, y + 6);
}

static void pointer(int x, int y, int angle, int color) { // a small arrow
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 8; i++) { int r = (7 - i) / 2 + !pass; disc(x + icos(angle) * i / 256, y + isin(angle) * i / 256, r, r, pass ? color : RGB(32, 24, 40)); }
}
static int visible(int x, int y) { return x > -4 && x < GW + 4 && y > TOP + 4 && y < GH + 8; }
static void draw_badges(const Kitchen *g, const Match *m, int see, int ox, int oy) { // people outside the picture: a face at the edge, pointing at them
    int bx[5], by[5], n = 0, tried = see >= 0 ? 1 << see : 0;
    while (n < 5) {
        int best = NOBODY, near = 1 << 30, clear = 1;
        for (int p = 0; p < MAXP; p++) {
            int px = ox + g->cook[p].x / ONE, py = oy + g->cook[p].y / ONE - 6, d = (px - 120) * (px - 120) + (py - 107) * (py - 107);
            if (tried >> p & 1 || !m->here[p] || visible(px, py) || d > near) continue;
            best = p; near = d;
        }
        if (best < 0) return;
        tried |= 1 << best;
        int px = ox + g->cook[best].x / ONE, py = oy + g->cook[best].y / ONE - 6, x = clampi(px, 13, GW - 14), y = clampi(py, TOP + 13, GH - 14), a = iatan(py - y, px - x);
        for (int i = 0; i < n; i++) if (abs(bx[i] - x) < 19 && abs(by[i] - y) < 19) clear = 0;
        if (!clear) continue;
        bx[n] = x; by[n++] = y;
        pointer(x + icos(a) * 6 / 256, y + isin(a) * 6 / 256, a, color_of(m, best));
        disc(x, y, 9, 9, RGB(32, 24, 40)); disc(x, y, 8, 8, color_of(m, best));
        Sheet head = art_mini[m->who[best]];
        head.h = 11;
        sprite(&head, 0, x, y, 0);
        if (g->cook[best].hold.kind) item(&g->cook[best].hold, x + 7, y + 6); // and what they carry
    }
}
static int gingerbread_ordered(const Kitchen *g) { for (int i = 0; i < g->orders; i++) if (g->order[i].ginger) return 1; return 0; }
static int wants(char k, const Item *h, const Item *on, const Kitchen *g) { // is this a place for what you hold?
    switch (h->kind) {
    case DOUGH: return (k == 'c' && !on->kind) || (k == 'g' && !h->ginger && gingerbread_ordered(g));
    case CUT: return k == 'o' && !on->kind;
    case BAKED: return k >= '1' && k <= '3' && ordered(g, k - '1', h->ginger) >= 0;
    case ICED: return k == 'w';
    case BURNT: return k == 't';
    }
    return 0;
}
static void news(int y, const char *t, int ink) {
    int w = text_width(t) + 12;
    shade(120 - w / 2, y - 6, w, 13, RGB(32, 16, 24), 22);
    text(120, y, t, ink);
}
static void ticket(const Order *o, int x, int y, int now) {
    int drop = clampi(14 - (now - o->at), 0, 14);
    y -= drop;
    rect(x, y, 22, 18, RGB(64, 32, 16)); rect(x + 1, y, 20, 17, RGB(176, 200, 232)); rect(x + 1, y + 15, 20, 2, RGB(136, 160, 208));
    rect(x + 10, y - 1, 2, 2, RGB(232, 48, 48)); // a pin
    cookie(ICED, o->color, o->ginger, x + 11, y + 7);
}

static void draw(const void *state, const Match *m, int me) {
    const Kitchen *g = state;
    char t[48];
    int now = m->tick;
    if (me >= 0 && !m->here[me]) me = -1;
    const Cook *my = me >= 0 ? &g->cook[me] : 0;
    // the camera: you, or the middle of everyone
    int fx = 0, fy = 0, k = 0, mw = g->w * CELL, mh = g->h * CELL, view = GH - TOP;
    if (my) { fx = my->x / ONE; fy = my->y / ONE; }
    else { for (int p = 0; p < MAXP; p++) if (m->here[p]) { fx += g->cook[p].x / ONE; fy += g->cook[p].y / ONE; k++; } if (k) { fx /= k; fy /= k; } else { fx = mw / 2; fy = mh / 2; } }
    int ox = mw <= GW ? (GW - mw) / 2 : clampi(120 - fx, GW - mw, 0), oy = mh <= view ? TOP + (view - mh + 1) / 2 : clampi(TOP + view / 2 - fy, GH - mh, TOP);

    fill(RGB(56, 96, 72)); // the walls: green with stripes
    for (int x = ((ox % 12) + 12) % 12 - 12; x < GW; x += 12) rect(x, TOP, 3, GH - TOP, RGB(48, 84, 64));
    for (int cy = 0; cy < g->h; cy++) for (int cx = 0; cx < g->w; cx++) {
        int x = ox + cx * CELL, y = oy + cy * CELL;
        if (x > -CELL && x < GW && y > TOP - CELL && y < GH) draw_cell(g, m, cx, cy, x, y);
    }
    // where your A goes, and where what you carry should go
    if (my) {
        int tx, ty;
        target(my, &tx, &ty);
        char c = at(g, tx, ty);
        if (c != '.' && tx >= 0 && ty >= 0 && tx < g->w && ty < g->h) { int x = ox + tx * CELL, y = oy + ty * CELL, col = color_of(m, me); frame(x, y, CELL, CELL, col); frame(x + 1, y + 1, CELL - 2, CELL - 2, now / 10 & 1 ? col : RGB(32, 24, 40)); }
        if (my->hold.kind) {
            int best = -1, bd = 1 << 30, bx = 0, by = 0, any = 0, side = side_of(g, my), over = !my_part(g, side, my->hold.kind);
            for (int cy = 0; cy < g->h; cy++) for (int cx = 0; cx < g->w; cx++) {
                char kc = at(g, cx, cy);
                if (over ? kc != 'p' || g->cell[cy][cx].kind : !wants(kc, &my->hold, &g->cell[cy][cx], g) || (g->mid && (cx > g->mid) != side)) continue; // Two Rooms: on your side, or over the middle
                int x = ox + cx * CELL + 8, y = oy + cy * CELL + 8, d = (x - 120) * (x - 120) + (y - 107) * (y - 107);
                if (x > 0 && x < GW && y > TOP && y < GH) { any = 1; if (now / 16 & 1) { frame(x - 8, y - 8, CELL, CELL, RGB(248, 224, 48)); } } // places on screen blink
                else if (d < bd) { bd = d; best = 1; bx = x; by = y; }
            }
            if (!any && best >= 0) { // none on screen: an arrow at the edge
                int x = clampi(bx, 10, GW - 11), y = clampi(by, TOP + 10, GH - 11);
                pointer(x, y, iatan(by - y, bx - x), RGB(248, 224, 48));
            }
        }
    }
    if (now < NAME && !m->over) { // which kitchen this is: under the cooks, so you can see where you are
        news(96, kitchen_names[g->kind], WHITE);
        news(112, kitchen_tips[g->kind], YELLOW);
    }
    // the cooks, the far ones first
    int list[MAXP], n = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) list[n++] = p;
    for (int i = 1; i < n; i++) { int one = list[i], j = i; for (; j && g->cook[list[j - 1]].y > g->cook[one].y; j--) list[j] = list[j - 1]; list[j] = one; }
    for (int i = 0; i < n; i++) {
        int p = list[i], x = ox + g->cook[p].x / ONE, y = oy + g->cook[p].y / ONE;
        ellipse(x, y + 3, 7, 3, shade_of(m, p)); ellipse(x, y + 2, 7, 3, color_of(m, p));
    }
    for (int i = 0; i < n; i++) {
        int p = list[i];
        const Cook *c = &g->cook[p];
        int x = ox + c->x / ONE, y = oy + c->y / ONE - 6, side = c->dir == 0 || c->dir == 2, up = c->dir == 3, kind = side ? 2 : up;
        int f = (side ? MINI_SIDE : up ? MINI_UP : MINI_DOWN) + (c->walking ? walk_frame(now) : 0);
        if (now - c->act < 8) f = MINI_THROW + kind;
        if (now - c->dash_at < DASH + 6 && now - c->dash_at >= 0) { int a = now - c->dash_at; sprite(&art_puff, clampi(a / 4, 0, 2), x - step_x[c->dir] * (6 + a), y + 4, 0); } // dust behind a dash
        if (g->done >= goal(g, m, 2) && now - c->act > 60 && !c->walking) f = MINI_CHEER;
        sprite(&art_mini[m->who[p]], f, x, y, c->dir == 2);
        if (c->hold.kind) item(&c->hold, x + (side ? (c->dir ? -6 : 6) : 0), y - 11 + (c->walking && now / 8 & 1));
        if (p == me) sprite(&art_arrow, now / 16 & 1, x, clampi(y - (c->hold.kind ? 25 : 17), TOP + 8, GH), 0);
    }
    for (int i = 0; i < FXS; i++) { // +1 over the window, smoke from a burnt one
        const Fx *e = &g->fx[i];
        int ago = now + 1 - e->at;
        if (!e->at || ago < 0 || ago >= 50) continue;
        if (e->kind == 0) text(ox + e->x, oy + e->y - 6 - ago / 3, "+1", YELLOW);
        else if (ago < 18) sprite(&art_puff, ago / 6, ox + e->x, oy + e->y - ago / 2, 0);
    }
    draw_badges(g, m, me, ox, oy);

    // the top: cookies and stars, the time. Under it: the orders
    rect(0, 0, GW, 14, RGB(112, 24, 40)); rect(0, 13, GW, 1, RGB(232, 120, 112));
    int next = g->done >= goal(g, m, 1) ? goal(g, m, 2) : g->done >= goal(g, m, 0) ? goal(g, m, 1) : goal(g, m, 0);
    cookie(ICED, 0, 0, 9, 7);
    snprintf(t, sizeof t, "%d/%d", g->done, next);
    text_at(18, 8, t, g->done >= goal(g, m, 2) ? GREEN : WHITE);
    int stars_end = 24 + text_width(t) + 2 * 9 + 4; // the last star's right edge
    for (int i = 0; i < 3; i++) {
        static const char *const lit[] = { "...k...", "..kYk..", "kkkYkkk", "kYYYYYk", ".kYYYk.", "kYYkYYk", "kkk.kkk" }, *const off[] = { "...k...", "..kEk..", "kkkEkkk", "kEEEEEk", ".kEEEk.", "kEEkEEk", "kkk.kkk" };
        art(m->stars > i ? lit : off, 7, 24 + text_width(t) + i * 9, 7, 0);
    }
    int left = (TIME - now + 59) / 60;
    snprintf(t, sizeof t, "%d:%02d", left / 60, left % 60);
    int clock = 236 - text_width(t);
    text_at(clock, 8, t, left <= 10 ? left & 1 ? RED : YELLOW : WHITE);
    const char *top = now < 150 ? "Bake what they order!" : 0;
    if (!top && now >= 1800 && now < 1980) top = "Now red too!";
    if (!top && now >= 4200 && now < 4380) top = "Now green too!";
    if (top) text((stars_end + clock) / 2, 8, top, YELLOW); // between the stars and the clock
    rect(0, 14, GW, 20, RGB(96, 52, 28)); rect(0, 15, GW, 1, RGB(152, 96, 48)); rect(0, 33, GW, 1, RGB(64, 32, 16));
    int c = cap(m), w = c * 26 - 4;
    for (int i = 0; i < c; i++) {
        int x = 120 - w / 2 + i * 26;
        if (i < g->orders) ticket(&g->order[i], x, 15, now);
        else rect(x + 2, 22, 18, 4, RGB(80, 40, 20)); // an empty spot
    }

    // a line at the bottom: what to do with what you hold
    if (my && now - my->hint_at < SAY && !m->over) {
        const char *s = 0;
        const char *color = my->hold.color == 1 ? "red" : my->hold.color == 2 ? "green" : "white";
        if (my->hint == HINT_ORDER) { if (g->kind == STARS) snprintf(t, sizeof t, "Nobody wants %s now", color); else snprintf(t, sizeof t, "Nobody wants %s %s", color, my->hold.ginger ? "gingerbread" : "stars"); s = t; }
        else if (my->hint == HINT_TAKEN) s = "Something is there";
        else if (my->hint == HINT_JAR) s = "Ginger goes on plain dough";
        else if (!my_part(g, side_of(g, my), my->hold.kind)) s = "Hand it over the middle";
        else switch (my->hold.kind) {
            case DOUGH: s = g->kind == STARS || my->hold.ginger ? "Cut it on a board" : "Cut it, or add ginger first"; break;
            case CUT: s = "Bake it in an oven"; break;
            case BAKED: s = "Ice it: the color they want"; break;
            case ICED: s = "Hand it in at the window"; break;
            case BURNT: s = "Burnt! Into the bin"; break;
        }
        if (s) news(172, s, YELLOW);
    }
}

static void icon(int x, int y, int tick) { // a cook takes a star cookie out of a glowing oven and ices it red
    int t = tick % 80;
    rect(x, y, 48, 32, RGB(56, 96, 72));
    for (int i = 0; i < 4; i++) rect(x + 2 + i * 12, y, 3, 22, RGB(48, 84, 64));
    rect(x, y + 22, 48, 10, RGB(208, 156, 100)); rect(x, y + 22, 48, 1, RGB(236, 196, 140)); rect(x, y + 30, 48, 2, RGB(128, 72, 40));
    rect(x + 30, y + 4, 16, 18, RGB(40, 40, 56)); rect(x + 31, y + 4, 14, 17, RGB(88, 92, 112)); rect(x + 33, y + 10, 10, 8, RGB(32, 24, 40));
    rect(x + 34, y + 11, 8, 6, t / 8 & 1 ? RGB(240, 120, 32) : RGB(248, 160, 48)); rect(x + 32, y + 6, 12, 2, RGB(72, 216, 96));
    sprite(&art_mini[BO], t < 40 ? MINI_SIDE : MINI_THROW + 2, x + 13, y + 14, 0);
    cookie(t < 40 ? BAKED : ICED, 1, 0, x + 20, y + 9 - (t / 10 & 1));
    disc(x + 8, y + 26, 5, 3, RGB(64, 120, 240)); disc(x + 8, y + 25, 3, 2, RGB(232, 48, 48));
}

// ---- CPU cooks: a slow, friendly helper. It thinks now and then, stands around a little, and takes the nearest job
static unsigned luck(const Match *m, int p, unsigned what, unsigned when) { // 0 to 99
    unsigned h = what * 0x9E3779B1u ^ (when + 1) * 0x85EBCA6Bu ^ ((unsigned)m->luck * 10 + p + 1) * 0xC2B2AE35u;
    h = (h ^ h >> 15) * 0x2C1B3C6Du; h = (h ^ h >> 12) * 0x297A2D39u;
    return (h ^ h >> 15) % 100;
}
static int need_ginger(const Kitchen *g, const Match *m, int p) { // are fewer gingerbread men on the way than ordered (more short than of stars)?
    int want[2] = { 0, 0 };
    for (int i = 0; i < g->orders; i++) want[g->order[i].ginger]++;
    for (int y = 0; y < g->h; y++) for (int x = 0; x < g->w; x++) { const Item *it = &g->cell[y][x]; if (it->kind && it->kind != BURNT) want[it->ginger]--; }
    for (int q = 0; q < MAXP; q++) { const Item *it = &g->cook[q].hold; if (q != p && m->here[q] && it->kind && it->kind != BURNT) want[it->ginger]--; }
    return want[1] > 0 && want[1] >= want[0];
}
static int job(const Kitchen *g, int p, char k, const Item *on, int side, int ginger) { // is this cell a job for cook p? Higher is better
    const Item *h = &g->cook[p].hold;
    if (h->kind) {
        if (!my_part(g, side, h->kind)) return (k == 'p' || k == '#') && !on->kind ? k == 'p' ? 10 : 1 : 0; // Two Rooms: over the middle (if it's full, put it down)
        if (h->kind == DOUGH && !h->ginger && ginger) return k == 'g' ? 11 : 0;
        if (h->kind == BAKED) { // the oldest order's color first. Nobody wants this kind now: put it down for later
            int any = 0;
            for (int i = 0; i < g->orders; i++) any |= g->order[i].ginger == h->ginger;
            if (!any) return k == '#' && !on->kind;
            int i = ordered(g, k - '1', h->ginger);
            return k >= '1' && k <= '3' && i >= 0 ? 10 - i : 0;
        }
        if (h->kind == ICED && ordered(g, h->color, h->ginger) < 0) { // nobody wants this color: ice it again in one they want, or put it down for later
            if (k >= '1' && k <= '3') return ordered(g, k - '1', h->ginger) >= 0 ? 9 : 0;
            return k == '#' && !on->kind;
        }
        if (k == 'g') return 0;
        if (wants(k, h, on, g)) return 10;
        return k == '#' && !on->kind && h->kind != BURNT ? 1 : 0; // nowhere for it: put it down
    }
    if (k == 'o' && (on->kind == BAKED || on->kind == BURNT)) return on->kind == BAKED ? 9 + (on->t > BAKE + BURN / 2) : 7;
    if (k == 'c' && on->kind == CUT) return 8;
    if (k == 'c' && on->kind == DOUGH) return 6;
    if ((k == '#' || k == 'p') && on->kind && (on->kind != DOUGH || k == 'p') && my_part(g, side, on->kind)) { // something left on a counter: only if it can go on now
        if (on->kind == ICED) { for (int i = 0; i < g->orders; i++) if (g->order[i].ginger == on->ginger) return 5; return 0; }
        for (int y = 0; y < g->h; y++) for (int x = 0; x < g->w; x++) if ((!g->mid || (x > g->mid) == side) && wants(at(g, x, y), on, &g->cell[y][x], g)) return 5;
        return 0;
    }
    if (k == 'd') {
        int boards = 0;
        for (int y = 0; y < g->h; y++) for (int x = 0; x < g->w; x++) boards += at(g, x, y) == 'c' && !g->cell[y][x].kind;
        return boards ? 3 : 0;
    }
    return 0;
}
static int brain(const void *state, const Match *m, int p, int weak, int rush, int form) { // rush: how keen it is to dash, 0 to 100. weak 2: a CPU (slower with more people). form: cpu_form (0144)
    const Kitchen *g = state;
    const Cook *c = &g->cook[p];
    int now = m->tick + (int)luck(m, p, 1, 0), held = m->held[p] & ~BTN_B;
    if (now % (weak ? 8 : 4)) return held;
    static const uint8_t idle[MAXP + 1] = { 30, 30, 30, 34, 40, 42, 47, 47, 49, 51, 53 }; // percent of the time a CPU stands around, by how many play (0137)
    int stand = weak > 1 ? idle[clampi(m->players, 0, MAXP)] : 30;
    if (weak && (int)luck(m, p, 2, now / 150) < stand - form * stand / 10) return 0; // stands around for a moment
    // how far every floor cell is from me
    int16_t dist[MH][MW];
    uint8_t qx[MH * MW], qy[MH * MW];
    int head = 0, tail = 0, mx = c->x / ONE / CELL, my = c->y / ONE / CELL;
    for (int y = 0; y < MH; y++) for (int x = 0; x < MW; x++) dist[y][x] = -1;
    dist[my][mx] = 0; qx[tail] = mx; qy[tail++] = my;
    while (head < tail) {
        int x = qx[head], y = qy[head++];
        for (int d = 0; d < 4; d++) {
            int nx = x + step_x[d], ny = y + step_y[d];
            if (floor_at(g, nx, ny) && dist[ny][nx] < 0) { dist[ny][nx] = dist[y][x] + 1; qx[tail] = nx; qy[tail++] = ny; }
        }
    }
    // the best job: worth most, then nearest. Every CPU likes some places a little more, so they spread out
    int best = -(1 << 30), gx = -1, gy = -1, side = side_of(g, c), ginger = g->kind != STARS && c->hold.kind == DOUGH && !c->hold.ginger && need_ginger(g, m, p);
    int face = 0;
    for (int y = 0; y < g->h; y++) for (int x = 0; x < g->w; x++) {
        char k = at(g, x, y);
        if (k == '.') continue;
        int worth = job(g, p, k, &g->cell[y][x], side, ginger);
        if (!worth) continue;
        for (int d = 0; d < 4; d++) {
            int fx = x - step_x[d], fy = y - step_y[d];
            if (!floor_at(g, fx, fy) || dist[fy][fx] < 0) continue;
            int score = worth * 100 - dist[fy][fx] * 4 - (int)luck(m, p, 3 + x * 31 + y, now / 600) / 12;
            if (score > best) { best = score; gx = fx; gy = fy; face = d; }
        }
    }
    if (gx < 0) return 0;
    int px = c->x / ONE, py = c->y / ONE;
    if (gx == mx && gy == my) { // there: face it, and press A
        int key = (int[]){ BTN_RIGHT, BTN_DOWN, BTN_LEFT, BTN_UP }[face];
        if (c->dir != face) return key;
        if (weak && (int)luck(m, p, 4, now / 8) < 25 - form * 3) return key; // a slow hand
        return held & BTN_A ? key : key | BTN_A;
    }
    // walk back along the path to the next cell
    int x = gx, y = gy, far = dist[gy][gx];
    while (dist[y][x] > 1) {
        for (int d = 0; d < 4; d++) { int nx = x + step_x[d], ny = y + step_y[d]; if (floor_at(g, nx, ny) && dist[ny][nx] == dist[y][x] - 1) { x = nx; y = ny; break; } }
    }
    int dx = x * CELL + 8 - px, dy = y * CELL + 8 - py, keys = (dx > 2 ? BTN_RIGHT : dx < -2 ? BTN_LEFT : 0) | (dy > 2 ? BTN_DOWN : dy < -2 ? BTN_UP : 0);
    // a long straight way ahead: sometimes a dash
    int straight = (keys == BTN_RIGHT || keys == BTN_LEFT || keys == BTN_UP || keys == BTN_DOWN) && far >= 4;
    if (straight && m->tick - c->dash_at >= DASH + REST && (int)luck(m, p, 5, now / 4) < rush) keys |= BTN_B;
    return keys;
}
// Its form (0144), mildly: it stands around a tenth less or more a step, and has a quicker or slower hand
static int cpu(const void *state, const Match *m, int p) { return brain(state, m, p, 2, 10, cpu_form(m, p)); }
static int fun(const void *state, const Match *m, char *t, int size) { // the results' fun line (0140): the burnt cookies
    const Kitchen *g = state;
    (void)m;
    if (g->burnt == 1) snprintf(t, size, "Just 1 cookie burnt");
    else if (g->burnt) snprintf(t, size, "Cookies burnt: %d", g->burnt);
    else if (g->done >= 3) snprintf(t, size, "Not one cookie burnt!");
    else return 0;
    return 1;
}
static int demo(const void *state, const Match *m, int p, int line) { return brain(state, m, p, 0, line == 0 ? 100 : 20, 0); } // line 0: B dashes

const GameDef game_kitchen = { "Cookie Kitchen", "Bake what they order!", { "+: Walk. B: Dash", "A: Take, put down, cut (3 times)", "A: Ice it the color they ordered" },
                               10, 1, SONG_WORKSHOP, GAME(Kitchen), start, step, draw, TEAMS_NO, icon, demo, cpu, .endless = NULL,
                               .own = "cookies", .fun = fun };
