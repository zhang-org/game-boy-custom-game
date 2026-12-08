// Ice Hockey: two teams on a frozen pond, red shoots to the right and blue to the left. 90 seconds, or first to 5.
// Touch the puck to take it. A: a tap passes, hold and let go for a hard shot. B: a dash that knocks the others over and
// the puck loose. A tie goes on until the next goal, at most 30 seconds, while the goals get wider and wider.
// An elf stands in each goal. Fair teams: the smaller team's elf is bigger and faster, and the bigger team's goal a bit wider.
#include "../park.h"

enum { R = 24, GOALS = 5, TIME = 90 * 60, EXTRA = 30 * 60, STUCK = 240 };  // R: the round corners, in pixels
enum { FULL = 45, TAP = 10, HARD = 1150, DASH = 14, REST = 80, DOWN = 32, SAFE = 60 };  // HARD: a puck this fast can't be caught
enum { FACEOFF, PLAY, GOAL };
enum { PUFF = 1, BONK, SPARK };
typedef struct {
    int32_t x, y, vx, vy;
    uint8_t team, face;     // face: 0 right, 2 down, 4 left, 6 up
    uint8_t charge, dash, rest, down, safe, no; // frames; no: can't take the puck
    uint8_t hit, steps;     // hit: this dash already hit someone
} Skater;
typedef struct { int32_t t, x, y, kind; } Fx;
typedef struct {
    int32_t w, h, phase, t, time, extra; // time: frames left
    int32_t goals[2], faceoffs;
    int32_t x, y, vx, vy;                // the puck
    int32_t owner, last, scorer, winner; // owner: who has it, last: who had it, winner: team of the last goal
    int32_t ax, ay, still;               // where the puck was, to see if it is stuck
    int32_t elf[2], kick[2];             // the goalies: y, and frames since a save
    int32_t tx[6], ty[6], shake, next_fx;
    int32_t cam[MAXP + 1][2];            // what everyone looks at on a big rink. The last one is for who only watches
    Skater s[MAXP];
    Fx fx[12];
} Hockey;

static int team_size(const Hockey *g, const Match *m, int team) {
    int n = 0;
    for (int p = 0; p < MAXP; p++) n += m->here[p] && g->s[p].team == team;
    return n;
}
static int fewer(const Hockey *g, const Match *m, int team) { return team_size(g, m, team) < team_size(g, m, !team); }
// half the goal's height in pixels
static int half(const Hockey *g, const Match *m, int team) {
    int more = team_size(g, m, team) - team_size(g, m, !team), v = (g->h < 130 ? 18 : g->h < 150 ? 20 : g->h < 180 ? 23 : 26) + (more > 0 ? 2 * more : 0);
    if (g->extra) v += (EXTRA - g->time) / 45;
    return clampi(v, 0, g->h / 2 - R - 2);
}
static int adiff(int a, int b) { return (int)((unsigned)(a - b + 128) & 255) - 128; }
static int64_t dist2(int dx, int dy) { return (int64_t)dx * dx + (int64_t)dy * dy; }

static void effect(Hockey *g, const Match *m, int kind, int x, int y) {
    g->fx[g->next_fx] = (Fx){ m->tick, x / ONE, y / ONE, kind };
    g->next_fx = (g->next_fx + 1) % 12;
}

// keeps something round (radius r pixels) inside the boards; keep: how much speed is left after a bounce, of 256. Returns how hard it hit
static int boards(const Hockey *g, int32_t *x, int32_t *y, int32_t *vx, int32_t *vy, int r, int keep) {
    int W = g->w * ONE, H = g->h * ONE, c = R * ONE, e = r * ONE, hard = 0;
    int cx = *x < c ? c : *x > W - c ? W - c : *x, cy = *y < c ? c : *y > H - c ? H - c : *y;
    if (cx != *x && cy != *y) { // in a corner
        int dx = *x - cx, dy = *y - cy, d, v;
        if (dist2(dx, dy) <= (int64_t)(c - e) * (c - e)) return 0;
        d = isqrt(dist2(dx, dy));
        *x = cx + (int)((int64_t)dx * (c - e) / d);
        *y = cy + (int)((int64_t)dy * (c - e) / d);
        v = (int)(((int64_t)*vx * dx + (int64_t)*vy * dy) / d);
        if (v <= 0) return 0;
        *vx -= (int)((int64_t)dx * v / d * (256 + keep) / 256);
        *vy -= (int)((int64_t)dy * v / d * (256 + keep) / 256);
        return v;
    }
    if (*x < e || *x > W - e) {
        int left = *x < e;
        *x = left ? e : W - e;
        if (left ? *vx < 0 : *vx > 0) { hard = abs(*vx); *vx = -*vx * keep / 256; }
    }
    if (*y < e || *y > H - e) {
        int top = *y < e;
        *y = top ? e : H - e;
        if (top ? *vy < 0 : *vy > 0) { hard = abs(*vy); *vy = -*vy * keep / 256; }
    }
    return hard;
}

static void face_off(Hockey *g, Match *m) {
    static const int8_t spot[5][2] = { { 34, 0 }, { 44, -38 }, { 44, 38 }, { 92, -20 }, { 92, 20 } }; // from the middle, the same for both teams
    int n[2] = { 0, 0 };
    for (int p = 0; p < MAXP; p++) {
        Skater *s = &g->s[p];
        if (!m->here[p]) continue;
        int side = s->team ? 1 : -1, i = (n[s->team]++ + g->faceoffs) % team_size(g, m, s->team) % 5; // someone else in front each time
        *s = (Skater){ .x = (g->w / 2 + side * (spot[i][0] < g->w / 2 - 16 ? spot[i][0] : g->w / 2 - 16)) * ONE, .y = (g->h / 2 + side * spot[i][1]) * ONE, .team = s->team, .face = s->team ? 4 : 0 };
    }
    g->faceoffs++;
    g->phase = FACEOFF;
    g->t = g->still = 0;
    g->x = g->ax = g->w * ONE / 2;
    g->y = g->ay = g->elf[0] = g->elf[1] = g->h * ONE / 2;
    g->vx = g->vy = 0;
    g->owner = g->last = -1;
    for (int i = 0; i < 6; i++) { g->tx[i] = g->x; g->ty[i] = g->y; }
}

static void start(void *state, Match *m) {
    Hockey *g = state;
    int n = m->players;
    for (int p = 0; p < MAXP; p++) g->s[p].team = m->team[p]; // red and blue, made by the room
    g->w = n <= 2 ? 188 : n <= 4 ? 210 : n <= 6 ? 276 : 320;
    g->h = n <= 2 ? 120 : n <= 4 ? 138 : n <= 6 ? 168 : 190;
    g->time = TIME;
    face_off(g, m);
    for (int p = 0; p <= MAXP; p++) { g->cam[p][0] = g->x; g->cam[p][1] = g->y; }
}

static void loose(Hockey *g, int vx, int vy) { g->owner = -1; g->vx = vx; g->vy = vy; }

// A was let go: pass to a friend, or shoot. Both are steered a little
static void shoot(Hockey *g, Match *m, int p) {
    Skater *s = &g->s[p];
    int aim = s->face * 32, foe = !s->team, hf = half(g, m, foe) - 5, speed = 850 + s->charge * 18;
    int gx = (foe ? g->w : 0) * ONE, gy = g->h * ONE / 2, turn = 0, at_goal = 0;
    int a = adiff(iatan(gy - hf * ONE - g->y, gx - g->x), aim), b = adiff(iatan(gy + hf * ONE - g->y, gx - g->x), aim);
    if (abs(a) < 64 && abs(b) < 64 && (a < 0) != (b < 0)) at_goal = 1; // the aim is between the posts already
    else {
        int c = abs(a) < abs(b) ? a : b; // the nearest corner of the goal
        if (abs(c) <= 26) { at_goal = 1; turn = c; }
    }
    if (s->charge < TAP && !(at_goal && abs(gx - g->x) < 70 * ONE)) {
        int best = 9999, to = 0;
        for (int q = 0; q < MAXP; q++) {
            const Skater *f = &g->s[q];
            if (!m->here[q] || q == p || f->team != s->team || f->down) continue;
            int d = isqrt(dist2(f->x - g->x, f->y - g->y)), frames = d / 900;
            int c = adiff(iatan(f->y + f->vy * frames - g->y, f->x + f->vx * frames - g->x), aim), v = abs(c) * 2 + d / ONE / 2;
            if (abs(c) <= 40 && v < best) { best = v; to = c; }
        }
        if (best < 9999) { turn = to; speed = 920; }
    }
    loose(g, icos(aim + turn) * speed / 256, isin(aim + turn) * speed / 256);
    g->last = p;
    effect(g, m, s->charge >= FULL ? SPARK : PUFF, g->x, g->y);
    sfx(m, s->charge > 16 ? SFX_SMASH : SFX_PADDLE, p);
    s->no = 16;
    s->charge = 0;
}

static void skate(Hockey *g, Match *m, int p) {
    Skater *s = &g->s[p];
    int b = m->held[p], dx = !!(b & BTN_RIGHT) - !!(b & BTN_LEFT), dy = !!(b & BTN_DOWN) - !!(b & BTN_UP), mine = g->owner == p;
    if (s->no) s->no--;
    if (s->safe) s->safe--;
    if (s->rest && !--s->rest) sfx(m, SFX_SELECT, p);
    if (s->down) { s->down--; dx = dy = 0; }
    else if (s->dash) s->dash--;
    else {
        if (dx || dy) {
            s->face = dy < 0 ? 6 + dx : dy > 0 ? 2 - dx : dx < 0 ? 4 : 0;
            s->steps++;
            if (s->vx * dx + s->vy * dy < -250 && m->tick % 6 == 0) effect(g, m, PUFF, s->x, s->y + 2 * ONE); // braking
        }
        int push = !mine ? 19 : s->charge > TAP ? 12 : 17;
        if (dx && dy) push = push * 181 / 256;
        s->vx += dx * push;
        s->vy += dy * push;
        if ((m->pressed[p] & BTN_B) && !s->rest) { // with the puck it is only a short burst
            int v = mine ? 780 : 1080;
            s->vx = icos(s->face * 32) * v / 256;
            s->vy = isin(s->face * 32) * v / 256;
            s->dash = mine ? 8 : DASH;
            s->hit = mine;
            s->rest = REST;
            effect(g, m, PUFF, s->x, s->y + 2 * ONE);
            sfx(m, SFX_WHOOSH, p);
        }
    }
    s->vx -= s->vx / 24 + (!dx ? (s->vx > 0) - (s->vx < 0) : 0);
    s->vy -= s->vy / 24 + (!dy ? (s->vy > 0) - (s->vy < 0) : 0);
    s->x += s->vx;
    s->y += s->vy;
    if (boards(g, &s->x, &s->y, &s->vx, &s->vy, 7, 90) > 700) { sfx(m, SFX_BUMP, p); effect(g, m, PUFF, s->x, s->y); }
}

// people against people: checks, and nobody stands inside somebody else
static void bump(Hockey *g, Match *m) {
    int px[MAXP] = { 0 }, py[MAXP] = { 0 }, fall[MAXP]; // fall: who knocked them over
    for (int p = 0; p < MAXP; p++) fall[p] = -1;
    for (int p = 0; p < MAXP; p++) for (int q = p + 1; q < MAXP; q++) {
        Skater *a = &g->s[p], *b = &g->s[q];
        if (!m->here[p] || !m->here[q]) continue;
        int dx = b->x - a->x, dy = b->y - a->y;
        int64_t d2 = dist2(dx, dy);
        if (d2 > 15 * 15 * ONE * ONE) continue;
        if (a->team != b->team && g->phase == PLAY) {
            if (a->dash && !a->hit && !b->down && !b->safe) fall[q] = p;
            if (b->dash && !b->hit && !a->down && !a->safe) fall[p] = q;
        }
        if (d2 >= 12 * 12 * ONE * ONE || a->down || b->down) continue;
        int d = isqrt(d2), push;
        if (!d) { dy = ONE; d = ONE; }
        push = (12 * ONE - d) / 3;
        px[p] -= dx * push / d; py[p] -= dy * push / d;
        px[q] += dx * push / d; py[q] += dy * push / d;
    }
    int had = g->owner;
    for (int p = 0; p < MAXP; p++) if (fall[p] >= 0) { px[p] += g->s[fall[p]].vx; py[p] += g->s[fall[p]].vy; g->s[fall[p]].hit = 1; } // fly the way the dash went
    for (int p = 0; p < MAXP; p++) {
        Skater *s = &g->s[p];
        if (!m->here[p]) continue;
        if (fall[p] >= 0) {
            s->vx = px[p] * 3 / 5; s->vy = py[p] * 3 / 5;
            s->down = DOWN; s->safe = DOWN + SAFE; s->charge = s->dash = 0; s->no = DOWN + 6;
            effect(g, m, BONK, s->x, s->y - 6 * ONE);
            sfx(m, SFX_HURT, p);
            sfx(m, SFX_CRASH, fall[p]);
            if (had == p) { loose(g, px[p] * 3 / 4, py[p] * 3 / 4 + rnd(m, 301) - 150); g->last = fall[p]; }
        } else { s->x += px[p]; s->y += py[p]; }
        boards(g, &s->x, &s->y, &s->vx, &s->vy, 7, 90);
    }
}

static void goal(Hockey *g, Match *m, int team) {
    g->goals[team]++;
    g->phase = GOAL;
    g->t = 0;
    g->winner = team;
    g->scorer = g->owner >= 0 ? g->owner : g->last;
    if (g->owner >= 0) loose(g, team ? -300 : 300, 0);
    g->shake = 16;
    for (int p = 0; p < MAXP; p++) { g->s[p].charge = 0; if (m->here[p] && g->s[p].team == team) sfx(m, SFX_RECORD, p); }
    sfx(m, SFX_BELLS, EVERYONE);
}

static void elves(Hockey *g, Match *m) {
    for (int t = 0; t < 2; t++) {
        if (g->kick[t]) g->kick[t]--;
        int hf = half(g, m, t) * ONE, mid = g->h * ONE / 2, x = (t ? g->w - 8 : 8) * ONE, want = clampi(g->y, mid - hf, mid + hf), big = fewer(g, m, t), fast = big ? 90 : 50;
        g->elf[t] += clampi(want - g->elf[t], -fast, fast);
        if (g->phase != PLAY || (g->owner >= 0 && g->s[g->owner].team == t)) continue;
        if (abs(g->x - x) > 7 * ONE || abs(g->y - g->elf[t]) > (big ? 9 : 7) * ONE) continue;
        if (t ? g->vx < -200 && g->owner < 0 : g->vx > 200 && g->owner < 0) continue; // already on its way out
        if (g->owner >= 0) { g->s[g->owner].no = 24; g->s[g->owner].charge = 0; g->last = g->owner; }
        int a = (t ? 128 : 0) + (g->y < g->elf[t] ? -1 : 1) * (14 + rnd(m, 34)); // away from the goal, to the side
        loose(g, icos(a) * 700 / 256, isin(a) * 700 / 256);
        g->kick[t] = 16;
        effect(g, m, SPARK, g->x, g->y);
        sfx(m, SFX_LAND, EVERYONE);
    }
}

static void puck(Hockey *g, Match *m) {
    if (g->owner >= 0 && !m->here[g->owner]) loose(g, 0, 0);
    if (g->owner >= 0) {
        const Skater *s = &g->s[g->owner];
        int ox = g->x, oy = g->y;
        g->x += (s->x + icos(s->face * 32) * 10 - g->x) / 2;
        g->y += (s->y + isin(s->face * 32) * 10 - g->y) / 2;
        g->vx = g->x - ox; g->vy = g->y - oy;
        // the others poke it loose. Being in front of the puck is enough
        int by = -1;
        int64_t near = 9 * 9 * ONE * ONE;
        for (int q = 0; q < MAXP; q++) {
            const Skater *f = &g->s[q];
            if (!m->here[q] || f->team == s->team || f->down || f->no) continue;
            int64_t d = dist2(f->x - g->x, f->y - g->y);
            if (d < near) { near = d; by = q; }
        }
        if (by >= 0) {
            int side = (s->face * 32) + (rnd(m, 2) ? 64 : -64) + rnd(m, 41) - 20;
            g->s[g->owner].no = g->s[by].no = 13;
            g->s[g->owner].charge = 0;
            sfx(m, SFX_PADDLE, by); sfx(m, SFX_PADDLE, g->owner);
            effect(g, m, SPARK, g->x, g->y);
            loose(g, icos(side) * 600 / 256, isin(side) * 600 / 256);
            g->last = by;
        }
    } else {
        g->vx -= g->vx / 56 + (g->vx > 0) - (g->vx < 0);
        g->vy -= g->vy / 56 + (g->vy > 0) - (g->vy < 0);
        g->x += g->vx;
        g->y += g->vy;
    }
    // the goals are holes in the boards. Nobody can skate into their own goal with the puck
    int t = g->x > g->w * ONE / 2, in = abs(g->y - g->h * ONE / 2) < (half(g, m, t) - 1) * ONE;
    if (in && !(g->owner >= 0 && g->s[g->owner].team == t)) {
        if (g->x < -2 * ONE || g->x > (g->w + 2) * ONE) { goal(g, m, !t); return; }
    } else {
        int hard = boards(g, &g->x, &g->y, &g->vx, &g->vy, 3, 200);
        if (hard > 500 && g->owner < 0) { sfx(m, SFX_BOUNCE, EVERYONE); effect(g, m, PUFF, g->x, g->y); }
    }
    if (g->owner >= 0) return;
    // who takes it? The closest one. Two from different teams at the same time: it jumps away
    int best[2] = { -1, -1 }, fast = dist2(g->vx, g->vy) > HARD * HARD;
    int64_t near[2] = { 10 * 10 * ONE * ONE, 10 * 10 * ONE * ONE };
    for (int p = 0; p < MAXP; p++) {
        const Skater *s = &g->s[p];
        if (!m->here[p] || s->down || s->no || (fast && g->last >= 0 && g->s[g->last].team == s->team)) continue;
        int64_t d = dist2(s->x - g->x, s->y - g->y);
        if (d < near[s->team]) { near[s->team] = d; best[s->team] = p; }
    }
    if (best[0] < 0 && best[1] < 0) return;
    if (best[0] >= 0 && best[1] >= 0 && abs(isqrt(near[0]) - isqrt(near[1])) < 2 * ONE) {
        int a = (rnd(m, 2) ? 64 : 192) + rnd(m, 61) - 30;
        loose(g, icos(a) * 640 / 256, isin(a) * 640 / 256);
        for (int i = 0; i < 2; i++) { g->s[best[i]].no = 10; sfx(m, SFX_PADDLE, best[i]); }
        effect(g, m, SPARK, g->x, g->y);
        return;
    }
    int p = best[1] < 0 || (best[0] >= 0 && near[0] < near[1]) ? best[0] : best[1];
    if (fast) { // a hard shot bounces off
        int dx = g->x - g->s[p].x, dy = g->y - g->s[p].y, d = isqrt(dist2(dx, dy)) + 1;
        g->vx = dx * 420 / d; g->vy = dy * 420 / d;
        g->s[p].no = 8;
        g->s[p].vx += (g->s[p].x > g->x ? 1 : -1) * 120;
        sfx(m, SFX_BUMP, EVERYONE);
        effect(g, m, SPARK, g->x, g->y);
        return;
    }
    g->owner = g->last = p;
    g->s[p].charge = 0;
    sfx(m, SFX_CATCH, p);
}

static void step(void *state, Match *m) {
    Hockey *g = state;
    if (!team_size(g, m, 0) || !team_size(g, m, 1)) { // a whole team left: the team that stays wins
        int rest = team_size(g, m, 1) > 0, top = g->goals[0] > g->goals[1] ? g->goals[0] : g->goals[1];
        if (g->goals[rest] <= g->goals[!rest]) g->goals[rest] = top + 1;
        for (int p = 0; p < MAXP; p++) m->score[p] = g->goals[g->s[p].team];
        m->over = 1;
        return;
    }
    g->t++;
    if (g->shake) g->shake--;
    if (g->time > 0 && !(g->extra && g->phase != PLAY)) g->time--;
    if (g->time && g->time <= 5 * 60 && g->time % 60 == 0 && g->phase != GOAL) sfx(m, SFX_COUNTDOWN, EVERYONE);

    if (g->phase == FACEOFF) {
        if (g->t >= (g->faceoffs == 1 ? 1 : g->extra ? 90 : 45)) { g->phase = PLAY; if (g->faceoffs > 1) sfx(m, SFX_GO, EVERYONE); }
    } else for (int p = 0; p < MAXP; p++) if (m->here[p]) skate(g, m, p);
    if (g->phase != FACEOFF) bump(g, m);
    elves(g, m);
    if (g->phase == PLAY) {
        int p = g->owner;
        if (p >= 0 && m->here[p]) {
            Skater *s = &g->s[p];
            if (m->held[p] & BTN_A) { if (s->charge < FULL && ++s->charge == FULL) sfx(m, SFX_PP_CHARGED, p); }
            else if (s->charge) shoot(g, m, p);
        }
        puck(g, m);
    } else if (g->phase == GOAL) { // it slides into the net
        g->vx = g->vx * 7 / 8; g->vy = g->vy * 3 / 4;
        int hf = (half(g, m, !g->winner) - 3) * ONE, mid = g->h * ONE / 2;
        g->x = clampi(g->x + g->vx, -8 * ONE, (g->w + 8) * ONE);
        g->y = clampi(g->y + g->vy, mid - hf, mid + hf);
    }
    for (int i = 5; i > 0; i--) { g->tx[i] = g->tx[i - 1]; g->ty[i] = g->ty[i - 1]; }
    g->tx[0] = g->x; g->ty[0] = g->y;
    for (int p = 0; p <= MAXP; p++) for (int i = 0; i < 2; i++) { // look at me and the puck, but never lose me
        int to = i ? g->y : g->x, at = p < MAXP ? i ? g->s[p].y : g->s[p].x : to, far = (i ? 44 : 76) * ONE;
        g->cam[p][i] += (at + clampi((to - at) / 2, -far, far) - g->cam[p][i]) / 10;
    }
    for (int p = 0; p < MAXP; p++) m->score[p] = g->goals[g->s[p].team];

    if (g->phase == PLAY) { // stuck for 4 seconds somewhere else than in the middle: a new face-off
        if (dist2(g->x - g->ax, g->y - g->ay) > 26 * 26 * ONE * ONE) { g->ax = g->x; g->ay = g->y; g->still = 0; }
        else if (++g->still >= STUCK && (g->owner >= 0 || dist2(g->x - g->w * ONE / 2, g->y - g->h * ONE / 2) > 400 * ONE * ONE)) { sfx(m, SFX_BELLS, EVERYONE); face_off(g, m); }
    }
    if (g->phase == GOAL) {
        if (g->t < 100) return;
        if (g->goals[0] >= GOALS || g->goals[1] >= GOALS || g->extra) { m->over = 1; return; }
        if (g->time) { face_off(g, m); return; }
    }
    if (g->time) return;
    if (g->extra || g->goals[0] != g->goals[1]) { m->over = 1; return; }
    g->extra = 1;
    g->time = EXTRA;
    face_off(g, m);
    sfx(m, SFX_BELLS, EVERYONE);
}

// ---- the picture
static const uint16_t color[2] = { RGB(232, 48, 48), RGB(56, 112, 232) }, dark[2] = { RGB(144, 16, 32), RGB(24, 56, 144) };
static const uint16_t party[5] = { RGB(248, 224, 48), RGB(232, 48, 48), RGB(64, 120, 240), RGB(48, 168, 72), RGB(248, 128, 192) };
#define OUTLINE RGB(40, 40, 72)

static void round_rect(int x, int y, int w, int h, int r, int c) {
    rect(x + r, y, w - 2 * r, h, c);
    rect(x, y + r, w, h - 2 * r, c);
    for (int i = 0; i < 4; i++) disc(i & 1 ? x + w - 1 - r : x + r, i & 2 ? y + h - 1 - r : y + r, r, r, c);
}

static void draw_rink(const Hockey *g, const Match *m, int x, int y) {
    int w = g->w, h = g->h, mx = x + w / 2, my = y + h / 2;
    fill(RGB(232, 240, 248));
    for (int i = 0; i < 60; i++) { // little marks in the snow, all around
        int sx = x - 30 + i * 67 % (w + 60), sy = y - 30 + i * 41 % (h + 60);
        rect(sx, sy, 3, 1, RGB(192, 212, 240));
    }
    round_rect(x - 8, y - 7, w + 16, h + 18, R + 8, RGB(160, 188, 228)); // the snow bank and its shadow
    round_rect(x - 8, y - 8, w + 16, h + 16, R + 8, RGB(248, 248, 248));
    round_rect(x - 4, y - 4, w + 8, h + 8, R + 4, OUTLINE);
    round_rect(x - 3, y - 3, w + 6, h + 6, R + 3, RGB(168, 104, 48));
    round_rect(x - 1, y - 1, w + 2, h + 2, R + 1, OUTLINE);
    round_rect(x, y, w, h, R, RGB(200, 228, 248));
    for (int i = 0; i < 9; i++) { // scratches and shine
        int sx = x + 26 + i * 83 % (w - 60), sy = y + 14 + i * 47 % (h - 34);
        line(sx, sy + 8, sx + 8, sy, RGB(232, 244, 248));
        line(sx + 3, sy + 9, sx + 9, sy + 3, RGB(232, 244, 248));
    }
    for (int i = -1; i < 2; i += 2) rect(mx + i * w / 6 - 1, y, 2, h, RGB(136, 168, 240));
    rect(mx - 1, y, 2, h, RGB(240, 136, 136));
    ellipse(mx, my, 24, 20, RGB(240, 136, 136));
    ellipse(mx, my, 23, 19, RGB(240, 136, 136));
    disc(mx, my, 3, 2, RGB(240, 136, 136));
    for (int t = 0; t < 2; t++) {
        int hf = half(g, m, t), gx = t ? x + w : x - 14, post = t ? x + w - 1 : x - 3;
        int lit = g->phase == GOAL && g->winner != t;
        for (int k = 20; k >= 18; k -= 2) for (int i = 0; i < k; i++) { // the crease: the edge, then the inside
            int c = isqrt(k * k - i * i) * (hf + k - 13) / k;
            rect(t ? x + w - 1 - i : x + i, my - c, 1, 2 * c + 1, k > 18 ? color[t] : RGB(160, 204, 248));
        }
        rect(gx - 1, my - hf - 3, 16, 2 * hf + 7, OUTLINE);
        rect(gx, my - hf - 2, 14, 2 * hf + 5, color[t]);
        rect(t ? gx : gx + 2, my - hf, 12, 2 * hf + 1, lit && g->t / 6 % 2 ? RGB(248, 232, 120) : RGB(240, 244, 248));
        for (int i = -hf + 3; i < hf; i += 5) rect(t ? gx : gx + 2, my + i, 12, 1, RGB(176, 184, 200));
        for (int i = 3; i < 12; i += 4) rect(t ? gx + i : gx + 2 + i - 2, my - hf, 1, 2 * hf + 1, RGB(176, 184, 200));
        rect(post, my - hf, 4, 1, color[t]); rect(post, my + hf, 4, 1, color[t]);
        for (int i = -1; i < 2; i += 2) { disc(t ? x + w : x - 1, my + i * (hf + 1), 3, 3, OUTLINE); disc(t ? x + w : x - 1, my + i * (hf + 1), 2, 2, color[t]); }
    }
    for (int i = 0, n = (w - 2 * R) / 16; i <= n; i++) { // a string of lights on the top board
        int on = g->phase == GOAL ? (i + g->t / 5) % 2 : (i + m->tick / 30) % 3 > 0;
        int c = party[i % 5], bx = x + R + i * (w - 2 * R) / n;
        disc(bx, y - 3, 2, 2, OUTLINE);
        rect(bx - 1, y - 4, 3, 3, c);
        if (on) rect(bx - 1, y - 4, 2, 1, RGB(248, 248, 248)); else shade(bx - 1, y - 4, 3, 3, OUTLINE, 14);
    }
    if (g->w <= 188) { // the small rink has room for some trees
        static const int16_t at[8][3] = { { -28, -8, 0 }, { 216, -8, 1 }, { -30, 124, 1 }, { 218, 124, 0 }, { -34, 20, 5 }, { 222, 22, 4 }, { -32, 94, 4 }, { 220, 94, 5 } };
        for (int i = 0; i < 8; i++) sprite(&art_obstacles, at[i][2], x + at[i][0] + (i & 1 ? -5 : 5), y + at[i][1], i & 1);
    }
}

static void draw_skater(const Hockey *g, const Match *m, int p, int x, int y, int me) {
    static const char *const red_hat[] = { "....ww..", "..kkww..", ".kRRRrk.", "kRRRRRrk", "kwwwwwwk" }, *const blue_hat[] = { "...kk...", "..kYYk..", ".kBBBbk.", "kBBBBBbk", "kYYYYYYk" };
    const Skater *s = &g->s[p];
    int cheer = g->phase == GOAL && s->team == g->winner && !s->down, hop = cheer ? abs(isin(g->t * 6)) / 40 : 0;
    int dx = icos(s->face * 32), dy = isin(s->face * 32), flip = s->face > 2 && s->face < 6, t = s->team;
    int f = s->face == 2 ? MINI_DOWN : s->face == 6 ? MINI_UP : MINI_SIDE;
    disc(x, y + 1, 10, 5, dark[t]); // a ring in the team's color: red has white stripes
    disc(x, y, 10, 5, color[t]);
    if (!t) for (int i = 0; i < 6; i++) { int a = i * 43 + 10, rx = x + icos(a) * 9 / 256, ry = y + isin(a) * 4 / 256; rect(rx - 1, ry - 1, 3, 2, RGB(248, 248, 248)); }
    disc(x, y, 7, 3, p == me ? RGB(248, 224, 48) : RGB(168, 200, 232));
    if (s->down) f = s->down > DOWN - 8 ? MINI_HIT : MINI_LYING;
    else if (cheer) f = MINI_CHEER;
    else if (m->held[p] & 15) f += walk_frame(s->steps);
    if (s->dash && !s->hit) sprite_flat(&art_mini[m->who[p]], f, x - dx / 32, y - 6 - dy / 32, flip, RGB(144, 184, 232));
    int stick = !s->down && !cheer, hx = x + dx / 64, hy = y - 3 + dy / 100, tx = x + dx * 9 / 256, ty = y + dy * 9 / 256;
    if (g->owner == p && s->charge) { tx = x - dx * 9 / 256; ty = y - 6 - dy * 6 / 256; } // pulled back to shoot
    int behind = s->face > 4 || (g->owner == p && s->charge && s->face < 4);
    for (int i = 0; i < 2; i++) {
        if (i == behind) {
            sprite(&art_mini[m->who[p]], f, x, y - 6 - hop, flip);
        } else if (stick) {
            line(hx, hy + 1, tx, ty + 1, RGB(80, 40, 16)); line(hx, hy, tx, ty, RGB(208, 152, 88));
            rect(tx - 1, ty, 3, 2, OUTLINE);
        }
    }
    if (f != MINI_LYING) art(t ? blue_hat : red_hat, 5, x, y - 14 - hop, flip);
    if (s->down && f == MINI_LYING) for (int i = 0; i < 3; i++) { int a = m->tick * 5 + i * 85; rect(x + icos(a) * 8 / 256, y - 13 + isin(a) * 3 / 256, 2, 2, RGB(248, 200, 32)); }
    if (p == me) {
        sprite(&art_arrow, m->tick / 16 & 1, x, y - 24 - hop, 0);
        if (s->rest) { rect(x - 9, y + 7, 18, 4, OUTLINE); rect(x - 8, y + 8, 16 * (REST - s->rest) / REST, 2, RGB(96, 224, 240)); } // the dash fills up
    }
    if (s->charge > 4) {
        int by = p == me ? y - 35 : y - 23;
        rect(x - 10, by, 20, 5, OUTLINE);
        rect(x - 9, by + 1, 18 * s->charge / FULL, 3, s->charge < FULL ? RGB(248, 200, 32) : m->tick / 4 % 2 ? RGB(248, 248, 248) : RGB(232, 48, 48));
    }
}

static void draw_elf(const Hockey *g, const Match *m, int t, int x, int y) {
    static const char *const red[] = {
        "......kk......", ".....kwwk.....", "....kRRRRk....", "...kRRRRRRk...", "...kwwwwwwk...", ".kkkTTTTTTkkk.", ".kTTTkTTkTTTk.", "..kkTTTTTTkk..", "...kTTRRTTk...",
        "..kRkTTTTkRk..", ".kRRRwwwwRRRk.", "kttkRRRRRRkttk", "kttkRkYYkRkttk", ".kkkRRRRRRkkk.", "...krrkkrrk...", "...kkk..kkk..." };
    static const char *const blue[] = {
        "......kk......", ".....kYYk.....", "....kBBBBk....", "...kBBBBBBk...", "...kYYYYYYk...", ".kkkTTTTTTkkk.", ".kTTTkTTkTTTk.", "..kkTTTTTTkk..", "...kTTRRTTk...",
        "..kBkTTTTkBk..", ".kBBBYYYYBBBk.", "kttkBBBBBBkttk", "kttkBkYYkBkttk", ".kkkBBBBBBkkk.", "...kbbkkbbk...", "...kkk..kkk..." };
    disc(x, y, 8, 3, RGB(128, 164, 212));
    if (fewer(g, m, t)) for (int i = -1; i < 2; i += 2) { rect(x + i * 8 - 3, y - 11, 6, 13, OUTLINE); rect(x + i * 8 - 2, y - 10, 4, 11, RGB(248, 224, 48)); rect(x + i * 8 - 2, y - 5, 4, 1, RGB(192, 136, 16)); } // the better elf has pads
    art(t ? blue : red, 16, x, y - 6 - (g->kick[t] ? isin(g->kick[t] * 8) / 50 : 0), t);
}

static void draw_puck(const Hockey *g, const Match *m, int x, int y) {
    if (g->owner < 0 && g->phase == PLAY && dist2(g->vx, g->vy) < 300 * 300) ellipse(x, y, 7 + m->tick / 8 % 3, 5 + m->tick / 8 % 3, RGB(248, 144, 32)); // here it is!
    disc(x, y + 1, 4, 3, RGB(248, 248, 248));
    disc(x, y, 4, 3, RGB(248, 248, 248));
    disc(x, y + 1, 3, 2, RGB(16, 16, 24));
    disc(x, y, 3, 2, RGB(56, 56, 80));
    rect(x - 1, y - 1, 2, 1, RGB(176, 184, 200));
}

static void draw(const void *state, const Match *m, int me) {
    const Hockey *g = state;
    char t[40];
    int c = me >= 0 ? me : MAXP, x = (GW - g->w) / 2, y = 16 + (GH - 14 - g->h) / 2;
    if (g->w > GW - 30) { // a big rink: the camera follows, but stays at the rink
        x = clampi(120 - g->cam[c][0] / ONE, GW - g->w - 18, 18);
        y = clampi(97 - g->cam[c][1] / ONE, GH - g->h - 14, 36);
    }
    if (g->shake) { x += (g->shake / 2 % 2 * 2 - 1) * (g->shake / 6); y += g->shake / 3 % 2; }
    draw_rink(g, m, x, y);
    int px = x + g->x / ONE, py = y + g->y / ONE;

    if (g->phase == FACEOFF && me >= 0) { // this way!
        int team = g->s[me].team, s = team ? -1 : 1;
        for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) {
            int ax = x + g->w / 2 + s * (g->w / 5 + i * 11 + m->tick / 6 % 4), ay = y + g->h / 2;
            line(ax + s * k, ay - 8, ax + s * (k + 8), ay, color[team]); line(ax + s * k, ay + 8, ax + s * (k + 8), ay, color[team]);
        }
    }
    if (g->owner < 0 && dist2(g->vx, g->vy) > 500 * 500)
        for (int i = 5; i > 0; i--) disc(x + g->tx[i] / ONE, y + g->ty[i] / ONE, 3 - i / 2, 2 - i / 3, dist2(g->vx, g->vy) > HARD * HARD ? RGB(248, 168, 64) : RGB(144, 180, 224));

    // everyone from back to front: 0-9 people, 10 and 11 the elves, 12 the puck
    int who[13], at[13], n = 0;
    for (int i = 0; i < 13; i++) {
        if (i < MAXP && !m->here[i]) continue;
        int v = i < MAXP ? g->s[i].y : i < 12 ? g->elf[i - 10] : g->y, k = n++;
        for (; k > 0 && at[k - 1] > v; k--) { at[k] = at[k - 1]; who[k] = who[k - 1]; }
        at[k] = v; who[k] = i;
    }
    for (int i = 0; i < n; i++) {
        int p = who[i];
        if (p < MAXP) draw_skater(g, m, p, x + g->s[p].x / ONE, y + g->s[p].y / ONE, me);
        else if (p < 12) draw_elf(g, m, p - 10, x + (p == 11 ? g->w - 8 : 8), y + at[i] / ONE);
        else draw_puck(g, m, px, py);
    }
    for (int i = 0; i < 12; i++) {
        const Fx *f = &g->fx[i];
        int age = m->tick - f->t, fx = x + f->x, fy = y + f->y;
        if (!f->kind || age < 0 || age >= 18) continue;
        if (f->kind == PUFF) sprite(&art_puff, age / 6, fx, fy - age / 4, 0);
        else if (f->kind == BONK) { sprite(&art_splat, age / 6, fx, fy, 0); text(fx, fy - 12 - age / 3, "Bonk!", RED); }
        else for (int a = 0; a < 256; a += 43) { int d = 4 + age; if (age < 10) rect(fx + icos(a) * d / 256, fy + isin(a) * d / 256, 2, 2, age < 5 ? RGB(248, 248, 248) : RGB(248, 200, 32)); }
    }
    // the puck is outside the picture: an arrow
    if (px < 0 || px >= GW || py < 16 || py >= GH) {
        int ax = clampi(px, 12, GW - 13), ay = clampi(py, 28, GH - 13), a = iatan(py - ay, px - ax), k = m->tick / 8 % 2;
        for (int i = 0; i < 9; i++) { int b = 8 - i, sx = ax + icos(a) * (i + 3 + k) / 256, sy = ay + isin(a) * (i + 3 + k) / 256; disc(sx, sy, b / 2 + 1, b / 2 + 1, OUTLINE); }
        for (int i = 0; i < 7; i++) { int b = 7 - i, sx = ax + icos(a) * (i + 3 + k) / 256, sy = ay + isin(a) * (i + 3 + k) / 256; disc(sx, sy, b / 2, b / 2, RGB(248, 144, 32)); }
        disc(ax, ay, 6, 5, RGB(248, 248, 248)); disc(ax, ay, 4, 3, RGB(16, 16, 24));
    }

    // the top bar
    rect(0, 0, GW, 15, OUTLINE);
    for (int i = 0; i < 2; i++) {
        int bx = i ? GW - 88 : 0, mine = me >= 0 && g->s[me].team == i;
        rect(bx, 0, 88, 14, dark[i]);
        rect(bx, 0, 88, 2, color[i]);
        text(i ? GW - 78 : 78, 7, (snprintf(t, sizeof t, "%d", g->goals[i]), t), g->phase == GOAL && g->winner == i && g->t / 8 % 2 ? YELLOW : WHITE);
        strcpy(t, i ? "Blue" : "Red");
        if (mine) strcat(t, " (you)");
        text(i ? GW - 34 : 34, 7, t, mine ? YELLOW : WHITE);
    }
    int sec = (g->time + 59) / 60;
    snprintf(t, sizeof t, "%d:%02d", sec / 60, sec % 60);
    text(120, 7, t, g->extra || sec <= 10 ? RED : WHITE);

    if (g->phase == GOAL) {
        int side = g->winner, up = g->t < 8 ? (8 - g->t) * 5 : 0;
        for (int i = 0; i < 44; i++) { // confetti
            int sx = (i * 59 + isin(g->t * 3 + i * 40) / 40) % GW, sy = 16 + g->t * (3 + i % 3) / 2 - i * 37 % 90;
            if (sy > 15) rect(sx, sy, 2 + i % 2, 2 + (g->t / 6 + i) % 2, party[i % 5]);
        }
        text_big(120, 62 - up, "Goal!", side ? BLUE : RED, 3);
        if (g->scorer >= 0) {
            snprintf(t, sizeof t, g->s[g->scorer].team == side ? "%s scores!" : "Oops, %s!", names[m->who[g->scorer]]);
            int w = text_width(t) + 12;
            rect(120 - w / 2, 84, w, 16, OUTLINE);
            text(120, 92, t, YELLOW);
        }
    } else if (g->phase == FACEOFF && g->faceoffs > 1) {
        const char *say = g->extra ? "Next goal wins!" : "Face-off!";
        int w = text_width(say) + 12;
        rect(120 - w / 2, 40, w, 16, OUTLINE);
        text(120, 48, say, YELLOW);
    } else if (g->phase == FACEOFF && me >= 0) {
        rect(40, 23, 160, 16, dark[g->s[me].team]);
        text(120, 31, g->s[me].team ? "You are blue: go left!" : "You are red: go right!", WHITE);
    }
}

const GameDef game_hockey = { "Ice Hockey", "Two teams: shoot the puck in!", { "A: Tap to pass, hold to shoot", "B: Dash and knock them over", "First to 5 goals, or 90 seconds" },
                              10, 0, SONG_SLED, GAME(Hockey), start, step, draw, TEAMS_ALWAYS };
