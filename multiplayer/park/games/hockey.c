// Ice Hockey: two teams on a frozen pond, red shoots to the right and blue to the left. 90 seconds, or first to 5.
// Touch the puck to take it; for half a second nobody can poke it loose, only a dash. A: a tap passes, hold and let go for a hard shot. B: a dash that knocks the others over and
// the puck loose. A tie goes on until the next goal, at most 30 seconds, while the goals get wider and wider.
// An elf stands in each goal. Fair teams: the smaller team's elf is bigger and faster, and the bigger team's goal a bit wider.
#include "../park.h"

enum { R = 24, GOALS = 5, TIME = 90 * 60, EXTRA = 30 * 60, STUCK = 240 };  // R: the round corners, in pixels
enum { FULL = 45, TAP = 18, HARD = 1150, DASH = 14, REST = 80, DOWN = 32, SAFE = 60, KEEP = 30 };
// HARD: a puck this fast can't be caught. TAP: holding A this long is a shot, shorter is a pass. KEEP: nobody pokes a puck you just took
enum { FACEOFF, PLAY, GOAL };
enum { PUFF = 1, BONK, SPARK };
typedef struct {
    int32_t x, y, vx, vy;
    uint8_t face;     // face: 0 right, 2 down, 4 left, 6 up
    uint8_t charge, dash, rest, down, safe, no; // frames; no: can't take the puck
    uint8_t hit, steps;     // hit: this dash already hit someone
} Skater;
typedef struct { int32_t t, x, y, kind; } Fx;
typedef struct {
    int32_t w, h, phase, t, time, extra; // time: frames left
    int32_t goals[2], faceoffs;
    int32_t x, y, vx, vy;                // the puck
    int32_t owner, last, scorer, winner, since; // owner: who has it (since when), last: who had it, winner: team of the last goal
    int32_t ax, ay, still;               // where the puck was, to see if it is stuck
    int32_t elf[2], kick[2];             // the goalies: y, and frames since a save
    int32_t tx[6], ty[6], shake, next_fx[2];
    int32_t cam[MAXP + 1][2];            // what everyone looks at on a big rink. The last one is for who only watches
    Skater s[MAXP];
    Fx fx[20];                           // the last 8 are only for puffs, so that they never wipe out a bonk
} Hockey;

static int fewer(const Match *m, int team) { return team_count(m, team) < team_count(m, !team); }
// half the goal's height in pixels
static int half(const Hockey *g, const Match *m, int team) {
    int more = team_count(m, team) - team_count(m, !team), v = (g->h < 130 ? 18 : g->h < 150 ? 20 : g->h < 180 ? 23 : 26) + (more > 0 ? 2 * more : 0);
    if (more > 0 && team_count(m, !team) == 1) v += 4; // two against one
    if (g->extra) v += (EXTRA - g->time) / 30;
    return clampi(v, 0, g->h / 2 - R - 2);
}
static int adiff(int a, int b) { return (int)((unsigned)(a - b + 128) & 255) - 128; }
static int64_t dist2(int dx, int dy) { return (int64_t)dx * dx + (int64_t)dy * dy; }

static void effect(Hockey *g, const Match *m, int kind, int x, int y) {
    int puff = kind == PUFF, i = g->next_fx[puff]++ % (puff ? 8 : 12);
    g->fx[puff * 12 + i] = (Fx){ m->tick, x / ONE, y / ONE, kind };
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
        int side = m->team[p] ? 1 : -1, i = (n[m->team[p]]++ + g->faceoffs) % team_count(m, m->team[p]) % 5; // someone else in front each time
        *s = (Skater){ .x = (g->w / 2 + side * (spot[i][0] < g->w / 2 - 16 ? spot[i][0] : g->w / 2 - 16)) * ONE, .y = (g->h / 2 + side * spot[i][1]) * ONE, .face = m->team[p] ? 4 : 0 };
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
    int aim = s->face * 32, foe = !m->team[p], hf = half(g, m, foe) - 5, speed = s->charge < TAP ? 920 : 850 + s->charge * 18;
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
            if (!m->here[q] || q == p || m->team[q] != m->team[p] || f->down) continue;
            int d = isqrt(dist2(f->x - g->x, f->y - g->y)), frames = d / 900;
            int c = adiff(iatan(f->y + f->vy * frames - g->y, f->x + f->vx * frames - g->x), aim), v = abs(c) * 2 + d / ONE / 2;
            if (abs(c) <= 40 && v < best) { best = v; to = c; }
        }
        if (best < 9999) turn = to;
    }
    loose(g, icos(aim + turn) * speed / 256, isin(aim + turn) * speed / 256);
    g->last = p;
    effect(g, m, s->charge >= FULL ? SPARK : PUFF, g->x, g->y);
    sfx(m, s->charge < TAP ? SFX_PUCK : SFX_SMASH, p);
    s->no = 16;
    s->charge = 0;
}

static void skate(Hockey *g, Match *m, int p) {
    Skater *s = &g->s[p];
    int b = m->held[p], dx = !!(b & BTN_RIGHT) - !!(b & BTN_LEFT), dy = !!(b & BTN_DOWN) - !!(b & BTN_UP), mine = g->owner == p;
    if (s->no) s->no--;
    if (s->safe) s->safe--;
    if (s->rest) s->rest--;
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
        if (m->team[p] != m->team[q] && g->phase == PLAY) {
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
            sfx(m, SFX_BODYCHECK, p);
            sfx(m, SFX_BODYCHECK, fall[p]);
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
    for (int p = 0; p < MAXP; p++) { g->s[p].charge = 0; if (m->here[p]) sfx(m, m->team[p] == team ? SFX_CHEER : SFX_AWW, p); }
    sfx(m, SFX_GOAL, EVERYONE);
}

static void elves(Hockey *g, Match *m) {
    for (int t = 0; t < 2; t++) {
        if (g->kick[t]) g->kick[t]--;
        int hf = half(g, m, t) * ONE, mid = g->h * ONE / 2, x = (t ? g->w - 8 : 8) * ONE, want = clampi(g->y, mid - hf, mid + hf), big = fewer(m, t), fast = big ? 90 : 50;
        g->elf[t] += clampi(want - g->elf[t], -fast, fast);
        if (g->phase != PLAY || (g->owner >= 0 && m->team[g->owner] == t)) continue;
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
            if (!m->here[q] || m->team[q] == m->team[g->owner] || f->down || f->no || m->tick - g->since < KEEP) continue;
            int64_t d = dist2(f->x - g->x, f->y - g->y);
            if (d < near) { near = d; by = q; }
        }
        if (by >= 0) {
            int side = (s->face * 32) + (rnd(m, 2) ? 64 : -64) + rnd(m, 41) - 20;
            g->s[g->owner].no = g->s[by].no = 13;
            g->s[g->owner].charge = 0;
            sfx(m, SFX_PUCK, by); sfx(m, SFX_PUCK, g->owner);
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
    if (in && !(g->owner >= 0 && m->team[g->owner] == t)) {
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
        if (!m->here[p] || s->down || s->no || (fast && g->last >= 0 && m->team[g->last] == m->team[p])) continue;
        int64_t d = dist2(s->x - g->x, s->y - g->y);
        if (d < near[m->team[p]]) { near[m->team[p]] = d; best[m->team[p]] = p; }
    }
    if (best[0] < 0 && best[1] < 0) return;
    if (best[0] >= 0 && best[1] >= 0 && abs(isqrt(near[0]) - isqrt(near[1])) < 2 * ONE) {
        int a = (rnd(m, 2) ? 64 : 192) + rnd(m, 61) - 30;
        loose(g, icos(a) * 640 / 256, isin(a) * 640 / 256);
        for (int i = 0; i < 2; i++) { g->s[best[i]].no = 10; sfx(m, SFX_PUCK, best[i]); }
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
    g->since = m->tick;
    g->s[p].charge = 0;
    sfx(m, SFX_CATCH, p);
}

static void step(void *state, Match *m) {
    Hockey *g = state;
    if (!team_count(m, 0) || !team_count(m, 1)) { // a whole team left: the team that stays wins
        int rest = team_count(m, 1) > 0, top = g->goals[0] > g->goals[1] ? g->goals[0] : g->goals[1];
        if (g->goals[rest] <= g->goals[!rest]) g->goals[rest] = top + 1;
        for (int p = 0; p < MAXP; p++) m->score[p] = g->goals[m->team[p]];
        m->over = 1;
        return;
    }
    g->t++;
    if (g->shake) g->shake--;
    if (g->time > 0 && !(g->extra && g->phase != PLAY)) g->time--;
    if (g->time && g->time <= 5 * 60 && g->time % 60 == 0 && g->phase != GOAL) sfx(m, SFX_COUNTDOWN, EVERYONE);

    if (g->phase == FACEOFF) {
        if (g->t >= (g->faceoffs == 1 ? 1 : g->extra ? 90 : 45)) { g->phase = PLAY; if (g->faceoffs > 1) sfx(m, SFX_WHISTLE, EVERYONE); }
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
    for (int p = 0; p < MAXP; p++) m->score[p] = g->goals[m->team[p]];

    if (g->phase == PLAY) { // stuck for 4 seconds somewhere else than in the middle: a new face-off
        if (dist2(g->x - g->ax, g->y - g->ay) > 26 * 26 * ONE * ONE) { g->ax = g->x; g->ay = g->y; g->still = 0; }
        else if (++g->still >= STUCK && (g->owner >= 0 || dist2(g->x - g->w * ONE / 2, g->y - g->h * ONE / 2) > 400 * ONE * ONE)) { sfx(m, SFX_WHISTLE, EVERYONE); face_off(g, m); }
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
    sfx(m, SFX_WHISTLE, EVERYONE);
}

// ---- the picture
static const Match both = { .teams = 1, .team = { 0, 1 } }; // to ask for the colors of the teams themselves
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
            rect(t ? x + w - 1 - i : x + i, my - c, 1, 2 * c + 1, k > 18 ? color_of(&both, t) : RGB(160, 204, 248));
        }
        rect(gx - 1, my - hf - 3, 16, 2 * hf + 7, OUTLINE);
        rect(gx, my - hf - 2, 14, 2 * hf + 5, color_of(&both, t));
        rect(t ? gx : gx + 2, my - hf, 12, 2 * hf + 1, lit && g->t / 6 % 2 ? RGB(248, 232, 120) : RGB(240, 244, 248));
        for (int i = -hf + 3; i < hf; i += 5) rect(t ? gx : gx + 2, my + i, 12, 1, RGB(176, 184, 200));
        for (int i = 3; i < 12; i += 4) rect(t ? gx + i : gx + 2 + i - 2, my - hf, 1, 2 * hf + 1, RGB(176, 184, 200));
        rect(post, my - hf, 4, 1, color_of(&both, t)); rect(post, my + hf, 4, 1, color_of(&both, t));
        for (int i = -1; i < 2; i += 2) { disc(t ? x + w : x - 1, my + i * (hf + 1), 3, 3, OUTLINE); disc(t ? x + w : x - 1, my + i * (hf + 1), 2, 2, color_of(&both, t)); }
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

static void draw_ring(const Match *m, int p, int x, int y, int me) {
    int t = m->team[p];
    disc(x, y + 1, 10, 5, shade_of(m, p)); // a ring in the team's color: red has white stripes
    disc(x, y, 10, 5, color_of(m, p));
    if (!t) for (int i = 0; i < 6; i++) { int a = i * 43 + 10, rx = x + icos(a) * 9 / 256, ry = y + isin(a) * 4 / 256; rect(rx - 1, ry - 1, 3, 2, RGB(248, 248, 248)); }
    disc(x, y, 7, 3, p == me ? RGB(248, 224, 48) : RGB(168, 200, 232));
}
// ghost: only the trail of a dash, which goes under everybody
static void draw_skater(const Hockey *g, const Match *m, int p, int x, int y, int me, int ghost) {
    static const char *const red_hat[] = { "....ww..", "..kkww..", ".kRRRrk.", "kRRRRRrk", "kwwwwwwk" }, *const blue_hat[] = { "...kk...", "..kYYk..", ".kBBBbk.", "kBBBBBbk", "kYYYYYYk" };
    const Skater *s = &g->s[p];
    int cheer = g->phase == GOAL && m->team[p] == g->winner && !s->down, hop = cheer ? abs(isin(g->t * 6)) / 40 : 0;
    int dx = icos(s->face * 32), dy = isin(s->face * 32), flip = s->face > 2 && s->face < 6, t = m->team[p];
    int f = s->face == 2 ? MINI_DOWN : s->face == 6 ? MINI_UP : MINI_SIDE;
    if (s->down) f = s->down > DOWN - 8 ? MINI_HIT : MINI_LYING;
    else if (cheer) f = MINI_CHEER;
    else if (m->held[p] & 15) f += walk_frame(s->steps);
    if (ghost) { if (s->dash && !s->hit) sprite_flat(&art_mini[m->who[p]], f, x - dx / 32, y - 6 - dy / 32, flip, RGB(144, 184, 232)); return; }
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
    if (p == me && s->rest) { rect(x - 9, y + 7, 18, 4, OUTLINE); rect(x - 8, y + 8, 16 * (REST - s->rest) / REST, 2, RGB(96, 224, 240)); } // the dash fills up. Not over the face of who is in front
    if (s->down && f == MINI_LYING) for (int i = 0; i < 3; i++) { int a = m->tick * 5 + i * 85; rect(x + icos(a) * 8 / 256, y - 13 + isin(a) * 3 / 256, 2, 2, RGB(248, 200, 32)); }
}

// on top of everybody, so that you find yourself in a crowd
static void draw_marks(const Hockey *g, const Match *m, int p, int x, int y, int me) {
    const Skater *s = &g->s[p];
    if (p == me) {
        int ay = y - 24 - (g->phase == GOAL && m->team[p] == g->winner && !s->down ? abs(isin(g->t * 6)) / 40 : 0);
        sprite(&art_arrow, m->tick / 16 & 1, x, ay < 20 ? 20 : ay, 0); // never behind the top bar
    }
    if (s->charge >= TAP) { // a bar means: this will be a shot
        int by = p == me ? y - 35 : y - 23;
        if (by < 17) by = p == me ? y + 12 : 17; // not behind the top bar: yours goes under you
        rect(x - 10, by, 20, 5, OUTLINE);
        rect(x - 9, by + 1, 2 + 16 * (s->charge - TAP) / (FULL - TAP), 3, s->charge < FULL ? RGB(248, 200, 32) : m->tick / 4 % 2 ? RGB(248, 248, 248) : RGB(232, 48, 48));
    }
}

static void draw_elf(const Hockey *g, const Match *m, int t, int x, int y) {
    static const char *const red[] = {
        "......kk......", ".....kwwk.....", "....kRRRRk....", "...kRRRRRRk...", "...kwwwwwwk...", ".kkkTTTTTTkkk.", ".kTTTkTTkTTTk.", "..kkTTTTTTkk..", "...kTTRRTTk...",
        "..kRkTTTTkRk..", ".kRRRwwwwRRRk.", "kttkRRRRRRkttk", "kttkRkYYkRkttk", ".kkkRRRRRRkkk.", "...krrkkrrk...", "...kkk..kkk..." };
    static const char *const blue[] = {
        "......kk......", ".....kYYk.....", "....kBBBBk....", "...kBBBBBBk...", "...kYYYYYYk...", ".kkkTTTTTTkkk.", ".kTTTkTTkTTTk.", "..kkTTTTTTkk..", "...kTTRRTTk...",
        "..kBkTTTTkBk..", ".kBBBYYYYBBBk.", "kttkBBBBBBkttk", "kttkBkYYkBkttk", ".kkkBBBBBBkkk.", "...kbbkkbbk...", "...kkk..kkk..." };
    if (fewer(m, t)) for (int i = -1; i < 2; i += 2) { rect(x + i * 8 - 3, y - 11, 6, 13, OUTLINE); rect(x + i * 8 - 2, y - 10, 4, 11, RGB(248, 224, 48)); rect(x + i * 8 - 2, y - 5, 4, 1, RGB(192, 136, 16)); } // the better elf has pads
    art(t ? blue : red, 16, x, y - 6 - (g->kick[t] ? isin(g->kick[t] * 8) / 50 : 0), t);
}

static void draw_puck(int x, int y) {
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
        int team = m->team[me], s = team ? -1 : 1;
        for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) {
            int ax = x + g->w / 2 + s * (g->w / 5 + i * 11 + m->tick / 6 % 4), ay = y + g->h / 2;
            line(ax + s * k, ay - 8, ax + s * (k + 8), ay, color_of(&both, team)); line(ax + s * k, ay + 8, ax + s * (k + 8), ay, color_of(&both, team));
        }
    }
    if (g->owner < 0 && dist2(g->vx, g->vy) > 500 * 500)
        for (int i = 5; i > 0; i--) disc(x + g->tx[i] / ONE, y + g->ty[i] / ONE, 3 - i / 2, 2 - i / 3, dist2(g->vx, g->vy) > HARD * HARD ? RGB(248, 168, 64) : RGB(144, 180, 224));

    // Who skates up has the puck beside them, not behind their back
    int dx = 0, dy = 0, deep = g->y, hidden = 0;
    if (g->owner >= 0) {
        int f = g->s[g->owner].face;
        if (f == 6) { dx = 10; dy = 5; } else if (f == 5 || f == 7) { dx = f == 5 ? -5 : 5; dy = 5; }
        if (deep < g->s[g->owner].y) deep = g->s[g->owner].y;
    }
    // the rings and shadows on the ice, then the trails, then everyone from back to front: 0-9 people, 10 and 11 the elves, 12 the puck
    int who[13], at[13], n = 0;
    for (int i = 0; i < 13; i++) {
        if (i < MAXP && !m->here[i]) continue;
        int v = i < MAXP ? g->s[i].y : i < 12 ? g->elf[i - 10] : deep, k = n++;
        for (; k > 0 && at[k - 1] > v; k--) { at[k] = at[k - 1]; who[k] = who[k - 1]; }
        at[k] = v; who[k] = i;
        if (i < 12 && v > deep && v / ONE - (py + dy - y) < 16 && abs((i < MAXP ? g->s[i].x / ONE : i == 11 ? g->w - 8 : 8) - (px + dx - x)) < 9) hidden = 1;
    }
    for (int i = 0; i < 2; i++) disc(x + (i ? g->w - 8 : 8), y + g->elf[i] / ONE, 8, 3, RGB(128, 164, 212));
    for (int k = 0; k < 2; k++) for (int i = 0; i < n; i++) {
        int p = who[i], u = x + g->s[p % MAXP].x / ONE, v = y + g->s[p % MAXP].y / ONE;
        if (p >= MAXP) continue;
        if (k) draw_skater(g, m, p, u, v, me, 1); else draw_ring(m, p, u, v, me);
    }
    int mark = g->phase == PLAY && (g->owner >= 0 || hidden || dist2(g->vx, g->vy) < 300 * 300), k = g->owner >= 0 ? -1 : m->tick / 8 % 3; // a ring: here's the puck!
    for (int i = 0; i < n; i++) {
        int p = who[i];
        if (p < MAXP) draw_skater(g, m, p, x + g->s[p].x / ONE, y + g->s[p].y / ONE, me, 0);
        else if (p < 12) draw_elf(g, m, p - 10, x + (p == 11 ? g->w - 8 : 8), y + at[i] / ONE);
        else { if (mark) ellipse(px + dx, py + dy, 7 + k, 5 + k, RGB(248, 144, 32)); draw_puck(px + dx, py + dy); }
    }
    for (int i = 19; i >= 0; i--) { // puffs first
        const Fx *f = &g->fx[i];
        int age = m->tick - f->t, fx = x + f->x, fy = y + f->y;
        if (!f->kind || age < 0 || age >= 18) continue;
        if (f->kind == PUFF) sprite(&art_puff, age / 6, fx, fy - age / 4, 0);
        else if (f->kind == BONK) {
            int top = 1; // the word only for the newest of some that overlap
            for (int k = 0; k < 12; k++) { const Fx *o = &g->fx[k]; if (o->kind == BONK && (o->t > f->t || (o->t == f->t && k > i)) && abs(o->x - f->x) < 44 && abs(o->y - f->y) < 18) top = 0; }
            sprite(&art_splat, age / 6, fx, fy, 0);
            if (top) text(fx, fy - 12 - age / 3, "Bonk!", RED);
        }
        else for (int a = 0; a < 256; a += 43) { int d = 4 + age; if (age < 10) rect(fx + icos(a) * d / 256, fy + isin(a) * d / 256, 2, 2, age < 5 ? RGB(248, 248, 248) : RGB(248, 200, 32)); }
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) draw_marks(g, m, p, x + g->s[p].x / ONE, y + g->s[p].y / ONE, me);
    if (mark && hidden) ellipse(px + dx, py + dy, 7 + k, 5 + k, RGB(248, 144, 32)); // someone stands in front of the puck: the ring still shows where it is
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
        int bx = i ? GW - 88 : 0, mine = me >= 0 && m->team[me] == i;
        rect(bx, 0, 88, 14, shade_of(&both, i));
        rect(bx, 0, 88, 2, color_of(&both, i));
        text(i ? GW - 78 : 78, 7, (snprintf(t, sizeof t, "%d", g->goals[i]), t), g->phase == GOAL && g->winner == i && g->t / 8 % 2 ? YELLOW : WHITE);
        strcpy(t, i ? "Blue" : "Red");
        if (mine) strcat(t, " (you)");
        text(i ? GW - 34 : 34, 7, t, mine ? YELLOW : WHITE);
    }
    int sec = (g->time + 59) / 60;
    snprintf(t, sizeof t, "%d:%02d", sec / 60, sec % 60);
    text(120, 7, t, g->extra || sec <= 10 ? RED : WHITE);

    if (g->phase == GOAL) {
        int side = g->winner, big = g->w > GW - 30, up = g->t < 8 ? (8 - g->t) * 5 : 0;
        for (int i = 0; i < 44; i++) { // confetti
            int sx = (i * 59 + isin(g->t * 3 + i * 40) / 40) % GW, sy = 16 + g->t * (3 + i % 3) / 2 - i * 37 % 90;
            if (sy > 15) rect(sx, sy, 2 + i % 2, 2 + (g->t / 6 + i) % 2, party[i % 5]);
        }
        text_big(120, (big ? 32 : 62) - up, "Goal!", side ? BLUE : RED, big ? 2 : 3); // with many people: not over the party at the net
        if (g->scorer >= 0) {
            snprintf(t, sizeof t, m->team[g->scorer] == side ? "%s scores!" : "Oops, %s!", names[m->who[g->scorer]]);
            int w = text_width(t) + 12, ty = big ? 47 : 84;
            rect(120 - w / 2, ty, w, 16, OUTLINE);
            text(120, ty + 8, t, YELLOW);
        }
    } else if (g->phase == FACEOFF && g->faceoffs > 1) {
        const char *say = g->extra ? "Next goal wins!" : "Face-off!";
        int w = text_width(say) + 12;
        rect(120 - w / 2, 17, w, 16, OUTLINE); // above the people and their arrows
        text(120, 25, say, YELLOW);
    } else if (g->phase == FACEOFF && me >= 0) {
        rect(40, 17, 160, 16, shade_of(m, me));
        text(120, 25, m->team[me] ? "You are blue: go left!" : "You are red: go right!", WHITE);
    }
}

// ---- the game picker and the how-to
static void icon(int x, int y, int tick) { // two crossed sticks, and the puck slides between them
    int k = isin(tick * 2) * 5 / 256;
    rect(x, y, 48, 32, RGB(184, 220, 248));
    rect(x, y + 14, 48, 2, RGB(240, 136, 136));
    for (int i = 0; i < 2; i++) for (int e = 1; e >= 0; e--) { // e: the dark edge
        int s = i ? -1 : 1, c = e ? OUTLINE : color_of(&both, i), bx = x + (i ? 12 : 36);
        for (int j = 0; j < 24; j++) rect(x + (i ? 37 : 8) + s * j - e, y + 2 + j - e * (j > 0), 4 + 2 * e, 2 + 2 * e, c);
        rect(bx - (i ? 9 : 4) - e, y + 25 - e, 13 + 2 * e, 4 + 2 * e, e ? c : RGB(248, 248, 248));
    }
    disc(x + 24 + k, y + 26, 6, 4, OUTLINE);
    disc(x + 24 + k, y + 24, 6, 3, RGB(80, 80, 112));
    rect(x + 21 + k, y + 23, 4, 1, RGB(200, 208, 224));
}

static int go(int dx, int dy) { return (dx > 4 * ONE ? BTN_RIGHT : dx < -4 * ONE ? BTN_LEFT : 0) | (dy > 4 * ONE ? BTN_DOWN : dy < -4 * ONE ? BTN_UP : 0); }
static int demo(const void *state, const Match *m, int p, int line) {
    const Hockey *g = state;
    const Skater *s = &g->s[p];
    int t = m->team[p], way = t ? -1 : 1, gx = (t ? 0 : g->w) * ONE, mid = g->h * ONE / 2, dx = g->x - s->x, dy = g->y - s->y, o = g->owner;
    int first = p; // is someone of my team closer to the puck?
    for (int q = 0; q < MAXP; q++) if (m->here[q] && m->team[q] == t && !g->s[q].down && dist2(g->s[q].x - g->x, g->s[q].y - g->y) < dist2(g->s[first].x - g->x, g->s[first].y - g->y)) first = q;
    if (g->phase != PLAY) return 0;
    if (line >= 0 && o == p && (line == 1 ? t : line == 2 ? p != 1 : p > 1)) return m->tick / 8 % 2 ? BTN_A : 0; // the wrong one has it: away with it
    if ((line == 0 && (p > 1 || (p && m->tick % 180 > 110))) || (line == 1 && t) || (line == 2 && p == 2)) return go((g->w - 24 - (p & 2 ? 0 : 36) - (t ? 0 : 40)) * ONE - s->x, (t ? 20 : g->h - 24) * ONE - s->y); // out of the way
    if (line == 0) { // seat 0 takes the puck, loses it to seat 1, and takes it back
        if (o != p) return p && o < 0 ? 0 : go(dx, dy);
        return go(g->w * ONE / 2 - s->x - way * 30 * ONE, mid - s->y);
    }
    if (line == 1) { // seat 0 taps: over to the friend, who passes it back. Then seat 0 holds A: a shot
        const Skater *f = &g->s[2 - (p & 2)];
        if (o != p && (p ? o >= 0 || dist2(dx, dy) > 30 * 30 * ONE * ONE : o != 2)) return p ? go((g->w / 2 + 44) * ONE - s->x, mid + 32 * ONE - s->y) : go(dx, dy);
        if (o != p) return p ? go(dx, dy) : go((g->w / 2 - 16) * ONE - s->x, mid - 8 * ONE - s->y);
        if (o == p && !p && (s->charge > 8 || m->tick / 90 % 2)) return go(gx - s->x, mid - s->y) | (s->charge < 36 ? BTN_A : 0);
        if (o == p) return m->tick % 30 < 16 || dist2(f->x - s->x, f->y - s->y) < 30 * 30 * ONE * ONE ? 0 : go(f->x - s->x, f->y - s->y) | (m->tick % 30 > 22 ? BTN_A : 0);
    }
    if (line == 2) { // seat 1 gets the puck, seat 0 dashes into whoever can fall over
        if (p) return p > 1 ? 0 : o == 1 ? go(g->w * ONE / 2 - s->x, mid - s->y) : go(dx, dy);
        const Skater *f = &g->s[g->s[1].safe ? 3 : 1];
        dx = f->x - s->x; dy = f->y - s->y;
        return go(dx, dy) | (!s->rest && !f->safe && dist2(dx, dy) < 56 * 56 * ONE * ONE ? BTN_B : 0);
    }
    if (o == p) return go(gx - s->x, abs(gx - s->x) < 90 * ONE ? mid - s->y : 0) | (abs(gx - s->x) < 84 * ONE && s->charge < 36 ? BTN_A : 0);
    if (first == p) return go(dx, dy) | (o >= 0 && m->team[o] != t && !s->rest && dist2(dx, dy) < 30 * 30 * ONE * ONE ? BTN_B : 0);
    return go(g->x + way * 40 * ONE - s->x, mid + (p & 2 ? -1 : 1) * 30 * ONE - s->y); // in front, ready for a pass
}

// ---- the CPU players
static uint32_t luck(const Match *m, int p, int k) { uint32_t h = (m->seed ^ (uint32_t)k * 2246822519u) + (uint32_t)(p + 1) * 2654435761u; h = (h ^ h >> 15) * 3266489917u; return (h ^ h >> 13) & 0xFFFF; }
static int toward(int dx, int dy) { // the d-pad, the nearest of 8 directions
    static const uint8_t pad[8] = { BTN_RIGHT, BTN_RIGHT | BTN_DOWN, BTN_DOWN, BTN_DOWN | BTN_LEFT, BTN_LEFT, BTN_LEFT | BTN_UP, BTN_UP, BTN_UP | BTN_RIGHT };
    return pad[((iatan(dy, dx) + 16) >> 5) & 7];
}
static int apart(int dx, int dy) { dx = abs(dx); dy = abs(dy); return (dx > dy ? dx + dy * 3 / 8 : dy + dx * 3 / 8) / ONE; } // about, in pixels
// A new idea every 13 to 17 frames (lazier when they're ahead), in between the thumb stays where it is. One goes to the puck, one stays back, the others keep their own lane.
static int cpu(const void *state, const Match *m, int p) {
    const Hockey *g = state;
    const Skater *s = &g->s[p];
    int t = m->team[p], way = t ? -1 : 1, o = g->owner, W = g->w * ONE, H = g->h * ONE, gx = t ? 0 : W, far = abs(gx - s->x) / ONE;
    int near_goal = far < 66 + (int)luck(m, p, g->since) % 26, was = m->held[p], ahead = clampi(g->goals[t] - g->goals[!t], 0, 3), every = 13 + (int)luck(m, p, 0) % 5 + ahead * 6;
    if (g->phase != PLAY || s->down) return 0;
    if (o == p && s->charge) { // let go: a pass after a tap, a shot when it's hard enough
        if (s->charge >= (near_goal || s->charge >= TAP ? 21 + (int)luck(m, p, g->since + 1) % 18 : 7)) return was & 15;
        return (was & 15) | BTN_A;
    }
    if ((m->tick + p * 5) % every) return was & 15;
    int foe = -1, fd = 999, n = team_count(m, t), w = m->tick / 40;
    for (int q = 0; q < MAXP; q++) if (m->here[q] && m->team[q] != t && !g->s[q].down) { int d = apart(g->s[q].x - s->x, g->s[q].y - s->y); if (d < fd) { fd = d; foe = q; } }
    if (o == p) {
        if (m->tick - g->since < 20 + ahead * 10) return was & 15; // oh, I have it
        if (near_goal) return toward(gx - s->x, H / 2 + ((int)luck(m, p, w) % 31 - 15) * (1 + ahead) * ONE - s->y) | BTN_A;
        if (n > 1 && luck(m, p, m->tick / 24 + 7) % 100 < (fd < 34 ? 60u : 30u)) { // who is free? Seat 0 is the host, so always a real person: they get it a bit more often
            int best = 0, to = -1;
            for (int q = 0; q < MAXP; q++) if (m->here[q] && q != p && m->team[q] == t && !g->s[q].down) {
                const Skater *f = &g->s[q];
                int d = apart(f->x - s->x, f->y - s->y), room = 60, v;
                for (int e = 0; e < MAXP; e++) if (m->here[e] && m->team[e] != t) room = clampi(apart(g->s[e].x - f->x, g->s[e].y - f->y), 0, room);
                v = room + (f->x - s->x) / ONE * way / 2 + (q ? 0 : 90) + (int)luck(m, q, w) % 20 - (d > 100 ? d - 100 : 0);
                if (d > 28 && v > best) { best = v; to = q; }
            }
            if (to >= 0) return toward(g->s[to].x + g->s[to].vx * 14 - s->x, g->s[to].y + g->s[to].vy * 14 - s->y) | BTN_A;
        }
        int dx = gx - s->x, dy = far < 110 ? H / 2 - s->y : ((int)luck(m, p, w) % 61 - 30) * ONE;
        if (foe >= 0 && fd < 44 && (g->s[foe].x - s->x) * way > 0) dy = (g->s[foe].y > s->y) == (s->y > 24 * ONE || s->y > H - 24 * ONE) ? -abs(dx) : abs(dx); // around them
        return toward(dx, dy);
    }
    int ours = o >= 0 && m->team[o] == t, px = g->x, py = g->y, first = -1, back = -1, best = 9999, low = 1 << 30;
    for (int q = 0; q < MAXP; q++) if (m->here[q] && m->team[q] == t && !g->s[q].down) { // who goes? Not someone who just stands there
        int d = apart(g->s[q].x - px, g->s[q].y - py) + (abs(g->s[q].vx) + abs(g->s[q].vy) < 90 ? 45 : 0);
        if (ours ? q == o : d < best) { best = d; first = q; }
    }
    if (first == p) { // to where the puck will be, more or less
        int d = apart(px - s->x, py - s->y), lead = clampi(d / 3, 0, 24) + (int)luck(m, p, w) % 25 - 14, b;
        if (o < 0 && d < 12 && s->no) return 0;
        px = clampi(px + g->vx * lead, 0, W) - (o >= 0 ? way * 6 * ONE : 0); py = clampi(py + g->vy * lead, 0, H);
        b = toward(px - s->x, py - s->y);
        if (o >= 0 && !s->rest && !g->s[o].safe && fd < 34 && foe == o && luck(m, p, m->tick / 20) % 100 < 25) return toward(g->s[o].x - s->x, g->s[o].y - s->y) | BTN_B;
        return b;
    }
    for (int q = 0; q < MAXP; q++) if (m->here[q] && m->team[q] == t && q != first && abs(g->s[q].x - (W - gx)) < low) { low = abs(g->s[q].x - (W - gx)); back = q; }
    int tx, ty;
    if (p == back && (n > 2 || !ours)) { // between the puck and our goal
        tx = W - gx + (px - (W - gx)) * 2 / 5; ty = H / 2 + (py - H / 2) / 2;
    } else {
        int k = 0, r = 0;
        for (int q = 0; q < MAXP; q++) if (m->here[q] && m->team[q] == t && q != first && (q != back || (n < 3 && ours))) { k++; r += g->s[q].y < s->y || (g->s[q].y == s->y && q < p); }
        tx = clampi(px + way * (o >= 0 && !ours ? -20 : 46 + r % 2 * 22) * ONE, 34 * ONE, W - 34 * ONE);
        ty = k < 2 ? py < H / 2 ? H * 3 / 4 : H / 4 : 18 * ONE + (H - 36 * ONE) * r / (k - 1);
    }
    tx += ((int)luck(m, p, w / 2) % 25 - 12) * ONE;
    return apart(tx - s->x - s->vx * 10, ty - s->y - s->vy * 10) < 14 ? 0 : toward(tx - s->x, ty - s->y);
}

const GameDef game_hockey = { "Ice Hockey", "Two teams. Most goals wins!", { "+: Skate to the puck to take it", "A: Tap to pass, hold to shoot", "B: Dash and knock them over" },
                              10, 0, SONG_HOCKEY, GAME(Hockey), start, step, draw, TEAMS_ALWAYS, icon, demo, cpu, .charge = 1 };
