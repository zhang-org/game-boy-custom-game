// Ice Bumpers: everyone slides over a frozen pond in a rubber tube. Bump the others into the water. Last one on the ice wins.
// A is a dash: it knocks others far away, and needs 1.2 seconds to fill up again (the tube gets its color back).
// The edge of the ice cracks, blinks and falls in five steps, until there is room for only one. The last two melt away instead of breaking, so the one in the middle stays longest.
// Twice a round a present falls on the ice: whoever gets it has a big heavy tube for 5 seconds.
// Out? Throw snowballs from the shore: + moves your target, A throws. A hit pushes away from the thrower, and only half as far on the last bit of ice.
// A point for everyone you outlast, and with 3 or more players one for everyone you knock in (also from the shore). Falling within 0.1 seconds of each other counts as the same moment.
// 2 players: first to 3 rounds (at most 5, and up to 2 more when it's a tie). 3 or 4: 4 rounds. 5 to 8: 3 rounds.
// Teams: the last team with someone on the ice gets a point. First to 3 (5 people or more: first to 2). Bumping a team mate mostly stops you, and your
// snowballs fly past them. The smaller team starts with big tubes.
// The pond is a real circle in the rules, so every seat is equal. Only the picture is flattened.
#include "../park.h"

enum { U = 4096,                // one pixel
       RAD = 11,                // a tube
       THRUST = 190, DASH = U * 19 / 10, KNOCK = U * 3 / 10, TOP = U * 4,
       HOT = 18, COOL = 72,     // frames: a dash hits hard, until the next dash
       BIG = 300, BIG_RAD = 16, DROP = 80, // frames a big tube lasts, its size, how long a present falls
       FLY = 50, PUSH = U * 13 / 10, BLAME = 120, // a snowball; how long after a hit falling in is the hitter's point
       STEPS = 5, WARN = 110, SAME = 6, CY = 99,
       START = 40,              // frames at the start of a round without a dash: first look around
       SOON = 10,               // frames: A pressed this short before the dash is ready still counts
       CHEER = 90, GET_READY = 60 };
enum { READY, PLAY, END };
typedef struct {
    int32_t x, y, vx, vy;       // from the middle of the pond
    int32_t dir;                // where they look, as an angle
    int32_t cool, hot, hit;     // frames left
    int32_t out;                // the frame they fell, 0: still on the ice
    int32_t total, won;         // points before this round, points this round
    int32_t playing;
    int32_t big;                // frames left
    int32_t by, by_t;           // who hit them last (a bit for each seat) and when
    int32_t knocks, plus;       // people knocked in this round, frames left of the "+1"
    int32_t aim_x, aim_y;       // out: the target, in pixels * 2 from the middle of the pond
    int32_t fly, to_x, to_y;    // the snowball: frames until it lands, and where
    int32_t want, threw, grew;  // A was pressed a moment ago, threw a snowball this round, frames left of "Big!"
} Tube;
typedef struct { int32_t x, y, t, big; } Bang;
typedef struct {
    Tube tube[MAXP];
    Bang bang[8];
    int32_t next_bang, round, phase, t, fallen, last_out, size;
    int32_t gift, gift_x, gift_y; // the frame the present lands (0: none), and where
    int32_t ice;                // how far the ice goes now, in pixels
    int32_t cues;               // seat sounds made this frame
    int32_t wins[2], winner;    // teams: rounds won, and who won this round (-1: draw)
} Bumpers;

static int rounds(const Match *m) { return m->teams ? m->players <= 4 ? 5 : 3 : m->players <= 2 ? 5 : m->players <= 4 ? 4 : 3; }
static int length(const Match *m) { return m->players <= 2 ? 900 : m->players <= 4 ? 1140 : 1440; }
static int radius(const Bumpers *g, int fallen) { return g->size - (g->size - 8) * fallen / STEPS; }
static int fall_time(const Match *m, int step) { return length(m) * (step + 2) / (STEPS + 1); } // when step 0, 1, ... falls

// Sounds for one seat: at most 3 a frame. The Match keeps only 8 sounds, and the shared ones (ice, splash, bells) must not be pushed out
static void cue(Bumpers *g, Match *m, int id, int p) { if (g->cues < 3) { g->cues++; sfx(m, id, p); } }
static int mates(const Match *m, int p, int q) { return m->teams && m->team[p] == m->team[q]; }
static int rad(const Tube *a) { return a->big ? BIG_RAD : RAD; }
static int out_for(const Bumpers *g, const Tube *a) { return g->phase == END ? g->t + SAME + g->last_out - a->out : g->t - a->out; }
static void hit_by(const Bumpers *g, Tube *a, int p) { // two hits in the same frame both count
    if (a->by_t != g->t) a->by = 0;
    a->by |= 1 << p;
    a->by_t = g->t;
}
// where people dry off, on the screen
static void shore(const Bumpers *g, const Match *m, int p, int *x, int *y) {
    int spot = 0;
    for (int q = 0; q < p; q++) spot += g->tube[q].playing && (!m->teams || mates(m, p, q));
    if (m->teams) spot = spot * 2 + m->team[p]; // red left, blue right
    int near = spot >> 2;
    *x = near ? 11 : 31;
    *y = spot & 2 ? near ? 157 : 168 : near ? 36 : 27;
    if (spot & 1) *x = 239 - *x;
}

// How long the smaller team starts with big tubes: alone all round. Measured with bots: about even chances
static int help(int few) { return few == 1 ? 1500 : few == 2 ? 720 : 660; }

static void next_round(Bumpers *g, Match *m) {
    int order[MAXP] = { 0 }, n = 0, turn = rnd(m, 256), red = team_count(m, 0), blue = team_count(m, 1);
    g->phase = READY;
    g->t = g->fallen = g->last_out = g->gift = 0;
    g->ice = g->size;
    memset(g->bang, 0, sizeof g->bang);
    for (int p = 0; p < MAXP; p++) {
        int total = m->score[p];
        g->tube[p] = (Tube){ .total = total, .playing = m->here[p], .cool = START };
        if (m->here[p]) order[n++] = p;
    }
    for (int i = n - 1; i > 0; i--) { int j = rnd(m, i + 1), o = order[i]; order[i] = order[j]; order[j] = o; }
    if (m->teams) { // red on the left half, blue on the right
        int at = 0, old[MAXP];
        memcpy(old, order, sizeof old);
        for (int k = 0; k < 2; k++) for (int i = 0; i < n; i++) if (m->team[old[i]] == k) order[at++] = old[i];
        turn = 128 - (red - 1) * 128 / n;
        for (int i = 0; i < n && red != blue; i++) {
            Tube *a = &g->tube[order[i]];
            if (m->team[order[i]] != (blue < red)) continue;
            a->big = help(red < blue ? red : blue);
            a->grew = 45;
        }
    }
    for (int i = 0; i < n; i++) { // a circle, everyone looks at the middle
        Tube *a = &g->tube[order[i]];
        int angle = turn + i * 256 / n, far = g->size * 62 / 100;
        a->x = icos(angle) * far * (U / 256);
        a->y = isin(angle) * far * (U / 256);
        a->dir = (angle + 128) & 255;
    }
}
static void start(void *state, Match *m) {
    Bumpers *g = state;
    g->size = 56 + 6 * clampi(m->players, 2, 8);
    next_round(g, m);
    g->phase = PLAY; // the shared countdown was enough
}

static void bang(Bumpers *g, int x, int y, int big) { g->bang[g->next_bang++ & 7] = (Bang){ x, y, g->t, big }; g->next_bang &= 7; }

static void controls(Bumpers *g, Match *m) {
    for (int p = 0; p < MAXP; p++) {
        Tube *a = &g->tube[p];
        if (a->hit) a->hit--;
        if (a->big) a->big--;
        if (a->hot) a->hot--;
        if (a->grew) a->grew--;
        if (a->want) a->want--;
        if (m->pressed[p] & BTN_A) a->want = SOON;
        if (a->cool && !--a->cool && a->playing && m->here[p]) cue(g, m, SFX_GLINT, p);
        if (!a->playing || a->out) continue;
        int h = m->held[p], dx = !!(h & BTN_RIGHT) - !!(h & BTN_LEFT), dy = !!(h & BTN_DOWN) - !!(h & BTN_UP);
        if (dx || dy) {
            a->dir = dx ? dy ? dx > 0 ? dy > 0 ? 32 : 224 : dy > 0 ? 96 : 160 : dx > 0 ? 0 : 128 : dy > 0 ? 64 : 192;
            int push = a->big ? THRUST * 3 / 4 : THRUST;
            a->vx += icos(a->dir) * push / 256;
            a->vy += isin(a->dir) * push / 256;
        }
        if (a->want && !a->cool) {
            a->want = 0;
            a->vx += icos(a->dir) * (DASH / 256);
            a->vy += isin(a->dir) * (DASH / 256);
            a->cool = COOL;
            a->hot = HOT;
            cue(g, m, SFX_WHOOSH, p);
        }
    }
}

// Everyone who is out throws snowballs. More people out: everyone throws less often, but nobody waits longer than 2.5 seconds.
static void snowballs(Bumpers *g, Match *m) {
    int outs = 0;
    for (int p = 0; p < MAXP; p++) outs += m->here[p] && g->tube[p].playing && g->tube[p].out;
    for (int p = 0; p < MAXP; p++) {
        Tube *a = &g->tube[p];
        if (!a->playing || !a->out || !m->here[p] || g->t - a->out < 30) continue; // the target shows up after 0.5 s: keys held while falling must not move it
        int h = m->held[p], x = a->aim_x + 5 * (!!(h & BTN_RIGHT) - !!(h & BTN_LEFT)), y = a->aim_y + 5 * (!!(h & BTN_DOWN) - !!(h & BTN_UP));
        a->aim_x = clampi(x, -2 * g->size, 2 * g->size);
        a->aim_y = clampi(y, -2 * g->size, 2 * g->size);
        if (a->want && !a->cool) {
            a->want = 0;
            a->threw = 1;
            a->cool = 60 + 30 * (outs < 3 ? outs : 3);
            a->fly = FLY;
            a->to_x = a->aim_x / 2 * U; a->to_y = a->aim_y / 2 * U;
            cue(g, m, SFX_WHOOSH, p);
        } else if (a->fly && !--a->fly) {
            int sx, sy;
            shore(g, m, p, &sx, &sy);
            int dir = iatan(a->to_y / U - (sy - CY) * 16 / 11, a->to_x / U - (sx - 120));
            bang(g, a->to_x, a->to_y, 1);
            int hits = 0;
            for (int q = 0; q < MAXP; q++) {
                Tube *b = &g->tube[q];
                int64_t dx = b->x - a->to_x, dy = b->y - a->to_y, reach = (rad(b) + 6) * U;
                if (!b->playing || b->out || mates(m, p, q) || dx * dx + dy * dy > reach * reach) continue;
                int push = b->big || g->fallen >= STEPS - 1 ? PUSH / 2 : PUSH; // the last duel is for the people on the ice
                b->vx += icos(dir) * (push / 256);
                b->vy += isin(dir) * (push / 256);
                b->hit = 34;
                hit_by(g, b, p);
                hits++;
                cue(g, m, SFX_SMASH, q);
            }
            cue(g, m, hits ? SFX_SMASH : SFX_LAND, p);
        }
    }
}

// Presents fall twice a round, somewhere halfway to the edge. The closest one who touches it gets it.
static void presents(Bumpers *g, Match *m) {
    if (g->t == length(m) / 6 || g->t == length(m) / 2) {
        int angle = rnd(m, 256), far = radius(g, g->fallen + 1) / 2;
        g->gift = g->t + DROP;
        g->gift_x = icos(angle) * far * (U / 256);
        g->gift_y = isin(angle) * far * (U / 256);
        sfx(m, SFX_BELLS, EVERYONE);
    }
    if (!g->gift || g->t < g->gift) return;
    int64_t best = 0, r = (int64_t)(g->ice + 2) * U;
    int who = -1;
    if ((int64_t)g->gift_x * g->gift_x + (int64_t)g->gift_y * g->gift_y > r * r) { g->gift = 0; return; } // its ice fell
    for (int p = 0; p < MAXP; p++) {
        const Tube *a = &g->tube[p];
        int64_t dx = a->x - g->gift_x, dy = a->y - g->gift_y, d = dx * dx + dy * dy, reach = (rad(a) + 7) * U;
        if (!a->playing || a->out || d > reach * reach) continue;
        if (who < 0 || d < best) { who = p; best = d; }
    }
    if (who < 0) return;
    if (g->tube[who].big < BIG) g->tube[who].big = BIG;
    g->tube[who].grew = 45;
    g->gift = 0;
    sfx(m, SFX_PERFECT, who);
}

// Everyone against everyone, from where they are now. The changes are added up and used together, so no seat goes first.
static void collide(Bumpers *g, Match *m) {
    int px[MAXP] = { 0 }, py[MAXP] = { 0 }, ix[MAXP] = { 0 }, iy[MAXP] = { 0 }, done[MAXP] = { 0 };
    for (int p = 0; p < MAXP; p++) for (int q = p + 1; q < MAXP; q++) {
        Tube *a = &g->tube[p], *b = &g->tube[q];
        if (!a->playing || !b->playing || a->out || b->out) continue;
        int dx = b->x - a->x, dy = b->y - a->y;
        int both = (rad(a) + rad(b)) * U;
        if (abs(dx) >= both || abs(dy) >= both) continue;
        int d = isqrt((int64_t)dx * dx + (int64_t)dy * dy);
        if (d >= both) continue;
        int nx = d ? dx * 256LL / d : 256, ny = d ? dy * 256LL / d : 0, apart = (both - d) / 2;
        px[p] -= apart / 256 * nx; py[p] -= apart / 256 * ny;
        px[q] += apart / 256 * nx; py[q] += apart / 256 * ny;
        int va = (a->vx * nx + a->vy * ny) / 256, vb = (b->vx * nx + b->vy * ny) / 256, v = va - vb; // speed toward each other
        if (v <= 0) continue;
        if (mates(m, p, q)) { // the one who bumps stops, the other hardly moves
            int slow = v / 8, a_bumps = abs(va) > abs(vb), b_bumps = abs(vb) > abs(va), to_a = a_bumps ? v - slow : b_bumps ? slow : v / 2;
            ix[p] -= to_a / 16 * nx / 16; iy[p] -= to_a / 16 * ny / 16;
            ix[q] += (v - to_a) / 16 * nx / 16; iy[q] += (v - to_a) / 16 * ny / 16;
            if (v > U / 2) { cue(g, m, SFX_BUMP, p); cue(g, m, SFX_BUMP, q); bang(g, (a->x + b->x) / 2, (a->y + b->y) / 2, 0); }
            continue;
        }
        int hard_a = a->hot && va > U / 2, hard_b = b->hot && -vb > U / 2; // who rams whom
        int to_b = v * 15 / 16 + hard_a * KNOCK, to_a = v * 15 / 16 + hard_b * KNOCK;
        if (hard_a && !hard_b) to_a = to_a * 3 / 4; // you keep rolling a little
        if (hard_b && !hard_a) to_b = to_b * 3 / 4;
        if (a->big && !b->big) { to_a /= 2; to_b = to_b * 5 / 4; } // the heavy one hardly moves
        if (b->big && !a->big) { to_b /= 2; to_a = to_a * 5 / 4; }
        if (v > U / 2) { hit_by(g, a, q); hit_by(g, b, p); }
        ix[p] -= to_a / 16 * nx / 16; iy[p] -= to_a / 16 * ny / 16;
        ix[q] += to_b / 16 * nx / 16; iy[q] += to_b / 16 * ny / 16;
        if (hard_a) { b->hit = 34; done[p] = 1; }
        if (hard_b) { a->hit = 34; done[q] = 1; }
        if (hard_a || hard_b) { cue(g, m, SFX_BODYCHECK, p); cue(g, m, SFX_BODYCHECK, q); }
        else if (v > U / 2) { cue(g, m, SFX_BOUNCE, p); cue(g, m, SFX_BOUNCE, q); }
        if (v > U / 2) bang(g, (a->x + b->x) / 2, (a->y + b->y) / 2, hard_a || hard_b);
    }
    for (int p = 0; p < MAXP; p++) {
        Tube *a = &g->tube[p];
        a->x += px[p]; a->y += py[p];
        a->vx += ix[p]; a->vy += iy[p];
        if (done[p]) a->hot = 0;
        int v = isqrt((int64_t)a->vx * a->vx + (int64_t)a->vy * a->vy);
        if (v > TOP) { a->vx = (int64_t)a->vx * TOP / v; a->vy = (int64_t)a->vy * TOP / v; }
    }
}

static int off_ice(const Bumpers *g, const Tube *a) {
    int64_t r = (g->ice + 2) * U;
    return (int64_t)a->x * a->x + (int64_t)a->y * a->y > r * r;
}

// Teams: the last one of each team to fall decides. score() gives everyone of a team the team's points.
static int team_winner(const Bumpers *g, const Match *m) {
    int last[2] = { 0 };
    for (int p = 0; p < MAXP; p++) {
        const Tube *a = &g->tube[p];
        int until = a->out ? a->out : 1 << 20;
        if (a->playing && until > last[m->team[p]]) last[m->team[p]] = until;
    }
    return abs(last[0] - last[1]) < SAME ? -1 : last[1] > last[0];
}
static void score(const Bumpers *g, Match *m) { for (int p = 0; p < MAXP; p++) m->score[p] = g->wins[m->team[p]]; }

// After a round: is the game over?
static int finished(const Bumpers *g, const Match *m) {
    int best = -1, tie = 0, all = rounds(m);
    if (!m->teams && m->players > 2) return g->round >= all;
    for (int i = 0; i < (m->teams ? 2 : MAXP); i++) {
        int s = m->teams ? g->wins[i] : m->score[i];
        if (!m->teams && !m->here[i]) continue;
        tie = s == best || (tie && s < best);
        if (s > best) best = s;
    }
    return best > all / 2 || g->round >= all + (tie ? 2 : 0);
}

static void step(void *state, Match *m) {
    Bumpers *g = state;
    g->t++;
    g->cues = 0;
    for (int p = 0; p < MAXP; p++) if (g->tube[p].plus) g->tube[p].plus--;
    if (m->teams && (!team_count(m, 0) || !team_count(m, 1))) { // a whole team left: the team that stays wins
        int stays = team_count(m, 1) > 0;
        if (g->wins[stays] <= g->wins[!stays]) g->wins[stays] = g->wins[!stays] + 1;
        score(g, m);
        m->over = 1;
        return;
    }
    if (count_here(m) < 2) { m->over = 1; return; }
    if (g->phase == READY) {
        if (g->t >= GET_READY) { g->phase = PLAY; g->t = 0; sfx(m, SFX_GO, EVERYONE); }
        return;
    }
    if (g->phase == END) {
        for (int p = 0; p < MAXP; p++) { // the winner slides to a stop, and can't fall in anymore
            Tube *a = &g->tube[p], old = *a;
            if (!a->playing || a->out) continue;
            a->x += a->vx; a->y += a->vy;
            a->vx -= a->vx / 8; a->vy -= a->vy / 8;
            if (off_ice(g, a)) { a->x = old.x; a->y = old.y; a->vx = a->vy = 0; }
        }
        if (g->t < CHEER) return;
        g->round++;
        if (finished(g, m)) { g->round--; m->over = 1; }
        else next_round(g, m);
        return;
    }
    controls(g, m);
    snowballs(g, m);
    presents(g, m);
    collide(g, m);
    int alive = 0, side[2] = { 0 }, splash = 0, noise = 0; // sounds for everyone come last: only the newest 8 are kept
    if (g->fallen < STEPS) {
        int left = fall_time(m, g->fallen) - g->t;
        if (left == WARN) noise = SFX_RUMBLE;
        if (left <= 0) { g->fallen++; noise = SFX_CRUMBLE; }
    }
    if (g->fallen < STEPS - 1) g->ice = radius(g, g->fallen);
    else if (g->ice > radius(g, g->fallen) && g->t % 3 == 0) g->ice--;
    int before = 0;
    for (int p = 0; p < MAXP; p++) before += g->tube[p].playing && !g->tube[p].out;
    int won = before == 1 && g->t - g->last_out >= SAME; // the last one can't fall in anymore
    for (int p = 0; p < MAXP; p++) {
        Tube *a = &g->tube[p];
        if (!a->playing || a->out) continue;
        a->x += a->vx; a->y += a->vy;
        int drag = a->hot ? 18 : 48;
        a->vx -= a->vx / drag; a->vy -= a->vy / drag;
        if (!m->here[p] || (off_ice(g, a) && !won)) {
            a->out = g->last_out = g->t;
            splash = 1;
            a->cool = 45; // until the first snowball
            if (!m->here[p]) continue;
            sfx(m, SFX_HURT, p);
            if (m->players > 2 && a->by && g->t - a->by_t < BLAME) for (int q = 0; q < MAXP; q++) if (a->by >> q & 1) {
                g->tube[q].knocks++;
                g->tube[q].plus = 50;
                sfx(m, SFX_POINT, q);
            }
        } else { alive++; side[m->team[p] & 1]++; }
    }
    if (splash) sfx(m, SFX_SPLASH, EVERYONE);
    if (noise) sfx(m, noise, EVERYONE);
    if (m->teams) score(g, m);
    else for (int p = 0; p < MAXP; p++) { // the score is always right, also in the middle of a round
        Tube *a = &g->tube[p];
        if (!a->playing) continue;
        a->won = 0;
        for (int q = 0; q < MAXP; q++) {
            const Tube *b = &g->tube[q];
            if (b->playing && b->out && (a->out ? a->out : g->t) - b->out >= SAME) a->won++;
        }
        m->score[p] = a->total + a->won + a->knocks;
    }
    if (((m->teams ? !side[0] || !side[1] : alive <= 1) && g->t - g->last_out >= SAME) || g->t > length(m) + 120) {
        g->winner = m->teams ? team_winner(g, m) : -1;
        if (g->winner >= 0) { g->wins[g->winner]++; score(g, m); }
        g->phase = END;
        g->t = 0;
        sfx(m, (m->teams ? g->winner >= 0 : alive == 1) ? SFX_CHEER : SFX_AWW, EVERYONE);
    }
}

// ---- the picture
#define WATER RGB(16, 32, 80)
#define WAVE RGB(40, 72, 136)
#define FOAM RGB(144, 200, 240)
#define ICE RGB(200, 232, 248)
#define ICE_EDGE RGB(88, 144, 200)
#define CRACK RGB(72, 120, 184)
#define SNOW RGB(240, 248, 248)
#define SNOW_DIM RGB(168, 192, 224)
static int flat(int y) { return y * 11 / 16; }
static int sx(int x) { return 120 + (x >> 12); }
static int sy(int y) { return CY + (int)((int64_t)y * 11 / 16 >> 12); }

// Half of a tube: the back goes behind the person, the front over their legs. full: 0 to 256, how much of the dash is back.
static void tube(int cx, int cy, int color, int dark, int front, int spin, int full, int flash, int big) {
    int k = big ? 8 : 16, w = big ? 17 : 12; // a big one is 1.4 times as wide
    for (int y = front ? 0 : 4 - w; y <= (front ? w - 2 : -1); y++) for (int x = -w; x <= w; x++) {
        int out = (x * x * 81 + y * y * 144) * k / 16, low = (x * x * 81 + (y - 2) * (y - 2) * 144) * k / 16, in = (x * x * 16 + (y + 1) * (y + 1) * 36) * k / 16, c;
        if (out > 11800 && (y < 0 || low > 11800)) continue;
        if (in < 16 * 36) c = RGB(32, 40, 72);                                  // the hole
        else if ((y >= 0 ? low : out) > 9700) c = RGB(16, 24, 48);             // the outline
        else if (out > 8300 && y > 0) c = dark;                        // the side
        else {
            int a = iatan(y * 3, x * 2);
            c = ((a + 64) & 255) >= full ? dark : flash ? RGB(248, 248, 248) : ((a + spin) & 63) < 18 ? RGB(248, 248, 248) : color;
        }
        rect(cx + x, cy + y, 1, 1, c);
    }
}

static void rider(const Bumpers *g, const Match *m, int p, int me) {
    const Tube *a = &g->tube[p];
    int x = sx(a->x), y = sy(a->y), win = g->phase == END, side = a->dir != 64 && a->dir != 192;
    int f = win ? MINI_CHEER : a->hit ? MINI_HIT : side && g->phase == PLAY && (a->dir + 32) % 128 <= 64 ? MINI_SIDE : a->dir > 128 ? MINI_UP : MINI_DOWN;
    int hop = win ? abs(isin(g->t * 6)) / 50 : a->hit > 24 ? 34 - a->hit : a->hit > 14 ? a->hit - 14 : 0;
    if (a->hit) x += a->hit / 2 % 2;
    if (a->hot) for (int i = 1; i < 4; i++) // snow behind a dash
        sprite(&art_puff, i - 1, x - icos(a->dir) * i * 7 / 256, y + 4 - flat(isin(a->dir) * i * 7 / 256), 0);
    int big = a->big > 0, color = color_of(m, p), dark = shade_of(m, p);
    disc(x, y + 5, big ? 17 : 12, big ? 11 : 7, CRACK);
    y -= hop / 2;
    // a big tube blinks white when it is almost over
    int full = 256 - a->cool * 256 / COOL, flash = a->hot > HOT - 5 || (big && a->big < 60 && a->big / 5 % 2), spin = (a->x + a->y) / U * 3;
    tube(x, y, color, dark, 0, spin, full, flash, big);
    sprite(&art_mini[m->who[p]], f, x, y - 6, a->dir > 64 && a->dir < 192);
    tube(x, y, color, dark, 1, spin, full, flash, big);
    if (a->hit) for (int i = 0; i < 3; i++) { // dizzy stars
        int t = a->hit * 8 + i * 85, u = x + icos(t) * 10 / 256, v = y - 14 + isin(t) * 3 / 256;
        rect(u - 1, v, 3, 1, RGB(248, 224, 48)); rect(u, v - 1, 1, 3, RGB(248, 224, 48));
    }
    if (p == me && y >= 34) sprite(&art_arrow, m->tick / 16 & 1, x, y < 41 ? 20 : y - 21, 0); // closer to the top it would be behind the score: low_arrow()
}
// you, at the very top: the arrow is under you and points up
static void low_arrow(const Bumpers *g, const Match *m, int me) {
    const Tube *a = &g->tube[me];
    int x = sx(a->x), y = sy(a->y);
    if (y >= 34) return;
    y += (a->big ? 18 : 13) + (m->tick / 16 & 1);
    for (int e = 1; e >= 0; e--) { // e: the dark edge
        int c = e ? RGB(40, 40, 56) : RGB(248, 200, 32);
        for (int i = 0; i < 5; i++) rect(x - i - e, y + i - e, 2 * i + 1 + 2 * e, 1 + 2 * e, c);
        rect(x - 2 - e, y + 5 - e, 5 + 2 * e, 3 + 2 * e, c);
    }
}
// Someone who just fell in, behind the ice or in front of it. Who left the game didn't fall
static int sinking(const Bumpers *g, int p) { return g->tube[p].playing && g->tube[p].out && out_for(g, &g->tube[p]) <= 50 && off_ice(g, &g->tube[p]); }
static int in_front(const Bumpers *g, int p) { return g->tube[p].y > g->ice * (U / 2); }
static void sink(const Bumpers *g, const Match *m, int p) {
    const Tube *a = &g->tube[p];
    int s = out_for(g, a);
    if (s < 12) tube(sx(a->x), sy(a->y) + 3 + s / 2, color_of(m, p), shade_of(m, p), 0, 0, 256, 0, 0);
}
static void drops(const Bumpers *g, int p) {
    const Tube *a = &g->tube[p];
    int s = out_for(g, a), x = sx(a->x), y = sy(a->y) + 3;
    if (s < 26) for (int i = 0; i < 9; i++) {
        int u = x + (i - 4) * s / 4, v = y - s * (3 + i % 3) / 3 + s * s / 14;
        disc(u, v, 2, 2, i % 2 ? FOAM : SNOW);
    }
}
static void shore_spot(const Bumpers *g, const Match *m, int p, int *x, int *y) { // shore(), but the top two stand a bit lower: their arrow was behind the score
    shore(g, m, p, x, y);
    if (*y < 30) *y += 4;
}

static void dot(const Match *m, const Tube *a, int p, int x, int me) { // in the score: crossed out when they fell in
    if (p == me) frame(x - 6, 1, 13, 13, RGB(248, 224, 48));
    disc(x, 7, 4, 4, a->out ? shade_of(m, p) : color_of(m, p));
    if (a->out) { line(x - 3, 4, x + 3, 10, RGB(248, 248, 248)); line(x + 3, 4, x - 3, 10, RGB(248, 248, 248)); }
    else disc(x, 7, 1, 1, RGB(16, 24, 48));
}

// Where to say who won: at the top, or lower if that hides someone on the ice (where they slide to) and the lower place doesn't
static int banner(const Bumpers *g, const Match *m, const char *t, int me) {
    int top = 0, low = 0;
    for (int p = 0; p < MAXP; p++) {
        const Tube *a = &g->tube[p];
        int x = sx(a->x + a->vx * 8), y = sy(a->y + a->vy * 8);
        if (!a->playing || a->out || !m->here[p] || abs(x - 120) > text_width(t) + 10) continue;
        top |= y < (p == me ? 66 : 57); // you have an arrow
        low |= y > 97 && y < 147;
    }
    return top && !low ? 122 : 31; // not lower: "Finish!" comes there
}

static void draw(const void *state, const Match *m, int me) {
    const Bumpers *g = state;
    char t[40];
    int r = g->ice;
    int since = g->phase == PLAY && g->fallen ? g->t - fall_time(m, g->fallen - 1) : 999;
    int shake = since < 14 ? (since & 2) - 1 : 0, cx = 120 + shake;
    // water
    fill(WATER);
    for (int i = 0; i < 66; i++) {
        int x = (i * 73 + m->tick / 12 * (i % 3 ? 1 : -1) + 480) % 256 - 8, y = 16 + i * 5 / 2;
        rect(x, y, 5 + i % 4, 1, WAVE); rect(x + 2, y + 1, 3 + i % 3, 1, RGB(24, 48, 104));
    }
    // snowy corners, where people dry off
    for (int i = 0; i < 4; i++) {
        int x = i & 1 ? 239 : 0, y = i & 2 ? 182 : 16;
        disc(x, y + 3, 50, 34, RGB(8, 16, 48)); disc(x, y + 2, 49, 33, SNOW_DIM); disc(x, y, 48, 32, SNOW);
    }
    sprite(&art_obstacles, 0, 3, 24, 0); sprite(&art_obstacles, 1, 236, 24, 0);
    // the piece that just fell, floating away
    if (since < 50) for (int i = 0; i < 22; i++) {
        int a = i * 256 / 22, far = (r + radius(g, g->fallen - 1)) / 2 + since / 8 + i % 3 * 3, s = (50 - since) * (7 + i % 3) / 50;
        int x = cx + icos(a) * far / 256, y = CY + 3 + flat(isin(a) * far / 256) + since / 10;
        disc(x, y + 1, s, flat(s), ICE_EDGE); disc(x, y, s, flat(s), ICE);
    }
    // people who fell in: the rings are in the water, so the ice goes over them, and over who fell in behind it
    for (int p = 0; p < MAXP; p++) if (sinking(g, p)) {
        int s = out_for(g, &g->tube[p]), x = sx(g->tube[p].x), y = sy(g->tube[p].y) + 3;
        ellipse(x, y, 6 + s / 3, 4 + s / 5, FOAM); ellipse(x, y, 3 + s / 4, 2 + s / 6, WAVE);
        if (!in_front(g, p)) sink(g, m, p);
    }
    // the ice: foam, a thick edge, the top, and lines where it will break
    int foam = m->tick / 20 % 3;
    ellipse(cx, CY + 4, r + 4 + foam, flat(r) + 3 + foam, WAVE);
    disc(cx, CY + 6, r + 1, flat(r) + 1, RGB(8, 16, 48)); disc(cx, CY + 4, r + 1, flat(r) + 1, ICE_EDGE); disc(cx, CY, r + 1, flat(r) + 1, SNOW);
    int left = g->fallen < STEPS ? fall_time(m, g->fallen) - g->t : 9999, warn = g->phase == PLAY && left <= WARN;
    int blink = warn && left / (left > 50 ? 10 : 5) % 2;
    disc(cx, CY, r - 1, flat(r) - 1, blink ? RGB(248, 160, 152) : warn ? RGB(168, 208, 240) : ICE);
    if (warn) {
        int in = radius(g, g->fallen + 1);
        for (int i = 0; i < 18; i++) { // the cracks grow from the outside
            int a = i * 256 / 18 + i % 3 * 3, ox = 0, oy = 0, reach = clampi((WARN - left) / 8, 1, 4);
            for (int k = 0; k <= reach; k++) {
                int far = r - (r - in) * k / 4, b = a + (k & 1 ? 4 : -2), x = cx + icos(b) * far / 256, y = CY + flat(isin(b) * far / 256);
                if (k) { line(ox, oy, x, y, CRACK); line(ox, oy + 1, x, y + 1, SNOW); }
                ox = x; oy = y;
            }
        }
        disc(cx, CY, in, flat(in), ICE);
        ellipse(cx, CY, in, flat(in), CRACK);
    }
    for (int i = g->fallen + 1 + warn; i <= STEPS; i++) ellipse(cx, CY, radius(g, i), flat(radius(g, i)), RGB(168, 208, 240));
    for (int i = 0; i < 9; i++) { // shine and skate marks
        int a = i * 101, far = 14 + i * 37 % 88, x = cx + icos(a) * far / 256, y = CY + flat(isin(a) * far / 256);
        if (far + 12 < (warn ? radius(g, g->fallen + 1) : r)) { line(x - 4, y + 2, x + 4, y - 2, SNOW); line(x - 1, y + 3, x + 4, y, SNOW); }
    }
    // flat on the ground, under everybody: the present's shadow, the snowballs' shadows, and the help text
    int gift = g->gift && g->phase == PLAY, drop = gift ? clampi(g->gift - g->t, 0, DROP) : 0, gx = sx(g->gift_x), gy = sy(g->gift_y);
    if (gift) {
        disc(gx, gy + 5, 9 - drop / 14, 4 - drop / 30, CRACK);
        if (!drop || drop / 8 % 2) ellipse(gx, gy + 4, 14, 9, RGB(216, 40, 40));
    }
    for (int p = 0; p < MAXP; p++) {
        const Tube *a = &g->tube[p];
        int x, y, s = FLY - a->fly;
        if (g->phase != PLAY || !a->playing || !a->out || !m->here[p] || !a->fly) continue;
        shore_spot(g, m, p, &x, &y);
        disc(x + (sx(a->to_x) - x) * s / FLY, y + (sy(a->to_y) - y) * s / FLY, 3, 2, CRACK);
    }
    int aiming = me >= 0 && g->phase == PLAY && m->here[me] && g->tube[me].playing && g->tube[me].out && out_for(g, &g->tube[me]) >= 30;
    // everything that stands on the ice, what's in front last: 0-9 people (or their splash), 10 the present
    uint8_t drawn[MAXP + 1] = { 0 };
    for (;;) {
        int best = -1, low = 0;
        for (int p = 0; p <= MAXP; p++) {
            int y = p < MAXP ? g->tube[p].y : g->gift_y;
            if (drawn[p] || (p == MAXP ? !gift || drop : g->tube[p].out ? !sinking(g, p) : !g->tube[p].playing || !m->here[p])) continue;
            if (best < 0 || y < low) { best = p; low = y; }
        }
        if (best < 0) break;
        drawn[best] = 1;
        if (best == MAXP) sprite(&art_present, 0, gx, gy - 2 - g->t / 16 % 2, 0);
        else if (!g->tube[best].out) rider(g, m, best, me);
        else { if (in_front(g, best)) sink(g, m, best); drops(g, best); }
    }
    if (aiming && m->players > 2 && !g->tube[me].threw && out_for(g, &g->tube[me]) >= 50) // after "Out!". Over the riders at the bottom, or they would cut it off
        text(120, 173, "+: Aim   A: Throw", YELLOW);
    if (drop) sprite(&art_present, 0, gx, gy - 2 - drop * 2, 0); // still in the air: over everybody
    if (me >= 0 && m->here[me] && g->tube[me].playing && !g->tube[me].out) low_arrow(g, m, me);
    for (int p = 0; p < MAXP; p++) if (g->phase == PLAY && g->tube[p].fly && m->here[p]) { // where snowballs will land, over the people: a tube that touches the ring at the end is hit
        int x = sx(g->tube[p].to_x), y = sy(g->tube[p].to_y), f = g->tube[p].fly, c = m->teams ? color_of(m, p) : RGB(224, 32, 32);
        ellipse(x, y, 7 + f / 5, 5 + f / 7, c); ellipse(x, y, 6 + f / 5, 4 + f / 7, c);
    }
    for (int i = 0; i < 8; i++) {
        const Bang *b = &g->bang[i];
        int s = g->t - b->t;
        if (g->phase != PLAY || !b->t || s < 0 || s >= (b->big ? 15 : 9)) continue;
        if (b->big) sprite(&art_splat, s / 5, sx(b->x), sy(b->y) - 4, 0);
        else sprite(&art_puff, s / 3, sx(b->x), sy(b->y) - 2, 0);
    }
    // everyone who is out, in the corners, and their snowballs
    for (int p = 0; p < MAXP; p++) {
        const Tube *a = &g->tube[p];
        int x, y;
        if (!a->playing || !a->out || !m->here[p] || out_for(g, a) < 30) continue;
        shore_spot(g, m, p, &x, &y);
        mini(m, p, g->phase == PLAY && a->fly > FLY - 16 ? MINI_THROW + 2 : MINI_DOWN, x, y, x > 120, -1);
        if (p == me) sprite(&art_arrow, m->tick / 16 & 1, x, y < 34 ? 20 : y - 14, 0);
    }
    for (int p = 0; p < MAXP; p++) {
        const Tube *a = &g->tube[p];
        int x, y;
        if (g->phase != PLAY || !a->playing || !a->out || !m->here[p] || !a->fly) continue;
        shore_spot(g, m, p, &x, &y);
        int s = FLY - a->fly, u = x + (sx(a->to_x) - x) * s / FLY, v = y + (sy(a->to_y) - y) * s / FLY;
        sprite(&art_fx, 3, u, v - 4 - s * a->fly / 14, 0);
    }
    if (aiming) { // your target, grey until you can throw
        const Tube *a = &g->tube[me];
        int x = 120 + a->aim_x / 2, y = CY + flat(a->aim_y / 2);
        for (int i = 0; i < 2; i++) { // a dark edge, then the color
            int c = !i ? RGB(16, 24, 48) : a->cool ? RGB(136, 144, 160) : color_of(m, me), e = !i;
            ellipse(x, y, 9 + e, 7 + e, c); ellipse(x, y, 8 - e, 6 - e, c);
            rect(x - 13 - e, y - e, 8 + 2 * e, 1 + 2 * e, c); rect(x + 6 - e, y - e, 8 + 2 * e, 1 + 2 * e, c);
            rect(x - e, y - 11 - e, 1 + 2 * e, 7 + 2 * e, c); rect(x - e, y + 5 - e, 1 + 2 * e, 7 + 2 * e, c);
        }
    }
    if (me >= 0 && g->tube[me].playing && m->here[me]) { // "+1" for knocking someone in, "Big!" for the present. Only your own: with 8 people it's busy enough
        const Tube *a = &g->tube[me];
        int x = sx(a->x), y = sy(a->y) - 30;
        if (a->out) { shore_spot(g, m, me, &x, &y); y += y < 90 ? 16 : -24; }
        if (a->plus && !m->teams) text(x, clampi(y - (50 - a->plus) / 6, 24, 168), "+1", YELLOW);
        else if (a->grew && !a->out) text(x, clampi(y - (45 - a->grew) / 6, 24, 168), "Big!", YELLOW);
    }
    int put[MAXP][2], labels = 0;
    for (int i = 0; i <= MAXP; i++) { // "Out!" over everything. Yours first, and never two on top of each other
        int p = i ? i - 1 : me, free = 1, end = g->phase == END;
        if (p < 0 || (i && p == me)) continue;
        const Tube *a = &g->tube[p];
        if (!a->playing || !a->out || !m->here[p] || out_for(g, a) >= 50 || (in_front(g, p) && out_for(g, a) < 20)) continue;
        // on the water's side, not over who pushed them. At the bottom that's where the splash is: after it
        int s = out_for(g, a), x = sx(a->x), y = sy(a->y) + (in_front(g, p) ? 14 - s / 8 : -8 - s / 4);
        x = clampi(x + (x - 120) / 12, 18, 222); y = clampi(y, end ? 56 : 24, end ? 154 : 171);
        for (int k = 0; k < labels; k++) free &= abs(put[k][0] - x) > 28 || abs(put[k][1] - y) > 11;
        for (int q = 0; q < MAXP && end; q++) { // at the end there's less room: not over the winner, or the text about them when that is low
            const Tube *b = &g->tube[q];
            if (b->playing && !b->out && m->here[q]) free &= (abs(sx(b->x) - x) > 24 || abs(sy(b->y) - 4 - y) > 18) && (y < 100 || sy(b->y + b->vy * 8) >= 66);
        }
        if (!free) continue;
        put[labels][0] = x; put[labels++][1] = y;
        text(x, y, "Out!", p == me ? RED : WHITE);
    }
    // the score
    rect(0, 0, GW, 15, RGB(16, 24, 48)); rect(0, 15, GW, 1, RGB(88, 144, 200));
    if (m->teams) for (int k = 0; k < 2; k++) { // the points in the middle, and a dot for everyone
        int at = 0, s = k ? 1 : -1;
        rect(k ? 121 : 99, 1, 20, 13, k ? RGB(56, 112, 232) : RGB(224, 56, 56));
        snprintf(t, sizeof t, "%d", (int)g->wins[k]);
        text(120 + s * 11, 8, t, WHITE);
        for (int p = 0; p < MAXP; p++) if (g->tube[p].playing && m->team[p] == k) dot(m, &g->tube[p], p, 120 + s * (34 + 16 * at++), me);
    } else {
        int n = 0, i = 0;
        for (int p = 0; p < MAXP; p++) n += g->tube[p].playing;
        for (int p = 0; p < MAXP; p++) {
            if (!g->tube[p].playing) continue;
            int x = 120 + (i++ * 2 - n + 1) * 14;
            if (p == me) { rect(x - 13, 1, 26, 13, RGB(56, 72, 120)); frame(x - 13, 1, 26, 13, RGB(248, 224, 48)); }
            dot(m, &g->tube[p], p, x - 6, -1);
            snprintf(t, sizeof t, "%d", (int)m->score[p]);
            text(x + 6, 8, t, p == me ? YELLOW : WHITE);
        }
    }
    if (g->phase == READY) {
        snprintf(t, sizeof t, g->round >= rounds(m) ? "Tiebreak!" : g->round == rounds(m) - 1 ? "Last round!" : "Round %d", (int)g->round + 1);
        text_big(120, me < 0 ? 32 : 167, t, YELLOW, 2); // at the top it hides your arrow. Who only watches has a line of help at the bottom
    } else if (g->phase == END && m->teams) {
        const char *say = g->winner < 0 ? "Draw!" : g->winner ? "Blue wins!" : "Red wins!";
        text_big(120, banner(g, m, say, me), say, YELLOW, 2);
    } else if (g->phase == END) {
        int winner = -1, on_ice = 0;
        for (int p = 0; p < MAXP; p++) if (g->tube[p].playing && !g->tube[p].out && m->here[p]) { winner = p; on_ice++; }
        if (on_ice != 1) winner = -1; // nobody, or the time was up. With 3 or more, the last one on the ice may not have the most points: "dry", not "wins"
        if (winner >= 0) snprintf(t, sizeof t, m->players > 2 ? winner == me ? "You're dry!" : "%s is dry!" : winner == me ? "You win!" : "%s wins!", names[m->who[winner]]);
        const char *say = winner >= 0 ? t : "Draw!";
        text_big(120, banner(g, m, say, me), say, YELLOW, 2);
        if (me >= 0 && g->tube[me].playing && g->tube[me].won + g->tube[me].knocks) {
            snprintf(t, sizeof t, "You: +%d", (int)(g->tube[me].won + g->tube[me].knocks));
            int w = text_width(t) + 8, bx = 120;
            for (int k = 0; k < 3; k++) {
                bx = k ? k == 1 ? 64 : 176 : 120; // not over someone who stands on the ice down there: to the left, or the right of them
                int free = 1;
                for (int p = 0; p < MAXP; p++) {
                    const Tube *b = &g->tube[p];
                    if (b->playing && !b->out && m->here[p] && sy(b->y) > 142 && abs(sx(b->x) - bx) < w / 2 + (b->big ? 19 : 14)) free = 0;
                }
                if (free) break;
            }
            rect(bx - 4 - text_width(t) / 2, 164, w, 14, RGB(16, 24, 48));
            text(bx, 171, t, WHITE);
        }
    }
}

// ---- the game picker and the how-to
static void icon(int x, int y, int tick) { // two people in tubes bump into each other
    int k = abs(isin(tick * 3)) * 9 / 512;
    rect(x, y, 48, 32, WATER);
    rect(x, y + 9, 48, 19, ICE); rect(x, y + 8, 48, 1, SNOW); rect(x, y + 28, 48, 2, ICE_EDGE);
    for (int i = 0; i < 2; i++) {
        int cx = x + (i ? 31 + k : 16 - k), c = i ? RGB(48, 104, 232) : RGB(224, 48, 48), dark = i ? RGB(24, 56, 144) : RGB(136, 24, 32);
        tube(cx, y + 19, c, dark, 0, i * 20, 256, 0, 0);
        sprite(&art_mini[i ? CHARLY : ADAM], k < 2 ? MINI_HIT : MINI_SIDE, cx, y + 13, i);
        tube(cx, y + 19, c, dark, 1, i * 20, 256, 0, 0);
    }
    if (k < 2) for (int i = 0; i < 8; i++) line(x + 24, y + 9, x + 24 + icos(i * 32) * (i & 1 ? 4 : 8) / 256, y + 9 + isin(i * 32) * (i & 1 ? 4 : 8) / 256, RGB(248, 208, 32));
}

static int go(const Tube *a, int x, int y) { // slide to a place (in pixels) and brake there
    int dx = x - (a->x + a->vx * 22) / U, dy = y - (a->y + a->vy * 22) / U;
    return (dx > 4 ? BTN_RIGHT : dx < -4 ? BTN_LEFT : 0) | (dy > 4 ? BTN_DOWN : dy < -4 ? BTN_UP : 0);
}
static int demo(const void *state, const Match *m, int p, int line) {
    const Bumpers *g = state;
    const Tube *a = &g->tube[p];
    int x = a->x / U, y = a->y / U, tap = m->tick & 8 ? BTN_A : 0, near = -1, best = 0;
    if (g->phase != PLAY) return 0;
    for (int q = 0; q < MAXP; q++) { // the closest one to bump
        const Tube *b = &g->tube[q];
        int dx = (b->x - a->x) / U, dy = (b->y - a->y) / U, d = dx * dx + dy * dy;
        if (q != p && b->playing && !b->out && !mates(m, p, q) && (near < 0 || d < best)) { near = q; best = d; }
    }
    if (a->out) { // a snowball: first aim, then throw
        if (near < 0) return 0;
        const Tube *b = &g->tube[line == 2 && !g->tube[3].out ? 3 : near];
        int dx = b->x / U * 2 - a->aim_x, dy = b->y / U * 2 - a->aim_y;
        if (line >= 0 && p) return 0;
        return (dx > 5 ? BTN_RIGHT : dx < -5 ? BTN_LEFT : 0) | (dy > 5 ? BTN_DOWN : dy < -5 ? BTN_UP : 0) | (abs(dx) < 12 && abs(dy) < 12 && !a->cool ? tap : 0);
    }
    if (line < 0) {
        int safe = g->ice * 6 / 10, d = isqrt(x * x + y * y);
        if (d > safe || near < 0) return go(a, 0, 0);
        const Tube *b = &g->tube[near];
        int dx = (b->x - a->x) / U, dy = (b->y - a->y) / U;
        return (dx > 6 ? BTN_RIGHT : dx < -6 ? BTN_LEFT : 0) | (dy > 6 ? BTN_DOWN : dy < -6 ? BTN_UP : 0) | (best < 42 * 42 && (m->tick + p * 40) % 160 > 90 ? tap : 0);
    }
    // The how-to page: seat 0 slides around, knocks seat 1 in, falls in too and gets seat 3 with a snowball. Seat 2 wins the round, and it starts again
    const Tube *one = &g->tube[1];
    if (p & 1 && g->tube[0].out && (line != 2 || g->tube[3].out)) return BTN_RIGHT; // on to the next round
    if (p == 1) return a->hit ? 0 : go(a, 48, 0);
    if (p == 2) return go(a, g->fallen > 2 ? 0 : -34, g->fallen > 2 ? 0 : -26);
    if (p == 3) return a->hit ? 0 : go(a, 34, g->ice > 70 ? 46 : 36);
    if (line == 0) {
        static const uint8_t way[4] = { BTN_RIGHT, BTN_DOWN, BTN_LEFT, BTN_UP };
        int ux = x + a->vx * 24 / U, uy = y + a->vy * 24 / U;
        return ux * ux + uy * uy > 44 * 44 ? go(a, 0, 0) : way[m->tick / 28 & 3];
    }
    if (line == 2) return BTN_DOWN | BTN_LEFT | tap;
    if (one->out || one->hit) return m->tick % 180 < 108 && !a->cool && x > -12 ? BTN_LEFT | tap : go(a, -24, 34);
    if (a->hot) return BTN_RIGHT;
    return abs(y - one->y / U) < 11 && x < 30 && !a->cool ? BTN_RIGHT | tap : go(a, 8, one->y / U);
}

// ---- a CPU player. It decides again a few times a second and holds its buttons until then, like a person
static unsigned luck(const Match *m, int p, unsigned what, unsigned when) { // 0 to 99. The same numbers give the same luck, all game long
    unsigned game = m->clock - m->tick, h = what * 0x9E3779B1u ^ (when + 1) * 0x85EBCA6Bu ^ (game * 10 + p + 1) * 0xC2B2AE35u; // not m->seed: that changes with every rnd()
    h = (h ^ h >> 15) * 0x2C1B3C6Du; h = (h ^ h >> 12) * 0x297A2D39u;
    return (h ^ h >> 15) % 100;
}
static int steer(int dx, int dy) { // the nearest of the 8 ways
    return (dx * 5 > abs(dy) * 2 ? BTN_RIGHT : -dx * 5 > abs(dy) * 2 ? BTN_LEFT : 0) | (dy * 5 > abs(dx) * 2 ? BTN_DOWN : -dy * 5 > abs(dx) * 2 ? BTN_UP : 0);
}
static int cpu(const void *state, const Match *m, int p) {
    const Bumpers *g = state;
    const Tube *a = &g->tube[p];
    int k = (m->tick + p * 5) % 8, x = a->x / U, y = a->y / U, near = -1, best = 1 << 30;
    unsigned form = luck(m, p, 99, 0);
    if (g->phase != PLAY) return 0;
    if (k) return k < 6 ? m->held[p] : m->held[p] & 15;
    int lead = 0; // ahead of the others: it gets careless
    for (int q = 0; q < MAXP; q++) if (m->here[q] && q != p) lead += m->score[p] - m->score[q];
    lead = clampi(lead * 5 / clampi(count_here(m) - 1, 1, MAXP), -6, 12);
    if (a->out) { // aim a snowball a bit ahead of somebody, and throw
        for (int q = 0; q < MAXP; q++) {
            const Tube *b = &g->tube[q];
            int d = abs(b->x / U * 2 - a->aim_x) + abs(b->y / U * 2 - a->aim_y) + (int)luck(m, p, q, g->t / 200) * 2;
            if (b->playing && !b->out && !mates(m, p, q) && d < best) { near = q; best = d; }
        }
        if (near < 0) return 0;
        const Tube *b = &g->tube[near];
        int dx = (b->x + b->vx * 18) / U * 2 + (int)luck(m, p, 20, g->t / 60) / 3 - 16 - a->aim_x, dy = (b->y + b->vy * 18) / U * 2 + (int)luck(m, p, 21, g->t / 60) / 3 - 16 - a->aim_y;
        if (abs(dx) < 26 && abs(dy) < 26) return !a->cool && luck(m, p, 22, g->t) < 40 ? BTN_A : 0;
        return (dx > 21 ? BTN_RIGHT : dx < -21 ? BTN_LEFT : 0) | (dy > 21 ? BTN_DOWN : dy < -21 ? BTN_UP : 0);
    }
    if (a->hit > 18 && luck(m, p, 1, g->t / 34) < 45) return m->held[p] & 15; // what was that?
    if ((int)luck(m, p, 2, g->t / 30) < 10 + lead) return 0;
    int ice = g->fallen < STEPS && fall_time(m, g->fallen) - g->t < WARN - 25 ? radius(g, g->fallen + 1) : g->ice; // it sees the cracks
    int ahead = 14 + luck(m, p, 3, g->t / 40) / 8, fx = (a->x + a->vx * ahead) / U, fy = (a->y + a->vy * ahead) / U; // where it slides to
    int limit = ice * (54 + (int)form / 6) / 100, d = isqrt(x * x + y * y);
    if (fx * fx + fy * fy > limit * limit) {
        int help = d > ice - 14 && d > 12 && x * a->vx / U + y * a->vy / U > 0; // sliding off
        return steer(-fx, -fy) | (help && !a->cool && luck(m, p, 4, g->t) < 40 ? BTN_A : 0);
    }
    if (g->gift && luck(m, p, 5, g->gift_x) < 65) {
        int dx = g->gift_x / U - x, dy = g->gift_y / U - y;
        if (dx * dx + dy * dy < 60 * 60 && g->t > g->gift - DROP + 25) return go(a, g->gift_x / U, g->gift_y / U);
    }
    for (int i = 0; i < MAXP; i++) { // someone near, best near the edge
        int q = (i + p) % MAXP;
        const Tube *b = &g->tube[q];
        if (q == p || !b->playing || b->out || mates(m, p, q)) continue;
        int bx = b->x / U, by = b->y / U, dx = bx - x, dy = by - y, s = isqrt(dx * dx + dy * dy) - isqrt(bx * bx + by * by) / 2 + luck(m, p, q, g->t / 150) / 3 + (b->big ? 30 : 0);
        if (s < best) { near = q; best = s; }
    }
    if (near < 0) return go(a, 0, 0);
    const Tube *b = &g->tube[near];
    int bx = b->x / U, by = b->y / U, dx = (b->x - a->x + (b->vx - a->vx) * 10) / U + (int)luck(m, p, 6, g->t / 30) / 10 - 5, dy = (b->y - a->y + (b->vy - a->vy) * 10) / U + (int)luck(m, p, 7, g->t / 30) / 10 - 5;
    int far = isqrt(dx * dx + dy * dy), outward = dx * bx + dy * by > 0, w = steer(dx, dy);
    if (!outward && !a->big && luck(m, p, 8, g->t / 60) < 70) return go(a, 0, 0); // they are on the better side: first to the middle
    int angle = iatan(dy, dx), off = abs((int8_t)(angle - ((angle + 16) >> 5) * 32));
    if (!a->cool && far < 50 && off * far < 450 && luck(m, p, 9, g->t) < 42 - form / 5) return w | BTN_A;
    if (a->cool > 30 && luck(m, p, 10, g->t / 60) < 50) return go(a, x / 2, y / 2); // wait for the next dash
    return w;
}

const GameDef game_bumpers = { "Ice Bumpers", "Bump the others off the ice", { "+: Slide. Stay on the ice!", "A: Dash and knock them in", "Fell in? + aims, A throws snow" },
                               8, 0, SONG_PARTY, GAME(Bumpers), start, step, draw, TEAMS_CAN, icon, demo, cpu };
