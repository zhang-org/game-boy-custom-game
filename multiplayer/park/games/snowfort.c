// Snow Fort: a snowball fight, last one standing. 3 hearts each, 5 with two people.
// Hold A to charge a snowball, let go to throw it the way you face (a tap is a quick short throw). B rolls: nothing hits
// you while you roll. Snow walls stop snowballs and crumble after 3 hits. After 20 seconds a blizzard closes in: outside
// the circle you lose a heart every 2 seconds. Now and then a heart appears in the middle.
// Who is out floats on as a cloud and drops snow lumps: they bonk people and walls, but never take a heart.
#include "../park.h"

enum { WALLS = 64, BALLS = 60, FXS = 24, FEED = 3, NOBODY = -1 };
enum { WALK = 320, SLOW = 154, TAP = 12, FULL = 42, WINDUP = 4, COOL = 26, BUFFER = 9,   // speeds in 1/256 pixel a frame, times in frames
       TAP_SPEED = 691, LONG_SPEED = 800, TAP_RANGE = 76, LONG_RANGE = 172,
       ROLL = 14, ROLL_COOL = 45, SAFE = 90, STUN = 14,
       CLOSING = 1200, SMALL = 2700, LAST = 3300, CLOSED = 3660, END = 5000, SMALL_RY = 34, CHILL = 120,
       FALL = 45, SKY = 40, GRACE = 8 }; // GRACE: two people out within this many frames share the place
enum { FX_SPLAT, FX_PUFF, FX_WALL, FX_HIT, FX_HEART, FX_LUMP };

typedef struct {
    int32_t x, y;           // the feet
    int32_t cx, cy;         // the cloud, when out
    int16_t dir, turn;      // 0 to 7: right, down right, down, ...
    int16_t hearts, charge, cool, roll, roll_cool, safe, stun, push_x, push_y, want_a, want_b, walking, chill;
    int16_t out_at, by;     // by: the seat that got them, or NOBODY (the blizzard)
    int16_t lump, lump_x, lump_y, lump_cool, lump_safe, idle;
} Man;
typedef struct { int32_t x, y; int16_t vx, vy, left, by; } Ball; // left: frames until it lands, 0 is no ball
typedef struct { int16_t x, y, kind, by, at, pad; } Fx;
typedef struct { int16_t x, y, hp, hit; } Wall;
typedef struct { int16_t who, by, at; } Line;
typedef struct {
    Man man[MAXP];
    Ball ball[BALLS];
    Wall wall[WALLS];
    Fx fx[FXS];
    Line feed[FEED];
    int16_t walls, next_fx, next_line, w, h; // w, h: the field, where feet can go
    int16_t heart_x, heart_y, heart_on, heart_in, end, last_out;
} Fort;

// ---- the arenas. A piece is a row (or column) of wall blocks, mirrored to all four corners: place in % of the way
// from the middle to the edge, then pixels, down or across, how many blocks, only in big fields
typedef struct { int8_t px, py, x, y, down, n, big; } Piece;
static const Piece arenas[4][8] = {
    { { 46,44,0,0,0,2,0 }, { 46,44,8,-10,1,1,0 }, { 0,62,0,0,0,2,0 }, { 80,0,0,0,1,2,0 }, { 78,76,0,0,0,2,1 }, { 24,20,0,0,0,1,1 }, { 18,78,0,0,1,2,1 }, { 60,12,0,0,0,1,1 } }, // forts
    { { 26,50,0,0,0,2,0 }, { 52,20,0,0,1,2,0 }, { 78,62,0,0,1,2,0 }, { 0,84,0,0,1,1,0 }, { 54,78,0,0,0,2,1 }, { 84,18,0,0,0,1,1 }, { 24,20,0,0,0,1,1 }, { 0,0,0,0,0,0,0 } },   // yard
    { { 34,36,0,0,1,2,0 }, { 64,70,0,0,1,2,0 }, { 66,0,0,0,1,3,0 }, { 0,50,0,0,0,1,0 }, { 34,80,0,0,0,2,1 }, { 86,36,0,0,0,1,1 }, { 50,16,0,0,0,2,1 }, { 12,78,0,0,0,1,1 } },    // lanes
    { { 42,42,0,0,0,1,0 }, { 42,42,16,-10,0,1,0 }, { 42,42,-16,10,0,1,0 }, { 84,66,0,0,0,1,0 }, { 76,74,0,0,1,2,1 }, { 22,16,0,0,0,1,1 }, { 14,80,0,0,0,2,1 }, { 88,16,0,0,1,2,1 } }, // diamond
};
static const uint8_t roll_steps[ROLL] = { 4, 4, 4, 4, 4, 3, 3, 3, 3, 3, 3, 2, 2, 2 };

static int zone(const Fort *g, int t) { // half the height of the calm circle
    int all = g->h * 3 / 4;
    return t < CLOSING ? all : t < SMALL ? all - (all - SMALL_RY) * (t - CLOSING) / (SMALL - CLOSING) : t < LAST ? SMALL_RY : t < CLOSED ? SMALL_RY * (CLOSED - t) / (CLOSED - LAST) : 0;
}
static int outside(const Fort *g, int t, int x, int y) {
    int64_t dx = (x - g->w / 2) * g->h, dy = (y - g->h / 2) * g->w, r = zone(g, t) * g->w;
    return dx * dx + dy * dy >= r * r;
}
static int full(const Match *m) { return m->players == 2 ? 5 : 3; } // hearts: with two people a fight was over too soon
static int alive(const Fort *g, const Match *m, int p) { return m->here[p] && g->man[p].hearts > 0; }
static int count_alive(const Fort *g, const Match *m) { int n = 0; for (int p = 0; p < MAXP; p++) n += alive(g, m, p); return n; }
static void effect(Fort *g, const Match *m, int kind, int x, int y, int by) {
    g->fx[g->next_fx] = (Fx){ x, y, kind, by, m->tick + 1, 0 };
    g->next_fx = (g->next_fx + 1) % FXS;
}

static void add_wall(Fort *g, int x, int y) {
    for (int i = 0; i < g->walls; i++) if (abs(g->wall[i].x - x) < 16 && abs(g->wall[i].y - y) < 10) return; // the mirrored one is already there
    if (g->walls < WALLS) g->wall[g->walls++] = (Wall){ x, y, 3, 0 };
}
static void start(void *state, Match *m) {
    Fort *g = state;
    int n = m->players, big = n > 4, seats[MAXP], k = 0;
    g->w = n <= 4 ? 224 : n <= 6 ? 288 : n <= 8 ? 330 : 368;
    g->h = n <= 4 ? 136 : n <= 6 ? 204 : n <= 8 ? 236 : 264;
    const Piece *a = arenas[rnd(m, 4)];
    for (int i = 0; i < 8; i++) for (int j = 0; j < a[i].n && (big || !a[i].big); j++) {
        int x = a[i].px * g->w / 200 + a[i].x + (a[i].down ? 0 : j * 16 - (a[i].n - 1) * 8), y = a[i].py * g->h / 200 + a[i].y + (a[i].down ? j * 10 - (a[i].n - 1) * 5 : 0);
        for (int c = 0; c < 4; c++) add_wall(g, g->w / 2 + (c & 1 ? -x : x), g->h / 2 + (c & 2 ? -y : y));
    }
    // everyone in a circle, in a random order
    for (int p = 0; p < MAXP; p++) if (m->here[p]) seats[k++] = p;
    for (int i = k - 1; i > 0; i--) { int j = rnd(m, i + 1), s = seats[i]; seats[i] = seats[j]; seats[j] = s; }
    int turn = n == 2 ? 0 : n == 4 ? 32 : rnd(m, 256);
    for (int i = 0; i < k; i++) {
        Man *q = &g->man[seats[i]];
        int angle = turn + i * 256 / k, x = g->w / 2 + icos(angle) * g->w * 2 / 5 / 256, y = g->h / 2 + isin(angle) * g->h * 2 / 5 / 256;
        q->x = x * ONE; q->y = y * ONE;
        q->dir = ((angle + 128 + 16) & 255) / 32;
        q->hearts = full(m);
        q->by = NOBODY;
        m->score[seats[i]] = 100000;
        for (int w = 0; w < g->walls; w++) if (abs(g->wall[w].x - x) < 20 && abs(g->wall[w].y - y) < 20) g->wall[w].hp = 0;
    }
    g->heart_in = big ? 900 : 600; // a small fight is over sooner
    g->last_out = -100;
}

// ---- walking
static int solid(const Fort *g, int x, int y) {
    if (x < 5 || y < 5 || x > g->w - 5 || y > g->h - 1) return 1;
    for (int i = 0; i < g->walls; i++) if (g->wall[i].hp && abs(g->wall[i].x - x) < 13 && abs(g->wall[i].y - y) < 8) return 1;
    return 0;
}
static int move(const Fort *g, Man *q, int dx, int dy) { // slides along walls. Returns 1 if something was in the way
    int hit = 0;
    if (dx) { if (solid(g, (q->x + dx) / ONE, q->y / ONE)) hit = 1; else q->x += dx; }
    if (dy) { if (solid(g, q->x / ONE, (q->y + dy) / ONE)) hit = 1; else q->y += dy; }
    return hit;
}
static void walk(const Fort *g, Man *q, int d, int speed) {
    int dx = icos(d * 32) * speed / 256, dy = isin(d * 32) * speed / 256, x = q->x / ONE, y = q->y / ONE;
    if (!move(g, q, dx, dy) || d & 1) return;
    for (int s = 2; s <= 6; s += 2) for (int k = -s; k <= s; k += 2 * s) { // nearly past a corner: slip round it
        if (d & 2 ? solid(g, x + k, y) || solid(g, x + k, y + dy / 128) : solid(g, x, y + k) || solid(g, x + dx / 128, y + k)) continue;
        move(g, q, d & 2 ? (k > 0 ? speed : -speed) / 2 : 0, d & 2 ? 0 : (k > 0 ? speed : -speed) / 2);
        return;
    }
}

// ---- snowballs
static int power_of(const Man *q) { return q->charge <= TAP ? 0 : clampi(q->charge - TAP, 0, FULL - TAP); }
static int range_of(const Man *q) { return TAP_RANGE + (LONG_RANGE - TAP_RANGE) * power_of(q) / (FULL - TAP); }
static int aim_of(const Fort *g, const Match *m, int p) { // the angle a snowball flies at when it's thrown now
    const Man *q = &g->man[p];
    int range = range_of(q), angle = q->dir * 32, best = 1000, aim = angle;
    for (int o = 0; o < MAXP; o++) { // a little help: someone nearly in line is aimed at
        if (o == p || !alive(g, m, o)) continue;
        int dx = (g->man[o].x - q->x) / ONE, dy = (g->man[o].y - q->y) / ONE, d = isqrt(dx * dx + dy * dy), a = iatan(dy, dx), off = abs((int8_t)(a - angle));
        if (d < range + 8 && off <= (d < 28 ? 22 : 11) && off * 4 + d / 8 < best) { best = off * 4 + d / 8; aim = a; }
    }
    return aim;
}
static void throw_ball(Fort *g, Match *m, int p) {
    Man *q = &g->man[p];
    int power = power_of(q), speed = TAP_SPEED + (LONG_SPEED - TAP_SPEED) * power / (FULL - TAP), range = range_of(q), aim = aim_of(g, m, p);
    for (int i = 0; i < BALLS; i++) if (!g->ball[i].left) {
        g->ball[i] = (Ball){ q->x + icos(aim) * 6, q->y + isin(aim) * 6, icos(aim) * speed / 256, isin(aim) * speed / 256, range * ONE / speed, p };
        break;
    }
    q->charge = 0;
    q->cool = COOL;
    sfx(m, power == FULL - TAP ? SFX_CAST : SFX_WHOOSH, p);
}
static void hurt(Fort *g, Match *m, int p, int by) {
    Man *q = &g->man[p];
    q->hearts--;
    q->charge = 0;
    sfx(m, q->hearts > 0 ? SFX_HURT : SFX_AWW, p);
    if (q->hearts > 0) return;
    if (m->tick - g->last_out > GRACE) g->last_out = m->tick;
    q->hearts = q->roll = 0;
    q->out_at = m->tick;
    q->by = by;
    q->cx = q->x; q->cy = q->y;
    q->lump_cool = 90;
    q->idle = 100;
    m->score[p] = g->last_out + 1;
    g->feed[g->next_line] = (Line){ p, by, m->tick + 1 };
    g->next_line = (g->next_line + 1) % FEED;
    sfx(m, SFX_SMASH, EVERYONE);
}
static void hit_wall(Fort *g, Match *m, Wall *w, int by) {
    w->hit = m->tick + 1;
    if (--w->hp) { sfx(m, SFX_BUMP, by); return; }
    effect(g, m, FX_WALL, w->x, w->y, by);
    sfx(m, SFX_CRUMBLE, EVERYONE);
}
static void step_balls(Fort *g, Match *m) {
    for (int i = 0; i < BALLS; i++) {
        Ball *b = &g->ball[i];
        if (!b->left) continue;
        b->x += b->vx; b->y += b->vy; b->left--;
        int x = b->x / ONE, y = b->y / ONE, hit = 0;
        for (int w = 0; w < g->walls && !hit; w++) if (g->wall[w].hp && abs(g->wall[w].x - x) < 11 && abs(g->wall[w].y - y) < 8) { hit = 1; hit_wall(g, m, &g->wall[w], b->by); }
        for (int p = 0; p < MAXP && !hit; p++) {
            Man *q = &g->man[p];
            if (p == b->by || !m->here[p] || !q->hearts || q->roll || q->safe || abs(q->x / ONE - x) > 8 || abs(q->y / ONE - y) > 7) continue;
            hit = 1;
            q->safe = SAFE; q->stun = STUN;
            q->push_x = b->vx / 2; q->push_y = b->vy / 2;
            effect(g, m, FX_HIT, x, y, b->by);
            sfx(m, SFX_POINT, b->by);
            hurt(g, m, p, b->by);
        }
        if (hit || !b->left || x < -4 || y < -8 || x > g->w + 4 || y > g->h + 4) { effect(g, m, FX_SPLAT, x, y - (hit ? 8 : 0), b->by); b->left = 0; }
    }
}

// ---- someone who is out: a cloud that drops lumps of snow
static int followed(const Fort *g, const Match *m, int p) { // who got them, or else the one with the most hearts
    int best = NOBODY, by = p < 0 ? NOBODY : g->man[p].by;
    if (by >= 0 && alive(g, m, by)) return by;
    for (int o = 0; o < MAXP; o++) if (alive(g, m, o) && (best < 0 || g->man[o].hearts > g->man[best].hearts)) best = o;
    return best;
}
static void step_cloud(Fort *g, Match *m, int p, int d, int clouds) {
    Man *q = &g->man[p];
    if (m->tick - q->out_at < 60) return;
    if (q->lump && --q->lump == 0 && !g->end) {
        effect(g, m, FX_LUMP, q->lump_x, q->lump_y, p);
        sfx(m, SFX_LAND, p);
        for (int w = 0; w < g->walls; w++) if (g->wall[w].hp && abs(g->wall[w].x - q->lump_x) < 12 && abs(g->wall[w].y - q->lump_y) < 9) hit_wall(g, m, &g->wall[w], p);
        for (int o = 0; o < MAXP; o++) {
            Man *v = &g->man[o];
            int dx = v->x / ONE - q->lump_x, dy = v->y / ONE - q->lump_y;
            if (!alive(g, m, o) || v->roll || v->safe || v->lump_safe || abs(dx) > 13 || abs(dy) > 10) continue;
            v->stun = STUN; v->charge = 0; v->lump_safe = 180;
            v->push_x = dx * 24; v->push_y = dy * 24;
            sfx(m, SFX_BOUNCE, o); sfx(m, SFX_POINT, p);
        }
    }
    if (d >= 0) { q->idle = 0; q->cx += icos(d * 32) * 2; q->cy += isin(d * 32) * 2; }
    else if (q->idle < 100) q->idle++;
    else { // left alone, it drifts after someone
        int o = followed(g, m, p);
        if (o >= 0) {
            q->cx += clampi(g->man[o].x + icos(p * 26) * 28 - q->cx, -8 * ONE, 8 * ONE) / 8;
            q->cy += clampi(g->man[o].y + isin(p * 26) * 20 - q->cy, -8 * ONE, 8 * ONE) / 8;
        }
    }
    q->cx = clampi(q->cx, 4 * ONE, (g->w - 4) * ONE); q->cy = clampi(q->cy, 5 * ONE, (g->h - 1) * ONE);
    if (q->lump_cool) q->lump_cool--;
    else if (m->pressed[p] & BTN_A) {
        q->lump = FALL; q->lump_x = q->cx / ONE; q->lump_y = q->cy / ONE;
        q->lump_cool = 170 + 15 * clouds; // many clouds: each a bit slower
        sfx(m, SFX_CAST, p);
    }
}

static void step_man(Fort *g, Match *m, int p, int d) {
    Man *q = &g->man[p];
    int held = m->held[p];
    if (q->cool) q->cool--;
    if (q->roll_cool) q->roll_cool--;
    if (q->safe) q->safe--;
    if (q->lump_safe) q->lump_safe--;
    q->want_a = m->pressed[p] & BTN_A ? BUFFER : q->want_a ? q->want_a - 1 : 0; // pressed a bit too early still counts
    q->want_b = m->pressed[p] & BTN_B ? BUFFER : q->want_b ? q->want_b - 1 : 0;
    q->walking = 0;
    if (q->stun) { if (--q->stun > STUN - 6) move(g, q, q->push_x, q->push_y); return; }
    if (q->roll) {
        int px = roll_steps[ROLL - q->roll--];
        for (int i = 0; i < 2; i++) move(g, q, icos(q->dir * 32) * px / 2, isin(q->dir * 32) * px / 2);
        if (q->roll % 5 == 0) effect(g, m, FX_PUFF, q->x / ONE, q->y / ONE, p);
        return;
    }
    // letting go of a diagonal one button at a time keeps the diagonal
    if (d >= 0 && d != q->dir) { if (d & 1 || !(q->dir & 1) || ++q->turn > 5) { q->dir = d; q->turn = 0; } }
    else q->turn = 0;
    if (q->want_b && !q->roll_cool) {
        if (d >= 0) q->dir = d;
        q->roll = ROLL; q->roll_cool = ROLL + ROLL_COOL; q->charge = q->want_b = 0;
        sfx(m, SFX_SNOW_ROLL, p);
        return;
    }
    if (m->pressed[p] & BTN_B && q->roll_cool > BUFFER) sfx(m, SFX_EMPTY, p); // too soon to roll again
    if (q->charge) {
        if (g->end > GRACE) q->charge = 0;
        else if (!(held & BTN_A) && q->charge >= WINDUP) throw_ball(g, m, p);
        else if (q->charge < FULL && ++q->charge == FULL) sfx(m, SFX_PP_CHARGED, p);
    } else if (!q->cool && g->end <= GRACE && (held & BTN_A || q->want_a)) { q->charge = 1; q->want_a = 0; }
    if (d >= 0) { q->walking = 1; walk(g, q, d, q->charge > TAP ? SLOW : WALK); }
}

static void step(void *state, Match *m) {
    static const int8_t ways[16] = { -1, 4, 0, -1, 6, 5, 7, 6, 2, 3, 1, 2, -1, 4, 0, -1 }; // from the four arrow buttons
    Fort *g = state;
    int t = m->tick, left = count_alive(g, m), clouds = m->players - left, push[MAXP][2] = { 0 };
    for (int p = 0; p < MAXP; p++) { // someone who left counts as out right now (no longer tied with the winner)
        Man *q = &g->man[p];
        if (m->here[p] || !q->hearts || m->over) continue;
        if (t - g->last_out > GRACE) g->last_out = t;
        q->hearts = q->roll = q->charge = 0;
        q->out_at = t;
        m->score[p] = g->last_out + 1;
    }
    for (int p = 0; p < MAXP; p++) {
        if (alive(g, m, p)) step_man(g, m, p, ways[m->held[p] & 15]);
        else if (m->here[p]) step_cloud(g, m, p, ways[m->held[p] & 15], clouds);
    }
    // people don't stand inside each other
    for (int p = 0; p < MAXP; p++) for (int o = 0; o < MAXP; o++) {
        if (o == p || !alive(g, m, p) || !alive(g, m, o) || g->man[p].roll || g->man[o].roll) continue;
        int dx = g->man[p].x - g->man[o].x, dy = g->man[p].y - g->man[o].y;
        if (abs(dx) < 11 * ONE && abs(dy) < 8 * ONE) { push[p][0] += dx > 0 ? 160 : dx < 0 ? -160 : 0; push[p][1] += dy > 0 ? 100 : dy < 0 ? -100 : 0; }
    }
    for (int p = 0; p < MAXP; p++) if (push[p][0] || push[p][1]) move(g, &g->man[p], clampi(push[p][0], -512, 512), clampi(push[p][1], -512, 512));

    if (g->end <= GRACE) {
        step_balls(g, m);
        // the blizzard
        if (t == CLOSING) sfx(m, SFX_RUMBLE, EVERYONE);
        if (t < CLOSING && t >= CLOSING - 180 && t % 60 == 0) sfx(m, SFX_COUNTDOWN, EVERYONE);
        for (int p = 0; p < MAXP; p++) {
            Man *q = &g->man[p];
            if (!alive(g, m, p)) continue;
            if (!outside(g, t, q->x / ONE, q->y / ONE)) { if (q->chill) q->chill--; }
            else if (++q->chill >= CHILL) { q->chill = 0; if (q->safe < 40) q->safe = 40; hurt(g, m, p, NOBODY); }
        }
        // the heart in the middle. Two people there at the same moment both get one
        if (g->heart_on) {
            int got = 0;
            for (int p = 0; p < MAXP; p++) {
                Man *q = &g->man[p];
                if (!alive(g, m, p) || q->hearts >= full(m) || abs(q->x / ONE - g->heart_x) > 11 || abs(q->y / ONE - g->heart_y) > 9) continue;
                q->hearts++; got = 1;
                effect(g, m, FX_HEART, g->heart_x, g->heart_y, p);
                sfx(m, SFX_CATCH, p);
            }
            if (got) { g->heart_on = 0; g->heart_in = 960 - 50 * left; }
        } else if (t < SMALL && --g->heart_in <= 0) {
            g->heart_x = g->w / 2; g->heart_y = g->h / 2;
            for (int i = 0; i < 6; i++) { // somewhere near the middle that isn't a wall
                int x = g->w / 2 + rnd(m, 41) - 20, y = g->h / 2 + rnd(m, 31) - 15;
                if (!solid(g, x, y)) { g->heart_x = x; g->heart_y = y; break; }
            }
            g->heart_on = 1;
            sfx(m, SFX_GLINT, EVERYONE);
        }
    }
    left = count_alive(g, m);
    if (left <= 1 && ++g->end == GRACE + 2) { // the last balls fall down, the winner cheers
        for (int i = 0; i < BALLS; i++) if (g->ball[i].left) { effect(g, m, FX_SPLAT, g->ball[i].x / ONE, g->ball[i].y / ONE, g->ball[i].by); g->ball[i].left = 0; }
        for (int p = 0; p < MAXP; p++) if (alive(g, m, p)) sfx(m, SFX_RECORD, p);
    }
    if (g->end > 100 || t >= END) m->over = 1;
}

// ---- the picture
static unsigned hash(int x, int y) { unsigned h = x * 374761393u + y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static void pointer(int x, int y, int angle, int color) { // a small arrow
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 8; i += 1) { int r = (7 - i) / 2 + !pass; disc(x + icos(angle) * i / 256, y + isin(angle) * i / 256, r, r, pass ? color : RGB(32, 24, 40)); }
}
// people just outside the picture: a face at the edge, pointing at them. The nearest 4, and never on top of each other
static void draw_ball(const Ball *b, int ox, int oy) { sprite(&art_snowball, 0, ox + b->x / ONE, oy + b->y / ONE - (b->left < 10 ? b->left : 10), 0); }
static void draw_badges(const Fort *g, const Match *m, int see, int ox, int oy) {
    int bx[4], by[4], n = 0, tried = 1 << see;
    while (n < 4) {
        int best = NOBODY, near = 220 * 220, clear = 1;
        for (int p = 0; p < MAXP; p++) {
            int px = ox + g->man[p].x / ONE, py = oy + g->man[p].y / ONE - 5, d = (px - 120) * (px - 120) + (py - 97) * (py - 97);
            if (tried >> p & 1 || !alive(g, m, p) || (px > -4 && px < GW + 4 && py > 12 && py < GH + 4) || d > near) continue;
            best = p; near = d;
        }
        if (best < 0) return;
        tried |= 1 << best;
        int px = ox + g->man[best].x / ONE, py = oy + g->man[best].y / ONE - 5, x = clampi(px, 15, GW - 16), y = clampi(py, 37, GH - 16), a = iatan(py - y, px - x);
        for (int i = 0; i < n; i++) if (abs(bx[i] - x) < 19 && abs(by[i] - y) < 19) clear = 0;
        for (int p = 0; p < MAXP; p++) { // and never over someone you can see
            int qx = ox + g->man[p].x / ONE, qy = oy + g->man[p].y / ONE - 5;
            if (alive(g, m, p) && qx > -4 && qx < GW + 4 && qy > 12 && qy < GH + 4 && abs(qx - x) < 17 && abs(qy - y) < 17) clear = 0;
        }
        if (!clear) continue;
        bx[n] = x; by[n++] = y;
        pointer(x + icos(a) * 6 / 256, y + isin(a) * 6 / 256, a, color_of(m, best));
        disc(x, y, 9, 9, RGB(32, 24, 40)); disc(x, y, 8, 8, color_of(m, best));
        Sheet head = art_mini[m->who[best]]; // the top of the person looking at you
        head.h = 11;
        sprite(&head, 0, x, y, 0);
        for (int i = 0; i < BALLS; i++) // never hides a snowball that's coming
            if (g->ball[i].left && abs(ox + g->ball[i].x / ONE - x) < 18 && abs(oy + g->ball[i].y / ONE - 5 - y) < 22) draw_ball(&g->ball[i], ox, oy);
    }
}
static void draw_field(const Fort *g, int ox, int oy, int tick) { // ox, oy: where the field's top left is on the screen
    const int snow = RGB(216, 224, 240), bank = RGB(200, 212, 240), line1 = RGB(152, 176, 224), white = RGB(248, 248, 248), pale = RGB(184, 204, 240);
    static const uint16_t bulbs[4] = { RGB(232, 48, 48), RGB(248, 208, 48), RGB(48, 168, 72), RGB(64, 120, 240) };
    fill(bank);
    rect(ox - 3, oy - 5, g->w + 6, g->h + 9, white); rect(ox - 2, oy - 4, g->w + 4, g->h + 7, line1); rect(ox, oy - 2, g->w, g->h + 4, snow);
    for (int cy = (-oy) / 12 - 1; cy <= (GH - oy) / 12; cy++) for (int cx = (-ox) / 12 - 1; cx <= (GW - ox) / 12; cx++) { // specks and little drifts
        unsigned h = hash(cx, cy);
        int x = cx * 12 + h % 11, y = cy * 12 + h / 16 % 11;
        if (x < 2 || y < 1 || x > g->w - 10 || y > g->h - 4) continue;
        rect(ox + x, oy + y, 1, 1, h & 4096 ? white : pale);
        if (h >> 20 < 300) { rect(ox + x, oy + y, 7, 1, pale); rect(ox + x + 1, oy + y - 1, 5, 1, white); }
        else if (h >> 20 < 1600) rect(ox + x + 5, oy + (y * 5 & 7) + cy * 12 + 2, 1, 1, h & 8192 ? white : pale);
    }
    int big = g->w > 224;
    if (big) { // a wood around the field
        for (int x = -14; x < g->w + 30; x += 26) sprite(&art_obstacles, hash(x, 1) & 1, ox + x, oy - 20 - (int)(hash(x, 2) % 4), 0);
        for (int y = 12; y < g->h; y += 30) { sprite(&art_obstacles, hash(y, 3) & 1, ox - 18, oy + y, 0); sprite(&art_obstacles, hash(y, 4) & 1, ox + g->w + 18, oy + y, 0); }
        for (int x = 0; x < g->w + 20; x += 38) { static const uint8_t low[4] = { 2, 5, 3, 6 }; sprite(&art_obstacles, low[hash(x, 5) & 3], ox + x, oy + g->h + 7, 0); }
    }
    for (int x = 0; x <= g->w; x++) { // fairy lights along the top
        int sag = x % 28, y = oy - 9 + (sag * (28 - sag)) / 56;
        rect(ox + x, y, 1, 1, RGB(40, 56, 88));
        if (x % 14 == 7) { int c = (x / 14 + tick / 30) & 3; rect(ox + x - 1, y + 1, 3, 3, RGB(40, 56, 88)); rect(ox + x - 1, y + 1, 2, 2, bulbs[c]); }
    }
}
static void draw_blizzard(const Fort *g, const Match *m, int ox, int oy) {
    if (m->tick < CLOSING - 240) return;
    int ry = zone(g, m->tick), cx = ox + g->w / 2, cy = oy + g->h / 2, last = -1, glow = m->tick / 12 & 1;
    int show = m->tick < CLOSING ? (m->tick - CLOSING + 240) / 18 : 13; // it fades in
    for (int y = 14; y < GH; y++) {
        int dy = y - cy, w = abs(dy) < ry ? isqrt((int64_t)(ry * ry - dy * dy) * g->w * g->w / (g->h * g->h)) : -1;
        if (w < 0) shade(0, y, GW, 1, RGB(64, 104, 192), show);
        else {
            shade(0, y, cx - w, 1, RGB(64, 104, 192), show); shade(cx + w < 0 ? 0 : cx + w, y, GW, 1, RGB(64, 104, 192), show);
            int in = last < 0 ? 0 : last < w ? last : w; // the edge joins up with the row above
            int out = last < 0 ? w : last > w ? last : w;
            if (last < 0 && y == 14) in = w;
            if (dy == ry - 1) in = 0;
            for (int s = -1; s <= 1; s += 2) {
                int a = s < 0 ? cx - out - 2 : cx + in, n = out - in + 3;
                rect(a, y, n, 1, RGB(248, 248, 248));
                rect(s < 0 ? cx - out - 3 : cx + out + 3, y, 1, 1, glow ? RGB(64, 120, 240) : RGB(32, 72, 184));
                rect(s < 0 ? cx - in + 1 : cx + in - 1, y, 1, 1, RGB(120, 168, 240));
            }
        }
        last = w;
    }
}
static void draw_flakes(const Fort *g, const Match *m, int ox, int oy) {
    int show = m->tick < CLOSING - 240 ? 0 : m->tick < CLOSING ? (m->tick - CLOSING + 240) / 18 : 13;
    for (int i = 0; i < 90 && show; i++) { // snow flying by
        unsigned h = hash(i, 9);
        int speed = 3 + h % 3, x = (int)((h >> 4) % 260 + m->tick * speed) % 260 - 10, y = 14 + (int)((h >> 12) % 166 + m->tick * (1 + i % 2)) % 166;
        if (i * 13 / 90 < show && outside(g, m->tick, x - ox, y - oy)) rect(x, y, i % 3 ? 3 : 5, i % 4 ? 1 : 2, RGB(248, 248, 248));
    }
}
static void draw_ring(const Match *m, int p, int x, int y) { // like mini()'s, but under everyone: never over the feet of whoever stands next to them
    ellipse(x, y + 1, 9, 4, shade_of(m, p)); ellipse(x, y, 9, 4, color_of(m, p)); ellipse(x, y, 8, 3, color_of(m, p));
}
static int hop(const Fort *g, const Match *m) { return g->end > GRACE ? m->tick / 8 % 2 * 3 : 0; } // the winner cheers
static void draw_bars(const Fort *g, const Match *m, int p, int x, int y, int me) { // hearts, power, roll and cold
    const Man *q = &g->man[p];
    y -= 5 + hop(g, m);
    int wide = full(m) * 4;
    rect(x - wide / 2, y + 11, wide + 1, 4, RGB(32, 24, 40));
    for (int i = 0; i < full(m); i++) rect(x - wide / 2 + 1 + i * 4, y + 12, 3, 2, i < q->hearts ? RGB(240, 48, 56) : RGB(112, 112, 136));
    if (q->charge > TAP) sprite(&art_charge, q->charge >= FULL ? m->tick / 4 & 1 ? 4 : 3 : (q->charge - TAP) * 4 / (FULL - TAP), x, y + 19 < GH - 4 ? y + 19 : GH - 4, 0); // the power
    else if (p == me && q->roll_cool && !q->roll) { rect(x - 6, y + 15, 13, 3, RGB(32, 24, 40)); rect(x - 5, y + 15, 11 - q->roll_cool * 11 / ROLL_COOL, 2, RGB(96, 224, 240)); } // full: you can roll again
    if (q->chill > 12 && g->end <= GRACE) { // freezing: the bar fills up in 2 seconds
        rect(x + 11, y - 8, 4, 16, RGB(32, 24, 40)); int n = q->chill * 14 / CHILL; rect(x + 12, y + 7 - n, 2, n, RGB(96, 224, 240));
    }
}
static void draw_man(const Fort *g, const Match *m, int p, int x, int y, int me) {
    const Man *q = &g->man[p];
    const Sheet *s = &art_mini[m->who[p]];
    int d = q->dir, side = !(d == 2 || d == 6), up = d == 6, flip = side && d >= 3 && d <= 5, step = q->walking ? walk_frame(m->tick) : 0, f;
    int feet = y;
    y -= 5;
    if (!q->hearts) { // lying in the snow, then gone
        int t = m->tick - q->out_at;
        if (t < 70 && (t < 40 || t / 4 & 1)) sprite(s, MINI_LYING, x, y - (t < 12 ? t * (12 - t) / 5 : 0), q->push_x > 0);
        return;
    }
    f = side ? MINI_SIDE + step : up ? MINI_UP + step : MINI_DOWN + step;
    int kind = side ? 2 : up;
    if (q->charge) f = MINI_WINDUP + kind;
    else if (q->cool > COOL - 8) f = MINI_THROW + kind;
    if (q->roll) { int k = (ROLL - q->roll) * 4 / ROLL; f = side ? MINI_ROLL + k : MINI_ROLL + 4 + (up ? 3 - k : k); }
    if (q->stun) f = MINI_HIT;
    if (g->end > GRACE) { f = MINI_CHEER; flip = 0; y -= hop(g, m); }
    sprite(s, f, x, y, flip);
    if (p == me) sprite(&art_arrow, m->tick / 16 & 1, x, y - 14, 0);
    if (q->stun > STUN - 5) sprite_flat(s, f, x, y, flip, RGB(248, 248, 248));
    else if (q->safe && !q->roll && q->safe / 4 & 1 && g->end <= GRACE) sprite_flat(s, f, x, y, flip, RGB(232, 240, 248));
    draw_bars(g, m, p, x, feet, me);
}
static void draw_outs(const Fort *g, const Match *m, int ox, int oy, int me) { // "Out!" over whoever falls. People fall in a heap: the texts go on top of each other
    int tx[MAXP + 1], ty[MAXP + 1], n = 0;
    if (me >= 0 && g->man[me].hearts) { tx[n] = ox + g->man[me].x / ONE; ty[n++] = oy + g->man[me].y / ONE - 19; } // not over your arrow
    for (int p = 0; p < MAXP; p++) {
        const Man *q = &g->man[p];
        int t = m->tick - q->out_at, x = ox + q->x / ONE, y = clampi(oy + q->y / ONE - 21, 22, 146);
        if (!m->here[p] || q->hearts || t <= 8 || t >= 50 || p == me) continue;
        for (int i = 0; i < n; i++) if (abs(tx[i] - x) < 25 && abs(ty[i] - y) < 11) { y = ty[i] - 11; i = -1; }
        if (y < 20) continue; // no room under the bar
        tx[n] = x; ty[n++] = y;
        text(x, y, "Out!", RED);
    }
}
static void draw_aim(const Fort *g, const Match *m, int p, int ox, int oy) { // dots on the snow: where your snowball will fly, and how far
    const Man *q = &g->man[p];
    int a = aim_of(g, m, p), range = range_of(q) + 6, dark = RGB(40, 56, 88), x, y;
    for (int d = 18; ; d += 10) {
        int last = d >= range;
        if (last) d = range;
        x = q->x / ONE + icos(a) * d / 256; y = q->y / ONE + isin(a) * d / 256;
        if (x < 0 || y < 0 || x > g->w || y > g->h) return;
        for (int w = 0; w < g->walls; w++) if (g->wall[w].hp && abs(g->wall[w].x - x) < 11 && abs(g->wall[w].y - y) < 8) return;
        if (last) break;
        rect(ox + x - 1, oy + y - 2, 3, 5, dark); rect(ox + x - 2, oy + y - 1, 5, 3, dark); rect(ox + x - 1, oy + y - 1, 3, 3, color_of(m, p));
    }
    ellipse(ox + x, oy + y, 7, 5, dark); ellipse(ox + x, oy + y, 6, 4, color_of(m, p)); ellipse(ox + x, oy + y, 5, 3, dark);
}
static void draw_lump_shadow(const Man *q, int p, int ox, int oy) {
    int x = ox + q->lump_x, y = oy + q->lump_y, r = 11 - q->lump / 7;
    disc(x, y, r, r * 2 / 3, RGB(128, 152, 208)); ellipse(x, y, 12, 8, seat_color[p]);
}
static void draw_lump(const Man *q, int ox, int oy) {
    int lx = ox + q->lump_x, ly = oy + q->lump_y - SKY * q->lump * q->lump / (FALL * FALL) - 5;
    disc(lx, ly, 6, 6, RGB(40, 56, 88)); disc(lx, ly, 5, 5, RGB(184, 204, 240)); disc(lx - 1, ly - 1, 4, 4, RGB(248, 248, 248));
}
static void draw_target(const Match *m, const Man *q, int p, int ox, int oy) { // on the snow: where your cloud's next lump lands
    int x = ox + q->cx / ONE, y = oy + q->cy / ONE, cool = RGB(136, 160, 208);
    if (q->lump || m->tick - q->out_at < 60) return;
    ellipse(x, y, 12, 8, q->lump_cool ? cool : seat_shade[p]); ellipse(x, y, 11, 7, q->lump_cool ? cool : seat_color[p]);
}
static void draw_cloud(const Match *m, const Man *q, int p, int ox, int oy, int me) {
    int x = ox + q->cx / ONE, y = oy + q->cy / ONE, white = RGB(248, 248, 248), dark = seat_shade[p], bob = (m->tick + p * 9) / 24 & 1;
    if (m->tick - q->out_at < 60) return;
    if (p != me) { // other people's are small, so that the fight stays clear
        y = clampi(y - 26 - bob, 20, GH); // never behind the bar at the top
        disc(x, y, 7, 3, dark); disc(x - 1, y - 2, 4, 3, dark); disc(x, y, 6, 2, white); disc(x - 1, y - 2, 3, 2, white); rect(x - 1, y - 1, 3, 2, seat_color[p]);
        return;
    }
    y = clampi(y - SKY - bob, 31, GH);
    sprite(&art_mini[m->who[p]], q->lump > FALL - 12 ? MINI_CHEER : MINI_DOWN, x, y - 7, 0);
    for (int k = 0; k < 2; k++) { int e = !k, c = k ? white : dark; disc(x, y + 3, 13 + e, 4 + e, c); disc(x - 8, y + 1, 5 + e, 4 + e, c); disc(x + 8, y + 1, 5 + e, 4 + e, c); }
    rect(x - 9, y + 6, 19, 1, RGB(184, 204, 240));
    if (q->lump_cool && !q->lump) { rect(x - 8, y + 11, 17, 4, RGB(32, 24, 40)); rect(x - 7, y + 12, clampi(15 - q->lump_cool / 17, 0, 15), 2, RGB(96, 224, 240)); }
}

static void news(int y, const char *t, int ink) { // a line that's readable on snow
    int w = text_width(t) + 12;
    shade(120 - w / 2, y - 6, w, 13, RGB(24, 32, 72), 18);
    text(120, y, t, ink);
}

static void draw(const void *state, const Match *m, int me) {
    const Fort *g = state;
    char t[60];
    if (me >= 0 && !m->here[me]) me = -1;
    const Man *my = me >= 0 ? &g->man[me] : 0;
    // the camera: you, your cloud, or the one with the most hearts
    int big = g->w > 224, see = me, x = g->w / 2, y = g->h / 2;
    if (me < 0) see = followed(g, m, NOBODY);
    if (see >= 0) { const Man *q = &g->man[see]; x = (q->hearts ? q->x : q->cx) / ONE; y = (q->hearts ? q->y : q->cy - 14 * ONE) / ONE; }
    int ox = 8, oy = 32;
    if (big) { ox = clampi(120 - x, GW - g->w - 22, 22); oy = clampi(100 - y, GH - g->h - 14, 46); }
    if (my && my->stun > STUN - 8) { ox += my->stun & 1 ? 2 : -2; oy += my->stun & 2 ? 1 : -1; }
    draw_field(g, ox, oy, m->tick);

    // on the ground: rubble, shadows, the heart's shadow
    for (int i = 0; i < g->walls; i++) if (!g->wall[i].hp && g->wall[i].hit) sprite(&art_wall, 3, ox + g->wall[i].x, oy + g->wall[i].y - 3, 0);
    for (int i = 0; i < BALLS; i++) if (g->ball[i].left) disc(ox + g->ball[i].x / ONE, oy + g->ball[i].y / ONE, 3, 1, RGB(136, 160, 208));
    draw_blizzard(g, m, ox, oy); // under the people, so that they stay easy to see
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->man[p].lump) draw_lump_shadow(&g->man[p], p, ox, oy);
    if (my && !my->hearts) draw_target(m, my, me, ox, oy);
    for (int p = 0; p < MAXP; p++) if (alive(g, m, p)) draw_ring(m, p, ox + g->man[p].x / ONE, oy + g->man[p].y / ONE);
    if (my && my->hearts && my->charge) draw_aim(g, m, me, ox, oy);
    // everything with height, the far ones first: walls, people, the heart, snowballs, the puffs of a roll. In the same place: in this order, a puff behind who made it
    struct { int y, what; } list[WALLS + MAXP + 1 + BALLS + FXS], one;
    int n = 0;
    for (int i = 0; i < g->walls; i++) if (g->wall[i].hp && abs(ox + g->wall[i].x - 120) < 132) { list[n].y = g->wall[i].y + 4; list[n++].what = i; }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) { list[n].y = g->man[p].y / ONE; list[n++].what = 100 + p; }
    if (g->heart_on) { list[n].y = g->heart_y; list[n++].what = 200; }
    for (int i = 0; i < BALLS; i++) if (g->ball[i].left) { list[n].y = g->ball[i].y / ONE; list[n++].what = 300 + i; }
    for (int i = 0; i < FXS; i++) if (g->fx[i].at && g->fx[i].kind == FX_PUFF && (unsigned)(m->tick + 1 - g->fx[i].at) < 15) { list[n].y = g->fx[i].y - 1; list[n++].what = 400 + i; }
    for (int i = 1; i < n; i++) { one = list[i]; int j = i; for (; j && list[j - 1].y > one.y; j--) list[j] = list[j - 1]; list[j] = one; }
    for (int i = 0; i < n; i++) {
        int k = list[i].what;
        if (k >= 400) { const Fx *f = &g->fx[k - 400]; int ago = m->tick + 1 - f->at; sprite(&art_puff, ago / 5, ox + f->x, oy + f->y - ago / 5, 0); }
        else if (k >= 300) draw_ball(&g->ball[k - 300], ox, oy);
        else if (k == 200) { disc(ox + g->heart_x, oy + g->heart_y + 1, 5, 2, RGB(136, 160, 208)); sprite(&art_heart, m->tick / 16 & 1, ox + g->heart_x, oy + g->heart_y - 8 - (m->tick / 10 & 1), 0); }
        else if (k >= 100) draw_man(g, m, k - 100, ox + g->man[k - 100].x / ONE, oy + g->man[k - 100].y / ONE, me);
        else {
            const Wall *w = &g->wall[k];
            int ago = m->tick + 1 - w->hit, shake = w->hit && ago < 8 ? ago & 2 ? 1 : -1 : 0;
            sprite(&art_wall, 3 - w->hp, ox + w->x + shake, oy + w->y - 3, 0);
            for (int p = 0; p < MAXP; p++) { // it hides who is behind it, but not their hearts and power
                int px = g->man[p].x / ONE, py = g->man[p].y / ONE, hidden = alive(g, m, p) && abs(px - w->x) < 16 && py < w->y + 4 && py > w->y - (g->man[p].charge > TAP ? 30 : 21);
                for (int o = 0; o < MAXP; o++) if (o != p && alive(g, m, o) && abs(g->man[o].x / ONE - px) < 15 && g->man[o].y / ONE >= py && g->man[o].y / ONE <= w->y + 4) hidden = 0; // someone stands in between
                if (hidden) draw_bars(g, m, p, ox + g->man[p].x / ONE, oy + g->man[p].y / ONE, me);
            }
        }
    }
    if (big && see >= 0) draw_badges(g, m, see, ox, oy);
    for (int i = 0; i < FXS; i++) {
        const Fx *f = &g->fx[i];
        int ago = m->tick + 1 - f->at, fx = ox + f->x, fy = oy + f->y;
        if (!f->at || ago < 0 || f->kind == FX_PUFF) continue;
        if (f->kind == FX_HEART) { if (ago < 40) text(fx, fy - 16 - ago / 3, "+1", RED); }
        else if (f->kind == FX_HIT) { 
            if (ago < 36 && f->by == me && me >= 0) text(fx, fy - 22 - ago / 4, "Hit!", YELLOW);
            if (ago < 50 && f->by != me && my && my->hearts && my->safe == SAFE + 1 - ago && f->by >= 0) { // it hit you: say who threw it
                snprintf(t, sizeof t, "%s hit you!", names[m->who[f->by]]);
                int tx = ox + my->x / ONE, ty = oy + my->y / ONE - 32, half = text_width(t) / 2 + 2;
                text(clampi(tx, half, GW - half), ty < 22 ? ty + 58 : ty, t, YELLOW);
            }
        }
        else if (f->kind == FX_SPLAT) { if (ago < 15) sprite(&art_splat, ago / 5, fx, fy, 0); }
        else if (ago < 18) for (int k = 0; k < 6; k++) // a wall or a lump: puffs all around
            sprite(&art_puff, ago / 6, fx + icos(k * 43 + 10) * (4 + ago) / 256, fy - 4 + isin(k * 43 + 10) * (4 + ago) * 2 / 3 / 256 - ago / 4, 0);
    }
    draw_flakes(g, m, ox, oy);
    draw_outs(g, m, ox, oy, me);
    for (int p = 0; p < MAXP; p++) if (m->here[p] && !g->man[p].hearts && g->man[p].lump) draw_lump(&g->man[p], ox, oy); // under all clouds
    for (int p = 0; p < MAXP; p++) if (m->here[p] && !g->man[p].hearts && p != me) draw_cloud(m, &g->man[p], p, ox, oy, me);
    if (my && !my->hearts) draw_cloud(m, my, me, ox, oy, me);
    for (int p = 0; p < MAXP && my && my->hearts; p++) // a cloud never hides your arrow
        if (m->here[p] && !g->man[p].hearts && abs(g->man[p].cx - my->x) < 16 * ONE && abs(g->man[p].cy - my->y - 7 * ONE) < 14 * ONE) { sprite(&art_arrow, m->tick / 16 & 1, ox + my->x / ONE, oy + my->y / ONE - 19 - hop(g, m), 0); break; }

    // the way out of the blizzard
    int cold = my && my->hearts && g->end <= GRACE && m->tick >= CLOSING && outside(g, m->tick, my->x / ONE, my->y / ONE);
    if (cold) {
        int a = iatan(g->h / 2 - my->y / ONE, g->w / 2 - my->x / ONE), far = 20 + (m->tick / 8 & 1) * 2;
        if (m->tick < CLOSED) pointer(ox + my->x / ONE + icos(a) * far / 256, oy + my->y / ONE - 5 + isin(a) * far / 256, a, RGB(96, 224, 240));
        if (m->tick / 10 & 1) { frame(0, 14, GW, GH - 14, RGB(96, 224, 240)); frame(1, 15, GW - 2, GH - 16, RGB(64, 120, 240)); }
    }

    // the bar at the top: your hearts, the blizzard, how many are left
    rect(0, 0, GW, 14, RGB(24, 32, 72)); rect(0, 13, GW, 1, RGB(96, 136, 208));
    if (my) for (int i = 0; i < full(m); i++) { if (i < my->hearts) sprite(&art_heart, 0, 10 + i * (full(m) > 3 ? 12 : 15), 7, 0); else sprite_flat(&art_heart, 0, 10 + i * (full(m) > 3 ? 12 : 15), 7, 0, RGB(64, 72, 112)); }
    if (my && !my->hearts && !g->end && m->tick - my->out_at >= 70 && (!my->lump_cool || m->tick - my->out_at < 400)) text(120, 7, my->lump_cool ? "+: Fly your cloud" : "A: Drop snow on them!", YELLOW); // what a cloud can do
    else if (m->tick < CLOSING) { snprintf(t, sizeof t, "Blizzard in %d", (CLOSING - (int)m->tick + 59) / 60); text(120, 7, t, m->tick > CLOSING - 300 && m->tick / 15 & 1 ? YELLOW : WHITE); }
    else if (my && !my->hearts && !g->end) text(120, 7, "You're a cloud!", WHITE);
    else text(120, 7, cold ? "Too cold!" : m->tick < CLOSING + 180 ? "Blizzard!" : "Stay in the circle", cold ? RED : m->tick < CLOSING + 180 ? YELLOW : WHITE);
    snprintf(t, sizeof t, "%d left", count_alive(g, m));
    text_at(GW - 5 - text_width(t), 7, t, WHITE);

    // the news, one line at a time: over the edge of the field, where it hides nobody. For a cloud at the bottom, since the cloud itself can be up there
    if (my && !my->hearts && m->tick - my->out_at < 70) text_big(120, 60, "Out!", RED, 2);
    int newest = (g->next_line + FEED - 1) % FEED, lines = 0;
    for (int i = 0; i < FEED; i++) {
        const Line *l = &g->feed[(newest + FEED - i) % FEED];
        if (l->at && m->tick + 1 - l->at <= 150) lines++;
    }
    for (int i = 0, k = 0; i < FEED; i++) {
        const Line *l = &g->feed[(newest + FEED - i) % FEED];
        if (!l->at || m->tick + 1 - l->at > 150 || k++ != m->tick / 50 % lines) continue;
        if (l->by < 0) snprintf(t, sizeof t, "%s froze!", names[m->who[l->who]]);
        else snprintf(t, sizeof t, "%s got %s!", names[m->who[l->by]], names[m->who[l->who]]);
        int w = text_width(t) / 2 + 8, top = 21, low = 173, at = my && !my->hearts ? low : top, busy[2] = { 0, 0 }; // the other end, if someone stands where the line would be
        for (int p = 0; p < MAXP; p++) {
            if (!m->here[p]) continue;
            const Man *q = &g->man[p];
            int sx = ox + (q->hearts ? q->x : q->cx) / ONE, sy = oy + (q->hearts ? q->y : q->cy - (SKY + 5) * ONE) / ONE; // feet; a cloud: its middle
            if (!q->hearts && m->tick - q->out_at < 60) continue;
            for (int e = 0; e < 2; e++) if (abs(sx - 120) < w + 8 && sy - (q->hearts ? 22 : 12) < (e ? low : top) + 7 && sy + (q->hearts ? 20 : 12) > (e ? low : top) - 7) busy[e] = 1;
        }
        if (busy[at == low] && !busy[at != low]) at = at == low ? top : low;
        if (m->over) at = me < 0 ? low - 16 : low; // the Finish! ribbon is at the top, a watcher's hint at the bottom
        news(at, t, l->who == me || l->by == me ? YELLOW : WHITE);
    }
}

static void icon(int x, int y, int tick) { // two people behind snow walls, and a big snowball that flies from one to the other
    int t = tick % 70, back = tick / 70 & 1, k = clampi(t - 10, 0, 40), bx = x + (back ? 39 - k * 3 / 4 : 9 + k * 3 / 4), by = y + 15 - k * (40 - k) / 50;
    rect(x, y, 48, 32, RGB(64, 112, 208)); rect(x, y + 24, 48, 8, RGB(216, 228, 248));
    for (int i = 0; i < 9; i++) rect(x + (i * 19 + 5) % 47, y + (i * 11 + tick / 8) % 22, 1, 1, RGB(200, 220, 248));
    for (int i = 0; i < 2; i++) {
        int f = i == back ? t < 10 ? MINI_WINDUP + 2 : t < 24 ? MINI_THROW + 2 : MINI_SIDE : t >= 50 ? MINI_HIT : MINI_SIDE;
        sprite(&art_mini[i ? CHERRY : ADAM], f, x + (i ? 39 : 9), y + 15, i);
        sprite(&art_wall, 0, x + (i ? 39 : 9), y + 24, 0);
    }
    if (t < 10) return;
    if (t < 50) { disc(bx, by, 6, 6, RGB(24, 40, 96)); disc(bx, by, 5, 5, RGB(184, 204, 240)); disc(bx - 1, by - 1, 4, 4, RGB(248, 248, 248)); }
    else if (t < 62) sprite(&art_splat, (t - 50) / 4, bx, by, 0);
}

static int go(int dx, int dy) { return (dx > 4 ? BTN_RIGHT : dx < -4 ? BTN_LEFT : 0) | (dy > 3 ? BTN_DOWN : dy < -3 ? BTN_UP : 0); }
static int face(int dx, int dy) { return (abs(dx) * 5 > abs(dy) * 2 ? dx > 0 ? BTN_RIGHT : BTN_LEFT : 0) | (abs(dy) * 5 > abs(dx) * 2 ? dy > 0 ? BTN_DOWN : BTN_UP : 0); }
static int demo(const void *state, const Match *m, int p, int line) {
    static const int8_t spots[3][4][2] = { // from the middle
        { { -64, 0 }, { -64, 44 }, { 64, 50 }, { 60, 0 } },        // seat 0 has someone near, below, and someone far away on the right
        { { -64, 0 }, { -90, 52 }, { 64, 50 }, { 8, 0 } },         // seat 3 throws at seat 0
        { { -26, 6 }, { 24, -14 }, { 24, 16 }, { -20, -22 } } };   // in the circle, times 3 is outside
    const Fort *g = state;
    const Man *q = &g->man[p];
    int x = q->x / ONE, y = q->y / ONE, t = m->tick, best = NOBODY, near = 1 << 30, cold = outside(g, t + 60, x, y);
    if (!q->hearts) { // a cloud
        int o = followed(g, m, p);
        return o < 0 ? 0 : go((g->man[o].x - q->cx) / ONE, (g->man[o].y - q->cy) / ONE) | ((t + p * 7) % 20 < 4 ? BTN_A : 0);
    }
    if (p == 0 || line < 0) for (int i = 0; i < BALLS; i++) { // a snowball comes: roll out of its way
        const Ball *b = &g->ball[i];
        int dx = x - b->x / ONE, dy = y - b->y / ONE;
        if (b->left && b->by != p && !q->roll_cool && dx * b->vx + dy * b->vy > 0 && dx * dx + dy * dy < 42 * 42) return BTN_B | (abs(b->vx) > abs(b->vy) ? y > g->h / 2 + 5 ? BTN_UP : BTN_DOWN : x > g->w / 2 ? BTN_LEFT : BTN_RIGHT);
    }
    if (line == 2 || cold) { // into the middle, out again, and back in. In the real blizzard they stay
        int far = !cold && t < CLOSING - 120 && t % 90 < 36 ? 3 : 1;
        return go(g->w / 2 + spots[2][p & 3][0] * far - x, g->h / 2 + spots[2][p & 3][1] * far - y);
    }
    if (line >= 0) {
        int k = t % 180;
        if (line == 0 && !p && k >= 50 && k < 58) return BTN_DOWN * (k < 53) | BTN_A * (k > 50); // a tap
        if (line == 0 && !p && k >= 84 && k < 136) return BTN_RIGHT * (k < 87) | BTN_A * (k > 84); // and a long one
        if (line == 1 && p == 3 && k >= 30 && (k - 30) % 75 < 8) return BTN_LEFT * ((k - 30) % 75 < 3) | BTN_A;
        return go(g->w / 2 + spots[line][p & 3][0] - x, g->h / 2 + spots[line][p & 3][1] - y);
    }
    for (int o = 0; o < MAXP; o++) if (o != p && alive(g, m, o)) { // normal play: after the nearest one who can be hit
        int dx = g->man[o].x / ONE - x, dy = g->man[o].y / ONE - y, d = dx * dx + dy * dy + (g->man[o].safe ? 9000 : 0);
        if (d < near) { near = d; best = o; }
    }
    if (best < 0) return 0;
    int dx = g->man[best].x / ONE - x, dy = g->man[best].y / ONE - y, d = isqrt(dx * dx + dy * dy), k = (t + p * 47) % 140;
    if (d < 74 ? k % 70 < 10 : d < 150 && k < 46) return face(dx, dy) | BTN_A; // near: a tap. Far: a long one
    if (d > 60) return go(dx, dy);
    int a = iatan(dy, dx) + (t / 140 + p & 1 ? 72 : -72); // walks around them
    return go(icos(a) / 12, isin(a) / 12);
}

// ---- a CPU player. It looks again every 4 ticks and holds its buttons until then, like a person
static unsigned luck(const Match *m, int p, unsigned what, unsigned when) { // 0 to 99. The same numbers give the same luck, all game long
    unsigned game = m->luck, h = what * 0x9E3779B1u ^ (when + 1) * 0x85EBCA6Bu ^ (game * 10 + p + 1) * 0xC2B2AE35u; // not m->seed: that changes with every rnd()
    h = (h ^ h >> 15) * 0x2C1B3C6Du; h = (h ^ h >> 12) * 0x297A2D39u;
    return (h ^ h >> 15) % 100;
}
static int wall_between(const Fort *g, int x, int y, int dx, int dy, int d) { // would a wall stop a snowball?
    for (int i = 0; i < g->walls; i++) {
        int wx = g->wall[i].x - x, wy = g->wall[i].y - y, along = wx * dx + wy * dy;
        if (g->wall[i].hp && along > 0 && along < d * d && abs(wx * dy - wy * dx) < 9 * d) return 1;
    }
    return 0;
}
static int cpu(const void *state, const Match *m, int p) {
    static const uint8_t keys[8] = { BTN_RIGHT, BTN_RIGHT | BTN_DOWN, BTN_DOWN, BTN_DOWN | BTN_LEFT, BTN_LEFT, BTN_LEFT | BTN_UP, BTN_UP, BTN_UP | BTN_RIGHT };
    const Fort *g = state;
    const Man *q = &g->man[p];
    int now = m->tick + (int)luck(m, p, 1, 0), t = m->tick, held = m->held[p], form = luck(m, p, 2, 0), x = q->x / ONE, y = q->y / ONE, best = NOBODY, near = 1 << 30, many = m->players > 2; // with many it takes its time: snowballs come from everywhere
    if (now % 4) return held;
    if (g->end > GRACE) return 0;
    if (!q->hearts) { // a cloud: over someone, and drop a lump
        if (now % 12) return held & 15;
        int o = followed(g, m, p);
        if (o < 0 || t - q->out_at < 90) return 0;
        int dx = (g->man[o].x - q->cx) / ONE + (int)luck(m, p, 3, now / 60) / 3 - 16, dy = (g->man[o].y - q->cy) / ONE + (int)luck(m, p, 4, now / 60) / 4 - 12;
        if (abs(dx) > 12 || abs(dy) > 12) return go(dx / 3, dy / 3);
        return !q->lump_cool && luck(m, p, 5, now) < 25 ? BTN_A : 0;
    }
    if (q->roll || q->stun) return held & 15;
    // a snowball comes. It takes a moment to see it, and some it doesn't see at all
    for (int i = 0; i < BALLS && !q->safe; i++) {
        const Ball *b = &g->ball[i];
        int dx = x - b->x / ONE, dy = y - b->y / ONE;
        if (!b->left || b->by == p || abs(dx) > 90 || abs(dy) > 90 || dx * b->vx + dy * b->vy <= 0) continue;
        int speed = isqrt(b->vx * b->vx + b->vy * b->vy), range = TAP_RANGE + (LONG_RANGE - TAP_RANGE) * (speed - TAP_SPEED) / (LONG_SPEED - TAP_SPEED);
        int side = (dx * b->vy - dy * b->vx) / speed, key = i + (b->vx * 64 ^ b->vy * 4096), eye = luck(m, p, 6, key);
        if (abs(side) > 12 || dx * dx + dy * dy > 70 * 70 || range * ONE / speed - b->left < 13 + (int)luck(m, p, 7, key) / 10 || eye > (many ? 0 : 8) + form / 5) continue;
        int a = iatan(b->vy, b->vx) + (side > 0 ? -64 : 64), d = ((a + 16) & 255) / 32; // to the side it's already on
        if (solid(g, x + icos(d * 32) * 14 / 256, y + isin(d * 32) * 14 / 256)) d = (d + 4) & 7;
        return keys[d] | (eye % 3 && !q->roll_cool ? BTN_B : held & BTN_A);
    }
    // who to throw at: someone near, and the same one for a while
    for (int o = 0; o < MAXP; o++) if (o != p && alive(g, m, o)) {
        int d = abs(g->man[o].x / ONE - x) + abs(g->man[o].y / ONE - y) + (int)luck(m, p, 10 + o, now / 200) / 2 + (g->man[o].safe > 30 ? 50 : 0) + (full(m) - g->man[o].hearts) * (many ? 60 : 25); // rather someone who's doing well
        if (d < near) { near = d; best = o; }
    }
    if (best < 0) return 0;
    const Man *v = &g->man[best];
    int dx = (v->x - q->x) / ONE, dy = (v->y - q->y) / ONE, d = isqrt(dx * dx + dy * dy) + 1, to = iatan(dy, dx), want = ((to + 16) & 255) / 32;
    int lined = abs((int8_t)(to - want * 32)) <= (d < 28 ? 18 : 11), a = held & BTN_A, cold = outside(g, t + 40 + form / 2, x, y);
    int close = d < 24 ? many ? 3 : 4 : 2; // someone who walks right up to it gets a quick throw back
    if (q->charge >= WINDUP && a) { // let go when it looks far enough, and they're in line
        int guess = d - 8 + (int)luck(m, p, 30, now / 40) / 5;
        int sloppy = luck(m, p, 29, now / 50) < 38 - (unsigned)form / 6; // throws, in line or not
        if ((lined || sloppy) && range_of(q) >= guess && !v->roll && v->safe < 25 && !wall_between(g, x, y, dx, dy, d)) {
            if (q->dir != want) return keys[want] | BTN_A; // first turn
            if (luck(m, p, 31, now) < (unsigned)(many ? 10 : 20) * close / 2) return held & 15;
        } else if (q->charge == FULL && luck(m, p, 32, now) < 4) return held & 15;
    } else if (!a && !q->cool && !q->charge && d < 170 && luck(m, p, 33, now) < (unsigned)((many ? 2 : 3) + form / 25) * close / 2) a = BTN_A;
    // where to walk
    if (now % 16 && !(held & 15 && !q->walking)) return (held & 15) | a;
    int turn = luck(m, p, 34, now / 110) < 50 ? 1 : -1, way = to;
    if (cold || (g->heart_on && q->hearts < full(m) && luck(m, p, 35, now / 240) < 75)) {
        int r = cold ? zone(g, t) / 4 : 0, tx = (cold ? g->w / 2 : g->heart_x) + ((int)luck(m, p, 36, now / 120) - 50) * r / 50 - x, ty = (cold ? g->h / 2 : g->heart_y) + ((int)luck(m, p, 37, now / 120) - 50) * r / 50 - y;
        if (abs(tx) < 8 && abs(ty) < 8) return a;
        way = iatan(ty, tx);
    } else {
        if (luck(m, p, 38, now / 48) < 18) return a; // stands still for a moment
        int like = 50 + (int)luck(m, p, 39, now / 200) / 2; // how near it dares to go
        way += d > like + 20 ? turn * 12 : d < like - 25 ? turn * 100 : turn * 64; // nearer, away, or around them
    }
    int dir = ((way + 16) & 255) / 32;
    for (int i = 0; i < 8; i++) { // around what's in the way
        int e = (dir + (i & 1 ? turn : -turn) * ((i + 1) / 2)) & 7;
        if (!solid(g, x + icos(e * 32) * 6 / 256, y + isin(e * 32) * 6 / 256) && !solid(g, x + icos(e * 32) * 14 / 256, y + isin(e * 32) * 14 / 256) && (cold || !outside(g, t + 60, x + icos(e * 32) * 20 / 256, y + isin(e * 32) * 20 / 256))) { dir = e; break; }
    }
    return keys[dir] | a;
}

const GameDef game_snowfort = { "Snow Fort", "Be the last one standing!", { "A: Throw. Hold it to throw far", "B: Roll, and nothing can hit you", "+: Blizzard? Run to the middle!" },
                                10, 0, SONG_CATCH, GAME(Fort), start, step, draw, TEAMS_NO, icon, demo, cpu, .charge = 1 };
