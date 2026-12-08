// Avalanche Run: run down the mountain together, with an avalanche behind you. Everyone sees the same piece of track.
// - A rock, a low branch or a hole: you're stuck. A friend near you presses B (one press, one friend), or you press A eight times.
// - B with nobody to help and no wall to kick: you can't use B for a moment. So look first, don't just hammer it.
// - Log piles and snow walls need kicks (B) from everyone. The more people are running, the more kicks.
// - Caught by the avalanche: you roll along in a snowball for 8 seconds, less if you press A.
// - At the cabin there are 5 more seconds to dig out the last ones with B.
// - Everyone caught at the same time: back to the last flag, once. The second time it's over.
// - The avalanche waits until someone presses a button, also after "One more try" and in endless.
// - The avalanche is slower for 2, 3 or 4 people: they have fewer friends to help them up.
// Endless (also alone): the track never stops and the snow gets faster and faster, in the end faster than anyone can run. No cabin, no flags,
//   no second try: everyone caught at the same time ends it. Fewer kicks for a wall, but a snowball holds you longer and longer. Points are metres.
// Stars: 3 everyone in the cabin with few catches, 2 at least half of us, 1 anyone (or 60% of the way).
#include "../park.h"

enum { SECTIONS = 24, COLS = 32, SECTION = COLS * 8, LENGTH = SECTIONS * SECTION, // the track, in pixels
       HOME = LENGTH - 122, STOP = HOME - 4, // past HOME you're safe; the avalanche rolls to STOP
       RUN_SPEED = 500, JUMP = 850, HOP = 490, GRAVITY = 43, STEP_H = 6, GROUND = 132,
       TAPS = 8, LEAD = 144, BALL_TIME = 480, BRANCH = 30, EDGE = 14, METRE = 16, REACH = 34, WAIT = 75 }; // LEAD: where the first ones run on the screen. EDGE: the avalanche. REACH: to help a friend. WAIT: after a B for nothing
enum { RUN, STUCK, FLY, BALL, SAFE };

// Pieces of track, 32 columns of 8 pixels, and their heights (2 is normal). The last 4 columns are always plain, and
// the ground around a hole is flat, and it doesn't go up just before a rock. Room to land: 10 columns from a rock to the next thing to jump, 12 from a hole. r rock, ^ hole, i ice, c bridge that breaks, b low branch, L log pile, S snow wall
typedef struct { const char *what, *high; } Piece;
static const Piece easy[] = {
    { "........r...........^^^.........", "22222222222222222222222222222222" },
    { ".......^^^...........r..........", "22333333333333333222222222222222" },
    { "....iiiiiiiiiiiii......^^^......", "22334444443322111111111111111122" },
    { "......r...........bbbb..........", "22222222222333322222222222222222" },
    { ".....r...............^^^........", "22222222211111111111111111122222" },
};
static const Piece middle[] = {
    { "......cccccc..........r.........", "22222222222222222233322222222222" },
    { "....r........^^^^........r......", "22222223333333333333332222222222" },
    { ".......bbbb......r.....bbbb.....", "22222222222233332222222222222222" },
    { "...iiiiiiiiir.iiii....^^^.......", "22334444332211111111111111111122" },
    { ".....^^^...............^^^......", "22333333333333344443333333332222" },
    { "....r.......cccccc.......bbb....", "22111111111111111111112222222222" },
};
static const Piece hard[] = {
    { "....cccccc.....r.......^^^^.....", "22222222222222222222222222222222" },
    { "...iiiiiir..iiiiii...^^^^.......", "23344443322111111111111111122222" },
    { "....r....bbbb......^^^^.........", "22222222222222111111111111111222" },
    { "....^^^^.........^^^^....bbb....", "22222222222222222222222222222222" },
    { "....r.........r..........r......", "22222233444332111000000000001122" },
    { "..iiiiiiibbbb.iii^^^^....bbb....", "22222222222222222222222222222222" },
};
static const Piece walls[] = {
    { "......r..........L......^^^.....", "22222222222222222222222222222222" },
    { ".....^^^.........S.......r......", "22222222222222222222222222222222" },
    { "....iiiiiii......L.......r......", "22334444433222222222222222222222" },
    { "....bbbb.........S......^^^^....", "22222222222222222222222222222222" },
};
static const Piece wild[] = { // only endless
    { "....r.........r.........^^^^....", "22222233333322222222222222222222" },
    { "....cccccc.....cccccc.....r.....", "22222222222222222222222222222222" },
    { ".....bbbb.r.......bbbb..^^^.....", "22222222222222222222222222222222" },
    { "...iiiiiiir.iiiiii.....^^^^.....", "22344443321111111111111111111122" },
    { "....r....bbb..r....bbb..r.......", "22222222222222222222222222222222" },
    { "....r.........^^^^........r.....", "22222233333333333333333333322222" },
};
static const Piece plain = { "................................", "22222222222222222222222222222222" };
static const uint8_t flags[4] = { 0, 6, 11, 17 }; // the sections with a flag

typedef struct {
    int32_t x, y, vx, vy;                       // y: height above normal ground, up is more
    int32_t sx, sy, tx;                         // flying: from here to there (pixels)
    int16_t t;                                  // snowball: frames left. Flying: frame,
    uint8_t fly, wait;                          // of how many. wait: no B for so long
    uint8_t mode, taps, coyote, want, safe, kick, left, ground, hole, thanks, rank, oops;
} Runner;
typedef struct {
    int32_t cam, gap, t;                        // camera, how far the avalanche is past its left edge, frames since the start or the flag
    int32_t best, catches, wiped, buried, done; // buried: frames until we try again. done: frames since the end
    int32_t dig;                                // frames that those at the cabin have been digging for the others
    int32_t flag, shake, broke, broke_t;        // broke: the wall that just broke
    int32_t endless, made;                      // made: how many sections there are so far. Only the last SECTIONS are kept: section s is in place s % SECTIONS
    uint8_t piece[SECTIONS], hits[SECTIONS];    // hits: kicks so far, 255: broken
    int16_t bridge[SECTIONS];                   // frames since someone stepped on it
    Runner r[MAXP];
} Run;

// ---- the track
static const Piece *piece(const Run *g, int s) {
    if (s <= 0 || (s >= SECTIONS - 1 && !g->endless)) return &plain;
    int k = g->piece[s % SECTIONS];
    if (g->endless) { static const Piece *const list[5] = { easy, middle, hard, wild, walls }; return &list[k / 8][k % 8]; }
    return s % 4 == 0 ? &walls[k] : s < 7 ? &easy[k] : s < 15 ? &middle[k] : &hard[k];
}
static int off(const Run *g, int x) { return x < 0 || (x >= LENGTH && !g->endless); }
static int what(const Run *g, int x) { return off(g, x) ? '.' : piece(g, x / SECTION)->what[x / 8 % COLS]; }
static int level(const Run *g, int x) { return off(g, x) ? 0 : (piece(g, x / SECTION)->high[x / 8 % COLS] - '2') * STEP_H; }
static int height(const Run *g, int x) { int a = level(g, x), b = level(g, x + 8); return a + (b - a) * (x & 7) / 8; } // slopes
// The planks of a bridge fall one after the other: how long this one has been falling (0: still there).
static int falling(const Run *g, const Match *m, int x) {
    int t = g->bridge[x / SECTION % SECTIONS];
    if (!t) return 0;
    const char *first = strchr(piece(g, x / SECTION)->what, 'c');
    int k = first ? x / 8 % COLS - (int)(first - piece(g, x / SECTION)->what) : 0;
    t -= 40 + m->players * 5 + k * 6;
    return t > 0 ? t : 0;
}
static int hole(const Run *g, const Match *m, int x) { int w = what(g, x); return w == '^' || (w == 'c' && falling(g, m, x)); }
// The middle of the wall in this section, if it still stands.
static int wall(const Run *g, int s) {
    if (s <= 0 || (s >= SECTIONS - 1 && !g->endless) || s % 4 || g->hits[s % SECTIONS] == 255) return -1;
    return s * SECTION + 17 * 8 + 4;
}
static int front(const Run *g) { return g->cam / ONE + g->gap / ONE; }
static int pace(const Run *g, const Match *m) { // the avalanche: faster all the time
    int n = count_here(m), far = g->cam / ONE, v = g->endless ? 290 + 130 * far / (far + 8000) + far / 250 : 280 + (int)((int64_t)132 * g->cam / (LENGTH * ONE));
    if (g->endless) return v * (n < 5 ? 75 + n * 5 : 95 + n) / 100; // alone it's the slowest
    return n < 5 ? v * (75 + (n < 2 ? 2 : n) * 5) / 100 : v;
}
static int running(const Run *g, const Match *m) { // everyone who's not in a snowball
    int n = 0;
    for (int p = 0; p < MAXP; p++) n += m->here[p] && g->r[p].mode != BALL;
    return n;
}
static int needed(const Run *g, const Match *m) { return (g->endless ? 1 : 4) + 2 * running(g, m); }

static void shuffle(Match *m, uint8_t *d, int n) {
    for (int i = 0; i < n; i++) d[i] = i;
    for (int i = n - 1; i > 0; i--) { int j = rnd(m, i + 1), k = d[i]; d[i] = d[j]; d[j] = k; }
}
static void line_up(Run *g, Match *m, int x) {
    int n = 0;
    uint8_t d[MAXP];
    shuffle(m, d, MAXP); // the places in the line are drawn by lot, so no seat is always closest to the avalanche
    for (int i = 0; i < MAXP; i++) {
        int p = d[i];
        if (!m->here[p]) continue;
        g->r[p] = (Runner){ .x = (x - 22 + (2 * n + 1) * 22 / (m->players > n ? m->players : n + 1)) * ONE, .ground = 1, .rank = n };
        n++;
    }
    g->cam = (x - 100) * ONE;
    g->gap = -50 * ONE;
    g->t = 0;
}
static void grow(Run *g, Match *m) { // endless: the next section, and never one of the last 4 again
    int s = g->made++, at = s % SECTIONS, again = 1;
    int kind = s % 4 == 0 ? 4 : s < 6 ? 0 : s < 14 ? 1 : s < 24 ? 2 : rnd(m, 3) ? 3 : 2;
    for (int i = 0; i < 20 && again; i++) {
        g->piece[at] = kind * 8 + rnd(m, kind == 4 ? 4 : kind ? 6 : 5);
        again = 0;
        for (int k = 1; k <= 4 && k < s; k++) again |= g->piece[(s - k) % SECTIONS] == g->piece[at];
    }
    g->hits[at] = g->bridge[at] = 0;
}
static void start(void *state, Match *m) {
    Run *g = state;
    g->endless = m->endless;
    if (g->endless) { while (g->made < 12) grow(g, m); line_up(g, m, 100); return; }
    uint8_t d[4][6] = { { 0 } };
    int n[4] = { 0 };
    static const int many[4] = { 5, 6, 6, 4 };
    for (int i = 0; i < 4; i++) shuffle(m, d[i], many[i]);
    for (int s = 1; s < SECTIONS - 1; s++) { int k = s % 4 == 0 ? 3 : s < 7 ? 0 : s < 15 ? 1 : 2; g->piece[s] = d[k][n[k]++ % many[k]]; }
    line_up(g, m, 100);
}

// ---- the people
static void fly(Runner *r, int to, int frames) { r->mode = FLY; r->sx = r->x / ONE; r->sy = r->y / ONE; r->tx = to; r->t = 0; r->fly = frames; r->vx = r->vy = 0; }
static void trip(Match *m, Runner *r, int p, int in_hole) {
    r->mode = STUCK; r->taps = 0; r->hole = in_hole; r->vx = 0; r->ground = 0; r->oops = 40;
    if (r->vy > 0) r->vy = 0;
    sfx(m, in_hole ? SFX_MISS : SFX_HURT, p);
}
static void get_up(Run *g, Match *m, Runner *r, int p) {
    sfx(m, SFX_BOUNCE, p);
    if (r->hole) {
        int x = r->x / ONE;
        for (int i = 0; i < 12 && (what(g, x) == '^' || what(g, x) == 'c'); i++) x += 8;
        fly(r, (x & ~7) + 10, 26);
        return;
    }
    r->mode = RUN; r->safe = 70; r->vy = 420; r->ground = 0;
}
static void help(Run *g, Match *m, int p) {
    Runner *r = &g->r[p];
    int x = r->x / ONE, s = (x + 30) / SECTION, w = wall(g, s), near = 60 * ONE, who = -1;
    r->kick = r->wait = 12;
    for (int q = 0; q < MAXP; q++) if (q != p && m->here[q] && g->r[q].mode == STUCK && abs(g->r[q].x - r->x) < near) { near = abs(g->r[q].x - r->x); who = q; }
    if (who >= 0 && near <= REACH * ONE) { get_up(g, m, &g->r[who], who); g->r[who].thanks = 50; sfx(m, SFX_RESCUE, p); return; }
    if (w >= x && w - x <= 52) { sfx(m, SFX_BUMP, p); g->hits[s % SECTIONS]++; return; }
    sfx(m, SFX_WHOOSH, p);
    if (who < 0 && (w < x || w - x > 90)) r->wait = WAIT; // just too early or too far away is fine
}
static void run(Run *g, Match *m, int p) {
    Runner *r = &g->r[p];
    int held = m->held[p], pressed = m->pressed[p], old = r->x / ONE, ice = r->ground && what(g, old) == 'i';
    int dir = (held & BTN_RIGHT ? 1 : 0) - (held & BTN_LEFT ? 1 : 0);
    // the last ones run a little faster
    int top = RUN_SPEED + (old < front(g) + 70 ? 45 : 0) + (ice ? 90 : 0), push = ice ? 9 : r->ground ? 56 : 36;
    // on the ground the first ones slowly fall back to the avalanche's pace, so that everyone sees what's coming, side by side
    // every two sections the last one may run in front and the others move back a place: taking turns at being close to the snow
    int ahead = old - g->cam / ONE - LEAD + (r->rank + old / SECTION / 2) % m->players * (m->players > 5 ? 64 / m->players : 14);
    if (r->ground && ahead > 0 && top > pace(g, m)) { top -= ahead * (top - pace(g, m)) / 25; if (top < 180) top = 180; }
    int goal = ice && !dir ? 300 : dir * top;
    r->vx = r->vx < goal ? (r->vx + push > goal ? goal : r->vx + push) : (r->vx - push < goal ? goal : r->vx - push);
    if (dir) r->left = dir < 0;
    r->x += r->vx;
    if (r->x < (g->cam > 0 ? g->cam : 0) + 4 * ONE) r->x = (g->cam > 0 ? g->cam : 0) + 4 * ONE;
    if (r->x > g->cam + 230 * ONE) r->x = g->cam + 230 * ONE;
    int s = (old + 20) / SECTION, w = wall(g, s), side = w - 18 - r->rank * 3; // side by side in front of a wall
    if (w >= 0 && old < w && r->x > side * ONE) { r->x = side * ONE; r->vx = 0; }
    int x = r->x / ONE;

    if (pressed & BTN_A) r->want = 7;
    if (r->want && r->coyote) { r->vy = JUMP; r->want = r->coyote = r->ground = 0; sfx(m, SFX_JUMP, p); }
    if (r->want) r->want--;
    if (r->coyote) r->coyote--;
    if (!r->ground && r->vy > HOP && !(held & BTN_A)) r->vy = HOP;

    int h = height(g, x) * ONE, open = hole(g, m, x);
    if (r->ground && !open) { r->y = h; r->vy = 0; }
    else {
        r->ground = 0;
        r->vy -= GRAVITY;
        r->y += r->vy;
        if (open) { if (r->y < h - 7 * ONE) { trip(m, r, p, 1); return; } }
        else if (r->y <= h && r->vy <= 0) { r->y = h; r->vy = 0; r->ground = 1; }
    }
    if (r->ground) {
        r->coyote = 6;
        if (what(g, x) == 'c' && !g->bridge[x / SECTION % SECTIONS]) { g->bridge[x / SECTION % SECTIONS] = 1; sfx(m, SFX_CRUMBLE, EVERYONE); }
    }
    if (!r->safe) {
        int up = (r->y - h) / ONE, mid = (x & ~7) + 4;
        if (what(g, x) == 'r' && abs(x - mid) < 5 && up < 7) { trip(m, r, p, 0); return; }
        if (what(g, x) == 'b' && up > BRANCH - 12) { trip(m, r, p, 0); return; }
    }
    if ((pressed & BTN_B) && !r->wait) help(g, m, p);
}
static void stuck(Run *g, Match *m, int p) {
    Runner *r = &g->r[p];
    int x = r->x / ONE, low = height(g, x) * ONE - (r->hole ? 15 * ONE : 0);
    if (!r->hole && hole(g, m, x)) { r->hole = 1; return; } // the bridge broke under you
    r->vy -= GRAVITY;
    r->y += r->vy;
    if (r->y < low) { r->y = low; r->vy = 0; }
    if (m->pressed[p] & (BTN_A | BTN_B)) { r->taps++; sfx(m, SFX_SELECT, p); }
    if (r->taps >= TAPS) get_up(g, m, r, p);
}
static void ball(Run *g, Match *m, int p) {
    Runner *r = &g->r[p];
    // everyone has an own place in the white wall, above each other, so that no ball hides another one
    r->x = (front(g) + 5 + r->rank / 5 * 17 + r->rank % 2 * 4) * ONE;
    int to_y = (height(g, r->x / ONE) + r->rank % 5 * 17 + r->rank / 5 * 8) * ONE;
    r->y = clampi(to_y, r->y - 2 * ONE, r->y + 2 * ONE);
    if (m->pressed[p] & (BTN_A | BTN_B)) { r->t -= 15; sfx(m, SFX_SELECT, p); }
    if (r->t > 0 && --r->t > 0) return;
    r->t = 0;
    // hop back on, far ahead, but not over a wall and not into a hole
    int to = front(g) + 150 + r->rank % 5 * 7, s = front(g) / SECTION;
    for (int i = s; i <= s + 1; i++) { int w = wall(g, i); if (w > front(g) && to > w - 18 - r->rank * 3) to = w - 18 - r->rank * 3; }
    if (to < front(g) + 90) return; // wait for the wall
    for (int i = 0; i < 20 && (what(g, to) == '^' || what(g, to) == 'c'); i++) to += 4;
    if (to > LENGTH - 20 && !g->endless) to = LENGTH - 20;
    fly(r, to, 50);
    r->safe = 120;
    sfx(m, SFX_CLIMB_ROCKET, p);
}

static void count_stars(Run *g, Match *m) {
    int n = count_here(m), home = 0;
    for (int p = 0; p < MAXP; p++) home += m->here[p] && g->r[p].mode == SAFE;
    m->stars = home && home == n && g->catches <= n + n / 2 ? 3 : home && home * 2 >= n ? 2 : home || g->best > LENGTH * 6 / 10 ? 1 : 0;
}
static void step(void *state, Match *m) {
    Run *g = state;
    if (g->shake) g->shake--;
    if (g->broke_t) g->broke_t--;
    if (g->done) { if (++g->done > 80) m->over = 1; count_stars(g, m); return; }
    if (g->buried) {
        if (g->buried == 1 && (g->wiped > 1 || g->endless)) { m->over = 1; return; } // the snow stays in the picture
        if (--g->buried) return;
        for (int s = flags[g->flag]; s < SECTIONS; s++) g->hits[s] = g->bridge[s] = 0;
        line_up(g, m, flags[g->flag] * SECTION + (g->flag ? 12 : 100));
        sfx(m, SFX_GO, EVERYONE);
        return;
    }
    // the avalanche: slower when even the first of us is in trouble
    for (int p = 0; p < MAXP; p++) if (m->here[p] && m->held[p]) g->t += !g->t; // it waits for the first button
    if (g->t) g->t++;
    int first = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->r[p].mode != BALL && g->r[p].x / ONE > first) first = g->r[p].x / ONE;
    if (first > g->best) g->best = first;
    int speed = pace(g, m);
    if (g->endless) {
        while (g->made < g->cam / ONE / SECTION + 12) grow(g, m);
        m->points = g->best > 100 ? (g->best - 100) / METRE : 0;
        if (m->points / 250 > g->flag) { g->flag = m->points / 250; sfx(m, SFX_POINT, EVERYONE); }
        if (first < front(g) + 95) speed -= speed * clampi(24000 - g->cam / ONE, 0, 24000) / 96000; // but less and less
    } else if (first < front(g) + 95) speed = speed * 3 / 4;
    if (g->t > (g->endless ? 90 : 40)) g->cam += speed;
    if (g->cam > (LENGTH - GW) * ONE && !g->endless) { g->cam = (LENGTH - GW) * ONE; g->gap += speed * 3 / 4; }
    else if (g->gap < EDGE * ONE && g->t > (g->endless ? 90 : 40)) g->gap += 110;
    if (front(g) > STOP && !g->endless) g->gap = STOP * ONE - g->cam;
    if (g->t == 30 || (g->t && m->tick % 420 == 419)) { sfx(m, SFX_AVALANCHE, EVERYONE); g->shake = 16; }
    while (!g->endless && g->flag < 3 && first > flags[g->flag + 1] * SECTION + 12) { g->flag++; sfx(m, SFX_POINT, EVERYONE); }
    for (int s = 0; s < SECTIONS; s++) if (g->bridge[s] && g->bridge[s] < 3000) g->bridge[s]++;

    for (int p = 0; p < MAXP; p++) {
        Runner *r = &g->r[p];
        if (!m->here[p]) continue;
        if (r->safe) r->safe--;
        if (r->kick) r->kick--;
        if (r->wait) r->wait--;
        if (r->thanks) r->thanks--;
        if (r->oops) r->oops--;
        if (r->mode == RUN) run(g, m, p);
        else if (r->mode == STUCK) stuck(g, m, p);
        else if (r->mode == BALL) ball(g, m, p);
        else if (r->mode == FLY) {
            int k = ++r->t, n = r->fly, up = height(g, r->tx);
            r->x = r->sx * ONE + (r->tx - r->sx) * ONE / n * k;
            r->y = (r->sy + (up - r->sy) * k / n) * ONE + (n > 30 ? 260 : 100) * k * (n - k) / (n * n) * ONE;
            if (k >= n) { r->mode = RUN; r->ground = 1; r->x = r->tx * ONE; r->y = up * ONE; r->left = 0; sfx(m, SFX_LAND, p); }
        } else { // safe: walk to your place at the cabin
            int to = (HOME + 6 + r->rank * 11) * ONE;
            r->vx = abs(to - r->x) < 400 ? 0 : to > r->x ? 300 : -300;
            r->x += r->vx;
            r->y = r->y > 2 * ONE ? r->y - 2 * ONE : 0;
            if (g->dig && (m->pressed[p] & BTN_B)) { sfx(m, SFX_BUMP, p); for (int q = 0; q < MAXP; q++) if (m->here[q] && g->r[q].mode == BALL) g->r[q].t -= 12; }
        }
        if (r->mode != RUN && r->mode != STUCK) continue;
        if (r->x / ONE >= (front(g) < STOP ? HOME : STOP - 2) && !g->endless) { r->mode = SAFE; sfx(m, SFX_PERFECT, p); }
        else if (r->x / ONE < front(g) - 2) {
            r->mode = BALL; r->t = BALL_TIME + (g->endless ? clampi(g->cam / ONE / 160 * count_here(m), 0, 900) : 0); r->thanks = r->oops = r->kick = 0;
            g->catches++;
            g->shake = 14;
            sfx(m, SFX_SNOWED, p);
        }
    }
    for (int s = 0; s < SECTIONS - 1; s += 4) if (g->hits[s] && g->hits[s] != 255 && g->hits[s] >= needed(g, m)) {
        g->hits[s] = 255; g->broke = s; g->broke_t = 50; g->shake = 12;
        sfx(m, SFX_SMASH, EVERYONE);
    }
    // the end?
    int busy = 0, home = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) { int k = g->r[p].mode; home += k == SAFE; busy += k != SAFE && k != BALL; }
    if (home && !busy && front(g) >= STOP) g->dig++; // the last chance for those in a snowball: 5 seconds
    if (!count_here(m)) m->over = 1;
    else if (home == count_here(m) || g->dig > 300) { g->done = 1; sfx(m, home == count_here(m) ? SFX_CHEER : home * 2 < count_here(m) ? SFX_AWW : SFX_RECORD, EVERYONE); }
    else if (!home && !busy) { g->wiped++; g->buried = 130; g->shake = 50; sfx(m, SFX_CRASH, EVERYONE); }
    if (!g->endless) count_stars(g, m);
}

// ---- the picture
static const char *const rock[10] = { "....kkkkkk....", "...kwwwwwSk...", "..kwwwwSSEek..", ".kEwwEEEEeek..", ".kEEEEEEeeeek.",
                                      "kEEEeEEEeeeek.", "kEEeeEEeeeekek", "kEeeeeeeeekeek", "kkeekeeeeekekk", ".kkkkkkkkkkkk." };
static const char *const ask_b[11] = { "..kkkkkkk..", ".kRRRRRRRk.", "kRRwwwwRRRk", "kRRwRRRwRRk", "kRRwwwwRRRk", "kRRwRRRwRRk", "kRRwwwwRRrk", ".kRRRRRrrk.", "..kkkkkkk..", "....kkk....", ".....k....." };
static const char *const no_b[9] = { "..kkkkkkk..", ".keeeeeeek.", "keeEEEEeeek", "keeEeeeEeek", "keeEEEEeeek", "keeEeeeEeek", "keeEEEEeeek", ".keeeeeeek.", "..kkkkkkk.." };
static const char *const cabin_icon[9] = { "....k....", "...kwk...", "..kwwwk..", ".kwRRRwk.", "kwRRRRRwk", "kkNNNNNkk", ".kNYNnNk.", ".kNNNnNk.", ".kkkkkkk." };
static const char *const heart[6] = { ".kk.kk.", "kRRkRRk", "kRRRRRk", ".kRRRk.", "..kRk..", "...k..." };

static int tilt(int sx) { return (sx + 380) / 10 - 50; } // the whole mountain goes down to the right
static int hash(int v) { uint32_t h = (uint32_t)v * 2654435761u; return h >> 20; }

static void peaks(int scroll, int base, int tall, int color, int snow) { // a row of mountains
    for (int x = 0; x < GW; x += 2) {
        int w = x + scroll, k = w / 80, in = w % 80, top = tall - hash(k + tall) % (tall / 2), h = top - abs(in - 40) * top / 46;
        int cap = h - top * 2 / 3 + (w / 4 % 3) * 2;
        rect(x, base - h, 2, GH - base + h, color);
        if (cap > 0) rect(x, base - h, 2, cap, snow);
    }
}
static void pine(int x, int y, int size, int color, int snow) { // y: the foot
    rect(x - 1, y - 4, 3, 5, RGB(40, 24, 32));
    for (int i = 0; i < 3; i++) for (int k = 0; k < size; k++) {
        int w = (k + 2) * (4 + i) / 6, yy = y - 4 - size * 3 + i * size * 4 / 5 + k + size / 2;
        rect(x - w, yy, w * 2 + 1, 1, color);
        if (k < size / 3 + 1) rect(x - w, yy, w + 1, 1, snow);
    }
}
static void ground(const Run *g, const Match *m, int cam, int dy) {
    for (int sx = 0; sx < GW; sx += 2) {
        int x = sx + cam, w = what(g, x), y = GROUND + dy + tilt(sx) - height(g, x), gap = w == '^' || w == 'c';
        if (gap) { // dark, with snow on the bottom
            rect(sx, y + 2, 2, GH - y, RGB(24, 32, 80));
            rect(sx, y + 20, 2, GH, RGB(80, 112, 184)); rect(sx, y + 20, 2, 2, RGB(144, 176, 232));
            int l = what(g, x - 2), n = what(g, x + 2);
            if (l != '^' && l != 'c') rect(sx, y, 2, 22, RGB(104, 136, 208));
            if (n != '^' && n != 'c') rect(sx, y, 2, 22, RGB(16, 24, 64));
            continue;
        }
        int ice = w == 'i', grain = hash(x / 2) & 31;
        rect(sx, y - 1, 2, 1, RGB(80, 104, 168));
        rect(sx, y, 2, 14, ice ? RGB(136, 216, 248) : RGB(240, 248, 248));
        if (ice) { rect(sx, y, 2, 2, 0xFFFF); if ((x / 2 + m->tick / 12) % 16 < 3) rect(sx, y + 4 + (x / 2 & 3), 2, 2, RGB(248, 248, 248)); rect(sx, y + 12, 2, 2, RGB(72, 160, 216)); }
        rect(sx, y + 14, 2, 6, RGB(192, 216, 248));
        rect(sx, y + 20, 2, 8, RGB(128, 160, 224));
        rect(sx, y + 28, 2, GH, RGB(80, 112, 184));
        if (grain < 3) rect(sx, y + 4 + grain * 5, 2, 1, RGB(176, 200, 240));
        if (grain == 9) rect(sx, y + 32, 2, 2, RGB(104, 136, 208));
    }
}
static void log_end(int x, int y) {
    disc(x, y, 7, 7, RGB(48, 24, 24)); disc(x, y, 6, 6, RGB(136, 80, 40)); disc(x, y, 4, 4, RGB(224, 176, 112)); ellipse(x, y, 2, 2, RGB(168, 112, 64));
    rect(x - 4, y - 7, 8, 2, RGB(240, 248, 248));
}
static void snow_block(int x, int y, int w) {
    rect(x, y, w, 11, RGB(56, 80, 144)); rect(x + 1, y + 1, w - 2, 9, RGB(192, 216, 248)); rect(x + 1, y + 1, w - 2, 4, RGB(248, 248, 248)); rect(x + 1, y + 9, w - 2, 1, RGB(128, 160, 224));
}
static void draw_wall(const Run *g, const Match *m, int s, int x, int y) {
    int logs = piece(g, s)->what[17] == 'L', hits = g->hits[s % SECTIONS], need = needed(g, m);
    if (hits == 255) {
        if (g->broke != s % SECTIONS || !g->broke_t) return;
        int t = 50 - g->broke_t; // the pieces fly away
        for (int i = 0; i < 7; i++) {
            int px = x + (i - 2) * t * 3 / 4, py = y - 12 - i * 5 % 22 - t * (4 + i % 3) / 2 + t * t / 10;
            if (py > y - 4) continue; // it landed
            if (logs) log_end(px, py); else snow_block(px - 6, py - 5, 12);
            sprite(&art_puff, t / 18, px + 8, py + 6, 0);
        }
        return;
    }
    if (hits) x += hits * 7 % 3 - 1;
    if (logs) {
        for (int i = 0; i < 2; i++) { log_end(x - 7 + i * 14, y - 6); log_end(x - 7 + i * 14, y - 31); }
        log_end(x, y - 18); log_end(x - 12, y - 19); log_end(x + 12, y - 19); log_end(x, y - 42);
    } else {
        for (int i = 0; i < 4; i++) { snow_block(x - 14, y - 11 - i * 11, i & 1 ? 10 : 15); snow_block(x - 14 + (i & 1 ? 9 : 14), y - 11 - i * 11, i & 1 ? 20 : 15); }
        disc(x, y - 45, 14, 3, RGB(248, 248, 248));
        if (hits * 3 > need) { line(x - 8, y - 40, x - 2, y - 28, RGB(56, 80, 144)); line(x - 2, y - 28, x - 7, y - 18, RGB(56, 80, 144)); }
        if (hits * 3 > need * 2) { line(x + 9, y - 36, x + 3, y - 22, RGB(56, 80, 144)); line(x + 3, y - 22, x + 8, y - 6, RGB(56, 80, 144)); }
    }
    int left = 26 * (need - hits) / need;
    rect(x - 15, y - 61, 30, 7, RGB(24, 24, 40)); rect(x - 13, y - 59, 26, 3, RGB(88, 88, 112)); rect(x - 13, y - 59, left, 3, RGB(248, 72, 56));
    art(ask_b, 11, x, y - 69 - (m->tick / 8 & 1) * 2, 0);
}
static void things(const Run *g, const Match *m, int cam, int dy) {
    for (int i = g->endless ? 4 : 1; i < 4; i++) { // the flags
        int sx = flags[i] * SECTION + 12 - cam, y = GROUND + dy + tilt(sx) + 1;
        if (sx < -20 || sx > GW + 20) continue;
        int c = g->flag >= i ? RGB(64, 200, 72) : RGB(232, 48, 48);
        rect(sx - 1, y - 40, 4, 40, RGB(40, 32, 56)); rect(sx, y - 39, 2, 39, RGB(232, 200, 136));
        for (int k = 0; k < 18; k++) { int up = isin(k * 14 - m->tick * 6) / 128; rect(sx + 3 + k, y - 39 + up, 1, 13 - k / 3, RGB(40, 32, 56)); rect(sx + 3 + k, y - 38 + up, 1, 11 - k / 3, c); }
    }
    for (int c = cam / 8 - 8; c < (cam + GW) / 8 + 8; c++) {
        int x = c * 8, sx = x - cam, w = what(g, x), y = GROUND + dy + tilt(sx + 4) - height(g, x + 4);
        if (x < 0) continue;
        if (w == 'r') art(rock, 10, sx + 4, y - 3, 0);
        else if (w == 'c') {
            int t = falling(g, m, x), shiver = g->bridge[x / SECTION % SECTIONS] && !t ? (m->tick / 2 + c) % 3 - 1 : 0, fall = t * t / 8;
            // seen a little from above, as deep as the snow: everyone stands on it, also the front row
            if (fall < 18) { int top = y + shiver + fall; rect(sx, top, 8, 16 - fall / 2, RGB(48, 24, 24)); rect(sx + 1, top + 1, 6, 12 - fall / 2, RGB(184, 120, 64)); rect(sx + 1, top, 6, 2, RGB(240, 248, 248)); }
        } else if (w == 'b') {
            int end = what(g, x + 8) != 'b', b = y - BRANCH;
            if (end) { // the tree behind it
                int tx = sx + 12;
                rect(tx - 4, b - 22, 9, BRANCH + 22, RGB(40, 24, 32)); rect(tx - 3, b - 22, 7, BRANCH + 22, RGB(112, 64, 40)); rect(tx - 3, b - 22, 2, BRANCH + 22, RGB(152, 96, 56));
                pine(tx, b, 22, RGB(24, 88, 64), RGB(224, 240, 248));
            }
            rect(sx, b - 9, 9, 9, RGB(16, 40, 40)); rect(sx, b - 8, 9, 6, RGB(32, 112, 72)); rect(sx, b - 11, 9, 4, RGB(240, 248, 248));
            for (int i = 0; i < 3; i++) rect(sx + i * 3, b, 2, 2 + (i + c) % 3 * 2, i + c & 1 ? RGB(32, 112, 72) : RGB(168, 224, 248));
        } else if (w == 'L' || w == 'S') draw_wall(g, m, x / SECTION, sx + 4, y + 2);
    }
}
static void cabin(const Match *m, int x, int y) { // x: the left side, y: the foot
    int dark = RGB(48, 24, 24);
    rect(x + 62, y - 70, 14, 24, dark); rect(x + 63, y - 69, 12, 24, RGB(136, 136, 152)); rect(x + 61, y - 72, 16, 4, RGB(240, 248, 248));
    for (int i = 0; i < 3; i++) { int t = (m->tick / 2 + i * 8) % 24; disc(x + 69 + t / 4, y - 76 - t, 3 + t / 10, 3 + t / 10, RGB(176, 184, 208)); }
    rect(x + 6, y - 38, 82, 38, dark);
    for (int i = 0; i < 6; i++) { rect(x + 7, y - 37 + i * 6, 80, 5, RGB(160, 96, 48)); rect(x + 7, y - 37 + i * 6, 80, 1, RGB(208, 144, 80)); }
    for (int i = 0; i < 26; i++) { int w = 22 + i * 3 / 2; rect(x + 47 - w / 2 - i / 3 - 2, y - 62 + i, w + i * 2 / 3 + 4 + i / 3, 1, i < 18 ? RGB(240, 248, 248) : i < 22 ? RGB(184, 208, 240) : dark); }
    rect(x + 38, y - 26, 18, 26, dark); rect(x + 40, y - 24, 14, 24, RGB(200, 48, 48)); rect(x + 50, y - 12, 2, 2, RGB(248, 224, 48));
    ellipse(x + 47, y - 17, 4, 4, RGB(40, 136, 64)); ellipse(x + 47, y - 17, 3, 3, RGB(40, 136, 64));
    for (int i = 0; i < 2; i++) { int wx = x + 14 + i * 48; rect(wx, y - 28, 18, 16, dark); rect(wx + 2, y - 26, 14, 12, RGB(248, 216, 88)); rect(wx + 8, y - 26, 2, 12, dark); rect(wx + 2, y - 21, 14, 2, dark); rect(wx - 1, y - 13, 20, 3, RGB(240, 248, 248)); }
    static const uint16_t lamp[4] = { RGB(248, 64, 56), RGB(72, 216, 88), RGB(248, 224, 64), RGB(80, 160, 248) };
    for (int i = 0; i < 11; i++) rect(x + 5 + i * 8, y - 35 + (i & 1) * 2, 3, 3, (m->tick / 20 + i) % 3 ? lamp[i & 3] : dark);
}
// The white wall: rolling clouds of snow with a crest that leans over, and trees in it.
static void avalanche(const Run *g, const Match *m, int dy) {
    int f = front(g) - g->cam / ONE, t = m->tick, foot = GROUND + dy + tilt(f);
    if (f < -60) return;
    if (g->buried) f += (130 - g->buried) * 5; // it rolls over everything
    static const int8_t lean[9] = { -14, 4, 6, -1, -8, -11, -8, -2, 4 }; // from the top down
    static const int lines[3] = { RGB(72, 96, 168), RGB(112, 144, 216), RGB(80, 104, 176) }, colors[3] = { RGB(136, 168, 232), RGB(200, 220, 248), RGB(248, 248, 248) };
    int deep = g->buried ? GH : 12; // under its foot you see the ground
    rect(0, foot - 104, f - 22, 104 + deep, colors[0]);
    for (int i = 1; i < 5; i++) shade(f, 0, i * 7, GH, RGB(16, 24, 64), 3); // its shadow
    for (int l = 0; l < 3; l++) for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < 9; i++) {
            int a = t * (3 + l) + i * 57 + l * 90, r = 17 - l * 2 + (i * 5 + l) % 4, x = f - 12 - l * 9 + lean[i] + isin(a) / 64, y = foot - 112 + i * 14 + icos(a) / 64 + l * 3;
            if (pass == 0) disc(x, y, r + 1, r + 1, lines[l]); else disc(x, y, r, r, colors[l]);
        }
        if (pass == 1 && l < 2) rect(0, foot - 92, f - 24 - l * 9, 92 + deep, colors[l]);
        if (pass == 0 && l == 1) for (int i = 0; i < 3; i++) { // what it took along
            int a = t * 2 + i * 85;
            sprite(&art_obstacles, i == 0 ? 0 : i == 1 ? 9 : 1, f - 14 + icos(a) / 24, foot - 58 + isin(a) * 38 / 256, a >> 5 & 1);
        }
    }
    rect(0, foot - 78, f - 40, 78 + deep, colors[2]);
    if (g->buried) { rect(0, 0, f - 24, GH, colors[2]); for (int i = 0; i < 5; i++) disc(f - 28 + i % 2 * 4, foot + 10 + i * 12, 13, 13, colors[2]); }
    else for (int l = 0; l < 3; l++) for (int x = f - 44; x > -14; x -= 13) disc(x, foot - 106 + l * 13 + isin(t * 2 + (f - x) * 9 + l * 80) / 90, 12, 12, colors[l]); // its top
    for (int i = 0; i < 6; i++) { // swirls
        int a = t * 5 + i * 70, x = f - 24 - i % 2 * 14 + icos(a) / 80, y = foot - 88 + i * 16 + isin(a) / 80;
        for (int k = 0; k < 9; k++) rect(x + icos(a + k * 18) * 8 / 256, y + isin(a + k * 18) * 8 / 256, 2, 2, RGB(152, 184, 240));
    }
    for (int i = 0; i < 12; i++) { // snow that flies ahead
        int k = (t * 2 + i * 27) % 46, h = hash(i * 31 + (t * 2 + i * 27) / 46), y = foot - h % 110 + k * k / 60, r = 4 - k / 12;
        if (i % 3 == 0) y = foot - 2 - k / 5;
        disc(f + k * 3 / 4, y, r, r, i & 1 ? RGB(248, 248, 248) : RGB(200, 220, 248));
    }
}
static int lane(const Match *m, const Runner *r) { return m->players > 5 ? r->rank * 2 % 5 : r->rank % 3; }
// Side by side: 0 is further back, the last row is closest to us and drawn last. You're always in the front row of your own picture
// (whoever was there takes your place), so nobody hides you.
static int row(const Run *g, const Match *m, int p, int me) {
    int l = lane(m, &g->r[p]), front_row = m->players > 5 ? 4 : clampi(m->players - 1, 0, 2);
    if (me < 0 || !m->here[me]) return l;
    return p == me ? front_row : l == front_row ? lane(m, &g->r[me]) : l;
}
static int nudge(const Run *g, int x) { // from here to a place between the sides of the hole
    int l = x, r = x;
    while (l > x - 72 && (what(g, l - 1) == '^' || what(g, l - 1) == 'c')) l--;
    while (r < x + 72 && (what(g, r) == '^' || what(g, r) == 'c')) r++;
    return r - l < 20 ? 0 : clampi(x, l + 10, r - 10) - x;
}
static bool in_hole(const Runner *r) { return r->mode == STUCK && r->hole; }
static bool launched(const Runner *r) { return r->mode == FLY && r->fly > 30; } // out of a snowball
static void spot(const Run *g, const Match *m, int p, int me, int dy, int *x, int *y) { // the middle of a person in the picture
    const Runner *r = &g->r[p];
    int sx = r->x / ONE - g->cam / ONE, in = row(g, m, p, me) * (m->players > 5 ? 2 : 4);
    *y = GROUND + dy + tilt(sx) - r->y / ONE - 5;
    if (in_hole(r)) { // slides to the middle of the hole, away from the snow on both sides
        int k = clampi(40 - r->oops, 0, 10);
        sx += nudge(g, r->x / ONE) * k / 10 + r->taps % 2 * 2 - 1;
        in = in * (10 - k) / 10;
    } else if (r->mode == FLY && r->fly <= 30) { sx += nudge(g, r->sx) * (r->fly - r->t) / r->fly; in = in * r->t / r->fly; } // and out of it
    else if (r->mode == BALL) { *y -= 3 + abs(isin(m->tick * 4 + p * 40)) * 5 / 256; in = 4; } // no rows: every ball has its own place
    *x = sx; *y += in;
}
static void person(const Run *g, const Match *m, int p, int me, int dy) {
    const Runner *r = &g->r[p];
    int sx, y, f = MINI_SIDE, flip = r->left;
    spot(g, m, p, me, dy, &sx, &y);
    if (r->mode == BALL) {
        if (g->buried) return;
        disc(sx, y, 12, 12, color_of(m, p)); disc(sx, y, 10, 10, RGB(248, 248, 248)); disc(sx + 2, y + 3, 7, 6, RGB(208, 224, 248));
        sprite(&art_mini[m->who[p]], MINI_ROLL + (m->tick / 6 & 3), sx, y, 0);
        return;
    }
    if (r->mode == STUCK) f = r->hole ? MINI_UP + (r->taps & 1) : MINI_LYING;
    else if (r->mode == FLY) f = r->fly > 30 ? MINI_ROLL + (m->tick / 4 & 3) : MINI_CHEER;
    else if (r->mode == SAFE) { f = r->vx ? MINI_SIDE + walk_frame(m->tick) : MINI_CHEER; flip = r->vx < 0; if (!r->vx) y -= abs(isin(m->tick * 6 + p * 50)) / 60; }
    else if (r->kick) f = MINI_THROW + 2;
    else if (!r->ground) f = MINI_SIDE + 1;
    else if (abs(r->vx) > 60) f = MINI_SIDE + walk_frame(m->tick + p * 5);
    if (r->safe && r->mode == RUN && (m->tick / 4 & 1)) sprite(&art_mini[m->who[p]], f, sx, y, flip);
    else mini(m, p, f, sx, y, flip, -1);
    if (r->mode == RUN && r->ground && abs(r->vx) > 300 && m->tick / 4 % 4 < 3) sprite(&art_puff, m->tick / 4 % 4, sx - (r->vx > 0 ? 10 : -10), y + 5, 0);
}
static void signs(const Run *g, const Match *m, int p, int me, int dy) { // what hangs over someone's head: over all people
    const Runner *r = &g->r[p];
    int sx, y;
    if (r->mode == BALL && g->buried) return;
    spot(g, m, p, me, dy, &sx, &y);
    if (p != me) { if (r->thanks) art(heart, 6, sx, y - 14 - (50 - r->thanks) / 5, 0); return; }
    sprite(&art_arrow, m->tick / 16 & 1, sx, y - (r->mode == BALL ? 19 : 14), 0);
    if (r->mode == STUCK) {
        rect(sx - 13, y - 29, 26, 6, RGB(24, 24, 40)); rect(sx - 11, y - 27, r->taps * 22 / TAPS, 2, RGB(96, 232, 96));
        if (r->oops) text(sx, y - 38, "Oops!", RED);
    }
    else if (r->mode == RUN && r->wait > 12) art(no_b, 9, sx, y - 27, 0); // you kicked at nothing
    if (r->thanks) text(sx, GROUND + dy + tilt(sx) - r->y / ONE - 45 - (50 - r->thanks) / 5, "Thanks", YELLOW); // higher than the B of another friend
}
// A red B over friends who are stuck, only if you can help them. It jumps when you're close enough. One for a whole pile.
static void ask(const Run *g, const Match *m, int me, int dy) {
    int last = -99, mine = me >= 0 && m->here[me] ? g->r[me].x / ONE : -999;
    if (mine != -999 && g->r[me].mode != RUN && g->r[me].mode != FLY) return;
    for (int c = -20; c < GW + 20; c++) for (int p = 0; p < MAXP; p++) {
        const Runner *r = &g->r[p];
        int x = r->x / ONE;
        if (!m->here[p] || r->mode != STUCK || x - g->cam / ONE != c || c - last < 13) continue;
        last = c;
        art(ask_b, 11, c, GROUND + dy + tilt(c) - r->y / ONE - 27 - (abs(x - mine) <= REACH ? (m->tick / 5 & 1) * 4 : 0), 0);
    }
}
static void draw(const void *state, const Match *m, int me) {
    const Run *g = state;
    int cam = g->cam / ONE, close = me >= 0 && m->here[me] && g->r[me].mode < FLY && g->r[me].x / ONE < front(g) + 36;
    int dy = g->shake ? (m->tick / 2 & 1 ? 2 : -1) : close ? m->tick / 3 & 1 : 0;
    char t[40];
    backdrop(&art_night, 0, 0);
    peaks(cam / 10 + 400, 118, 64, RGB(48, 64, 128), RGB(136, 160, 216));
    peaks(cam / 5 + 830, 136, 44, RGB(32, 48, 104), RGB(88, 112, 176));
    for (int sx = 0; sx < GW; sx += 2) { int y = GROUND + 3 + tilt(sx); rect(sx, y, 2, GH - y, RGB(40, 64, 112)); rect(sx, y, 2, 1, RGB(72, 96, 152)); } // where the far trees stand, if the track is lower
    for (int i = cam / 2 / 34 - 1; i < (cam / 2 + GW) / 34 + 2; i++) { int sx = i * 34 + hash(i + 5) % 20 - cam / 2; pine(sx, GROUND + 6 + tilt(clampi(sx, -50, 300)), 10 + hash(i + 77) % 5, RGB(24, 56, 80), RGB(112, 144, 192)); }
    ground(g, m, cam, dy);
    if (cam > LENGTH - GW - 260 && !g->endless) { int x = LENGTH - 112 - cam; cabin(m, x, GROUND + dy + tilt(x + 47) + 2); }
    things(g, m, cam, dy);
    int mine = me >= 0 && m->here[me], end = front(g) > STOP - 40 && !g->endless;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && p != me && in_hole(&g->r[p])) person(g, m, p, me, dy); // in the holes: behind everyone
    if (mine && in_hole(&g->r[me])) person(g, m, me, me, dy);
    for (int l = 0; l < 5; l++) for (int p = 0; p < MAXP; p++) if (m->here[p] && p != me && g->r[p].mode != BALL && !in_hole(&g->r[p]) && !launched(&g->r[p]) && row(g, m, p, me) == l) person(g, m, p, me, dy);
    avalanche(g, m, dy);
    if (end) for (int l = 0; l < 5; l++) for (int p = 0; p < MAXP; p++) if (m->here[p] && p != me && g->r[p].mode == SAFE && row(g, m, p, me) == l) person(g, m, p, me, dy); // it stops at the cabin, behind whoever is safe
    for (int k = 4; k >= 0; k--) for (int i = 1; i >= 0; i--) for (int p = 0; p < MAXP; p++) if (m->here[p] && p != me && g->r[p].mode == BALL && g->r[p].rank == i * 5 + k) person(g, m, p, me, dy); // the lowest ball in front: every face is free
    for (int p = 0; p < MAXP; p++) if (m->here[p] && p != me && launched(&g->r[p])) person(g, m, p, me, dy);
    if (mine && (!in_hole(&g->r[me]) || close)) person(g, m, me, me, dy); // the front row, and never under the avalanche
    for (int p = 0; p < MAXP; p++) if (m->here[p] && p != me) signs(g, m, p, me, dy);
    if (!g->buried) ask(g, m, me, dy);
    if (mine) signs(g, m, me, me, dy);
    for (int i = 0; i < 24; i++) { int s = i % 3 + 1; rect(((i * 53 - m->tick * s / 2 - cam * s / 3) % GW + GW) % GW, (i * 37 + m->tick * s / 3) % GH, s > 2 ? 2 : 1, s > 2 ? 2 : 1, RGB(224, 232, 248)); }

    if (g->endless) { // how far, and how fast the snow is
        if (!g->buried) {
            snprintf(t, sizeof t, "%d m", (int)m->points);
            text(120, 8, t, m->points >= 250 && m->points % 250 < 16 ? m->tick / 8 & 1 ? YELLOW : GREEN : WHITE);
            snprintf(t, sizeof t, "Speed %d", 1 + cam / 2000);
            text_at(236 - text_width(t), 8, t, WHITE);
        }
    } else { // the way to the cabin: the avalanche, the flags and everyone
        rect(18, 5, 196, 6, RGB(16, 24, 56)); rect(19, 6, 194, 4, RGB(64, 88, 152));
        int far = clampi(front(g) * 194 / HOME, 0, 194);
        rect(19, 6, far, 4, RGB(248, 248, 248));
        for (int i = 1; i < 4; i++) rect(19 + flags[i] * SECTION * 194 / HOME, 3, 2, 8, g->flag >= i ? RGB(64, 200, 72) : RGB(232, 48, 48));
        for (int k = 0; k < 2; k++) for (int p = 0; p < MAXP; p++) if (m->here[p] && (p == me) == k) {
            int x = 19 + clampi(g->r[p].x / ONE * 194 / HOME, 0, 194);
            rect(x - 2, 5 - k, 5, 6 + 2 * k, RGB(16, 24, 56)); rect(x - 1, 6 - k, 3, 4 + 2 * k, color_of(m, p));
        }
        art(cabin_icon, 9, 222, 7, 0);
    }

    if (g->buried) {
        if (g->buried < 85) { snprintf(t, sizeof t, "You ran %d m!", (int)m->points); text_big(120, 72, "Buried!", RED, 2); text(120, 98, g->endless ? t : g->wiped > 1 ? "The snow was faster" : "One more try, from the flag!", DARK); }
    } else if (g->done) {
        snprintf(t, sizeof t, g->catches == 1 ? "Caught once" : g->catches ? "Caught %d times" : "Never caught!", (int)g->catches);
        text(120, 171, t, YELLOW);
    } else if (!g->t) {
        text(120, 171, "Run! The snow waits for you", m->tick / 16 & 1 ? YELLOW : WHITE);
    } else if (me >= 0 && m->here[me]) {
        const Runner *r = &g->r[me];
        int s = (r->x / ONE + 40) / SECTION, w = wall(g, s);
        if (r->mode == BALL && r->t) { snprintf(t, sizeof t, "Tap A, A, A! Free in %d", (r->t + 59) / 60); text(120, 171, t, YELLOW); }
        else if (r->mode == SAFE && g->dig) text(120, 171, "B: Dig out your friends!", YELLOW);
        else if (r->mode == STUCK) text(120, 171, "Tap A, A, A to get free!", YELLOW);
        else if (r->mode == RUN && w > r->x / ONE && w - r->x / ONE < 70) text(120, 171, count_here(m) > 1 ? "B: Kick! All together!" : "B: Kick! Kick! Kick!", YELLOW);
        else if (r->mode == RUN) for (int q = 0; q < MAXP; q++) if (q != me && m->here[q] && g->r[q].mode == STUCK && abs(g->r[q].x - r->x) < 60 * ONE) { text(120, 171, "B: Help your friend!", YELLOW); break; }
    }
}

// ---- the game picker and the how-to
static void icon(int x, int y, int tick) { // someone jumps over a rock, away from the white wall
    int k = tick % 64, up = k > 13 && k < 41 ? (k - 13) * (41 - k) / 20 : 0, sway = isin(tick * 3) / 200;
    rect(x, y, 48, 32, RGB(40, 56, 128));
    rect(x + 40, y + 4, 2, 2, 0xFFFF); rect(x + 36, y + 11, 1, 1, 0xFFFF); rect(x + 44, y + 13, 1, 1, 0xFFFF);
    for (int i = 0; i < 48; i++) {
        int g = y + 24 + i / 12, d = i - 54 + k, h = abs(d) < 7 ? 9 - d * d / 6 : 0;
        rect(x + i, g, 1, y + 32 - g, 0xFFFF);
        if (h) { rect(x + i, g + 1 - h, 1, h + 1, RGB(24, 24, 40)); if (abs(d) < 6) rect(x + i, g + 2 - h, 1, h - 1, d < 1 ? RGB(192, 196, 212) : RGB(128, 132, 152)); }
    }
    for (int l = 0; l < 3; l++) { // its edge, its light blue front, its white
        static const int c[3] = { RGB(96, 128, 208), RGB(184, 212, 248), RGB(248, 248, 248) };
        int r = 7 - l, in = l == 2 ? 4 : 0;
        rect(x, y, 8 - in, 32, c[l]);
        disc(x + 11 + sway - in, y + 8, r, r, c[l]); disc(x + 8 - sway - (in ? 1 : 0), y + 17, r, r, c[l]); disc(x + 11 + sway - in, y + 24, r, r, c[l]);
    }
    sprite(&art_mini[BILLY], MINI_SIDE + (up ? 1 : walk_frame(tick)), x + 28, y + 18 - up, 0);
}
static int demo(const void *state, const Match *m, int p, int line) {
    const Run *g = state;
    const Runner *r = &g->r[p];
    int x = r->x / ONE, tap = m->tick / 4 & 1, w = wall(g, (x + 30) / SECTION), b = BTN_RIGHT;
    if (r->mode == STUCK) return (p ? line != 1 && m->tick % 16 < 4 : tap) ? BTN_A : 0; // on line 1 friends wait for seat 0
    if (r->mode != RUN) return tap ? r->mode == SAFE ? BTN_B : BTN_A : 0;
    // help a friend: seat 0 does it, and on line 2 nobody helps seat 0
    for (int q = 1; q < MAXP; q++) if (!p && line != 2 && r->ground && m->here[q] && g->r[q].mode == STUCK && abs(g->r[q].x / ONE - x) < 100 && g->r[q].x / ONE > front(g) + 24) {
        int d = g->r[q].x / ONE - x;
        if (abs(d) > 24) { if (d < 0) return BTN_LEFT; break; }
        return g->r[q].oops < 20 && m->tick % 16 < 8 ? BTN_B : 0;
    }
    if (w > x && w - x < 50 + p) return BTN_RIGHT | ((m->tick + p * 5) % 16 < 8 ? BTN_B : 0);
    int low = 0, t = m->tick % 540; // a branch is coming: only a small jump
    for (int d = 0; d < 90; d += 8) low |= what(g, x + d) == 'b';
    if (!r->ground) return b | (r->vy > (low || (line == 0 && t < 70) ? 600 : 0) ? BTN_A : 0);
    if (line < 0 ? p == 2 && x / 128 % 2 == 0 : line == 2 ? !p : p == 1 && t > 140) return b | (line > 0 && what(g, x + 8) == 'b' ? BTN_A : 0); // this one doesn't look
    for (int d = 2; d < 18; d++) if (what(g, x + d) == 'r' ? d < 15 : d < 8 && hole(g, m, x + d)) return b | BTN_A;
    if (line == 0 && !p && !low && (t == 40 || t == 90)) { // a small jump and a high one, just to show it
        for (int d = 0; d < 110; d += 8) if (what(g, x + d) != '.') return b;
        return b | BTN_A;
    }
    return b;
}

// ---- the CPU players: good runners who don't see every rock, and who come back for a friend
static uint32_t luck(const Match *m, int p, int k) { uint32_t h = (m->seed ^ (uint32_t)k * 2246822519u) + (uint32_t)(p + 1) * 2654435761u; h = (h ^ h >> 15) * 3266489917u; return (h ^ h >> 13) & 0xFFFF; }
static int cpu(const void *state, const Match *m, int p) {
    const Run *g = state;
    const Runner *r = &g->r[p];
    int x = r->x / ONE, beat = 11 + (int)luck(m, p, 0) % 4, tap = (m->tick + p * 5) % beat < 5, w = wall(g, (x + 30) / SECTION), low = 0;
    if (g->buried || g->done) return 0;
    if (r->mode == STUCK) return tap && r->oops < 16 ? BTN_A : 0; // a moment for a friend to come
    if (r->mode == BALL) return tap ? BTN_A : 0;
    if (r->mode == SAFE) return tap && g->dig ? BTN_B : 0;
    if (r->mode == FLY) return BTN_RIGHT;
    // a friend who is stuck: the closest one goes, the others only if that takes too long
    int who = -1, near = 90;
    for (int q = 0; q < MAXP; q++) if (q != p && m->here[q] && g->r[q].mode == STUCK && g->r[q].x / ONE > front(g) + 26 && abs(g->r[q].x / ONE - x) < near) { near = abs(g->r[q].x / ONE - x); who = q; }
    if (who >= 0 && r->ground) {
        int d = g->r[who].x / ONE - x, late = g->r[who].oops, closest = 1;
        for (int q = 0; q < MAXP; q++) if (q != p && q != who && m->here[q] && g->r[q].mode == RUN && abs(g->r[q].x - g->r[who].x) < abs(r->x - g->r[who].x)) closest = 0;
        if (late < (closest ? 24 - (int)luck(m, p, 1) % 10 : 1)) {
            if (near <= 26) return tap && !r->wait ? BTN_B : 0;
            if (d < 0 && what(g, x - 8) != '^' && what(g, x - 8) != 'c' && what(g, x - 12) != 'r') return BTN_LEFT;
            if (d < 0 && near <= REACH) return tap && !r->wait ? BTN_B : 0;
        }
    }
    if (w > x && w - x < 50) return BTN_RIGHT | (tap ? BTN_B : 0);
    for (int d = 0; d < 90; d += 8) low |= what(g, x + d) == 'b';
    if (!r->ground) return BTN_RIGHT | (r->vy > (low ? 600 : 0) ? m->held[p] & BTN_A : 0); // a branch is coming: only a small jump
    for (int d = 2; d < 30; d++) {
        int rock = what(g, x + d) == 'r';
        if (!rock && !hole(g, m, x + d)) continue;
        int e = (int)luck(m, p, (x + d) / 8 + 1000 * g->wiped), miss = e % 100 < 9 + (int)luck(m, p, 2) % 6, at = rock ? 13 + e / 100 % 10 : 4 + e / 100 % 8;
        return BTN_RIGHT | (!miss && d <= at ? BTN_A & ~m->held[p] : 0);
    }
    return BTN_RIGHT;
}

static const Endless endless = { "Run! How far can you get?", { NULL }, "m", 1, 0 };
const GameDef game_avalanche = { "Avalanche Run", "Outrun the snow together!", { "A: Jump. Hold: higher", "B: Pull friends up, kick walls", "A: Tap, tap, tap to get free" },
                                 10, 1, SONG_AVALANCHE, GAME(Run), start, step, draw, TEAMS_NO, icon, demo, cpu, &endless };
