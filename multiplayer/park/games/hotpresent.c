// Hot Present: someone holds a ticking present. Touch somebody to pass it on, or press A to throw it on its ribbon (a miss
// comes back to you). It ticks faster and gets redder, then POP: whoever has it loses a heart, and without hearts you're out.
// Whoever passes one on is safe from every present for 1 second (1.5 while there are more presents), and blinks. Last one in wins.
// 2 players have 3 hearts (best of 5), 3 or 4 players have 2, more have 1. Big groups start with 2 or 3 presents, which pop
// together, until 3 or fewer people are left: 10 people need 4 rounds. People push each other apart a little, so you can see who is who. Out: walk along the fence and roll snowballs down the yard. They make the
// people they hit slow for a moment. A dash shakes the snow off, or smashes the ball.
// Every round is played in another yard (decision 0129): the Snowman Garden, the Big Tree, the Ice Pond (you slide on the ice) and the
// Snow Walls, in a shuffled order. The yard is as big as the people still in need: up to 4 it fits on the screen, with more it grows
// and the picture follows you. People off the picture are shown at its edge, the ones with a present first.
// In teams (0142): the room evens the teams with CPUs. You may pass it to anyone, friends too. The game ends when one team has
// nobody left: the other team wins. The score is the team's hearts left added up (m->own: everyone's own hearts). Snowballs from
// the fence roll through friends. The hearts and the "in" count use the team colors.
#include "../park.h"

enum { DROP, RUN, POP, WIN };                                   // the present falls to its holder, the chase, the bang, the end
enum { DROP_T = 80, POP_T = 75, WIN_T = 110, LIE = 50, WALK = 40 };
enum { SPEED = 310, FAST = 375, DASH_SPEED = 760, DASH_T = 11, DASH_WAIT = 130 };
enum { THROW_T = 18, THROW_SPEED = 760, THROW_WAIT = 25, TOUCH = 13, APART = 11, STUN = 24, SAFE = 60, MIDDLE = 108, BOXES = 3, THINGS = 24, MAPS = 4 };
enum { ROLL = 600, SNOWED = 50, SNOW_SAFE = 70 };                // the snowballs: speed, how long you are slow, then how long no ball can slow you
enum { GARDEN, BIG_TREE, POND, WALLS };                         // the yards
enum { TREE, PINE, ROCK, SNOWMAN, BUSH, STUMP, GIANT, BLOCK };  // what stands in them
typedef struct {
    int32_t x, y, dir;          // feet, in ONEs; dir is an angle
    int32_t lives, out;         // out: the round they went out, 0: still in
    int16_t moving, dash, wait, stun, had, down, cheer; // frames left, except had: how often they started with it. down: frames since they were popped, 0: never
    int16_t aim, turn;          // where they look and throw, an angle. Letting go of a diagonal keeps it for 5 more frames, like in Snow Fort; turn counts them
    int16_t snow;               // counts down: slow while it is over SNOW_SAFE
    int16_t safe;               // counts down: they just passed one on and can't get any
    int16_t splat;              // frames left of the splat where their snowball broke
    int16_t vx, vy;             // on the ice: how fast they slide, in ONEs a frame
    int32_t ball, ball_x, ball_y; // out: their snowball. ball: 1 while it rolls
} Guy;
typedef struct {
    int32_t on, holder;
    int32_t flying, wait, x, y, dx, dy; // flying: frames since the throw, 0: in their hands
} Present;
typedef struct { int16_t x, y, kind, r; } Thing; // where it touches the ground, in pixels, and how far nobody can come
typedef struct {
    Guy guy[MAXP];
    Present box[BOXES];
    Thing thing[THINGS];
    int32_t phase, t, round, fuse, panic, extra, beat; // fuse: when it pops; panic: when the last, fastest ticking starts
    int32_t hw, hh, map, things, ice_rx, ice_ry;      // the yard: half its size around (120, MIDDLE), in pixels. ice: the pond's half size, 0: none
    uint8_t order[MAPS];                               // the yards, one after the other
    int32_t close_t, close_p;                          // the closest call: the fewest frames before a pop that someone passed one on, and who (seat + 1, 0: nobody yet). The results page (0140)
} Hot;

static int alive(const Hot *g, const Match *m, int p) { return m->here[p] && g->guy[p].lives > 0; }
static int holding(const Hot *g, int p) { // 0: no, 1 to 3: which present
    for (int i = 0; i < BOXES; i++) if (g->box[i].on && g->box[i].holder == p) return i + 1;
    return 0;
}
static int left(const Hot *g, const Match *m) { int n = 0; for (int p = 0; p < MAXP; p++) n += alive(g, m, p); return n; }
static int team_left(const Hot *g, const Match *m, int t) { int n = 0; for (int p = 0; p < MAXP; p++) n += alive(g, m, p) && m->team[p] == t; return n; }
static int decided(const Hot *g, const Match *m) { return m->teams ? !team_left(g, m, 0) || !team_left(g, m, 1) : left(g, m) <= 1; } // last one in, or in teams the last team
static int won(const Hot *g, const Match *m, int p) { return m->teams ? team_left(g, m, m->team[p]) > 0 : alive(g, m, p); }     // at the end: still in, or on the team that is
static int friends(const Match *m, int p, int q) { return m->teams && m->team[p] == m->team[q]; } // never in versus
static int roll_wait(const Hot *g, const Match *m) { return 90 + 15 * (count_here(m) - left(g, m)); } // more people at the fence, fewer balls each
static int row(const Hot *g) { return MIDDLE - g->hh - 18; }        // where the people who are out stand, behind the fence
static int big(const Hot *g) { return g->hw > 112 || g->hh > 62; }  // bigger than the picture: it follows you
static int on_ice(const Hot *g, int x, int y) {                     // in pixels
    if (!g->ice_rx) return 0;
    int64_t dx = (int64_t)(x - 120) * g->ice_ry, dy = (int64_t)(y - MIDDLE) * g->ice_rx, r = (int64_t)g->ice_rx * g->ice_ry;
    return dx * dx + dy * dy < r * r;
}

// ---- the yards. A piece is one thing, or a row (down: a column) of n snow blocks, n + more in a big yard. Place in % of the half size
typedef struct { int8_t px, py, kind, n, more, down, big; } Piece;
static const Piece yards[MAPS][8] = {
    { { -56, 0, TREE, 1, 0, 0, 0 }, { 56, 0, PINE, 1, 0, 0, 0 }, { 0, -44, SNOWMAN, 1, 0, 0, 0 }, { 0, 44, SNOWMAN, 1, 0, 0, 0 },          // the Snowman Garden
      { -64, -60, BUSH, 1, 0, 0, 1 }, { 64, 60, BUSH, 1, 0, 0, 1 }, { -64, 60, ROCK, 1, 0, 0, 1 }, { 64, -60, ROCK, 1, 0, 0, 1 } },
    { { 0, 0, GIANT, 1, 0, 0, 0 }, { -76, 0, STUMP, 1, 0, 0, 0 }, { 76, 0, STUMP, 1, 0, 0, 0 }, { -54, -64, SNOWMAN, 1, 0, 0, 1 },        // the Big Tree
      { 54, 64, SNOWMAN, 1, 0, 0, 1 }, { 54, -64, BUSH, 1, 0, 0, 1 }, { -54, 64, BUSH, 1, 0, 0, 1 }, { 0, 0, 0, 0, 0, 0, 0 } },
    { { -80, -44, PINE, 1, 0, 0, 0 }, { 80, 44, PINE, 1, 0, 0, 0 }, { -80, 44, ROCK, 1, 0, 0, 1 }, { 80, -44, ROCK, 1, 0, 0, 1 },           // the Ice Pond
      { 0, -76, STUMP, 1, 0, 0, 1 }, { 0, 76, STUMP, 1, 0, 0, 1 }, { 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0 } },
    { { 0, -46, BLOCK, 3, 2, 0, 0 }, { 0, 46, BLOCK, 3, 2, 0, 0 }, { -64, 0, BLOCK, 2, 1, 1, 0 }, { 64, 0, BLOCK, 2, 1, 1, 0 },             // the Snow Walls
      { -66, -72, TREE, 1, 0, 0, 1 }, { 66, 72, TREE, 1, 0, 0, 1 }, { 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0 } },
};
static const char *const yard_names[MAPS] = { "Snowman Garden", "Big Tree", "Ice Pond", "Snow Walls" };

// The yard for n people: the same as always up to 4 (it fits on the screen, above the hearts), then bigger steps up to 10.
// Everyone keeps their place in it, only nearer to or farther from the middle
static void new_yard(Hot *g, const Match *m, int n) {
    int hw = n <= 4 ? 80 + n * 4 : n <= 6 ? 136 : n <= 8 ? 156 : 176, hh = n <= 4 ? (m->players <= 4 ? clampi(45 + n * 2, 46, 50) : 56) : n <= 6 ? 80 : n <= 8 ? 92 : 104;
    for (int p = 0; p < MAXP && g->hw; p++) {
        Guy *u = &g->guy[p];
        u->x = 120 * ONE + (int32_t)((int64_t)(u->x - 120 * ONE) * hw / g->hw);
        u->y = MIDDLE * ONE + (int32_t)((int64_t)(u->y - MIDDLE * ONE) * hh / g->hh);
        u->ball = u->vx = u->vy = 0;
    }
    g->hw = hw; g->hh = hh;
    g->map = g->order[g->round % MAPS];
    g->things = 0;
    for (int i = 0; i < 8; i++) {
        const Piece *a = &yards[g->map][i];
        int k = a->n + (big(g) ? a->more : 0);
        if (!a->n || (a->big && !big(g))) continue;
        for (int j = 0; j < k && g->things < THINGS; j++) {
            Thing *t = &g->thing[g->things++];
            t->x = 120 + a->px * hw / 100 + (a->down ? 0 : j * 15 - (k - 1) * 15 / 2);
            t->y = MIDDLE + a->py * hh / 100 + (a->down ? j * 12 - (k - 1) * 6 : 0);
            t->kind = a->kind;
            t->r = a->kind == GIANT ? 19 : a->kind == BLOCK ? 9 : a->kind == STUMP ? 10 : 12;
        }
    }
    g->ice_rx = g->map == POND ? hw * 42 / 100 : 0;
    g->ice_ry = g->map == POND ? hh * 44 / 100 : 0;
}

static void scores(const Hot *g, Match *m) {
    if (m->teams) { // everyone's own hearts left, and the team's added up as the score: the team with nobody left has 0
        for (int p = 0; p < MAXP; p++) m->own[p] = g->guy[p].lives > 0 ? g->guy[p].lives : 0;
        team_sum(m);
        return;
    }
    for (int p = 0; p < MAXP; p++) m->score[p] = g->guy[p].lives > 0 ? 20 + g->guy[p].lives : g->guy[p].out;
}

// Someone who started with it least often
static int pick(Hot *g, Match *m) {
    int least = 999, n = 0;
    for (int p = 0; p < MAXP; p++) {
        if (!alive(g, m, p) || holding(g, p)) continue;
        if (g->guy[p].had < least) { least = g->guy[p].had; n = 0; }
        n += g->guy[p].had == least;
    }
    if (!n) return -1;
    n = rnd(m, n);
    for (int p = 0; p < MAXP; p++) if (alive(g, m, p) && !holding(g, p) && g->guy[p].had == least && !n--) { g->guy[p].had++; return p; }
    return -1;
}
static void new_holder(Hot *g, Match *m, Present *b) {
    memset(b, 0, sizeof *b);
    int p = pick(g, m);
    if (p >= 0) { b->on = 1; b->holder = p; }
}

// Not inside a tree, and not over the fence
static void keep_in(const Hot *g, Guy *u) {
    for (int i = 0; i < g->things; i++) {
        const Thing *t = &g->thing[i];
        int ex = u->x - t->x * ONE, ey = u->y - t->y * ONE, r = t->r * ONE;
        if (abs(ex) >= r || abs(ey) >= r) continue;
        int d = isqrt((int64_t)ex * ex + (int64_t)ey * ey);
        if (d >= r) continue;
        if (!d) { ex = d = 1; }
        u->x = t->x * ONE + ex * r / d;
        u->y = t->y * ONE + ey * r / d;
    }
    u->x = clampi(u->x, (120 - g->hw + 8) * ONE, (120 + g->hw - 8) * ONE);
    u->y = clampi(u->y, (MIDDLE - g->hh + 8) * ONE, (MIDDLE + g->hh - 7) * ONE);
}

static void next_round(Hot *g, Match *m) {
    g->phase = DROP;
    g->t = g->extra = g->beat = 0;
    for (int p = 0; p < MAXP; p++) g->guy[p].safe = 0;
    int n = left(g, m), low = m->players >= 7 ? 270 : 330; // big groups: shorter rounds, so the first ones out don't watch for long
    new_yard(g, m, n);
    for (int p = 0; p < MAXP; p++) if (alive(g, m, p)) keep_in(g, &g->guy[p]);
    g->fuse = m->players >= 7 ? 330 + rnd(m, 150) - g->round * 25 : m->players >= 4 ? 420 + rnd(m, 180) - g->round * 30 : 600 + rnd(m, 300) - g->round * 45; // 4.5 to 15 seconds, shorter each round
    g->fuse -= m->players <= 4 ? (m->players - n) * 60 : 0; // somebody watches: hurry up
    if (g->fuse < low) g->fuse = low;
    if (!g->round && m->players > 4) g->fuse += 90; // time to find yourself, and nobody is out right away
    if (big(g)) g->fuse += 60; // a bigger yard: farther to run
    g->panic = g->fuse - 100 - rnd(m, 120);
    g->round++;
    int boxes = m->players <= 4 || n <= 3 ? 1 : n <= 6 ? 2 : 3;
    for (int i = 0; i < BOXES; i++) g->box[i].on = 0;
    for (int i = 0; i < boxes; i++) new_holder(g, m, &g->box[i]);
}

static void start(void *state, Match *m) {
    Hot *g = state;
    for (int i = 0; i < MAPS; i++) g->order[i] = i;
    for (int i = MAPS - 1; i > 0; i--) { int j = rnd(m, i + 1), k = g->order[i]; g->order[i] = g->order[j]; g->order[j] = k; }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) g->guy[p].lives = m->players <= 2 ? 3 : m->players <= 4 ? 2 : 1;
    next_round(g, m);
    int n = 0, turn = rnd(m, 256);
    for (int p = 0; p < MAXP; p++) { // in a ring, facing the middle
        if (!m->here[p]) continue;
        Guy *u = &g->guy[p];
        int a = (turn + n++ * 256 / m->players) & 255;
        u->x = 120 * ONE + icos(a) * g->hw * 80 / 100;
        u->y = MIDDLE * ONE + isin(a) * g->hh * 80 / 100;
        keep_in(g, u);
        u->dir = u->aim = (a + 128) & 255;
    }
    scores(g, m);
}

// People who stand in each other slide apart. Gently: you can still push through a crowd, and a dash goes right past
static void apart(Hot *g, const Match *m) {
    for (int p = 0; p < MAXP; p++) for (int q = p + 1; q < MAXP; q++) {
        Guy *a = &g->guy[p], *b = &g->guy[q];
        int dx = b->x - a->x, dy = b->y - a->y, far = APART * ONE;
        if (abs(dx) >= far || abs(dy) >= far || !alive(g, m, p) || !alive(g, m, q) || a->dash || b->dash) continue;
        int d = isqrt(dx * dx + dy * dy);
        if (d >= far) continue;
        if (!d) { dx = d = 1; }
        int push = clampi((far - d) / 2, 0, 200);
        dx = dx * push / d; dy = dy * push / d;
        a->x -= dx; a->y -= dy; b->x += dx; b->y += dy;
        keep_in(g, a); keep_in(g, b);
    }
}

static int letting_go(const Guy *u, int dir) { return u->aim % 64 == 32 && abs((int8_t)(dir - u->aim)) == 32; } // of one of the two buttons of a diagonal
static void walk(Hot *g, Match *m, int p) {
    Guy *u = &g->guy[p];
    int b = m->held[p], dx = !!(b & BTN_RIGHT) - !!(b & BTN_LEFT), dy = !!(b & BTN_DOWN) - !!(b & BTN_UP);
    if (u->wait) u->wait--;
    if (u->cheer) u->cheer--;
    if (u->snow) u->snow--;
    if (u->safe) u->safe--;
    if (u->down && u->down < 1000) u->down++;
    if (u->lives <= 0) { // at the fence
        if (u->down < LIE + WALK) return;
        u->moving = dx != 0;
        u->x = clampi(u->x + dx * 384, (128 - g->hw) * ONE, (112 + g->hw) * ONE);
        if (dx) u->dir = u->aim = dx > 0 ? 0 : 128;
        if ((m->pressed[p] & BTN_A) && !u->wait && !u->ball && g->phase == RUN) {
            u->ball = 1; u->ball_x = u->x; u->ball_y = (row(g) + 1) * ONE;
            u->wait = roll_wait(g, m);
            sfx(m, SFX_SNOW_ROLL, p);
        }
        return;
    }
    u->moving = 0;
    if ((u->down && u->down < LIE) || u->stun) { u->vx = u->vy = 0; if (u->stun && !(u->down && u->down < LIE)) u->stun--; return; }
    if (dx || dy) { u->dir = iatan(dy, dx); u->moving = 1; }
    if (!u->moving) u->turn = 0;
    else if (!letting_go(u, u->dir) || ++u->turn > 5) { u->aim = u->dir; u->turn = 0; }
    if ((m->pressed[p] & BTN_B) && !u->wait) { if (!u->moving) u->dir = u->aim; u->dash = DASH_T; u->wait = DASH_WAIT; u->snow = clampi(u->snow, 0, SNOW_SAFE); sfx(m, SFX_WHOOSH, p); }
    int speed = u->dash ? DASH_SPEED : !u->moving ? 0 : g->phase == RUN && holding(g, p) ? FAST : SPEED;
    if (u->snow > SNOW_SAFE && !u->dash) speed /= 2;
    if (u->dash) u->dash--;
    int want_x = icos(u->dir) * speed / 256, want_y = isin(u->dir) * speed / 256, x = u->x, y = u->y;
    if (on_ice(g, u->x / ONE, u->y / ONE) && speed != DASH_SPEED) { // on the ice you only slowly speed up, turn or stop
        int ex = want_x - u->vx, ey = want_y - u->vy;
        u->vx += abs(ex) < 16 ? ex : ex / 16; u->vy += abs(ey) < 16 ? ey : ey / 16;
    } else { u->vx = want_x; u->vy = want_y; }
    u->x += u->vx; u->y += u->vy;
    keep_in(g, u);
    u->vx = clampi(u->x - x, -DASH_SPEED, DASH_SPEED); u->vy = clampi(u->y - y, -DASH_SPEED, DASH_SPEED); // a tree or the fence stops the slide
}

// Everyone's snowball rolls down the yard until it hits a person, a tree or the fence
static void snowballs(Hot *g, Match *m) {
    for (int q = 0; q < MAXP; q++) {
        Guy *o = &g->guy[q];
        if (o->splat) o->splat--;
        if (!o->ball) continue;
        o->ball_y += ROLL;
        int x = o->ball_x / ONE, y = o->ball_y / ONE, stop = y > MIDDLE + g->hh - 3;
        if (y < MIDDLE - g->hh + 4) continue; // still over the fence
        for (int i = 0; i < g->things; i++) { const Thing *t = &g->thing[i]; stop |= abs(x - t->x) < t->r && y > t->y - (t->kind == BLOCK ? 14 : 28) && y < t->y; } // behind a tree you're safe
        for (int p = 0; p < MAXP && g->phase == RUN; p++) {
            Guy *u = &g->guy[p];
            if (!alive(g, m, p) || abs(u->x / ONE - x) >= 12 || abs(u->y / ONE - y) >= 9 || friends(m, p, q)) continue; // in teams it rolls through friends
            stop = 1;
            if (u->dash || u->snow) continue;
            u->snow = SNOWED + SNOW_SAFE;
            o->cheer = 40;
            sfx(m, SFX_SNOWED, p); sfx(m, SFX_POINT, q);
        }
        if (stop) { o->ball = 0; o->splat = 15; }
    }
}

static void present(Hot *g, Match *m, Present *b) {
    Guy *h = &g->guy[b->holder];
    if (b->wait) b->wait--;
    if (b->flying) {
        b->flying++;
        if (b->flying <= THROW_T) {
            b->x += b->dx; b->y += b->dy;
            int px = b->x / ONE, py = b->y / ONE, hit = abs(px - 120) > g->hw - 4 || abs(py - MIDDLE) > g->hh - 2;
            for (int i = 0; i < g->things; i++) { const Thing *t = &g->thing[i]; int r = t->kind == BLOCK ? 9 : t->r - 3; hit |= abs(px - t->x) < r && abs(py - t->y) < r; }
            if (hit) b->flying = THROW_T;
        } else { // the ribbon pulls it back
            int n = THROW_T * 2 + 1 - b->flying;
            if (n <= 0) { b->flying = 0; b->wait = THROW_WAIT; }
            else { b->x += (h->x - b->x) / n; b->y += (h->y - b->y) / n; }
        }
    } else if ((m->pressed[b->holder] & BTN_A) && !h->stun && !b->wait) {
        b->flying = 1;
        b->x = h->x; b->y = h->y;
        b->dx = icos(h->aim) * THROW_SPEED / 256; b->dy = isin(h->aim) * THROW_SPEED / 256;
        sfx(m, SFX_CAST, b->holder);
    }
    if (!b->flying) { b->x = h->x; b->y = h->y; if (h->stun) return; }
    int best = TOUCH * TOUCH * 16, to = -1; // the nearest person it touches, in quarter pixels
    for (int i = 0; i < MAXP; i++) {
        int p = (i + m->tick) % MAXP; // nobody always goes first
        if (!alive(g, m, p) || holding(g, p) || g->guy[p].safe) continue;
        int dx = (g->guy[p].x - b->x) / 64, dy = (g->guy[p].y - b->y) / 64;
        if (dx * dx + dy * dy < best) { best = dx * dx + dy * dy; to = p; }
    }
    if (to < 0) return;
    int till = g->fuse - g->t; // frames before it pops
    if (till >= 0 && (!g->close_p || till < g->close_t)) { g->close_t = till; g->close_p = b->holder + 1; }
    sfx(m, SFX_CATCH, b->holder);
    sfx(m, SFX_HURT, to);
    h->safe = g->box[1].on ? SAFE * 3 / 2 : SAFE; // without this, people in a crowd pass 3 presents around like mad
    b->holder = to;
    b->flying = b->wait = 0;
    g->guy[to].stun = STUN; g->guy[to].dash = g->guy[to].turn = g->guy[to].vx = g->guy[to].vy = 0;
    b->x = g->guy[to].x; b->y = g->guy[to].y;
    if (g->fuse - g->t < 45 && g->extra < 3) { g->fuse = g->t + 60; g->extra++; } // a pass at the last moment is seen before the pop
}
static void win(Hot *g, Match *m) {
    g->phase = WIN; g->t = 0;
    memset(g->box, 0, sizeof g->box);
    if (m->players > 2) sfx(m, SFX_CHEER, EVERYONE);
    for (int p = 0; p < MAXP; p++) if (m->here[p] && (won(g, m, p) || m->players <= 2 || m->teams)) sfx(m, won(g, m, p) ? SFX_WIN : SFX_LOSE, p);
}

static int heat(const Hot *g) { return g->phase != RUN ? 0 : g->t >= g->panic ? 3 : g->t * 3 / g->panic; }

static void step(void *state, Match *m) {
    Hot *g = state;
    static const uint8_t beats[4] = { 50, 32, 20, 10 };
    g->t++;
    for (int p = 0; p < MAXP; p++) {
        if (m->here[p]) walk(g, m, p);
        else if (g->guy[p].lives > 0) { g->guy[p].lives = 0; g->guy[p].out = g->round; } // left: out, like a pop this round
    }
    apart(g, m);
    snowballs(g, m);
    int n = left(g, m);
    if (g->phase == WIN) { if (g->t >= WIN_T) m->over = 1; }
    else if (decided(g, m) && g->phase != POP) win(g, m);
    else if (g->phase == POP) {
        if (g->t >= POP_T) { if (!decided(g, m)) next_round(g, m); else win(g, m); }
    } else {
        int boxes = 0; // people left: always fewer presents than people, so somebody stays in
        for (int i = 0; i < BOXES; i++) boxes += g->box[i].on;
        for (int i = 0; i < BOXES; i++) if (boxes >= n && g->box[i].on && !alive(g, m, g->box[i].holder)) { g->box[i].on = 0; boxes--; }
        for (int i = BOXES - 1; i > 0; i--) if (boxes >= n && g->box[i].on) { g->box[i].on = 0; boxes--; }
        for (int i = 0; i < BOXES; i++) if (g->box[i].on && !alive(g, m, g->box[i].holder)) { // they left
            new_holder(g, m, &g->box[i]);
            if (g->phase == RUN && g->fuse - g->t < 240) g->fuse = g->t + 240; // time to pass it on
        }
        if (g->phase == DROP) {
            if (g->t == DROP_T - 40) for (int i = 0; i < BOXES; i++) if (g->box[i].on) sfx(m, SFX_GLINT, g->box[i].holder);
            if (g->t >= DROP_T) { g->phase = RUN; g->t = 0; sfx(m, SFX_GO, EVERYONE); }
        } else {
            for (int i = 0; i < BOXES; i++) { Present *b = &g->box[(i + m->tick) % BOXES]; if (b->on) present(g, m, b); }
            if (++g->beat >= beats[heat(g)]) { g->beat = 0; sfx(m, heat(g) >= 2 ? SFX_TICK_FAST : SFX_TICK, EVERYONE); }
            if (g->t >= g->fuse) {
                g->phase = POP; g->t = 0;
                sfx(m, SFX_SMASH, EVERYONE);
                for (int i = 0; i < BOXES; i++) {
                    if (!g->box[i].on) continue;
                    int p = g->box[i].holder;
                    Guy *u = &g->guy[p];
                    g->box[i].x = u->x; g->box[i].y = u->y; g->box[i].flying = 0;
                    u->down = 1; u->stun = u->dash = u->turn = 0;
                    sfx(m, SFX_WIPEOUT, p);
                    if (--u->lives <= 0) { u->out = g->round; u->wait = 0; }
                }
            }
        }
    }
    scores(g, m);
}

// ---- the picture. Everything is in yard pixels; ox, oy move it to the screen (the camera, and the shake of a pop)
static const char *const heart[] = { ".kk.kk.", "kRRkRRk", "kRwRRRk", "kRRRRrk", ".kRRrk.", "..krk..", "...k..." };
static const char *const no_heart[] = { ".kk.kk.", "keekeek", "keeeeek", "keeeeek", ".keeek.", "..kek..", "...k..." };

static const char *const here[] = { "....kk....", "...kYYk...", "..kYYYYk..", ".kYYYYYYk.", "kkkYYYYkkk", "..kYYYYk..", "..kyyyyk..", "..kkkkkk.." }; // you, from below
static const char *const snow_hat[] = { "....kkkkk....", "..kkwwwwwkk..", ".kwwwwwwwwsk.", "kwwwwwwwwwssk", "kwwskwwskwssk", ".kkk.kkk.kkk." };

static void fence(int x, int y, int w, int tick, int lights) {
    static const uint16_t bulbs[4] = { RGB(248, 64, 64), RGB(248, 216, 56), RGB(72, 208, 88), RGB(80, 160, 248) };
    int from = clampi((-x - 20) / 14, 0, 999), to = (GW + 20 - x) / 14; // only the posts on the screen
    rect(x, y - 7, w, 4, RGB(64, 36, 32)); rect(x, y - 6, w, 2, RGB(176, 112, 64));
    for (int i = from; i * 14 <= w && i <= to; i++) {
        int px = x + i * 14 + (w % 14) / 2;
        rect(px - 3, y - 11, 6, 12, RGB(64, 36, 32)); rect(px - 2, y - 10, 4, 10, RGB(200, 136, 80)); rect(px + 1, y - 10, 1, 10, RGB(144, 88, 48));
        rect(px - 3, y - 12, 6, 3, RGB(248, 252, 248));
        if (!lights || px + 8 > x + w) continue;
        int on = (tick / 24 + i) % 2;
        rect(px + 5, y - 4, 4, 4, RGB(32, 40, 72)); rect(px + 6, y - 3, 2, 2, on ? bulbs[i % 4] : RGB(120, 120, 136));
    }
}

static void draw_present(const Hot *g, const Match *m, int i, int x, int y) {
    int h = heat(g), red = h == 3 ? m->tick / 4 % 2 : h && m->tick / (h == 2 ? 8 : 14) % 2;
    if (h == 3) { x += m->tick / 2 % 2 * 2 - 1; }
    if (h) { // the glow
        int c = h == 1 ? RGB(248, 176, 48) : h == 2 ? RGB(248, 112, 32) : RGB(248, 32, 32);
        for (int d = 1; d <= (h == 3 && !red ? 2 : 1); d++) {
            sprite_flat(&art_present, i, x - d, y, 0, c); sprite_flat(&art_present, i, x + d, y, 0, c);
            sprite_flat(&art_present, i, x, y - d, 0, c); sprite_flat(&art_present, i, x, y + d, 0, c);
        }
    }
    if (red && h == 3) { sprite_flat(&art_present, i, x, y, 0, RGB(248, 120, 72)); rect(x - 1, y - 4, 2, 10, RGB(255, 248, 176)); rect(x - 5, y + 1, 10, 2, RGB(255, 248, 176)); }
    else sprite(&art_present, i, x, y, 0);
    int s = m->tick / 3 % 3; // the spark on top
    if (g->phase == RUN) { rect(x - 1, y - 10 - s % 2, 3, 3, RGB(248, 128, 32)); rect(x, y - 10 - s, 1, 2, RGB(255, 248, 160)); }
}

static int hop(const Guy *u) { return u->lives > 0 ? 0 : clampi(u->down - LIE, 0, WALK); } // out: lie there, then hop to the fence
static int feet(const Hot *g, const Guy *u) { return (u->y / ONE * (WALK - hop(u)) + row(g) * hop(u)) / WALK; } // where they touch the ground: who is in front
static int lift(const Present *b, const Guy *u) { return 20 + (b->flying ? 0 : u->stun / 2); } // how high over the feet a present is held

static void draw_bar(const Guy *u, int ox, int oy) { // the dash comes back
    int x = u->x / ONE + ox, y = u->y / ONE + oy + 8;
    rect(x - 8, y, 16, 4, RGB(32, 40, 72)); rect(x - 7, y + 1, 14 * (DASH_WAIT - u->wait) / DASH_WAIT, 2, RGB(80, 208, 248));
}

// What lies on the snow is under everyone, so it comes before all people: first the targets, then the rings
static void draw_target(const Hot *g, const Match *m, int p, int ox, int oy) {
    const Guy *u = &g->guy[p];
    int x = u->x / ONE + ox, y = feet(g, u) + oy;
    if (g->phase == RUN && u->lives > 0 && holding(g, p)) { // no color of a person looks like this
        int r = m->tick / 8 % 2;
        disc(x, y + 1, 15 + r, 9, RGB(176, 16, 32)); disc(x, y + 1, 14 + r, 8, RGB(255, 240, 104)); disc(x, y + 1, 11, 6, RGB(176, 16, 32));
    }
}
static void draw_ring(const Hot *g, const Match *m, int p, int ox, int oy) { // like mini()
    const Guy *u = &g->guy[p];
    int x = u->x / ONE + ox, y = feet(g, u) + oy;
    if (hop(u) % WALK) return;
    if (u->dash) for (int i = 1; i < 4; i++) sprite(&art_puff, i - 1, x - icos(u->dir) * i * 7 / 256, y - isin(u->dir) * i * 7 / 256, 0);
    ellipse(x, y + 1, 9, 4, shade_of(m, p)); ellipse(x, y, 9, 4, color_of(m, p)); ellipse(x, y, 8, 3, color_of(m, p));
}

static int guy_frame(const Hot *g, const Match *m, int p, int *flip, int *dy) {
    const Guy *u = &g->guy[p];
    int d = (u->aim + 16) / 32 & 7, f = d == 2 ? MINI_DOWN : d == 6 ? MINI_UP : MINI_SIDE;
    *flip = d >= 3 && d <= 5; *dy = 0;
    if (hop(u) == WALK && !u->moving) f = MINI_DOWN;
    if (u->down && u->down < LIE) f = MINI_LYING;
    else if (u->stun) { f = MINI_HIT; *dy = u->stun > STUN / 2 ? -2 : 0; }
    else if (u->cheer || (g->phase == WIN && (m->teams ? won(g, m, p) : u->lives > 0))) { f = MINI_CHEER; *dy = -(m->tick / 6 % 2 * 3); }
    else if (u->moving) f += walk_frame(m->tick);
    return f;
}
static void draw_guy(const Hot *g, const Match *m, int p, int ox, int oy) {
    const Guy *u = &g->guy[p];
    int flip, dy, f = guy_frame(g, m, p, &flip, &dy), x = u->x / ONE + ox, y = feet(g, u) + oy - 5 - isin(hop(u) * 128 / WALK) * 14 / 256 + dy;
    if (hop(u) % WALK) mini(m, p, f, x, y, flip, -1); // in the air the ring comes along
    else if (u->safe && u->lives > 0 && g->phase == RUN && m->tick / 4 % 2) sprite_flat(&art_mini[m->who[p]], f, x, y, flip, RGB(120, 216, 248)); // blinks: can't get one now
    else sprite(&art_mini[m->who[p]], f, x, y, flip);
    if (u->down && u->down < LIE) for (int i = 0; i < 3; i++) { // dizzy
        int a = m->tick * 5 + i * 85;
        rect(x + icos(a & 255) * 9 / 256 - 1, y - 9 + isin(a & 255) * 3 / 256, 3, 3, RGB(152, 96, 0)); rect(x + icos(a & 255) * 9 / 256, y - 9 + isin(a & 255) * 3 / 256, 1, 1, RGB(255, 240, 80));
    }
    if (u->lives > 0 && u->snow > SNOW_SAFE) art(snow_hat, 6, x, y - 7, 0);
}

static void draw_ball(const Match *m, const Guy *u, int y0, int ox, int oy) { // y0: the fence on the screen
    int x = u->ball_x / ONE + ox, y = u->ball_y / ONE + oy, over = clampi(y0 + 10 - y, 0, clampi(y - 28, 0, 12)); // a hop over the fence, but not into the top line
    if (u->splat) sprite(&art_splat, clampi(2 - u->splat / 5, 0, 2), x, y - 5, 0);
    if (!u->ball) return;
    y -= 5 + over;
    disc(x, y, 7, 7, RGB(48, 56, 104)); disc(x, y, 6, 6, RGB(184, 208, 240)); disc(x - 1, y - 1, 5, 5, RGB(255, 255, 255));
    rect(x - 2, y - 4 + m->tick / 3 % 4 * 2, 3, 2, RGB(152, 184, 224)); // it rolls
}

static void draw_thing(const Thing *t, int ox, int oy) {
    static const uint8_t frames[GIANT] = { 0, 1, 2, 4, 5, 7 };
    int x = t->x + ox, y = t->y + oy;
    if (t->kind == GIANT) { // the Big Tree, with a star and lights
        sprite_big(&art_obstacles, 1, x, y - 22, 0, 2);
        static const int8_t at[6][2] = { { -9, -30 }, { 8, -24 }, { -14, -12 }, { 12, -6 }, { -4, -18 }, { 3, -38 } };
        static const uint16_t bulbs[3] = { RGB(248, 64, 64), RGB(248, 216, 56), RGB(80, 160, 248) };
        for (int i = 0; i < 6; i++) { rect(x + at[i][0] - 1, y + at[i][1] - 1, 3, 3, RGB(32, 40, 72)); rect(x + at[i][0], y + at[i][1], 1, 1, bulbs[i % 3]); }
    } else if (t->kind == BLOCK) sprite(&art_wall, 0, x, y - 5, 0);
    else sprite(&art_obstacles, frames[t->kind], x, y - 10, 0);
}

static void pointer(int x, int y, int angle, int color) { // a small arrow, like Snow Fort's
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 8; i++) { int r = (7 - i) / 2 + !pass; disc(x + icos(angle) * i / 256, y + isin(angle) * i / 256, r, r, pass ? color : RGB(32, 24, 40)); }
}
// People off the picture: a face at its edge that points at them. Who has a present first (it blinks), then the nearest; at most 5, never on top of each other
static void draw_badges(const Hot *g, const Match *m, int ox, int oy) {
    int bx[5], by[5], n = 0, tried = 0;
    for (int pass = 0; pass < 2; pass++) while (n < 5) {
        int best = -1, near = 1 << 30, clear = 1;
        for (int p = 0; p < MAXP; p++) {
            int px = ox + g->guy[p].x / ONE, py = oy + g->guy[p].y / ONE - 5, d = (px - 120) * (px - 120) + (py - 97) * (py - 97);
            if (tried >> p & 1 || !alive(g, m, p) || (!pass && !holding(g, p)) || (px > -4 && px < GW + 4 && py > 10 && py < GH + 4) || d > near) continue;
            best = p; near = d;
        }
        if (best < 0) break;
        tried |= 1 << best;
        int px = ox + g->guy[best].x / ONE, py = oy + g->guy[best].y / ONE - 5, x = clampi(px, 13, GW - 14), y = clampi(py, 29, GH - 13), a = iatan(py - y, px - x), has = holding(g, best);
        for (int i = 0; i < n; i++) if (abs(bx[i] - x) < 19 && abs(by[i] - y) < 19) clear = 0;
        if (!clear) continue;
        bx[n] = x; by[n++] = y;
        pointer(x + icos(a) * 6 / 256, y + isin(a) * 6 / 256, a, color_of(m, best));
        if (has && g->phase == RUN) disc(x, y, 11, 11, m->tick / 6 % 2 ? RGB(248, 64, 32) : RGB(255, 224, 72)); // it ticks
        disc(x, y, 9, 9, RGB(32, 24, 40)); disc(x, y, 8, 8, color_of(m, best));
        Sheet head = art_mini[m->who[best]]; // the top of the person looking at you
        head.h = 11;
        sprite(&head, 0, x, y, 0);
        if (has && g->phase != POP) sprite(&art_present, has - 1, x + 8, y - 7, 0);
    }
}

// Where the picture is: you (out: your place at the fence), or whoever has the first present. Small yards don't move
static void camera(const Hot *g, const Match *m, int me, int *ox, int *oy) {
    *ox = *oy = 0;
    if (!big(g)) return;
    int x = 120, y = MIDDLE, top = 58 - (MIDDLE - g->hh); // top: the fence row just under the top line
    const Guy *u = me >= 0 && m->here[me] ? &g->guy[me] : 0;
    if (!u) for (int i = 0; i < BOXES && !u; i++) if (g->box[i].on) u = &g->guy[g->box[i].holder];
    if (u) { x = u->x / ONE; y = u->lives > 0 ? u->y / ONE : -999; }
    *ox = clampi(120 - x, GW - (120 + g->hw) - 14, 14 - (120 - g->hw));
    *oy = clampi(100 - y, GH - (MIDDLE + g->hh) - 16, top);
}

static void draw(const void *state, const Match *m, int me) {
    const Hot *g = state;
    char t[40];
    int sh = g->phase == POP && g->t < 20 ? (g->t / 2 % 2 * 2 - 1) * (g->t < 10 ? 3 : 1) : 0, ox, oy;
    camera(g, m, me, &ox, &oy);
    oy += sh;
    int x0 = 120 - g->hw + ox, y0 = MIDDLE - g->hh + oy, w = g->hw * 2, h = g->hh * 2; // the yard on the screen
    // the snow: blue outside, bright in the yard
    fill(RGB(152, 184, 224));
    for (int i = 0; i < 60; i++) rect((i * 83 + ox * 2 / 3 + 480) % 240, 18 + (i * 47 + oy * 2 / 3 + 324) % 162, 2 + i % 3, 1, RGB(184, 208, 240));
    rect(x0, y0, w, h + 2, RGB(232, 244, 248));
    rect(x0, y0, w, 4, RGB(184, 208, 240));
    for (int i = 0, k = w * h / 300; i < k; i++) {
        int x = x0 + 6 + (i * i * 7 + i * 31) % (w - 14), y = y0 + 8 + i * (h - 12) / k; // no rows or columns, however wide the yard is
        if (y < -2 || y > GH + 2) continue;
        rect(x, y, 3 + i % 3, 1, RGB(200, 220, 240)); if (i % 4 == 0) rect(x + 1, y - 1, 2, 1, RGB(255, 255, 255));
    }
    if (!big(g)) { if (g->hw < 108) for (int i = 0; i < 4; i++) sprite(&art_obstacles, i % 2, i < 2 ? (x0 - 8) / 2 : 240 - (x0 - 8) / 2, (i % 2 ? 130 : 70), i > 1); }
    else for (int y = 10; y < h + 20; y += 36) for (int s = 0; s < 2; s++) sprite(&art_obstacles, (y / 36 + s) % 2, s ? x0 + w + 22 : x0 - 22, y0 + y, s); // trees around a big yard
    if (g->ice_rx) { // the pond
        int cx = 120 + ox, cy = MIDDLE + oy;
        disc(cx, cy + 2, g->ice_rx + 2, g->ice_ry + 2, RGB(152, 184, 224)); disc(cx, cy, g->ice_rx, g->ice_ry, RGB(168, 216, 248));
        ellipse(cx, cy, g->ice_rx, g->ice_ry, RGB(96, 152, 216)); disc(cx - g->ice_rx / 5, cy - g->ice_ry / 4, g->ice_rx * 3 / 5, g->ice_ry / 2, RGB(196, 232, 252));
        for (int i = 0; i < 5; i++) { int sx = cx - g->ice_rx / 2 + i * g->ice_rx / 4, sy = cy - g->ice_ry / 3 + (i * 7 % 5) * g->ice_ry / 6; line(sx, sy, sx + 6, sy - 3, RGB(255, 255, 255)); }
    }
    // on the snow, under everything that stands there
    for (int i = 0; i < g->things; i++) { const Thing *k = &g->thing[i]; if (k->kind != BLOCK) disc(k->x + ox, k->y + oy + 2, k->kind == GIANT ? 22 : 12, k->kind == GIANT ? 6 : 4, RGB(184, 208, 240)); }
    if (g->phase == DROP) for (int i = 0; i < BOXES; i++) if (g->box[i].on) { // who gets it next
        const Guy *u = &g->guy[g->box[i].holder];
        int r = 12 + clampi(DROP_T - g->t, 0, 40) / 3;
        ellipse(u->x / ONE + ox, u->y / ONE + oy + 1, r, r / 2, RGB(216, 32, 40)); ellipse(u->x / ONE + ox, u->y / ONE + oy + 1, r - 1, r / 2 - 1, RGB(216, 32, 40));
    }
    int fenced = me >= 0 && m->here[me] && g->guy[me].lives <= 0 && g->guy[me].down >= LIE + WALK; // you, out and at the fence
    if (fenced && g->phase == RUN) // where your snowball will roll, pale until the next one is ready
        for (int y = y0 + 8 + m->tick / 4 % 10; y < y0 + h - 4; y += 10) { int x = g->guy[me].x / ONE + ox; rect(x - 1, y, 3, 4, g->guy[me].wait ? RGB(176, 200, 232) : color_of(m, me)); }
    for (int p = 0; p < MAXP; p++) { // a snowball's trail and shadow
        int x = g->guy[p].ball_x / ONE + ox, y = g->guy[p].ball_y / ONE + oy;
        if (g->guy[p].ball && y >= y0 + 10) { rect(x - 4, y - 22, 2, 14, RGB(184, 208, 240)); rect(x + 3, y - 18, 2, 10, RGB(184, 208, 240)); disc(x, y + 1, 7, 3, RGB(152, 184, 224)); }
    }
    for (int k = 0; k < 2; k++) for (int y = row(g) - 2; y <= MIDDLE + g->hh + 6; y++) for (int p = 0; p < MAXP; p++)
        if (m->here[p] && feet(g, &g->guy[p]) == y) { if (k) draw_ring(g, m, p, ox, oy); else draw_target(g, m, p, ox, oy); }
    if (fenced) draw_ring(g, m, me, ox, oy);
    for (int i = 0; i < BOXES; i++) if (g->box[i].on && g->phase == RUN && g->box[i].flying) disc(g->box[i].x / ONE + ox, g->box[i].y / ONE + oy + 4, 5, 2, RGB(152, 184, 224));
    if (me >= 0 && alive(g, m, me) && g->guy[me].wait) draw_bar(&g->guy[me], ox, oy);
    for (int i = 0; i * 14 < h; i++) for (int s = 0; s < 2; s++) { // the sides
        int x = s ? x0 + w : x0 - 4, y = y0 + i * 14;
        if (y < -16 || y > GH) continue;
        rect(x, y, 4, clampi(h + 8 - i * 14, 0, 13), RGB(64, 36, 32)); rect(x + 1, y + 2, 2, clampi(h + 5 - i * 14, 0, 10), RGB(200, 136, 80)); rect(x, y - 1, 4, 3, RGB(248, 252, 248));
    }
    for (int i = 0; i <= MAXP; i++) { // the people behind the fence, you in front
        int p = i < MAXP ? i : me;
        if (p >= 0 && (p == me) == (i == MAXP) && m->here[p] && feet(g, &g->guy[p]) < MIDDLE - g->hh - 2) draw_guy(g, m, p, ox, oy);
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->guy[p].lives <= 0 && g->guy[p].cheer) art(heart, 7, g->guy[p].x / ONE + ox + 11, row(g) + oy - 2 - (40 - g->guy[p].cheer) / 6, 0); // a hit
    fence(x0 - 4, y0 + 2, w + 8, m->tick, 1);
    if (fenced) art(here, 8, g->guy[me].x / ONE + ox, row(g) + oy + 11 + m->tick / 16 % 2, 0); // over your head is the top line
    // people, trees and snowballs, the far ones first
    for (int y = MIDDLE - g->hh - 2; y <= MIDDLE + g->hh + 6; y++) {
        for (int i = 0; i < g->things; i++) if (g->thing[i].y == y) draw_thing(&g->thing[i], ox, oy);
        for (int p = 0; p < MAXP; p++) {
            const Guy *u = &g->guy[p];
            if (m->here[p] && feet(g, u) == y) draw_guy(g, m, p, ox, oy);
            if ((u->ball || u->splat) && clampi(u->ball_y / ONE, MIDDLE - g->hh - 2, 9999) == y) draw_ball(m, u, y0, ox, oy);
        }
        for (int i = 0; i < BOXES && g->phase == RUN; i++) { // a present is as far away as whoever holds it, or as the snow below it
            const Present *b = &g->box[i];
            const Guy *u = &g->guy[b->holder];
            int x = u->x / ONE, uy = u->y / ONE, bx = b->x / ONE, by = clampi(b->y / ONE, MIDDLE - g->hh, MIDDLE + g->hh + 4);
            if (!b->on) continue;
            if (b->flying) {
                int n = abs(bx - x) > abs(by - uy) ? abs(bx - x) : abs(by - uy);
                for (int k = 0; k < n; k++) { // the ribbon, the part at this y: people can stand in front of it
                    int ly = uy + (by - uy) * k / n, lx = x + (bx - x) * k / n;
                    if (ly == y) { if (n > abs(by - uy)) rect(lx + ox, ly + oy - 7, 1, 1, RGB(176, 16, 32)); rect(lx + ox, ly + oy - 6, 1, 1, RGB(248, 88, 88)); }
                }
                if (by == y) draw_present(g, m, i, bx + ox, by + oy - 6);
            } else if (uy == y) {
                draw_present(g, m, i, x + ox, y + oy - lift(b, u));
                if (u->stun) sprite(&art_pp_burst, u->stun < STUN / 2, x + ox, y + oy - 8, 0);
            }
        }
    }
    for (int i = 0; i < g->things; i++) { // nobody gets lost behind the Big Tree: their shape, in their color, and their present
        const Thing *k = &g->thing[i];
        if (k->kind != GIANT) continue;
        for (int p = 0; p < MAXP; p++) {
            const Guy *u = &g->guy[p];
            int dx = u->x / ONE - k->x, dy = u->y / ONE - k->y, flip, up, f = guy_frame(g, m, p, &flip, &up), has = holding(g, p);
            if (!alive(g, m, p) || abs(dx) > 24 || dy >= 0 || dy < -54) continue;
            sprite_flat(&art_mini[m->who[p]], f, u->x / ONE + ox, u->y / ONE + oy - 5 + up, flip, color_of(m, p));
            if (has && g->phase == RUN && !g->box[has - 1].flying) draw_present(g, m, has - 1, u->x / ONE + ox, u->y / ONE + oy - lift(&g->box[has - 1], u));
        }
    }
    fence(x0 - 4, y0 + h + 8, w + 8, m->tick, 0);
    if (me >= 0 && alive(g, m, me) && g->guy[me].wait && g->guy[me].y / ONE >= MIDDLE + g->hh - 12) draw_bar(&g->guy[me], ox, oy); // the fence would hide it
    for (int i = 0; i < BOXES; i++) {
        const Present *b = &g->box[i];
        if (!b->on) continue;
        const Guy *u = &g->guy[b->holder];
        int x = u->x / ONE + ox, y = u->y / ONE + oy;
        if (g->phase == DROP) {
            int k = DROP_T - g->t;
            draw_present(g, m, i, x, y - 20 - k * k / 20);
        } else if (g->phase == POP) { // the bang: a ring, snow and confetti
            static const uint16_t paper[5] = { RGB(232, 40, 48), RGB(248, 208, 48), RGB(56, 184, 80), RGB(64, 136, 240), RGB(255, 255, 255) };
            x = b->x / ONE + ox; y = b->y / ONE + oy - 6;
            if (g->t < 6) { disc(x, y, 10 + g->t * 4, 10 + g->t * 4, RGB(248, 144, 40)); disc(x, y, 6 + g->t * 3, 6 + g->t * 3, RGB(255, 248, 176)); }
            else if (g->t < 16) for (int r = 0; r < 3; r++) ellipse(x, y, 16 + g->t * 2 + r, 16 + g->t * 2 + r, r == 1 ? RGB(255, 248, 176) : RGB(248, 144, 40));
            if (g->t < 55) for (int k = 0; k < 28; k++) {
                int a = k * 73 & 255, far = (12 + k * 7 % 30) * clampi(g->t * 2, 0, 40) / 40;
                int cx = x + icos(a) * far / 256, cy = y + isin(a) * far / 256 - isin(clampi(g->t * 3, 0, 128)) * 12 / 256 + g->t * g->t / 250;
                rect(cx - 1, cy - 1, 4, 4, RGB(48, 48, 80)); rect(cx, cy, 2, 2, paper[k % 5]);
            }
        }
    }
    if (big(g)) draw_badges(g, m, ox, oy);
    if (me >= 0 && m->here[me] && !fenced) { // your arrow, over everyone. It sits on top of your present
        const Guy *u = &g->guy[me];
        int has = holding(g, me), y = feet(g, u) + oy - 19 - isin(hop(u) * 128 / WALK) * 14 / 256, k = DROP_T - g->t;
        if (has && g->phase == RUN && !g->box[has - 1].flying) y -= lift(&g->box[has - 1], u) - 2;
        if (has && g->phase == DROP && k * k / 20 < 16) y -= 18 + k * k / 20; // it lands on your head
        if (u->lives > 0 || y >= 20) sprite(&art_arrow, m->tick / 16 & 1, u->x / ONE + ox, clampi(y, 20, 180), 0); // out, at the top line: not on your own face
    }
    int tx[BOXES], ty[BOXES], n = 0;
    if (g->phase == POP && g->t > 5) for (int i = 0; i < BOXES; i++) if (g->box[i].on) { // the words, never on top of each other
        tx[n] = clampi(g->box[i].x / ONE + ox, 24, 216); ty[n] = clampi(g->box[i].y / ONE + oy - 29 - clampi(g->t / 4, 0, 5), 25, 170);
        for (int k = 0; k < n * n; k++) if (abs(tx[k % n] - tx[n]) < 34 && abs(ty[k % n] - ty[n]) < 16) ty[n] = ty[k % n] + 16;
        text(tx[n], ty[n], g->guy[g->box[i].holder].lives > 0 ? "Pop!" : "Out!", RED);
        n++;
    }
    // the top line
    rect(0, 0, 240, 15, RGB(32, 40, 80)); rect(0, 15, 240, 1, RGB(16, 20, 48));
    int has = me >= 0 && holding(g, me), ink = WHITE;
    const char *s = "Watch out!";
    if (g->phase == WIN) {
        s = "Finished!";
        if (m->teams) { for (int b = 0; b < 2; b++) if (team_left(g, m, b)) s = me >= 0 && m->team[me] == b ? "Your team wins!" : b ? "The blue team wins!" : "The red team wins!"; }
        else for (int p = 0; p < MAXP; p++) if (alive(g, m, p)) { snprintf(t, sizeof t, p == me ? "You win!" : "%s wins!", names[m->who[p]]); s = t; }
        ink = YELLOW;
    } else if (g->phase == POP) { s = "POP!"; ink = YELLOW; }
    else if (has) { s = g->phase == DROP ? "It's coming to you!" : "Pass it on!  A: Throw"; ink = m->tick / 10 % 2 ? YELLOW : WHITE; }
    else if (g->phase == DROP) { snprintf(t, sizeof t, "%s", yard_names[g->map]); s = t; ink = YELLOW; } // the new yard
    else if (me < 0) s = "Who will hold it last?";
    else if (g->guy[me].lives <= 0) s = "A: Roll a snowball!";
    else if (g->phase == RUN && g->guy[me].snow > SNOW_SAFE) s = "Brrr!   B: Shake it off";
    else if (g->phase == RUN && g->guy[me].safe) s = "Phew! Safe for a moment";
    else if (g->phase == RUN && on_ice(g, g->guy[me].x / ONE, g->guy[me].y / ONE)) s = "Slippery ice!   B: Dash";
    else if (g->phase == RUN) s = "Run away!   B: Dash";
    text(120, 8, s, ink);
    if (m->players > 4 && m->teams) { // how many of each team are in: a red and a blue box
        for (int b = 1, right = GW - 3; b >= 0; b--) {
            snprintf(t, sizeof t, "%d", team_left(g, m, b));
            int w = text_width(t) + 8;
            right -= w;
            rect(right, 1, w, 13, b ? RGB(56, 112, 232) : RGB(224, 56, 56)); // color_of()'s team colors
            text(right + w / 2, 8, t, WHITE);
            right -= 3;
        }
    } else if (m->players > 4) { snprintf(t, sizeof t, "%d in", left(g, m)); text_at(206, 8, t, WHITE); }
    else { // hearts at the bottom
        int lives = m->players <= 2 ? 3 : 2, all = count_here(m);
        n = 0;
        for (int p = 0; p < MAXP; p++) {
            if (!m->here[p]) continue;
            int x = 120 + (n++ * 2 - all + 1) * 29 - 27;
            rect(x, 168, 54, 12, RGB(32, 40, 80)); rect(x, 168, 3, 12, color_of(m, p)); // in teams the team's color
            sprite(&art_mini[m->who[p]], MINI_DOWN, x + 13, 176, 0);
            for (int i = 0; i < lives; i++) art(i < g->guy[p].lives ? heart : no_heart, 7, x + 27 + i * 9, 174, 0);
        }
    }
}

static void icon(int x, int y, int tick) { // a big ticking present that glows, and somebody running from it
    int ink = RGB(40, 16, 32), hot = tick / 10 % 2, cx = x + 17 + (tick % 40 < 20 ? tick / 2 % 2 : 0), gold = RGB(255, 224, 72);
    rect(x, y, 48, 32, RGB(96, 160, 224)); rect(x, y + 23, 48, 9, RGB(240, 248, 255));
    disc(cx, y + 18, 14 + hot, 12 + hot, hot ? RGB(248, 144, 40) : RGB(248, 192, 72));
    rect(cx - 10, y + 13, 20, 17, ink); rect(cx - 9, y + 17, 18, 12, hot ? RGB(248, 72, 48) : RGB(216, 32, 48)); rect(cx - 12, y + 11, 24, 7, ink); rect(cx - 11, y + 12, 22, 5, hot ? RGB(255, 112, 80) : RGB(240, 56, 64));
    rect(cx - 2, y + 12, 4, 17, gold);
    disc(cx - 5, y + 8, 5, 4, ink); disc(cx + 4, y + 8, 5, 4, ink); disc(cx - 5, y + 8, 3, 2, gold); disc(cx + 4, y + 8, 3, 2, gold); rect(cx - 1, y + 5, 2, 6, ink);
    rect(cx - 2, y + 2 + hot, 5, 4, RGB(248, 112, 24)); rect(cx - 1, y + 1 + hot, 2, 4, RGB(255, 248, 176));
    sprite(&art_mini[CHARLY], MINI_SIDE + walk_frame(tick), x + 39, y + 21, 0);
}

static int toward(int dx, int dy) { return (dx > 2 ? BTN_RIGHT : dx < -2 ? BTN_LEFT : 0) | (dy > 2 ? BTN_DOWN : dy < -2 ? BTN_UP : 0); }
static int away(const Hot *g, const Match *m, int p, int q) { // the way that brings p farthest from q, without getting stuck in a corner
    static const uint8_t way[8] = { BTN_RIGHT, BTN_RIGHT | BTN_DOWN, BTN_DOWN, BTN_LEFT | BTN_DOWN, BTN_LEFT, BTN_LEFT | BTN_UP, BTN_UP, BTN_RIGHT | BTN_UP };
    int best = -99999, b = 0;
    if ((m->tick + p * 3) % 12 && m->held[p] & 15) return m->held[p] & 15;
    for (int i = 0; i < 8; i++) {
        Guy u = g->guy[p];
        u.x += icos(i * 32) * 26; u.y += isin(i * 32) * 26;
        keep_in(g, &u);
        int dx = (u.x - g->guy[q].x) / ONE, dy = (u.y - g->guy[q].y) / ONE, d = isqrt(dx * dx + dy * dy) * 4 - abs(u.x / ONE - 120) - abs(u.y / ONE - MIDDLE);
        if (d > best) { best = d; b = way[i]; }
    }
    return b;
}
// Line 0: you get it and touch somebody. Line 1: you get it and throw it. Line 2: somebody runs after you and you dash away
static int demo(const void *state, const Match *m, int p, int line) {
    const Hot *g = state;
    const Guy *u = &g->guy[p];
    int has = holding(g, p), to = -1, best = 1 << 30, tap = (m->tick + p * 7) % 24 < 8;
    if (u->lives <= 0) return ((m->tick / 50 + p) % 2 ? BTN_LEFT : BTN_RIGHT) | (tap ? BTN_A : 0);
    if (g->phase != RUN) return 0;
    for (int q = 0; q < MAXP; q++) { // the nearest one who can take it, or who has it
        if (q == p || !alive(g, m, q) || (has ? holding(g, q) || g->guy[q].safe : !holding(g, q))) continue;
        int dx = (g->guy[q].x - u->x) / ONE, dy = (g->guy[q].y - u->y) / ONE, d = isqrt(dx * dx + dy * dy);
        if (has && p && !q && line >= 0) d = 0; // the others give it to you
        if (d < best) { best = d; to = q; }
    }
    if (to < 0) return 0;
    int dx = (g->guy[to].x - u->x) / ONE, dy = (g->guy[to].y - u->y) / ONE, d = isqrt(dx * dx + dy * dy), b = toward(dx, dy);
    if (has) {
        const Present *h = &g->box[has - 1];
        int ready = !h->flying && !h->wait && !u->stun, lined = abs(dx) < 8 || abs(dy) < 8 || abs(abs(dx) - abs(dy)) < 9;
        if (h->flying) return m->held[p] & BTN_A; // look where it goes
        if (!p && line == 1 && ready && d > 20 && m->tick % 180 < 75) return toward(-dx, -dy) | BTN_A; // first a miss
        if (!p && line == 1) return d < 26 ? away(g, m, p, to) : b | (ready && d < 52 && lined ? BTN_A : 0);
        return b | (line < 0 && p % 2 == 0 && ready && d > 24 && d < 48 && lined ? BTN_A : 0) | (line == 2 && !p && !u->wait && d < 60 ? BTN_B : 0);
    }
    if (!p && (line == 0 || line == 1)) return b; // come and get it
    if (p && line >= 0) { // the others don't run from you
        if (to == 0 && line < 2) return !line && d > 30 ? b : 0;
        return d < 30 ? away(g, m, p, to) : 0;
    }
    if (d > 75) return 0;
    return away(g, m, p, to) | (d < 34 && (!u->wait || u->wait > DASH_WAIT - 10) ? BTN_B : 0);
}

// ---- a CPU player. It decides again a few times a second and holds its buttons until then, like a person.
// How weak it is this game (0 to 99, was its own luck) now comes from its form (0144): 49 for an average CPU, 24 less or more a step.
// Weaker: more often it doesn't know what to do, throws and dashes less often, and lets them come closer before it strolls off
static unsigned luck(const Match *m, int p, unsigned what, unsigned when) { // 0 to 99. The same numbers give the same luck, all game long
    unsigned game = m->luck, h = what * 0x9E3779B1u ^ (when + 1) * 0x85EBCA6Bu ^ (game * 10 + p + 1) * 0xC2B2AE35u; // not m->seed: that changes with every rnd()
    h = (h ^ h >> 15) * 0x2C1B3C6Du; h = (h ^ h >> 12) * 0x297A2D39u;
    return (h ^ h >> 15) % 100;
}
static int cpu(const void *state, const Match *m, int p) {
    static const uint8_t way[8] = { BTN_RIGHT, BTN_RIGHT | BTN_DOWN, BTN_DOWN, BTN_LEFT | BTN_DOWN, BTN_LEFT, BTN_LEFT | BTN_UP, BTN_UP, BTN_RIGHT | BTN_UP };
    const Hot *g = state;
    const Guy *u = &g->guy[p];
    int k = (m->tick + p * 5) % 8, has = holding(g, p), to = -1, best = 1 << 30, x = u->x / ONE, y = u->y / ONE;
    unsigned form = (unsigned)(49 - cpu_form(m, p) * 24); // 1 to 97: higher is weaker
    int lead = 0, all = 0; // more hearts than the others: it gets careless
    for (int q = 0; q < MAXP; q++) if (q != p && alive(g, m, q)) { lead += u->lives - g->guy[q].lives; all++; }
    if (all) lead = clampi(lead / all, -1, 2);
    if (k) return k < 6 ? m->held[p] : m->held[p] & 15;
    if (u->lives <= 0) { // at the fence: above somebody (in teams of the other team), and let it roll
        for (int q = 0; q < MAXP; q++) if (alive(g, m, q) && !friends(m, p, q)) {
            int d = abs(g->guy[q].x / ONE - x) + (int)luck(m, p, q, m->tick / 150) - (holding(g, q) ? 30 : 0);
            if (d < best) { best = d; to = q; }
        }
        if (to < 0 || g->phase != RUN) return 0;
        int dx = g->guy[to].x / ONE + (int)luck(m, p, 20, m->tick / 80) / 4 - 12 - x;
        return abs(dx) > 8 ? dx > 0 ? BTN_RIGHT : BTN_LEFT : !u->wait && luck(m, p, 21, m->tick) < 40 ? BTN_A : 0;
    }
    if (g->phase != RUN || (int)luck(m, p, 1, m->tick / 24) < 30 + (int)form / 6 + lead * 9) return 0; // often it doesn't know what to do: a CPU is meant to be weak (decision 0129)
    for (int q = 0; q < MAXP; q++) { // the nearest one who can take it (in teams of the other team), or who has it (a friend with one: less scary)
        if (q == p || !alive(g, m, q) || (has ? holding(g, q) || g->guy[q].safe > 20 || friends(m, p, q) : !holding(g, q))) continue;
        int dx = g->guy[q].x / ONE - x, dy = g->guy[q].y / ONE - y, d = isqrt(dx * dx + dy * dy) + (has ? luck(m, p, q, m->tick / 120) / 4 : friends(m, p, q) ? 30 : 0);
        if (d < best) { best = d; to = q; }
    }
    if (to < 0) return 0;
    int dx = g->guy[to].x / ONE - x, dy = g->guy[to].y / ONE - y, d = isqrt(dx * dx + dy * dy);
    if (has) {
        const Present *b = &g->box[has - 1];
        if (b->flying && b->flying <= THROW_T) return m->held[p] & 15;
        if (g->guy[to].moving && d > 20) { dx += icos(g->guy[to].dir) * d / 900; dy += isin(g->guy[to].dir) * d / 900; } // where they run to, more or less
        int a = iatan(dy, dx), dir = (a + 16) >> 5 & 7, off = abs((int8_t)(a - dir * 32)), ready = !b->flying && !b->wait && !u->stun;
        int hit = d > 18 && d < 58 && off * d < 420 && !letting_go(u, dir * 32);
        return way[dir] | (ready && hit && luck(m, p, 2, m->tick) < 20 - form / 6 ? BTN_A : 0) | (!u->wait && d > 18 && d < 60 && (int)luck(m, p, 3, m->tick) < 4 + heat(g) * 3 ? BTN_B : 0);
    }
    if (u->safe > 40 && luck(m, p, 4, m->tick / 60) < 40) return m->held[p] & 15; // glad to be rid of it
    if (d > 62 + (int)form / 4) { // far away: stroll to another place now and then
        int tx = 120 + ((int)luck(m, p, 5, m->tick / 100) - 50) * g->hw / 70, ty = MIDDLE + ((int)luck(m, p, 6, m->tick / 100) - 50) * g->hh / 70;
        int ex = tx - x, ey = ty - y;
        if (ex * dx + ey * dy > 0 || abs(ex) + abs(ey) < 16) return 0; // not toward the present
        return toward(ex / 4, ey / 4);
    }
    int good = -99999, b = 0, now = m->held[p] & 15; // the way that brings it far from the present and not into a corner
    for (int i = 0; i < 8; i++) {
        Guy v = *u;
        v.x += icos(i * 32) * 26; v.y += isin(i * 32) * 26;
        keep_in(g, &v);
        int ex = (v.x - g->guy[to].x) / ONE, ey = (v.y - g->guy[to].y) / ONE;
        int s = isqrt(ex * ex + ey * ey) * 4 - abs(v.x / ONE - 120) - abs(v.y / ONE - MIDDLE) + (way[i] == now) * 16 + luck(m, p, 10 + i, m->tick / 16) / 4;
        if (s > good) { good = s; b = way[i]; }
    }
    return b | (d < 40 && !u->wait && luck(m, p, 7, m->tick) < 9 - form / 14 ? BTN_B : 0);
}

// The results page: how many rounds they played in, the one they went out in too. The last one in says so (with 2 the other one
// also played every round, so "5 rounds" twice looked like a tie); if the game ended with more in, their hearts. Never "0 rounds"
static int result(const void *state, const Match *m, int p, char *t, int size) {
    const Hot *g = state;
    int in = 0;
    for (int o = 0; o < MAXP; o++) if (m->here[o] && g->guy[o].lives > 0) in++;
    if (g->guy[p].lives > 0) return in == 1 ? snprintf(t, size, "Last in!") : snprintf(t, size, "%d heart%s", g->guy[p].lives, g->guy[p].lives == 1 ? "" : "s");
    int n = g->guy[p].out;
    return snprintf(t, size, "%d round%s", n, n == 1 ? "" : "s");
}

// The results page (0140): the pass closest to a pop, if it was close
static int fun(const void *state, const Match *m, char *t, int size) {
    const Hot *g = state;
    if (!g->close_p || g->close_t >= 60) return 0;
    snprintf(t, size, "Closest call: %s, %d.%02d s left", names[m->who[g->close_p - 1]], (int)g->close_t / 60, (int)g->close_t % 60 * 100 / 60);
    return 1;
}

const GameDef game_hotpresent = { "Hot Present", "Don't hold it when it pops!", { "+: Touch someone to pass it", "A: Throw it. A miss comes back", "B: Dash. Last one in wins!" },
                                  10, 0, SONG_PARTY, GAME(Hot), start, step, draw, TEAMS_CAN, icon, demo, cpu, .result = result, .fun = fun,
                                  .add_up = 1, .own = "hearts", // in teams (0142): the hearts left, the team's added up
                                  .team_goal = "Pass it! Last team in wins!", .team_how = { "+: Touch anyone to pass it", "A: Throw it. A miss comes back", "B: Dash. Last team in wins!" } };
