// Balance Floe (together): everyone stands on one ice floe in the sea. It tilts toward wherever the weight is.
// Presents fall onto it now and then, and penguins hop on, waddle about and dive off again. Walk to keep it level.
// - The tilt follows the middle of all the weight (people, presents, penguins and the floe itself), a little late, so it's calm.
//   Since 0134 it tips half as much again from the same weight (TIP), so balancing matters more; once something slides it
//   speeds up with the weight as before. Measured with build/floe-bots/diag.sh (a casual player and a CPU, 2 people: 3 stars
//   in about 2 of 5 games, was 1 in 2).
// - Level: nothing moves. A bit tilted: presents slide downhill. Very tilted: people slip too (never faster than they walk),
//   and penguins flop on their bellies. Whatever slides past the edge falls in: a present is lost, a person climbs back on.
// - A grabs the present next to you and you carry it over your head (0132), as fast as you walk. A again puts it down in front
//   of you; walking into Santa's sack in the middle puts it in: saved, and its weight is gone. A carried present weighs where you are.
//   Carrying is meant to be easy: the reach is generous, a present next to someone doesn't slide, and by the rim a present creeps
//   back in. If you slip into the sea, the present stays on the floe.
// - B is a dash (0132): a short burst the way you walk (or look), then a moment before the next one. Never off the floe.
// - More people: more presents land (0130), and each one weighs more, so 10 people find it about as hard as 2.
// - 90 seconds. Stars: how few presents were lost (the ones still on the floe or carried at the end count as saved).
// - The floe is bigger with more people (decision 0129), and then the camera follows you. A map in the corner shows everyone
//   and the weight, and people off the picture get a marker at its edge.
#include "../park.h"

enum { TIME = 90 * 60, GIFTS = 40, PENGS = 4, FX = 16 };
enum { LEVEL = 160, TIPPY = 420, FULL = 1000 };  // tilt in 1/1000 of the floe's radius. Up to LEVEL nothing slides; past TIPPY people slip
enum { TIP = 150 }; // % the floe tips from the same weight (0134: more than before, 100, so balancing matters more)
enum { WALK = 280, WALK_DIAG = 198, SLIP = 150, GIFT_ACC = 14, WADDLE = 64, SAFE = 50, SWIM = 90, DROP = 75, SACK = 15, HOLD = 14, CREEP = 48 };
enum { REACH = 18, BAG = 20, DASH = 720, DASH_DIAG = 510, DASH_T = 12, COOL = 50 }; // grab reach and how near the sack, in px; the dash: speed, frames, frames before the next
enum { NONE, FALLING, SITTING, SINKING, CARRIED };        // a present. Carried: t is who has it
enum { P_NONE, P_HOP, P_WADDLE, P_LEAVE, P_SLIDE };       // a penguin
enum { FX_SPLASH, FX_SPARKLE, FX_DIVE };
enum { M_FLOE = 20, M_GUY = 6 };                          // weights. A present weighs 2 x players + 3, a penguin 2 x players + 6

typedef struct { int32_t x, y; uint8_t look, flip, moving; int8_t dx, dy, ddx, ddy, zero; int16_t wet, safe, dash, cool, carry, zero2; } Guy; // 1/256 px from the floe's middle. carry: present + 1
typedef struct { int32_t x, y; int16_t vx, vy; uint8_t st, color, zero[2]; int16_t t, zero2; } Gift;
typedef struct { int32_t x, y; int16_t vx, vy; uint8_t st, flip, zero[2]; int16_t t, life, tx, ty; } Peng;
typedef struct { int16_t x, y; uint8_t kind, t; } Fx;
typedef struct {
    int32_t rx, ry, n;                  // half the floe in pixels; how many started
    int32_t t, tx, ty, mag;             // frames; the tilt (toward the low side) and how big it is
    int32_t next_gift, next_peng, side, streak, landed, saved, lost, dunks, next_fx;
    Guy guy[MAXP];
    Gift gift[GIFTS];
    Peng peng[PENGS];
    Fx fx[FX];
} Floe;

// ---- rules
static int64_t far_out(const Floe *g, int x, int y) { return (int64_t)(x >> 4) * (x >> 4) * g->ry * g->ry + (int64_t)(y >> 4) * (y >> 4) * g->rx * g->rx; }
static int inside(const Floe *g, int x, int y, int pct) { // x, y in 1/256 px from the middle: inside pct % of the floe?
    int64_t r = (int64_t)g->rx * g->ry * 16 * pct / 100;
    return far_out(g, x, y) <= r * r;
}
static int can_walk(const Floe *g, int x, int y, int nx, int ny) { return inside(g, nx, ny, 96) || far_out(g, nx, ny) < far_out(g, x, y); } // near the edge only inward
static void effect(Floe *g, int kind, int x, int y) { g->fx[g->next_fx++ % FX] = (Fx){ x / ONE, y / ONE, kind, 1 }; }
static int gift_weight(const Floe *g) { return 2 * g->n + 3; }
static int peng_weight(const Floe *g) { return 2 * g->n + 6; }
static int on_floe(const Floe *g, const Match *m, int p) { return m->here[p] && !g->guy[p].wet; }
static int sitting(const Floe *g) { int n = 0; for (int i = 0; i < GIFTS; i++) n += g->gift[i].st == SITTING || g->gift[i].st == CARRIED; return n; } // on the floe or carried
static int stars(const Floe *g) {
    int all = g->saved + sitting(g) + g->lost;
    return g->lost * 6 <= all ? 3 : g->lost * 5 <= all * 2 ? 2 : g->lost * 3 <= all * 2 ? 1 : 0;
}

static void start(void *state, Match *m) {
    Floe *g = state;
    int n = count_here(m);
    g->n = n;
    g->rx = n <= 4 ? 96 : n <= 6 ? 132 : n <= 8 ? 156 : 176;
    g->ry = n <= 4 ? 58 : n <= 6 ? 80 : n <= 8 ? 96 : 108;
    g->next_gift = 90;
    g->next_peng = 20 * 60;
    for (int p = 0, k = 0; p < MAXP; p++) { // a balanced circle
        if (!m->here[p]) continue;
        int a = 192 + k++ * 256 / n;
        Guy *u = &g->guy[p];
        u->x = n == 1 ? 0 : icos(a) * g->rx * 3 / 10; u->y = n == 1 ? 0 : isin(a) * g->ry * 3 / 10;
        u->look = 0;
    }
}

static void tilt(Floe *g, const Match *m) {
    int64_t sx = 0, sy = 0, mass = M_FLOE;
    #define ADD(w, px, py) do { sx += (int64_t)(w) * (px) * 1000 / (g->rx * ONE); sy += (int64_t)(w) * (py) * 1000 / (g->ry * ONE); mass += (w); } while (0)
    for (int p = 0; p < MAXP; p++) if (on_floe(g, m, p)) ADD(M_GUY, g->guy[p].x, g->guy[p].y);
    for (int i = 0; i < GIFTS; i++) if (g->gift[i].st == SITTING || g->gift[i].st == CARRIED) ADD(gift_weight(g), g->gift[i].x, g->gift[i].y);
    for (int i = 0; i < PENGS; i++) { const Peng *q = &g->peng[i]; if (q->st > P_HOP || (q->st == P_HOP && q->t > 12)) ADD(peng_weight(g), q->x, q->y); }
    #undef ADD
    int x = (int)(sx * TIP / 100 / mass), y = (int)(sy * TIP / 100 / mass), d = isqrt((int64_t)x * x + (int64_t)y * y);
    if (d > FULL) { x = x * FULL / d; y = y * FULL / d; }
    g->tx += (x - g->tx) / 16; g->ty += (y - g->ty) / 16; // a heavy floe: it follows a little late
    g->mag = isqrt((int64_t)g->tx * g->tx + (int64_t)g->ty * g->ty);
}
static int slip(const Floe *g, int from, int top) { return g->mag > from ? (g->mag - from) * top * 100 / TIP / (FULL - from) : 0; } // downhill speed: it starts from less weight than before (0134), then grows as fast with the weight as before

static void drop_gift(Floe *g, Match *m) {
    for (int i = 0; i < GIFTS; i++) {
        Gift *k = &g->gift[i];
        if (k->st) continue;
        if (g->streak-- <= 0) { g->side = rnd(m, 256); g->streak = 2 + rnd(m, 2) + (g->t > TIME / 2); } // a few in a row land on the same side
        int a = g->side + rnd(m, 48) - 24, r = 45 + g->t * 10 / TIME + rnd(m, 37);
        *k = (Gift){ .x = icos(a) * g->rx * r / 100, .y = isin(a) * g->ry * r / 100, .st = FALLING, .color = rnd(m, 3), .t = DROP };
        return;
    }
}
static void add_peng(Floe *g, Match *m) {
    for (int i = 0; i < PENGS; i++) {
        Peng *q = &g->peng[i];
        if (q->st) continue;
        int a = rnd(m, 256), x0 = icos(a) * g->rx * 110 / 100, y0 = isin(a) * g->ry * 110 / 100, x1 = icos(a) * g->rx * 80 / 100, y1 = isin(a) * g->ry * 80 / 100;
        *q = (Peng){ .x = x0, .y = y0, .vx = (x1 - x0) / 24, .vy = (y1 - y0) / 24, .st = P_HOP, .flip = icos(a) > 0, .life = 600 + rnd(m, 400) };
        sfx(m, SFX_HOP, EVERYONE);
        return;
    }
}
static int toward(int32_t *x, int32_t *y, int tx, int ty, int v) { // tx, ty in 1/256 px. 1 when there
    int dx = tx - *x, dy = ty - *y, d = isqrt((int64_t)dx * dx + (int64_t)dy * dy);
    if (d <= v) { *x = tx; *y = ty; return 1; }
    *x += (int)((int64_t)dx * v / d); *y += (int)((int64_t)dy * v / d);
    return 0;
}

static int near_gift(const Floe *g, int x, int y, int reach) { // the nearest present on the floe within reach px of x, y (1/256 px), or -1
    int best = -1;
    int64_t near = (int64_t)reach * reach * ONE * ONE;
    for (int i = 0; i < GIFTS; i++) {
        const Gift *k = &g->gift[i];
        if (k->st != SITTING) continue;
        int64_t dx = k->x - x, dy = (int64_t)(k->y - y) * 3 / 2, d = dx * dx + dy * dy;
        if (d < near) { near = d; best = i; }
    }
    return best;
}
static void put_down(Floe *g, Guy *u, int x, int y) { // the present you carry, at x, y
    Gift *k = &g->gift[u->carry - 1];
    k->st = SITTING; k->x = x; k->y = y; k->vx = k->vy = 0; k->t = 0;
    u->carry = 0;
}
static void step_people(Floe *g, Match *m) {
    for (int p = 0; p < MAXP; p++) {
        Guy *u = &g->guy[p];
        if (!m->here[p]) { if (u->carry) put_down(g, u, u->x, u->y); continue; }
        if (u->wet) { // swimming back, then up onto the floe a bit further in
            if (--u->wet == 0) { u->x = u->x * 60 / 100; u->y = u->y * 60 / 100; u->safe = SAFE; sfx(m, SFX_JUMP, p); }
            continue;
        }
        if (u->safe) u->safe--;
        if (u->cool) u->cool--;
        int b = m->held[p], dx = !!(b & BTN_RIGHT) - !!(b & BTN_LEFT), dy = !!(b & BTN_DOWN) - !!(b & BTN_UP), v = dx && dy ? WALK_DIAG : WALK;
        if ((m->pressed[p] & BTN_B) && !u->cool) { // a dash: the way you walk, or else the way you look
            int ex = dx, ey = dy;
            if (!ex && !ey) { if (u->look == 2) ex = u->flip ? -1 : 1; else ey = u->look ? -1 : 1; }
            u->ddx = ex; u->ddy = ey; u->dash = DASH_T; u->cool = DASH_T + COOL;
            sfx(m, SFX_JUMP, p);
        }
        if (u->dash) { u->dash--; dx = u->ddx; dy = u->ddy; v = dx && dy ? DASH_DIAG : DASH; }
        u->moving = dx || dy; u->dx = dx; u->dy = dy;
        if (dx) { u->look = 2; u->flip = dx < 0; } else if (dy) u->look = dy < 0;
        if (dx && can_walk(g, u->x, u->y, u->x + dx * v, u->y)) u->x += dx * v;
        if (dy && can_walk(g, u->x, u->y, u->x, u->y + dy * v)) u->y += dy * v;
        if (m->pressed[p] & BTN_A) { // grab the present next to you, or put yours down in front of you
            if (u->carry) {
                int fx = u->look == 2 ? (u->flip ? -10 : 10) : 0, fy = u->look == 2 ? 0 : u->look ? -7 : 7;
                if (!inside(g, u->x + fx * ONE, u->y + fy * ONE, 94)) fx = fy = 0;
                put_down(g, u, u->x + fx * ONE, u->y + fy * ONE);
                sfx(m, SFX_LAND, p);
            } else {
                int i = near_gift(g, u->x, u->y, REACH);
                if (i >= 0) { g->gift[i].st = CARRIED; g->gift[i].t = p; u->carry = i + 1; sfx(m, SFX_HOP, p); }
            }
        }
        int s = u->safe ? 0 : slip(g, TIPPY, SLIP);
        if (s) { u->x += g->tx * s / g->mag; u->y += g->ty * s / g->mag; }
        if (!inside(g, u->x, u->y, 100)) {
            if (u->carry) put_down(g, u, u->x * 85 / 100, u->y * 85 / 100); // the present stays on the floe
            effect(g, FX_SPLASH, u->x, u->y);
            u->x = u->x * 106 / 100; u->y = u->y * 106 / 100;
            u->wet = SWIM; u->dash = 0; g->dunks++;
            sfx(m, SFX_SPLASH, EVERYONE);
        }
    }
    for (int p = 0; p < MAXP; p++) for (int q = p + 1; q < MAXP; q++) { // people who stand in one place slowly move apart
        if (!on_floe(g, m, p) || !on_floe(g, m, q)) continue;
        Guy *a = &g->guy[p], *c = &g->guy[q];
        int dx = c->x - a->x, dy = c->y - a->y;
        if (abs(dx) >= 9 * ONE || abs(dy) >= 6 * ONE) continue;
        int sx = dx > 0 ? 40 : dx < 0 ? -40 : (q & 1 ? 40 : -40);
        if (inside(g, a->x - sx, a->y, 90)) a->x -= sx;
        if (inside(g, c->x + sx, c->y, 90)) c->x += sx;
    }
}

static int held(const Floe *g, const Match *m, const Gift *k) { // someone right next to a present holds it: it doesn't slide downhill
    for (int p = 0; p < MAXP; p++) {
        const Guy *u = &g->guy[p];
        int dx = k->x - u->x, dy = (k->y - u->y) * 3 / 2;
        if (on_floe(g, m, p) && (int64_t)dx * dx + (int64_t)dy * dy < (int64_t)HOLD * HOLD * ONE * ONE) return 1;
    }
    return 0;
}
static int in_sack(const Floe *g, int x, int y, int r) { int dx = x / ONE, dy = y / ONE * g->rx / g->ry; return dx * dx + dy * dy < r * r; }
static void saved(Floe *g, Match *m, Gift *k) {
    k->st = NONE; g->saved++;
    effect(g, FX_SPARKLE, 0, -6 * ONE);
    sfx(m, SFX_POINT, EVERYONE);
}
static void step_gifts(Floe *g, Match *m) {
    int s = slip(g, LEVEL, GIFT_ACC * g->rx / 96); // the same time to slide off on a bigger floe
    for (int i = 0; i < GIFTS; i++) {
        Gift *k = &g->gift[i];
        if (k->st == FALLING) { if (--k->t <= 0) { k->st = SITTING; g->landed++; sfx(m, SFX_LAND, EVERYONE); } continue; }
        if (k->st == SINKING) { if (--k->t <= 0) k->st = NONE; continue; }
        if (k->st == CARRIED) { // over the head of whoever carries it, and into the sack when they walk into it
            Guy *u = &g->guy[k->t];
            k->x = u->x; k->y = u->y;
            if (in_sack(g, u->x, u->y, BAG)) { u->carry = 0; saved(g, m, k); }
            continue;
        }
        if (k->st != SITTING) continue;
        int downhill = s && !held(g, m, k);
        if (downhill) { k->vx += g->tx * s / g->mag; k->vy += g->ty * s / g->mag; }
        k->vx -= k->vx / 16; k->vy -= k->vy / 16; // on ice: they glide
        if (!downhill) { k->vx -= (k->vx > 0) - (k->vx < 0); k->vy -= (k->vy > 0) - (k->vy < 0); } // and then stop
        if (!downhill && !inside(g, k->x + k->vx, k->y + k->vy, 94) && far_out(g, k->x + k->vx, k->y + k->vy) > far_out(g, k->x, k->y)) k->vx = k->vy = 0; // only a tilt slides them off
        k->x += k->vx; k->y += k->vy;
        if (!downhill && !inside(g, k->x, k->y, 75)) { int32_t x = k->x, y = k->y; toward(&x, &y, 0, 0, CREEP); k->x = x; k->y = y; } // the rim is raised a little: near it, a present creeps back in
        for (int j = i + 1; j < GIFTS; j++) { // presents don't stand on each other
            Gift *o = &g->gift[j];
            if (o->st != SITTING) continue;
            int dx = o->x - k->x, dy = o->y - k->y;
            if (abs(dx) >= 12 * ONE || abs(dy) >= 9 * ONE) continue;
            int px = dx > 0 ? 48 : dx < 0 ? -48 : 48, py = dy > 0 ? 24 : dy < 0 ? -24 : 0;
            k->x -= px; o->x += px; k->y -= py; o->y += py;
        }
        if (in_sack(g, k->x, k->y, SACK)) saved(g, m, k); // put down (or slid) into Santa's sack
        else if (!inside(g, k->x, k->y, 100)) {
            k->st = SINKING; k->t = 40; g->lost++;
            effect(g, FX_SPLASH, k->x, k->y);
            sfx(m, SFX_SPLASH, EVERYONE);
        }
    }
}

static void step_pengs(Floe *g, Match *m) {
    int s = slip(g, TIPPY, 330);
    for (int i = 0; i < PENGS; i++) {
        Peng *q = &g->peng[i];
        switch (q->st) {
        case P_HOP:
            q->x += q->vx; q->y += q->vy;
            if (++q->t >= 24) { q->st = P_WADDLE; q->t = 0; sfx(m, SFX_LAND, EVERYONE); }
            break;
        case P_WADDLE: case P_LEAVE: {
            if (q->st == P_WADDLE && s) { q->st = P_SLIDE; q->vx = q->vy = 0; break; }
            if (q->st == P_WADDLE && --q->life <= 0) { // off to the nearest edge
                q->st = P_LEAVE;
                int d = isqrt((int64_t)(q->x / ONE) * (q->x / ONE) + (int64_t)(q->y / ONE) * (q->y / ONE)) + 1;
                q->tx = q->x / ONE * (g->rx + 30) / d; q->ty = q->y / ONE * (g->ry + 30) / d;
            }
            if (q->st == P_WADDLE && (q->t++ % 200 == 0 || (q->x == q->tx * ONE && q->y == q->ty * ONE))) {
                int a = rnd(m, 256), r = 28 + rnd(m, 40); // not onto the sack
                q->tx = icos(a) * g->rx * r / 100 / 256; q->ty = isin(a) * g->ry * r / 100 / 256;
            }
            int ox = q->x, oy = q->y;
            toward(&q->x, &q->y, q->tx * ONE, q->ty * ONE, q->st == P_LEAVE ? WADDLE * 2 : WADDLE);
            for (int p = 0; p < MAXP; p++) // steps around people
                if (on_floe(g, m, p) && abs(g->guy[p].x - q->x) < 10 * ONE && abs(g->guy[p].y - q->y) < 7 * ONE) { q->x = ox; q->y = oy; q->tx = -q->tx / 2; q->ty = -q->ty / 2; break; }
            if (q->x != ox) q->flip = q->x < ox;
            if (q->st == P_LEAVE && !inside(g, q->x, q->y, 100)) { q->st = P_NONE; effect(g, FX_DIVE, q->x, q->y); sfx(m, SFX_HOP, EVERYONE); } // a small hop: the splash is for a person or a present (0137)
            break;
        }
        case P_SLIDE:
            if (!s && g->mag < LEVEL) { q->st = P_WADDLE; q->t = 1; break; }
            q->vx += g->tx * s / 8 / (g->mag + 1); q->vy += g->ty * s / 8 / (g->mag + 1);
            q->vx -= q->vx / 12; q->vy -= q->vy / 12;
            q->x += q->vx; q->y += q->vy;
            if (q->vx) q->flip = q->vx < 0;
            if (!inside(g, q->x, q->y, 100)) { q->st = P_NONE; effect(g, FX_DIVE, q->x, q->y); sfx(m, SFX_HOP, EVERYONE); } // a small hop: the splash is for a person or a present (0137)
            break;
        }
    }
}

static void step(void *state, Match *m) {
    Floe *g = state;
    if (m->over) return;
    g->t++;
    for (int i = 0; i < FX; i++) if (g->fx[i].t && ++g->fx[i].t > 32) g->fx[i].t = 0;
    if (--g->next_gift <= 0) { // slowly more often, and more often with more people (more hands to push them)
        g->next_gift = 2400 / (g->n + 4) + 40 - g->t * 120 / TIME;
        drop_gift(g, m);
    }
    if (g->t > 18 * 60 && --g->next_peng <= 0) {
        int many = 0, most = 1 + g->n / 4;
        for (int i = 0; i < PENGS; i++) many += g->peng[i].st != P_NONE;
        g->next_peng = 840 - g->t * 360 / TIME;
        if (many < most) add_peng(g, m);
    }
    step_people(g, m);
    step_gifts(g, m);
    step_pengs(g, m);
    tilt(g, m);
    m->stars = stars(g);
    if (g->t >= TIME) { m->over = 1; sfx(m, m->stars >= 2 ? SFX_CHEER : SFX_AWW, EVERYONE); }
}

// ---- drawing
#define WATER RGB(40, 88, 168)
#define ICE RGB(232, 240, 250)
#define WET RGB(128, 176, 232)
static const char *const penguin_art[] = {
    "....kkkk....", "...kkkkkk...", "..kkwkkwkk..", "..kkkOOkkk..", "..RRRRRRRR..", ".kkRwwwwkkk.",
    "kkkwwwwwwkkk", "k.kwwwwwwk.k", "..kwwwwwwk..", "..kwwwwwwk..", "...kwwwwk...", "...OO..OO...",
};
static const char *const belly_art[] = {
    "...R..........", "..RR...kkkkk..", ".kkkkkkkkkwkk.", "kwwwwwwwwkkkkO", "kwwwwwwwwwkkOO", ".kkwwwwwwkkkk.", "OO.kkkkkkkk...",
};
static unsigned hash(int a, int b) { unsigned h = (unsigned)a * 0x9E3779B1u ^ (unsigned)b * 0x85EBCA6Bu; h ^= h >> 15; h *= 0x2C1B3C6Du; return h ^ h >> 12; }
static int floor_div(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

static void draw_water(int ox, int oy, int tick) {
    fill(WATER);
    int drift = tick / 24 % 36;
    for (int j = floor_div(-oy, 20) - 1; j <= floor_div(GH - oy, 20) + 1; j++)
        for (int i = floor_div(-ox - 40, 36) - 1; i <= floor_div(GW - ox, 36) + 1; i++) {
            unsigned h = hash(i, j);
            int x = ox + i * 36 + (j & 1) * 18 + (int)(h % 12) + drift, y = oy + j * 20 + (int)(h >> 8) % 8;
            rect(x, y, 6 + (int)(h >> 12) % 5, 1, RGB(72, 128, 200));
            if (h % 5 == 0) rect(x + 2, y - 1, 3, 1, RGB(120, 168, 224));
        }
}
// The floe: its side, its top, and the low side under water. The more it tilts, the more of it is wet
static void draw_floe(const Floe *g, int ox, int oy, int tick) {
    int rx = g->rx, ry = g->ry;
    ellipse(ox, oy + 6, rx + 1, ry + 1, RGB(24, 56, 120));
    disc(ox, oy + 6, rx, ry, RGB(144, 184, 232));
    disc(ox, oy + 3, rx, ry, RGB(176, 208, 240));
    int64_t tx = g->tx, ty = g->ty;
    int f = g->mag < 80 ? 0 : g->mag * 60 / FULL; // how deep in, in % of the floe
    int64_t c = (int64_t)g->mag * (100 - f) / 100 * rx * ry;
    for (int y = -ry + 1; y < ry; y++) {
        int sy = oy + y;
        if (sy < 0 || sy >= GH) continue;
        int hw = isqrt((int64_t)rx * rx * (ry * ry - y * y) / (ry * ry));
        int a = -hw, b = hw, wa = 1, wb = 0; // the wet part: wa to wb
        if (f) {
            int64_t k = c - ty * y * rx;
            if (tx > 0) { wa = (int)clampi((int)(k / (tx * ry)), -hw - 1, hw + 1); wb = b; }
            else if (tx < 0) { wb = (int)clampi((int)(k / (tx * ry)), -hw - 1, hw + 1); wa = a; }
            else if (ty * y * rx > c) { wa = a; wb = b; }
        }
        rect(ox + a, sy, b - a + 1, 1, ICE);
        if (wa <= wb) {
            int l = wa < a ? a : wa, r = wb > b ? b : wb;
            if (l <= r) {
                rect(ox + l, sy, r - l + 1, 1, WET);
                if (l > a) rect(ox + l, sy, 1, 1, RGB(248, 248, 248)); // the water line
                if (r < b) rect(ox + r, sy, 1, 1, RGB(248, 248, 248));
            }
        }
    }
    ellipse(ox, oy, rx, ry, RGB(248, 252, 255));
    for (int i = 0; i < rx * ry / 500; i++) { // bumps of snow and a few cracks
        unsigned h = hash(i, 77);
        int a = (int)(h & 255), r = 20 + (int)(h >> 8) % 62, x = icos(a) * rx * r / 100 / 256, y = isin(a) * ry * r / 100 / 256;
        if (i % 3) { rect(ox + x, oy + y, 4 + (int)(h >> 16) % 4, 1, RGB(208, 224, 244)); rect(ox + x + 1, oy + y - 1, 2, 1, RGB(255, 255, 255)); }
        else line(ox + x, oy + y, ox + x + 5 - (int)(h >> 20) % 10, oy + y + 2, RGB(184, 208, 236));
    }
    // the middle: a ring of holly, and Santa's sack
    ellipse(ox, oy, 22, 22 * ry / rx, RGB(48, 168, 72));
    for (int i = 0; i < 16; i++) { int a = i * 16 + tick / 8; disc(ox + icos(a) * 22 / 256, oy + isin(a) * 22 * ry / rx / 256, 1, 1, i & 1 ? RGB(232, 48, 48) : RGB(48, 168, 72)); }
    disc(ox, oy + 4, 10, 3, RGB(144, 176, 216));
    disc(ox, oy - 3, 9, 8, RGB(176, 32, 40)); disc(ox - 2, oy - 5, 5, 5, RGB(216, 56, 56));
    rect(ox - 4, oy - 12, 8, 2, RGB(248, 208, 64)); disc(ox, oy - 14, 4, 2, RGB(176, 32, 40));
}
static void draw_fx(const Floe *g, int ox, int oy) {
    for (int i = 0; i < FX; i++) {
        const Fx *e = &g->fx[i];
        if (!e->t) continue;
        int x = ox + e->x, y = oy + e->y, t = e->t;
        if (e->kind == FX_SPARKLE) {
            for (int k = 0; k < 6; k++) { int a = k * 43 + t * 3, r = 4 + t / 2; rect(x + icos(a) * r / 256, y - t / 3 + isin(a) * r / 256, 2, 2, k & 1 ? RGB(248, 224, 48) : RGB(248, 248, 248)); }
        } else {
            int big = e->kind == FX_SPLASH ? 2 : 1;
            ellipse(x, y, 3 + t / 2 * big, 1 + t / 5, RGB(200, 228, 255));
            if (t < 16) for (int k = 0; k < 5; k++) { int dx = (k - 2) * (2 + t / 3) * big / 2, h = (16 - t) * (3 - abs(k - 2)) / 3; rect(x + dx, y - h, 2, 2, RGB(232, 244, 255)); }
        }
    }
}
static void draw_gift(const Gift *k, int x, int y) {
    if (k->st == SINKING) {
        int d = (40 - k->t) / 3;
        sprite(&art_present, k->color, x, y - 6 + d, 0);
        rect(x - 9, y + 2, 18, 8, WATER); // under the water line
        ellipse(x, y + 1, 9, 2, RGB(200, 228, 255));
        return;
    }
    disc(x, y + 1, 7, 2, RGB(160, 192, 232));
    sprite(&art_present, k->color, x, y - 6, 0);
}
static void draw_peng(const Peng *q, int x, int y, int tick) {
    if (q->st == P_SLIDE) { disc(x, y + 1, 7, 2, RGB(160, 192, 232)); art(belly_art, 7, x, y - 3, q->flip); return; }
    int hop = q->st == P_HOP ? (q->t < 12 ? q->t : 24 - q->t) : 0, step = q->st != P_HOP && (tick / 8 & 1);
    disc(x, y + 1, 6, 2, RGB(160, 192, 232));
    art(penguin_art, 12, x, y - 6 - hop - step, step ? !q->flip : q->flip);
}
static void draw_guy(const Floe *g, const Match *m, int p, int x, int y, int me) {
    const Guy *u = &g->guy[p];
    if (u->wet) { // swimming: a head in a ring of water
        Sheet head = art_mini[m->who[p]];
        head.h = 10;
        ellipse(x, y + 2, 9, 3, color_of(m, p));
        sprite(&head, 0, x, y - 2 + (m->tick / 10 & 1), 0);
        rect(x - 8, y + 3, 17, 1, RGB(200, 228, 255));
        if (p == me) sprite(&art_arrow, m->tick / 16 & 1, x, y - 15, 0);
        return;
    }
    int f = u->look == 2 ? MINI_SIDE : u->look == 1 ? MINI_UP : MINI_DOWN;
    if (u->moving) f += walk_frame(m->tick + p * 3);
    int slipping = !u->safe && g->mag > TIPPY;
    if (slipping && !u->moving) f = MINI_HIT;
    if (u->dash) for (int i = 1; i <= 3; i++) { // speed lines behind a dash
        int bx = x - u->ddx * (6 + i * 3), by = y - 6 - u->ddy * (4 + i * 2) + (i - 2) * 4;
        if (u->ddx) rect(bx - (u->ddx > 0 ? 8 : 0), by, 8, 1, i == 2 ? color_of(m, p) : RGB(144, 176, 216));
        else rect(bx + (i - 2) * 4, by - 3, 1, 6, i == 2 ? color_of(m, p) : RGB(144, 176, 216));
    }
    mini(m, p, f, x, y - 6, u->flip, u->carry ? -1 : me);
    if (u->carry) { // over the head, and the arrow above it
        sprite(&art_present, g->gift[u->carry - 1].color, x, y - 21, 0);
        if (p == me) sprite(&art_arrow, m->tick / 16 & 1, x, y - 36, 0);
    }
    if (slipping) { // skid marks behind the feet
        int bx = -g->tx * 10 / (g->mag + 1), by = -g->ty * 4 / (g->mag + 1);
        rect(x + bx - 2, y + by, 4, 1, RGB(144, 176, 216)); rect(x + bx * 2 - 1, y + by * 2 + 1, 3, 1, RGB(176, 200, 232));
    }
}
// someone you can't see: a face in their color at the edge of the picture, pointing at them
static void draw_badges(const Floe *g, const Match *m, int ox, int oy, int me) {
    int bx[MAXP], by[MAXP], n = 0;
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int px = ox + g->guy[p].x / ONE, py = oy + g->guy[p].y / ONE - 6;
        if (px > -4 && px < GW + 4 && py > 26 && py < GH + 4) continue;
        int x = clampi(px, 11, GW - 12), y = clampi(py, x > 174 ? 55 : 36, GH - 12), clear = 1, a = iatan(py - y, px - x); // not over the map
        for (int i = 0; i < n; i++) if (abs(bx[i] - x) < 18 && abs(by[i] - y) < 18) clear = 0;
        if (!clear) continue;
        bx[n] = x; by[n++] = y;
        for (int i = 2; i < 12; i++) { int r = (12 - i) / 3; disc(x + icos(a) * i / 256, y + isin(a) * i / 256, r, r, color_of(m, p)); }
        disc(x, y, 9, 9, RGB(32, 24, 40)); disc(x, y, 8, 8, color_of(m, p));
        Sheet head = art_mini[m->who[p]];
        head.h = 11;
        sprite(&head, 0, x, y, 0);
        if (p == me) sprite(&art_arrow, m->tick / 16 & 1, x, y - 15, 0);
    }
}
// The map in the corner: the floe, the safe middle (green), the weight, and everyone
static void draw_map(const Floe *g, const Match *m, int me) {
    int cx = 212, cy = 25, rx = 25, ry = 16;
    disc(cx, cy, rx + 3, ry + 3, RGB(24, 40, 96));
    disc(cx, cy, rx, ry, RGB(216, 96, 96));
    disc(cx, cy, rx * 62 / 100, ry * 62 / 100, RGB(240, 208, 80));
    disc(cx, cy, rx * 34 / 100, ry * 34 / 100, RGB(96, 200, 104));
    ellipse(cx, cy, rx, ry, RGB(248, 248, 248));
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int x = cx + g->guy[p].x / ONE * rx / g->rx, y = cy + g->guy[p].y / ONE * ry / g->ry;
        if (p == me) rect(x - 2, y - 2, 5, 5, RGB(248, 248, 248));
        rect(x - 1, y - 1, 3, 3, color_of(m, p));
    }
    int mag = g->mag, k = mag < LEVEL ? mag * 34 / LEVEL : mag < TIPPY ? 34 + (mag - LEVEL) * 28 / (TIPPY - LEVEL) : 62 + (mag - TIPPY) * 38 / (FULL - TIPPY);
    int wx = cx + (mag ? g->tx * rx * k / 100 / mag : 0), wy = cy + (mag ? g->ty * ry * k / 100 / mag : 0);
    disc(wx, wy, 4, 4, RGB(32, 24, 40)); disc(wx, wy, 3, 3, RGB(248, 248, 248)); disc(wx - 1, wy - 1, 1, 1, RGB(96, 104, 120));
}
static void draw_hud(const Floe *g, const Match *m, int me) {
    char t[24];
    rect(0, 0, GW, 20, RGB(20, 30, 80)); // solid, so people and penguins off the top don't peek through
    sprite(&art_present, 0, 11, 9, 0);
    snprintf(t, sizeof t, "%d", g->saved + sitting(g));
    text_at(21, 10, t, WHITE);
    int lx = 21 + text_width(t) + 10;
    static const char *const sunk[] = { "...Y.Y.....", "....Y......", ".RRRYRRR...", ".RRRYRRR...", ".YYYYYYY...", "SBSRYRSBSBS", "BSBSBSBSBSB", ".B.B.B.B.B." }; // a present going under
    art(sunk, 8, lx + 4, 10, 0);
    snprintf(t, sizeof t, "%d", g->lost);
    text_at(lx + 12, 10, t, g->lost ? RED : WHITE);
    int left = (TIME - g->t + 59) / 60;
    if (left < 0) left = 0;
    snprintf(t, sizeof t, "%d:%02d", left / 60, left % 60);
    text(150, 10, t, left <= 10 ? YELLOW : WHITE);
    for (int i = 0; i < 3; i++) { // the stars right now
        static const char *const lit[] = { "...k...", "..kYk..", "kkkYkkk", "kYYYYYk", ".kYYYk.", "kYYkYYk", "kkk.kkk" }, *const off[] = { "...k...", "..kEk..", "kkkEkkk", "kEEEEEk", ".kEEEk.", "kEEkEEk", "kkk.kkk" };
        art(m->stars > i ? lit : off, 7, 104 + i * 9 - 18, 10, 0);
    }
    if (g->mag > TIPPY) { // on a dark box, over everyone, so it's seen in a crowd
        int w = text_width("Tipping!") + 10;
        shade(120 - w / 2, 22, w, 16, RGB(16, 8, 24), 24);
        text(120, 30, "Tipping!", m->tick / 12 & 1 ? RED : WHITE); // it flashes, but never leaves an empty box
    }
    draw_map(g, m, me);
}
static void draw(const void *state, const Match *m, int me) {
    const Floe *g = state;
    if (me >= 0 && !m->here[me]) me = -1;
    int big = g->rx > 100, ox = 120, oy = 104;
    if (big) {
        int x = 0, y = 0;
        if (me >= 0) { x = g->guy[me].x / ONE; y = g->guy[me].y / ONE; }
        ox = clampi(120 - x, GW - 14 - g->rx, g->rx + 14); oy = clampi(104 - y, GH - 14 - g->ry, g->ry + 30);
    }
    draw_water(ox, oy, m->tick);
    draw_floe(g, ox, oy, m->tick);
    for (int i = 0; i < GIFTS; i++) { // where a present will land
        const Gift *k = &g->gift[i];
        if (k->st != FALLING) continue;
        int r = 3 + (DROP - k->t) * 5 / DROP;
        disc(ox + k->x / ONE, oy + k->y / ONE + 1, r + 1, r / 2 + 1, RGB(120, 152, 200));
        if (m->tick / 6 & 1) ellipse(ox + k->x / ONE, oy + k->y / ONE + 1, r + 3, r / 2 + 2, RGB(232, 48, 48));
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->guy[p].wet) draw_guy(g, m, p, ox + g->guy[p].x / ONE, oy + g->guy[p].y / ONE, me);
    // on the floe, the far ones first
    struct { int y, what; } list[MAXP + GIFTS + PENGS];
    int n = 0;
    for (int p = 0; p < MAXP; p++) if (on_floe(g, m, p)) { list[n].y = g->guy[p].y / ONE * 4 + 1; list[n++].what = p; }
    for (int i = 0; i < GIFTS; i++) if (g->gift[i].st == SITTING || g->gift[i].st == SINKING) { list[n].y = g->gift[i].y / ONE * 4; list[n++].what = 100 + i; }
    for (int i = 0; i < PENGS; i++) if (g->peng[i].st) { list[n].y = g->peng[i].y / ONE * 4 + 2; list[n++].what = 200 + i; }
    for (int i = 1; i < n; i++) for (int j = i; j > 0 && list[j - 1].y > list[j].y; j--) { int y = list[j].y, w = list[j].what; list[j] = list[j - 1]; list[j - 1].y = y; list[j - 1].what = w; }
    for (int i = 0; i < n; i++) {
        int w = list[i].what;
        if (w < 100) draw_guy(g, m, w, ox + g->guy[w].x / ONE, oy + g->guy[w].y / ONE, me);
        else if (w < 200) draw_gift(&g->gift[w - 100], ox + g->gift[w - 100].x / ONE, oy + g->gift[w - 100].y / ONE);
        else draw_peng(&g->peng[w - 200], ox + g->peng[w - 200].x / ONE, oy + g->peng[w - 200].y / ONE, m->tick);
    }
    for (int i = 0; i < GIFTS; i++) { // falling presents, in the air
        const Gift *k = &g->gift[i];
        if (k->st == FALLING) sprite(&art_present, k->color, ox + k->x / ONE, oy + k->y / ONE - 6 - k->t * 2, 0);
    }
    draw_fx(g, ox, oy);
    draw_badges(g, m, ox, oy, me);
    draw_hud(g, m, me);
}

// ---- for the menus
static void icon(int x, int y, int tick) { // the floe rocks; a present slides, a penguin stands on the high side
    int k = tick / 5 % 24;
    k = k < 12 ? k : 24 - k; // 0 to 12
    rect(x, y, 48, 32, WATER);
    for (int i = 0; i < 4; i++) rect(x + 3 + i * 12 + (tick / 16 + i * 5) % 6, y + 4 + (i & 1) * 22, 6, 1, RGB(72, 128, 200));
    disc(x + 24, y + 20, 21, 8, RGB(144, 184, 232));
    for (int r = -8; r <= 8; r++) {
        int hw = isqrt((int64_t)21 * 21 * (64 - r * r) / 64), cut = 14 - k + r / 3;
        rect(x + 24 - hw, y + 17 + r, 2 * hw + 1, 1, ICE);
        if (cut < hw) rect(x + 24 + cut, y + 17 + r, hw - cut + 1, 1, WET);
    }
    sprite(&art_present, 1, x + 30 + k / 2, y + 12, 0);
    sprite(&art_mini[CHARLY], MINI_SIDE + walk_frame(tick), x + 13, y + 10, 1);
    art(penguin_art, 12, x + 40 - k / 3, y + 9, 1);
}

static unsigned luck(const Match *m, int p, unsigned what, unsigned when) { // 0 to 99
    unsigned h = what * 0x9E3779B1u ^ (when + 1) * 0x85EBCA6Bu ^ ((unsigned)m->luck * 10 + p + 1) * 0xC2B2AE35u;
    h = (h ^ h >> 15) * 0x2C1B3C6Du; h = (h ^ h >> 12) * 0x297A2D39u;
    return (h ^ h >> 15) % 100;
}
static int go(int dx, int dy) { return (dx > 3 ? BTN_RIGHT : dx < -3 ? BTN_LEFT : 0) | (dy > 2 ? BTN_DOWN : dy < -2 ? BTN_UP : 0); }
static void uphill(const Floe *g, int pct, int *x, int *y) { // a place on the high side, pct % of the way to the edge
    *x = (int)(-(int64_t)g->tx * g->rx * pct / 100 / (g->mag + 1)); *y = (int)(-(int64_t)g->ty * g->ry * pct / 100 / (g->mag + 1));
}
// Carry presents: walk to the nearest one and grab it (A), then walk into the sack. -1: there's none
static int fetch(const Floe *g, const Match *m, int p) {
    const Guy *u = &g->guy[p];
    int x = u->x / ONE, y = u->y / ONE;
    if (u->carry) return go(-x, -y);
    if (near_gift(g, u->x, u->y, REACH - 4) >= 0) return m->held[p] & BTN_A ? 0 : BTN_A; // a fresh press
    int i = near_gift(g, u->x, u->y, 400);
    if (i < 0) return -1;
    return go(g->gift[i].x / ONE - x, g->gift[i].y / ONE - y);
}
static void spot(const Floe *g, const Match *m, int p, int turn, int *x, int *y) { // everyone's own place around the middle, for when it's level
    int k = 0;
    for (int q = 0; q < p; q++) k += m->here[q];
    int a = k * 256 / count_here(m) + turn;
    *x = icos(a) * g->rx * 40 / 100 / 256; *y = isin(a) * g->ry * 40 / 100 / 256;
}
// The how-to page: 4 people. Line 0 keeps it level, line 1 carries a present into the sack, line 2: two people dash from side to side and tip it
static int demo(const void *state, const Match *m, int p, int line) {
    const Floe *g = state;
    const Guy *u = &g->guy[p];
    int x = u->x / ONE, y = u->y / ONE, tx, ty;
    if (u->wet) return 0;
    if (line == 2) {
        if (p >= 2) return 0;
        int side = m->tick / 110 & 1 ? -1 : 1, tx = side * g->rx * 78 / 100, b = go(tx - x, (p ? 12 : -12) - y); // side to side
        return b | (b && !u->cool && !(m->held[p] & BTN_B) && abs(tx - x) > g->rx * 50 / 100 ? BTN_B : 0);
    }
    if (line == 1 && p == 0) { int b = fetch(g, m, p); if (b >= 0) return b; }
    if (line == 1 && p && g->mag > 40) { uphill(g, 30 + p * 10, &tx, &ty); return go(tx - x, ty - y); } // the others keep it level from the high side
    if (line < 0 && (u->carry || (g->mag < LEVEL / 2 && (p & 1)))) { int b = fetch(g, m, p); if (b >= 0) return b; }
    spot(g, m, p, m->tick / 400 * 30, &tx, &ty);
    if (g->mag > LEVEL - 70) { int hx, hy; uphill(g, 40 + p * 8, &hx, &hy); tx = (tx + hx * 2) / 3; ty = (ty + hy * 2) / 3; }
    return go(tx - x, ty - y);
}
// A CPU: looks a few times a second, now and then not at all, and only notices a tilt late (when depends on its luck).
// Now and then it goes for a present; when it's next to one it grabs it, and it carries it slowly toward the sack. A dash now and then
enum { WANTS = 20 }; // % of the time a CPU is after a present
static int cpu(const void *state, const Match *m, int p) {
    const Floe *g = state;
    const Guy *u = &g->guy[p];
    if (u->wet) return 0;
    unsigned now = m->tick / 28;
    int wants = u->carry || luck(m, p, 5, now / 8) < WANTS; // after a present for a while
    if (wants && !u->carry && luck(m, p, 7, m->tick / 10) < 15 && near_gift(g, u->x, u->y, REACH - 4) >= 0) return m->held[p] & BTN_A ? 0 : BTN_A; // slow to grab
    int k = (m->tick + p * 7) % 28;
    if (k) return m->held[p] & ~(BTN_A | BTN_B);
    if (luck(m, p, 1, now) < 30) return 0;
    int x = u->x / ONE, y = u->y / ONE, tx, ty, care = LEVEL - 60 + (int)luck(m, p, 2, now / 5), b = -1;
    spot(g, m, p, m->tick / 600 * 40 + (int)luck(m, p, 3, now / 10) / 4, &tx, &ty);
    if (g->mag > care) uphill(g, 25 + (int)luck(m, p, 4, now / 4) / 2, &tx, &ty);
    else if (wants) {
        b = fetch(g, m, p);
        if (u->carry) b = go(-x + (int)luck(m, p, 8, now / 3) * 2 / 3 - 33, -y + (int)luck(m, p, 9, now / 3) / 2 - 25); // wobbles on the way to the sack
    }
    if (b < 0) {
        if (g->mag > TIPPY && !inside(g, u->x, u->y, 75)) { tx = 0; ty = 0; } // slipping near the edge: inward
        b = go(tx - x, ty - y);
    }
    if (b && !u->cool && luck(m, p, 6, now) < 8) b |= BTN_B; // a dash now and then
    return b & ~BTN_A;
}

const GameDef game_floe = { "Balance Floe", "Keep the ice floe level!", { "+: Walk to keep the floe level", "A: Carry presents to the sack", "B: Dash, but don't tip the floe!" },
                             10, 1, SONG_SLED, GAME(Floe), start, step, draw, TEAMS_NO, icon, demo, cpu, .endless = NULL };
