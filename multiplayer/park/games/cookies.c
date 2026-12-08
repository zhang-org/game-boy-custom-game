// Cookie Grab: a side view snow village where cookies fall from the sky. Run, jump and catch them for 60 seconds.
// Gingerbread is 1 point, a golden star cookie 3, coal is -2 and stuns you. A shadow shows where each thing will land.
// You carry your cookies in a tower on your head. B shoves the person in front of you: they drop 2 cookies, or up to 5
// from a tall tower, so the leader is the best one to shove. Landing on a head makes them drop 1. Scores never go below 0.
// Twice a giant gingerbread man runs in and hops away from everyone: touch him for 5. He leaves after 8 seconds.
// Down drops through a platform. In the last 10 seconds it rains cookies.
#include "../park.h"

enum { LENGTH = 3600, RAIN = 600, ITEMS = 56, FXS = 16, GROUND = 160, PLATFORMS = 3, PLAT_W = 64 };
enum { NOTHING, COOKIE, STAR, COAL, GIANT };
enum { PUFF = 1, SOOT, SPARK, BONK, PLUS3, PLUS5, MINUS2 }; // from PLUS3 on: words, they stay longer
enum { GIANT_1 = 1080, GIANT_2 = 2100, GIANT_STAYS = 480, GIANT_RUN = 350 }; // when he comes, how long he stays, his speed
enum { RUN = 410, JUMP = 1080, SHOVE_ACTIVE = 8, SHOVE_WAIT = 60, SAFE = 80 };
typedef struct {
    int32_t x, y, vx, vy;               // y: the feet
    uint8_t air, left, coyote, buffer;  // air: not standing; left: faces left; coyote: can still jump; buffer: A was just pressed
    uint8_t stun, safe, wait, shove;    // countdowns: can't move, can't be hit, until the next shove, the shove itself
    uint8_t drop, soot, flash, walk;    // falling through a platform, black from coal, score panel blinks, moved
} Man;
typedef struct { int32_t x, y; int16_t vx, vy, t; uint8_t kind, lying, lock, owner, dropped; } Item; // x, y: the middle
typedef struct { int16_t x, y; uint8_t kind, t; } Fx;
typedef struct { Man man[MAXP]; Item item[ITEMS]; Fx fx[FXS]; int32_t next_item, next_fx, spawn, last_x; } Cookies;

static const int16_t plat[PLATFORMS][2] = { { 16, 121 }, { 160, 121 }, { 88, 86 } }; // left edge, top

static void effect(Cookies *g, int kind, int x, int y) {
    g->fx[g->next_fx] = (Fx){ (int16_t)x, (int16_t)y, (uint8_t)kind, 0 };
    g->next_fx = (g->next_fx + 1) % FXS;
}
static Item *new_item(Cookies *g) { // a free place, or else the oldest
    for (int i = 0; i < ITEMS && g->item[g->next_item].kind; i++) g->next_item = (g->next_item + 1) % ITEMS;
    Item *it = &g->item[g->next_item];
    g->next_item = (g->next_item + 1) % ITEMS;
    memset(it, 0, sizeof *it);
    return it;
}
static int floor_under(int x, int y) { // in pixels: what something at x, y lands on
    int best = GROUND;
    for (int i = 0; i < PLATFORMS; i++) if (x >= plat[i][0] && x < plat[i][0] + PLAT_W && plat[i][1] >= y && plat[i][1] < best) best = plat[i][1];
    return best;
}

static void start(void *state, Match *m) {
    Cookies *g = state;
    int spot = rnd(m, m->players), dir = rnd(m, 2) ? 1 : m->players - 1; // who stands where is luck
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        Man *a = &g->man[p];
        a->x = (120 + (spot * 2 - m->players + 1) * 27) * ONE;
        a->y = GROUND * ONE;
        a->left = a->x > 120 * ONE;
        spot = (spot + dir) % m->players;
    }
    g->spawn = 1;
    g->last_x = 120;
}

static void lose(Cookies *g, Match *m, int p, int count) { // cookies fly out of your arms
    Man *a = &g->man[p];
    if (count > m->score[p]) count = m->score[p];
    m->score[p] -= count;
    int side = rnd(m, 2) ? 1 : -1;
    for (int i = 0; i < count; i++, side = -side) {
        Item *it = new_item(g);
        it->kind = COOKIE;
        it->x = a->x; it->y = a->y - 22 * ONE;
        it->vx = (int16_t)(side * (200 + rnd(m, 220)));
        it->vy = (int16_t)(-620 - rnd(m, 160));
        it->lock = 50; it->owner = (uint8_t)p; it->dropped = 1;
    }
    if (count) a->flash = 20;
}

static void move(Cookies *g, Match *m, int p) {
    Man *a = &g->man[p];
    int held = m->held[p], pressed = m->pressed[p];
    uint8_t *down[] = { &a->coyote, &a->buffer, &a->stun, &a->safe, &a->wait, &a->shove, &a->drop, &a->soot, &a->flash };
    for (int i = 0; i < 9; i++) if (*down[i]) --*down[i];
    if (a->stun) held = pressed = 0;
    int dir = !!(held & BTN_RIGHT) - !!(held & BTN_LEFT), push = a->air ? 36 : 56;
    if (dir) {
        a->left = dir < 0;
        if (a->vx * dir < 0) push *= 2; // quick turns
        int fast = a->vx * dir; // after a shove you can be faster than RUN for a moment
        a->vx = dir * (fast > RUN + 20 ? fast - 20 : fast + push > RUN ? RUN : fast + push);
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
    if (pressed & BTN_B && !a->wait) {
        a->wait = SHOVE_WAIT; a->shove = 14;
        a->vx += a->left ? -260 : 260;
        sfx(m, SFX_WHOOSH, p);
    }
    if (pressed & BTN_DOWN && !a->air && a->y < GROUND * ONE) { a->drop = 12; a->coyote = 0; }
    // rising is slow while A is held, so a tap is a small hop
    a->vy += a->vy >= 0 ? 58 : held & BTN_A || a->stun ? 44 : 110;
    if (a->vy > 1150) a->vy = 1150;
    a->x += a->vx;
    if (a->x < 8 * ONE || a->x > (GW - 8) * ONE) { a->x = clampi(a->x, 8 * ONE, (GW - 8) * ONE); a->vx = -a->vx / 3; }
    int old = a->y, was_air = a->air;
    a->y += a->vy;
    a->air = 1;
    if (a->vy >= 0) {
        int top = GROUND * ONE;
        for (int i = 0; i < PLATFORMS && !a->drop; i++) {
            int x = a->x / ONE - plat[i][0], y = plat[i][1] * ONE;
            if (x >= -4 && x < PLAT_W + 4 && old <= y && y < top) top = y;
        }
        if (a->y >= top) {
            if (was_air && a->vy > 500) { sfx(m, SFX_LAND, p); effect(g, PUFF, a->x / ONE, top / ONE - 2); }
            a->y = top; a->vy = 0; a->air = 0;
        }
    }
}

// Shoves and head bounces. First look at everyone, then do it, so two people who hit each other both fall over.
static void fights(Cookies *g, Match *m) {
    int side[MAXP] = { 0 }, shoved[MAXP] = { 0 }, stomped[MAXP] = { 0 }, bounce[MAXP] = { 0 };
    for (int p = 0; p < MAXP; p++) for (int q = 0; q < MAXP; q++) {
        if (p == q || !m->here[p] || !m->here[q]) continue;
        const Man *a = &g->man[p], *b = &g->man[q];
        int dx = (b->x - a->x) / ONE, dy = (b->y - a->y) / ONE, face = a->left ? -1 : 1;
        if (a->shove > 14 - SHOVE_ACTIVE && !b->safe && dx * face >= -4 && dx * face < 23 && abs(dy) < 20) { shoved[q] = 1; side[q] += face; }
        // falling faster than they are, with the feet around their hat
        if (a->vy > 150 && a->vy > b->vy && a->air && abs(dx) < 13 && dy >= 17 && dy <= 29) { bounce[p] = 1; if (!b->safe) stomped[q] = 1; }
    }
    for (int p = 0; p < MAXP; p++) {
        Man *a = &g->man[p];
        if (bounce[p]) {
            a->vy = -900; a->air = 1;
            sfx(m, SFX_BOUNCE, p);
            effect(g, BONK, a->x / ONE, a->y / ONE);
        }
        if (!shoved[p] && !stomped[p]) continue;
        a->safe = SAFE;
        a->stun = shoved[p] ? 26 : 16;
        if (shoved[p]) {
            a->vx = clampi(side[p], -1, 1) * 620; a->vy = -480; a->air = 1;
            effect(g, BONK, a->x / ONE, a->y / ONE - 14);
        }
        sfx(m, SFX_BUMP, EVERYONE);
        lose(g, m, p, shoved[p] ? clampi(2 + m->score[p] / 12, 2, 5) : 1);
    }
}

static void catch_item(Cookies *g, Match *m, Item *it) {
    int best = -1, near = 99999, ties = 1, x = it->x / ONE, y = it->y / ONE;
    for (int p = 0; p < MAXP; p++) { // the closest person gets it, luck decides when it's equal
        const Man *a = &g->man[p];
        if (!m->here[p] || a->stun || (it->dropped && it->lock && (it->owner == p || it->lock > 34)) || (it->kind == COAL && a->safe)) continue;
        int reach = it->kind == COAL ? 10 : it->kind == GIANT ? 16 : 14, dx = abs(a->x / ONE - x), dy = y - (a->y / ONE - 14);
        if (dx >= reach || dy < -19 || dy > 18) continue;
        int far = dx * 2 + abs(dy);
        if (far < near) { near = far; best = p; ties = 1; }
        else if (far == near && !rnd(m, ++ties)) best = p;
    }
    if (best < 0) return;
    Man *a = &g->man[best];
    a->flash = 14;
    if (it->kind == COAL) {
        m->score[best] = m->score[best] > 2 ? m->score[best] - 2 : 0;
        a->stun = 45; a->safe = SAFE + 20; a->soot = 80; a->vx = 0;
        sfx(m, SFX_HURT, best);
        effect(g, SOOT, x, y); effect(g, MINUS2, a->x / ONE, a->y / ONE - 36);
    } else {
        int giant = it->kind == GIANT;
        m->score[best] += giant ? 5 : it->kind == STAR ? 3 : 1;
        sfx(m, it->kind == COOKIE ? SFX_POINT : SFX_PERFECT, best);
        if (giant) { sfx(m, SFX_CHOMP, EVERYONE); effect(g, BONK, x - 8, y - 12); effect(g, BONK, x + 8, y - 4); a->flash = 30; }
        effect(g, giant ? PLUS5 : it->kind == STAR ? PLUS3 : SPARK, x, y - 4);
    }
    it->kind = NOTHING;
}

// The giant runs, turns at the edges and hops over people who come close. Then he needs a moment before the next hop.
static void giant(Cookies *g, Match *m, Item *it) {
    int leaving = ++it->t > GIANT_STAYS, land = floor_under(it->x / ONE, it->y / ONE + 7), close = 0;
    for (int p = 0; p < MAXP; p++) {
        const Man *a = &g->man[p];
        close |= m->here[p] && !a->stun && abs(a->x - it->x) < 30 * ONE && abs(a->y - 7 * ONE - it->y) < 24 * ONE;
    }
    if (it->lying && close && !it->lock) {
        it->vy = -1120; it->lock = (uint8_t)(45 + rnd(m, 30));
        sfx(m, SFX_BOUNCE, EVERYONE);
        effect(g, PUFF, it->x / ONE, land - 2);
    }
    it->vy += 58;
    it->x += it->vx; it->y += it->vy;
    it->lying = it->vy > 0 && it->y / ONE + 7 >= land; // here: he stands on something
    if (it->lying) { it->y = (land - 7) * ONE; it->vy = 0; }
    if (!leaving && it->x < 14 * ONE) it->vx = GIANT_RUN;
    if (!leaving && it->x > (GW - 14) * ONE) it->vx = -GIANT_RUN;
    if (it->x < -16 * ONE || it->x > (GW + 16) * ONE) it->kind = NOTHING;
}

static void step(void *state, Match *m) {
    Cookies *g = state;
    int left = LENGTH - m->tick, rain = left <= RAIN;
    if (left == RAIN) { sfx(m, SFX_BELLS, EVERYONE); g->spawn = 1; }
    if (left <= 300 && left > 0 && left % 60 == 0) sfx(m, SFX_COUNTDOWN, EVERYONE);
    for (int i = 0; i < FXS; i++) if (g->fx[i].kind && ++g->fx[i].t >= (g->fx[i].kind >= PLUS3 ? 45 : 18)) g->fx[i].kind = NOTHING;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) move(g, m, p);
    fights(g, m);

    if (--g->spawn <= 0 && left > 60) { // more people, more cookies
        g->spawn = (rain ? 22 : m->tick < 1500 ? 76 : 64) / clampi(count_here(m), 2, 4) + rnd(m, rain ? 3 : 10);
        Item *it = new_item(g);
        int luck = rnd(m, 100), x = 12 + rnd(m, 217);
        if (abs(x - g->last_x) < 30) x = 12 + (x + 80) % 217; // not twice in the same place
        g->last_x = x;
        it->kind = luck < 10 ? STAR : luck < (rain ? 18 : 28) && m->tick > 120 ? COAL : COOKIE;
        it->x = x * ONE; it->y = 4 * ONE;
        it->vy = (int16_t)(rain ? 380 + rnd(m, 120) : 230 + m->tick / 30 + rnd(m, 70));
    }
    if (m->tick == GIANT_1 || m->tick == GIANT_2) {
        Item *it = new_item(g);
        int right = rnd(m, 2);
        it->kind = GIANT;
        it->x = (right ? GW + 14 : -14) * ONE; it->y = (GROUND - 7) * ONE;
        it->vx = right ? -GIANT_RUN : GIANT_RUN;
        sfx(m, SFX_DOORMAT, EVERYONE);
    }
    for (int i = 0; i < ITEMS; i++) {
        Item *it = &g->item[i];
        if (!it->kind) continue;
        if (it->lock) it->lock--;
        if (it->kind == GIANT) giant(g, m, it);
        else if (it->lying) { if (++it->t > (rain ? 150 : 260)) { it->kind = NOTHING; continue; } }
        else {
            int old = it->y / ONE + 7, land = floor_under(it->x / ONE, old);
            if (it->dropped) it->vy += 36; // dropped cookies fly in a curve, the others fall evenly
            if (it->vy > 800) it->vy = 800;
            it->x += it->vx; it->y += it->vy;
            if (it->x < 8 * ONE || it->x > (GW - 8) * ONE) { it->x = clampi(it->x, 8 * ONE, (GW - 8) * ONE); it->vx = -it->vx; }
            if (it->vy > 0 && it->y / ONE + 7 >= land) {
                it->y = (land - 7) * ONE; it->vx = it->vy = 0; it->lying = 1;
                effect(g, it->kind == COAL ? SOOT : PUFF, it->x / ONE, land - 3);
                if (it->kind == COAL) { it->kind = NOTHING; continue; }
            }
        }
        if (it->kind && (it->kind != GIANT || it->t > 40)) catch_item(g, m, it); // waiting at the edge for the giant is no use
    }
    if (left <= 1) m->over = 1;
}

// ---- the picture
static const char *const star_art[] = {
    "......k......", ".....kYk.....", ".....kYk.....", "....kYYYk....", "kkkkkYwYkkkkk", "kYYYYRYYGYYyk", ".kYYYYYYYYyk.", "..kYGYYYRyk..", "..kYYYYYYyk..",
    ".kYYYYyYYYyk.", ".kYYykkkyYyk.", "kYykk...kkyyk", "kkk.......kkk" };
static const char *const coal_art[] = {
    "....EEEEE....", "..EEkkkkkEE..", ".EkkeekkkkkE.", ".EkeEekkekkE.", "EkkeekkkkkkkE", "EkkkkkkkeekkE", "EkkkkekkeEekE", "EkekkkkkkekkE", ".EkkkkkekkkE.", "..EEkkkkkEE..", "....EEEEE...." };
static const char *const mitten[] = { ".kkkkk..", "kRRRRRk.", "kRRRRRRk", "kRRRRRRk", "krRRRRk.", ".kkkkk.." };

// One cookie for every 5 points, at most 10. It leans back when you run and wobbles. Returns how high it is
static int tower(const Man *a, int score, int x, int y, int tick) {
    int n = clampi((score + 4) / 5, 0, 10);
    for (int i = 0; i < n; i++) {
        int cx = x - a->vx * i / 1000 + isin(tick * (a->stun ? 12 : 3) + i * 20) * i / (a->stun ? 500 : 1400), cy = y - i * 3;
        rect(cx - 5, cy - 2, 11, 4, RGB(64, 32, 24)); rect(cx - 4, cy - 2, 9, 3, RGB(208, 128, 56));
        rect(cx - 4, cy - 1, 9, 1, i % 3 == 2 ? RGB(248, 144, 168) : RGB(248, 232, 200));
    }
    return n * 3;
}

static void person(const Cookies *g, const Match *m, int p, int me, int best) {
    const Man *a = &g->man[p];
    const Sheet *s = &art_people[m->who[p]];
    int x = a->x / ONE, y = a->y / ONE - 16, f = MAN_SIDE, flip = a->left;
    if (m->over && m->score[p] == best && best) f = MAN_CHEER;
    else if (a->stun) f = a->air ? MAN_DOWN : MAN_SIT;
    else if (a->air || a->shove) f = MAN_SIDE + 1;
    else if (a->walk) f = MAN_SIDE + walk_frame(a->walk);
    else if (!m->tick) f = MAN_DOWN;
    if (f < MAN_SIDE || f == MAN_SIT || f == MAN_CHEER) flip = 0;
    // an outline in your own color. After a hit it blinks: you can't be hit again
    int color = a->safe && !a->stun && m->tick / 4 & 1 ? RGB(248, 248, 248) : seat_color[p];
    sprite_flat(s, f, x - 1, y, flip, color); sprite_flat(s, f, x + 1, y, flip, color);
    sprite_flat(s, f, x, y - 1, flip, color); sprite_flat(s, f, x, y + 1, flip, color);
    if (a->soot > 66 || (a->soot && a->soot / 5 & 1)) sprite_flat(s, f, x, y, flip, RGB(40, 40, 48)); else sprite(s, f, x, y, flip);
    if (a->shove) art(mitten, 6, x + (a->left ? -1 : 1) * (a->shove > 10 ? 18 - a->shove : a->shove > 4 ? 12 : 8), y + 5, a->left);
    if (a->stun) for (int i = 0; i < 3; i++) { int w = m->tick * 6 + i * 85; sprite(&art_bits, 3, x + icos(w) * 9 / 256, y - 13 + isin(w) * 3 / 256, 0); }
    int top = 0; // where the head starts: people aren't equally tall
    while (top < 20 && s->px[(f * s->h + top) * s->w + s->w / 2] == CLEAR) top++;
    int high = tower(a, m->score[p], x, y - 17 + top, m->tick);
    if (p == me) sprite(&art_arrow, m->tick / 16 & 1, x, y - 23 - high, 0);
    else person_tag(m, p, x, y - 20 - high, me);
}

static void scene(const Match *m, int rain) {
    fill(RGB(16, 24, 72));
    for (int i = 0; i < 26; i++) if ((m->tick / 24 + i) % 9) rect(i * 67 % 240, 16 + i * 29 % 38, 1, 1, i % 3 ? RGB(136, 144, 208) : RGB(248, 248, 248));
    sprite(&art_title, 0, 120, 144, 0);
    shade(0, 0, GW, GROUND, RGB(16, 20, 64), 14); // darker, so the cookies stand out
    for (int i = 0; i < 24; i++) { // snow
        int y = (i * 53 + m->tick * (2 + i % 3) / (rain ? 3 : 6)) % 146 + 14, x = (i * 71 + isin(m->tick + i * 40) / 40 + 240) % 240;
        rect(x, y, 1 + i % 2, 1 + i % 2, RGB(168, 184, 232));
    }
    // the snow we stand on
    rect(0, GROUND - 1, GW, 1, RGB(40, 48, 104)); rect(0, GROUND, GW, 20, RGB(240, 248, 248)); rect(0, 168, GW, 12, RGB(200, 216, 248));
    for (int i = 0; i < 8; i++) disc(i * 34 + 2, 168, 14, 3 + i % 2, RGB(240, 248, 248));
    for (int i = 0; i < 14; i++) rect(i * 53 % 236, 173 + i * 5 % 7, 5, 1, RGB(160, 184, 232));
    // gingerbread platforms, two of them on candy cane posts
    for (int i = 0; i < 2; i++) for (int k = 0; k < 2; k++) {
        int x = plat[i][0] + 8 + k * 44, y = plat[i][1] + 10;
        rect(x - 1, y, 6, GROUND + 2 - y, RGB(32, 24, 48)); rect(x, y, 4, GROUND + 1 - y, RGB(232, 232, 240));
        for (int j = y; j < GROUND - 2; j += 7) for (int c = 0; c < 4; c++) rect(x + c, j + 3 - c, 1, 3, RGB(208, 40, 56));
    }
    for (int i = 0; i < PLATFORMS; i++) for (int k = 0; k < 2; k++) sprite(&art_platforms, 11, plat[i][0] + 16 + k * 32, plat[i][1] + 5, 0);
}

static void shadow(int x, int land, int w, int color) { rect(x - w, land, w * 2 + 1, 2, color); rect(x - w + 1, land + 2, w * 2 - 1, 1, color); }

static void draw(const void *state, const Match *m, int me) {
    const Cookies *g = state;
    int left = LENGTH - m->tick, rain = left <= RAIN, best = 0, n = 0;
    char t[16];
    for (int p = 0; p < MAXP; p++) if (m->here[p] && m->score[p] > best) best = m->score[p];
    scene(m, rain);
    for (int i = 0; i < ITEMS; i++) { // shadows: they grow until the landing. Coal has a red one
        const Item *it = &g->item[i];
        if (!it->kind || (it->lying && it->kind != GIANT)) continue;
        int x = it->x / ONE, y = it->y / ONE, land = floor_under(x, y + 7), w = it->kind == GIANT ? 10 : clampi(8 - (land - y) / 20, 2, 7);
        shadow(x, land, w, it->kind == COAL ? RGB(216, 40, 48) : it->kind == STAR ? RGB(232, 168, 16) : RGB(96, 112, 176));
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) {
        int x = g->man[p].x / ONE, land = floor_under(x, g->man[p].y / ONE);
        shadow(x, land, 7, RGB(96, 112, 176));
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p] && p != me) person(g, m, p, me, best);
    if (me >= 0 && m->here[me]) person(g, m, me, me, best); // you in front
    for (int i = 0; i < ITEMS; i++) {
        const Item *it = &g->item[i];
        int x = it->x / ONE, y = it->y / ONE;
        if (it->kind == GIANT) {
            sprite_big(&art_gingerbread, it->lying && m->tick / 6 & 1 ? 2 : 3, x, y - 8, it->vx < 0, 2);
            if (it->t < 90 || it->t / 16 % 3) text(clampi(x, 16, 224), y - 31, "+5", YELLOW);
            continue;
        }
        if (!it->kind || (it->lying && it->t > (rain ? 90 : 190) && it->t / 4 & 1)) continue;
        if (it->kind == COOKIE) sprite(&art_gingerbread, it->lying ? 4 : (m->tick / 10 + i) & 1 ? 2 : 3, x, y, i & 1);
        else if (it->kind == COAL) art(coal_art, 11, x, y, m->tick / 10 & 1);
        else { art(star_art, 13, x, y, 0); if (m->tick / 8 % 3 == 0) sprite(&art_bits, 2, x + 5, y - 5, 0); }
    }
    for (int i = 0; i < FXS; i++) {
        const Fx *f = &g->fx[i];
        int k = f->t;
        if (f->kind == PUFF) for (int s = -1; s < 2; s += 2) sprite(&art_puff, k / 6, f->x + s * (4 + k / 2), f->y - k / 6, 0);
        if (f->kind == SOOT) for (int j = 0; j < 6; j++) disc(f->x + icos(j * 43) * (3 + k / 2) / 256, f->y + isin(j * 43) * (3 + k / 2) / 256, 4 - k / 5, 4 - k / 5, j & 1 ? RGB(24, 24, 32) : RGB(80, 80, 96));
        if (f->kind == SPARK) sprite(&art_stars, k < 10 ? 0 : 1, f->x, f->y - k / 2, 0);
        if (f->kind == BONK) sprite(&art_stars, k < 10 ? 2 : 1, f->x, f->y, 0);
        if (f->kind == PLUS3) text(f->x, f->y - 10 - k / 3, "+3", YELLOW);
        if (f->kind == PLUS5) text_big(clampi(f->x, 20, 220), f->y - 18 - k / 3, "+5", YELLOW, 2);
        if (f->kind == MINUS2) text(f->x, f->y - k / 3, "-2", RED);
    }
    if (rain && left > RAIN - 100 && (left / 8 % 4 || left < RAIN - 40)) text(120, 32, "Cookie rain!", YELLOW);
    int since = m->tick - (m->tick < GIANT_2 ? GIANT_1 : GIANT_2);
    if (since > 0 && since < 100) text(120, 32, "Catch the giant!", YELLOW);
    // the top: the time in the middle, two panels on each side. The leader's number is yellow
    rect(0, 0, GW, 15, RGB(16, 16, 40));
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int right = m->players <= 2 ? n : n / 2, x = m->players <= 2 ? n * 138 + 25 : n * 52 + right * 32;
        const Man *a = &g->man[p];
        n++;
        rect(x + 1, 0, 50, 14, a->flash / 4 & 1 ? RGB(248, 248, 248) : p == me ? RGB(248, 224, 48) : seat_shade[p]);
        rect(x + 2, 1, 48, 12, seat_shade[p]); shade(x + 2, 1, 48, 12, RGB(16, 16, 40), 16); rect(x + 2, 1, 4, 12, seat_color[p]);
        sprite(&art_mini[m->who[p]], MINI_DOWN, x + 15, 8, 0);
        snprintf(t, sizeof t, "%d", (int)m->score[p]);
        text(x + 35, 7, t, best && m->score[p] == best ? YELLOW : WHITE);
    }
    snprintf(t, sizeof t, "%d", clampi((left + 58) / 60, 0, 60));
    text(120, 7, t, rain ? RED : WHITE);
}

const GameDef game_cookies = { "Cookie Grab", "Catch cookies: star 3, coal -2", { "+: Run", "A: Jump (hold: higher)", "B: Shove! Tall towers drop more" },
                               4, 0, SONG_CATCH, GAME(Cookies), start, step, draw };
