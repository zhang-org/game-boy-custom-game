// Cookie Grab: a side view snow village where cookies fall from the sky. Run, jump and catch them for 60 seconds.
// Gingerbread is 1 point, a golden star cookie 3, coal is -2 and stuns you. A shadow shows where each thing will land.
// You carry your cookies in a tower on your head. B shoves the person in front of you: they drop 2 cookies, or up to 5
// from a tall tower, so the leader (with the crown) is the best one to shove. With 2 people a shove is weaker: there's nobody
// else to pick on, and someone who never shoves must be able to win. Landing on a head makes them drop 1. Scores never go below 0.
// A shove jumps ahead and then slows you down for a moment: shoving all the time isn't a way to run faster.
// Teams: the cookies of a team count together. No shoving team mates, but you can bounce on their heads. Someone who plays
// alone against 2 gets everything double.
// Twice a giant gingerbread man runs in and hops away from everyone: touch him for 5. He leaves after 8 seconds.
// Down drops through a platform. In the last 10 seconds it rains cookies.
#include "../park.h"

enum { LENGTH = 3600, RAIN = 600, ITEMS = 56, FXS = 16, GROUND = 160, PLATFORMS = 3, PLAT_W = 64 };
enum { NOTHING, COOKIE, STAR, COAL, GIANT };
enum { PUFF = 1, SOOT, SPARK, BONK, PLUS, BIG_PLUS, MINUS2 }; // from PLUS on: words, they stay longer
enum { GIANT_1 = 1080, GIANT_2 = 2100, GIANT_STAYS = 480, GIANT_RUN = 350 }; // when he comes, how long he stays, his speed
enum { RUN = 410, JUMP = 1080, SHOVE_ACTIVE = 8, SHOVE_TIME = 14, SHOVE_SLOW = 14, SHOVE_WAIT = 60, SOON = 8, SAFE = 80, SAFE_2 = 220 }; // SAFE_2: with 2 people
typedef struct {
    int32_t x, y, vx, vy;               // y: the feet
    uint8_t air, left, coyote, buffer;  // air: not standing; left: faces left; coyote: can still jump; buffer: A was just pressed
    uint8_t stun, safe, wait, shove;    // countdowns: can't move, can't be hit, until the next shove, the shove itself
    uint8_t drop, soot, flash, walk;    // falling through a platform, black from coal, score panel blinks, moved
    int16_t pile;                       // the points this person carries. It still counts for the team after they leave
    uint8_t mark;                       // 1 to 4: the shape that goes with them, 0: not in this game
    uint8_t soon;                       // B was just pressed
} Man;
typedef struct { int32_t x, y; int16_t vx, vy, t; uint8_t kind, lying, lock, owner, dropped, zero; } Item; // x, y: the middle. zero: no padding, everyone's state must be the same
typedef struct { int16_t x, y; uint8_t kind, t, n, zero; } Fx; // n: the number after the +
typedef struct { Man man[MAXP]; Item item[ITEMS]; Fx fx[FXS]; int32_t next_item, next_fx, spawn, last_x; } Cookies;

static const int16_t plat[PLATFORMS][2] = { { 16, 121 }, { 160, 121 }, { 88, 86 } }; // left edge, top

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
static int floor_under(int x, int y, int edge) { // in pixels: what something at x, y lands on. People can stand 4 pixels (edge) over the side
    int best = GROUND;
    for (int i = 0; i < PLATFORMS; i++) if (x >= plat[i][0] - edge && x < plat[i][0] + PLAT_W + edge && plat[i][1] >= y && plat[i][1] < best) best = plat[i][1];
    return best;
}

static void start(void *state, Match *m) {
    Cookies *g = state;
    int spot = rnd(m, m->players), dir = rnd(m, 2) ? 1 : m->players - 1, n = 0; // who stands where is luck
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        Man *a = &g->man[p];
        a->x = (120 + (spot * 2 - m->players + 1) * 27) * ONE;
        a->y = GROUND * ONE;
        a->left = a->x > 120 * ONE;
        a->mark = (uint8_t)(n++ % 4 + 1);
        spot = (spot + dir) % m->players;
    }
    for (int i = 0; i < 9; i++) { // the first ones already lie there: 3 on the snow and 2 on every platform, the same left and right
        Item *it = new_item(g);
        it->kind = COOKIE; it->lying = 1;
        it->x = (i < 3 ? 66 + i * 54 : plat[(i - 3) / 2][0] + 16 + i % 2 * 32) * ONE;
        it->y = ((i < 3 ? GROUND : plat[(i - 3) / 2][1]) - 7) * ONE;
    }
    g->spawn = 1;
    g->last_x = 120;
}

static void lose(Cookies *g, Match *m, int p, int count) { // cookies fly off your tower
    Man *a = &g->man[p];
    if (count > a->pile) count = a->pile;
    a->pile = (int16_t)(a->pile - count);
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
    uint8_t *down[] = { &a->coyote, &a->buffer, &a->stun, &a->safe, &a->wait, &a->shove, &a->drop, &a->soot, &a->flash, &a->soon };
    for (int i = 0; i < 10; i++) if (*down[i]) --*down[i];
    if (a->stun) held = pressed = 0;
    int dir = !!(held & BTN_RIGHT) - !!(held & BTN_LEFT), push = a->air ? 36 : 56;
    int run = !a->shove && a->wait > SHOVE_WAIT - SHOVE_TIME - SHOVE_SLOW ? RUN * 2 / 3 : RUN;
    if (dir) {
        a->left = dir < 0;
        if (a->vx * dir < 0) push *= 2; // quick turns
        int fast = a->vx * dir; // after a shove you can be faster than RUN for a moment
        a->vx = dir * (fast > run + 20 ? fast - 20 : fast + push > run ? run : fast + push);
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
    if (pressed & BTN_B) a->soon = SOON + 1; // a moment too early still counts
    if (a->soon && !a->wait && !a->stun) {
        a->wait = SHOVE_WAIT; a->shove = SHOVE_TIME; a->soon = 0;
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
    int side[MAXP] = { 0 }, shoved[MAXP] = { 0 }, stomped[MAXP] = { 0 }, bounce[MAXP] = { 0 }, two = count_here(m) <= 2;
    for (int p = 0; p < MAXP; p++) for (int q = 0; q < MAXP; q++) {
        if (p == q || !m->here[p] || !m->here[q]) continue;
        const Man *a = &g->man[p], *b = &g->man[q];
        int dx = (b->x - a->x) / ONE, dy = (b->y - a->y) / ONE, face = a->left ? -1 : 1;
        if (a->shove > SHOVE_TIME - SHOVE_ACTIVE && !b->safe && !mates(m, p, q) && dx * face >= -4 && dx * face < 23 && abs(dy) < 20) { shoved[q] = 1; side[q] += face; }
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
        if (!shoved[p] && !stomped[p]) continue;
        a->safe = two ? SAFE_2 : SAFE;
        a->stun = shoved[p] ? 26 : 16;
        if (shoved[p]) {
            a->vx = clampi(side[p], -1, 1) * 620; a->vy = -480; a->air = 1;
            effect(g, BONK, a->x / ONE, a->y / ONE - 14);
        }
        sfx(m, SFX_BUMP, EVERYONE);
        lose(g, m, p, shoved[p] ? two ? 2 : clampi(2 + a->pile / 12, 2, 5) : 1);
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
        a->pile = a->pile > 2 ? a->pile - 2 : 0;
        a->stun = 45; a->safe = SAFE + 20; a->soot = 80; a->vx = 0;
        sfx(m, SFX_HURT, best);
        effect(g, SOOT, x, y); effect(g, MINUS2, a->x / ONE, a->y / ONE - 36);
    } else {
        int giant = it->kind == GIANT, n = (giant ? 5 : it->kind == STAR ? 3 : 1) * (helped(m, m->team[best]) ? 2 : 1);
        a->pile = (int16_t)(a->pile + n);
        sfx(m, it->kind == COOKIE ? SFX_POINT : SFX_PERFECT, best);
        if (giant) { sfx(m, SFX_CHOMP, EVERYONE); effect(g, BONK, x - 8, y - 12); effect(g, BONK, x + 8, y - 4); a->flash = 30; }
        effect_n(g, giant ? BIG_PLUS : n > 1 ? PLUS : SPARK, x, y - 4, n);
    }
    it->kind = NOTHING;
}

// The giant runs, turns at the edges and hops over people who come close. Then he needs a moment before the next hop.
static void giant(Cookies *g, Match *m, Item *it) {
    int leaving = ++it->t > GIANT_STAYS, land = floor_under(it->x / ONE, it->y / ONE + 7, 0), close = 0;
    for (int p = 0; p < MAXP; p++) {
        const Man *a = &g->man[p];
        close |= m->here[p] && !a->stun && abs(a->x - it->x) < 30 * ONE && abs(a->y - 7 * ONE - it->y) < 24 * ONE;
    }
    if (it->lying && close && !it->lock) {
        it->vy = -1120; it->lock = (uint8_t)(45 + rnd(m, 30));
        sfx(m, SFX_HOP, EVERYONE);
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
    for (int i = 0; i < FXS; i++) if (g->fx[i].kind && ++g->fx[i].t >= (g->fx[i].kind >= PLUS ? 45 : 18)) g->fx[i].kind = NOTHING;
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
        sfx(m, SFX_RUMBLE, EVERYONE);
    }
    for (int i = 0; i < ITEMS; i++) {
        Item *it = &g->item[i];
        if (!it->kind) continue;
        if (it->lock) it->lock--;
        if (it->kind == GIANT) giant(g, m, it);
        else if (it->lying) { if (++it->t > (rain ? 150 : 260)) { it->kind = NOTHING; continue; } }
        else {
            int old = it->y / ONE + 7, land = floor_under(it->x / ONE, old, 0);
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
    int sum[2] = { 0, 0 };
    for (int p = 0; p < MAXP; p++) sum[m->team[p] & 1] += g->man[p].pile;
    for (int p = 0; p < MAXP; p++) if (g->man[p].mark) m->score[p] = m->teams ? sum[m->team[p] & 1] : g->man[p].pile;
    if (left <= 1 || (m->teams && (!team_count(m, 0) || !team_count(m, 1)))) m->over = 1; // or a whole team left
}

// ---- the picture
static const char *const star_art[] = {
    "......k......", ".....kYk.....", ".....kYk.....", "....kYYYk....", "kkkkkYwYkkkkk", "kYYYYRYYGYYyk", ".kYYYYYYYYyk.", "..kYGYYYRyk..", "..kYYYYYYyk..",
    ".kYYYYyYYYyk.", ".kYYykkkyYyk.", "kYykk...kkyyk", "kkk.......kkk" };
static const char *const coal_art[] = { // hot, so it stands out in the dark
    "....RRRRR....", "..RRkkkkkRR..", ".RkkkkOkkkkR.", ".RkOkkkOkkkR.", "RkkOOkkkkOkkR", "RkkkkYOkkkOkR", "RkOkkkYkkkkkR", "RkkOkkkkOOkkR", ".RkkkkOkkkkR.", "..RRkkkkkRR..", "....RRRRR...." };
static const char *const crown[] = { "k...k...k", "kk.kYk.kk", "kYkYYYkYk", "kYYYRYYYk", "kyyyyyyyk", "kkkkkkkkk" };
static const char *const mitten[] = { ".kkkkk..", "kRRRRRk.", "kRRRRRRk", "kRRRRRRk", "krRRRRk.", ".kkkkk.." };

// Everyone has a shape too, not just a color: circle, square, triangle, diamond. It's over their head and at their score
static void shape(int kind, int cx, int cy, int r, int color) {
    for (int d = -r; d <= r; d++) { int w = kind == 1 ? clampi(r + 1 - abs(d), 0, r) : kind == 2 ? r : kind == 3 ? (d + r + 1) / 2 : r - abs(d); rect(cx - w, cy + d, w * 2 + 1, 1, color); }
}

// One cookie for every 5 points, at most 10, and the crown. It leans back when you run and wobbles. Returns how high it is
static int tower(const Man *a, int x, int y, int tick, int color, int king) {
    int n = clampi((a->pile + 4) / 5, 0, 10), cx = x;
    for (int i = 0; i < n; i++) {
        int cy = y - i * 3;
        cx = x - a->vx * i / 1000 + isin(tick * (a->stun ? 12 : 3) + i * 20) * i / (a->stun ? 500 : 1400);
        rect(cx - 5, cy - 2, 11, 4, RGB(64, 32, 24)); rect(cx - 4, cy - 2, 9, 3, RGB(208, 128, 56));
        rect(cx - 4, cy - 1, 9, 1, i & 1 ? color : RGB(248, 232, 200));
    }
    if (king) art(crown, 6, cx, y - n * 3 - 2, 0);
    return n * 3 + king * 5;
}

static int pose(const Man *a, const Match *m, int p, int best) {
    if (m->over && m->score[p] == best && best) return MAN_CHEER;
    if (a->stun) return a->air ? MAN_DOWN : MAN_SIT;
    if (a->air || a->shove) return MAN_SIDE + 1;
    if (a->walk) return MAN_SIDE + walk_frame(a->walk);
    return m->tick ? MAN_SIDE : MAN_DOWN;
}
static int carry(const Cookies *g, const Match *m, int p, int best, int king) { // their tower. Returns where the arrow or shape goes
    const Man *a = &g->man[p];
    const Sheet *s = &art_people[m->who[p]];
    int y = a->y / ONE - 16, f = pose(a, m, p, best), top = 0; // where the head starts: people aren't equally tall
    while (top < 20 && s->px[(f * s->h + top) * s->w + s->w / 2] == CLEAR) top++;
    return y - 21 - tower(a, a->x / ONE, y - 17 + top, m->tick, color_of(m, p), king);
}
static void person(const Cookies *g, const Match *m, int p, int best) {
    const Man *a = &g->man[p];
    const Sheet *s = &art_people[m->who[p]];
    int x = a->x / ONE, y = a->y / ONE - 16, f = pose(a, m, p, best), flip = a->left;
    if (f < MAN_SIDE || f == MAN_SIT || f == MAN_CHEER) flip = 0;
    // an outline in your own color. After a hit it blinks: you can't be hit again
    int color = a->safe && !a->stun && m->tick / 4 & 1 ? RGB(248, 248, 248) : color_of(m, p);
    sprite_flat(s, f, x - 1, y, flip, color); sprite_flat(s, f, x + 1, y, flip, color);
    sprite_flat(s, f, x, y - 1, flip, color); sprite_flat(s, f, x, y + 1, flip, color);
    if (a->soot > 66 || (a->soot && a->soot / 5 & 1)) sprite_flat(s, f, x, y, flip, RGB(40, 40, 48)); else sprite(s, f, x, y, flip);
    if (a->stun) for (int i = 0; i < 3; i++) { int w = m->tick * 6 + i * 85; sprite(&art_bits, 3, x + icos(w) * 9 / 256, y - 13 + isin(w) * 3 / 256, 0); }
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

static void shadow(int x, int land, int w, int color) { // cut off at the end of a platform
    int l = x - w, r = x + w + 1;
    for (int i = 0; i < PLATFORMS; i++) if (land == plat[i][1] && x >= plat[i][0] - 4 && x < plat[i][0] + PLAT_W + 4) { l = clampi(l, plat[i][0], GW); r = clampi(r, 0, plat[i][0] + PLAT_W); }
    rect(l, land, r - l, 2, color); rect(l + 1, land + 2, r - l - 2, 1, color);
}
static void arrow_up(int f, int cx, int cy) { // the arrow upside down, for under your feet
    const Sheet *s = &art_arrow;
    for (int i = 0; i < s->w * s->h; i++) if (s->px[f * s->w * s->h + i] != CLEAR) rect(cx - s->w / 2 + i % s->w, cy + s->h / 2 - 1 - i / s->w, 1, 1, s->px[f * s->w * s->h + i]);
}

static void item(const Cookies *g, const Match *m, int i, int rain) {
    const Item *it = &g->item[i];
    int x = it->x / ONE, y = it->y / ONE;
    if (it->kind == GIANT) {
        sprite_big(&art_gingerbread, it->lying && m->tick / 6 & 1 ? 2 : 3, x, y - 8, it->vx < 0, 2);
        return;
    }
    if (!it->kind || (it->lying && it->t > (rain ? 90 : 190) && it->t / 4 & 1)) return;
    if (it->kind == COOKIE) sprite(&art_gingerbread, it->lying ? 4 : (m->tick / 10 + i) & 1 ? 2 : 3, x, y, i & 1);
    else if (it->kind == COAL) { // a tail of fire
        for (int k = 0; k < 12; k++) {
            int w = (12 - k) * (3 + ((m->tick / 4 + i) & 1)) / 12, sway = isin(m->tick * 10 + k * 24) * k / 900;
            rect(x - w + sway, y - 4 - k, w * 2 + 1, 1, RGB(232, 64, 40));
            if (k < 8 && w > 1) rect(x - w + 2 + sway, y - 4 - k, w * 2 - 3, 1, RGB(248, 200, 48));
        }
        art(coal_art, 11, x, y, m->tick / 10 & 1);
    } else { art(star_art, 13, x, y, 0); if (m->tick / 8 % 3 == 0) sprite(&art_bits, 2, x + 5, y - 5, 0); }
}
static void banner(const char *t) { int w = text_width(t) + 12; rect(120 - w / 2, 164, w, 16, RGB(24, 24, 64)); text(120, 172, t, YELLOW); } // in the snow below, where nobody is
static void panel(int x, int w, int color, int dark, int flash, int mine) {
    rect(x, 0, w, 14, flash / 4 & 1 ? RGB(248, 248, 248) : mine ? RGB(248, 224, 48) : dark);
    rect(x + 1, 1, w - 2, 12, dark); shade(x + 1, 1, w - 2, 12, RGB(16, 16, 40), 16); rect(x + 1, 1, 7, 12, color);
}

static void draw(const void *state, const Match *m, int me) {
    const Cookies *g = state;
    int left = LENGTH - m->tick, rain = left <= RAIN, best = 0, n = 0, king = -1, top = 9, over[MAXP], drawn[MAXP] = { 0 };
    char t[16];
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->man[p].pile >= top) { king = g->man[p].pile > top ? p : -1; top = g->man[p].pile; } // the tallest tower, from 10 on
    for (int p = 0; p < MAXP; p++) if (m->here[p] && m->score[p] > best) best = m->score[p];
    scene(m, rain);
    for (int i = 0; i < ITEMS; i++) { // shadows: they grow until the landing. Coal has a red one
        const Item *it = &g->item[i];
        if (!it->kind || (it->lying && it->kind != GIANT)) continue;
        int x = it->x / ONE, y = it->y / ONE, land = floor_under(x, y + 7, 0), w = it->kind == GIANT ? 10 : clampi(8 - (land - y) / 20, 2, 7);
        shadow(x, land, it->kind == COAL ? w + 2 : w, it->kind == COAL ? m->tick & 8 ? RGB(248, 144, 32) : RGB(216, 24, 40) : it->kind == STAR ? RGB(232, 168, 16) : RGB(96, 112, 176));
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) {
        int x = g->man[p].x / ONE, land = floor_under(x, g->man[p].y / ONE, 4);
        shadow(x, land, 7, RGB(96, 112, 176));
    }
    for (int i = 0; i < ITEMS; i++) if (g->item[i].kind != GIANT && (g->item[i].lying || g->item[i].dropped)) item(g, m, i, rain);
    for (int i = 0; i < ITEMS; i++) if (g->item[i].kind == GIANT) item(g, m, i, rain); // he's big: in front he would hide people
    // all towers are behind all people: a tall one reaches up to whoever is on a platform or on that head. The crown comes last
    for (int p = 0; p < MAXP; p++) if (m->here[p] && p != king) over[p] = carry(g, m, p, best, 0);
    if (king >= 0) over[king] = carry(g, m, king, best, 1);
    for (int i = 0; i < FXS; i++) if (g->fx[i].kind == PUFF) // snow dust: behind people, or it hides the face of someone below a platform
        for (int s = -1, k = g->fx[i].t; s < 2; s += 2) sprite(&art_puff, k / 6, g->fx[i].x + s * (4 + k / 2), g->fx[i].y - k / 6, 0);
    // shapes are behind people too. No room above the tower: the shape or arrow goes under the feet, not over the face
    for (int p = 0; p < MAXP; p++) if (m->here[p] && p != me) {
        int x = g->man[p].x / ONE, y = over[p] < 21 ? g->man[p].y / ONE + 8 : over[p];
        shape(g->man[p].mark, x, y, g->man[p].mark == 4 ? 5 : 4, RGB(24, 16, 40)); shape(g->man[p].mark, x, y, g->man[p].mark == 4 ? 4 : 3, color_of(m, p));
    }
    for (;;) { // whoever is lower on the screen is in front, and you are in front of people at the same height
        int next = -1;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && !drawn[p] && (next < 0 || g->man[p].y < g->man[next].y || (g->man[p].y == g->man[next].y && next == me))) next = p;
        if (next < 0) break;
        drawn[next] = 1;
        person(g, m, next, best);
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->man[p].shove) { // the mitten, over whoever it hits
        const Man *a = &g->man[p];
        art(mitten, 6, a->x / ONE + (a->left ? -1 : 1) * (a->shove > 10 ? 18 - a->shove : a->shove > 4 ? 12 : 8), a->y / ONE - 11, a->left);
    }
    for (int coal = 0; coal < 2; coal++) // coal last: a cookie may not hide it
        for (int i = 0; i < ITEMS; i++) if (g->item[i].kind != GIANT && (g->item[i].kind == COAL) == coal && !(g->item[i].lying || g->item[i].dropped)) item(g, m, i, rain);
    for (int i = 0; i < ITEMS; i++) if (g->item[i].kind == GIANT && (g->item[i].t < 90 || g->item[i].t / 16 % 3)) text(clampi(g->item[i].x / ONE, 16, 224), g->item[i].y / ONE - 31, "+5", YELLOW);
    if (me >= 0 && m->here[me]) {
        if (over[me] < 24) arrow_up(m->tick / 16 & 1, g->man[me].x / ONE, g->man[me].y / ONE + 9);
        else sprite(&art_arrow, m->tick / 16 & 1, g->man[me].x / ONE, over[me] - 2, 0);
    }
    for (int i = 0; i < FXS; i++) {
        const Fx *f = &g->fx[i];
        int k = f->t, side = f->x > 190 ? -1 : 1; // words: next to the tower, not over it
        if (f->kind == SOOT) for (int j = 0; j < 6; j++) disc(f->x + icos(j * 43) * (3 + k / 2) / 256, f->y + isin(j * 43) * (3 + k / 2) / 256, 4 - k / 5, 4 - k / 5, j & 1 ? RGB(24, 24, 32) : RGB(80, 80, 96));
        if (f->kind == SPARK) sprite(&art_stars, k < 10 ? 0 : 1, f->x, f->y - k / 2, 0);
        if (f->kind == BONK) sprite(&art_stars, k < 10 ? 2 : 1, f->x, f->y, 0);
        snprintf(t, sizeof t, "+%d", f->n);
        if (f->kind == PLUS) text(f->x + side * 22, clampi(f->y - 10 - k / 3, 24, GH), t, YELLOW);
        if (f->kind == BIG_PLUS) text_big(clampi(f->x + side * 30, 24, 216), clampi(f->y - 18 - k / 3, 32, GH), t, YELLOW, 2);
        if (f->kind == MINUS2) text(f->x + side * 17, clampi(f->y - k / 3, 24, GH), "-2", RED);
    }
    if (rain && left > RAIN - 100 && (left / 8 % 4 || left < RAIN - 40)) banner("Cookie rain!");
    for (int i = 0; i < ITEMS; i++) if (g->item[i].kind == GIANT && g->item[i].t < 100) banner("Catch the giant!"); // until someone has him
    // the top: the time in the middle, people or teams on each side. The leader's number is yellow
    rect(0, 0, GW, 15, RGB(16, 16, 40));
    for (int p = 0; p < MAXP && !m->teams; p++) {
        if (!m->here[p]) continue;
        int x = m->players <= 2 ? n * 138 + 26 : n * 51 + n / 2 * 36 + 1;
        n++;
        panel(x, 50, seat_color[p], seat_shade[p], g->man[p].flash, p == me);
        shape(g->man[p].mark, x + 4, 7, g->man[p].mark == 2 ? 2 : 3, RGB(248, 248, 248));
        sprite(&art_mini[m->who[p]], MINI_DOWN, x + 17, 8, 0);
        snprintf(t, sizeof t, "%d", (int)m->score[p]);
        text(x + 36, 7, t, best && m->score[p] == best ? YELLOW : WHITE);
    }
    for (int k = 0; k < 2 && m->teams; k++) {
        int x = k * 138 + 1, flash = 0, total = 0, one = -1, face = x + 18;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && m->team[p] == k) { one = p; total = m->score[p]; if (g->man[p].flash > flash) flash = g->man[p].flash; }
        if (one < 0) continue;
        panel(x, 100, color_of(m, one), shade_of(m, one), flash, me >= 0 && m->team[me] == k);
        for (int p = 0; p < MAXP; p++) if (m->here[p] && m->team[p] == k) { sprite(&art_mini[m->who[p]], MINI_DOWN, face, 8, 0); face += 17; }
        if (helped(m, k)) text(face + 3, 7, "x2", GREEN);
        snprintf(t, sizeof t, "%d", total);
        text(x + 78, 7, t, best && total == best ? YELLOW : WHITE);
    }
    // a clock, so the time doesn't look like someone's score
    disc(111, 7, 5, 5, RGB(248, 248, 248)); disc(111, 7, 4, 4, rain ? RGB(216, 40, 48) : RGB(64, 88, 168));
    rect(111, 4, 1, 4, RGB(248, 248, 248)); rect(111, 7, 3, 1, RGB(248, 248, 248));
    snprintf(t, sizeof t, "%d", clampi((left + 58) / 60, 0, 60));
    text(126, 7, t, rain ? RED : WHITE);
}

static void icon(int x, int y, int tick) { // a big gingerbread man falls next to someone with a tower of cookies
    int k = tick / 20 & 1;
    rect(x, y, 48, 32, RGB(32, 48, 120)); rect(x, y + 28, 48, 4, RGB(240, 248, 248));
    for (int i = 0; i < 8; i++) rect(x + (i * 19 + 3) % 47, y + (i * 11 + tick / 6) % 28, 1, 1, RGB(200, 216, 248));
    sprite_big(&art_gingerbread, 2 + k, x + 16, y + 15, 0, 2);
    for (int i = 0; i < 4; i++) { rect(x + 33, y + 10 - i * 3, 11, 4, RGB(64, 32, 24)); rect(x + 34, y + 10 - i * 3, 9, 3, RGB(208, 128, 56)); rect(x + 34, y + 11 - i * 3, 9, 1, RGB(248, 232, 200)); }
    sprite(&art_mini[ADAM], MINI_CHEER, x + 38, y + 21 - k, 0);
}

static int run_to(int dx) { return dx > 4 ? BTN_RIGHT : dx < -4 ? BTN_LEFT : 0; }
// Seat 0 shows the line: run to the cookies on the snow (the others stay off them), jump on heads, or shove. Seats 1 and 3 stand in the
// middle to be bonked and shoved.
static int demo(const void *state, const Match *m, int p, int line) {
    const Cookies *g = state;
    const Man *a = &g->man[p];
    int x = a->x / ONE, y = a->y / ONE, to = -1, cost = 1 << 30, tap = m->tick % 50 < 25 ? BTN_A : 0;
    for (int i = 0; i < ITEMS; i++) { // away from coal
        const Item *it = &g->item[i];
        int dx = it->x / ONE - x, dy = y - it->y / ONE;
        if (it->kind == COAL && abs(dx) < 18 && dy > 0 && dy < 90 && !a->safe) return x < 30 ? BTN_RIGHT : x > 210 || dx >= 0 ? BTN_LEFT : BTN_RIGHT;
    }
    if (!p && line > 0) {
        int q = g->man[1].safe || abs(g->man[3].x - a->x) < abs(g->man[1].x - a->x) ? 3 : 1;
        if (g->man[q].safe) q = 4 - q;
        int dx = g->man[q].x / ONE - x;
        if (line == 2 && a->air) return run_to(120 - x); // down between the two
        if (line == 2) {
            int there = dx > 0 ? BTN_RIGHT : BTN_LEFT;
            if (y < GROUND) return m->tick & 8 ? BTN_DOWN : 0;
            if (abs(dx) < 10) return q == 1 ? BTN_RIGHT : BTN_LEFT; // too close to see it
            if (abs(dx) > 19 || (dx > 0) == a->left) return there;
            return !a->wait && !g->man[q].safe && m->tick & 4 ? BTN_B : 0;
        }
        if (a->air) return run_to(dx) | (a->vy < 0 ? BTN_A : 0);
        if (y < GROUND) return run_to(dx) | (m->tick & 8 ? BTN_DOWN : 0);
        return run_to(dx) | (abs(dx) < 24 && m->tick & 8 ? BTN_A : 0);
    }
    if ((p & 1) && line > 0) return y < GROUND && !a->air ? m->tick & 8 ? BTN_DOWN : 0 : run_to((p == 1 ? 102 : 138) - x);
    for (int i = 0; i < ITEMS; i++) {
        const Item *it = &g->item[i];
        int land = floor_under(it->x / ONE, it->y / ONE + 7, 0), c = abs(it->x / ONE - x) + (it->lying ? 0 : (land - it->y / ONE) / 2) + abs(land - y) - (it->kind == STAR ? 40 : 0);
        if (!it->kind || it->kind == COAL || (it->lock && it->owner == p) || (!line && (land < GROUND) == !p)) continue;
        for (int q = 0; q < p; q++) if (m->here[q] && abs(it->x - g->man[q].x) < abs(it->x - a->x)) c += 30; // not all to the same one
        if (c < cost) { cost = c; to = i; }
    }
    if (to < 0) return 0;
    const Item *it = &g->item[to];
    int dx = it->x / ONE - x, land = floor_under(it->x / ONE, it->y / ONE + 7, 0);
    if (a->air) return run_to(dx) | (a->vy < 0 && land < y ? BTN_A : 0);
    if (land > y + 4 && abs(dx) < 40) return run_to(dx) | (m->tick & 8 ? BTN_DOWN : 0);
    if (line < 0 && (p & 1)) for (int q = 0; q < MAXP; q++) { // now and then a shove
        int d = (g->man[q].x / ONE - x) * (a->left ? -1 : 1);
        if (q != p && m->here[q] && !mates(m, p, q) && !g->man[q].safe && d > 0 && d < 21 && abs(g->man[q].y / ONE - y) < 16) return run_to(dx) | (m->tick & 4 ? BTN_B : 0);
    }
    return run_to(dx) | (land < y - 4 && abs(dx) < 44 && (p || line) ? tap : 0);
}

// ---- a CPU player. It decides again a few times a second and holds its buttons until then, like a person
static unsigned luck(const Match *m, int p, unsigned what, unsigned when) { // 0 to 99. The same numbers give the same luck, all game long
    unsigned game = m->luck, h = what * 0x9E3779B1u ^ (when + 1) * 0x85EBCA6Bu ^ (game * 10 + p + 1) * 0xC2B2AE35u; // not m->seed: that changes with every rnd()
    h = (h ^ h >> 15) * 0x2C1B3C6Du; h = (h ^ h >> 12) * 0x297A2D39u;
    return (h ^ h >> 15) % 100;
}
static int cpu(const void *state, const Match *m, int p) {
    const Cookies *g = state;
    const Man *a = &g->man[p];
    int k = (m->tick + p * 5) % 8, x = a->x / ONE, y = a->y / ONE, to = -1, cost = 1 << 30, keep = m->held[p] & 3, two = count_here(m) <= 2, top = 0, king = -1;
    if (k) return (m->held[p] & ~(BTN_B | BTN_DOWN | BTN_A)) | (k < 6 ? m->held[p] & (BTN_B | BTN_DOWN) : 0) | (k < 6 || (a->air && a->vy < -200) ? m->held[p] & BTN_A : 0);
    int lead = 0; // ahead of the others: it gets lazy
    for (int q = 0; q < MAXP; q++) if (m->here[q]) lead += m->score[p] - m->score[q];
    lead = clampi(lead / 2, -8, 22);
    if (a->stun > 6 || (int)luck(m, p, 1, m->tick / 30) < 30 + (int)luck(m, p, 99, 0) / 12 + lead) return 0;
    for (int i = 0; i < ITEMS; i++) { // away from coal, if it sees it
        const Item *it = &g->item[i];
        int dx = it->x / ONE - x, dy = y - it->y / ONE;
        if (it->kind == COAL && abs(dx) < 17 && dy > 0 && dy < 80 && !a->safe && luck(m, p, i, it->vy) < 70) return x < 30 ? BTN_RIGHT : x > 210 ? BTN_LEFT : dx > 0 || (!dx && keep & BTN_LEFT) ? BTN_LEFT : BTN_RIGHT;
    }
    for (int q = 0; q < MAXP; q++) if (m->here[q] && q != p && !mates(m, p, q) && g->man[q].pile > top) { top = g->man[q].pile; king = q; }
    for (int q = 0; q < MAXP; q++) { // somebody right in front: a shove, or a jump on their head
        const Man *b = &g->man[q];
        int d = (b->x / ONE - x) * (a->left ? -1 : 1);
        if (q == p || !m->here[q] || mates(m, p, q) || b->safe || !b->pile || d < 1 || abs(b->y / ONE - y) > 15) continue;
        if (d < 24 && !a->wait && luck(m, p, 2, m->tick) < (two ? 14u : q == king && top > 5 ? 40u : 10u)) return keep | BTN_B;
        if (d > 14 && d < 34 && !a->air && luck(m, p, 3, m->tick) < 3) return keep | BTN_A;
    }
    for (int i = 0; i < ITEMS; i++) {
        const Item *it = &g->item[i];
        if (!it->kind || it->kind == COAL || (it->lock && it->owner == p && it->dropped)) continue;
        int ix = it->x / ONE, iy = it->y / ONE, dx = ix - x, land = floor_under(ix, iy + 7, 0);
        if (!it->lying && it->kind != GIANT && iy < 32 + (int)luck(m, p, i, it->vy) / 2) continue; // not seen yet
        int fall = it->lying || it->kind == GIANT ? 0 : (land - iy) * ONE / (it->vy > 200 ? it->vy : 200), walk = abs(dx) * 5 / 8 + (land < y - 45 ? 75 : land < y - 4 ? 25 : land > y + 4 ? 12 : 0);
        int c = (walk > fall ? walk : fall) + walk / 2 - (it->kind == STAR ? 40 : it->kind == GIANT ? 60 : 0) + luck(m, p, i + 100, m->tick / 120) / 2;
        if (keep == (dx > 0 ? BTN_RIGHT : BTN_LEFT)) c -= 10;
        for (int q = 0; q < MAXP; q++) if (q != p && m->here[q] && it->kind != GIANT && abs(g->man[q].y / ONE - land) < 20 && abs(g->man[q].x / ONE - ix) < abs(dx) - 6) c += 22; // they'll have it first
        if (c < cost) { cost = c; to = i; }
    }
    int tx = x, land = y;
    if (to >= 0) { tx = g->item[to].x / ONE; land = g->item[to].kind == GIANT && !g->item[to].lying ? y : floor_under(tx, g->item[to].y / ONE + 7, 0); }
    if (!two && king >= 0 && top > 7 && top >= a->pile && a->wait < 15 && luck(m, p, 4, m->tick / 150) < 25) { // after the one with the crown
        const Man *b = &g->man[king];
        if (!b->safe && abs(b->x / ONE - x) < 80 && abs(b->y / ONE - y) < 12) { tx = b->x / ONE; land = y; }
    }
    if (land < y - 45 && y > 130) { tx = x < 120 ? 66 : 174; land = plat[0][1]; } // the high platform: first onto a low one
    int dx = tx - x, go = abs(dx) < 8 ? 0 : dx > 0 ? BTN_RIGHT : BTN_LEFT;
    if (a->air) return go | (a->vy < 0 && land < y ? m->held[p] & BTN_A : 0);
    if (land > y + 4 && abs(dx) < 34) return go | BTN_DOWN;
    return go | (land < y - 4 && abs(dx) < 42 ? BTN_A : 0);
}

const GameDef game_cookies = { "Cookie Grab", "Catch cookies, not coal!", { "+: Run. Down: Drop down", "A: Jump on heads! Hold: higher", "B: Shove the one with the crown!" },
                               4, 0, SONG_CATCH, GAME(Cookies), start, step, draw, TEAMS_CAN, icon, demo, cpu };
