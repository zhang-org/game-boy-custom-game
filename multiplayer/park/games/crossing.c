// Road Crossing (versus, decision 0132; teams, 0142): hop forward across snowy roads full of sleighs and icy rivers of floating ice floes,
// while the screen slowly moves forward. Whoever hops the farthest wins.
// - +: one hop (hold it to keep hopping). Sleighs knock you over. On a river you must stand on a floe: it carries you along.
//   Fall behind the bottom of the screen and you're knocked over too. People pass through each other.
// - One life each: knocked over is out, and you watch the others. When only one is left (or nobody), it ends. The results list
//   everyone's distance (lanes), farthest first; on the same distance whoever stayed in longer is ahead.
// - The chase (0134): when only one is left but someone who is out got farther, it doesn't end yet: the last one keeps going
//   to beat that ("Beat 9 lanes!", a gold line across the road). Passing it ends the game at once, one lane ahead. Hit first:
//   the farthest one wins (on the same distance the one who got there first).
// - The screen waits 2 seconds, then moves slowly, a little faster the farther the front is and as time goes on. When everyone
//   is far ahead it hurries a little.
// - Ramp: first one or two lanes of slow sleighs with big gaps, rivers from lane 6. Every 12 lanes the groups can be longer,
//   with more and faster sleighs and floes. It keeps getting harder, so it always ends.
// - The road gets wider with more people (240, 304, 352, 400 pixels) and the camera follows you sideways. People out of
//   the picture show as a face at the edge.
// - In teams (0142, 0143): the team whose BEST member got farthest wins; lanes are not added up, you only have to beat the
//   other team's farthest player. Everyone on a team gets the team's best as m->score (the results page shows it at the top,
//   "9 lanes"), and their own lanes in m->own, listed under it. The room evens the teams with CPUs (.add_up). When a team has
//   nobody left, the other team ends it at once if its best is already farther; if not, it's a team chase: it plays on only
//   until one of them passes the out team's best ("Beat 9 lanes!", the gold line), and it ends at once then. All out first:
//   the farther best wins, the same best is a tie.
#include "../park.h"

enum { LANE = 16, RING = 32, MARGIN = 80, HOP = 8, AGAIN = 4, WAIT_GO = 120, LAST_T = 100, NONE_T = 50 };
#ifndef MISJUDGE // CPUs (tuned with build/crossing-bots/diag.c: a careful bot that sees the game 10 to 24 frames late wins about half against one CPU)
enum { MISJUDGE = 10, CARELESS = 4, EVERY = 10, AROUND = 20 }; // % misjudged hops, % hops without looking, frames between choices (+0 to 5), % looking around
#endif
enum { BASE = 170, TOP_Y = 34, LOW_Y = 172, HURRY_Y = 104 }; // screen y of lane centers: lane 0 at the start, the highest and lowest you can hop to
enum { SNOW, ROAD, RIVER };
enum { UP_, DOWN_, LEFT_, RIGHT_ };
enum { BY_SLEIGH = 1, BY_WATER, BY_BEHIND };

typedef struct { int8_t kind, dir; int16_t deco, speed, len, period, count; int32_t shift, loop; } Lane; // shift: in ONEs, 0 to loop
typedef struct {
    int32_t x, fx, tx;              // ONEs. fx, tx: where a hop started and ends
    int16_t lane, fl, tl, hop, way, cool, gone, best; // hop: frames left; gone: out (1 the first one out, 2 the next...); best: the farthest lane
    int16_t hit_by, hit_x, hit_lane;
    int32_t hit_at;
    int16_t near;                   // a close call (0140): the gap to a sleigh when hopping lanes, + 1 (0: none); counted if still in NEAR_T frames later
    int32_t near_at;
} Kid;
typedef struct {
    Lane lane[RING];
    Kid kid[MAXP];
    int32_t cam, made, front, w, left, kind, dir, last, outs, many, end; // many: 2 or more started; end: frames since it's over but one
    int32_t goal, chaser;           // the chase: the best lane of those out, and the last one (seat + 1); 0: no chase
    int32_t close, close_who;       // the closest call of the game (gap in pixels + 1, 0: none) and whose, for the results page (0140)
    int32_t team_chase;             // in teams: the team that plays on to pass the other team's best, + 1 (0: none). The best to pass is goal
} Cross;

static const Lane *lane_at(const Cross *g, int L) { return &g->lane[L & (RING - 1)]; }
static int sy(const Cross *g, int L) { return BASE - L * LANE + g->cam / ONE; } // a lane's middle on the screen
static int64_t wrap(int64_t a, int64_t b) { a %= b; return a < 0 ? a + b : a; }
static int left_of(const Lane *l, int k, int ahead) { // the left end of thing k in a lane, ahead frames from now
    int64_t s = wrap((int64_t)l->shift + (int64_t)l->dir * l->speed * ahead, (int64_t)l->loop * ONE);
    return (int)((s / ONE + (int64_t)k * l->period) % l->loop) - MARGIN;
}
static int sleigh_at(const Lane *l, int x, int ahead, int room) {
    for (int k = 0; k < l->count; k++) { int a = left_of(l, k, ahead); if (x + 5 + room > a + 4 && x - 5 - room < a + l->len - 4) return 1; }
    return 0;
}
static int floe_at(const Lane *l, int x, int ahead, int give) { // give: how far past the end still counts (less than 0: well on it)
    for (int k = 0; k < l->count; k++) { int a = left_of(l, k, ahead); if (x >= a - give && x <= a + l->len + give) return 1; }
    return 0;
}

enum { NEAR_PX = 6, NEAR_T = 30 }; // close calls: a sleigh at most this close when you hop out of or into its lane, and still in 0.5 s later
static int gap_to_sleigh(const Lane *l, int x) { // pixels between you and the nearest sleigh in a road lane (0: touching), 99: none near
    int best = 99;
    if (l->kind != ROAD) return best;
    for (int k = 0; k < l->count; k++) {
        int a = left_of(l, k, 0), lo = a + 4, hi = a + l->len - 4;
        int d = x + 5 <= lo ? lo - (x + 5) : x - 5 >= hi ? x - 5 - hi : 0;
        if (d < best) best = d;
    }
    return best;
}

static void make(Cross *g, Match *m) { // the next lane
    int L = g->made++, lvl = clampi(L / 12, 0, 10);
    Lane *l = &g->lane[L & (RING - 1)];
    memset(l, 0, sizeof *l);
    l->deco = rnd(m, 1000);
    if (L < 3) return;
    if (!g->left) {
        if (g->kind != SNOW) { g->kind = SNOW; return; } // a snow lane after every group
        g->kind = L < 6 ? ROAD : g->last == RIVER || rnd(m, 2) ? ROAD : RIVER; // never two rivers in a row
        if (L >= 6 && g->last == ROAD && rnd(m, 3)) g->kind = RIVER;
        g->last = g->kind;
        g->left = 1 + rnd(m, clampi(2 + lvl / 2, 1, 5));
        g->dir = rnd(m, 2) ? 1 : -1;
    }
    g->left--;
    l->kind = g->kind;
    l->dir = g->dir = -g->dir; // next to each other they go opposite ways
    int gap;
    if (l->kind == ROAD) {
        l->speed = 60 + rnd(m, 32) + lvl * 14;
        l->len = lvl >= 1 && !rnd(m, 3) ? 40 : 30; // a sleigh, or a reindeer with a sleigh
        gap = (lvl * 8 < 60 ? 108 - lvl * 8 : 48) + rnd(m, 40);
    } else {
        l->speed = 44 + rnd(m, 24) + lvl * 8;
        l->len = (lvl * 6 < 32 ? 64 - lvl * 6 : 32) + rnd(m, 2) * 16;
        gap = 22 + (lvl * 5 < 30 ? lvl * 5 : 30) + rnd(m, 14);
    }
    l->period = l->len + gap;
    l->count = (g->w + 2 * MARGIN + l->period - 1) / l->period;
    l->loop = l->count * l->period;
    l->shift = rnd(m, l->loop) * ONE;
}
static int top_lane(const Cross *g) { return (g->cam / ONE + BASE - 8) / LANE + 1; }

static void start(void *state, Match *m) {
    Cross *g = state;
    int n = count_here(m), k = 0;
    g->w = n <= 4 ? 240 : n <= 6 ? 304 : n <= 8 ? 352 : 400;
    g->front = 1; g->many = n >= 2;
    while (g->made <= top_lane(g) + 4) make(g, m);
    for (int p = 0; p < MAXP; p++) if (m->here[p]) {
        Kid *q = &g->kid[p];
        int x = n < 3 ? 120 + (k * 2 - n + 1) * 40 : g->w * (2 * k + 1) / (2 * n);
        q->x = clampi(x / 8 * 8, 16, g->w - 16) * ONE;
        q->lane = q->best = 1;
        k++;
    }
}

static void hit(Cross *g, Match *m, int p, int by) { // one life: out
    Kid *q = &g->kid[p];
    q->hit_by = by; q->hit_x = q->x / ONE; q->hit_lane = q->lane; q->hit_at = m->tick; q->hop = 0;
    q->gone = (int16_t)++g->outs;
    sfx(m, by == BY_WATER ? SFX_SPLASH : by == BY_SLEIGH ? SFX_CRASH : SFX_WHOOSH, p); // only the one who is out: with 10 people a crash for every CPU was too much
    sfx(m, SFX_AWW, p);
}
static void hop(Cross *g, Match *m, int p, int way) {
    Kid *q = &g->kid[p];
    int L = q->lane + (way == UP_) - (way == DOWN_), x = q->x + (way == RIGHT_ ? LANE * ONE : way == LEFT_ ? -LANE * ONE : 0);
    q->way = way;
    if (sy(g, L) < TOP_Y || sy(g, L) > LOW_Y || L >= g->made || L < 0) return;
    x = clampi(x, 8 * ONE, (g->w - 8) * ONE);
    if (x == q->x && L == q->lane) return;
    q->fl = q->lane; q->tl = L; q->fx = q->x; q->tx = x; q->hop = HOP;
    sfx(m, SFX_HOP, p);
}
static int alive(const Cross *g, const Match *m, int p) { return m->here[p] && g->kid[p].best && !g->kid[p].gone; }
static int still_in(const Cross *g, const Match *m) { int n = 0; for (int p = 0; p < MAXP; p++) n += alive(g, m, p); return n; }
static int team_best(const Cross *g, const Match *m, int t) { // in teams: the farthest lane anyone on the team got (kid.best), also those who left
    int n = 0;
    for (int p = 0; p < MAXP; p++) if (g->kid[p].best && m->team[p] == t && g->kid[p].best > n) n = g->kid[p].best;
    return n;
}
static void team_end(Cross *g, Match *m) { // in teams: when a team has nobody left, the other ends it if its best is farther, or chases
    int a[2] = { 0, 0 };
    for (int p = 0; p < MAXP; p++) if (alive(g, m, p)) a[m->team[p] & 1]++;
    if (g->end || g->team_chase || (a[0] && a[1]) || (!a[0] && !a[1])) return;
    int t = a[1] > 0; // the team still in
    if (team_best(g, m, t) > team_best(g, m, !t)) g->end = 1;
    else { g->team_chase = t + 1; g->goal = team_best(g, m, !t); sfx(m, SFX_POINT, EVERYONE); }
}

static void step(void *state, Match *m) {
    Cross *g = state;
    int low = GH, in = still_in(g, m);
    for (int i = 0; i < RING; i++) { Lane *l = &g->lane[i]; if (l->speed) l->shift = (int32_t)wrap((int64_t)l->shift + l->dir * l->speed, (int64_t)l->loop * ONE); }
    if (!g->end && !in) g->end = 1; // nobody left: it ends
    if (m->teams) team_end(g, m);
    else if (!g->end && g->many && in == 1) { // the last one standing: it ends, unless someone who is out got farther. Then it's a chase
        int last = 0, best = 0;
        for (int p = 0; p < MAXP; p++) if (alive(g, m, p)) last = p;
        for (int p = 0; p < MAXP; p++) if (p != last && g->kid[p].best > best) best = g->kid[p].best;
        if (!g->chaser && best > g->kid[last].best) { g->chaser = last + 1; g->goal = best; sfx(m, SFX_POINT, EVERYONE); }
        if (g->kid[last].best > g->goal) g->end = 1;
    }
    for (int p = 0; p < MAXP; p++) if (alive(g, m, p) && sy(g, g->kid[p].lane) < low) low = sy(g, g->kid[p].lane);
    // the screen moves forward, a little faster the farther the front is and as time goes on
    if (m->tick >= WAIT_GO && !g->end) {
        int speed = 24 + 4 * (g->front / 12) + (m->tick > 3600 ? (m->tick - 3600) / 150 : 0);
        if (low < HURRY_Y) speed += 72; // everyone is far ahead: hurry up
        g->cam += speed;
    }
    while (g->made <= top_lane(g) + 4) make(g, m);
    // the people
    for (int p = 0; p < MAXP; p++) {
        Kid *q = &g->kid[p];
        if (!alive(g, m, p)) continue;
        if (q->hop) {
            q->hop--;
            q->x = q->fx + (q->tx - q->fx) * (HOP - q->hop) / HOP;
            if (q->hop == HOP / 2 && q->tl != q->lane) { // a close call? Only counted, for the results page
                int x = q->x / ONE, a = gap_to_sleigh(lane_at(g, q->lane), x), b = gap_to_sleigh(lane_at(g, q->tl), x), d = a < b ? a : b;
                if (d <= NEAR_PX && (!q->near || d < q->near - 1)) { q->near = (int16_t)(d + 1); q->near_at = m->tick; }
            }
            if (q->hop == HOP / 2) q->lane = q->tl;
            if (!q->hop) q->cool = AGAIN;
        } else if (!g->end) { // the last one standing stops and cheers
            if (q->cool) q->cool--;
            int b = m->pressed[p] & 15;
            if (!b && !q->cool) b = m->held[p] & 15;
            if (b) hop(g, m, p, b & BTN_UP ? UP_ : b & BTN_DOWN ? DOWN_ : b & BTN_LEFT ? LEFT_ : RIGHT_);
        }
        if (q->near && m->tick - q->near_at >= NEAR_T) { // still in: it was a close call
            if (!g->close || q->near < g->close) { g->close = q->near; g->close_who = p; }
            q->near = 0;
        }
        const Lane *l = lane_at(g, q->lane);
        if (q->lane > q->best && q->hop) q->best = q->lane;
        if (q->lane > g->front && q->hop) { g->front = q->lane; if (g->front % 10 == 1) sfx(m, SFX_POINT, EVERYONE); }
        if (g->chaser == p + 1 && q->best > g->goal && !g->end) g->end = 1; // passed it: it ends at once
        if (g->team_chase == m->team[p] + 1 && !g->end && q->best > g->goal) g->end = 1; // one of the team passed the other team's best: at once
        if (g->end) continue;
        if (!q->hop && l->kind == RIVER) q->x = clampi(q->x + l->dir * l->speed, 4 * ONE, (g->w - 4) * ONE); // the floe carries you
        int x = q->x / ONE;
        if (sy(g, q->lane) > LOW_Y + 6 && !q->hop) hit(g, m, p, BY_BEHIND);
        else if (l->kind == ROAD && sleigh_at(l, x, 0, 0)) hit(g, m, p, BY_SLEIGH);
        else if (l->kind == RIVER && !q->hop && !floe_at(l, x, 0, 4)) hit(g, m, p, BY_WATER);
    }
    // the places: the distance, then who stayed in longer. Right at all times, also for people who left
    for (int p = 0; p < MAXP; p++) {
        const Kid *q = &g->kid[p];
        if (!q->best) continue;
        m->shown[p] = q->best - 1;
        int later = q->gone ? q->gone : 15;
        if (g->chaser == p + 1 && q->gone && q->best == g->goal) later = 0; // hit while level with the best: the one who got there first is ahead
        m->score[p] = (q->best - 1) * 16 + later;
    }
    if (m->teams) { // the team's best lanes (0143), not added up; everyone's own lanes for the results page
        for (int p = 0; p < MAXP; p++) if (g->kid[p].best) { m->own[p] = g->kid[p].best - 1; m->score[p] = team_best(g, m, m->team[p]) - 1; }
    }
    if (g->end) {
        if (g->end == 2 && (m->teams ? in > 0 : in == 1)) sfx(m, SFX_CHEER, EVERYONE);
        if (++g->end > (in ? LAST_T : NONE_T)) m->over = 1;
    }
}

// ---- the picture
static unsigned hash(int x, int y) { unsigned h = x * 374761393u + y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static const char *const sleigh_art[13] = { // 28 wide, going right: a high back, presents, a curled front
    "..kkkk......................",
    ".kRRRRk..kkk.kkk........kkk.",
    ".kRRRRk..kGk.kBk.......kRRRk",
    ".kRYRRk.kGYGkBYBk......kRkRk",
    ".kRYRRkkkkkkkkkkkkkkkkkRRkk.",
    ".kRYRRRRRRRRRRRRRRRRRRRRk...",
    ".kRRRRYYYYYYYYYYYYYYYYRRk...",
    ".kRRRRRRRRRRRRRRRRRRRRRk....",
    "..krrrrrrrrrrrrrrrrrrrk.....",
    "...kkkkkkkkkkkkkkkkkkkk.....",
    "....ky.......ky......ky.kk..",
    "kk..kyyyyyyyyyyyyyyyyyyykyk.",
    ".kkkkkkkkkkkkkkkkkkkkkkkkk.." };
static const char *const deer_art[13] = { // 16 wide, going right
    "..........n..n..",
    "..........nnn...",
    "...........n....",
    "..........kNNk..",
    ".........kNNkNk.",
    ".........kNNNNRk",
    "..kkkkkkkNNNkk..",
    ".kNNNNNNNNNk....",
    "kNNNNTTTNNNk....",
    ".kNNNNNNNNk.....",
    "..kNk.kNkNk.....",
    "..kNk..kNk......",
    "..kk...kk......." };
static void draw_sleigh(int left, int len, int y, int dir) {
    int f = dir < 0;
    if (len > 36) { // the reindeer pulls the sleigh, right against its front
        art(sleigh_art, 13, f ? left + len - 14 : left + 14, y - 1, f);
        int s0 = f ? left + 6 : left + len - 18; // the harness: a gold strap from the sleigh's front to the deer
        rect(s0, y - 1, 12, 2, RGB(248, 200, 48)); rect(s0, y + 1, 12, 1, RGB(120, 72, 16));
        art(deer_art, 13, f ? left + 8 : left + len - 8, y - 2, f);
    } else art(sleigh_art, 13, left + len / 2, y - 1, f);
}
static void draw_floe(int left, int len, int y) {
    const int top = RGB(196, 236, 248), side = RGB(112, 176, 216), dark = RGB(24, 56, 120);
    rect(left + 3, y + 4, len - 6, 3, dark);
    disc(left + 5, y + 1, 5, 5, side); disc(left + len - 6, y + 1, 5, 5, side); rect(left + 5, y - 4, len - 10, 11, side);
    disc(left + 5, y - 1, 5, 4, top); disc(left + len - 6, y - 1, 5, 4, top); rect(left + 5, y - 5, len - 10, 9, top);
    rect(left + 6, y - 4, len / 3, 1, RGB(248, 252, 255)); rect(left + len - 12, y - 1, 4, 1, RGB(248, 252, 255)); // shine
}
static void draw_lane(const Cross *g, int L, int ox, int y) {
    const Lane *l = lane_at(g, L);
    int wx0 = -ox;
    if (l->kind == ROAD) {
        rect(0, y - 8, GW, 16, RGB(136, 148, 184));
        rect(0, y - 4, GW, 1, RGB(116, 126, 164)); rect(0, y + 3, GW, 1, RGB(116, 126, 164)); // sleigh tracks
        if (lane_at(g, L + 1)->kind == ROAD) for (int wx = wx0 - wx0 % 24 - 24; wx < wx0 + GW; wx += 24) rect(ox + wx, y - 8, 10, 1, RGB(232, 236, 248));
        if (lane_at(g, L + 1)->kind != ROAD) rect(0, y - 8, GW, 1, RGB(200, 208, 232));
    } else if (l->kind == RIVER) {
        rect(0, y - 8, GW, 16, RGB(52, 100, 184));
        int drift = (int)(l->shift / ONE / 2);
        for (int wx = wx0 - wx0 % 20 - 40; wx < wx0 + GW + 20; wx += 20) {
            unsigned h = hash(wx, L);
            rect(ox + wx + (drift + (int)(h % 20)) % 20, y - 5 + (int)(h >> 8) % 10, 4, 1, RGB(112, 160, 224));
        }
        rect(0, y - 8, GW, 1, RGB(200, 220, 248));
    } else {
        rect(0, y - 8, GW, 16, RGB(234, 240, 252));
        rect(0, y + 6, GW, 2, RGB(214, 222, 244));
        for (int wx = wx0 - wx0 % 22 - 22; wx < wx0 + GW; wx += 22) { unsigned h = hash(wx, L * 7 + 1); if (h % 3 == 0) rect(ox + wx + (int)(h >> 4) % 18, y - 6 + (int)(h >> 9) % 11, 1, 1, RGB(168, 192, 232)); }
    }
    // the edge of the road: candy canes
    for (int s = 0; s < 2; s++) {
        int x = ox + (s ? g->w - 3 : 0);
        if (x < -4 || x > GW) continue;
        rect(x, y - 8, 3, 16, RGB(248, 248, 248)); rect(x, y - 8 + (L & 1) * 8, 3, 4, RGB(224, 48, 56)); rect(x, y - 4 + (L & 1) * 8, 3, 1, RGB(224, 48, 56));
    }
}
static void pointer(int x, int y, int angle, int color) { for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 8; i++) { int r = (7 - i) / 2 + !pass; disc(x + icos(angle) * i / 256, y + isin(angle) * i / 256, r, r, pass ? color : RGB(32, 24, 40)); } }
static int kid_y(const Cross *g, const Kid *q) { // where the feet are, with the hop's arc
    if (!q->hop) return sy(g, q->lane);
    int s = HOP - q->hop, y0 = sy(g, q->fl), y1 = sy(g, q->tl);
    return y0 + (y1 - y0) * s / HOP - s * q->hop * 6 * 4 / (HOP * HOP);
}
static int leader(const Cross *g, const Match *m) {
    int best = -1;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && !g->kid[p].gone && (best < 0 || g->kid[p].lane > g->kid[best].lane)) best = p;
    if (best < 0) for (int p = 0; p < MAXP; p++) if (m->here[p]) return p;
    return best;
}
static void draw(const void *state, const Match *m, int me) {
    const Cross *g = state;
    char t[40];
    if (me >= 0 && !m->here[me]) me = -1;
    int see = me >= 0 && !g->kid[me].gone ? me : leader(g, m);
    int fx = see < 0 ? g->w / 2 : g->kid[see].x / ONE;
    int ox = g->w > GW ? clampi(GW / 2 - fx, GW - g->w, 0) : 0, cam = g->cam / ONE;
    int lo = (BASE + cam - GH - 8) / LANE, hi = (BASE + cam + 16) / LANE;
    if (lo < 0) lo = 0;
    if (lo < g->made - RING + 1) lo = g->made - RING + 1;
    if (hi > g->made - 1) hi = g->made - 1;
    fill(RGB(234, 240, 252));
    for (int L = lo; L <= hi; L++) draw_lane(g, L, ox, sy(g, L));
    if (g->chaser || g->team_chase) { // the chase: a gold line across the road, the farthest anyone who is out got (in teams: the out team's best). Past it wins
        int y = sy(g, g->goal) - 8, x0 = clampi(ox, 0, GW), x1 = clampi(ox + g->w, 0, GW);
        if (y > 14 && y < GH) {
            rect(x0, y - 1, x1 - x0, 4, RGB(48, 32, 16));
            for (int x = x0; x < x1; x += 4) rect(x, y + ((x - ox) / 4 & 1), 4, 2, (x - ox) / 4 & 1 ? RGB(248, 248, 248) : RGB(248, 200, 48));
        }
    }
    // the far lanes first: things in the lane, then who is in it
    for (int L = hi; L >= lo; L--) {
        const Lane *l = lane_at(g, L);
        int y = sy(g, L);
        if (l->kind == ROAD || l->kind == RIVER)
            for (int k = 0; k < l->count; k++) {
                int a = ox + left_of(l, k, 0);
                if (a > GW || a + l->len < 0) continue;
                if (l->kind == ROAD) draw_sleigh(a, l->len, y, l->dir); else draw_floe(a, l->len, y);
            }
        for (int pass = 0; pass < 2; pass++) for (int p = 0; p < MAXP; p++) { // you on top
            const Kid *q = &g->kid[p];
            if (!alive(g, m, p) || q->lane != L || (pass != (p == me))) continue;
            int x = ox + q->x / ONE, fy = kid_y(g, q), won = g->end && !q->hop; // the last one standing cheers
            int f = won ? MINI_CHEER : (q->way == UP_ ? MINI_UP : q->way == DOWN_ ? MINI_DOWN : MINI_SIDE) + (q->hop ? 1 : 0);
            mini(m, p, f, x, fy - 5, q->way == LEFT_, me);
        }
    }
    // who was hit: a splash, a crash or a puff
    for (int p = 0; p < MAXP; p++) {
        const Kid *q = &g->kid[p];
        int since = m->tick - q->hit_at, x = ox + q->hit_x, y = sy(g, q->hit_lane);
        if (!m->here[p] || !q->hit_by || since >= 30) continue;
        if (q->hit_by == BY_WATER) sprite(&art_splat, clampi(since / 10, 0, 2), x, y - 4, 0);
        else if (q->hit_by == BY_SLEIGH) { sprite(&art_mini[m->who[p]], MINI_HIT, x, y - 5, since / 6 & 1); sprite(&art_stars, since / 6 % 3, x, y - 16, 0); }
        else sprite(&art_puff, clampi(since / 10, 0, 2), x, clampi(y - 4, 0, GH - 4), 0);
    }
    // people out of the picture to the side: their face at the edge, pointing at them
    int used_l = -99, used_r = -99;
    for (int pass = 0; pass < 2; pass++) for (int p = 0; p < MAXP; p++) {
        const Kid *q = &g->kid[p];
        if (!alive(g, m, p) || (pass == 0) != (p == me)) continue;
        int x = ox + q->x / ONE, y = clampi(kid_y(g, q) - 5, 26, GH - 10), right = x >= GW;
        if (x >= -2 && x <= GW + 2) continue;
        int *used = right ? &used_r : &used_l;
        if (abs(*used - y) < 17) y = *used + 17;
        if (y > GH - 10) continue;
        *used = y;
        int bx = right ? GW - 12 : 11;
        pointer(bx + (right ? 6 : -6), y, right ? 0 : 128, color_of(m, p));
        disc(bx, y, 9, 9, RGB(32, 24, 40)); disc(bx, y, 8, 8, color_of(m, p));
        Sheet head = art_mini[m->who[p]];
        head.h = 11;
        sprite(&head, 0, bx, y, 0);
    }
    // the bottom edge, once the screen moves
    if (m->tick >= WAIT_GO && !g->end) { int k = m->tick / 6 % 6; shade(0, GH - 6, GW, 6, RGB(232, 48, 56), 6 + (k < 3 ? k : 6 - k) * 3); }
    // the top: who is still in (out: grey), and your lanes
    rect(0, 0, GW, 16, RGB(24, 36, 80)); rect(0, 16, GW, 1, RGB(12, 18, 48));
    int k = 0;
    for (int b = 0; b < 1 + m->teams; b++) for (int p = 0; p < MAXP; p++) if (g->kid[p].best && (m->here[p] || g->kid[p].gone) && (!m->teams || m->team[p] == b)) { // in teams: red first, then blue
        int x = 10 + k++ * 12 + (m->teams && b ? 4 : 0), out = g->kid[p].gone || !m->here[p];
        if (p == me) disc(x, 8, 7, 7, WHITE);
        disc(x, 8, 5, 5, out ? RGB(64, 76, 120) : color_of(m, p));
        Sheet head = art_mini[m->who[p]]; head.h = 9;
        sprite(&head, 0, x, 7, 0);
        if (out) { shade(x - 5, 2, 11, 12, RGB(24, 36, 80), 18); line(x - 4, 4, x + 4, 12, RGB(232, 48, 56)); line(x + 4, 4, x - 4, 12, RGB(232, 48, 56)); }
    }
    const Kid *mk = me >= 0 ? &g->kid[me] : see >= 0 ? &g->kid[see] : NULL;
    int tl[2] = { 0, 0 };
    if (m->teams) { // each team's best lanes: a red and a blue box, yours with a white edge
        int right = 237;
        for (int b = 1; b >= 0; b--) {
            tl[b] = team_best(g, m, b) - 1;
            if (tl[b] < 0) tl[b] = 0;
            snprintf(t, sizeof t, "%d", tl[b]);
            int w = text_width(t) + 8;
            right -= w;
            if (me >= 0 && m->team[me] == b) rect(right - 1, 0, w + 2, 16, RGB(248, 248, 248));
            rect(right, 1, w, 14, b ? RGB(56, 112, 232) : RGB(224, 56, 56)); text(right + w / 2, 8, t, WHITE);
            right -= 4;
        }
    } else {
        snprintf(t, sizeof t, "Lanes %d", mk ? (int)mk->best - 1 : (int)g->front - 1);
        text_at(236 - text_width(t), 8, t, WHITE);
    }
    const char *say = NULL;
    int last = -1, red = 0;
    for (int p = 0; p < MAXP; p++) if (alive(g, m, p)) last = p;
    int ch = g->chaser - 1, lanes = (int)g->goal - 1, fresh = me >= 0 && g->kid[me].gone && m->tick - g->kid[me].hit_at < 120;
    if (m->teams && g->end) { // the team with the farther best
        int win = tl[0] > tl[1] ? 0 : tl[1] > tl[0] ? 1 : -1;
        if (win < 0) say = "Same lanes: a tie!";
        else { snprintf(t, sizeof t, me >= 0 && m->team[me] == win ? "Your team got farther!" : "%s team got farther!", win ? "Blue" : "Red"); say = t; }
    }
    else if (m->teams && g->team_chase && !fresh) { // a team chase: the out team's best to beat
        if (me >= 0 && m->team[me] == g->team_chase - 1) snprintf(t, sizeof t, "Beat %d %s!", lanes, lanes == 1 ? "lane" : "lanes");
        else snprintf(t, sizeof t, "%s: beat %d %s!", g->team_chase == 2 ? "Blue" : "Red", lanes, lanes == 1 ? "lane" : "lanes");
        say = t;
    }
    else if (g->end && g->chaser && last == ch) { snprintf(t, sizeof t, last == me ? "You beat it!" : "%s beat it!", names[m->who[last]]); say = t; }
    else if (g->end && g->chaser) { // the chaser was hit first: the farthest one wins
        int top = -1;
        for (int p = 0; p < MAXP; p++) if (g->kid[p].best && (top < 0 || m->score[p] > m->score[top])) top = p;
        snprintf(t, sizeof t, top == me ? "You got the farthest!" : "%s got the farthest!", names[m->who[top]]); say = t;
    }
    else if (g->end && last >= 0 && g->many) { snprintf(t, sizeof t, last == me ? "You're the last one!" : "%s is the last one!", names[m->who[last]]); say = t; }
    else if (g->end) say = "Everyone is out!";
    else if (g->chaser && !fresh) {
        if (ch == me) snprintf(t, sizeof t, "Beat %d %s!", lanes, lanes == 1 ? "lane" : "lanes");
        else snprintf(t, sizeof t, "%s: beat %d %s!", names[m->who[ch]], lanes, lanes == 1 ? "lane" : "lanes");
        say = t;
    }
    else if (me >= 0 && g->kid[me].gone && m->tick - g->kid[me].hit_at < 240) {
        int n = (int)g->kid[me].best - 1;
        red = m->tick - g->kid[me].hit_at < 120;
        if (red) snprintf(t, sizeof t, "You're out! %d %s", n, n == 1 ? "lane" : "lanes");
        else snprintf(t, sizeof t, "Out: watch the others");
        say = t;
    }
    else if (m->tick < WAIT_GO + 30) say = m->teams ? "Your team's farthest one counts!" : "One life: hop the farthest!";
    if (say) { int w = text_width(say) + 12; rect(120 - w / 2, 19, w, 15, RGB(24, 36, 80)); text(120, 26, say, red ? RED : YELLOW); }
}

// ---- the game picker and the how-to
static void icon(int x, int y, int tick) { // a sleigh goes by, then someone hops up onto the road behind it
    int s = tick % 110, hx = x + 30;
    rect(x, y, 48, 4, RGB(52, 100, 184)); rect(x + 6, y + 1, 4, 1, RGB(112, 160, 224)); rect(x + 30, y + 2, 4, 1, RGB(112, 160, 224));
    rect(x, y + 4, 48, 13, RGB(136, 148, 184)); rect(x, y + 7, 48, 1, RGB(116, 126, 164)); rect(x, y + 14, 48, 1, RGB(116, 126, 164)); rect(x, y + 4, 48, 1, RGB(200, 208, 232));
    rect(x, y + 17, 48, 15, RGB(234, 240, 252)); rect(x, y + 30, 48, 2, RGB(214, 222, 244));
    int sx = x - 20 + s * 2; // the sleigh, 20 wide: body, stripe, runner
    for (int c = 0; c < 20; c++) {
        int px = sx + c;
        if (px < x || px >= x + 48) continue;
        if (c < 18) { rect(px, y + 8, 1, 4, RGB(232, 48, 48)); rect(px, y + 9, 1, 1, RGB(248, 224, 48)); }
        if (c < 4) rect(px, y + 5, 1, 3, RGB(232, 48, 48));
        if (c > 16) rect(px, y + 6, 1, 2, RGB(232, 48, 48));
        rect(px, y + 13, 1, 1, RGB(192, 136, 16));
    }
    int up = s < 40 ? 0 : s < 52 ? (s - 40) * 12 / 12 : 12, arc = s >= 40 && s < 52 ? (s - 40) * (52 - s) / 9 : 0;
    sprite(&art_mini[CHERRY], (s >= 52 && s / 12 & 1 ? MINI_DOWN : MINI_UP) + (arc ? 1 : 0), hx, y + 23 - up - arc, 0);
}

// ---- the CPU players (weak, decisions 0129 and 0132): a bit slow to decide, sometimes look around, look only a short way
//      ahead, now and then hop without looking, and on some lanes misjudge the moment and hop right into a sleigh or the water.
//      With one life each they keep up with the others but go out about as soon as a casual player does
static uint32_t luck(const Match *m, int p, int k) { uint32_t h = ((uint32_t)m->luck ^ (uint32_t)k * 2246822519u) + (uint32_t)(p + 1) * 2654435761u; h = (h ^ h >> 15) * 3266489917u; return (h ^ h >> 13) & 0xFFFF; }
static int lane_ok(const Cross *g, int L, int x, int look) { // can you stand there from the middle of a hop until look frames later?
    if (L < 0 || L >= g->made || x < 8 || x > g->w - 8) return 0;
    const Lane *l = lane_at(g, L);
    if (l->kind == ROAD) { for (int t = HOP / 2; t <= HOP / 2 + look; t += 3) if (sleigh_at(l, x, t, 6)) return 0; return 1; }
    if (l->kind == RIVER) return floe_at(l, x, HOP, -5) && floe_at(l, x + l->dir * l->speed * look / ONE, HOP + look, -3);
    return 1;
}
// How good it is this game (0144): cpu_form() (f, -2 to 2) makes each step about 1/8 fewer (or more) moments looking
// around, hops without looking and misjudged hops. The how-to's sharp players don't use it
static int think(const Cross *g, const Match *m, int p, int reckless, int sharp) {
    const Kid *q = &g->kid[p];
    int f = cpu_form(m, p); // the % below are compared as luck * 8 < % * (8 - f): with f = 0 just luck < %
    if (!alive(g, m, p) || q->hop || g->end) return 0;
    int every = sharp ? 8 : EVERY + (int)luck(m, p, 0) % 6, now = m->tick + (int)luck(m, p, 1) % 16, turn = now / every;
    if (now % every) return 0; // let go between hops
    if (!sharp && luck(m, p, turn + 7) % 100 * 8 < (uint32_t)(AROUND * (8 - f))) return 0; // looking around
    const Lane *l = lane_at(g, q->lane);
    int x = q->x / ONE, y = sy(g, q->lane), behind = y > 132, look = sharp ? 18 : 3 + (int)luck(m, p, turn + 3) % 5;
    int careless = reckless || (!sharp && luck(m, p, q->lane * 8 + q->x / ONE / 16 + 900) % 100 * 8 < (uint32_t)((behind ? CARELESS * 3 / 2 : CARELESS) * (8 - f)));
    int danger = (l->kind == ROAD && sleigh_at(l, x, 10, 4)) || (l->kind == RIVER && !floe_at(l, x + l->dir * l->speed * 16 / ONE, 16, -2));
    int can_up = sy(g, q->lane + 1) >= TOP_Y;
    if (can_up && !careless && lane_at(g, q->lane + 1)->kind != SNOW && sy(g, q->lane + 2) < TOP_Y && !danger) can_up = 0; // don't wait on a road or river at the top
    if (can_up && !sharp && lane_at(g, q->lane + 1)->kind != SNOW && luck(m, p, q->lane * 8 + 901) % 100 * 8 < (uint32_t)(MISJUDGE * (8 - f)) && !lane_ok(g, q->lane + 1, x, look))
        return BTN_UP; // misjudged it: hops right in front of a sleigh, or where there's no floe
    if (can_up && (careless || lane_ok(g, q->lane + 1, x, look)) && (behind || danger || reckless || sharp || luck(m, p, turn + 11) % 100 < 75)) return BTN_UP;
    if (danger) {
        if (y < 140 && lane_ok(g, q->lane - 1, x, look)) return BTN_DOWN;
        int away = l->kind == RIVER ? -l->dir : l->dir; // against the drift, or the way the sleigh comes from... away from it
        if (l->kind == ROAD) { for (int k = 0; k < l->count; k++) { int a = left_of(l, k, 0) + l->len / 2; if (abs(a - x) < 50) away = a < x ? 1 : -1; } }
        if (lane_ok(g, q->lane, x + away * LANE, 4)) return away > 0 ? BTN_RIGHT : BTN_LEFT;
        return 0;
    }
    if (can_up && l->kind != RIVER && luck(m, p, turn + 17) % 100 < (behind ? 70 : 40)) // blocked: a hop to the side, where the way up is clear
        for (int i = 0; i < 2; i++) {
            int s = (i ^ (int)(luck(m, p, turn + 19) & 1)) ? 1 : -1;
            if (lane_ok(g, q->lane, x + s * LANE, 8) && lane_ok(g, q->lane + 1, x + s * LANE, look + 10)) return s > 0 ? BTN_RIGHT : BTN_LEFT;
        }
    if (l->kind == SNOW && !behind) { // wait on its own part of the snow, not on top of someone
        int k = 0, n = 0;
        for (int o = 0; o < MAXP; o++) if (m->here[o]) { k += o < p; n++; }
        int home = g->w * (2 * k + 1) / (2 * (n ? n : 1)) + ((int)luck(m, p, turn / 8 + 13) % 33 - 16);
        if (abs(home - x) > 24 && lane_ok(g, q->lane, x + (home > x ? LANE : -LANE), 6)) return home > x ? BTN_RIGHT : BTN_LEFT;
    }
    return 0;
}
static int cpu(const void *state, const Match *m, int p) { return think(state, m, p, 0, 0); }
// 4 people play. Lines 0 and 1: everyone hops along with care. Line 2: seat 0 hops without looking and is knocked out
static int demo(const void *state, const Match *m, int p, int line) {
    const Cross *g = state;
    if (line < 0) return cpu(state, m, p);
    return think(g, m, p, line == 2 && p == 0, 1);
}

// The results page's fun line (0140): the closest call with a sleigh
static int fun(const void *state, const Match *m, char *t, int size) {
    const Cross *g = state;
    if (!g->close) return 0;
    if (g->close == 1) snprintf(t, size, "Closest call: %s, a hair!", names[m->who[g->close_who]]);
    else snprintf(t, size, "Closest call: %s, %d px!", names[m->who[g->close_who]], g->close - 1);
    return 1;
}

const GameDef game_crossing = { "Road Crossing", "One life: hop the farthest!", { "+: Hop. Don't fall behind!", "Dodge sleighs, ride ice floes", "Hit once and you're out!" },
                                10, 0, SONG_FLAPPY, GAME(Cross), start, step, draw, TEAMS_CAN, icon, demo, cpu, NULL,
                                .shows = SHOWS_NUMBER, .unit = "lanes", .unused = BTN_A | BTN_B,
                                .best = BEST_SHOWN, .fun = fun, // the best: your own lanes (m->shown, also in teams)
                                .own = "lanes", .add_up = 1, .team_goal = "Team's farthest one wins!" }; // .add_up: even teams, and the top of the results page shows
                                                                                       // m->score with "lanes": here the team's best, not a sum (0143)
