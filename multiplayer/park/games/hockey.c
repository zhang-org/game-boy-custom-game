// Ice Hockey: two teams on a frozen pond, red shoots to the right and blue to the left. 3 minutes, or first to 5.
// Touch a loose puck to take it. With the puck, A passes to the nearest friend in a cone in front of you (never behind, nobody there: straight ahead),
// aimed where they will be if they keep skating; a green ring under them shows who gets it. B shoots (hold B for a hard shot). A marker shows who has the puck.
// Without it, A pokes the stick out: it takes the puck only from in front or beside the one who has it, never from behind,
// and right after taking it nobody can poke it back. B is a short burst of speed that never knocks anyone over.
// A tie goes on until the next goal, at most 30 seconds.
// An elf stands in each goal. Fair teams: the smaller team's elf is bigger and faster, and the bigger team's goal a bit wider.
// The rink grows with more people (a camera follows you), and who is off the picture shows at its edge.
// CPUs skate a bit faster than people, and on a team with a friend each has a role, so every team gets a mix (0139): a Shooter goes for the net
// and shoots harder and more often, a Defender stays back and pokes better, a Playmaker passes more and quicker. They are still easy to beat: the crowd is the challenge.
#include "../park.h"

enum { R = 24, GOALS = 5, TIME = 180 * 60, EXTRA = 30 * 60, STUCK = 240 };  // R: the round corners, in pixels
enum { FULL = 45, TAP = 14, HARD = 1150, BURST = 10, REST = 60, POKE = 9, WAIT = 32, REACH = 15, KEEP = 45 };
// HARD: a puck this fast can't be caught. TAP: holding B shorter than this is a soft shot. BURST and REST: B without the puck, and the wait for the next.
// POKE: frames the stick is out, WAIT: till the next poke, REACH: pixels from the stick's end to the puck. KEEP: nobody pokes a puck you just took
enum { CONE = 40, BEAT = 3, QUICK = 4, OPEN = 80, OFTEN = 20 };
// CONE: the pass looks this far to each side of where you face (of 256: about 56 degrees). A CPU presses something new only every BEAT frames (its own beat),
// so whoever presses in between is a person. With the puck and a friend it looks every QUICK beats for a pass (to a person more often),
// or for an open shot (nobody in the way, at most OPEN pixels from the goal), which it takes OFTEN times in 100
enum { JAB1 = 12, JAB2 = 22, JAB3 = 30, MASH = 22, DEF = 6, FAST = 2, LOOK = 60 }; // LOOK: in 100 shots, how often a CPU first looks for a way past the elf (0139)
// How strong the CPUs are, tuned with bots so that casual players win about half (0132, again in 0139 with the roles: build/hk0139/run.sh). JAB: a CPU next to who has the puck pokes this often in 100 when it
// thinks: one against one, 4 or fewer people, a crowd (5 or more). MASH: in a crowd it also may poke every other beat in between (a team of 3 or more: 10 more).
// DEF: a defender pokes this much more often (0139). FAST: CPUs push this much harder when they skate, so they are a bit quicker (people push 19 without the puck)
enum { FACEOFF, PLAY, GOAL };
enum { PUFF = 1, STEAL, SPARK };
typedef struct {
    int32_t x, y, vx, vy;
    uint8_t face;     // face: 0 right, 2 down, 4 left, 6 up
    uint8_t charge, dash, rest, poke, wait, no, steps; // frames; dash: the burst, poke: the stick is out, no: can't take the puck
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
    int32_t people;                      // a bit per seat that pressed something off the CPUs' beat: a person, so CPUs pass to them more often
    Skater s[MAXP];
    Fx fx[20];                           // the last 8 are only for puffs, so that they never wipe out a steal
} Hockey;

static int fewer(const Match *m, int team) { return team_count(m, team) < team_count(m, !team); }
// half the goal's height in pixels
static int half(const Hockey *g, const Match *m, int team) {
    int more = team_count(m, team) - team_count(m, !team), v = (g->h < 130 ? 18 : g->h < 150 ? 20 : g->h < 180 ? 23 : g->h < 205 ? 26 : 28) + (more > 0 ? 2 * more : 0);
    if (more > 0 && team_count(m, !team) == 1) v += 4; // two against one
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
    // from the middle, the same for both teams. 10, so a team of up to 10 never puts two on one spot (they were pushed apart
    // right after the face-off: it looked like a jump, 0139)
    static const int8_t spot[10][2] = { { 34, 0 }, { 44, -38 }, { 44, 38 }, { 92, -20 }, { 92, 20 }, { 66, 0 }, { 70, -58 }, { 70, 58 }, { 104, -46 }, { 104, 46 } };
    int n[2] = { 0, 0 };
    for (int p = 0; p < MAXP; p++) {
        Skater *s = &g->s[p];
        if (!m->here[p]) continue;
        int side = m->team[p] ? 1 : -1, i = (n[m->team[p]]++ + g->faceoffs) % team_count(m, m->team[p]) % 10; // someone else in front each time
        int sx = spot[i][0] * (g->w > 240 ? g->w : 240) / 240, sy = spot[i][1] * (g->h > 150 ? g->h : 150) / 150; // spread out on a big rink
        *s = (Skater){ .x = (g->w / 2 + side * (sx < g->w / 2 - 16 ? sx : g->w / 2 - 16)) * ONE, .y = (g->h / 2 + side * sy) * ONE, .face = m->team[p] ? 4 : 0 };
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
    // 2 to 4 people: all on one screen. More: a bigger rink in steps, and the camera follows you
    g->w = n <= 2 ? 188 : n <= 4 ? 210 : n <= 6 ? 290 : n <= 8 ? 340 : 390;
    g->h = n <= 2 ? 120 : n <= 4 ? 138 : n <= 6 ? 172 : n <= 8 ? 196 : 220;
    g->time = TIME;
    face_off(g, m);
    for (int p = 0; p <= MAXP; p++) { g->cam[p][0] = g->x; g->cam[p][1] = g->y; }
}

static void loose(Hockey *g, int vx, int vy) { g->owner = -1; g->vx = vx; g->vy = vy; }

// B was let go: a shot, steered a little toward the goal when it is almost on target
static void shoot(Hockey *g, Match *m, int p) {
    Skater *s = &g->s[p];
    int aim = s->face * 32, foe = !m->team[p], hf = half(g, m, foe) - 5, speed = s->charge < TAP ? 900 : 850 + s->charge * 18;
    int gx = (foe ? g->w : 0) * ONE, gy = g->h * ONE / 2, turn = 0;
    int a = adiff(iatan(gy - hf * ONE - g->y, gx - g->x), aim), b = adiff(iatan(gy + hf * ONE - g->y, gx - g->x), aim);
    if (!(abs(a) < 64 && abs(b) < 64 && (a < 0) != (b < 0))) { // not between the posts yet
        int c = abs(a) < abs(b) ? a : b; // the nearest corner of the goal
        if (abs(c) <= 26) turn = c;
    }
    loose(g, icos(aim + turn) * speed / 256, isin(aim + turn) * speed / 256);
    g->last = p;
    effect(g, m, s->charge >= FULL ? SPARK : PUFF, g->x, g->y);
    sfx(m, s->charge < TAP ? SFX_PUCK : SFX_SMASH, p);
    s->no = 16;
    s->charge = 0;
}

// the friend nearest to p in front of p (where p faces, CONE to each side), or -1
static int friend_of(const Hockey *g, const Match *m, int p) {
    int to = -1;
    int64_t best = (int64_t)1 << 62;
    for (int q = 0; q < MAXP; q++) {
        if (!m->here[q] || q == p || m->team[q] != m->team[p]) continue;
        int dx = g->s[q].x - g->s[p].x, dy = g->s[q].y - g->s[p].y;
        int64_t d = dist2(dx, dy);
        if (d < ONE * ONE || abs(adiff(iatan(dy, dx), g->s[p].face * 32)) > CONE) continue;
        if (d < best) { best = d; to = q; }
    }
    return to;
}
// A with the puck: to the nearest friend in the cone, aimed where they will be if they keep their speed. It doesn't follow them after. Nobody there: straight ahead
static void pass(Hockey *g, Match *m, int p) {
    Skater *s = &g->s[p];
    int q = friend_of(g, m, p), vx = icos(s->face * 32) * 820 / 256, vy = isin(s->face * 32) * 820 / 256;
    if (q >= 0) {
        const Skater *f = &g->s[q];
        int tx = f->x, ty = f->y, speed = 800;
        for (int i = 0; i < 3; i++) { // where they are when the puck gets there, and again from there
            int d = isqrt(dist2(tx - g->x, ty - g->y)), k = d / (speed = clampi(560 + d / ONE * 4, 600, 1050)), frames = clampi(k + k * k / 112, 0, 90); // the puck slows down a little
            tx = clampi(f->x + f->vx * frames, 10 * ONE, (g->w - 10) * ONE);
            ty = clampi(f->y + f->vy * frames, 10 * ONE, (g->h - 10) * ONE);
        }
        tx -= g->x; ty -= g->y;
        int l = isqrt(dist2(tx, ty)) + 1;
        vx = (int)((int64_t)tx * speed / l); vy = (int)((int64_t)ty * speed / l);
    }
    loose(g, vx, vy);
    g->last = p;
    effect(g, m, PUFF, g->x, g->y);
    sfx(m, SFX_PUCK, p);
    s->no = 16;
    s->charge = 0;
}

static void skate(Hockey *g, Match *m, int p) {
    Skater *s = &g->s[p];
    int b = m->held[p], dx = !!(b & BTN_RIGHT) - !!(b & BTN_LEFT), dy = !!(b & BTN_DOWN) - !!(b & BTN_UP), mine = g->owner == p;
    if (s->no) s->no--;
    if (s->rest) s->rest--;
    if (s->wait) s->wait--;
    if (s->poke) s->poke--;
    if (s->dash) s->dash--;
    else {
        if (dx || dy) {
            s->face = dy < 0 ? 6 + dx : dy > 0 ? 2 - dx : dx < 0 ? 4 : 0;
            s->steps++;
            if (s->vx * dx + s->vy * dy < -250 && m->tick % 6 == 0) effect(g, m, PUFF, s->x, s->y + 2 * ONE); // braking
        }
        int push = (!mine ? 19 : s->charge ? 12 : 17) + (g->people >> p & 1 ? 0 : FAST); // CPUs skate a bit faster (0139)
        if (dx && dy) push = push * 181 / 256;
        s->vx += dx * push;
        s->vy += dy * push;
        if (!mine && (m->pressed[p] & BTN_B) && !s->rest) { // a short burst. It never knocks anyone over
            s->vx = icos(s->face * 32) * 760 / 256;
            s->vy = isin(s->face * 32) * 760 / 256;
            s->dash = BURST;
            s->rest = REST;
            effect(g, m, PUFF, s->x, s->y + 2 * ONE);
            sfx(m, SFX_WHOOSH, p);
        }
    }
    if (!mine && (m->pressed[p] & BTN_A) && !s->wait) { s->poke = POKE; s->wait = WAIT; sfx(m, SFX_SELECT, p); } // the stick goes out
    s->vx -= s->vx / 24 + (!dx ? (s->vx > 0) - (s->vx < 0) : 0);
    s->vy -= s->vy / 24 + (!dy ? (s->vy > 0) - (s->vy < 0) : 0);
    s->x += s->vx;
    s->y += s->vy;
    if (boards(g, &s->x, &s->y, &s->vx, &s->vy, 7, 90) > 700) { sfx(m, SFX_BUMP, p); effect(g, m, PUFF, s->x, s->y); }
}

// people against people: nobody stands inside somebody else. Nobody falls over
static void bump(Hockey *g, Match *m) {
    int px[MAXP] = { 0 }, py[MAXP] = { 0 };
    for (int p = 0; p < MAXP; p++) for (int q = p + 1; q < MAXP; q++) {
        Skater *a = &g->s[p], *b = &g->s[q];
        if (!m->here[p] || !m->here[q]) continue;
        int dx = b->x - a->x, dy = b->y - a->y;
        int64_t d2 = dist2(dx, dy);
        if (d2 >= 12 * 12 * ONE * ONE) continue;
        int d = isqrt(d2), push;
        if (!d) { dy = ONE; d = ONE; }
        push = (12 * ONE - d) / 3;
        px[p] -= dx * push / d; py[p] -= dy * push / d;
        px[q] += dx * push / d; py[q] += dy * push / d;
    }
    for (int p = 0; p < MAXP; p++) {
        Skater *s = &g->s[p];
        if (!m->here[p]) continue;
        s->x += px[p]; s->y += py[p];
        boards(g, &s->x, &s->y, &s->vx, &s->vy, 7, 90);
    }
}

static void goal(Hockey *g, Match *m, int team) {
    g->goals[team]++;
    g->phase = GOAL;
    g->t = 0;
    g->winner = team;
    g->scorer = g->owner >= 0 ? g->owner : g->last;
    if (g->scorer >= 0 && m->team[g->scorer] == team) m->own[g->scorer]++; // the results page: who scored (not an own goal)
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
        if (!m->here[p] || s->no || (fast && g->last >= 0 && m->team[g->last] == m->team[p])) continue;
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

// a poke takes the puck when the stick's end is near it, from in front or beside the one who has it. Never from behind them
static int behind(const Hockey *g, int q, int o) {
    const Skater *a = &g->s[q], *c = &g->s[o];
    return abs(adiff(iatan(a->y - c->y, a->x - c->x), c->face * 32)) > 84;
}
static int reaches(const Hockey *g, int q) {
    const Skater *a = &g->s[q];
    return dist2(a->x + icos(a->face * 32) * 12 - g->x, a->y + isin(a->face * 32) * 12 - g->y) < (int64_t)REACH * REACH * ONE * ONE;
}
static void pokes(Hockey *g, Match *m) {
    int o = g->owner, by = -1;
    if (o < 0 || m->tick - g->since < KEEP) return; // just taken: safe for a moment
    for (int q = 0; q < MAXP; q++)
        if (m->here[q] && m->team[q] != m->team[o] && g->s[q].poke && !g->s[q].no && reaches(g, q) && !behind(g, q, o)) { by = q; break; }
    if (by < 0) return;
    g->s[o].charge = 0;
    g->s[by].poke = 0;
    g->owner = g->last = by;
    g->since = m->tick;
    effect(g, m, STEAL, g->x, g->y);
    sfx(m, SFX_CATCH, by); sfx(m, SFX_PUCK, o);
}

// how stuck is the puck? 0: not at all. Held: 1 when two or more of the other team are right at who has it (they may not get out), else 0.
// Loose: 1 with nobody near, 2 when someone is near but goes round it (that counts three times slower: 12 seconds)
static int stuck(const Hockey *g, const Match *m) {
    int o = g->owner, n = 0;
    for (int q = 0; q < MAXP; q++) {
        if (!m->here[q]) continue;
        if (o < 0 && dist2(g->s[q].x - g->x, g->s[q].y - g->y) < 32 * 32 * ONE * ONE) return 2;
        if (o >= 0 && m->team[q] != m->team[o] && dist2(g->s[q].x - g->s[o].x, g->s[q].y - g->s[o].y) < 20 * 20 * ONE * ONE) n++;
    }
    return o < 0 || n >= 2;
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
    if (g->phase == PLAY) for (int p = 0; p < MAXP; p++) if (m->here[p] && m->pressed[p] && (m->tick + p) % BEAT) g->people |= 1 << p;
    g->t++;
    if (g->shake) g->shake--;
    int runs = g->time > 0 && !(g->extra && g->phase != PLAY); // in extra time the clock waits during face-offs
    if (runs) g->time--;
    if (runs && g->time && g->time <= 5 * 60 && g->time % 60 == 0 && g->phase != GOAL) sfx(m, SFX_COUNTDOWN, EVERYONE); // only while it runs, or a frozen clock beeps every frame

    if (g->phase == FACEOFF) {
        if (g->t >= (g->faceoffs == 1 ? 1 : g->extra ? 90 : 45)) { g->phase = PLAY; if (g->faceoffs > 1) sfx(m, SFX_WHISTLE, EVERYONE); }
    } else for (int p = 0; p < MAXP; p++) if (m->here[p]) skate(g, m, p);
    if (g->phase != FACEOFF) bump(g, m);
    elves(g, m);
    int held = g->owner; // who had the puck before this frame
    if (g->phase == PLAY) {
        int p = g->owner;
        if (p >= 0 && m->here[p]) {
            Skater *s = &g->s[p];
            if (m->pressed[p] & BTN_A) pass(g, m, p);
            else if (m->pressed[p] & BTN_B) s->charge = 1; // only a new press: a B held from a burst doesn't shoot
            else if (s->charge && (m->held[p] & BTN_B)) { if (s->charge < FULL && ++s->charge == FULL) sfx(m, SFX_PP_CHARGED, p); }
            else if (s->charge) shoot(g, m, p);
        }
        pokes(g, m);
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

    // stuck for 4 seconds somewhere else than in the middle: a new face-off. Stuck means: loose with nobody near (12 seconds if someone circles it),
    // or whoever has it is pinned by two or more of the other team. Keeping the puck, a push between two, or taking it is play, not stuck
    // (0134: in 1 v 1 it kept calling face-offs while two pushed and stole the puck back and forth on one spot, or circled a loose puck)
    if (g->phase == PLAY) {
        int k = stuck(g, m);
        if (dist2(g->x - g->ax, g->y - g->ay) > 26 * 26 * ONE * ONE || g->owner != held || !k) { g->ax = g->x; g->ay = g->y; g->still = 0; }
        else if ((g->still += k == 1 || m->tick % 3 == 0) >= STUCK && (g->owner >= 0 || dist2(g->x - g->w * ONE / 2, g->y - g->h * ONE / 2) > 400 * ONE * ONE)) { sfx(m, SFX_WHISTLE, EVERYONE); face_off(g, m); }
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
    int cheer = g->phase == GOAL && m->team[p] == g->winner, hop = cheer ? abs(isin(g->t * 6)) / 40 : 0;
    int dx = icos(s->face * 32), dy = isin(s->face * 32), flip = s->face > 2 && s->face < 6, t = m->team[p];
    int f = s->face == 2 ? MINI_DOWN : s->face == 6 ? MINI_UP : MINI_SIDE;
    if (cheer) f = MINI_CHEER;
    else if (m->held[p] & 15) f += walk_frame(s->steps);
    if (ghost) { if (s->dash) sprite_flat(&art_mini[m->who[p]], f, x - dx / 32, y - 6 - dy / 32, flip, RGB(144, 184, 232)); return; }
    int stick = !cheer, reach = s->poke ? 15 : 9, hx = x + dx / 64, hy = y - 3 + dy / 100, tx = x + dx * reach / 256, ty = y + dy * reach / 256; // a poke: the stick goes far out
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
    if (s->poke && stick) for (int i = 0; i < 3; i++) rect(tx + dx * 3 / 256 + (i - 1) * dy * 3 / 256, ty + isin(s->face * 32 + 64) * (i - 1) * 3 / 256 + dy * 3 / 256, 2, 2, RGB(248, 248, 248)); // a swish at the end
    art(t ? blue_hat : red_hat, 5, x, y - 14 - hop, flip);
    if (p == me && s->rest) { rect(x - 9, y + 7, 18, 4, OUTLINE); rect(x - 8, y + 8, 16 * (REST - s->rest) / REST, 2, RGB(96, 224, 240)); } // the burst fills up. Not over the face of who is in front
}

// on top of everybody, so that you find yourself in a crowd
static void draw_marks(const Hockey *g, const Match *m, int p, int x, int y, int me) {
    const Skater *s = &g->s[p];
    if (p == me) {
        int ay = y - 24 - (g->phase == GOAL && m->team[p] == g->winner ? abs(isin(g->t * 6)) / 40 : 0);
        sprite(&art_arrow, m->tick / 16 & 1, x, ay < 20 ? 20 : ay, 0); // never behind the top bar
    }
    int top = p == me ? y - 33 : y - 21; // above the head (and your arrow)
    if (s->charge >= TAP) { // a bar means: this will be a shot
        int by = p == me ? y - 35 : y - 23;
        if (by < 17) by = p == me ? y + 12 : 17; // not behind the top bar: yours goes under you
        rect(x - 10, by, 20, 5, OUTLINE);
        rect(x - 9, by + 1, 2 + 16 * (s->charge - TAP) / (FULL - TAP), 3, s->charge < FULL ? RGB(248, 200, 32) : m->tick / 4 % 2 ? RGB(248, 248, 248) : RGB(232, 48, 48));
        if (by < y) top = by - 2;
    }
    if (g->owner == p && g->phase == PLAY) { // who has the puck: an orange bubble with the puck in it above them, on every screen
        int ay = top - 6 - (m->tick / 12 & 1), side = p == me && ay < 21 ? 15 : 0; // no room above your arrow: beside it
        if (side) ay = y - 24 < 21 ? 21 : y - 24;
        int bx = x + side;
        ay = ay < 21 ? 21 : ay;
        for (int i = 0; i < 4; i++) rect(bx - 3 + i, ay + 5 + i, 7 - 2 * i, 1, OUTLINE); // the tail
        for (int i = 0; i < 3; i++) rect(bx - 2 + i, ay + 5 + i, 5 - 2 * i, 1, RGB(248, 144, 32));
        disc(bx, ay, 7, 6, OUTLINE);
        disc(bx, ay, 6, 5, RGB(248, 144, 32));
        disc(bx, ay + 1, 4, 2, RGB(16, 16, 24));
        disc(bx, ay, 4, 2, RGB(56, 56, 80));
        rect(bx - 1, ay - 1, 2, 1, RGB(176, 184, 200));
    }
}

// while you have the puck: a green ring under the friend a pass goes to right now (the same rule as the pass)
static void draw_target(const Hockey *g, const Match *m, int p, int x, int y) {
    int q = friend_of(g, m, p);
    if (q < 0) return;
    int u = x + g->s[q].x / ONE, v = y + g->s[q].y / ONE;
    ellipse(u, v, 14, 8, OUTLINE);
    ellipse(u, v, 13, 7, RGB(64, 216, 88));
    ellipse(u, v, 12, 6, RGB(64, 216, 88));
    ellipse(u, v, 11, 5, RGB(16, 120, 48));
}

static void draw_puck(int x, int y) {
    disc(x, y + 1, 4, 3, RGB(248, 248, 248));
    disc(x, y, 4, 3, RGB(248, 248, 248));
    disc(x, y + 1, 3, 2, RGB(16, 16, 24));
    disc(x, y, 3, 2, RGB(56, 56, 80));
    rect(x - 1, y - 1, 2, 1, RGB(176, 184, 200));
}

// people outside the picture on a big rink: a face in their color at the edge, pointing at them. The nearest 6, never on top of each other or the puck's arrow
static void draw_badges(const Hockey *g, const Match *m, int x, int y, int me) {
    int bx[7], by[7], n = 0, tried = me >= 0 ? 1 << me : 0, px = x + g->x / ONE, py = y + g->y / ONE;
    if (px < 0 || px >= GW || py < 16 || py >= GH) { bx[n] = clampi(px, 12, GW - 13); by[n++] = clampi(py, 28, GH - 13); }
    while (n < 7) {
        int best = -1, near = 1 << 30, clear = 1;
        for (int p = 0; p < MAXP; p++) {
            int sx = x + g->s[p].x / ONE, sy = y + g->s[p].y / ONE - 6, d = (sx - 120) * (sx - 120) + (sy - 97) * (sy - 97);
            if (!m->here[p] || tried >> p & 1 || (sx > -4 && sx < GW + 4 && sy > 12 && sy < GH + 4) || d > near) continue;
            best = p; near = d;
        }
        if (best < 0) return;
        tried |= 1 << best;
        int sx = x + g->s[best].x / ONE, sy = y + g->s[best].y / ONE - 6, ex = clampi(sx, 15, GW - 16), ey = clampi(sy, 31, GH - 16), a = iatan(sy - ey, sx - ex);
        for (int i = 0; i < n; i++) if (abs(bx[i] - ex) < 19 && abs(by[i] - ey) < 19) clear = 0;
        for (int p = 0; p < MAXP; p++) { // and never over someone you can see
            int qx = x + g->s[p].x / ONE, qy = y + g->s[p].y / ONE - 6;
            if (m->here[p] && qx > -4 && qx < GW + 4 && qy > 12 && qy < GH + 4 && abs(qx - ex) < 15 && abs(qy - ey) < 17) clear = 0;
        }
        if (!clear) continue;
        bx[n] = ex; by[n++] = ey;
        for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 8; i++) { // a small arrow
            int r = (7 - i) / 2 + !pass, ax = ex + icos(a) * (i + 6) / 256, ay = ey + isin(a) * (i + 6) / 256;
            disc(ax, ay, r, r, pass ? color_of(m, best) : OUTLINE);
        }
        disc(ex, ey, 9, 9, OUTLINE); disc(ex, ey, 8, 8, color_of(m, best));
        Sheet head = art_mini[m->who[best]]; // the top of the person looking at you
        head.h = 11;
        sprite(&head, 0, ex, ey, 0);
        if (g->owner == best) draw_puck(ex + 7, ey + 7); // they have the puck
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
    if (g->phase == PLAY && me >= 0 && g->owner == me) draw_target(g, m, me, x, y); // under the people, over the rings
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
        if (!f->kind || age < 0 || age >= (f->kind == STEAL ? 34 : 18)) continue;
        if (f->kind == PUFF) sprite(&art_puff, age / 6, fx, fy - age / 4, 0);
        else if (f->kind == STEAL) {
            int top = 1; // the word only for the newest of some that overlap
            for (int k = 0; k < 12; k++) { const Fx *o = &g->fx[k]; if (o->kind == STEAL && (o->t > f->t || (o->t == f->t && k > i)) && abs(o->x - f->x) < 44 && abs(o->y - f->y) < 18) top = 0; }
            for (int a = 0; a < 256; a += 32) { int d = 5 + age; if (age < 12) rect(fx + icos(a) * d / 256, fy + isin(a) * d / 256, 2, 2, RGB(248, 224, 48)); }
            if (top) { int ty = fy - 22 - age / 4; rect(fx - 22, ty - 7, 44, 15, OUTLINE); text(fx, ty, "Steal!", YELLOW); }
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

    draw_badges(g, m, x, y, me);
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

static int toward(int dx, int dy) { // the d-pad, the nearest of 8 directions
    static const uint8_t pad[8] = { BTN_RIGHT, BTN_RIGHT | BTN_DOWN, BTN_DOWN, BTN_DOWN | BTN_LEFT, BTN_LEFT, BTN_LEFT | BTN_UP, BTN_UP, BTN_UP | BTN_RIGHT };
    return pad[((iatan(dy, dx) + 16) >> 5) & 7];
}
static int go(int dx, int dy) { return (dx > 4 * ONE ? BTN_RIGHT : dx < -4 * ONE ? BTN_LEFT : 0) | (dy > 4 * ONE ? BTN_DOWN : dy < -4 * ONE ? BTN_UP : 0); }
static int cpu(const void *state, const Match *m, int p);
// 4 people: seats 0 and 2 are on your team (red, or blue for a blue viewer: room.c), 1 and 3 on the other. Seat 0 shows each line, the others mostly keep out of the way.
// red: your team is red and shoots to the right. For a blue viewer every spot is mirrored, so seat 0 still shoots at the other goal
static int demo(const void *state, const Match *m, int p, int line) {
    const Hockey *g = state;
    const Skater *s = &g->s[p];
    int o = g->owner, mid = g->h * ONE / 2, red = !m->team[0], W = g->w * ONE, dx = g->x - s->x, dy = g->y - s->y, d = isqrt(dist2(dx, dy)) / ONE, blink = m->tick / 8 % 2;
    if (line < 0) return cpu(state, m, p);
    if (g->phase != PLAY) return 0;
    int star = line == 1 ? p == 0 || p == 2 : line == 2 ? p < 2 : p == 0; // who plays in this line
    if (o == p && !star) return blink ? BTN_B : 0; // the wrong one has it: away with it
    if (!star) return go((m->team[p] ? g->w * 3 / 4 : g->w / 4) * ONE - s->x, (p == 1 ? 22 : g->h - 22) * ONE - s->y); // out of the way
    if (line == 0) { // seat 0 skates around with the puck, lets it slide away, and bursts after it
        if (o != p) return go(dx, dy) | (d > 30 && !s->rest && blink ? BTN_B : 0);
        if (m->tick - g->since > 70) return go(0, mid - s->y) | (blink ? BTN_B : 0);
        return go((g->w / 2 + (m->tick / 50 % 2 ? 40 : -40)) * ONE - s->x, mid + (m->tick / 25 % 2 ? 24 : -24) * ONE - s->y);
    }
    if (line == 1) { // seat 0 turns to seat 2 and passes, seat 2 passes it back. Then seat 0 holds B: a hard shot
        int to = toward(g->s[2 - p].x - s->x, g->s[2 - p].y - s->y); // facing the other one: the pass goes to them
        if (p == 2) {
            if (o == p) return m->tick - g->since > 20 ? to | (blink ? BTN_A : 0) : 0;
            return go((g->w / 2 + (red ? 40 : -40)) * ONE - s->x, mid + 34 * ONE - s->y);
        }
        if (o < 0 || (o != p && m->team[o] != m->team[p])) return go(dx, dy);
        if (o != p) return go((g->w / 2 + (red ? -20 : 20)) * ONE - s->x, mid - 10 * ONE - s->y);
        if (s->charge || m->tick / 100 % 2) { // the shot
            int gx = (red ? W : 0) - s->x;
            if (s->charge) return go(gx, mid - s->y) | (s->charge < 38 ? BTN_B : 0);
            return go(gx, mid - s->y) | (abs(gx) < 100 * ONE && blink ? BTN_B : 0);
        }
        return m->tick - g->since > 20 ? to | (blink ? BTN_A : 0) : 0; // the pass
    }
    // line 2: seat 1 skates the puck toward its goal (to the left for blue). Seat 0 gets in front of them and pokes
    if (p == 1) return o == p ? go((red ? 30 : g->w - 30) * ONE - s->x, mid - s->y) : o < 0 ? go(dx, dy) : 0;
    if (o == p) return go((red ? W : 0) - s->x, mid - s->y) | (s->charge ? s->charge < 20 ? BTN_B : 0 : abs((red ? W : 0) - s->x) < 90 * ONE && blink ? BTN_B : 0);
    if (o != 1) return go((g->w / 2 + (red ? -30 : 30)) * ONE - s->x, mid - s->y);
    const Skater *c = &g->s[1];
    int fx = c->x + icos(c->face * 32) * 26 - s->x, fy = c->y + isin(c->face * 32) * 26 - s->y; // in front of them
    if (d > 24) return go(fx, fy);
    return go(dx, dy) | (!s->wait && blink ? BTN_A : 0);
}

// ---- the CPU players: easy to beat (decision 0129), a bit quicker and with roles (0139)
static uint32_t luck(const Match *m, int p, int k) { uint32_t h = (m->seed ^ (uint32_t)k * 2246822519u) + (uint32_t)(p + 1) * 2654435761u; h = (h ^ h >> 15) * 3266489917u; return (h ^ h >> 13) & 0xFFFF; }
static int apart(int dx, int dy) { dx = abs(dx); dy = abs(dy); return (dx > dy ? dx + dy * 3 / 8 : dy + dx * 3 / 8) / ONE; } // about, in pixels
// nobody of the other team (the elf doesn't count) near the line from the puck to the middle of their goal, and not from too far to the side
static int open_shot(const Hockey *g, const Match *m, int p) {
    int t = m->team[p], vx = (t ? 0 : g->w) * ONE - g->x, vy = g->h * ONE / 2 - g->y, l = isqrt(dist2(vx, vy)) + 1;
    if (abs(vy) > abs(vx)) return 0;
    for (int q = 0; q < MAXP; q++) {
        if (!m->here[q] || m->team[q] == t) continue;
        int64_t rx = g->s[q].x - g->x, ry = g->s[q].y - g->y, along = (rx * vx + ry * vy) / l, side = (rx * vy - ry * vx) / l;
        if (along > -4 * ONE && along < l && side > -14 * ONE && side < 14 * ONE) return 0;
    }
    return 1;
}
// A shot that way (dir -1 up, 0 straight, 1 down: the d-pad's diagonals) goes in past the elf? Where it crosses the goal line, and whether
// the elf (it follows the puck up and down) gets there first. CPUs used to shoot at the middle, into the elf, nearly every time (0139)
static int lane(const Hockey *g, const Match *m, int p, int dir) {
    int t = m->team[p], hf = half(g, m, !t) - 3, mid = g->h * ONE / 2, dx = abs((t ? 0 : g->w) * ONE - g->x), y = g->y, cross;
    int big = fewer(m, !t), reach = (big ? 9 : 7) + 3, frames = dx / (dir ? 760 : 1050) + 1; // a shot's speed, along the rink
    if (dir) cross = y + dir * dx;
    else if (abs(y - mid) < hf * ONE) cross = y;
    else { // from beside the goal it turns a little toward the nearest post (see shoot)
        int post = y < mid ? mid - hf * ONE : mid + hf * ONE;
        if (abs(y - post) > dx * 3 / 4) return 0;
        cross = post;
    }
    if (abs(cross - mid) > hf * ONE) return 0; // wide
    return abs(cross - g->elf[!t]) > (big ? 90 : 50) * frames + reach * ONE;
}
// Each CPU on a team with a friend has a role, in turns, so every team gets a mix (0139). Alone on its team it does a bit of everything.
// SHOOTER: goes for the net, shoots harder and more often. DEFENDER: stays back and pokes better. PLAYMAKER: passes more, and quicker.
// People (who pressed something off the CPUs' beat) are skipped, so in the first second a role may move once. Which seat starts the turns changes every game
enum { ALL, SHOOTER, DEFENDER, PLAYMAKER };
static int role(const Hockey *g, const Match *m, int p) {
    int t = m->team[p], k = 0;
    if (team_count(m, t) < 2 || g->people >> p & 1) return ALL;
    for (int q = 0; q < p; q++) k += m->here[q] && m->team[q] == t && !(g->people >> q & 1);
    return SHOOTER + (k + (int)((uint32_t)m->luck % 3) + t) % 3;
}
// who a CPU passes to: the nearest person on its team, otherwise a shooter, otherwise the nearest friend. Not one right next to it. -1: nobody
static int mate(const Hockey *g, const Match *m, int p) {
    int to = -1, you = 0, best = 1 << 30;
    for (int q = 0; q < MAXP; q++) {
        if (!m->here[q] || q == p || m->team[q] != m->team[p]) continue;
        int d = apart(g->s[q].x - g->s[p].x, g->s[q].y - g->s[p].y), y = g->people >> q & 1 ? 2 : role(g, m, q) == SHOOTER && luck(m, p, m->tick / 60 + 17) % 4 == 0;
        if (d <= 28 || d > 170 || y < you || (y == you && d >= best)) continue;
        to = q; you = y; best = d;
    }
    return to;
}
// Without the puck: a new idea every 15 to 45 frames (slowest one against one, quickest in a big team; lazier when they're ahead), in between the thumb stays where it is.
// One goes to the puck (in a crowd a second one helps against who has it), one stays back (a defender if there is one), the others keep their own lane:
// a shooter waits near the other goal, a defender behind the puck. With it they also look every 12 frames (a playmaker 6) for a quick shot when nobody is
// in the way, or a pass now and then, more often to a person. They poke only now and then, and shoot without aiming much
// Its form (0144), in every role: with the puck it looks for a way past the elf more or less often, without it it pokes more or less
// often (about 1/8 more or less a step), and it just glides along a bit less or more
static int cpu(const void *state, const Match *m, int p) {
    const Hockey *g = state;
    const Skater *s = &g->s[p];
    int t = m->team[p], way = t ? -1 : 1, o = g->owner, W = g->w * ONE, H = g->h * ONE, gx = t ? 0 : W, far = abs(gx - s->x) / ONE, r = role(g, m, p);
    int n = team_count(m, t), solo = n == 1 && team_count(m, !t) == 1, crowd = n > 1 && n + team_count(m, !t) > 4, was = m->held[p], ahead = clampi(g->goals[t] - g->goals[!t], 0, 3);
    int form = cpu_form(m, p), sk = 8 + form; // a chance * sk / 8: about 1/8 better or worse a step
    int near_goal = far < (r == SHOOTER ? 80 : r == DEFENDER ? 45 : 60) + (int)luck(m, p, g->since) % 30;
    int every = (solo ? 13 : n == 1 ? 11 : n > 2 ? 5 : crowd ? 6 : 8) + (int)luck(m, p, 0) % 3 + ahead * 2 - (r == PLAYMAKER), c = m->tick / BEAT; // in beats. One against one: slower, in a crowd: quicker
    if (g->phase != PLAY) return 0;
    if ((m->tick + p) % BEAT) return was & (o == p && s->charge ? 15 | BTN_B : 15); // between its beats a CPU presses nothing new
    if (o == p && s->charge) { // B is down: let go when it's hard enough (a shooter's are harder)
        if (s->charge >= (near_goal ? (r == SHOOTER ? 12 : 8) + (int)luck(m, p, g->since + 1) % 30 : 5)) return was & 15;
        return (was & 15) | BTN_B;
    }
    int think = (c + p * 5) % every == 0, quick = o == p && n > 1 && (c + p) % (r == PLAYMAKER ? QUICK / 2 : QUICK) == 0; // quick: with the puck and a friend, a look for a shot or a pass in between
    if (!think && !quick && crowd && o >= 0 && m->team[o] != t && !s->wait && apart(g->x - s->x, g->y - s->y) < 24 && !behind(g, p, o) && c % 2 == 0 &&
        luck(m, p, c + 13) % 100 < (unsigned)((MASH + (n > 2 ? 10 : 0) + (r == DEFENDER ? DEF : 0)) * sk / 8)) return (was & 15) | BTN_A; // in a crowd: close to who has it, a poke in between too
    if (!think && !quick) return was & 15;
    if (think && (int)(luck(m, p, c / every + 11) % 100) < 30 - form * 4) return 0; // a moment of just gliding along
    int foe = -1, fd = 999, w = m->tick / 40;
    for (int q = 0; q < MAXP; q++) if (m->here[q] && m->team[q] != t) { int d = apart(g->s[q].x - s->x, g->s[q].y - s->y); if (d < fd) { fd = d; foe = q; } }
    if (o == p) {
        if (m->tick - g->since < ((solo ? 30 : 12) + ahead * 8) / (r == PLAYMAKER ? 2 : 1)) return was & 15; // oh, I have it (one against one: a longer look)
        int aim = toward(gx - s->x, H / 2 + ((int)luck(m, p, w) % 41 - 20) * (solo + 1 + ahead) * ONE - s->y), open = -2;
        for (int k = (int)(luck(m, p, c / QUICK + 23) % 100) < LOOK * sk / 8 ? 0 : 3, d0 = (int)luck(m, p, c) % 3; k < 3 && open < -1; k++) if (lane(g, m, p, (d0 + k) % 3 - 1)) open = (d0 + k) % 3 - 1; // a way past the elf
        if (open > -2) aim = toward(way * 256, open * 256);
        int sloppy = luck(m, p, c / QUICK + 21) % 100 < (unsigned)(r == SHOOTER ? 20 : 35); // now and then it shoots anyway, without looking
        if (((near_goal && think) || (far < OPEN + (r == SHOOTER ? 20 : 0) && open_shot(g, m, p) && luck(m, p, c / QUICK + 3) % 100 < (unsigned)(r == SHOOTER ? OFTEN * 3 / 2 : r == DEFENDER ? OFTEN / 2 : OFTEN)))
            && (open > -2 || sloppy)) return aim | BTN_B; // a shot
        if (near_goal && think && luck(m, p, w + 5) % 100 < 70) { // no way past the elf: around to the side away from it, for an angle
            int side = g->elf[!t] > H / 2 ? -1 : 1;
            return toward(gx - s->x - way * 30 * ONE, H / 2 + side * (half(g, m, !t) + 14) * ONE - s->y);
        }
        int f = mate(g, m, p), you = f >= 0 && g->people >> f & 1, chance = you ? fd < 34 ? 55 : 35 : fd < 34 ? 20 : 5; // a pass, to a person more often: turn to them, and A
        chance = r == PLAYMAKER ? chance + 30 : r == SHOOTER ? chance / 2 : r == DEFENDER && far > g->w / 2 ? chance + 15 : chance;
        if (f >= 0 && luck(m, p, c / QUICK + 7) % 100 < (unsigned)chance) return toward(g->s[f].x - s->x, g->s[f].y - s->y) | BTN_A;
        if (!think) return was & 15;
        int dx = gx - s->x, dy = far < 110 ? H / 2 - s->y : ((int)luck(m, p, w) % 61 - 30) * ONE;
        if (foe >= 0 && fd < 44 && (g->s[foe].x - s->x) * way > 0 && luck(m, p, w + 3) % 2) dy = (g->s[foe].y > s->y) == (s->y > 24 * ONE || s->y > H - 24 * ONE) ? -abs(dx) : abs(dx); // around them, sometimes
        return toward(dx, dy);
    }
    int ours = o >= 0 && m->team[o] == t, px = g->x, py = g->y, first = -1, second = -1, back = -1, best = 9999, next = 9999, low = 1 << 30;
    int deep = (px - W / 2) * way > 0; // the puck is in the other team's half
    for (int q = 0; q < MAXP; q++) if (m->here[q] && m->team[q] == t) { // who goes? Not someone who just stands there, nor a defender far from home
        int d = apart(g->s[q].x - px, g->s[q].y - py) + (abs(g->s[q].vx) + abs(g->s[q].vy) < 90 ? 45 : 0) + (deep && role(g, m, q) == DEFENDER ? 40 : 0);
        if (ours ? q == o : d < best) { second = first; next = best; best = d; first = q; }
        else if (d < next) { next = d; second = q; }
    }
    int dp = apart(px - s->x, py - s->y);
    if (first == p || (p == second && n > 2 && o >= 0 && !ours) || (r == DEFENDER && o >= 0 && !ours && dp < 40)) { // in a big team a second one helps against who has it,
        int d = dp, lead = clampi(d / 3, 0, 24) + (int)luck(m, p, w) % 31 - 18;                                     // and a defender when they come close. To where the puck will be, more or less
        if (o < 0 && d < 12 && s->no) return 0;
        if (o >= 0) { // in front of who has it, then a poke now and then
            const Skater *c = &g->s[o];
            if (d < 24 && !s->wait && !behind(g, p, o) && luck(m, p, m->tick / 20) % 100 < (unsigned)(((solo ? JAB1 : crowd ? JAB3 : JAB2) + (r == DEFENDER ? DEF : 0)) * sk / 8)) return toward(px - s->x, py - s->y) | BTN_A;
            if (luck(m, p, m->tick / 60 + 9) % 100 < (r == DEFENDER ? 75u : 45u)) { px = c->x + icos(c->face * 32) * 20; py = c->y + isin(c->face * 32) * 20; } // else it just chases, often from behind
        } else { px = clampi(px + g->vx * lead, 0, W); py = clampi(py + g->vy * lead, 0, H); }
        return toward(px - s->x, py - s->y) | (d > 80 && !s->rest && luck(m, p, m->tick / 30 + 5) % 100 < 15 ? BTN_B : 0);
    }
    for (int q = 0; q < MAXP; q++) if (m->here[q] && m->team[q] == t && q != first) { // who stays back: the one nearest our goal, a defender sooner, a shooter later
        int k = role(g, m, q), d = abs(g->s[q].x - (W - gx)) + (k == DEFENDER ? -60 : k == SHOOTER ? 80 : 0) * ONE;
        if (d < low) { low = d; back = q; }
    }
    int tx, ty;
    if (p == back && (n > 2 || !ours)) { // between the puck and our goal
        tx = W - gx + (px - (W - gx)) * 2 / 5; ty = H / 2 + (py - H / 2) / 2;
    } else if (r == SHOOTER && ours) { // ready at the other goal, a bit to the side
        tx = gx - way * (44 + (int)luck(m, p, w / 2) % 24) * ONE; ty = H / 2 + (p & 1 ? 26 : -26) * ONE;
    } else if (r == DEFENDER && ours) { // behind the puck, in the middle
        tx = clampi(px - way * 40 * ONE, 34 * ONE, W - 34 * ONE); ty = H / 2;
    } else {
        int k = 0, i = 0;
        for (int q = 0; q < MAXP; q++) if (m->here[q] && m->team[q] == t && q != first && (q != back || (n < 3 && ours))) { k++; i += g->s[q].y < s->y || (g->s[q].y == s->y && q < p); }
        tx = clampi(px + way * (o >= 0 && !ours ? -20 : 46 + i % 2 * 22) * ONE, 34 * ONE, W - 34 * ONE);
        ty = k < 2 ? py < H / 2 ? H * 3 / 4 : H / 4 : 18 * ONE + (H - 36 * ONE) * i / (k - 1);
    }
    tx += ((int)luck(m, p, w / 2) % 33 - 16) * ONE;
    return apart(tx - s->x - s->vx * 10, ty - s->y - s->vy * 10) < 14 ? 0 : toward(tx - s->x, ty - s->y);
}

// The results page (0140): a hat trick, 3 goals or more by one person (who scored the most; the first seat of them on a tie)
static int fun(const void *state, const Match *m, char *t, int size) {
    (void)state;
    int best = -1;
    for (int p = 0; p < MAXP; p++) if (m->own[p] >= 3 && (best < 0 || m->own[p] > m->own[best])) best = p;
    if (best < 0) return 0;
    for (int p = 0; p < MAXP; p++) if (p != best && m->own[p] >= 3) { snprintf(t, size, "Hat tricks: %s and %s!", names[m->who[best]], names[m->who[p]]); return 1; } // two or more: the top one and another
    if (m->own[best] == 3) snprintf(t, size, "Hat trick for %s!", names[m->who[best]]);
    else snprintf(t, size, "Hat trick for %s: %d goals!", names[m->who[best]], (int)m->own[best]);
    return 1;
}

const GameDef game_hockey = { "Ice Hockey", "Two teams. Most goals wins!", { "+: Skate. B: A quick burst", "A: Pass. B: Shoot (hold: hard)", "A: Steal it from the front" },
                              10, 0, SONG_HOCKEY, GAME(Hockey), start, step, draw, TEAMS_ALWAYS, icon, demo, cpu, .charge = 1, .shows = SHOWS_SCORE, .unit = "goals", .own = "goals",
                              .best = BEST_OWN, .fun = fun };
