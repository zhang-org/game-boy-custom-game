// Road Crossing (endless, together): hop forward across snowy roads full of sleighs and icy rivers of floating ice floes,
// while the screen slowly moves forward. The points are the lanes the group got across (the furthest anyone hopped).
// - +: one hop (hold it to keep hopping). Sleighs knock you over. On a river you must stand on a floe: it carries you along.
//   Fall behind the bottom of the screen and you're knocked over too. People pass through each other.
// - Everyone shares the hearts (2 for each person, plus 2). Someone who's hit costs one and comes back after a moment
//   on the snow lane nearest below the one furthest ahead. With no hearts left a hit is out for good. Nobody left: the end.
//   Every 25 lanes (15 in Party Mode) the group gets a heart back. If someone is out, it brings them back instead: the
//   one who went out longest ago first (a queue, shown at the top with the next one ringed in yellow). Someone who hasn't pressed anything for 3 seconds
//   costs no heart while others still play (when nobody plays, it ends as before).
// - The screen waits 2 seconds, then moves slowly. When everyone is far ahead it hurries a little.
// - Gentle ramp (decision 0129): first single lanes of slow sleighs with big gaps, rivers from lane 8. Every 16 lanes (24 in Party
//   Mode) the groups can be one lane longer and things move a bit faster. Endless: it never stops getting faster, so it ends.
// - The road gets wider with more people (240, 304, 352, 400 pixels) and the camera follows you sideways. People out of
//   the picture show as a face at the edge.
// - Party Mode (not endless): Santa's house is 59 lanes ahead. Stars: halfway 1, the finish 2, the finish with at
//   least an eighth of the hearts left 3. When the first one is there, the rest have 10 seconds.
#include "../park.h"

enum { LANE = 16, RING = 32, MARGIN = 80, HOP = 8, AGAIN = 4, BACK = 80, SAFE_T = 60, WAIT_GO = 120, GOAL_LANE = 60, HOME_T = 600, IDLE_T = 180, MISJUDGE = 60 };
enum { BASE = 170, TOP_Y = 34, LOW_Y = 172, SPAWN_Y = 140, HURRY_Y = 104 }; // screen y of lane centers: lane 0 at the start, the highest and lowest you can hop to
enum { SNOW, ROAD, RIVER, GOAL };
enum { UP_, DOWN_, LEFT_, RIGHT_ };
enum { BY_SLEIGH = 1, BY_WATER, BY_BEHIND };
#define CAM_MAX ((GOAL_LANE * LANE - BASE + 50) * ONE) // Party Mode: the screen stops with the finish near the top

typedef struct { int8_t kind, dir; int16_t deco, speed, len, period, count; int32_t shift, loop; } Lane; // shift: in ONEs, 0 to loop
typedef struct {
    int32_t x, fx, tx;              // ONEs. fx, tx: where a hop started and ends
    int16_t lane, fl, tl, hop, way, cool, back, safe, gone, best; // hop: frames left; back: frames until they're back; gone: out (1, 2, ...: their place in the queue)
    int16_t hit_by, hit_x, hit_lane, idle; // idle: frames since they last pressed anything
    int32_t hit_at;
} Kid;
typedef struct {
    Lane lane[RING];
    Kid kid[MAXP];
    int32_t cam, made, front, hearts, full, w, left, kind, dir, done, cheer, last, outs, again; // outs: how many went out so far; again: who the last heart brought back (+1)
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

static void make(Cross *g, Match *m) { // the next lane
    int L = g->made++, lvl = L / (m->endless ? 16 : 24); // Party Mode: a longer, gentler way to the finish
    Lane *l = &g->lane[L & (RING - 1)];
    memset(l, 0, sizeof *l);
    l->deco = rnd(m, 1000);
    if (!m->endless && L >= GOAL_LANE) { l->kind = L == GOAL_LANE ? GOAL : SNOW; return; }
    if (L < 3) return;
    if (!g->left) {
        if (g->kind != SNOW) { g->kind = SNOW; return; } // a snow lane after every group
        g->kind = L < 8 ? ROAD : g->last == RIVER || rnd(m, 2) ? ROAD : RIVER; // never two rivers in a row
        if (L >= 8 && g->last == ROAD && rnd(m, 3)) g->kind = RIVER;
        g->last = g->kind;
        g->left = 1 + rnd(m, clampi(1 + lvl / 2 + (lvl > 0), 1, 4));
        g->dir = rnd(m, 2) ? 1 : -1;
    }
    g->left--;
    l->kind = g->kind;
    l->dir = g->dir = -g->dir; // next to each other they go opposite ways
    int gap;
    if (l->kind == ROAD) {
        l->speed = 56 + rnd(m, 32) + lvl * 12;
        l->len = lvl >= 1 && !rnd(m, 3) ? 40 : 30; // a sleigh, or a reindeer with a sleigh
        gap = (lvl * 8 < 72 ? 124 - lvl * 8 : 52) + rnd(m, 40);
    } else {
        l->speed = 44 + rnd(m, 24) + lvl * 7;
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
    g->full = g->hearts = 2 + 2 * n;
    g->front = 1;
    while (g->made <= top_lane(g) + 4) make(g, m);
    for (int p = 0; p < MAXP; p++) if (m->here[p]) {
        Kid *q = &g->kid[p];
        int x = n < 3 ? 120 + (k * 2 - n + 1) * 40 : g->w * (2 * k + 1) / (2 * n);
        q->x = clampi(x / 8 * 8, 16, g->w - 16) * ONE;
        q->lane = q->best = 1;
        k++;
    }
}

static void hit(Cross *g, Match *m, int p, int by) {
    Kid *q = &g->kid[p];
    q->hit_by = by; q->hit_x = q->x / ONE; q->hit_lane = q->lane; q->hit_at = m->tick; q->hop = 0;
    sfx(m, by == BY_WATER ? SFX_SPLASH : by == BY_SLEIGH ? SFX_CRASH : SFX_WHOOSH, EVERYONE);
    int others = 0; // someone else still playing
    for (int o = 0; o < MAXP; o++) if (o != p && m->here[o] && !g->kid[o].gone && g->kid[o].idle < IDLE_T) others = 1;
    if (q->idle >= IDLE_T && others) q->back = BACK; // not playing right now while others are: it costs the group nothing
    else if (g->hearts > 0) { g->hearts--; q->back = BACK; }
    else { q->gone = (int16_t)++g->outs; sfx(m, SFX_AWW, EVERYONE); }
}
static void comes_back(Cross *g, Match *m, int p) { // on the snow lane nearest below the one furthest ahead, with the group
    Kid *q = &g->kid[p];
    int L = -1, high = g->front < g->made - 1 ? g->front : g->made - 1;
    for (int i = high; i >= 0 && i > g->made - RING + 1; i--) {
        int k = lane_at(g, i)->kind;
        if (sy(g, i) > SPAWN_Y) break;
        if (sy(g, i) < TOP_Y) continue;
        if (k == SNOW || k == GOAL) { L = i; break; }
        if (L < 0 || i < L) L = -2 - i; // no snow lane: the lowest one, and safe for longer
    }
    if (L < -1) L = -2 - L;
    if (L < 0) L = clampi(high, 0, g->made - 1);
    q->safe = q->idle >= IDLE_T ? SAFE_T * 4 : lane_at(g, L)->kind == SNOW || lane_at(g, L)->kind == GOAL ? SAFE_T : SAFE_T * 3;
    q->lane = L; q->x = clampi(q->hit_x, 16, g->w - 16) * ONE; q->hop = 0; q->cool = 10; q->way = UP_;
    sfx(m, SFX_RESCUE, EVERYONE);
}
static int next_back(const Cross *g, const Match *m) { // who is out longest: the next one a heart brings back, or -1
    int best = -1;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->kid[p].gone && (best < 0 || g->kid[p].gone < g->kid[best].gone)) best = p;
    return best;
}
static void heart_back(Cross *g, Match *m) {
    int p = next_back(g, m);
    g->cheer = m->tick; g->again = p + 1;
    sfx(m, SFX_BELLS, EVERYONE);
    if (p < 0) { g->hearts++; return; }
    Kid *q = &g->kid[p]; // the heart brings them straight back, with the group
    q->gone = 0; q->back = 0; q->idle = 0;
    comes_back(g, m, p);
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
static int alive(const Cross *g, const Match *m, int p) { return m->here[p] && !g->kid[p].gone && !g->kid[p].back; }

static void step(void *state, Match *m) {
    Cross *g = state;
    int low = GH, everyone_home = 1, left = 0;
    for (int p = 0; p < MAXP; p++) if (alive(g, m, p) && sy(g, g->kid[p].lane) < low) low = sy(g, g->kid[p].lane);
    // the screen moves forward
    if (m->tick >= WAIT_GO && (m->endless || g->cam < CAM_MAX)) {
        int speed = 22 + 3 * (g->front / 16) + (g->front > 80 ? (g->front - 80) / 4 : 0);
        if (low < HURRY_Y) speed += 72; // everyone is far ahead: hurry up
        g->cam += speed;
        if (!m->endless && g->cam > CAM_MAX) g->cam = CAM_MAX;
    }
    while (g->made <= top_lane(g) + 4) make(g, m);
    for (int i = 0; i < RING; i++) { Lane *l = &g->lane[i]; if (l->speed) l->shift = (int32_t)wrap((int64_t)l->shift + l->dir * l->speed, (int64_t)l->loop * ONE); }
    // the people
    for (int p = 0; p < MAXP; p++) {
        Kid *q = &g->kid[p];
        if (!m->here[p] || q->gone) continue;
        left++;
        q->idle = m->held[p] ? 0 : q->idle < IDLE_T ? q->idle + 1 : IDLE_T;
        if (q->back) { if (--q->back == 0) comes_back(g, m, p); else { everyone_home = 0; continue; } }
        if (q->safe) q->safe--;
        if (q->hop) {
            q->hop--;
            q->x = q->fx + (q->tx - q->fx) * (HOP - q->hop) / HOP;
            if (q->hop == HOP / 2) q->lane = q->tl;
            if (!q->hop) q->cool = AGAIN;
        } else {
            if (q->cool) q->cool--;
            int b = m->pressed[p] & 15;
            if (!b && !q->cool) b = m->held[p] & 15;
            if (b) hop(g, m, p, b & BTN_UP ? UP_ : b & BTN_DOWN ? DOWN_ : b & BTN_LEFT ? LEFT_ : RIGHT_);
        }
        const Lane *l = lane_at(g, q->lane);
        if (!q->hop && l->kind == RIVER) q->x = clampi(q->x + l->dir * l->speed, 4 * ONE, (g->w - 4) * ONE); // the floe carries you
        int x = q->x / ONE;
        if (sy(g, q->lane) > LOW_Y + 6 && !q->hop) hit(g, m, p, BY_BEHIND);
        else if (!q->safe && l->kind == ROAD && sleigh_at(l, x, 0, 0)) hit(g, m, p, BY_SLEIGH);
        else if (!q->safe && l->kind == RIVER && !q->hop && !floe_at(l, x, 0, 4)) hit(g, m, p, BY_WATER);
        if (q->gone || q->back) { everyone_home = 0; continue; }
        if (q->lane > q->best && q->hop) q->best = q->lane; // only hops count, not coming back further up
        if (q->lane > g->front && q->hop) {
            g->front = q->lane;
            if (g->front % (m->endless ? 25 : 15) == 1 && g->front > 1 && (g->hearts < g->full || next_back(g, m) >= 0)) heart_back(g, m);
            else if (g->front % 10 == 1 && g->front > 1) sfx(m, SFX_POINT, EVERYONE);
        }
        if (q->lane < GOAL_LANE) everyone_home = 0;
    }
    if (m->endless) m->points = g->front - 1;
    else {
        int made_it = g->front >= GOAL_LANE;
        m->stars = made_it ? g->hearts * 8 >= g->full ? 3 : 2 : g->front * 2 >= GOAL_LANE;
        if (made_it && !g->done) { g->done = 1; sfx(m, SFX_CHEER, EVERYONE); }
        if (g->done && ++g->done > HOME_T) m->over = 1;
        if (made_it && everyone_home && g->done > 40) m->over = 1;
    }
    if (!left) m->over = 1;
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
static void draw_lane(const Cross *g, const Match *m, int L, int ox, int y) {
    const Lane *l = lane_at(g, L);
    int t = m->tick, wx0 = -ox;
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
    } else if (l->kind == GOAL) {
        for (int wx = wx0 - wx0 % 8 - 8; wx < wx0 + GW; wx += 8) { int red = (wx / 8 + L) & 1; rect(ox + wx, y - 8, 8, 8, red ? RGB(224, 48, 56) : RGB(248, 248, 248)); rect(ox + wx, y, 8, 8, red ? RGB(248, 248, 248) : RGB(224, 48, 56)); }
    } else {
        rect(0, y - 8, GW, 16, RGB(234, 240, 252));
        rect(0, y + 6, GW, 2, RGB(214, 222, 244));
        for (int wx = wx0 - wx0 % 22 - 22; wx < wx0 + GW; wx += 22) { unsigned h = hash(wx, L * 7 + 1); if (h % 3 == 0) rect(ox + wx + (int)(h >> 4) % 18, y - 6 + (int)(h >> 9) % 11, 1, 1, RGB(168, 192, 232)); }
        if (!m->endless && L > GOAL_LANE) for (int wx = 30; wx < g->w; wx += 60) if (L == GOAL_LANE + 2) { // Santa's house, behind the finish
            int x = ox + wx;
            rect(x - 9, y - 6, 18, 12, RGB(152, 88, 40)); rect(x - 2, y, 4, 6, RGB(80, 40, 16)); rect(x - 7, y - 4, 4, 3, RGB(248, 224, 48));
            for (int i = 0; i < 6; i++) rect(x - 11 + i * 2, y - 8 - i, 22 - i * 4, 2, RGB(232, 48, 48));
        }
    }
    (void)t;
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
    int fx = see < 0 ? g->w / 2 : g->kid[see].back ? g->kid[see].hit_x : g->kid[see].x / ONE;
    int ox = g->w > GW ? clampi(GW / 2 - fx, GW - g->w, 0) : 0, cam = g->cam / ONE;
    int lo = (BASE + cam - GH - 8) / LANE, hi = (BASE + cam + 16) / LANE;
    if (lo < 0) lo = 0;
    if (lo < g->made - RING + 1) lo = g->made - RING + 1;
    if (hi > g->made - 1) hi = g->made - 1;
    fill(RGB(234, 240, 252));
    for (int L = lo; L <= hi; L++) draw_lane(g, m, L, ox, sy(g, L));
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
            if (!m->here[p] || q->gone || q->back || q->lane != L || (pass != (p == me))) continue;
            if (q->safe && m->tick / 4 & 1 && p != me) continue;
            int x = ox + q->x / ONE, fy = kid_y(g, q), home = !m->endless && q->lane >= GOAL_LANE && !q->hop;
            int f = home ? MINI_CHEER : (q->way == UP_ ? MINI_UP : q->way == DOWN_ ? MINI_DOWN : MINI_SIDE) + (q->hop ? 1 : 0);
            if (q->safe && m->tick / 4 & 1) { sprite_flat(&art_mini[m->who[p]], f, x, fy - 5, q->way == LEFT_, RGB(248, 248, 248)); continue; }
            mini(m, p, f, x, fy - 5, q->way == LEFT_, me);
        }
    }
    // who was hit: a splash, a crash or a puff, then their ghost waits to come back
    for (int p = 0; p < MAXP; p++) {
        const Kid *q = &g->kid[p];
        int since = m->tick - q->hit_at, x = ox + q->hit_x, y = sy(g, q->hit_lane);
        if (!m->here[p] || !q->hit_by || since > BACK || (!q->back && !q->gone && since > 24)) continue;
        if (since < 24) {
            if (q->hit_by == BY_WATER) sprite(&art_splat, clampi(since / 8, 0, 2), x, y - 4, 0);
            else if (q->hit_by == BY_SLEIGH) { sprite(&art_mini[m->who[p]], MINI_HIT, x, y - 5, since / 6 & 1); sprite(&art_stars, since / 6 % 3, x, y - 16, 0); }
            else sprite(&art_puff, clampi(since / 8, 0, 2), x, clampi(y - 4, 0, GH - 4), 0);
        } else if (q->back) { // their face in a bubble floats up
            int by = clampi(y - 6 - (since - 24) / 3, 28, GH - 10);
            ellipse(x, by, 9, 9, RGB(248, 248, 248)); ellipse(x, by, 8, 8, color_of(m, p));
            Sheet head = art_mini[m->who[p]];
            head.h = 11;
            sprite(&head, 0, x, by, 0);
        }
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
    if (m->tick >= WAIT_GO && (m->endless || g->cam < CAM_MAX)) { int k = m->tick / 6 % 6; shade(0, GH - 6, GW, 6, RGB(232, 48, 56), 6 + (k < 3 ? k : 6 - k) * 3); }
    // the top: hearts and lanes
    rect(0, 0, GW, 16, RGB(24, 36, 80)); rect(0, 16, GW, 1, RGB(12, 18, 48));
    int bob = m->tick - g->cheer < 60 && g->cheer;
    if (g->hearts) sprite(&art_heart, bob ? m->tick / 6 & 1 : 0, 10, 8, 0); else sprite_flat(&art_heart, 0, 10, 8, 0, RGB(64, 76, 120));
    snprintf(t, sizeof t, "x %d", (int)g->hearts);
    text_at(20, 8, t, g->hearts ? WHITE : RED);
    int k = 0, nb = next_back(g, m), many = 0;
    for (int p = 0; p < MAXP; p++) many += m->here[p] && (g->kid[p].back || g->kid[p].gone);
    int step = many > 7 ? 10 : 12; // 9 faces still end before the lanes
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->kid[p].back && !g->kid[p].gone) { // who is waiting to come back
        int x = 62 + k++ * step;
        disc(x, 8, 5, 5, color_of(m, p));
        Sheet head = art_mini[m->who[p]]; head.h = 9; sprite(&head, 0, x, 7, 0);
    }
    for (int i = 1; i <= g->outs; i++) for (int p = 0; p < MAXP; p++) if (m->here[p] && g->kid[p].gone == i) { // then who is out, the next one back first
        int x = 62 + k++ * step + (nb >= 0 && p != nb) * 3;
        if (p == nb) disc(x, 8, 7, 7, RGB(248, 224, 48)); // the next one a heart brings back
        disc(x, 8, 5, 5, RGB(64, 76, 120));
        Sheet head = art_mini[m->who[p]]; head.h = 9; sprite(&head, 0, x, 7, 0);
    }
    if (m->endless) snprintf(t, sizeof t, "Lanes %d", (int)g->front - 1); else snprintf(t, sizeof t, "Lanes %d/%d", (int)g->front - 1 < GOAL_LANE - 1 ? (int)g->front - 1 : GOAL_LANE - 1, GOAL_LANE - 1);
    text_at(236 - text_width(t), 8, t, WHITE);
    const char *say = NULL;
    if (m->tick < WAIT_GO + 30) say = "Hop forward together!";
    else if (bob && g->again && m->here[g->again - 1]) { snprintf(t, sizeof t, "%s is back!", names[m->who[g->again - 1]]); say = t; }
    else if (bob) say = "A heart back!";
    else if (!g->hearts && m->tick / 20 & 1) say = "No hearts left!";
    else if (!m->endless && g->done) { snprintf(t, sizeof t, "Get to Santa's house! %d", (HOME_T - g->done) / 60 + 1); say = t; }
    if (say) { int w = text_width(say) + 12; rect(120 - w / 2, 19, w, 15, RGB(24, 36, 80)); text(120, 26, say, g->hearts || bob ? YELLOW : RED); }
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

// ---- the CPU players (weak, decision 0129): slow to decide, often look around, look only a short way ahead, now and
//      then hop without looking, and on many lanes they misjudge the moment and hop right into a sleigh or the water
static uint32_t luck(const Match *m, int p, int k) { uint32_t h = ((uint32_t)m->luck ^ (uint32_t)k * 2246822519u) + (uint32_t)(p + 1) * 2654435761u; h = (h ^ h >> 15) * 3266489917u; return (h ^ h >> 13) & 0xFFFF; }
static int lane_ok(const Cross *g, int L, int x, int look) { // can you stand there from the middle of a hop until look frames later?
    if (L < 0 || L >= g->made || x < 8 || x > g->w - 8) return 0;
    const Lane *l = lane_at(g, L);
    if (l->kind == ROAD) { for (int t = HOP / 2; t <= HOP / 2 + look; t += 3) if (sleigh_at(l, x, t, 6)) return 0; return 1; }
    if (l->kind == RIVER) return floe_at(l, x, HOP, -5) && floe_at(l, x + l->dir * l->speed * look / ONE, HOP + look, -3);
    return 1;
}
static int think(const Cross *g, const Match *m, int p, int reckless, int sharp) {
    const Kid *q = &g->kid[p];
    if (!m->here[p] || q->gone || q->back || q->hop) return 0;
    int every = sharp ? 8 : 14 + (int)luck(m, p, 0) % 10, now = m->tick + (int)luck(m, p, 1) % 16, turn = now / every;
    if (now % every) return 0; // let go between hops
    if (!sharp && luck(m, p, turn + 7) % 100 < 40) return 0; // looking around
    const Lane *l = lane_at(g, q->lane);
    int x = q->x / ONE, y = sy(g, q->lane), behind = y > 132, look = sharp ? 18 : 3 + (int)luck(m, p, turn + 3) % 5;
    int careless = reckless || (!sharp && luck(m, p, q->lane * 8 + q->x / ONE / 16 + 900) % 100 < (behind ? 16 : 10));
    int danger = (l->kind == ROAD && sleigh_at(l, x, 10, 4)) || (l->kind == RIVER && !floe_at(l, x + l->dir * l->speed * 16 / ONE, 16, -2));
    int can_up = sy(g, q->lane + 1) >= TOP_Y && (!m->endless ? q->lane < GOAL_LANE + 1 : 1);
    if (can_up && !careless && lane_at(g, q->lane + 1)->kind != SNOW && sy(g, q->lane + 2) < TOP_Y && !danger) can_up = 0; // don't wait on a road or river at the top
    if (can_up && !sharp && lane_at(g, q->lane + 1)->kind != SNOW && luck(m, p, q->lane * 8 + 901) % 100 < MISJUDGE && !lane_ok(g, q->lane + 1, x, look))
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
// 4 people play. Lines 0 and 1: everyone hops along with care. Line 2: seat 0 hops without looking, gets knocked over and comes back
static int demo(const void *state, const Match *m, int p, int line) {
    const Cross *g = state;
    if (line < 0) return cpu(state, m, p);
    return think(g, m, p, line == 2 && p == 0 && g->kid[0].safe == 0, 1);
}

static const Endless forever = { "Cross lanes together!", { NULL }, "lanes", 1, 1 };
const GameDef game_crossing = { "Road Crossing", "Cross lanes together!", { "+: Hop. Don't fall behind!", "Dodge sleighs, ride ice floes", "Hit? You lose a shared heart" },
                                10, 1, SONG_FLAPPY, GAME(Cross), start, step, draw, TEAMS_NO, icon, demo, cpu, &forever, .unused = BTN_A | BTN_B };
