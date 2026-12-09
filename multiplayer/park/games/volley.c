// Snow Volleyball: two teams (1 vs 1 up to 2 vs 2, a CPU evens them out) and a big snowball over a candy-cane net, side view. First to 7 points, or the most after 2:00.
// Chill rules: you never press anything to hit. The snowball bounces off your head by itself: the first touch is a bump, the second a set up by the net,
// the last one goes over (a team of one has two touches). A ring on the snow shows where the snowball comes down. A: jump. Jump into it by the net: a spike.
// The server presses A to serve; nothing serves by itself. The clock stops while a point is cheered, and a rally still going when it runs out doesn't count.
// A tie at the end: 30 seconds where the next point wins, then a tie. Long rallies end by themselves: after a few times over, the lobs get flatter and faster, into the gap.
#include "../park.h"

enum { GROUND = 160, NETX = 120, NETTOP = 104, WALL = 7, BR = 8, HEAD = 24, REACH = 19, BODY = 11 }; // pixels. HEAD: the head's middle above the feet
enum { G = 11, PG = 40, JUMP = 900, WALK = 330, COOL = 22 };                                   // fixed point (ONE is a pixel), per frame
enum { WIN = 7, TIME = 120 * 60, EXTRA = 30 * 60, CHEER = 110 };
enum { SERVE, RALLY, POINT };
enum { W_NONE, W_BUMP, W_SET, W_OVER, W_SPIKE, W_SERVE, W_NET };
typedef struct {
    int32_t x, y, vy;   // the feet
    uint8_t cool, moving, flip, spare;
} Player;
typedef struct {
    int32_t phase, t, time, extra;
    int32_t pts[2], serving, server, turn[2], rallies, hits, overs; // overs: how often it went over in this rally
    int32_t bx, by, bvx, bvy;            // the snowball
    int32_t on, touches;                 // the team that touches it now, and how often it did
    int32_t winner, landx;               // the last point
    int32_t word, wx, wy, wt;            // "Bump!" over someone's head
    uint8_t side[MAXP];                  // side: 0 left (red), 1 right (blue)
    Player s[MAXP];
} Volley;

static int dir(int t) { return t ? -1 : 1; } // toward the net
static int members(const Volley *g, const Match *m, int t) { int n = 0; for (int p = 0; p < MAXP; p++) n += m->here[p] && g->side[p] == t; return n; }
static int rank(const Volley *g, const Match *m, int p) { int r = 0; for (int q = 0; q < p; q++) r += m->here[q] && g->side[q] == g->side[p]; return r; }
static int nth(const Volley *g, const Match *m, int t, int k) { // the k-th person of a team, round and round
    int n = members(g, m, t);
    if (!n) return -1;
    k %= n;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->side[p] == t && !k--) return p;
    return -1;
}
static int at(int t, int d) { return (NETX - dir(t) * d) * ONE; } // d pixels from the net, on side t
static int spot(const Volley *g, const Match *m, int p, int skip) { // where p waits. skip: the server stands elsewhere
    static const uint8_t spots[4][3] = { { 0 }, { 62 }, { 40, 88 }, { 32, 62, 94 } };
    int t = g->side[p], n = members(g, m, t) - (skip >= 0), r = rank(g, m, p) - (skip >= 0 && skip < p);
    return at(t, spots[clampi(n, 1, 3)][clampi(r, 0, 2)]);
}

// ---- the snowball: one frame of flight. Returns 1 at the net, 2 at a wall, 3 on the snow
static int fly(int32_t *x, int32_t *y, int32_t *vx, int32_t *vy) {
    int was = *x, r = 0;
    *vy += G; *x += *vx; *y += *vy;
    if (*x < (WALL + BR) * ONE) { *x = (WALL + BR) * ONE; *vx = abs(*vx) / 4; r = 2; }
    if (*x > (GW - WALL - BR) * ONE) { *x = (GW - WALL - BR) * ONE; *vx = -abs(*vx) / 4; r = 2; }
    if (*y > (NETTOP - 2) * ONE && abs(*x - NETX * ONE) < (BR + 2) * ONE) {
        int s = was < NETX * ONE ? -1 : was > NETX * ONE ? 1 : (*vx > 0 ? -1 : 1);
        *x = NETX * ONE + s * (BR + 2) * ONE; *vx = s * (abs(*vx) / 2 + 40);
        if (*vy < 0) *vy = 0;
        r = 1;
    }
    if (*y >= (GROUND - BR) * ONE) { *y = (GROUND - BR) * ONE; r = 3; }
    return r;
}
static int crosses(const Volley *g) { // does it get over the net?
    int32_t x = g->bx, y = g->by, vx = g->bvx, vy = g->bvy, from = x < NETX * ONE;
    for (int i = 0; i < 400; i++) {
        int r = fly(&x, &y, &vx, &vy);
        if (r == 1 || r == 3) return 0;
        if (from ? x > (NETX + BR + 2) * ONE : x < (NETX - BR - 2) * ONE) return 1; // past the net, all of it
    }
    return 0;
}
// Where the snowball is when it has come down to height y (pixels) on its way down, after at most `most` frames. *when: in how many frames
static int predict(const Volley *g, int y, int most, int *when) {
    int32_t x = g->bx, by = g->by, vx = g->bvx, vy = g->bvy;
    for (int i = 0; i < most; i++) {
        int r = fly(&x, &by, &vx, &vy);
        if ((vy > 0 && by >= y * ONE) || r == 3) { if (when) *when = i + 1; return x; }
    }
    if (when) *when = most;
    return x;
}
static void toss(Volley *g, int xt, int yt, int apex) { // a high one, through the top at height apex, down at xt, yt
    int h = g->by - apex * ONE, h2;
    if (h < 10 * ONE) h = 10 * ONE;
    int vy = isqrt((int64_t)2 * G * h), t = vy / G;
    h2 = yt - (g->by - h);
    t += isqrt((int64_t)2 * (h2 > 0 ? h2 : 0) / G);
    g->bvy = -vy;
    g->bvx = (xt - g->bx) / (t > 1 ? t : 1);
}
static void over(Volley *g) { // higher until it clears the net
    for (int k = 0; k < 40 && !crosses(g); k++) g->bvy -= 24;
}
// Where a lob lands on side t: anywhere, but a spike or a lob in a long rally goes into the biggest gap, so that it ends
static int target(Volley *g, Match *m, int t, int gap) {
    int best = 34 + rnd(m, 64);
    if (!gap && g->overs < 6 && g->time) return at(t, best);
    int far = -1;
    for (int d = 30; d <= 100; d += 7) {
        int near = 999;
        for (int q = 0; q < MAXP; q++) if (m->here[q] && g->side[q] == t) near = clampi(abs(g->s[q].x - at(t, d)) / ONE, 0, near);
        if (near > far) { far = near; best = d; }
    }
    return at(t, best);
}
static void say(Volley *g, const Match *m, int word, int x, int y) { g->word = word; g->wx = x; g->wy = y; g->wt = m->tick; }

static void place(Volley *g, Match *m) { // ready to serve
    int t = g->serving;
    if (!members(g, m, t)) t = g->serving = !t;
    g->server = nth(g, m, t, g->turn[t]);
    for (int p = 0; p < MAXP; p++) {
        Player *s = &g->s[p];
        *s = (Player){ .y = GROUND * ONE, .flip = g->side[p] };
        if (!m->here[p]) continue;
        s->x = p == g->server ? at(t, 102) : spot(g, m, p, g->side[p] == t ? g->server : -1);
    }
    g->phase = SERVE; g->t = 0; g->on = t; g->touches = 0;
}
static void start(void *state, Match *m) {
    Volley *g = state;
    int k = 0;
    for (int p = 0; p < MAXP; p++) g->side[p] = m->teams ? m->team[p] : m->here[p] ? k++ & 1 : 0;
    g->time = TIME; g->word = W_NONE; g->wt = -999;
    g->serving = rnd(m, 2);
    place(g, m);
}

static void hit(Volley *g, Match *m, int p) {
    Player *s = &g->s[p];
    int t = g->side[p], n = members(g, m, t), most = n > 1 ? 3 : 2, air = s->y < (GROUND - 6) * ONE, d = abs(s->x - NETX * ONE) / ONE;
    if (g->on != t) { g->on = t; g->touches = 0; }
    g->touches++; g->hits++;
    s->cool = COOL;
    if (g->by > s->y - (HEAD + BR) * ONE) g->by = s->y - (HEAD + BR) * ONE; // from the top of the head
    if (abs(g->bx - NETX * ONE) < (BR + 3) * ONE) g->bx = NETX * ONE - dir(t) * (BR + 3) * ONE; // never inside the net
    if (air && d < 54 && g->by < (NETTOP + 6) * ONE) { // a spike: fast and down, into their side
        int xt = target(g, m, !t, 1), dx = xt - g->bx, dy = (GROUND - BR) * ONE - g->by, T = clampi(abs(dx) / (3 * ONE / 2 + ONE), 24, 60);
        g->bvx = dx / T; g->bvy = (dy - G * T * T / 2) / T;
        over(g);
        say(g, m, W_SPIKE, s->x / ONE, s->y / ONE - 50); sfx(m, SFX_SMASH, EVERYONE);
        g->touches = 9; g->overs++;
    } else if (g->touches >= most) { // over: a high lob somewhere on their side
        int xt = target(g, m, !t, 0), late = g->time ? g->overs - 5 : 10;
        toss(g, xt, (GROUND - BR) * ONE, 40 + rnd(m, 12));
        if (late > 0) { // a long rally: flatter and faster, into the gap, so it ends
            int T = clampi(76 - late * 6, 28, 76), dx = xt - g->bx, dy = (GROUND - BR) * ONE - g->by;
            g->bvx = dx / T; g->bvy = (dy - G * T * T / 2) / T;
        }
        over(g);
        g->overs++;
        say(g, m, W_OVER, s->x / ONE, s->y / ONE - 50); sfx(m, SFX_BUMP, EVERYONE);
    } else if (g->touches == 1 && n > 1) { // a bump: up, to the middle of our side
        toss(g, at(t, 46), (GROUND - HEAD - 8) * ONE, 46 + rnd(m, 10));
        say(g, m, W_BUMP, s->x / ONE, s->y / ONE - 50); sfx(m, SFX_BUMP, EVERYONE);
    } else { // a set: up by the net, ready to spike
        toss(g, at(t, 24), (GROUND - HEAD - 8) * ONE, 40 + rnd(m, 10));
        say(g, m, n > 1 ? W_SET : W_BUMP, s->x / ONE, s->y / ONE - 50); sfx(m, SFX_BUMP, EVERYONE);
    }
}

static void move(Volley *g, Match *m, int p) {
    Player *s = &g->s[p];
    int t = g->side[p], b = m->held[p], lo = t ? (NETX + BODY) * ONE : (WALL + BODY) * ONE, hi = t ? (GW - WALL - BODY) * ONE : (NETX - BODY) * ONE;
    if (s->cool) s->cool--;
    s->moving = 0;
    if (!(g->phase == SERVE && p == g->server)) {
        if (b & BTN_LEFT) { s->x -= WALK; s->moving = 1; s->flip = 1; }
        if (b & BTN_RIGHT) { s->x += WALK; s->moving = 1; s->flip = 0; }
        if (m->pressed[p] & BTN_A && s->y >= GROUND * ONE) { s->vy = -JUMP; sfx(m, SFX_JUMP, p); }
    }
    s->x = clampi(s->x, lo, hi);
    if (s->y < GROUND * ONE || s->vy) {
        s->vy += PG; s->y += s->vy;
        if (s->y >= GROUND * ONE) { s->y = GROUND * ONE; s->vy = 0; }
    }
    if (!s->moving && g->phase == RALLY) s->flip = g->bx < s->x; // watch the snowball
}

static void point(Volley *g, Match *m, int team) {
    g->pts[team]++;
    g->winner = team; g->landx = g->bx;
    g->phase = POINT; g->t = 0; g->rallies++;
    if (g->serving != team) g->turn[team]++; // the serve comes back: the next one of the team serves
    g->serving = team;
    sfx(m, SFX_SPLASH, EVERYONE);
    for (int p = 0; p < MAXP; p++) if (m->here[p]) sfx(m, g->side[p] == team ? SFX_CHEER : SFX_AWW, p);
}

static void step(void *state, Match *m) {
    Volley *g = state;
    for (int p = 0; p < MAXP; p++) m->score[p] = g->pts[g->side[p]];
    if (!members(g, m, 0) || !members(g, m, 1)) { // a whole team left: the team that stays wins
        int rest = members(g, m, 1) > 0, top = g->pts[0] > g->pts[1] ? g->pts[0] : g->pts[1];
        if (g->pts[rest] <= g->pts[!rest]) g->pts[rest] = top + 1;
        for (int p = 0; p < MAXP; p++) m->score[p] = g->pts[g->side[p]];
        m->over = 1;
        return;
    }
    g->t++;
    if (g->phase != POINT && g->time > 0) {
        g->time--;
        if (g->time && g->time <= 5 * 60 && g->time % 60 == 0) sfx(m, SFX_COUNTDOWN, EVERYONE);
        if (!g->time && g->phase == RALLY) { // time's up, also in the middle of a rally: that one doesn't count
            sfx(m, SFX_WHISTLE, EVERYONE);
            place(g, m);
        }
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) move(g, m, p);

    if (g->phase == SERVE) {
        if (g->time == 0) { // time is up between points
            if (g->extra || g->pts[0] != g->pts[1]) { m->over = 1; return; }
            g->extra = 1; g->time = EXTRA; g->t = 0;
            sfx(m, SFX_WHISTLE, EVERYONE);
        }
        if (g->server < 0 || !m->here[g->server] || g->side[g->server] != g->serving) { place(g, m); return; } // the server left
        Player *s = &g->s[g->server];
        g->bx = s->x + dir(g->serving) * 7 * ONE; g->by = s->y - 30 * ONE; g->bvx = g->bvy = 0;
        if (g->t > 30 && m->pressed[g->server] & BTN_A) {
            toss(g, NETX * ONE + dir(g->serving) * (40 + rnd(m, 60)) * ONE, (GROUND - BR) * ONE, 34 + rnd(m, 14));
            over(g);
            g->phase = RALLY; g->t = 0; g->on = g->serving; g->touches = 9; g->overs = 0;
            s->cool = COOL;
            say(g, m, W_SERVE, s->x / ONE, s->y / ONE - 60); sfx(m, SFX_WHOOSH, EVERYONE);
        }
    } else if (g->phase == RALLY) {
        int r = fly(&g->bx, &g->by, &g->bvx, &g->bvy);
        if (r == 1) { sfx(m, SFX_BOUNCE, EVERYONE); say(g, m, W_NET, NETX, NETTOP - 16); }
        if (r == 2) sfx(m, SFX_BOUNCE, EVERYONE);
        int best = -1, bd = REACH * REACH;
        for (int p = 0; p < MAXP; p++) { // it bounces off the nearest head, if it's coming down onto it (or they jump up into it)
            const Player *s = &g->s[p];
            if (!m->here[p] || s->cool || (g->bvy <= 0 && s->vy >= 0) || (g->bx < NETX * ONE) != !g->side[p]) continue; // never over the net
            int dx = (g->bx - s->x) / ONE, dy = (g->by - (s->y - HEAD * ONE)) / ONE, d = dx * dx + dy * dy;
            if (d < bd) { bd = d; best = p; }
        }
        if (best >= 0 && r != 3) hit(g, m, best);
        else if (r == 3) point(g, m, g->bx < NETX * ONE);
    } else { // POINT: everyone cheers or sighs for a moment
        if (g->t < CHEER) return;
        if (g->pts[0] >= WIN || g->pts[1] >= WIN || g->extra) { m->over = 1; return; }
        place(g, m);
    }
    for (int p = 0; p < MAXP; p++) m->score[p] = g->pts[g->side[p]];
}

// ---- the picture
static const Match both = { .teams = 1, .team = { 0, 1 } }; // the colors of the teams themselves
#define OUTLINE RGB(40, 40, 72)
static const uint16_t party[5] = { RGB(248, 224, 48), RGB(232, 48, 48), RGB(64, 120, 240), RGB(48, 168, 72), RGB(248, 128, 192) };
static void draw_tree(int x, int y) {
    static const char *const tree[] = {
        "....Y....", "...gGg...", "..gGRGg..", "..gGGGg..", ".gGYGGBg.", ".gGGGGGg.", "gGBGGGRGg", "gGGGGGGGg", ".gRGGYGg.", "gGGGGGGGg", "gGGGBGGGg", "ggggggggg", "....n....", "....n....",
    };
    art(tree, 14, x, y, 0);
}
static void draw_ball(int x, int y) {
    disc(x, y, BR + 1, BR + 1, OUTLINE);
    disc(x, y, BR, BR, RGB(176, 204, 240));
    disc(x - 1, y - 1, BR - 1, BR - 1, RGB(248, 248, 252));
    rect(x - 4, y - 4, 2, 2, RGB(255, 255, 255));
    rect(x + 2, y + 2, 2, 1, RGB(200, 216, 240)); rect(x - 3, y + 3, 1, 1, RGB(200, 216, 240));
}
static void draw_court(const Volley *g, const Match *m) {
    for (int y = 15; y < GROUND; y += 6) { int k = (y - 15) * 32 / (GROUND - 15); rect(0, y, GW, 6, RGB(80 + k * 3, 132 + k * 2, 208 + k)); }
    disc(54, GROUND + 6, 92, 34, RGB(208, 224, 246)); disc(196, GROUND + 8, 96, 42, RGB(196, 214, 240));
    draw_tree(26, GROUND - 32); draw_tree(84, GROUND - 22); draw_tree(158, GROUND - 26); draw_tree(214, GROUND - 34);
    for (int i = 0; i < 18; i++) { // snow
        int fx = (i * 53 + m->tick / (2 + i % 3) + isin(m->tick + i * 30) / 64) % GW, fy = 16 + (i * 37 + m->tick / (1 + i % 3)) % (GROUND - 16);
        rect(fx, fy, 1 + i % 2, 1 + i % 2, RGB(248, 248, 255));
    }
    rect(0, GROUND, GW, GH - GROUND, RGB(236, 242, 250));
    rect(0, GROUND, GW, 1, RGB(168, 192, 228));
    for (int x = WALL + 4; x < GW - WALL - 4; x += 12) rect(x, GROUND + 6, 6, 1, RGB(200, 216, 240)); // the court's line
    for (int i = 0; i < 2; i++) { // the snow walls at both ends
        int x = i ? GW - WALL : 0;
        rect(x, 15, WALL, GROUND - 15, RGB(220, 232, 248));
        rect(i ? x : WALL - 1, 15, 1, GROUND - 15, RGB(150, 178, 220));
        for (int y = 20; y < GROUND; y += 14) rect(x + 1, y, WALL - 2, 1, RGB(196, 214, 240));
    }
    // the net: a candy cane pole, a mesh and a string of lights
    int mesh = RGB(132, 156, 200), bottom = GROUND - 22;
    rect(NETX - 8, NETTOP + 2, 17, bottom - NETTOP - 2, RGB(176, 200, 236));
    shade(NETX - 8, NETTOP + 2, 17, bottom - NETTOP - 2, RGB(248, 248, 255), 12);
    for (int y = NETTOP + 6; y < bottom; y += 4) line(NETX - 8, y, NETX + 8, y, mesh);
    for (int x = NETX - 8; x <= NETX + 8; x += 4) line(x, NETTOP + 2, x, bottom, mesh);
    rect(NETX - 9, NETTOP - 1, 19, 4, RGB(248, 248, 252)); frame(NETX - 10, NETTOP - 2, 21, 6, OUTLINE);
    rect(NETX - 9, bottom, 19, 2, RGB(248, 248, 252)); frame(NETX - 10, bottom - 1, 21, 4, OUTLINE);
    rect(NETX - 2, NETTOP - 10, 5, GROUND - NETTOP + 10, OUTLINE);
    for (int y = NETTOP - 9; y < GROUND; y += 4) rect(NETX - 1, y, 3, 4, (y - NETTOP) / 4 & 1 ? RGB(248, 248, 248) : RGB(216, 40, 48));
    for (int i = 0; i < 6; i++) { int on = (m->tick / 20 + i) % 5; rect(NETX - 9 + i * 3 + (i > 2) * 2, NETTOP, 2, 2, party[on]); }
    disc(NETX, NETTOP - 12, 3, 3, RGB(248, 208, 48)); rect(NETX - 4, NETTOP - 13, 9, 1, RGB(248, 208, 48)); rect(NETX, NETTOP - 17, 1, 9, RGB(248, 208, 48));
    (void)g;
}
static int pose(const Volley *g, const Match *m, int p) {
    const Player *s = &g->s[p];
    if (g->phase == POINT && g->t > 8) return g->side[p] == g->winner ? MINI_CHEER : MINI_DOWN;
    if (g->phase == SERVE && p == g->server) return g->t / 20 % 2 ? MINI_WINDUP + 2 : MINI_SIDE;
    if (s->cool > COOL - 10) return MINI_THROW + 2;
    if (s->y < GROUND * ONE) return MINI_WINDUP + 2;
    return MINI_SIDE + (s->moving ? walk_frame(m->tick) : 0);
}
static void banner(int y, const char *t, int color, int ink) {
    int w = text_width(t) + 14;
    rect(120 - w / 2, y, w, 16, color);
    text(120, y + 8, t, ink);
}
static void draw(const void *state, const Match *m, int me) {
    const Volley *g = state;
    char t[40];
    draw_court(g, m);
    int bx = g->bx / ONE, by = g->by / ONE;
    if (g->phase == RALLY) { // the ring where it comes down, in the color of the team it lands on
        int lx = predict(g, GROUND - BR, 400, NULL) / ONE, k = m->tick / 6 % 3, c = color_of(&both, lx > NETX);
        ellipse(lx, GROUND + 3, 10 + k, 3 + k / 2, OUTLINE); ellipse(lx, GROUND + 2, 10 + k, 3 + k / 2, c); ellipse(lx, GROUND + 2, 9 + k, 3, c);
    }
    disc(bx, GROUND + 3, clampi(9 - (GROUND - by) / 20, 3, 9), 2, RGB(176, 196, 228)); // its shadow
    for (int p = 0; p < MAXP; p++) if (m->here[p]) { const Player *s = &g->s[p]; disc(s->x / ONE, GROUND + 3, 11 - (GROUND * ONE - s->y) / ONE / 6, 2, RGB(176, 196, 228)); }
    for (int k = 0; k < 2; k++) for (int p = 0; p < MAXP; p++) { // the others first, you on top
        if (!m->here[p] || (p == me) != k) continue;
        const Player *s = &g->s[p];
        int f = pose(g, m, p), hop = f == MINI_CHEER ? abs(isin(g->t * 6)) / 48 : 0;
        int x = s->x / ONE, y = s->y / ONE - hop;
        ellipse(x, y - 1, 12, 4, shade_of(m, p)); ellipse(x, y - 2, 12, 4, color_of(m, p)); ellipse(x, y - 2, 11, 3, color_of(m, p)); // a ring in the team color
        sprite_big(&art_mini[m->who[p]], f, x, y - 16, f == MINI_CHEER || f == MINI_DOWN ? 0 : s->flip, 2);
        if (p == me) sprite(&art_arrow, m->tick / 16 & 1, x, y - 42, 0);
    }
    if (g->phase == RALLY && abs(g->bvx) + abs(g->bvy) > 900) for (int i = 3; i > 0; i--) disc(bx - g->bvx * i * 2 / ONE, by - g->bvy * i * 2 / ONE, 6 - i, 6 - i, RGB(200, 220, 248)); // a spike's trail
    if (g->phase == POINT) {
        int age = g->t, lx = g->landx / ONE;
        if (age < 18) sprite(&art_splat, age / 6, lx, GROUND - 4, 0);
        if (age < 30) for (int a = 0; a < 256; a += 32) rect(lx + icos(a) * (4 + age) / 256, GROUND - 4 + isin(a) * (2 + age / 2) / 256 - age / 3, 2, 2, RGB(248, 248, 255));
        if (age >= 12) draw_ball(lx, GROUND - BR + 2);
    } else if (by < 10) { // above the picture: an arrow
        int k = m->tick / 8 % 2;
        disc(bx, 22 + k, 5, 4, OUTLINE); rect(bx - 3, 18 + k, 7, 3, OUTLINE);
        disc(bx, 22 + k, 4, 3, RGB(248, 248, 252));
    } else draw_ball(bx, by);
    if (g->word && m->tick - g->wt < 36) { // what that touch was
        static const char *const words[] = { "", "Bump!", "Set!", "Over!", "Spike!", "Serve!", "Net!" };
        int age = m->tick - g->wt;
        text(clampi(g->wx, 26, GW - 26), clampi(g->wy - age / 3, 26, GH), words[g->word], g->word == W_SPIKE ? YELLOW : g->word == W_NET ? RED : WHITE);
    }

    if (g->phase == POINT) {
        int side = g->winner, up = g->t < 8 ? (8 - g->t) * 5 : 0, won = g->pts[side] >= WIN || g->extra;
        for (int i = 0; i < 36; i++) { // confetti over the side that scored
            int sx = (side ? 124 : 4) + (i * 59 + isin(g->t * 3 + i * 40) / 40 + 400) % 112, sy = 16 + g->t * (3 + i % 3) / 2 - i * 37 % 90;
            if (sy > 15 && sy < GROUND) rect(sx, sy, 2 + i % 2, 2 + (g->t / 6 + i) % 2, party[i % 5]);
        }
        text_big(120, 44 - up, won ? (side ? "Blue wins!" : "Red wins!") : "Point!", side ? BLUE : RED, won ? 2 : 3);
        if (!won) { snprintf(t, sizeof t, "%s %d - %d %s", "Red", g->pts[0], g->pts[1], "Blue"); banner(64, t, OUTLINE, WHITE); }
    } else if (g->phase == SERVE) {
        if (g->extra) banner(20, "Next point wins!", OUTLINE, YELLOW);
        else if (me >= 0 && me == g->server) banner(20, "A: Serve!", shade_of(m, me), WHITE);
        else if (g->rallies == 0 && me >= 0) banner(20, g->side[me] ? "You are blue, on the right" : "You are red, on the left", shade_of(m, me), WHITE);
        else if (g->rallies == 0) banner(20, "First to 7 points!", OUTLINE, WHITE);
        else if (g->server >= 0) { snprintf(t, sizeof t, "%s serves", names[m->who[g->server]]); banner(20, t, OUTLINE, WHITE); }
    }
    // the top bar
    rect(0, 0, GW, 15, OUTLINE);
    for (int i = 0; i < 2; i++) {
        int x = i ? GW - 88 : 0, mine = me >= 0 && g->side[me] == i;
        rect(x, 0, 88, 14, shade_of(&both, i));
        rect(x, 0, 88, 2, color_of(&both, i));
        snprintf(t, sizeof t, "%d", g->pts[i]);
        text(i ? GW - 78 : 78, 7, t, g->phase == POINT && g->winner == i && g->t / 8 % 2 ? YELLOW : WHITE);
        strcpy(t, i ? "Blue" : "Red");
        if (mine) strcat(t, " (you)");
        text(i ? GW - 34 : 34, 7, t, mine ? YELLOW : WHITE);
    }
    int sec = (g->time + 59) / 60;
    snprintf(t, sizeof t, "%d:%02d", sec / 60, sec % 60);
    text(120, 7, t, g->extra || sec <= 10 ? RED : WHITE);

}

// ---- the game picker and the how-to
static void icon(int x, int y, int tick) { // a snowball flies over the net, back and forth
    int k = tick * 2 % 96, f = k < 48 ? k : 96 - k, bx = x + 8 + f * 32 / 48, by = y + 24 - (f * (48 - f)) / 28;
    rect(x, y, 48, 32, RGB(112, 160, 224));
    rect(x, y + 26, 48, 6, RGB(236, 242, 250));
    rect(x + 22, y + 10, 4, 18, RGB(40, 40, 72));
    for (int i = 0; i < 4; i++) rect(x + 23, y + 11 + i * 4, 2, 2, RGB(216, 40, 48));
    rect(x + 20, y + 10, 8, 2, RGB(248, 248, 252));
    disc(x + 7, y + 24, 4, 4, color_of(&both, 0)); disc(x + 41, y + 24, 4, 4, color_of(&both, 1));
    disc(bx, by, 6, 6, RGB(40, 40, 72)); disc(bx, by, 5, 5, RGB(248, 248, 252)); rect(bx - 3, by - 3, 2, 2, RGB(176, 204, 240));
}

static unsigned luck(const Match *m, int p, unsigned what, unsigned when) { // 0 to 99. The same numbers give the same luck, all game long
    unsigned game = m->luck, h = what * 0x9E3779B1u ^ (when + 1) * 0x85EBCA6Bu ^ (game * 10 + p + 1) * 0xC2B2AE35u;
    h = (h ^ h >> 15) * 0x2C1B3C6Du; h = (h ^ h >> 12) * 0x297A2D39u;
    return (h ^ h >> 15) % 100;
}
static int walk(int dx) { return dx > 3 * ONE ? BTN_RIGHT : dx < -3 * ONE ? BTN_LEFT : 0; }
// Who of my team goes for it: the nearest to where it comes down (seat order when equal)
static int mine(const Volley *g, const Match *m, int p, int x) {
    int t = g->side[p], d = abs(g->s[p].x - x);
    for (int q = 0; q < MAXP; q++) if (q != p && m->here[q] && g->side[q] == t) { int e = abs(g->s[q].x - x); if (e < d || (e == d && q < p)) return 0; }
    return 1;
}
// Buttons that play well, or worse: err is how many pixels off, jump how often (of 100) it tries a spike
static int play(const Volley *g, const Match *m, int p, int err, int jump, int wait) {
    const Player *s = &g->s[p];
    int t = g->side[p];
    if (g->phase == SERVE) return p == g->server ? g->t > wait ? BTN_A : 0 : walk(spot(g, m, p, g->side[p] == g->serving ? g->server : -1) - s->x);
    if (g->phase != RALLY) return 0;
    int x = predict(g, GROUND - HEAD - BR, 400, NULL), ours = (x < NETX * ONE) == !t;
    if (!ours || !mine(g, m, p, x)) return walk(spot(g, m, p, -1) - s->x);
    int b = walk(x + err * ONE - s->x), when = 0;
    int fx = predict(g, GROUND - HEAD - 36 - BR, 60, &when); // high enough for a jump by the net?
    if (jump && s->y >= GROUND * ONE && g->on == t && g->touches >= 1 && g->touches < 9 && abs(fx - NETX * ONE) < 50 * ONE && abs(fx - s->x) < 10 * ONE && when >= 14 && when <= 20)
        b |= jump >= 100 || (int)luck(m, p, 5, g->hits) < jump ? BTN_A : 0;
    return b;
}
static int demo(const void *state, const Match *m, int p, int line) {
    const Volley *g = state;
    if (line == 2 && g->phase == RALLY && g->word == W_SPIKE && g->touches == 9 && g->side[p] != g->on) return g->s[p].x > predict(g, GROUND - BR, 400, NULL) ? BTN_RIGHT : BTN_LEFT; // too slow for that spike: it lands
    if (line == 1 && g->phase == RALLY && (m->tick + p * 23) % 80 < 3) return BTN_A; // look, a jump
    return play(g, m, p, 0, line == 0 ? 0 : 100, 40);
}
// A CPU sees where it comes down a bit wrong (another guess for every touch) and only looks again every 12 frames, so it often stands a step off
static int cpu(const void *state, const Match *m, int p) {
    const Volley *g = state;
    int ahead = clampi(g->pts[g->side[p]] - g->pts[!g->side[p]], 0, 3);
    if (g->phase == RALLY && (m->tick + p * 5) % 12) return m->held[p] & (BTN_LEFT | BTN_RIGHT);
    int err = ((int)luck(m, p, 1, g->hits) - 50) * (23 + ahead * 4) / 50;
    if (luck(m, p, 2, g->hits) < 30) err = 0;
    return play(g, m, p, err, 25, 50 + (int)luck(m, p, 3, g->rallies) * 3 / 4);
}

const GameDef game_volley = { "Snow Volleyball", "Land it on their side!", { "+: Run to the ring in the snow", "The ball bounces off your head", "A: Jump. By the net: a spike!" },
                             4, 0, SONG_PARTY, GAME(Volley), start, step, draw, TEAMS_ALWAYS, icon, demo, cpu, .shows = SHOWS_SCORE, .unit = "points", .balance = 1, .unused = BTN_B };
