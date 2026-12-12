// Gingerbread Race (versus, decision 0132; teams, 0142): Christmas Park's Gingerbread Jump (gba/src/games/climb.cpp) as a race.
// - Everyone bounces up the same tower inside the gingerbread house (the platforms come from the match's seed). You bounce
//   by yourself; Left/Right steers, and off one side of the tower you come back on the other.
// - Platforms: candy-cane bars, candy trains that move to and fro, jack-in-the-boxes (a big jump) and cracked cookies.
//   A cookie breaks for everyone once anyone jumps off it. Cookies are never needed: the "chain" of bars and trains always
//   has a next one at most MAX_GAP higher and close enough round the sides to steer to, and spare bars catch missed jumps.
// - Climbers pass through each other. Nobody dies: miss and you fall onto whatever is below (the whole tower stays), at
//   worst back to the gingerbread floor at the start.
// - One minute. Your height is the last platform you bounced on, so where you stand when time runs out counts (Adam, 0134); the highest one wins (the same height: who got
//   there first). The results list everyone's height in metres (2 m every 15 pixels, as in Christmas Park).
// - Each Miyoo's camera follows its own climber (the camera is in the state for everyone, the picture only reads it).
//   The others are drawn where they are; above or below your screen they show as a face with an arrow at the edge.
// - In teams (0142, .add_up): everyone's height in metres adds up for their team (the room evens the teams with CPUs), the
//   highest total wins (the same: a tie). The left panel shows both teams' metres under your place.
#include "../park.h"

enum { FW = 144, X0 = 48 };                  // the tower is 144 px wide, drawn from screen x 48, side panels around it
enum { LAST = 3600, MAXPL = 480 };           // one minute; the most platforms (a perfect bot's minute uses about 290)
// The feel of Christmas Park's Normal bounce, in ONEs a frame: a bounce lifts you 68 px and takes about a second
enum { GRAV = 37, BOUNCE = 1139, SPRING = 1594, MAXFALL = 1239, MAXVX = 538, ACCEL = 97, FRICTION = 67 };
enum { HALF = 12, FOOT = 6, LID = 9, BOX = 5 }; // a platform's surface is 24 wide; a jack-in-the-box's lid is 9 px above its bar
enum { MAX_GAP = 40, SPRING_GAP = 35 };     // the chain: the next bar or train is never higher than this
enum { FEET_Y = 128, LOOK = 30 };            // the camera: the height cam is drawn at screen y 128; it settles with your last bar 30 px lower
enum { SHELF, SPRINGY, MOVER, COOKIE };
#ifndef CPU_BEST // CPUs (tuned with build/climb-bots/diag.c: about 295 m in a minute. A casual bot that sees
                 // everything 12 frames late gets about 270 m, one that watches its own climber but is slow and off gets about 345 m)
enum { CPU_REACH = 45, CPU_BEST = 25, CPU_IDLE = 30, CPU_SLOW = 18, CPU_ERR = 9, CPU_MISS = 14 }; // %: reach px, highest bar, same bar again; frames before steering; px off, % right past
#endif

typedef struct { int16_t x, y, at, sub; uint8_t kind, look; } Plat; // x: the middle (a train: where it is at tick 0). y: the surface's height.
                                                                       // at: cookie broken / box popped at tick at-1 (0: not yet). sub: box x offset, or train speed (ONEs a frame, + or -)
typedef struct {
    int32_t x, h, vx, vy;    // x 0 to FW*ONE round the tower, h: the feet's height (up), in ONEs
    int32_t cam;             // the height drawn at FEET_Y on this person's Miyoo
    int32_t land, land_at;   // pixels: the last surface; the tick they got to its height
    int16_t on, hops, face, boing; // on: the platform bounced from (-1: the floor); hops: bounces so far; boing: the tick of the last spring + 1
    int32_t hop_at;          // the tick of the last bounce
} Climber;
typedef struct {
    Plat pl[MAXPL];
    int32_t n, gen_y, gen_x; // platforms made, and the chain's top
    Climber c[MAXP];
    int32_t fall, fall_who;  // the biggest drop from one landing to the next (pixels) and whose, for the results page (0140; only counted)
} Climb;

static int metres(int px) { return px * 2 / 15; }
static int wrapx(int x) { x %= FW * ONE; return x < 0 ? x + FW * ONE : x; }
static int wdx(int a, int b) { int d = wrapx(b - a); return d > FW * ONE / 2 ? d - FW * ONE : d; } // from a to b, the short way round
static int pl_x(const Plat *p, int tick) { // in ONEs. A train goes to and fro between the tower's walls
    if (p->kind != MOVER) return p->x * ONE;
    int lo = HALF + 1, span = (FW - 2 * HALF - 2) * ONE;
    int64_t u = ((int64_t)(p->x - lo) * ONE + (int64_t)p->sub * tick) % (2 * (int64_t)span);
    if (u < 0) u += 2 * (int64_t)span;
    return lo * ONE + (int)(u < span ? u : 2 * span - u);
}
static int broken(const Plat *p, int tick) { return p->kind == COOKIE && p->at && p->at <= tick; } // broken before this frame

// ---- the tower (like Christmas Park's, with a faster ramp: a minute is a short climb)
static int gap_min(int m) { return clampi(12 + m * 4 / 100, 0, 26); }
static int gap_max(int m) { return clampi(21 + m * 5 / 100, 0, 36); }
static int mover_pct(int m) { return m < 20 ? 0 : clampi(12 + (m - 20) / 8, 0, 40); }
static int cookie_pct(int m) { return m < 12 ? 0 : clampi(18 + (m - 12) / 10, 0, 32); }
static int spare_pct(int m) { return m < 100 ? 60 : clampi(60 - (m - 100) / 6, 25, 60); }
static int range(Match *m, int lo, int hi) { return lo + rnd(m, hi - lo + 1); }
static int add(Climb *g, int kind, int x, int y, int sub, int look) {
    if (g->n >= MAXPL) return 0;
    g->pl[g->n++] = (Plat){ (int16_t)x, (int16_t)y, 0, (int16_t)sub, (uint8_t)kind, (uint8_t)look };
    return 1;
}
static int pick_x(Match *m, int from, int gap) { // after a big gap not too far round from the last one, so there's time to steer there
    int reach = gap <= 26 ? FW / 2 : FW / 2 - (gap - 26) * 3;
    for (int tries = 0; tries < 8; tries++) {
        int x = range(m, HALF + 1, FW - HALF - 1);
        if (abs(wdx(from * ONE, x * ONE)) <= reach * ONE) return x;
    }
    return clampi(from, HALF + 1, FW - HALF - 1);
}
static int away_x(Match *m, int a, int b) { // a spare's x, clear of the bars at a and b
    int best = HALF + 1, room = -999;
    for (int tries = 0; tries < 10 && room < 4; tries++) {
        int x = range(m, HALF + 1, FW - HALF - 1), r = (abs(wdx(a * ONE, x * ONE)) < abs(wdx(b * ONE, x * ONE)) ? abs(wdx(a * ONE, x * ONE)) : abs(wdx(b * ONE, x * ONE))) / ONE - 2 * HALF;
        if (r > room) room = r, best = x;
    }
    return best;
}
static void chain_step(Climb *g, Match *m) {
    int mm = metres(g->gen_y), kind = rnd(m, 100) < mover_pct(mm) ? MOVER : SHELF;
    int spring = kind == SHELF && mm >= 6 && rnd(m, 100) < 8;
    int gap = range(m, gap_min(mm), gap_max(mm));
    if (spring && gap > SPRING_GAP) gap = SPRING_GAP;
    int y = g->gen_y + gap, x = pick_x(m, g->gen_x, gap);
    // between the last bar and this one: now and then a spare bar (it catches a missed jump) or a cracked cookie
    if (gap >= 18 && g->gen_y > 0) {
        int sy = g->gen_y + gap / 2 + range(m, -3, 3), sx = away_x(m, g->gen_x, x);
        if (rnd(m, 100) < cookie_pct(mm)) add(g, COOKIE, sx, sy, 0, 0);
        else if (rnd(m, 100) < spare_pct(mm)) add(g, SHELF, sx, sy, 0, 0);
    }
    int speed = (90 + mm * 256 / 1400) * (rnd(m, 2) ? 1 : -1);
    if (add(g, spring ? SPRINGY : kind, x, y, spring ? range(m, -6, 6) : kind == MOVER ? speed : 0, rnd(m, 2))) {
        g->gen_y = y;
        g->gen_x = kind == MOVER ? pl_x(&g->pl[g->n - 1], m->tick) / ONE : x; // (roughly: it moves on)
    }
}
static void build(Climb *g, Match *m) {
    int top = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->c[p].h / ONE > top) top = g->c[p].h / ONE;
    while (g->gen_y < top + 320 && g->n < MAXPL - 2) chain_step(g, m);
}

static void start(void *state, Match *m) {
    Climb *g = state;
    int n = count_here(m), k = 0;
    g->gen_x = FW / 2;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) {
        Climber *c = &g->c[p];
        c->x = (FW * (2 * k + 1) / (2 * n)) * ONE;
        c->h = ONE; // just over the floor: the first bounce comes at once
        c->cam = LOOK * ONE;
        c->on = -1;
        c->face = k++ * 2 < n ? 1 : -1;
    }
    build(g, m);
}

static void bounce(Climb *g, Match *m, int p, int i, int top, int big) {
    Climber *c = &g->c[p];
    c->h = top * ONE;
    c->vy = big ? SPRING : BOUNCE;
    int was = c->land;
    c->land = i >= 0 ? g->pl[i].y : 0;
    if (c->land != was) c->land_at = m->tick;
    if (was - c->land > g->fall) { g->fall = was - c->land; g->fall_who = p; }
    c->on = (int16_t)i;
    c->hops++;
    c->hop_at = m->tick;
    if (big) { c->boing = (int16_t)(m->tick + 1); g->pl[i].at = (int16_t)(m->tick + 1); sfx(m, SFX_JUMP, p); }
    else sfx(m, SFX_BOUNCE, p);
    if (i >= 0 && g->pl[i].kind == COOKIE && !g->pl[i].at) { g->pl[i].at = (int16_t)(m->tick + 1); sfx(m, SFX_CRUMBLE, p); } // breaks for everyone
}

static void step(void *state, Match *m) {
    Climb *g = state;
    build(g, m);
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        Climber *c = &g->c[p];
        // steering: quick to start, quicker still to turn round; it eases off when you let go
        int b = m->held[p], dir = !!(b & BTN_RIGHT) - !!(b & BTN_LEFT);
        if (dir) {
            int turning = (c->vx > 0 && dir < 0) || (c->vx < 0 && dir > 0);
            c->vx = clampi(c->vx + (turning ? 2 * ACCEL : ACCEL) * dir, -MAXVX, MAXVX);
            c->face = (int16_t)dir;
        } else c->vx = c->vx > 0 ? (c->vx > FRICTION ? c->vx - FRICTION : 0) : (c->vx < -FRICTION ? c->vx + FRICTION : 0);
        c->x = wrapx(c->x + c->vx);
        int prev = c->h;
        c->vy = c->vy - GRAV < -MAXFALL ? -MAXFALL : c->vy - GRAV;
        c->h += c->vy;
        if (c->vy >= 0) continue;
        // landing: falling through a surface from above. The highest one crossed this frame
        if (prev >= 0 && c->h <= 0) { bounce(g, m, p, -1, 0, 0); continue; }
        int hit = -1, top = -1, big = 0;
        for (int i = 0; i < g->n; i++) {
            const Plat *q = &g->pl[i];
            if (q->y * ONE > prev + LID * ONE || q->y * ONE + LID * ONE < c->h - ONE || broken(q, m->tick)) continue; // (quickly: far away)
            int x = pl_x(q, m->tick);
            if (q->kind == SPRINGY && prev >= (q->y + LID) * ONE && c->h <= (q->y + LID) * ONE && abs(wdx(x + q->sub * ONE, c->x)) <= (BOX + FOOT) * ONE && q->y + LID > top) { hit = i; top = q->y + LID; big = 1; }
            else if (prev >= q->y * ONE && c->h <= q->y * ONE && abs(wdx(x, c->x)) <= (HALF + FOOT) * ONE && q->y > top) { hit = i; top = q->y; big = 0; }
        }
        if (hit >= 0) bounce(g, m, p, hit, top, big);
    }
    // the cameras: each settles with its climber's last bar low on the screen, and keeps the climber in the picture
    for (int p = 0; p < MAXP; p++) {
        Climber *c = &g->c[p];
        if (!m->here[p]) continue;
        int target = (c->land + LOOK) * ONE;
        c->cam += (target - c->cam) / 8;
        if (c->h - c->cam > (FEET_Y - 26) * ONE) c->cam = c->h - (FEET_Y - 26) * ONE;
        if (c->cam - c->h > 38 * ONE) c->cam = c->h + 38 * ONE;
        if (c->cam < LOOK * ONE) c->cam = LOOK * ONE;
    }
    // the places: who stands highest now (the last surface they bounced on), then who got to that height first. Right at all times,
    // so the height when time runs out wins (Adam, 2026-12-10): a fall at the end costs you
    for (int p = 0; p < MAXP; p++) {
        const Climber *c = &g->c[p];
        m->score[p] = c->land * 4096 + 4095 - clampi(c->land_at, 0, 4095);
        m->shown[p] = metres(c->land);
        if (m->teams) m->own[p] = metres(c->land); // your own metres; the team's added up below (0142)
    }
    team_sum(m);
    if (m->tick >= LAST - 300 && m->tick < LAST && m->tick % 60 == 0) sfx(m, SFX_TICK, EVERYONE); // the last 5 seconds
    if (m->tick >= LAST) { m->over = 1; sfx(m, SFX_WHISTLE, EVERYONE); }
}

// ---- the picture
static int screen_y(int cam, int h) { return FEET_Y - (h - cam) / ONE; } // h in ONEs
static void draw_plat(const Plat *q, int sx, int sy, int tick) {
    if (q->kind == COOKIE) {
        int since = q->at ? tick - (q->at - 1) : -1;
        if (since < 0) { sprite(&art_platforms, 2, sx, sy + 4, 0); return; }
        int drop = since > 9 ? (since - 9) * (since - 8) / 16 : 0;
        if (since <= 3) sprite(&art_platforms, 3, sx, sy + 4, 0);
        else if (since <= 9) sprite(&art_platforms, 5, sx, sy + 4, 0);
        else if (since <= 27) sprite(&art_platforms, 4, sx, sy + 4 + drop, 0);
        else if (since <= 44) sprite(&art_platforms, 6, sx, sy + 4 + drop, 0);
        return;
    }
    if (q->kind == MOVER) { sprite(&art_platforms, (q->look ? 9 : 7) + (tick / 8 & 1), sx, sy + 4, q->sub < 0); return; }
    sprite(&art_platforms, 0, sx, sy + 4, 0);
    if (q->kind == SPRINGY) {
        int popped = q->at && tick - (q->at - 1) < 40;
        if (popped) sprite(&art_spring, 2, sx + q->sub, sy - 24, 0);
        sprite(&art_spring, popped ? 3 : 1, sx + q->sub, sy - 8, 0);
    }
}
static void climber(const Climb *g, const Match *m, int p, int sx, int sy, int me) {
    const Climber *c = &g->c[p];
    int sprung = c->boing && m->tick - (c->boing - 1) < 40;
    int f = sprung ? MINI_CHEER : c->vx ? MINI_SIDE + (c->vy > 0 ? 1 : 2) : c->vy > 0 ? MINI_DOWN + 1 : MINI_DOWN;
    mini(m, p, f, sx, sy - 7, c->face < 0, me);
}
static void head(const Match *m, int p, int x, int y, int me) {
    if (p == me) disc(x, y, 7, 7, WHITE);
    disc(x, y, 6, 6, RGB(32, 24, 40)); disc(x, y, 5, 5, color_of(m, p));
    Sheet face = art_mini[m->who[p]];
    face.h = 9;
    sprite(&face, 0, x, y - 1, 0);
}
static void stripe(int x, int scroll) { // a candy-cane edge, 4 wide
    for (int y = 0; y < GH; y++) rect(x, y, 4, 1, ((y + scroll) / 3 & 1) ? RGB(224, 48, 56) : RGB(248, 244, 240));
}
static void panel(int x, int w) {
    rect(x, 0, w, GH, RGB(60, 34, 26));
    for (int k = x + 5; k < x + w; k += 9) rect(k, 0, 1, GH, RGB(48, 26, 20));
}
static int height(const Climb *g, int p) { return g->c[p].land * 4096 + 4095 - clampi(g->c[p].land_at, 0, 4095); } // the versus score (in teams m->score is the team's)
static int ranked(const Climb *g, const Match *m, int p, int share) { // how many are higher (share: the same height is the same place; else the lower seat is first)
    int k = 0;
    for (int q = 0; q < MAXP; q++) k += m->here[q] && (height(g, q) > height(g, p) || (!share && height(g, q) == height(g, p) && q < p));
    return k;
}
static void draw(const void *state, const Match *m, int me) {
    const Climb *g = state;
    char t[40];
    if (me >= 0 && !m->here[me]) me = -1;
    int see = me;
    if (see < 0) for (int p = 0; p < MAXP; p++) if (m->here[p] && (see < 0 || g->c[p].land > g->c[see].land)) see = p; // watching: the leader
    int cam = see >= 0 ? g->c[see].cam : LOOK * ONE;
    backdrop(&art_shop, -X0 + 8, -(cam / ONE) / 2 - FEET_Y);
    // the gingerbread floor at the start
    int fy = screen_y(cam, 0);
    if (fy < GH + 8) {
        for (int k = 0; k < 5; k++) sprite(&art_platforms, 11, X0 + 16 + k * 32, fy + 4, 0);
        if (fy + 12 < GH) rect(X0, fy + 12, FW, GH - fy - 12, RGB(120, 64, 32));
    }
    // the platforms
    for (int i = 0; i < g->n; i++) {
        const Plat *q = &g->pl[i];
        int sy = screen_y(cam, q->y * ONE);
        if (sy < -36 || sy > GH + 60) continue;
        int sx = X0 + pl_x(q, m->tick) / ONE;
        draw_plat(q, sx, sy, m->tick);
        if (sx < X0 + 24) draw_plat(q, sx + FW, sy, m->tick);
        if (sx > X0 + FW - 24) draw_plat(q, sx - FW, sy, m->tick);
    }
    // the climbers, yours last (on top)
    for (int pass = 0; pass < 2; pass++) for (int p = 0; p < MAXP; p++) {
        if (!m->here[p] || (pass == 1) != (p == see)) continue;
        int sx = X0 + g->c[p].x / ONE, sy = screen_y(cam, g->c[p].h);
        if (sy < -10 || sy > GH + 20) continue;
        climber(g, m, p, sx, sy, me);
        if (sx < X0 + 10) climber(g, m, p, sx + FW, sy, me);
        if (sx > X0 + FW - 10) climber(g, m, p, sx - FW, sy, me);
    }
    // the others above or below your screen: a face and an arrow at the edge, the closest in front
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p] || p == see) continue;
        int sy = screen_y(cam, g->c[p].h), up = sy < -2, x = X0 + clampi(g->c[p].x / ONE, 8, FW - 8);
        if (!up && sy < GH + 14) continue;
        int y = up ? 25 : GH - 9;
        for (int k = 0; k < 4; k++) rect(x - 3 + k, up ? y - 10 - k : y + 7 + k, 7 - 2 * k, 1, color_of(m, p)); // the arrow
        head(m, p, x, y, -1);
    }
    // the side panels, over anything that went past the walls
    panel(0, X0 - 4); panel(X0 + FW + 4, GW - X0 - FW - 4);
    stripe(X0 - 4, -(cam / ONE)); stripe(X0 + FW, -(cam / ONE));
    // left: the time and you
    int left = (LAST - m->tick + 59) / 60;
    if (left < 0) left = 0;
    text(22, 10, "Time", WHITE);
    snprintf(t, sizeof t, "%d", left);
    text_big(22, 36, t, left <= 5 ? RED : left <= 10 ? YELLOW : WHITE, 2);
    if (see >= 0) {
        text(22, 64, see == me ? "You" : names[m->who[see]], YELLOW);
        snprintf(t, sizeof t, "%d m", metres(g->c[see].land));
        text(22, 80, t, WHITE);
        int k = ranked(g, m, see, 1) + 1;
        snprintf(t, sizeof t, "%d%s", k, k == 1 ? "st" : k == 2 ? "nd" : k == 3 ? "rd" : "th");
        text_big(22, 114, t, k == 1 ? YELLOW : WHITE, k >= 10 ? 1 : 2); // "10th" twice as big is wider than the 44-pixel panel
    }
    if (m->teams) for (int b = 0; b < 2; b++) { // the teams' metres added up: red, then blue; yours with a white edge
        int total = 0, y = 140 + b * 18;
        for (int p = 0; p < MAXP; p++) if (m->team[p] == b) total += metres(g->c[p].land);
        if (me >= 0 && m->team[me] == b) rect(1, y - 1, 42, 16, RGB(248, 248, 248));
        rect(2, y, 40, 14, b ? RGB(56, 112, 232) : RGB(224, 56, 56));
        snprintf(t, sizeof t, "%d", total);
        text(22, y + 7, t, WHITE);
    }
    // right: everyone, the highest first
    int n = count_here(m), row = n > 8 ? 17 : 20;
    for (int k = 0; k < MAXP; k++) for (int p = 0; p < MAXP; p++) {
        if (!m->here[p] || ranked(g, m, p, 0) != k) continue;
        int y = 11 + k * row;
        head(m, p, X0 + FW + 14, y, me);
        snprintf(t, sizeof t, "%d", metres(g->c[p].land));
        text_at(X0 + FW + 22, y + 1, t, p == me ? YELLOW : WHITE);
    }
    // words in the middle
    const char *say = NULL;
    if (m->tick < 150) say = m->teams ? "Climb for your team!" : "Climb the highest!";
    else if (m->tick >= LAST - 600 && m->tick < LAST - 480) say = "10 seconds left!";
    if (say) { int w = text_width(say) + 12; rect(X0 + FW / 2 - w / 2, 40, w, 15, RGB(60, 34, 26)); text(X0 + FW / 2, 47, say, YELLOW); }
}

// ---- the game picker and the how-to
static void icon(int x, int y, int tick) { // someone bounces from bar to bar inside the gingerbread house
    rect(x, y, 48, 32, RGB(104, 56, 32));
    rect(x + 14, y, 1, 32, RGB(88, 44, 24)); rect(x + 34, y, 1, 32, RGB(88, 44, 24));
    static const char *const bar[3] = { "RRwwRRwwRRwwRRww", "wRRwwRRwwRRwwRRw", "kkkkkkkkkkkkkkkk" };
    art(bar, 3, x + 12, y + 29, 0);
    art(bar, 3, x + 36, y + 18, 0);
    int t = tick % 120, a = t < 60 ? t : 120 - t, hop = t % 60;  // over to the high bar, then back down
    int bx = x + 12 + a * 24 / 60, low = y + 28, high = y + 17;
    int fy = (t < 60 ? low + (high - low) * hop / 60 : high + (low - high) * hop / 60) - hop * (60 - hop) / 150;
    sprite(&art_mini[CHERRY], MINI_SIDE + 1, bx, fy - 8, t >= 60);
}

// ---- the CPU players (weak, decision 0132): they don't always look for the highest bar they can reach, start steering a
//      little late, aim a bit off (now and then right past the bar), and some bounces just stay where they are
typedef struct { int reach, best, idle, slow, err, miss, likes; } Way;
static uint32_t luck(const Match *m, int p, int k) { uint32_t h = ((uint32_t)m->luck ^ (uint32_t)k * 2246822519u) + (uint32_t)(p + 1) * 2654435761u; h = (h ^ h >> 15) * 3266489917u; return (h ^ h >> 13) & 0xFFFF; }
static int think(const Climb *g, const Match *m, int p, Way w) {
    const Climber *c = &g->c[p];
    if (!m->here[p] || m->tick - c->hop_at < w.slow + (int)luck(m, p, c->hops * 4) % (w.slow + 1)) return 0; // looking where to go
    int64_t peak = c->vy > 0 ? c->h + (int64_t)c->vy * c->vy / (2 * GRAV) : c->h; // the top of this bounce
    int lo = (c->land + 6) * ONE, hi = (int)(peak < (int64_t)(c->land + w.reach) * ONE ? peak : (int64_t)(c->land + w.reach) * ONE) - 4 * ONE;
    int stay = luck(m, p, c->hops * 4 + 1) % 100 < (unsigned)w.idle, highest = luck(m, p, c->hops * 4 + 2) % 100 < (unsigned)w.best;
    int target = -1, tx = c->x, score = -(1 << 30);
    for (int i = 0; i < g->n && !stay; i++) {
        const Plat *q = &g->pl[i];
        int y = q->y * ONE;
        if (y <= lo || y > hi || broken(q, m->tick)) continue;
        int x = pl_x(q, m->tick), d = abs(wdx(c->x, x));
        if (d > 76 * ONE) continue;
        int s = (highest ? y : -d) + (w.likes >= 0 && q->kind == w.likes ? 1 << 24 : 0);
        if (s > score) score = s, target = i, tx = x + (q->kind == SPRINGY && w.likes == SPRINGY ? q->sub * ONE : 0);
    }
    if (stay && c->on >= 0 && !broken(&g->pl[c->on], m->tick) && c->h + 4 * ONE >= g->pl[c->on].y * ONE) tx = pl_x(&g->pl[c->on], m->tick); // this bounce: the same bar again
    else if (target < 0) { // stay on the bar you bounced from, or find something below to land on
        int best = -1;
        for (int i = 0; i < g->n; i++) {
            const Plat *q = &g->pl[i];
            if (broken(q, m->tick) || q->y * ONE > c->h || (c->vy > 0 && i != c->on)) continue;
            if (c->vy <= 0 && abs(wdx(c->x, pl_x(q, m->tick))) > 60 * ONE) continue;
            if (best < 0 || q->y > g->pl[best].y) best = i;
        }
        if (best < 0) return 0;
        tx = pl_x(&g->pl[best], m->tick);
    }
    int err = ((int)luck(m, p, c->hops * 4 + 3) % (2 * w.err + 1) - w.err) * ONE;
    if ((int)luck(m, p, c->hops * 4 + 4) % 100 < w.miss) err = (luck(m, p, c->hops * 4 + 5) & 1 ? 1 : -1) * (HALF + FOOT + 4) * ONE;
    int dx = wdx(c->x, tx + err), stop = (int)((int64_t)c->vx * c->vx / (2 * FRICTION));
    if (abs(dx) <= 2 * ONE) return 0;
    if ((dx > 0) == (c->vx > 0) && c->vx && abs(dx) <= stop + ONE) return 0; // let go and glide in
    return dx > 0 ? BTN_RIGHT : BTN_LEFT;
}
// How good it is this game (0144): cpu_form() (f, -2 to 2) makes each step about 1/8 quicker (or slower) to steer, and about
// 1/8 fewer (or more) bounces on the same bar and jumps right past the bar
static int cpu(const void *state, const Match *m, int p) {
    int f = cpu_form(m, p);
    return think(state, m, p, (Way){ CPU_REACH, CPU_BEST, CPU_IDLE - f * CPU_IDLE / 8, CPU_SLOW - f * CPU_SLOW / 8, CPU_ERR, CPU_MISS - f * CPU_MISS / 8, -1 });
}
// 4 people play. Line 0: steering up the bars. Line 1: they go for the cookies. Line 2: for the jack-in-the-boxes
static int demo(const void *state, const Match *m, int p, int line) {
    if (line < 0) return cpu(state, m, p);
    return think(state, m, p, (Way){ 60, 80, 0, 4, 3, 0, line == 1 ? COOKIE : line == 2 ? SPRINGY : -1 });
}

// The results page's fun line (0140): the biggest fall, from 10 m
static int fun(const void *state, const Match *m, char *t, int size) {
    const Climb *g = state;
    if (metres(g->fall) < 10) return 0;
    snprintf(t, size, "Biggest fall: %s, %d m", names[m->who[g->fall_who]], metres(g->fall));
    return 1;
}

const GameDef game_climb = { "Gingerbread Race", "Highest after 1 minute wins!",
                             { "+: Steer. Bouncing is automatic", "Cookies break after one jump", "Jack-in-the-box: a big bounce!" },
                             10, 0, SONG_CATCH, GAME(Climb), start, step, draw, TEAMS_CAN, icon, demo, cpu, NULL,
                             .shows = SHOWS_NUMBER, .unit = "m", .unused = BTN_A | BTN_B,
                             .best = BEST_SHOWN, .fun = fun, // the best: your own metres (m->shown, also in teams)
                             .own = "m", .add_up = 1, .team_goal = "Your team's metres add up!" };
