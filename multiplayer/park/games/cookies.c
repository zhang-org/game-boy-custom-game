// Cookie Grab: a side view snow village where cookies fall from the sky. Run, jump and catch them for 60 seconds.
// Every cookie is 1 point. Coal is the only bad thing: -1 and a short stun. A shadow shows where each thing will land.
// Landing on someone's head makes them drop a cookie, which flies off for anyone to catch. Scores never go below 0.
// Down drops through a platform. Teams: the cookies of a team count together (random teams: the room adds a CPU so the teams are
// even; teams chosen by hand can be uneven). The smaller team gets every cookie double. The results list everyone's own cookies.
// The village grows with the number of people, like Snow Fort: small for 2 to 4, wider steps up to 10. When it is wider than
// the screen the camera follows you sideways, and people off the screen show as a face at the edge.
#include "../park.h"

enum { LENGTH = 3600, ITEMS = 48, FXS = 20, GROUND = 160, PLATS = 7, PLAT_W = 64, LOW = 121, HIGH = 86 };
enum { NOTHING, COOKIE, COAL };
enum { PUFF = 1, SOOT, SPARK, BONK, PLUS, MINUS1 }; // from PLUS on: words, they stay longer
enum { RUN = 400, JUMP = 1080, SAFE = 80, SAFE_2 = 200, COAL_STUN = 30, STOMP_STUN = 16 }; // SAFE_2: with 2 people
typedef struct {
    int32_t x, y, vx, vy;               // in the village, y: the feet
    uint8_t air, left, coyote, buffer;  // air: not standing; left: faces left; coyote: can still jump; buffer: A was just pressed
    uint8_t stun, safe, drop, soot;     // countdowns: can't move, can't be hit, falling through a platform, black from coal
    uint8_t flash, walk, mark, zero;    // score panel blinks, moved, 1 to 4: the shape that goes with them (0: not in this game)
    int16_t pile, coal;                 // the points this person caught. It still counts for the team after they leave. coal: how much coal hit them (0140, the results page)
} Man;
typedef struct { int32_t x, y; int16_t vx, vy, t; uint8_t kind, lying, lock, owner, dropped, zero; } Item; // x, y: the middle. zero: no padding, everyone's state must be the same
typedef struct { int16_t x, y; uint8_t kind, t, n, zero; } Fx; // n: the number after the +
typedef struct { int16_t x, y; } Plat; // left edge, top
typedef struct { Man man[MAXP]; Item item[ITEMS]; Fx fx[FXS]; Plat plat[PLATS]; int32_t w, plats, next_item, next_fx, spawn, last_x; } Cookies;

static int mates(const Match *m, int p, int q) { return m->teams && m->team[p] == m->team[q]; }
static int helped(const Match *m, int team) { return m->teams && team_count(m, team) < team_count(m, !team); } // the smaller team
static void effect_n(Cookies *g, int kind, int x, int y, int n) {
    g->fx[g->next_fx] = (Fx){ (int16_t)x, (int16_t)y, (uint8_t)kind, 0, (uint8_t)n, 0 };
    g->next_fx = (g->next_fx + 1) % FXS;
}
static void effect(Cookies *g, int kind, int x, int y) { effect_n(g, kind, x, y, 0); }
static Item *new_item(Cookies *g) { // a free place, or else the oldest
    for (int i = 0; i < ITEMS && g->item[g->next_item].kind; i++) g->next_item = (g->next_item + 1) % ITEMS;
    Item *it = &g->item[g->next_item];
    g->next_item = (g->next_item + 1) % ITEMS;
    memset(it, 0, sizeof *it);
    return it;
}
static int floor_under(const Cookies *g, int x, int y, int edge) { // in pixels: what something at x, y lands on. People can stand 4 pixels (edge) over the side
    int best = GROUND;
    for (int i = 0; i < g->plats; i++) {
        const Plat *q = &g->plat[i];
        if (x >= q->x - edge && x < q->x + PLAT_W + edge && q->y >= y && q->y < best) best = q->y;
    }
    return best;
}

static void start(void *state, Match *m) {
    Cookies *g = state;
    int n = count_here(m), lows = n <= 4 ? 2 : n <= 8 ? 3 : 4, k = 0;
    g->w = n <= 4 ? 176 : n <= 6 ? 256 : n <= 8 ? 336 : 416; // smaller than the screen for a few people, then wider
    int step = (g->w - 24 - PLAT_W) / (lows - 1);
    for (int i = 0; i < lows; i++) g->plat[g->plats++] = (Plat){ (int16_t)(12 + i * step), LOW }; // low ones on candy cane posts, high ones between them
    for (int i = 0; i + 1 < lows; i++) g->plat[g->plats++] = (Plat){ (int16_t)(12 + i * step + step / 2), HIGH };
    int spot = rnd(m, n), dir = rnd(m, 2) ? 1 : n - 1; // who stands where is luck
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        Man *a = &g->man[p];
        a->x = g->w * (spot * 2 + 1) / (n * 2) * ONE;
        a->y = GROUND * ONE;
        a->left = a->x > g->w / 2 * ONE;
        a->mark = (uint8_t)(k++ % 4 + 1);
        spot = (spot + dir) % n;
    }
    for (int i = 0; i < g->plats; i++) { // the first ones already lie there: one on every platform and a few on the snow
        Item *it = new_item(g);
        it->kind = COOKIE; it->lying = 1;
        it->x = (g->plat[i].x + PLAT_W / 2) * ONE; it->y = (g->plat[i].y - 7) * ONE;
    }
    for (int x = 40; x < g->w - 30; x += 64) {
        Item *it = new_item(g);
        it->kind = COOKIE; it->lying = 1;
        it->x = x * ONE; it->y = (GROUND - 7) * ONE;
    }
    g->spawn = 40;
    g->last_x = g->w / 2;
}

static void lose(Cookies *g, Match *m, int p) { // a cookie flies off your head
    Man *a = &g->man[p];
    if (!a->pile) return;
    a->pile--;
    Item *it = new_item(g);
    it->kind = COOKIE;
    it->x = a->x; it->y = a->y - 22 * ONE;
    it->vx = (int16_t)((rnd(m, 2) ? 1 : -1) * (200 + rnd(m, 200)));
    it->vy = (int16_t)(-620 - rnd(m, 160));
    it->lock = 50; it->owner = (uint8_t)p; it->dropped = 1;
    a->flash = 20;
}

static void move(Cookies *g, Match *m, int p) {
    Man *a = &g->man[p];
    int held = m->held[p], pressed = m->pressed[p];
    uint8_t *down[] = { &a->coyote, &a->buffer, &a->stun, &a->safe, &a->drop, &a->soot, &a->flash };
    for (int i = 0; i < 7; i++) if (*down[i]) --*down[i];
    if (a->stun) held = pressed = 0;
    int dir = !!(held & BTN_RIGHT) - !!(held & BTN_LEFT), push = a->air ? 36 : 56;
    if (dir) {
        a->left = dir < 0;
        if (a->vx * dir < 0) push *= 2; // quick turns
        int fast = a->vx * dir;
        a->vx = dir * (fast + push > RUN ? RUN : fast + push);
        a->walk = a->walk % 240 + 1; // never wraps to 0 while running
    } else {
        int slow = a->stun ? 14 : a->air ? 20 : 56;
        a->vx = a->vx > slow ? a->vx - slow : a->vx < -slow ? a->vx + slow : 0;
        a->walk = 0;
    }
    if (pressed & BTN_A) a->buffer = 8;
    if (!a->air) a->coyote = 7;
    if (a->buffer && a->coyote && !a->stun) {
        a->vy = -JUMP; a->air = 1; a->buffer = a->coyote = 0;
        sfx(m, SFX_JUMP, p);
        effect(g, PUFF, a->x / ONE, a->y / ONE - 2);
    }
    if (pressed & BTN_DOWN && !a->air && a->y < GROUND * ONE) { a->drop = 12; a->coyote = 0; }
    // rising is slow while A is held, so a tap is a small hop
    a->vy += a->vy >= 0 ? 58 : held & BTN_A || a->stun ? 44 : 110;
    if (a->vy > 1150) a->vy = 1150;
    a->x += a->vx;
    if (a->x < 8 * ONE || a->x > (g->w - 8) * ONE) { a->x = clampi(a->x, 8 * ONE, (g->w - 8) * ONE); a->vx = -a->vx / 3; }
    int old = a->y, was_air = a->air;
    a->y += a->vy;
    a->air = 1;
    if (a->vy >= 0) {
        int top = GROUND * ONE;
        for (int i = 0; i < g->plats && !a->drop; i++) {
            int x = a->x / ONE - g->plat[i].x, y = g->plat[i].y * ONE;
            if (x >= -4 && x < PLAT_W + 4 && old <= y && y < top) top = y;
        }
        if (a->y >= top) {
            if (was_air && a->vy > 500) { sfx(m, SFX_LAND, p); effect(g, PUFF, a->x / ONE, top / ONE - 2); }
            a->y = top; a->vy = 0; a->air = 0;
        }
    }
}

// Head bounces. First look at everyone, then do it, so two people who land on each other both bounce.
static void stomps(Cookies *g, Match *m) {
    int stomped[MAXP] = { 0 }, bounce[MAXP] = { 0 }, two = count_here(m) <= 2;
    for (int p = 0; p < MAXP; p++) for (int q = 0; q < MAXP; q++) {
        if (p == q || !m->here[p] || !m->here[q]) continue;
        const Man *a = &g->man[p], *b = &g->man[q];
        int dx = (b->x - a->x) / ONE, dy = (b->y - a->y) / ONE;
        // falling faster than they are, with the feet around their hat
        if (a->vy > 150 && a->vy > b->vy && a->air && abs(dx) < 13 && dy >= 17 && dy <= 29) { bounce[p] = 1; if (!b->safe && !mates(m, p, q)) stomped[q] = 1; }
    }
    for (int p = 0; p < MAXP; p++) {
        Man *a = &g->man[p];
        if (bounce[p]) {
            a->vy = -900; a->air = 1;
            sfx(m, SFX_BOUNCE, p);
            effect(g, BONK, a->x / ONE, a->y / ONE);
        }
        if (!stomped[p]) continue;
        a->safe = two ? SAFE_2 : SAFE;
        a->stun = STOMP_STUN;
        sfx(m, SFX_BUMP, p); // only the one who was stomped (the stomper hears the bounce): with 10 people a thud for everyone came every second
        lose(g, m, p);
    }
}

static void catch_item(Cookies *g, Match *m, Item *it) {
    int best = -1, near = 99999, ties = 1, x = it->x / ONE, y = it->y / ONE;
    for (int p = 0; p < MAXP; p++) { // the closest person gets it, luck decides when it's equal
        const Man *a = &g->man[p];
        if (!m->here[p] || a->stun || (it->dropped && it->lock && (it->owner == p || it->lock > 34)) || (it->kind == COAL && a->safe)) continue;
        int reach = it->kind == COAL ? 10 : 14, dx = abs(a->x / ONE - x), dy = y - (a->y / ONE - 14);
        if (dx >= reach || dy < -19 || dy > 18) continue;
        int far = dx * 2 + abs(dy);
        if (far < near) { near = far; best = p; ties = 1; }
        else if (far == near && !rnd(m, ++ties)) best = p;
    }
    if (best < 0) return;
    Man *a = &g->man[best];
    a->flash = 14;
    if (it->kind == COAL) {
        if (a->pile) a->pile--;
        if (a->coal < 999) a->coal++;
        a->stun = COAL_STUN; a->safe = SAFE; a->soot = 60; a->vx = 0;
        sfx(m, SFX_HURT, best);
        effect(g, SOOT, x, y); effect(g, MINUS1, a->x / ONE, a->y / ONE - 30);
    } else {
        int n = helped(m, m->team[best]) ? 2 : 1;
        a->pile = (int16_t)(a->pile + n);
        sfx(m, SFX_POINT, best);
        effect_n(g, n > 1 ? PLUS : SPARK, x, y - 4, n);
    }
    it->kind = NOTHING;
}

static void step(void *state, Match *m) {
    Cookies *g = state;
    int left = LENGTH - m->tick;
    if (left <= 300 && left > 0 && left % 60 == 0) sfx(m, SFX_COUNTDOWN, EVERYONE);
    for (int i = 0; i < FXS; i++) if (g->fx[i].kind && ++g->fx[i].t >= (g->fx[i].kind >= PLUS ? 45 : 18)) g->fx[i].kind = NOTHING;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) move(g, m, p);
    stomps(g, m);

    if (--g->spawn <= 0 && left > 60) { // more people, more cookies (and a wider village). Calm: they fall slowly, a little faster near the end
        g->spawn = 170 / clampi(count_here(m), 2, MAXP) + rnd(m, 12);
        Item *it = new_item(g);
        int span = g->w - 23, x = 12 + rnd(m, span);
        if (abs(x - g->last_x) < 30) x = 12 + (x - 12 + span / 2) % span; // not twice in the same place
        g->last_x = x;
        it->kind = rnd(m, 100) < 20 && m->tick > 120 ? COAL : COOKIE;
        it->x = x * ONE; it->y = 4 * ONE;
        it->vy = (int16_t)(200 + m->tick / 40 + rnd(m, 60));
    }
    for (int i = 0; i < ITEMS; i++) {
        Item *it = &g->item[i];
        if (!it->kind) continue;
        if (it->lock) it->lock--;
        if (it->lying) { if (++it->t > 260) { it->kind = NOTHING; continue; } }
        else {
            int old = it->y / ONE + 7, land = floor_under(g, it->x / ONE, old, 0);
            if (it->dropped) it->vy += 36; // dropped cookies fly in a curve, the others fall evenly
            if (it->vy > 800) it->vy = 800;
            it->x += it->vx; it->y += it->vy;
            if (it->x < 8 * ONE || it->x > (g->w - 8) * ONE) { it->x = clampi(it->x, 8 * ONE, (g->w - 8) * ONE); it->vx = -it->vx; }
            if (it->vy > 0 && it->y / ONE + 7 >= land) {
                it->y = (land - 7) * ONE; it->vx = it->vy = 0; it->lying = 1;
                effect(g, it->kind == COAL ? SOOT : PUFF, it->x / ONE, land - 3);
                if (it->kind == COAL) { it->kind = NOTHING; continue; }
            }
        }
        catch_item(g, m, it);
    }
    int sum[2] = { 0, 0 };
    for (int p = 0; p < MAXP; p++) sum[m->team[p] & 1] += g->man[p].pile;
    for (int p = 0; p < MAXP; p++) if (g->man[p].mark) { m->score[p] = m->teams ? sum[m->team[p] & 1] : g->man[p].pile; m->own[p] = g->man[p].pile; }
    if (m->teams && (!team_count(m, 0) || !team_count(m, 1))) m->over = 1; // a whole team left
    else if (left <= 1) { m->over = 1; sfx(m, SFX_WHISTLE, EVERYONE); } // the time is up
}

// ---- the picture. ox: where the village's left edge is on the screen
static const char *const coal_art[] = { // hot, so it stands out in the dark
    "....RRRRR....", "..RRkkkkkRR..", ".RkkkkOkkkkR.", ".RkOkkkOkkkR.", "RkkOOkkkkOkkR", "RkkkkYOkkkOkR", "RkOkkkYkkkkkR", "RkkOkkkkOOkkR", ".RkkkkOkkkkR.", "..RRkkkkkRR..", "....RRRRR...." };

enum { BAR = GH - 15 }; // the scores are at the bottom, on the snow under everyone's feet, so the whole sky is free.
// Someone watching has the room's hint line there, so for them they stay at the top

// Everyone has a shape too, not just a color: circle, square, triangle, diamond. It's over their head and at their score
static void shape(int kind, int cx, int cy, int r, int color) {
    for (int d = -r; d <= r; d++) { int w = kind == 1 ? clampi(r + 1 - abs(d), 0, r) : kind == 2 ? r : kind == 3 ? (d + r + 1) / 2 : r - abs(d); rect(cx - w, cy + d, w * 2 + 1, 1, color); }
}

static int pose(const Man *a, const Match *m, int p, int best) {
    if (m->over && m->score[p] == best && best) return MAN_CHEER;
    if (a->stun) return a->air ? MAN_DOWN : MAN_SIT;
    if (a->air) return MAN_SIDE + 1;
    if (a->walk) return MAN_SIDE + walk_frame(a->walk);
    return m->tick ? MAN_SIDE : MAN_DOWN;
}
static int head_top(const Man *a, const Match *m, int p, int best) { // where the head starts on the screen: people aren't equally tall
    const Sheet *s = &art_people[m->who[p]];
    int f = pose(a, m, p, best), top = 0;
    while (top < 20 && s->px[(f * s->h + top) * s->w + s->w / 2] == CLEAR) top++;
    return a->y / ONE - 32 + top;
}
static void person(const Cookies *g, const Match *m, int p, int best, int ox) {
    const Man *a = &g->man[p];
    const Sheet *s = &art_people[m->who[p]];
    int x = ox + a->x / ONE, y = a->y / ONE - 16, f = pose(a, m, p, best), flip = a->left;
    if (f < MAN_SIDE || f == MAN_SIT || f == MAN_CHEER) flip = 0;
    // an outline in your own color. After a hit it blinks: you can't be hit again
    int color = a->safe && !a->stun && m->tick / 4 & 1 ? RGB(248, 248, 248) : color_of(m, p);
    sprite_flat(s, f, x - 1, y, flip, color); sprite_flat(s, f, x + 1, y, flip, color);
    sprite_flat(s, f, x, y - 1, flip, color); sprite_flat(s, f, x, y + 1, flip, color);
    if (a->soot > 46 || (a->soot && a->soot / 5 & 1)) sprite_flat(s, f, x, y, flip, RGB(40, 40, 48)); else sprite(s, f, x, y, flip);
    if (a->stun) for (int i = 0; i < 3; i++) { int w = m->tick * 6 + i * 85; sprite(&art_bits, 3, x + icos(w) * 9 / 256, y - 13 + isin(w) * 3 / 256, 0); }
}

static void cane(int x, int top, int hook) { // a candy cane post from top down to the snow
    rect(x - 1, top, 6, GROUND + 2 - top, RGB(32, 24, 48)); rect(x, top, 4, GROUND + 1 - top, RGB(232, 232, 240));
    for (int j = top; j < GROUND - 2; j += 7) for (int c = 0; c < 4; c++) rect(x + c, j + 3 - c, 1, 3, RGB(208, 40, 56));
    if (hook) { disc(x + 2, top - 3, 5, 5, RGB(32, 24, 48)); disc(x + 2, top - 3, 4, 4, RGB(248, 200, 48)); rect(x, top - 5, 2, 2, RGB(248, 248, 200)); } // a gold ball on top
}
static void scene(const Cookies *g, const Match *m, int ox) {
    fill(RGB(16, 24, 72));
    for (int i = 0; i < 26; i++) if ((m->tick / 24 + i) % 9) rect(((i * 67 + ox / 4) % 240 + 240) % 240, 16 + i * 29 % 38, 1, 1, i % 3 ? RGB(136, 144, 208) : RGB(248, 248, 248));
    sprite(&art_title, 0, 120, 144, 0);
    shade(0, 0, GW, GROUND, RGB(16, 20, 64), 14); // darker, so the cookies stand out
    for (int i = 0; i < 24; i++) { // snow
        int y = (i * 53 + m->tick * (2 + i % 3) / 6) % 146 + 14, x = ((i * 71 + isin(m->tick + i * 40) / 40 + ox / 2) % 240 + 240) % 240;
        rect(x, y, 1 + i % 2, 1 + i % 2, RGB(168, 184, 232));
    }
    // outside the village it's darker, behind a tall candy cane at each end
    if (ox > 0) shade(0, 0, ox, GROUND, RGB(8, 8, 32), 18);
    if (ox + g->w < GW) shade(ox + g->w, 0, GW - ox - g->w, GROUND, RGB(8, 8, 32), 18);
    // the snow we stand on: the bumps move with the village
    int sx = ((ox % 34) + 34) % 34 - 34, tx = ((ox % 53) + 53) % 53 - 53;
    rect(0, GROUND - 1, GW, 1, RGB(40, 48, 104)); rect(0, GROUND, GW, 20, RGB(240, 248, 248)); rect(0, 168, GW, 12, RGB(200, 216, 248));
    for (int x = sx, i = (sx - ox) / 34; x < GW + 34; x += 34, i++) disc(x + 2, 168, 14, 3 + (i & 1), RGB(240, 248, 248));
    for (int x = tx, i = (tx - ox) / 53; x < GW + 53; x += 53, i++) rect(x, 173 + (i * 5 % 7 + 7) % 7, 5, 1, RGB(160, 184, 232));
    for (int i = 0; i < g->plats; i++) if (g->plat[i].y == LOW) for (int k = 0; k < 2; k++) cane(ox + g->plat[i].x + 8 + k * 44, LOW + 10, 0);
    for (int i = 0; i < g->plats; i++) for (int k = 0; k < 2; k++) sprite(&art_platforms, 11, ox + g->plat[i].x + 16 + k * 32, g->plat[i].y + 5, 0);
    cane(ox - 4, 64, 1); cane(ox + g->w, 64, 1); // the ends
}

static void shadow(const Cookies *g, int x, int land, int w, int color, int ox) { // cut off at the end of a platform. x: in the village
    int l = x - w, r = x + w + 1;
    for (int i = 0; i < g->plats; i++) {
        const Plat *q = &g->plat[i];
        if (land == q->y && x >= q->x - 4 && x < q->x + PLAT_W + 4) { l = clampi(l, q->x, 9999); r = clampi(r, -9999, q->x + PLAT_W); }
    }
    rect(ox + l, land, r - l, 2, color); rect(ox + l + 1, land + 2, r - l - 2, 1, color);
}
static void arrow_up(int f, int cx, int cy) { // the arrow upside down, for under your feet
    const Sheet *s = &art_arrow;
    for (int i = 0; i < s->w * s->h; i++) if (s->px[f * s->w * s->h + i] != CLEAR) rect(cx - s->w / 2 + i % s->w, cy + s->h / 2 - 1 - i / s->w, 1, 1, s->px[f * s->w * s->h + i]);
}
static void pointer(int x, int y, int angle, int color) { // a small arrow
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 8; i++) { int r = (7 - i) / 2 + !pass; disc(x + icos(angle) * i / 256, y + isin(angle) * i / 256, r, r, pass ? color : RGB(32, 24, 40)); }
}

static void item(const Cookies *g, const Match *m, int i, int ox) {
    const Item *it = &g->item[i];
    int x = ox + it->x / ONE, y = it->y / ONE;
    if (!it->kind || (it->lying && it->t > 190 && it->t / 4 & 1)) return;
    if (it->kind == COOKIE) sprite(&art_gingerbread, it->lying ? 4 : (m->tick / 10 + i) & 1 ? 2 : 3, x, y, i & 1);
    else { // coal, with a tail of fire
        for (int k = 0; k < 12; k++) {
            int w = (12 - k) * (3 + ((m->tick / 4 + i) & 1)) / 12, sway = isin(m->tick * 10 + k * 24) * k / 900;
            rect(x - w + sway, y - 4 - k, w * 2 + 1, 1, RGB(232, 64, 40));
            if (k < 8 && w > 1) rect(x - w + 2 + sway, y - 4 - k, w * 2 - 3, 1, RGB(248, 200, 48));
        }
        art(coal_art, 11, x, y, m->tick / 10 & 1);
    }
}
static void panel(int x, int y, int w, int color, int dark, int flash, int mine) {
    rect(x, y, w, 14, flash / 4 & 1 ? RGB(248, 248, 248) : mine ? RGB(248, 224, 48) : dark);
    rect(x + 1, y + 1, w - 2, 12, dark); shade(x + 1, y + 1, w - 2, 12, RGB(16, 16, 40), 16); rect(x + 1, y + 1, 7, 12, color);
}
// people outside the picture: their face at the left or right edge, pointing at them. Never on top of each other, with a gap between
// Only the 3 closest on each side, so a big crowd doesn't fill the edge with faces
static int away(const Cookies *g, int ox, int p) { // how far outside the picture (0: inside), and which side
    int px = ox + g->man[p].x / ONE;
    return px > GW + 4 ? px - GW : px < -4 ? px : 0;
}
static void badges(const Cookies *g, const Match *m, int ox, int hud) {
    int by[2][MAXP], n[2] = { 0, 0 };
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int d = away(g, ox, p), side = d > 0, closer = 0;
        if (!d) continue;
        for (int q = 0; q < MAXP; q++) if (q != p && m->here[q]) { int e = away(g, ox, q); if ((e > 0) == side && e && (abs(e) < abs(d) || (abs(e) == abs(d) && q < p))) closer++; }
        if (closer >= 3) continue;
        int x = side ? GW - 12 : 11, y = clampi(g->man[p].y / ONE - 18, hud + 12, 150);
        for (int tries = 0, up = y > 110, moved = 1; moved && tries < MAXP; tries++) { moved = 0; for (int i = 0; i < n[side]; i++) if (abs(by[side][i] - y) < 22) { y = by[side][i] + (up ? -22 : 22); moved = 1; } } // one way only, so it ends
        by[side][n[side]++] = y;
        pointer(x + (side ? 6 : -6), y, side ? 0 : 128, color_of(m, p));
        disc(x, y, 9, 9, RGB(32, 24, 40)); disc(x, y, 8, 8, color_of(m, p));
        Sheet head = art_mini[m->who[p]]; // the top of the person looking at you
        head.h = 11;
        sprite(&head, 0, x, y, 0);
    }
}

static void draw(const void *state, const Match *m, int me) {
    const Cookies *g = state;
    int left = LENGTH - m->tick, best = 0, n = 0, over[MAXP], drawn[MAXP] = { 0 }, hud = me >= 0 && m->here[me] ? 0 : 15, ox = (GW - g->w) / 2;
    char t[16];
    if (me >= 0 && !m->here[me]) me = -1;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && m->score[p] > best) best = m->score[p];
    if (g->w > GW) { // the camera follows you sideways. Watching: the middle of everyone
        int x = g->w / 2, sum = 0, k = 0;
        if (me >= 0) x = g->man[me].x / ONE;
        else { for (int p = 0; p < MAXP; p++) if (m->here[p]) { sum += g->man[p].x / ONE; k++; } if (k) x = sum / k; }
        ox = clampi(120 - x, GW - g->w - 4, 4);
    }
    scene(g, m, ox);
    for (int i = 0; i < ITEMS; i++) { // shadows: they grow until the landing. Coal has a red one
        const Item *it = &g->item[i];
        if (!it->kind || it->lying) continue;
        int x = it->x / ONE, y = it->y / ONE, land = floor_under(g, x, y + 7, 0), w = clampi(8 - (land - y) / 20, 2, 7);
        shadow(g, x, land, it->kind == COAL ? w + 2 : w, it->kind == COAL ? m->tick & 8 ? RGB(248, 144, 32) : RGB(216, 24, 40) : RGB(96, 112, 176), ox);
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) {
        int x = g->man[p].x / ONE, land = floor_under(g, x, g->man[p].y / ONE, 4);
        shadow(g, x, land, 7, RGB(96, 112, 176), ox);
    }
    for (int i = 0; i < ITEMS; i++) if (g->item[i].lying || g->item[i].dropped) item(g, m, i, ox);
    for (int i = 0; i < FXS; i++) if (g->fx[i].kind == PUFF) // snow dust: behind people, or it hides the face of someone below a platform
        for (int s = -1, k = g->fx[i].t; s < 2; s += 2) sprite(&art_puff, k / 6, ox + g->fx[i].x + s * (4 + k / 2), g->fx[i].y - k / 6, 0);
    // shapes are behind people too. No room above the head: the shape goes under the feet, not over the face
    for (int p = 0; p < MAXP; p++) if (m->here[p]) {
        over[p] = head_top(&g->man[p], m, p, best) - 6;
        if (p == me) continue;
        int x = ox + g->man[p].x / ONE, y = over[p] < hud + 6 ? g->man[p].y / ONE + 8 : over[p];
        shape(g->man[p].mark, x, y, g->man[p].mark == 4 ? 5 : 4, RGB(24, 16, 40)); shape(g->man[p].mark, x, y, g->man[p].mark == 4 ? 4 : 3, color_of(m, p));
    }
    for (;;) { // whoever is lower on the screen is in front. You last, on top of everyone, so you never lose yourself in a crowd
        int next = -1;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && !drawn[p] && p != me && (next < 0 || g->man[p].y < g->man[next].y)) next = p;
        if (next < 0) break;
        drawn[next] = 1;
        person(g, m, next, best, ox);
    }
    if (me >= 0) person(g, m, me, best, ox);
    for (int coal = 0; coal < 2; coal++) // coal last: a cookie may not hide it
        for (int i = 0; i < ITEMS; i++) if ((g->item[i].kind == COAL) == coal && !(g->item[i].lying || g->item[i].dropped)) item(g, m, i, ox);
    if (me >= 0) {
        if (over[me] < hud + 10) arrow_up(m->tick / 16 & 1, ox + g->man[me].x / ONE, g->man[me].y / ONE + 9);
        else sprite(&art_arrow, m->tick / 16 & 1, ox + g->man[me].x / ONE, over[me] - 2, 0);
    }
    for (int i = 0; i < FXS; i++) {
        const Fx *f = &g->fx[i];
        int k = f->t, x = ox + f->x, side = x > 190 ? -1 : 1; // words: next to the person, not over them
        if (f->kind == SOOT) for (int j = 0; j < 6; j++) disc(x + icos(j * 43) * (3 + k / 2) / 256, f->y + isin(j * 43) * (3 + k / 2) / 256, 4 - k / 5, 4 - k / 5, j & 1 ? RGB(24, 24, 32) : RGB(80, 80, 96));
        if (f->kind == SPARK) sprite(&art_stars, k < 10 ? 0 : 1, x, f->y - k / 2, 0);
        if (f->kind == BONK) sprite(&art_stars, k < 10 ? 2 : 1, x, f->y, 0);
        snprintf(t, sizeof t, "+%d", f->n);
        if (f->kind == PLUS) text(x + side * 16, clampi(f->y - 10 - k / 3, hud + 9, GH), t, YELLOW);
        if (f->kind == MINUS1) text(x + side * 16, clampi(f->y - k / 3, hud + 9, GH), "-1", RED);
    }
    if (g->w > GW) badges(g, m, ox, hud);
    // the bottom (or the top for someone watching): people or teams, and the time. The leader's number is yellow
    rect(0, hud ? 0 : BAR, GW, 15, RGB(16, 16, 40));
    // up to 5 people: faces. More: one row of small panels with just the shape and the number, and the clock at the right
    int many = !m->teams && m->players > 5, pitch = many ? 210 / m->players : 0, y = hud ? 0 : BAR + 1;
    for (int p = 0; p < MAXP && !m->teams; p++) {
        if (!m->here[p]) continue;
        int five = m->players == 5, x = many ? n * pitch : five ? n * 42 : m->players <= 2 ? n * 138 + 26 : n * 51 + n / 2 * 36 + 1;
        int w = many ? pitch - 1 : five ? 41 : 50, from = many ? 8 : 24; // from: where the number's space starts
        n++;
        panel(x, y, w, seat_color[p], seat_shade[p], g->man[p].flash, p == me);
        shape(g->man[p].mark, x + 4, y + 7, g->man[p].mark == 2 ? 2 : 3, RGB(248, 248, 248));
        if (!many) sprite(&art_mini[m->who[p]], MINI_DOWN, x + 17, y + 8, 0);
        snprintf(t, sizeof t, "%d", (int)m->score[p]);
        text(x + (from + w + 1) / 2, y + 7, t, best && m->score[p] == best ? YELLOW : WHITE);
    }
    for (int k = 0; k < 2 && m->teams; k++) {
        int x = k * 134 + 1, flash = 0, total = 0, one = -1, count = 0;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && m->team[p] == k) { one = p; count++; total = m->score[p]; if (g->man[p].flash > flash) flash = g->man[p].flash; }
        if (one < 0) continue;
        int face = x + 17, gap = count <= 3 ? 17 : count > 5 ? 51 / (count - 1) : 12; // 6 or more: closer, so the faces stay left of the total
        panel(x, y, 104, color_of(m, one), shade_of(m, one), flash, me >= 0 && m->team[me] == k);
        for (int p = 0; p < MAXP; p++) if (m->here[p] && m->team[p] == k) { sprite(&art_mini[m->who[p]], MINI_DOWN, face, y + 8, 0); face += gap; }
        if (helped(m, k) && count <= 3) text(face + 3, y + 7, "x2", GREEN);
        snprintf(t, sizeof t, "%d", total);
        text(x + 92, y + 7, t, best && total == best ? YELLOW : WHITE);
    }
    // a clock, so the time doesn't look like someone's score
    int cx = !m->teams && m->players >= 5 ? 215 : 111, cy = y + 7;
    disc(cx, cy, 5, 5, RGB(248, 248, 248)); disc(cx, cy, 4, 4, left <= 600 ? RGB(216, 40, 48) : RGB(64, 88, 168));
    rect(cx, cy - 3, 1, 4, RGB(248, 248, 248)); rect(cx, cy, 3, 1, RGB(248, 248, 248));
    snprintf(t, sizeof t, "%d", clampi((left + 58) / 60, 0, 60));
    text(cx + 15, cy, t, left <= 600 ? RED : WHITE);
}

static void icon(int x, int y, int tick) { // a cookie falls toward someone, a piece of coal falls next to them
    int k = tick / 20 & 1, fall = tick / 2 % 18;
    rect(x, y, 48, 32, RGB(32, 48, 120)); rect(x, y + 28, 48, 4, RGB(240, 248, 248));
    for (int i = 0; i < 8; i++) rect(x + (i * 19 + 3) % 47, y + (i * 11 + tick / 6) % 28, 1, 1, RGB(200, 216, 248));
    sprite(&art_gingerbread, 2 + k, x + 24, y + 2 + fall, 0);
    art(coal_art, 11, x + 8, y + 8 + (tick / 3 + 6) % 14, k);
    sprite(&art_mini[ADAM], fall > 12 ? MINI_CHEER : MINI_SIDE + walk_frame(tick / 4), x + 30, y + 21, 1);
}

static int run_to(int dx) { return dx > 4 ? BTN_RIGHT : dx < -4 ? BTN_LEFT : 0; }
// Line 0: everyone runs to the cookies, seat 0 likes the ones on the snow. Line 1: seat 0 jumps up to the platforms.
// Line 2: seat 0 jumps on heads, seats 1 and 3 stand in the middle to be bounced on.
static int demo(const void *state, const Match *m, int p, int line) {
    const Cookies *g = state;
    const Man *a = &g->man[p];
    int x = a->x / ONE, y = a->y / ONE, to = -1, cost = 1 << 30, tap = m->tick % 50 < 25 ? BTN_A : 0, mid = g->w / 2;
    for (int i = 0; i < ITEMS; i++) { // away from coal
        const Item *it = &g->item[i];
        int dx = it->x / ONE - x, dy = y - it->y / ONE;
        if (it->kind == COAL && abs(dx) < 18 && dy > 0 && dy < 90 && !a->safe) return x < 30 ? BTN_RIGHT : x > g->w - 30 || dx >= 0 ? BTN_LEFT : BTN_RIGHT;
    }
    if (!p && line == 2) {
        int q = g->man[1].safe || abs(g->man[3].x - a->x) < abs(g->man[1].x - a->x) ? 3 : 1;
        if (g->man[q].safe) q = 4 - q;
        int dx = g->man[q].x / ONE - x;
        if (a->air) return run_to(dx) | (a->vy < 0 ? BTN_A : 0);
        if (y < GROUND) return run_to(dx) | (m->tick & 8 ? BTN_DOWN : 0);
        return run_to(dx) | (abs(dx) < 24 && m->tick & 8 ? BTN_A : 0);
    }
    if ((p & 1) && line == 2) return y < GROUND && !a->air ? m->tick & 8 ? BTN_DOWN : 0 : run_to((p == 1 ? mid - 20 : mid + 20) - x);
    for (int i = 0; i < ITEMS; i++) {
        const Item *it = &g->item[i];
        if (!it->kind || it->kind == COAL || (it->lock && it->owner == p)) continue;
        int land = floor_under(g, it->x / ONE, it->y / ONE + 7, 0), c = abs(it->x / ONE - x) + (it->lying ? 0 : (land - it->y / ONE) / 2) + abs(land - y);
        if (!p && line == 0) c += land < GROUND ? 40 : -40; // seat 0 likes to run along the snow
        if (!p && line == 1) c += land < GROUND ? -60 : 60; // up on the platforms
        for (int q = 0; q < p; q++) if (m->here[q] && abs(it->x - g->man[q].x) < abs(it->x - a->x)) c += 30; // not all to the same one
        if (c < cost) { cost = c; to = i; }
    }
    if (to < 0) return run_to(mid - x);
    const Item *it = &g->item[to];
    int dx = it->x / ONE - x, land = floor_under(g, it->x / ONE, it->y / ONE + 7, 0);
    if (a->air) return run_to(dx) | (a->vy < 0 && land < y ? BTN_A : 0);
    if (land > y + 4 && abs(dx) < 40) return run_to(dx) | (m->tick & 8 ? BTN_DOWN : 0);
    return run_to(dx) | (land < y - 4 && abs(dx) < 44 ? tap : 0);
}

// ---- a CPU player. It decides again a few times a second and holds its buttons until then, like a person.
// It's a calm player: it often stands and looks, sees cookies late, picks the wrong one now and then, and rarely jumps on heads.
static unsigned luck(const Match *m, int p, unsigned what, unsigned when) { // 0 to 99. The same numbers give the same luck, all game long
    unsigned game = m->luck, h = what * 0x9E3779B1u ^ (when + 1) * 0x85EBCA6Bu ^ (game * 10 + p + 1) * 0xC2B2AE35u; // not m->seed: that changes with every rnd()
    h = (h ^ h >> 15) * 0x2C1B3C6Du; h = (h ^ h >> 12) * 0x297A2D39u;
    return (h ^ h >> 15) % 100;
}
// How good it is this game (0144): cpu_form() (sk, -2 to 2) makes each step about 1/8 less (or more) standing and looking,
// on top of its own calm (luck 99), and it steps away from coal about 1/8 more (or less) often
static int cpu(const void *state, const Match *m, int p) {
    const Cookies *g = state;
    const Man *a = &g->man[p];
    int k = (m->tick + p * 5) % 10, x = a->x / ONE, y = a->y / ONE, to = -1, cost = 1 << 30, keep = m->held[p] & 3;
    if (k) return (m->held[p] & ~(BTN_DOWN | BTN_A)) | (k < 7 ? m->held[p] & BTN_DOWN : 0) | (k < 7 || (a->air && a->vy < -200) ? m->held[p] & BTN_A : 0);
    int lead = 0; // ahead of the others: it gets lazy
    for (int q = 0; q < MAXP; q++) if (m->here[q]) lead += m->score[p] - m->score[q];
    lead = clampi(lead, -8, 25);
    int sk = cpu_form(m, p), calm = 44 + (int)luck(m, p, 99, 0) / 8, dodge = 35 + sk * 35 / 8;
    if (a->stun > 6 || (int)luck(m, p, 1, m->tick / 40) < calm - sk * calm / 8 + lead) return 0; // stands and looks almost half the time
    for (int i = 0; i < ITEMS; i++) { // away from coal, if it sees it
        const Item *it = &g->item[i];
        int dx = it->x / ONE - x, dy = y - it->y / ONE;
        if (it->kind == COAL && abs(dx) < 17 && dy > 0 && dy < 70 && !a->safe && (int)luck(m, p, i, it->vy) < dodge) return x < 30 ? BTN_RIGHT : x > g->w - 30 ? BTN_LEFT : dx > 0 || (!dx && keep & BTN_LEFT) ? BTN_LEFT : BTN_RIGHT;
    }
    for (int q = 0; q < MAXP; q++) { // somebody close by with cookies: now and then a jump at their head
        const Man *b = &g->man[q];
        int d = (b->x / ONE - x) * (a->left ? -1 : 1);
        if (q == p || !m->here[q] || mates(m, p, q) || b->safe || !b->pile || d < 14 || d > 34 || abs(b->y / ONE - y) > 15) continue;
        if (!a->air && luck(m, p, 3, m->tick) < 4) return keep | BTN_A;
    }
    for (int i = 0; i < ITEMS; i++) {
        const Item *it = &g->item[i];
        if (!it->kind || it->kind == COAL || (it->lock && it->owner == p && it->dropped)) continue;
        int ix = it->x / ONE, iy = it->y / ONE, dx = ix - x, land = floor_under(g, ix, iy + 7, 0);
        if (abs(dx) > 150) continue; // too far to care
        if (!it->lying && iy < 70 + (int)luck(m, p, i, it->vy) / 2) continue; // not seen yet: it notices cookies late
        int fall = it->lying ? 0 : (land - iy) * ONE / (it->vy > 200 ? it->vy : 200), walk = abs(dx) * 5 / 8 + (land < y - 45 ? 75 : land < y - 4 ? 25 : land > y + 4 ? 12 : 0);
        int c = (walk > fall ? walk : fall) + walk / 2 + luck(m, p, i + 100, m->tick / 120) / 3;
        if (keep == (dx > 0 ? BTN_RIGHT : BTN_LEFT)) c -= 10;
        for (int q = 0; q < MAXP; q++) if (q != p && m->here[q] && abs(g->man[q].y / ONE - land) < 20 && abs(g->man[q].x / ONE - ix) < abs(dx) - 6) c += 22; // they'll have it first
        if (c < cost) { cost = c; to = i; }
    }
    int tx = x, land = y;
    if (to >= 0) { tx = g->item[to].x / ONE; land = floor_under(g, tx, g->item[to].y / ONE + 7, 0); }
    if (land < y - 45 && y > 130) { // a high platform: first onto the nearest low one
        int near = 1 << 30;
        for (int i = 0; i < g->plats; i++) if (g->plat[i].y == LOW && abs(g->plat[i].x + PLAT_W / 2 - x) < near) { near = abs(g->plat[i].x + PLAT_W / 2 - x); tx = g->plat[i].x + PLAT_W / 2; }
        land = LOW;
    }
    int dx = tx - x, go = abs(dx) < 8 ? 0 : dx > 0 ? BTN_RIGHT : BTN_LEFT;
    if (a->air) return go | (a->vy < 0 && land < y ? m->held[p] & BTN_A : 0);
    if (land > y + 4 && abs(dx) < 34) return go | BTN_DOWN;
    return go | (land < y - 4 && abs(dx) < 42 ? BTN_A : 0);
}

// The results page (0140): who caught the most coal, if one person did and it was more than once
static int fun(const void *state, const Match *m, char *t, int size) {
    const Cookies *g = state;
    int most = 0, who = -1;
    for (int p = 0; p < MAXP; p++) {
        if (!g->man[p].mark) continue;
        if (g->man[p].coal > most) { most = g->man[p].coal; who = p; }
        else if (g->man[p].coal == most) who = -1;
    }
    if (who < 0 || most < 2) return 0;
    snprintf(t, size, "Most coal: %s, %d pieces", names[m->who[who]], most);
    return 1;
}

const GameDef game_cookies = { "Cookie Grab", "Catch cookies, not coal!", { "+: Run. Down: Drop down", "A: Jump. Hold it to jump higher", "Land on a head: they drop one" },
                               10, 0, SONG_CATCH, GAME(Cookies), start, step, draw, TEAMS_CAN, icon, demo, cpu,
                               .shows = SHOWS_SCORE, .unit = "cookies", .own = "cookies", .balance = 1, .unused = BTN_B, .best = BEST_OWN, .fun = fun };
