// Roped Together: climb the gingerbread tower, tied to your neighbours (in seat order). Everyone at the star is the goal.
// B holds on to the floor, a wall or a hook: then friends can hang from you and climb up. B + Up pulls the friend below you up,
// also one who just stands there or holds on: so nobody can keep the others down.
// All floors are thin: you jump up through them and land on top. Every section starts with a floor as wide as the tower
// (the checkpoint), so a fall never costs more than one section.
// The tower is different every time: an easy start, two of the five middle sections (some mirrored), and the lift to the star.
// 3 stars under 75 seconds (105 with four people), 2 under 127 (142), 1 for reaching it at all. 3 minutes at most.
// Endless: no top, and hot chocolate rises below you, faster and faster. It never stays far behind a quick group. Points: the height of the LOWEST
// person (10 pixels are 1 m), so leaving a friend behind brings nothing. Someone in the chocolate floats for 3 seconds: pull them out, or it's over.
// The same sections come mirrored and mixed (the moving ones get faster); what is deep in the chocolate is forgotten.
// Its ground is at y 2000000: that leaves room for hours of climbing, and y * ONE still fits.
#include "../park.h"

enum { ROPE = 48 * ONE, GRAVITY = 36, JUMP = 820, HOP = 500, WALK = 333, HEAD = 14 * ONE, HALF = 5 * ONE }; // JUMP is 36 pixels high
enum { LEFT_WALL = 12, RIGHT_WALL = 228, TOP = 76, LIMIT = 180 * 60, BUTTON_STAYS = 180, CRUMBLE = 100, COOKIE_BACK = 200 };
enum { FLOOR, LEDGE, ICE, COOKIE, SIDEWAYS, LIFT, STEP, HOOK, BUTTON }; // a STEP is only there while someone is on a BUTTON
enum { LOOSE, HOLD_FLOOR, HOLD_HOOK, HOLD_WALL };
enum { ON_HEAD = 100 }; // "on" is 0: in the air, 1 and up: that platform, ON_HEAD and up: that person's head

// The sections, easy to hard. Each starts on a floor as wide as the tower. up: pixels above that floor.
// Moving ones: how far they go to each side, and the frames for there and back.
typedef struct { int16_t x, up, w, kind, far, period; } Part;
enum { SECTIONS = 7, PARTS = 6, MOST = 48 };
enum { METER = 10, DEEP = 10 * ONE, DROWN = 180, VIEW = 200 }; // DEEP: how far you sink. VIEW: the tower is always built this far above you
static const int16_t tall[SECTIONS] = { 142, 118, 142, 134, 143, 122, 123 }, arch[SECTIONS] = { 204, 204, 204, 40, 204, 106, 40 }; // arch: where the checkpoint's arch is out of the way
static const Part parts[SECTIONS][PARTS] = { // w 0: no more
    { { 124, 30, 64, LEDGE, 0, 0 }, { 52, 58, 64, LEDGE, 0, 0 }, { 124, 86, 56, LEDGE, 0, 0 }, { 68, 114, 48, LEDGE, 0, 0 } }, // simple jumps
    { { 24, 30, 60, LEDGE, 0, 0 }, { 12, 60, 66, LEDGE, 0, 0 }, { 152, 60, 76, LEDGE, 0, 0 }, { 172, 89, 48, LEDGE, 0, 0 }, { 114, 82, 2, HOOK, 0, 0 } }, // the hook: too far to jump
    { { 104, 28, 32, SIDEWAYS, 56, 420 }, { 88, 56, 64, SIDEWAYS, -50, 480 }, { 16, 85, 56, LEDGE, 0, 0 }, { 92, 114, 64, SIDEWAYS, 48, 520 } }, // moving candy canes
    { { 80, 30, 148, LEDGE, 0, 0 }, { 80, 54, 36, STEP, 0, 0 }, { 120, 78, 108, LEDGE, 0, 0 }, { 40, 106, 56, LEDGE, 0, 0 }, // the buttons: the second is for the last one
      { 136, 30, 18, BUTTON, 0, 0 }, { 136, 78, 18, BUTTON, 0, 0 } },
    { { 36, 29, 32, COOKIE, 0, 0 }, { 72, 29, 32, COOKIE, 0, 0 }, { 120, 57, 32, COOKIE, 0, 0 }, { 156, 57, 32, COOKIE, 0, 0 }, { 60, 86, 60, ICE, 0, 0 }, { 138, 115, 60, ICE, 0, 0 } },
    { { 168, 29, 60, LEDGE, 0, 0 }, { 12, 39, 48, LEDGE, 0, 0 }, { 50, 65, 32, COOKIE, 0, 0 }, { 108, 93, 48, SIDEWAYS, 40, 440 }, { 133, 57, 2, HOOK, 0, 0 }, { 93, 59, 2, HOOK, 0, 0 } }, // two hooks
    { { 88, 57, 64, LIFT, 42, 480 } }, // everyone in the lift, and up to the star
};

typedef struct { int32_t y; int16_t x, w, kind, far, period; } Plat;
typedef struct {
    int32_t x, y, vx, vy, ox, oy;   // x, y: the middle of the feet. ox, oy: before this frame
    int32_t on, air, hold, taut;    // taut: 1 if a rope pulls now. air: frames since standing
    int32_t buffer, no_hold, wall_used, drop, drop_time, left, yank, puff, puff_x, puff_y, dip; // dip: frames in the chocolate
} Guy;
typedef struct {
    Guy guy[MAXP];
    int32_t next[MAXP], length[MAXP], stretched[MAXP]; // the rope from this seat up to the next one (-1: none)
    Plat plats[MOST];               // this game's tower, from the ground up
    int32_t count, ground;
    uint8_t cookie[MOST];
    int32_t bridge, checkpoint, checkpoint_time, below, cam, quiet, won;
    int32_t choc, gone, built, last, before, floors, lost; // endless: the chocolate's height, forgotten platforms, sections so far and the last two, floors reached
} Roped;

static int stars_now(const Match *m) { // more people on the rope get more time: 75 seconds with two, 105 with four
    int three = (45 + 15 * m->players) * 60;
    return m->tick < three ? 3 : m->tick < (three + LIMIT) / 2 ? 2 : 1;
}
// ---- platforms
static int wave(int t, int period) { // a smooth swing from -256 to 256, in between the steps of isin
    int a = t % period * 65536 / period, i = a >> 8, f = a & 255;
    return (isin(i) * (256 - f) + isin(i + 1) * f) / 256;
}
static int plat_x(const Roped *g, int i, int t) { return g->plats[i].x * ONE + (g->plats[i].kind == SIDEWAYS ? g->plats[i].far * wave(t, g->plats[i].period) : 0); }
static int plat_y(const Roped *g, int i, int t) { return g->plats[i].y * ONE + (g->plats[i].kind == LIFT ? g->plats[i].far * wave(t + g->plats[i].period / 4, g->plats[i].period) : 0); }
static int solid(const Roped *g, int i) { return g->plats[i].kind == COOKIE ? g->cookie[i] < CRUMBLE : g->plats[i].kind == STEP ? g->bridge > 0 : g->plats[i].kind < HOOK; }

static void section(Roped *g, Match *m, int s, int y, int period) { // period: percent
    int mirror = rnd(m, 2);
    g->plats[g->count++] = (Plat){ y, LEFT_WALL, RIGHT_WALL - LEFT_WALL, FLOOR, mirror ? GW - arch[s] : arch[s], 0 };
    for (const Part *a = parts[s]; a < parts[s] + PARTS && a->w; a++)
        g->plats[g->count++] = (Plat){ y - a->up, mirror ? GW - a->x - a->w : a->x, a->w, a->kind, mirror && a->kind == SIDEWAYS ? -a->far : a->far, a->period * period / 100 };
}
static void grow(Roped *g, Match *m, int highest) { // endless: new sections above, and forget what is deep in the chocolate (also its arch)
    while (g->plats[g->count - 1].y > highest - VIEW && g->count + PARTS + 1 < MOST) {
        int s = 0, k = g->built++, y = g->plats[--g->count].y; // the top floor becomes the new section's floor
        if (k) do s = k < 3 ? 1 + rnd(m, 2) : k < 8 ? rnd(m, SECTIONS) : 1 + rnd(m, SECTIONS - 1); while (s == g->last || (s == g->before && k > 2) || (s == 1 && g->last == 5) || (s == 5 && g->last == 1));
        g->before = g->last; g->last = s;
        section(g, m, s, y, clampi(104 - k * 2, 60, 100));
        g->plats[g->count++] = (Plat){ y - tall[s], LEFT_WALL, RIGHT_WALL - LEFT_WALL, FLOOR, 0, 0 };
    }
    int n = 1;
    while (n < g->count - 1 && g->plats[n].kind != FLOOR) n++;
    if (n == g->count - 1 || g->plats[n].y * ONE < g->choc + 40 * ONE) return;
    g->count -= n; g->gone += n; g->checkpoint = clampi(g->checkpoint - n, 0, MOST);
    memmove(g->plats, g->plats + n, g->count * sizeof *g->plats);
    memmove(g->cookie, g->cookie + n, g->count);
    memset(g->cookie + g->count, 0, MOST - g->count);
    for (int p = 0; p < MAXP; p++) {
        Guy *q = &g->guy[p];
        if (q->on < ON_HEAD) q->on = clampi(q->on - n, 0, MOST);
        if (q->drop < ON_HEAD) q->drop = clampi(q->drop - n, 0, MOST);
    }
}
static void build(Roped *g, Match *m) {
    if (m->endless) {
        g->ground = 2000000;
        g->choc = (g->ground + 80) * ONE;
        g->plats[g->count++].y = g->ground;
        grow(g, m, g->ground);
        return;
    }
    static const uint8_t middle[9][2] = { { 1, 2 }, { 1, 3 }, { 2, 4 }, { 2, 3 }, { 1, 4 }, { 2, 5 }, { 3, 4 }, { 3, 5 }, { 4, 5 } }; // not both with hooks. The how-to always gets { 2, 4 }, which go() can climb
    const uint8_t *two = middle[rnd(m, 9)];
#define USED(s) (!(s) || (s) == SECTIONS - 1 || (s) == two[0] || (s) == two[1])
    g->ground = TOP;
    for (int s = 0; s < SECTIONS; s++) if (USED(s)) g->ground += tall[s];
    int y = g->ground;
    for (int s = 0; s < SECTIONS; s++) {
        if (!USED(s)) continue;
        section(g, m, s, y, 100);
        y -= tall[s];
    }
    g->plats[g->count++] = (Plat){ TOP, LEFT_WALL, RIGHT_WALL - LEFT_WALL, FLOOR, 0, 0 };
}
static void start(void *state, Match *m) {
    Roped *g = state;
    int n = 0;
    build(g, m);
    for (int p = 0; p < MAXP; p++) {
        g->next[p] = -1;
        g->length[p] = ROPE;
        if (!m->here[p]) continue;
        g->guy[p] = (Guy){ .x = (120 + (n++ * 2 - m->players + 1) * 13) * ONE, .y = g->ground * ONE, .on = 1 };
    }
    g->cam = (g->ground - 140) * ONE;
}

// ---- the rope: pulls only when it's longer than it should be. Someone standing can't be pulled down, only sideways.
static int distance(const Guy *a, const Guy *b) { int64_t dx = b->x - a->x, dy = b->y - a->y; return isqrt(dx * dx + dy * dy); }
static int limit(int v, int most) { return clampi(v, -most, most); }
static void pull(const Roped *g, Match *m, Guy *a, Guy *b, int length, int speeds) {
    int d = distance(a, b), dx = b->x - a->x, dy = b->y - a->y;
    if (d <= length - (speeds ? ONE / 2 : 0) || d < ONE) return;
    int nx = (int)((int64_t)dx * 256 / d), ny = (int)((int64_t)dy * 256 / d), torn = d > length + 32 * ONE; // too far: holding on doesn't help
    Guy *two[2] = { a, b };
    int weight[2], flat[2], sum = 0;
    for (int k = 0; k < 2; k++) {
        Guy *q = two[k];
        int ice = q->on && q->on < ON_HEAD && g->plats[q->on - 1].kind == ICE;
        weight[k] = q->hold && !torn ? 0 : q->on && !ice ? 1 : 2;
        flat[k] = q->on && (k ? dy < 0 : dy > 0);
        sum += weight[k] * (flat[k] ? nx * nx / 256 : 256);
    }
    a->taut = b->taut = 1;
    if (sum < 24) return;
    int much = d - length;
    if (speeds) {
        int va = (a->vx * nx + (flat[0] ? 0 : a->vy * ny)) / 256, vb = (b->vx * nx + (flat[1] ? 0 : b->vy * ny)) / 256;
        much = vb - va;
        if (much <= 0) return;
        if (much > 500) for (int k = 0; k < 2; k++) if (!two[k]->yank) { two[k]->yank = 40; sfx(m, SFX_BOUNCE, (int)(two[k] - g->guy)); }
    }
    for (int k = 0; k < 2; k++) {
        int s = k ? -1 : 1, by = (int)((int64_t)much * 256 * weight[k] / sum) * s;
        int bx = limit((int)((int64_t)by * nx / 256), 3 * ONE), up = flat[k] ? 0 : limit((int)((int64_t)by * ny / 256), 3 * ONE);
        if (speeds) { two[k]->vx += bx; two[k]->vy += up; } else { two[k]->x += bx; two[k]->y += up; }
    }
}
static void ropes(Roped *g, Match *m, int speeds) {
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < MAXP; k++) { int p = i & 1 ? MAXP - 1 - k : k; if (g->next[p] >= 0) pull(g, m, &g->guy[p], &g->guy[g->next[p]], g->length[p], speeds); } // up and down in turns
}
// On a floor, a hook or a wall, or on the head of someone who is. Without this two people could lift each other in the air.
static const Guy *under(const Roped *g, const Guy *q) { // the lowest one of a pile of people
    for (int k = 0; k < MAXP && q->on >= ON_HEAD; k++) q = &g->guy[q->on - ON_HEAD];
    return q;
}
static int firm(const Roped *g, const Guy *q) {
    q = under(g, q);
    return q->on ? q->on < ON_HEAD : q->hold > HOLD_FLOOR;
}
static void puff(Guy *q) { q->puff = 16; q->puff_x = q->x; q->puff_y = q->y; }
static void put(Guy *q, int x, int y) {
    Guy fresh = { .x = x, .y = y, .ox = x, .oy = y, .air = 10, .left = q->left };
    *q = fresh;
    puff(q);
}
// Who hangs from whom: climbing, pulling up, and the rope going back to its normal length.
static void rope_length(Roped *g, Match *m, int p) {
    int n = g->next[p], d = distance(&g->guy[p], &g->guy[n]);
    int low = g->guy[p].y > g->guy[n].y ? p : n;
    Guy *lo = &g->guy[low], *hi = &g->guy[low == p ? n : p];
    int reel = hi->hold && hi->on != ON_HEAD + low && m->held[hi - g->guy] & BTN_UP, up = reel || m->held[low] & BTN_UP, tight = d > g->length[p] - 2 * ONE;
    if (reel && !tight) g->length[p] -= ONE; // take in the slack: this also lifts a friend who just stands there
    if (reel && lo->hold) { lo->hold = LOOSE; lo->no_hold = 20; } // a friend who pulls you up is stronger than your own grip
    if (!lo->hold && ((!lo->on && lo->air > 5 && tight) || reel) && lo->y - hi->y > 3 * ONE) { // hanging, or pulled up
        int safe = firm(g, hi);
        if (up) g->length[p] -= 190;
        else if (m->held[low] & BTN_DOWN) g->length[p] += 190;
        g->length[p] = clampi(g->length[p], (hi->on ? 6 : 13) * ONE, g->length[p] > ROPE ? g->length[p] : ROPE);
        if (up && m->tick % 12 == 0) sfx(m, SFX_REEL, low);
        if (up && safe && hi->on && d < 12 * ONE) { // over the edge: now standing next to them, also with more friends hanging below
            lo->x = lo->ox = hi->x; lo->y = lo->oy = hi->y;
            lo->on = hi->on; lo->vx = lo->vy = lo->air = lo->buffer = 0;
            sfx(m, SFX_CONFIRM, low);
        } else if (safe && lo->buffer && !lo->on) { // a little jump from the rope
            lo->vy = -HOP;
            lo->buffer = 0;
            g->length[p] = ROPE;
            sfx(m, SFX_JUMP, low);
        }
    } else if (g->length[p] < ROPE) g->length[p] = clampi(g->length[p] + ONE, 0, ROPE);
    if (g->length[p] > ROPE) g->length[p] = clampi(g->length[p] - ONE, ROPE, 2000 * ONE);
    // really stuck (that shouldn't happen): the lower one comes to the higher one
    g->stretched[p] = d > g->length[p] + 20 * ONE ? g->stretched[p] + 1 : 0;
    if (g->stretched[p] > 150) { put(lo, hi->x, hi->y); g->stretched[p] = 0; sfx(m, SFX_WHOOSH, low); }
}

// ---- one person
static void move(Roped *g, Match *m, int p) {
    Guy *q = &g->guy[p];
    int held = m->held[p], dir = !!(held & BTN_RIGHT) - !!(held & BTN_LEFT), t = m->tick;
    if (dir) q->left = dir < 0;
    if (m->pressed[p] & BTN_A) q->buffer = 7;
    else if (q->buffer) q->buffer--;
    if (q->no_hold) q->no_hold--;
    if (q->drop_time) q->drop_time--;
    if (q->yank) q->yank--;
    if (q->puff) q->puff--;
    if (q->on && q->on < ON_HEAD) { // carried along
        q->x += plat_x(g, q->on - 1, t) - plat_x(g, q->on - 1, t - 1 < 0 ? 0 : t - 1);
        q->y = plat_y(g, q->on - 1, t);
    }
    q->ox = q->x; q->oy = q->y;
    // hold on?
    int was = q->hold;
    q->hold = LOOSE;
    if (held & BTN_B && !q->no_hold) {
        if (q->on) q->hold = firm(g, q) ? HOLD_FLOOR : LOOSE;
        else {
            for (int i = 0; i < g->count && !q->hold; i++) {
                int hx = (g->plats[i].x + 1) * ONE, hy = (g->plats[i].y + 12) * ONE;
                if (g->plats[i].kind != HOOK || abs(q->x - hx) >= 13 * ONE || abs(q->y - hy) >= 16 * ONE) continue;
                q->hold = HOLD_HOOK;
                q->x += limit(hx - q->x, 2 * ONE); q->y += limit(hy - q->y, 2 * ONE);
            }
            if (!q->hold && (!q->wall_used || was == HOLD_WALL) && (q->x <= LEFT_WALL * ONE + HALF + ONE || q->x >= RIGHT_WALL * ONE - HALF - ONE)) { q->hold = HOLD_WALL; q->wall_used = 1; }
        }
    }
    if (q->hold && !was) sfx(m, q->hold == HOLD_HOOK ? SFX_CATCH : SFX_BUMP, p);
    if ((q->on && q->on < ON_HEAD) || q->hold == HOLD_HOOK) q->wall_used = 0; // a wall saves you once; it's no ladder
    // jump, or drop through a thin floor
    if (q->buffer && q->on && held & BTN_DOWN && (q->on >= ON_HEAD || g->plats[q->on - 1].kind != FLOOR)) {
        q->drop = q->on; q->drop_time = 14; q->on = 0; q->buffer = 0; q->hold = LOOSE; q->air = 10; q->vy = ONE;
        q->no_hold = 14;
    } else if (q->buffer && (q->air <= 6 || q->hold)) {
        for (int o = 0; o < MAXP; o++) { // whoever stands on your head flies along
            Guy *f = &g->guy[o];
            if (o == p || f->on < ON_HEAD || f->hold || under(g, f) != under(g, q) || f->y >= q->y) continue;
            f->vy = q->hold == HOLD_WALL ? -400 : -JUMP;
            f->air = 10; // in the air from now on
        }
        for (int o = 0; o < MAXP; o++) if (g->guy[o].air == 10 && g->guy[o].on >= ON_HEAD) g->guy[o].on = 0;
        q->vy = q->hold == HOLD_WALL ? -400 : -JUMP; // a wall only gives a little push
        if (q->hold == HOLD_WALL) q->vx = q->x < 120 * ONE ? WALK : -WALK;
        q->no_hold = 12; q->hold = LOOSE; q->buffer = 0; q->on = 0; q->air = 10;
        sfx(m, SFX_JUMP, p);
        for (int o = 0; o < MAXP; o++) { // a friend pulled up close comes along
            int low = o < p ? o : p, other = o < p ? p : o;
            Guy *f = &g->guy[o];
            if (o != p && g->next[low] == other && g->length[low] < 18 * ONE && !f->on && !f->hold) { f->vx = q->vx = WALK * dir; f->vy = q->vy; f->air = 10; }
        }
    }
    if (q->hold) { q->vx = q->vy = 0; return; }
    // walk, fly or swing
    int ice = q->on && q->on < ON_HEAD && g->plats[q->on - 1].kind == ICE, swing = !q->on && q->taut;
    int push = swing ? 10 : ice ? 8 : q->on ? 36 : 28, slow = swing ? 1 : ice ? 2 : q->on ? (q->taut ? 9 : 40) : 5;
    if (!dir) q->vx -= limit(q->vx, slow);
    else if (swing) { if (q->vx * dir < 700) q->vx += push * dir; }
    else q->vx += limit(WALK * dir - q->vx, push);
    if (swing) q->vx -= q->vx / 128;
    if (!q->on) q->vy += GRAVITY;
    q->vx = limit(q->vx, 5 * ONE);
    q->vy = clampi(q->vy, -5 * ONE, 4 * ONE);
}
// Lands on everything that was under the feet before and isn't now: nothing can fall through, however fast.
static void land(Roped *g, Match *m, int p) {
    Guy *q = &g->guy[p];
    int was = q->on, t = m->tick, top = 0, x = clampi(q->x, LEFT_WALL * ONE + HALF, RIGHT_WALL * ONE - HALF);
    if (x != q->x) { q->x = x; q->vx = 0; }
    if (q->hold > HOLD_FLOOR) { q->on = 0; q->air = q->hold == HOLD_HOOK ? 0 : q->air + 1; return; } // you can still jump just after letting go of a hook
    q->on = 0;
    if (q->vy >= 0) for (int i = 0; i < g->count; i++) {
        if (abs(q->y - g->plats[i].y * ONE) > 60 * ONE || !solid(g, i) || (q->drop_time && q->drop == i + 1)) continue;
        int now = plat_y(g, i, t), before = was == i + 1 ? now : plat_y(g, i, t ? t - 1 : 0), px = plat_x(g, i, t);
        if (q->oy > before + 64 || q->y < now - (was == i + 1 ? 64 : 0) || q->x < px - HALF || q->x > px + g->plats[i].w * ONE + HALF) continue;
        if (!q->on || now < top) { q->on = i + 1; top = now; }
    }
    if (q->vy >= 0 && !q->on) for (int o = 0; o < MAXP; o++) { // on someone's head
        Guy *u = &g->guy[o];
        if (o == p || !m->here[o] || (q->drop_time && q->drop >= ON_HEAD) || !firm(g, u)) continue;
        int now = u->y - HEAD, stick = was == ON_HEAD + o ? 64 + (u->y > u->oy ? u->y - u->oy : 0) : 0;
        if (q->oy > u->oy - HEAD + 5 * ONE || q->y < now - stick || abs(q->x - u->x) > 9 * ONE) continue;
        q->on = ON_HEAD + o; top = now;
        if (was == q->on) q->x = clampi(q->x + u->x - u->ox, LEFT_WALL * ONE + HALF, RIGHT_WALL * ONE - HALF);
        break;
    }
    if (q->on) {
        q->y = top;
        if (q->air > 14) { puff(q); sfx(m, SFX_LAND, p); }
        q->vy = q->air = 0;
    } else { q->air++; q->hold = LOOSE; }
}

// Two people who just stand on the same spot slowly step aside, so that you can see everyone. Never off the edge.
static void spread(Roped *g, const Match *m) {
    for (int p = 0; p < MAXP; p++) for (int o = p + 1; o < MAXP; o++) {
        Guy *two[2] = { &g->guy[p], &g->guy[o] };
        int on = two[0]->on, d = two[1]->x - two[0]->x, side = d < 0 ? -1 : 1;
        if (!m->here[p] || !m->here[o] || !on || on >= ON_HEAD || two[1]->on != on || abs(d) >= 12 * ONE || (m->held[p] | m->held[o]) & (BTN_LEFT | BTN_RIGHT)) continue;
        int x = plat_x(g, on - 1, m->tick), w = g->plats[on - 1].w * ONE;
        for (int k = 0; k < 2; k++) {
            int to = two[k]->x + (k ? side : -side) * 80;
            if (!two[k]->hold && to > x + HALF && to < x + w - HALF) two[k]->x = to;
        }
    }
}

static int lowest(const Roped *g, const Match *m) { // whose feet are the lowest
    int low = -1;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && (low < 0 || g->guy[p].y > g->guy[low].y)) low = p;
    return low;
}
static void chocolate(Roped *g, Match *m) { // it rises faster with time, and when everyone is far above it. People in it float
    const Guy *low = &g->guy[lowest(g, m)];
    int gap = g->choc - low->y, far = gap - 110 * ONE;
    g->choc -= 8 + m->tick / 1100 + (int)((int64_t)m->tick * m->tick / 25000000) + (far > 0 ? far / 500 : 0);
    if (gap > 200 * ONE) g->choc = low->y + 200 * ONE;
    if ((low->on || low->hold) && (g->ground - low->y / ONE) / METER > m->points) m->points = (g->ground - low->y / ONE) / METER;
    for (int p = 0; p < MAXP; p++) {
        Guy *q = &g->guy[p];
        int deep = q->y - g->choc;
        if (!m->here[p]) continue;
        if (deep <= 3 * ONE) { if (q->dip && (q->on || q->hold)) q->dip--; continue; }
        if (!q->dip || q->vy > 2 * ONE) sfx(m, SFX_SPLASH, EVERYONE);
        if (++q->dip % 30 == 20) sfx(m, SFX_TICK_FAST, EVERYONE);
        if (q->dip >= DROWN) g->lost = 1;
        if (deep < DEEP) continue;
        q->y -= limit(deep - DEEP, 2 * ONE); // up to the surface, also from a floor
        q->on = q->hold = LOOSE; q->no_hold = 10;
        q->vx = limit(q->vx, WALK / 2);
        q->vy = q->buffer ? -HOP : 0; // a little jump
        q->buffer = 0;
    }
    if (g->lost) sfx(m, SFX_LOSE, EVERYONE);
}

static void step(void *state, Match *m) {
    Roped *g = state;
    int people = 0, up = 0, pressing = 0, highest = 1 << 30, sum = 0;
    if (g->lost) { if (++g->lost > 70) m->over = 1; return; }
    if (g->won) { // a little party at the star
        if (++g->won > 70) m->over = 1;
        return;
    }
    for (int p = 0; p < MAXP; p++) { // the rope goes from everyone to the next one who is still here
        int old = g->next[p];
        g->next[p] = -1;
        if (!m->here[p]) continue;
        for (int n = p + 1; n < MAXP && g->next[p] < 0; n++) if (m->here[n]) g->next[p] = n;
        if (g->next[p] >= 0 && g->next[p] != old && m->tick) { int d = distance(&g->guy[p], &g->guy[g->next[p]]); g->length[p] = d > ROPE ? d : ROPE; }
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) { move(g, m, p); pressing |= m->held[p]; }
    for (int p = 0; p < MAXP; p++) if (g->next[p] >= 0) rope_length(g, m, p);
    for (int p = 0; p < MAXP; p++) g->guy[p].taut = 0;
    ropes(g, m, 1);
    for (int p = 0; p < MAXP; p++) if (m->here[p] && !g->guy[p].hold) { g->guy[p].x += g->guy[p].vx; g->guy[p].y += g->guy[p].vy; }
    ropes(g, m, 0);
    for (int p = 0; p < MAXP; p++) if (m->here[p]) land(g, m, p);
    spread(g, m);

    // cookies, buttons
    for (int i = 0; i < g->count; i++) {
        if (g->plats[i].kind != COOKIE) continue;
        int there = 0;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && g->guy[p].on == i + 1) { there = 1; if (g->cookie[i] == CRUMBLE - 1) sfx(m, SFX_CRUMBLE, p); }
        if (g->cookie[i] || there) g->cookie[i]++;
        if (g->cookie[i] >= COOKIE_BACK) g->cookie[i] = 0;
    }
    int press = 0;
    for (int i = 0; i < g->count; i++) if (g->plats[i].kind == BUTTON) for (int p = 0; p < MAXP; p++)
        press |= m->here[p] && g->guy[p].on && g->guy[p].on < ON_HEAD && abs(g->guy[p].x - (g->plats[i].x + 9) * ONE) < 12 * ONE && g->guy[p].y == g->plats[i].y * ONE;
    if (press) { if (!g->bridge) sfx(m, SFX_BUTTON, EVERYONE); g->bridge = BUTTON_STAYS; }
    else if (g->bridge && --g->bridge < 60 && g->bridge % 20 == 10) sfx(m, SFX_TICK_FAST, EVERYONE); // it blinks

    // how far is everyone?
    for (int p = 0; p < MAXP; p++) {
        Guy *q = &g->guy[p];
        if (!m->here[p]) continue;
        int y = q->y / ONE;
        people++; sum += y;
        if (y < highest) highest = y;
        up += q->on && y <= TOP;
        if (q->on && q->on < ON_HEAD && g->plats[q->on - 1].kind == FLOOR && q->on - 1 > g->checkpoint) {
            g->checkpoint = q->on - 1;
            g->checkpoint_time = m->tick;
            g->floors++;
            if (g->checkpoint < g->count - 1) sfx(m, SFX_PERFECT, EVERYONE);
        }
    }
    if (!people) { m->over = 1; return; }
    // the one who held everybody has left, and the rest fell: back to the checkpoint
    g->below = highest > g->plats[g->checkpoint].y + 20 ? g->below + 1 : 0;
    if (g->below > 120) {
        int n = 0;
        for (int p = 0; p < MAXP; p++) if (m->here[p]) put(&g->guy[p], (120 + (n++ * 2 - people + 1) * 13) * ONE, (g->plats[g->checkpoint].y - 10) * ONE);
        g->below = 0;
        sfx(m, SFX_WHOOSH, EVERYONE);
    }
    g->cam += limit(((sum / people - 100) * ONE - g->cam) / 12, 5 * ONE);
    if (m->endless) { chocolate(g, m); grow(g, m, highest); return; }
    g->quiet = pressing ? 0 : g->quiet + 1;
    int left = LIMIT - m->tick;
    if (left <= 600 && left > 0 && left % 60 == 0) sfx(m, SFX_COUNTDOWN, EVERYONE);
    if (up == people) {
        m->stars = stars_now(m);
        g->won = 1;
        sfx(m, SFX_RECORD, EVERYONE);
    } else if (left <= 0 || g->quiet > 60 * 60) m->over = 1;
}

// ---- the picture
enum { INK = RGB(40, 16, 16) };
static void draw_plat(const Roped *g, const Match *m, int i, int cam) {
    const Plat *k = &g->plats[i];
    int t = m->tick ? m->tick - 1 : 0, x = plat_x(g, i, t) / ONE, y = plat_y(g, i, t) / ONE - cam, w = k->w; // the place of the last step
    if (y < -24 || y > GH + 8 || k->kind >= HOOK) return;
    if (k->kind == COOKIE) {
        int c = g->cookie[i];
        if (c < CRUMBLE) sprite(&art_platforms, c > 40 ? 2 : 3, x + 16 + (c ? c / 3 % 2 : 0), y + 6, 0);
        else if (c < CRUMBLE + 24) sprite(&art_platforms, 4 + (c - CRUMBLE) / 8, x + 16, y + 6 + (c - CRUMBLE) / 2, 0);
        else if (c > COOKIE_BACK - 30 && c & 4) sprite(&art_platforms, 3, x + 16, y + 6, 0);
    } else if (k->kind == SIDEWAYS || k->kind == LIFT) { // a candy cane
        rect(x, y, w, 8, INK); rect(x + 1, y - 1, w - 2, 10, INK); rect(x + 1, y, w - 2, 8, RGB(248, 248, 248));
        for (int a = 0; a < w - 2; a++) for (int b = 0; b < 8; b++) if ((a + b) % 12 < 6) rect(x + 1 + a, y + b, 1, 1, b > 5 ? RGB(160, 24, 40) : RGB(224, 40, 56)); else if (b > 5) rect(x + 1 + a, y + b, 1, 1, RGB(184, 192, 224));
        for (int s = 0; s < 2; s++) { int c = s ? x + w - 8 : x + 8; disc(c, y + 10, 4, 4, INK); disc(c, y + 10, 3, 3, RGB(40, 152, 72)); rect(c - 1, y + 8, 2, 2, RGB(152, 232, 144)); }
    } else if (k->kind == STEP) {
        if (g->bridge > 60 || (g->bridge && g->bridge / 5 & 1)) { rect(x, y, w, 8, INK); rect(x + 1, y + 1, w - 2, 6, RGB(40, 152, 72)); rect(x + 1, y + 1, w - 2, 2, RGB(152, 232, 144)); }
        else for (int a = 0; a < w; a += 6) { rect(x + a, y, 3, 1, RGB(104, 200, 120)); rect(x + a, y + 7, 3, 1, RGB(104, 200, 120)); }
    } else {
        int ice = k->kind == ICE, h = k->kind == FLOOR ? 12 : 9;
        rect(x, y, w, h, INK);
        rect(x + 1, y + 1, w - 2, h - 2, ice ? RGB(112, 168, 232) : RGB(176, 104, 48));
        rect(x + 1, y + h - 3, w - 2, 2, ice ? RGB(72, 120, 200) : RGB(128, 68, 32));
        rect(x + 1, y, w - 2, 3, ice ? RGB(208, 240, 248) : RGB(248, 248, 248));
        for (int a = 3; a < w - 5; a += 8) { // icing drips, or icicles
            int drip = (a * 7 + (i + g->gone) * 5) % 4;
            if (ice) { rect(x + a, y + h, 3, 2, RGB(176, 216, 248)); rect(x + a + 1, y + h + 2, 1, 1 + drip, RGB(208, 240, 248)); }
            else rect(x + a, y + 3, 4, 1 + drip / 2, RGB(248, 248, 248));
        }
        if (k->kind == FLOOR) for (int a = 10; a < w; a += 20) { // gumdrops
            static const uint16_t drops[4] = { RGB(224, 48, 56), RGB(56, 168, 80), RGB(248, 200, 48), RGB(72, 136, 232) };
            rect(x + a, y + 6, 4, 3, drops[a / 20 % 4]); rect(x + a + 1, y + 5, 2, 1, drops[a / 20 % 4]);
        }
        if (ice) for (int a = 10; a < w - 8; a += 18) line(x + a, y + 1, x + a + 4, y + 1, RGB(248, 248, 248));
    }
}
static void draw_arch(int x, int y, int lit, int since) { // a checkpoint: two candy canes and a garland
    for (int s = -1; s <= 1; s += 2) {
        rect(x + s * 13 - 3, y - 28, 6, 28, INK);
        for (int a = 0; a < 27; a++) rect(x + s * 13 - 2, y - 27 + a, 4, 1, a / 3 % 2 ? lit ? RGB(224, 40, 56) : RGB(112, 88, 104) : lit ? RGB(248, 248, 248) : RGB(160, 152, 168));
    }
    for (int a = -15; a <= 15; a++) { int h = y - 27 - (225 - a * a) / 28; rect(x + a, h - 1, 1, 6, INK); rect(x + a, h, 1, 4, lit ? a & 2 ? RGB(40, 152, 72) : RGB(88, 192, 96) : RGB(80, 104, 96)); }
    for (int a = -10; a <= 10; a += 10) rect(x + a - 1, y - 27 - (225 - a * a) / 28 + 1, 3, 3, lit ? since / 12 % 2 ? RGB(248, 224, 64) : RGB(232, 48, 56) : RGB(120, 120, 120));
}
static int party(const Roped *g, int p) { return g->won ? abs(isin(g->won * 5 + p * 40)) / 32 : 0; } // how high someone jumps at the star
static void draw_rope(const Roped *g, int p, int cam) {
    const Guy *a = &g->guy[p], *b = &g->guy[g->next[p]];
    int x0 = a->x / ONE, y0 = a->y / ONE - 6 - cam - party(g, p), x1 = b->x / ONE, y1 = b->y / ONE - 6 - cam - party(g, g->next[p]), low = (y0 > y1 ? y0 : y1) + 5;
    int sag = clampi((g->length[p] - distance(a, b)) / ONE / 2, 0, 20);
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i <= 48; i++) {
        int x = x0 + (x1 - x0) * i / 48, y = y0 + (y1 - y0) * i / 48 + sag * i * (48 - i) / 576;
        if (a->on && b->on && y > low) y = low;
        if (!pass) rect(x - 1, y - 1, 4, 4, INK);
        else rect(x, y, 2, 2, i / 4 % 2 ? RGB(248, 96, 80) : RGB(255, 240, 208));
    }
}
// Everyone's ring first, then the pegs, the people and the puffs: so a ring or a peg never lies over a friend's body.
enum { RINGS, PEGS, PEOPLE, PUFFS, PASSES };
static void draw_guy(const Roped *g, const Match *m, int p, int cam, int pass) {
    const Guy *q = &g->guy[p];
    int x = q->x / ONE, y = q->y / ONE - cam - party(g, p), f = MINI_DOWN, flip = q->left;
    if (g->lost && q->dip >= DROWN) y += g->lost / 4; // glug
    if (g->won) f = MINI_CHEER;
    else if (q->hold == HOLD_FLOOR) f = MINI_DOWN;
    else if (q->hold || (!q->on && q->taut)) f = MINI_CHEER; // hanging
    else if (!q->on) f = MINI_SIDE + 1;
    else if (m->held[p] & (BTN_LEFT | BTN_RIGHT)) f = MINI_SIDE + walk_frame(m->tick);
    if (f < MINI_SIDE || f >= MINI_WINDUP) flip = 0;
    if (pass == RINGS) { ellipse(x, y - 2, 9, 4, shade_of(m, p)); ellipse(x, y - 3, 9, 4, color_of(m, p)); ellipse(x, y - 3, 8, 3, color_of(m, p)); } // like mini()
    if (pass == PEOPLE) sprite(&art_mini[m->who[p]], f, x, y - 8, flip);
    if (pass == PEGS && q->hold == HOLD_FLOOR && !g->won) for (int s = -1; s <= 1; s += 2) { // a peg on both sides: this one stands firm
        rect(x + s * 10 - 2, y - 8, 4, 9, INK); rect(x + s * 10 - 1, y - 7, 2, 7, RGB(248, 224, 64));
    }
    if (pass != PUFFS || g->won) return;
    if (q->yank > 28) for (int s = -1; s <= 1; s += 2) line(x + s * 10, y - 14, x + s * 13, y - 17, RGB(248, 248, 160));
    if (q->puff) for (int s = -1; s <= 1; s += 2) sprite(&art_puff, 2 - q->puff / 6, q->puff_x / ONE + s * (7 + (16 - q->puff) / 3), q->puff_y / ONE - 3 - cam, s < 0);
}
static void draw_arrow(const Roped *g, const Match *m, int me, int cam) { // above you. With a friend there (on your head): next to you, so it doesn't hide them
    const Guy *q = &g->guy[me];
    int x = q->x / ONE, y = q->y / ONE - cam - party(g, me), f = m->tick / 16 & 1, lift = 0, beside[2] = { x < 34, x > GW - 34 };
    for (int p = 0; p < MAXP; p++) {
        int dx = (g->guy[p].x - q->x) / ONE, up = (q->y - g->guy[p].y) / ONE;
        if (p == me || !m->here[p]) continue;
        if (abs(up) < 14 && abs(dx) > 4 && abs(dx) < 30) beside[dx > 0] = 1;
    }
    for (int it = 0; it < MAXP; it++) for (int p = 0; p < MAXP; p++) { // how high is the pile of friends on your head
        int dx = (g->guy[p].x - q->x) / ONE, up = (q->y - g->guy[p].y) / ONE;
        if (p != me && m->here[p] && abs(dx) < 12 && up > lift + 4 && up < lift + 28) lift = up;
    }
    if (!lift) { sprite(&art_arrow, f, x, y - 22, 0); return; }
    if (beside[0] && beside[1]) { sprite(&art_arrow, f, x, clampi(y - lift - 22, 22, GH), 0); return; } // no room at the sides: above the pile
    const Sheet *s = &art_arrow;
    const uint16_t *px = s->px + f * s->w * s->h;
    for (int b = 0; b < s->h; b++) for (int a = 0; a < s->w; a++, px++) // the same arrow on its side
        if (*px != CLEAR) rect(beside[1] ? x - 18 + b - s->h / 2 : x + 18 - b + s->h / 2, y - 8 + a - s->w / 2, 1, 1, *px);
}
static void draw_chocolate(const Roped *g, const Match *m, int cam) { // inside the tower, in front of everything there. The edge is a bit clear
    int y = g->choc / ONE - cam, x0 = LEFT_WALL + 1, w = RIGHT_WALL - LEFT_WALL - 2;
    if (y > GH + 12) return;
    for (int a = 0; a < w; a += 2) { // waves with foam
        int h = y + isin(a * 3 + m->tick) / 110 + isin(a * 5 - m->tick * 2) / 200;
        shade(x0 + a, h + 3, 2, 12, RGB(104, 56, 32), 27);
        rect(x0 + a, h + 15, 2, GH, RGB(88, 44, 28));
        rect(x0 + a, h - 1, 2, 1, INK); rect(x0 + a, h, 2, 2, RGB(248, 224, 192)); rect(x0 + a, h + 2, 2, 1, RGB(184, 120, 72));
    }
    for (int i = 0; i < 5; i++) { // marshmallows, and bubbles below
        int x = x0 + 18 + i * 45 + isin(m->tick / 2 + i * 60) / 40, h = y + isin((x - x0) * 3 + m->tick) / 110, k = (m->tick + i * 37) % 90;
        rect(x - 5, h - 4, 10, 8, INK); rect(x - 4, h - 5, 8, 10, INK); rect(x - 4, h - 4, 8, 8, i & 1 ? RGB(255, 208, 216) : RGB(255, 248, 240)); rect(x - 4, h + 2, 8, 2, i & 1 ? RGB(224, 160, 176) : RGB(216, 200, 200));
        ellipse(x + 14, y + 52 - k / 3, 2 + i % 2, 2 + i % 2, RGB(152, 92, 56));
    }
}

static void draw(const void *state, const Match *m, int me) {
    const Roped *g = state;
    int cam = g->cam / ONE, mine = me >= 0 && me < MAXP && m->here[me];
    char t[40];
    if (mine) cam = clampi(cam, g->guy[me].y / ONE - 150, g->guy[me].y / ONE - 46);
    cam = clampi(cam, -14, g->ground + 14 - GH);
    backdrop(&art_shop, 0, (cam + 20) / 2);
    shade(0, 0, GW, GH, RGB(40, 24, 48), 22); // far away: only the ledges look solid
    for (int s = 0; s < 2; s++) { // the tower's walls: gingerbread bricks with icing
        int x = s ? RIGHT_WALL : 0;
        rect(x, 0, 12, GH, RGB(152, 84, 40));
        for (int y = -((cam + 1600) % 16); y < GH; y += 16) { rect(x, y, 12, 1, RGB(232, 224, 224)); rect(x, y + 14, 12, 2, RGB(112, 56, 32)); }
        rect(s ? x : x + 10, 0, 2, GH, RGB(248, 248, 248)); rect(s ? x - 1 : x + 12, 0, 1, GH, INK);
    }
    if (g->ground + 12 - cam < GH) rect(0, g->ground + 12 - cam, GW, 20, RGB(216, 232, 248));
    for (int i = 0; i < g->count; i++) { // signs on the wall, behind everything. Not under the lines at the top and the bottom
        const Plat *k = &g->plats[i];
        if (k->kind == HOOK && k[-1].kind != HOOK && k->y - 16 - cam > 22 && k->y - 16 - cam < 160) text(k->x + 1, k->y - 16 - cam, "B: Hook", YELLOW);
        if (k->kind == BUTTON && k[1].kind == BUTTON && k->y - 31 - cam > 22 && k->y - 31 - cam < 160) text(k->x + 9, k->y - 31 - cam, "Wait here", YELLOW);
    }
    for (int i = 1; i < g->count - 1; i++) if (g->plats[i].kind == FLOOR) draw_arch(g->plats[i].far, g->plats[i].y - cam, g->checkpoint >= i, m->tick);
    for (int i = 0; i < g->count; i++) draw_plat(g, m, i, cam);
    for (int i = 0; i < g->count; i++) if (g->plats[i].kind == BUTTON) {
        int x = g->plats[i].x + 9, y = g->plats[i].y - cam, down = g->bridge == BUTTON_STAYS ? 2 : 0;
        rect(x - 9, y - 5 + down, 18, 6 - down, INK); rect(x - 8, y - 4 + down, 16, 4 - down, g->bridge ? RGB(88, 208, 96) : RGB(232, 48, 56)); rect(x - 7, y - 4 + down, 14, 1, RGB(255, 208, 200));
    }
    for (int i = 0; i < g->count; i++) if (g->plats[i].kind == HOOK) {
        static const char *const hook[] = {
            "...kkkkk...", "..kRRwwRk..", ".kRwkkkRwk.", ".kwwk.kwRk.", ".kRRk.kRRk.", ".kwRk.kRwk.", "..kk..kwwk.", "......kRRk.", ".....kkRwkk", "....kyYYYYk", "....kkkkkkk" };
        int x = g->plats[i].x + 1, y = g->plats[i].y - cam;
        disc(x, y, 10, 10, RGB(96, 56, 40)); ellipse(x, y, 10, 10, m->tick / 20 & 1 ? RGB(248, 224, 64) : RGB(200, 152, 48));
        art(hook, 11, x, y, 0);
    }
    int sy = TOP - 22 - cam - (g->won ? abs(isin(g->won * 4)) / 20 : 0);
    if (sy > -30) {
        for (int i = 0; i < 8; i++) { int a = m->tick / 2 + i * 32; line(120 + icos(a) / 15, sy + isin(a) / 15, 120 + icos(a) / 11, sy + isin(a) / 11, RGB(248, 224, 96)); }
        sprite_big(&art_ornaments, 21, 120, sy, 0, 2);
    }
    for (int p = 0; p < MAXP; p++) if (g->next[p] >= 0 && m->here[p] && m->here[g->next[p]]) draw_rope(g, p, cam);
    int order[MAXP], n = 0;
    for (int p = 0; p < MAXP; p++) { // from high to low: a head is in front of the feet on it. Side by side, you are in front
        if (!m->here[p]) continue;
        int k = n++;
        for (; k && (g->guy[order[k - 1]].y > g->guy[p].y || (order[k - 1] == me && g->guy[me].y == g->guy[p].y)); k--) order[k] = order[k - 1];
        order[k] = p;
    }
    for (int pass = 0; pass < PASSES; pass++) for (int k = 0; k < n; k++) draw_guy(g, m, order[k], cam, pass);
    if (m->endless) draw_chocolate(g, m, cam);
    if (mine) draw_arrow(g, m, me, cam);
    int since = g->checkpoint ? m->tick - g->checkpoint_time : 999;
    if (g->won || since < 70) for (int i = 0; i < 24; i++) { // confetti
        int a = g->won ? g->won : since, x = 120 + (i * 37 % 41 - 20) * (a + 8) / 14, y = g->plats[g->checkpoint].y - cam - 30 - (i * 13 % 23 + 20) * a / 20 + a * a / 30;
        rect(x, y, 2, 2, seat_color[i % 6]);
    }
    // time, the stars you can still get, and the height. Endless: the height, and how far the chocolate is below the lowest one
    shade(0, 0, GW, 15, RGB(16, 8, 32), 22);
    const char *help = since < 70 && g->checkpoint < g->count - 1 ? "Checkpoint!" : m->tick < 200 ? "Stay close: you share a rope!" : 0;
    if (m->endless) {
        int low = lowest(g, m), gap = low < 0 ? 0 : clampi((g->choc - g->guy[low].y) / ONE / METER, 0, 99), near = gap < 4;
        snprintf(t, sizeof t, "Height %d m", m->points);
        text_at(4, 7, t, WHITE);
        snprintf(t, sizeof t, "Chocolate %d m", gap);
        if (!g->lost) text_at(236 - text_width(t), 7, t, near && m->tick / 12 & 1 ? YELLOW : near ? RED : WHITE);
        snprintf(t, sizeof t, "Floor %d!", g->floors);
        if (since < 70) help = t;
        else if (m->tick >= 200 && m->tick < 440) help = "Hot chocolate is rising!";
    } else {
        int left = clampi(LIMIT - m->tick + 59, 0, LIMIT) / 60, stars = g->won ? (int)m->stars : stars_now(m);
        snprintf(t, sizeof t, "%d:%02d", left / 60, left % 60);
        text_at(4, 7, t, left <= 10 ? RED : WHITE);
        for (int i = 0; i < 3; i++) { if (i < stars) sprite(&art_ornaments, 21, 48 + i * 14, 7, 0); else sprite_flat(&art_ornaments, 21, 48 + i * 14, 7, 0, RGB(72, 64, 88)); }
        rect(100, 5, 124, 5, INK); rect(101, 6, 122, 3, RGB(96, 80, 104)); // from the ground to the star
        for (int k = 0; k < 2; k++) for (int p = 0; p < MAXP; p++) if (m->here[p] && (p == me) == k) {
            int x = 101 + clampi((g->ground - g->guy[p].y / ONE) * 120 / (g->ground - TOP), 0, 120);
            disc(x, 7, 4, 4, INK); disc(x, 7, 3, 3, seat_color[p]);
        }
        sprite(&art_ornaments, 21, 229, 7, 0);
    }
    // what can I do now?
    if (mine && !g->won) {
        const Guy *q = &g->guy[me];
        for (int p = 0; p < MAXP; p++) {
            int n = g->next[p];
            if (n < 0 || (p != me && n != me)) continue;
            const Guy *o = &g->guy[p == me ? n : p];
            if (!o->on && !o->hold && o->taut && o->air > 20 && o->y > q->y + 16 * ONE && (q->on || q->hold)) help = q->hold ? "Up: Pull your friend up" : "B: Hold on!";
            else if (q->on && o->on && o->y > q->y + 24 * ONE && distance(q, o) > g->length[p] - 6 * ONE) help = "B + Up: Pull your friend up"; // they stay behind
            if (!q->on && !q->hold && q->taut && q->air > 20 && (o->on || o->hold) && q->y > o->y + 8 * ONE) help = "Up: Climb the rope";
            if (o->dip && !o->on && !q->dip && q->y < o->y - 8 * ONE) help = "B + Up: Pull your friend out!";
        }
        if (q->dip && !q->on) help = "Get out! A: Hop. Up: Climb";
    }
    if (g->lost) help = "Glug, glug, glug!";
    if (help) { int w = text_width(help) + 12; shade(120 - w / 2, 168, w, 12, RGB(16, 8, 32), 29); text(120, 174, help, YELLOW); }
}

// ---- the game picker and the how-to
static void icon(int x, int y, int tick) { // a friend climbs up the rope to the one on the ledge
    int k = tick % 120, up = k < 72 ? k / 12 : k < 96 ? 6 : (119 - k) / 4, fy = y + 23 - up;
    rect(x, y, 48, 32, RGB(80, 48, 120));
    rect(x + 21, y + 24, 2, 2, 0xFFFF); rect(x + 20, y + 5, 1, 1, 0xFFFF); rect(x + 6, y + 4, 1, 1, 0xFFFF);
    rect(x + 26, y + 18, 22, 14, INK); rect(x + 27, y + 19, 21, 13, RGB(192, 112, 48)); // gingerbread with icing
    rect(x + 26, y + 17, 22, 4, 0xFFFF); for (int i = 0; i < 3; i++) rect(x + 28 + i * 7, y + 21, 4, 2 + i % 2, 0xFFFF);
    for (int i = 0; i < 2; i++) disc(x + 32 + i * 10, y + 27, 2, 2, i ? RGB(72, 176, 88) : RGB(232, 48, 56));
    for (int pass = 0; pass < 2; pass++) { // the rope: along the ledge and down
        for (int i = 0; i < 22; i++) rect(x + 12 + i - !pass, y + 12 - !pass, pass ? 1 : 3, pass ? 2 : 4, !pass ? INK : i / 3 % 2 ? RGB(248, 72, 64) : RGB(255, 240, 208));
        for (int i = 12; y + i < fy; i++) rect(x + 11 - !pass, y + i, pass ? 2 : 4, 1, !pass ? INK : i / 3 % 2 ? RGB(248, 72, 64) : RGB(255, 240, 208));
    }
    sprite(&art_mini[CHERRY], MINI_DOWN, x + 37, y + 9, 0);
    sprite(&art_mini[ADAM], MINI_CHEER, x + 12, fy, 0);
}
static int go(const Roped *g, const Match *m, int p) { // climb: up to the next floor, when no neighbour is lower
    const Guy *q = &g->guy[p];
    int t = m->tick, best = -1, score = 1 << 30, top = q->y - (q->on ? 34 * ONE : q->vy < 0 ? q->vy * q->vy / 2 / GRAVITY : 0), b = 0;
    if (!q->on && q->taut && q->air > 12) b = BTN_UP;
    for (int o = 0; o < MAXP; o++) if (q->on && (g->next[o] == p || g->next[p] == o) && g->guy[o].y > q->y + 8 * ONE) return g->guy[o].on ? 0 : BTN_B | BTN_UP;
    for (int i = 0; i < g->count; i++) {
        int y = plat_y(g, i, t), x = plat_x(g, i, t), w = g->plats[i].w * ONE, far = q->x < x ? x - q->x : q->x > x + w ? q->x - x - w : 0;
        if (!solid(g, i) || y < top || y > q->y + (q->on ? -6 * ONE : 40 * ONE)) continue;
        if ((y - q->y) / 2 + far < score) { score = (y - q->y) / 2 + far; best = i; }
    }
    if (best < 0) return b;
    int x = plat_x(g, best, t), w = g->plats[best].w * ONE, to = clampi(q->x, x + 8 * ONE + p * 3 * ONE, x + w - 8 * ONE - p * 3 * ONE);
    if (abs(to - q->x) > 2 * ONE) b |= to > q->x ? BTN_RIGHT : BTN_LEFT;
    return b | (q->on && abs(to - q->x) < 40 * ONE && (t + p * 7) % 24 < 4 ? BTN_A : 0);
}
// Seat 0 is the one to look at. Everyone goes to the second ledge. There seat 1 hangs from seat 0 (line 1), and the other way around (line 2).
static int demo(const void *state, const Match *m, int p, int line) {
    const Roped *g = state;
    const Guy *q = &g->guy[p];
    int t = m->tick % 180, down = line == 2 && t < 104 ? 0 : 1, k = t - (line == 2 && down ? 106 : 0), ledge = g->plats[2].y * ONE; // down: who drops
    if (line < 0) return go(g, m, p);
    if (q->y > ledge && (line == 0 || p > 1 || q->on)) return go(g, m, p);
    if (line == 0 && t < 14 && q->on) return t < 4 ? BTN_DOWN : BTN_DOWN | BTN_A; // the second time: everyone drops, and climbs up again
    if (line == 0 || p > 1) return 0;
    if (p != down) return BTN_B | (line == 2 && !p && !g->guy[1].on && g->guy[1].air > 40 ? BTN_UP : 0);
    if (q->on) return k < 0 || k >= 14 ? 0 : k < 4 ? BTN_DOWN : BTN_DOWN | BTN_A;
    return q->air > 46 && (line == 1 || !p) ? BTN_UP : 0;
}

// ---- a CPU player: climbs step by step, never more than one floor ahead, holds on when a friend jumps or hangs, and pulls up who can't follow
static uint32_t luck(const Match *m, int p, int k) { uint32_t h = (m->seed ^ (uint32_t)p * 2654435761u) + (uint32_t)k * 40503u; h = (h ^ h >> 15) * 2246822519u; h = (h ^ h >> 13) * 3266489917u; return h ^ h >> 16; }
static int fall_time(int v, int up) { int k = v * v - 2 * GRAVITY * up; return k < 0 ? -1 : (v + isqrt(k)) / GRAVITY; } // frames until the feet come down to that height
static int steer(const Match *m, int p, int d, int near) { return abs(d) > (m->held[p] & (BTN_LEFT | BTN_RIGHT) ? near : near + 2 * ONE) ? d > 0 ? BTN_RIGHT : BTN_LEFT : 0; } // no trembling
static int cpu(const void *state, const Match *m, int p) {
    const Roped *g = state;
    const Guy *q = &g->guy[p];
    int t = m->tick, slot = t + (int)(luck(m, p, 0) % 420), tap = m->held[p] & BTN_A ? 0 : BTN_A, s = 0, rank = 0, hook = -1, hooks = 0, lowest = 1, carry = 0, wait = 0;
    int stand = q->on && q->on < ON_HEAD ? q->on - 1 : -1, kind = stand < 0 ? FLOOR : g->plats[stand].kind, hurry = kind == COOKIE || kind == LIFT || kind == SIDEWAYS || q->hold == HOLD_HOOK;
    int alone = slot % 420 > 300 || (hurry && slot % 140 > 70); // now and then it helps someone who could do it alone
    if (g->won || g->lost) return 0;
    int near = m->endless && g->choc - q->y < 60 * ONE; // no time to think
    if (q->dip && !q->on) return BTN_UP | (luck(m, p, t / 8) % 3 ? 0 : tap) | steer(m, p, 120 * ONE - q->x, 40 * ONE);
    for (int o = 0; o < MAXP; o++) if (q->on && !q->dip && (g->next[o] == p || g->next[p] == o) && g->guy[o].dip && !g->guy[o].on && g->guy[o].y > q->y + 4 * ONE) return BTN_B | BTN_UP;
    for (int o = 0; o < p; o++) rank += m->here[o];
    for (int i = 0; i < g->count; i++) if (g->plats[i].kind == FLOOR && g->plats[i].y * ONE >= q->y - ONE) s = i; // this section
    for (int o = 0; o < MAXP; o++) if (m->here[o] && g->guy[o].y > q->y + 8 * ONE) lowest = 0;
    // a hook to cross? side: the way to go
    for (int i = s + 1; i < g->count && g->plats[i].kind != FLOOR; i++) if (g->plats[i].kind == HOOK) { if (!hooks++) hook = i; }
    int up = g->plats[s].y * ONE - q->y, side = !hooks ? 0 : g->plats[hooks == 1 ? s + 4 : s + 2].x > 120 ? 1 : -1, base = (hooks == 1 ? 60 : 29) * ONE;
    if (hooks == 2 && (q->x - (g->plats[hook].x + 1) * ONE) * side > (q->hold == HOLD_HOOK || (!q->on && q->no_hold) ? -14 : 2) * ONE) hook++; // holding on to the second one, or just jumped from the first
    int hx = hooks ? (g->plats[hook].x + 1) * ONE : 0, hy = hooks ? (g->plats[hook].y + 12) * ONE : 0, way = side > 0 ? BTN_RIGHT : BTN_LEFT;
    int cross = hooks && up >= base - (q->on ? 1 : 6) * ONE && up < base + 50 * ONE && (hx - q->x) * side > (q->on ? -6 : -14) * ONE;

    for (int o = 0; hooks && o < MAXP; o++) if ((g->next[o] == p || g->next[p] == o) && g->guy[o].y < q->y - (g->guy[o].on ? 30 : 40) * ONE) { // a friend is far above: no hook, up the rope
        if (q->hold == HOLD_HOOK) return BTN_UP;
        cross = 0;
    }
    if (q->hold == HOLD_HOOK) { // hanging: wait for who is behind, pull them close, and jump on together
        for (int o = 0; o < MAXP; o++) {
            if (g->next[o] != p && g->next[p] != o) continue;
            const Guy *f = &g->guy[o];
            int length = g->length[o < p ? o : p];
            if (f->hold == HOLD_HOOK || f->on >= ON_HEAD || (f->x - q->x) * side > 14 * ONE) continue;
            if (!f->on && length < 17 * ONE) continue;
            return BTN_B | (!f->on ? f->air > 18 || f->taut ? BTN_UP : 0 : alone ? BTN_UP : 0);
        }
        return BTN_B | way | (luck(m, p, t / 12) % 3 ? 0 : tap);
    }
    if (q->on && q->puff > 4 + (int)(luck(m, p, 1) % 6)) return BTN_B & m->held[p]; // just landed: looks around first
    if (q->on && q->on < ON_HEAD) for (int o = 0; o < MAXP; o++) { // a friend below: hold on
        if (g->next[o] != p && g->next[p] != o) continue;
        const Guy *f = &g->guy[o];
        int low = f->y - q->y, length = g->length[o < p ? o : p];
        for (int r = 0; r < p; r++) // two hold the same friend between them, too far apart to pull them up: the second one goes to the first
            if (!f->on && low > 0 && (g->next[r] == o || g->next[o] == r) && g->guy[r].hold && abs(g->guy[r].x - q->x) > 18 * ONE && abs(g->guy[r].y - q->y) < 20 * ONE) return g->guy[r].x > q->x ? BTN_RIGHT : BTN_LEFT;
        if (kind == COOKIE && q->hold && m->held[p] & BTN_UP && !f->on && length < 17 * ONE) { carry = 1; continue; } // no time: jump on with them
        if (f->on && low < 8 * ONE && length < 40 * ONE && kind != COOKIE) wait = 1; // the rope is still short
        if (low > 3 * ONE && !f->on && m->held[p] & BTN_UP && q->hold) return BTN_B | BTN_UP; // goes on until they're up
        if (!f->on && f->hold < HOLD_HOOK && f->vy > 0 && low > -8 * ONE && (low > 4 * ONE || f->air > 34)) return BTN_B | (low > 3 * ONE && f->air > 24 && (f->taut || low > 16 * ONE) ? BTN_UP : 0);
        if (low > 8 * ONE) return alone ? BTN_B | BTN_UP : !f->on || distance(f, q) > 38 * ONE ? BTN_B : 0;
    }
    if (!q->on) { // in the air
        int b = q->taut && q->air > 14 ? BTN_UP : 0, best = -1, high = 1 << 30, to = 0;
        for (int i = 0; i < g->count; i++) {
            if (abs(g->plats[i].y * ONE - q->y) > 90 * ONE || !solid(g, i)) continue;
            int f = fall_time(-q->vy, q->y - plat_y(g, i, t));
            if (f < 0) continue;
            int x = plat_x(g, i, t + f), w = g->plats[i].w * ONE, in = w > 30 * ONE ? 7 * ONE : 4 * ONE, a = clampi(q->x, x + in, x + w - in), y = plat_y(g, i, t + f);
            if (abs(a - q->x) - in > f * WALK || y >= high) continue;
            best = i; high = y; to = a;
        }
        if (cross && (best < 0 || (q->vy > 0 && abs(q->x - hx) < 12 * ONE) || (to - hx) * side < 0) && (hx - q->x) * side < 45 * ONE && q->y - hy < 20 * ONE) return b | (abs(q->x - hx) < 12 * ONE && abs(q->y - hy) < 15 * ONE ? BTN_B : 0) | steer(m, p, hx - q->x - q->vx * 6, 2 * ONE);
        if (best >= 0) return b | steer(m, p, to - q->x - q->vx * 4, 2 * ONE);
        return b;
    }
    if (q->on < ON_HEAD && (wait || (!hurry && !near && (int)(luck(m, p, t / 45 + 9) % 12) < 3 + m->players * 3 / 2 + (int)(luck(m, p, 2) % 2)))) return 0; // thinks for a moment
    int left = LEFT_WALL * ONE, right = RIGHT_WALL * ONE, x = q->x + (kind == ICE ? q->vx * abs(q->vx) / 16 : 0);
    if (stand >= 0) { // where it can walk without falling. Two cookies next to each other are one floor
        left = plat_x(g, stand, t); right = left + g->plats[stand].w * ONE;
        for (int i = stand - 1; i <= stand + 1; i += 2) if (i >= 0 && i < g->count && kind == COOKIE && g->plats[i].y == g->plats[stand].y && solid(g, i)) { if (g->plats[i].x * ONE < left) left = g->plats[i].x * ONE; else right = (g->plats[i].x + g->plats[i].w) * ONE; }
    }
    if (cross && q->on >= ON_HEAD) return way | tap; // on the head of someone on the hook
    if (cross && up < base + 20 * ONE) { // to the edge, and jump to the hook
        int edge = side > 0 ? right - 3 * ONE : left + 3 * ONE;
        return (edge - q->x) * side > 5 * ONE ? way : way | tap;
    }
    // the buttons: someone stays on it while the others climb the step
    for (int i = s + 1; i < g->count && g->plats[i].kind != FLOOR; i++) if (g->plats[i].kind == STEP && up == 30 * ONE) {
        int bx = (g->plats[i + 3].x + 9) * ONE, mine = abs(q->x - bx), other = 0, on = mine < 12 * ONE;
        for (int o = 0; o < MAXP; o++) if (o != p && m->here[o] && g->guy[o].y == q->y) {
            int d = abs(g->guy[o].x - bx);
            if (d < mine || (d == mine && o < p)) on = 0;
            other |= d >= mine;
        }
        if (on && (other || !lowest) && slot % 420 < 240) return steer(m, p, bx - q->x, 4 * ONE);
        if (g->bridge < 70 && (!g->bridge || on)) { // nobody is on it
            int first = 1;
            for (int o = 0; o < MAXP; o++) if (o != p && m->here[o] && g->guy[o].y == q->y && abs(g->guy[o].x - bx) < mine) first = 0;
            if (first || alone) return steer(m, p, bx - q->x, 4 * ONE);
            return 0;
        }
    }
    // the next floor up
    int best = -1, score = 1 << 30, can = 0, to = 0;
    for (int i = 0; i < g->count; i++) {
        if (abs(g->plats[i].y * ONE - q->y) > 90 * ONE || !solid(g, i)) continue;
        int soon = plat_y(g, i, t + 34), high = q->y - soon, f = high > 6 * ONE && high < 34 * ONE ? fall_time(JUMP, high) : -1;
        if (f < 0 || i == stand || (g->plats[i].kind == COOKIE && g->cookie[i] > 40)) continue;
        int px = plat_x(g, i, t + f), w = g->plats[i].w * ONE, in = clampi(w / 2 - 2 * ONE, 0, (7 + rank * 8) * ONE), a = clampi(q->x, px + in, px + w - in), far;
        if (hooks && up < base - ONE && (hx - a) * side < 49 * ONE && (hx - a) * side > 0) a = hx - side * 49 * ONE; // first onto the ledge, then to the hook
        far = abs(a - q->x);
        int cost = far - high / 2 + (g->plats[i].kind == COOKIE ? abs((g->plats[i].x + 16) * ONE - 120 * ONE) * 2 : 0); // the cookie in the middle is closer to the next step
        if (cost >= score) continue;
        score = cost; best = i; to = a; can = far - in + 3 * ONE < (f - 7) * WALK;
    }
    if (carry) return best >= 0 && can ? BTN_B | BTN_UP | (to > q->x ? BTN_RIGHT : BTN_LEFT) | tap : BTN_B | BTN_UP;
    if (best < 0 && stand < 0) return q->x < g->guy[q->on - ON_HEAD].x ? BTN_LEFT : BTN_RIGHT; // off their head
    if (best < 0) return kind == ICE ? steer(m, p, (left + right) / 2 - x, 8 * ONE) : 0;
    int b = steer(m, p, clampi(to, left + 2 * ONE, right - 2 * ONE) - x, 2 * ONE);
    if (can && (hurry || kind == ICE || luck(m, p, t / 10) % 3 == 0)) b = steer(m, p, to - q->x, 2 * ONE) | tap;
    return b;
}

static const Endless forever = { "Climb! Hot chocolate is rising", { 0 }, "m", 2, 0 };
const GameDef game_roped = { "Roped Together", "Tied together, climb to the star", { "A: Jump. With Down: Drop", "B: Hold on, so friends can climb", "Up: Climb. With B: Pull a friend" },
                             4, 1, SONG_CLIMB_GIFT, GAME(Roped), start, step, draw, .icon = icon, .demo = demo, .cpu = cpu, .endless = &forever };
