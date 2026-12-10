// Curling (versus, teams possible): take turns sliding stones down the ice to the target, seen from above.
// On your turn: up and down aim, left and right pick the curl (strong left, left, straight, right, strong right; 0132).
// A dotted line shows where the stone goes, bending with the curl, with an arrow at its end. Hold A: a marker runs out
// along the line and back, and where it is when you let go is where the stone stops. The stone curls as it slides. While your stone slides, mash B to sweep:
// the stone slows down a little less (at most about a fifth farther). Stones bump each other, and can be knocked out.
// A stone that stops before the red line is taken away, and one that touches the boards or goes past the back line is out.
// After everyone has thrown (an "end"), stones in the target score: the middle 3, the red ring 2, the blue ring 1,
// and the closest stone 1 more. Two or three ends. Who is behind throws later (the last stone is the best one).
// Teams: the two teams take turns, and all of a team's points count for each of them; teammates can sweep too.
// A turn that nobody plays is skipped after 12 seconds, so a game never waits for ever.
#include "../park.h"

#define S 4096 // positions: 1/4096 of a pixel
enum { TOP = 24, BOT = 152, MIDY = 88, STARTX = 26, HOG = 110, TEE = 188, BACK = 222, R = 5, RING3 = 8, RING2 = 19, RING1 = 30, AIMX = TEE - STARTX };
enum { CURL = 6, CURLMAX = 2 }; // CURL: the sideways push each frame for each step of curl, 1/4096 px. Strong (2) bends about 20 px by the target
enum { FR = 48, FR_SWEEP = 40, SWEEP = 10, CHARGE = 15, FULL = 1000, THINK = 12 * 60, LONGEST = 16 * 60, SETTLE = 40, MAXS = 12, AIMMAX = 96 };
// FR: how much a stone slows each frame (FR_SWEEP while swept). CHARGE: the marker per frame, of FULL. THINK: frames for a turn
enum { AIM, SLIDE, SCORE };
enum { NEWS_NONE, NEWS_SHORT, NEWS_OUT, NEWS_SLOW };

typedef struct {
    int32_t x, y, vx, vy;
    int8_t owner, team, live, pts;
    int16_t at;                         // SCORE: frame its points show up
    int16_t closest;
    int8_t curl;                        // -2 to 2: which way it bends (+ is right from the thrower, down on the screen). 0 once it hits something
} Stone;
typedef struct {
    int32_t phase, t, end, ends, each, turn, turns, lead;
    int32_t thrower, aim, power, dir, charging, sweep, sliding, still, curl;
    int32_t news, news_t, news_x, news_y, news_who;
    int32_t team_pts[2], in, len, last_hit, end_at;
    int8_t order[MAXS];                 // versus: the seat for each turn. Teams: the team
    Stone s[MAXS];
    int32_t count;
} Curl;

static int luck(uint32_t seed, int a, int b, int c, int n) { uint32_t h = (seed ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu ^ c * 0x27D4EB2Fu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
static int reach(int power) { return 40 + power * 240 / FULL; } // pixels the stone slides
static int aim_len(int aim) { return isqrt((int64_t)AIMX * 2 * AIMX * 2 + (int64_t)aim * aim); } // aim is in half pixels
static int power_to(int aim) { return (aim_len(aim) / 2 - 40) * FULL / 240; } // the power that slides as far as the aim point at the target
// a stone thrown from the hack
static void launch(Stone *s, int aim, int power, int curl) {
    int d = reach(power), l = aim_len(aim), v = isqrt((int64_t)2 * FR * d * S);
    s->x = STARTX * S; s->y = MIDY * S; s->vx = (int32_t)((int64_t)v * AIMX * 2 / l); s->vy = (int32_t)((int64_t)v * aim / l); s->curl = (int8_t)curl;
}
// one frame of sliding: friction f, and the curl pushes it sideways
static void glide(Stone *s, int f) {
    s->x += s->vx; s->y += s->vy;
    int32_t vx = s->vx, vy = s->vy;
    int v = isqrt((int64_t)vx * vx + (int64_t)vy * vy);
    if (v <= f) { s->vx = s->vy = 0; return; }
    s->vx -= (int32_t)((int64_t)vx * f / v); s->vy -= (int32_t)((int64_t)vy * f / v);
    if (s->curl) { s->vx -= (int32_t)((int64_t)vy * s->curl * CURL / v); s->vy += (int32_t)((int64_t)vx * s->curl * CURL / v); }
}
// where a stone thrown like this goes (no sweeping, no bumps): every 7 px a point in px[], py[] (at most max), and the last one where it stops. Returns how many
static int path(int aim, int power, int curl, int *px, int *py, int max) {
    Stone s = { 0 };
    int n = 0, gone = 0;
    launch(&s, aim, power, curl);
    while ((s.vx || s.vy) && n < max - 1) {
        gone += isqrt((int64_t)s.vx * s.vx + (int64_t)s.vy * s.vy);
        glide(&s, FR);
        if (gone >= 7 * S) { gone -= 7 * S; px[n] = s.x / S; py[n++] = s.y / S; }
    }
    px[n] = s.x / S; py[n++] = s.y / S;
    return n;
}
static int dist_px(const Stone *s) { return isqrt((int64_t)(s->x - TEE * S) * (s->x - TEE * S) + (int64_t)(s->y - MIDY * S) * (s->y - MIDY * S)) / S; }
static int ring_pts(int d) { return d <= RING3 ? 3 : d <= RING2 ? 2 : d <= RING1 ? 1 : 0; }

// who throws turn i: for teams, the team's people take turns (a different one starts each end)
static int thrower_for(const Curl *g, const Match *m, int i) {
    if (i < 0 || i >= g->turns) return -1;
    if (!m->teams) return m->here[g->order[i]] ? g->order[i] : -1;
    int team = g->order[i], k = 0, list[MAXP], n = 0;
    for (int j = 0; j < i; j++) k += g->order[j] == team;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && m->team[p] == team) list[n++] = p;
    return n ? list[(k + g->end) % n] : -1;
}
static int same_side(const Match *m, int p, int q) { return p == q || (m->teams && m->team[p] == m->team[q]); }

static void begin_score(Curl *g, Match *m) {
    g->phase = SCORE; g->t = 0;
    int best = 9999, k = 0;
    for (int i = 0; i < g->count; i++) { Stone *s = &g->s[i]; s->pts = s->closest = 0; s->at = 0; if (s->live && ring_pts(dist_px(s)) && dist_px(s) < best) best = dist_px(s); }
    for (int i = 0; i < g->count; i++) {
        Stone *s = &g->s[i];
        if (!s->live || !ring_pts(dist_px(s))) continue;
        s->pts = ring_pts(dist_px(s));
        if (dist_px(s) == best) { s->closest = 1; s->pts++; }
    }
    // farthest first, the closest last
    for (int d = RING1; d >= 0; d--) for (int i = 0; i < g->count; i++) if (g->s[i].pts && dist_px(&g->s[i]) == d) g->s[i].at = 40 + 25 * k++;
    g->len = 40 + 25 * k + 150;
    for (int i = 0; i < g->count; i++) {
        Stone *s = &g->s[i];
        if (!s->pts) continue;
        if (m->teams) g->team_pts[s->team] += s->pts;
        else m->score[s->owner] += s->pts;
    }
    if (m->teams) for (int p = 0; p < MAXP; p++) if (g->in >> p & 1) m->score[p] = g->team_pts[m->team[p]];
    sfx(m, SFX_WHISTLE, EVERYONE);
}

static void next_turn(Curl *g, Match *m) {
    for (;;) {
        if (++g->turn >= g->turns) { begin_score(g, m); return; }
        int p = thrower_for(g, m, g->turn);
        if (p < 0) continue;
        g->phase = AIM; g->t = 0; g->thrower = p;
        g->aim = g->power = g->charging = g->sweep = g->still = g->curl = 0; g->dir = 1; g->sliding = -1;
        sfx(m, SFX_SELECT, p);
        return;
    }
}

static void begin_end(Curl *g, Match *m) {
    memset(g->s, 0, sizeof g->s);
    g->count = 0;
    g->end_at = m->tick;
    if (m->teams) {
        if (g->end == 0) g->lead = rnd(m, 2);
        else g->lead = g->team_pts[0] != g->team_pts[1] ? g->team_pts[1] > g->team_pts[0] : !g->lead; // who is behind throws last
        g->turns = g->each * 2;
        for (int i = 0; i < g->turns; i++) g->order[i] = i % 2 ? !g->lead : g->lead;
    } else {
        int list[MAXP], n = 0;
        for (int p = 0; p < MAXP; p++) if (m->here[p]) list[n++] = p;
        if (g->end == 0) for (int i = n - 1; i > 0; i--) { int j = rnd(m, i + 1), t = list[i]; list[i] = list[j]; list[j] = t; }
        else for (int i = 1; i < n; i++) for (int j = i; j > 0 && m->score[list[j]] > m->score[list[j - 1]]; j--) { int t = list[j]; list[j] = list[j - 1]; list[j - 1] = t; } // the leader first
        g->turns = n * g->each;
        if (g->turns > MAXS) g->turns = MAXS;
        for (int i = 0; i < g->turns; i++) g->order[i] = list[i % (n ? n : 1)];
    }
    g->turn = -1;
    next_turn(g, m);
}

static void start(void *state, Match *m) {
    Curl *g = state;
    int n = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) { g->in |= 1 << p; n++; }
    if (m->teams) {
        int big = team_count(m, 0) > team_count(m, 1) ? team_count(m, 0) : team_count(m, 1);
        g->each = clampi(big, 3, MAXS / 2); // stones per team in an end
        g->ends = 2;
    } else {
        g->each = n <= 2 ? 3 : n == 3 ? 2 : 1; // stones per person in an end
        g->ends = n * g->each <= 6 && n > 3 ? 3 : 2;
    }
    begin_end(g, m);
}

static void say(Curl *g, Match *m, int news, int x, int y, int who) { g->news = news; g->news_t = m->tick; g->news_x = x; g->news_y = y; g->news_who = who; }

static void throw_stone(Curl *g, Match *m) {
    Stone *s = &g->s[g->count];
    *s = (Stone){ 0 };
    launch(s, g->aim, g->power, g->curl);
    s->owner = (int8_t)g->thrower; s->team = (int8_t)m->team[g->thrower]; s->live = 1;
    g->sliding = g->count++;
    g->phase = SLIDE; g->t = 0; g->charging = 0; g->still = 0;
    sfx(m, SFX_WHOOSH, EVERYONE);
}

static void aim_step(Curl *g, Match *m) {
    int p = g->thrower;
    if (!m->here[p]) { next_turn(g, m); return; }
    if (!g->charging) {
        if (m->held[p] & BTN_UP) g->aim = clampi(g->aim - 1, -AIMMAX, AIMMAX);
        if (m->held[p] & BTN_DOWN) g->aim = clampi(g->aim + 1, -AIMMAX, AIMMAX);
        if (m->pressed[p] & (BTN_LEFT | BTN_RIGHT)) { g->curl = clampi(g->curl + (m->pressed[p] & BTN_LEFT ? -1 : 1), -CURLMAX, CURLMAX); sfx(m, SFX_TICK, p); }
        if (g->t >= 15 && m->pressed[p] & BTN_A) { g->charging = 1; g->power = 0; g->dir = 1; return; }
        if (g->t >= THINK - 180 && (THINK - g->t) % 60 == 0) sfx(m, SFX_TICK, p);
        if (g->t >= THINK) { say(g, m, NEWS_SLOW, STARTX + 10, MIDY - 20, p); sfx(m, SFX_AWW, p); next_turn(g, m); }
        return;
    }
    if (!(m->held[p] & BTN_A) || g->t >= LONGEST) { throw_stone(g, m); return; }
    g->power += g->dir * CHARGE;
    if (g->power >= FULL) { g->power = FULL; g->dir = -1; }
    if (g->power <= 0) { g->power = 0; g->dir = 1; }
}

static void collide(Curl *g, Match *m) {
    for (int i = 0; i < g->count; i++) for (int j = i + 1; j < g->count; j++) {
        Stone *a = &g->s[i], *b = &g->s[j];
        if (!a->live || !b->live) continue;
        int dx = b->x - a->x, dy = b->y - a->y;
        int64_t d2 = (int64_t)dx * dx + (int64_t)dy * dy, min = 2 * R * S;
        if (d2 >= min * min) continue;
        a->curl = b->curl = 0; // a hit takes the spin away
        int d = isqrt(d2);
        if (!d) { dx = S; dy = 0; d = S; }
        int64_t rv = ((int64_t)(a->vx - b->vx) * dx + (int64_t)(a->vy - b->vy) * dy) / d; // how fast a goes into b
        if (rv > 0) {
            int64_t k = rv * 15 / 16; // a little bit is lost
            a->vx -= (int32_t)(k * dx / d); a->vy -= (int32_t)(k * dy / d);
            b->vx += (int32_t)(k * dx / d); b->vy += (int32_t)(k * dy / d);
            if (rv > S / 4 && m->tick - g->last_hit > 6) { sfx(m, SFX_PUCK, EVERYONE); g->last_hit = m->tick; }
        }
        int push = (int)((min - d) / 2) + 1; // never inside each other
        a->x -= (int32_t)((int64_t)push * dx / d); a->y -= (int32_t)((int64_t)push * dy / d);
        b->x += (int32_t)((int64_t)push * dx / d); b->y += (int32_t)((int64_t)push * dy / d);
    }
}

static void slide_step(Curl *g, Match *m) {
    Stone *mine = g->sliding >= 0 ? &g->s[g->sliding] : NULL;
    int moving = 0;
    if (mine && mine->live && (mine->vx || mine->vy))
        for (int q = 0; q < MAXP; q++) if (m->here[q] && m->pressed[q] & BTN_B && same_side(m, q, g->thrower)) { g->sweep = SWEEP; if (q == g->thrower || m->tick % 3 == 0) sfx(m, SFX_PUSH, q); }
    if (g->sweep) g->sweep--;
    for (int i = 0; i < g->count; i++) {
        Stone *s = &g->s[i];
        if (!s->live || (!s->vx && !s->vy)) continue;
        glide(s, s == mine && g->sweep ? FR_SWEEP : FR);
    }
    collide(g, m);
    for (int i = 0; i < g->count; i++) {
        Stone *s = &g->s[i];
        if (!s->live) continue;
        if (s->x > (BACK + R) * S || s->y < (TOP + R) * S || s->y > (BOT - R) * S) {
            s->live = 0;
            say(g, m, NEWS_OUT, clampi(s->x / S, 20, 214), clampi(s->y / S, TOP + 10, BOT - 10), s->owner);
            sfx(m, SFX_MISS, EVERYONE);
        } else moving |= s->vx || s->vy;
    }
    if (moving) { g->still = 0; return; }
    if (++g->still == 1 && mine && mine->live && mine->x < HOG * S) { // it has to get past the red line
        mine->live = 0;
        say(g, m, NEWS_SHORT, mine->x / S + 10, mine->y / S - 14, mine->owner);
        sfx(m, SFX_AWW, mine->owner);
    }
    if (g->still >= SETTLE) next_turn(g, m);
}

static void step(void *state, Match *m) {
    Curl *g = state;
    if (m->over) return;
    g->t++;
    if (g->phase == AIM) aim_step(g, m);
    else if (g->phase == SLIDE) slide_step(g, m);
    else {
        for (int i = 0; i < g->count; i++) if (g->s[i].pts && g->t == g->s[i].at) sfx(m, g->s[i].closest ? SFX_PERFECT : SFX_POINT, EVERYONE);
        if (g->t >= g->len) {
            if (++g->end >= g->ends) m->over = 1;
            else begin_end(g, m);
        }
    }
}

// ---- drawing
#define ICE RGB(224, 236, 248)
static void draw_house(int cx, int cy, int r1, int r2, int r3) {
    disc(cx, cy, r1, r1, RGB(56, 104, 208));
    disc(cx, cy, r2 + 1, r2 + 1, 0xFFFF);
    disc(cx, cy, r2, r2, RGB(216, 48, 64));
    disc(cx, cy, r3 + 1, r3 + 1, 0xFFFF);
    disc(cx, cy, r3, r3, RGB(248, 200, 40));
}
static void stone_r(int x, int y, int r, int c, int sh, int mine, int dim) {
    disc(x, y + r / 5 + 1, r, r, RGB(120, 136, 160));
    disc(x, y, r, r, dim ? RGB(176, 180, 192) : RGB(128, 128, 144));
    disc(x, y, r * 3 / 5, r * 3 / 5, dim ? RGB(200, 204, 216) : c);
    rect(x - r * 2 / 5, y - r / 5, r * 4 / 5 + 1, r * 2 / 5, dim ? RGB(160, 164, 176) : sh);
    if (mine) ellipse(x, y, r + 1, r + 1, 0xFFFF);
}
static void draw_stone(int x, int y, int c, int sh, int mine, int dim) { stone_r(x, y, R, c, sh, mine, dim); }

static void draw_rink(void) {
    backdrop(&art_night, 0, 0);
    rect(0, TOP - 5, GW, 5, RGB(120, 72, 40)); rect(0, BOT, GW, 5, RGB(120, 72, 40));
    rect(0, TOP - 7, GW, 3, RGB(24, 112, 48)); // a garland with lights
    static const uint16_t bulbs[4] = { RGB(248, 64, 64), RGB(248, 216, 48), RGB(64, 160, 248), RGB(96, 232, 96) };
    for (int x = 6, k = 0; x < GW; x += 15, k++) disc(x, TOP - 4, 1, 2, bulbs[k % 4]);
    rect(0, TOP, GW, BOT - TOP, ICE);
    for (int k = 0; k < 6; k++) shade(0, TOP + 8 + k * 22, GW, 2, 0xFFFF, 10); // shine
    rect(HOG - 1, TOP, 3, BOT - TOP, RGB(208, 64, 80));
    line(STARTX, MIDY, BACK, MIDY, RGB(176, 192, 216));
    draw_house(TEE, MIDY, RING1, RING2, RING3);
    line(TEE, TOP, TEE, BOT - 1, RGB(120, 136, 168));
    line(TEE - RING1 - 4, MIDY, TEE + RING1 + 4, MIDY, RGB(120, 136, 168));
    rect(BACK, TOP, 1, BOT - TOP, RGB(56, 72, 136));
    rect(STARTX - 18, MIDY - 6, 4, 12, RGB(40, 40, 56)); // the hack
    for (int y = TOP + 3; y < BOT; y += 11) { disc(237, y, 6, 5, RGB(200, 216, 240)); disc(236, y - 1, 5, 4, 0xFFFF); } // a snowbank behind
}

static void seconds_left(char *t, int size, int frames) { snprintf(t, size, "%d", (frames + 59) / 60); }

// someone's points now, without the ones not shown yet
static int shown_score(const Curl *g, const Match *m, int p) {
    int v = m->score[p];
    if (g->phase != SCORE) return v;
    for (int i = 0; i < g->count; i++) {
        const Stone *s = &g->s[i];
        if (s->pts && g->t < s->at && (m->teams ? m->team[p] == s->team : s->owner == p)) v -= s->pts;
    }
    return v;
}
static int team_shown(const Curl *g, int team) {
    int v = g->team_pts[team];
    if (g->phase == SCORE) for (int i = 0; i < g->count; i++) if (g->s[i].pts && g->t < g->s[i].at && g->s[i].team == team) v -= g->s[i].pts;
    return v;
}
static int just_scored(const Curl *g, const Match *m, int p) {
    if (g->phase != SCORE) return 0;
    for (int i = 0; i < g->count; i++) { const Stone *s = &g->s[i]; if (s->pts && g->t >= s->at && g->t < s->at + 60 && (m->teams ? m->team[p] == s->team : s->owner == p)) return 1; }
    return 0;
}

static void draw_scores(const Curl *g, const Match *m, int me) {
    char t[24];
    rect(0, BOT + 5, GW, GH - BOT - 5, RGB(24, 32, 64));
    int cy = (BOT + 5 + GH) / 2;
    if (m->teams) {
        for (int k = 0; k < 2; k++) {
            int x = k ? 140 : 30;
            draw_stone(x, cy, k ? RGB(56, 112, 232) : RGB(224, 56, 56), k ? RGB(24, 56, 144) : RGB(136, 24, 32), 0, 0);
            snprintf(t, sizeof t, "%s %d", k ? "Blue" : "Red", team_shown(g, k));
            int lit = 0;
            for (int i = 0; i < g->count; i++) lit |= g->phase == SCORE && g->s[i].pts && g->s[i].team == k && g->t >= g->s[i].at && g->t < g->s[i].at + 60;
            text_at(x + 9, cy, t, lit ? YELLOW : WHITE);
            if (me >= 0 && m->here[me] && m->team[me] == k) text_at(x + 15 + text_width(t), cy, "(you)", WHITE);
        }
        return;
    }
    int n = 0;
    for (int p = 0; p < MAXP; p++) n += g->in >> p & 1;
    int w = n ? clampi(236 / n, 22, 60) : 60, x0 = 120 - w * n / 2, k = 0;
    for (int p = 0; p < MAXP; p++) {
        if (!(g->in >> p & 1)) continue;
        int x = x0 + k++ * w + 7;
        if (p == g->thrower && g->phase != SCORE) rect(x - 7, BOT + 5, w - 1, GH - BOT - 5, RGB(56, 72, 120));
        if (p == me) rect(x - 7, GH - 2, w - 1, 2, RGB(248, 224, 48));
        if (w >= 40) mini(m, p, MINI_DOWN, x + 1, cy, 0, -1);
        else draw_stone(x, cy, color_of(m, p), shade_of(m, p), 0, !m->here[p]);
        snprintf(t, sizeof t, "%d", shown_score(g, m, p));
        text_at(x + (w >= 40 ? 11 : 7), cy, t, just_scored(g, m, p) ? YELLOW : m->here[p] ? WHITE : BLUE);
    }
}

static void draw(const void *state, const Match *m, int me) {
    const Curl *g = state;
    char t[40];
    draw_rink();
    int p = g->thrower, mine_turn = me >= 0 && p == me && m->here[me];
    // the aim line, bending with the curl, and an arrow at its end. While A is held: where it will stop
    if (g->phase == AIM && p >= 0) {
        int px[64], py[64], c = color_of(m, p), sh = shade_of(m, p);
        int n = path(g->aim, g->charging ? g->power : power_to(g->aim), g->curl, px, py, 64), ex = px[n - 1], ey = py[n - 1];
        for (int i = 1; i < n - 1; i++) rect(px[i] - 1, py[i] - 1, 3, 3, c);
        if (g->charging) { ellipse(ex, ey, R + 1, R + 1, c); ellipse(ex, ey, R + 2, R + 2, sh); }
        else if (n >= 3) { // the arrow head points the way the stone goes at the end
            int a = iatan(ey - py[n - 3], ex - px[n - 3]);
            for (int k = -1; k <= 1; k += 2) {
                int w = (a + 128 + k * 24) & 255;
                line(ex, ey, ex + icos(w) * 7 / 256, ey + isin(w) * 7 / 256, sh);
                line(ex + (k < 0), ey, ex + (k < 0) + icos(w) * 7 / 256, ey + isin(w) * 7 / 256, c);
            }
        }
    }
    // the stones
    for (int i = 0; i < g->count; i++) {
        const Stone *s = &g->s[i];
        if (!s->live) continue;
        int dim = g->phase == SCORE && g->t >= 30 && !s->pts;
        draw_stone(s->x / S, s->y / S, color_of(m, s->owner), shade_of(m, s->owner), me >= 0 && s->owner == me, dim);
    }
    if (g->phase == AIM && p >= 0 && m->here[p]) {
        draw_stone(STARTX, MIDY, color_of(m, p), shade_of(m, p), mine_turn, 0);
        mini(m, p, g->charging ? MINI_WINDUP + 2 : MINI_SIDE, STARTX - 11, MIDY - 3, 0, me);
    }
    // the thrower sweeps in front of the stone
    if (g->phase == SLIDE && g->sliding >= 0 && g->s[g->sliding].live && (g->s[g->sliding].vx || g->s[g->sliding].vy) && m->here[g->thrower]) {
        const Stone *s = &g->s[g->sliding];
        int x = s->x / S, y = s->y / S, swing = g->sweep ? (m->tick / 3 % 2 ? 3 : -3) : 0;
        mini(m, g->thrower, MINI_SIDE + walk_frame(m->tick / 2), x + 6, y - 14, 0, me);
        line(x + 6, y - 8, x + 11 + swing, y + 1, RGB(120, 72, 40));
        rect(x + 9 + swing, y, 5, 3, RGB(200, 48, 48));
        if (g->sweep) { disc(x + 13 - swing, y + 3, 2, 1, 0xFFFF); disc(x + 15 + swing, y - 1, 1, 1, 0xFFFF); }
    }
    // points: a close look at the rings, and the points one by one
    if (g->phase == SCORE) {
        enum { Z = 2, CX = 120 };
        rect(0, TOP, GW, BOT - TOP, ICE);
        shade(0, TOP, GW, BOT - TOP, RGB(40, 64, 120), 4);
        draw_house(CX, MIDY, RING1 * Z, RING2 * Z, RING3 * Z);
        line(CX, TOP, CX, BOT - 1, RGB(120, 136, 168));
        line(0, MIDY, GW - 1, MIDY, RGB(120, 136, 168));
        rect(CX + (BACK - TEE) * Z, TOP, 2, BOT - TOP, RGB(56, 72, 136));
        for (int i = 0; i < g->count; i++) {
            const Stone *s = &g->s[i];
            int x = CX + (s->x - TEE * S) * Z / S, y = MIDY + (s->y - MIDY * S) * Z / S;
            if (!s->live || y < TOP + R * Z || y > BOT - R * Z || x < -R * Z || x > GW + R * Z) continue;
            stone_r(x, y, R * Z, color_of(m, s->owner), shade_of(m, s->owner), me >= 0 && s->owner == me, g->t >= 30 && !s->pts);
        }
        for (int i = 0; i < g->count; i++) {
            const Stone *s = &g->s[i];
            if (!s->live || !s->pts || g->t < s->at) continue;
            snprintf(t, sizeof t, "+%d", s->pts);
            int x = CX + (s->x - TEE * S) * Z / S, y = MIDY + (s->y - MIDY * S) * Z / S - 14 - (g->t - s->at < 8 ? 8 - (g->t - s->at) : 0), w = text_width(t) + 4;
            rect(x - w / 2, y - 5, w, 11, s->closest ? RGB(176, 32, 48) : RGB(32, 40, 72));
            text(x, y, t, s->closest ? YELLOW : WHITE);
        }
    }
    // news: out, too short, too slow
    if (g->news && m->tick - g->news_t < 75) {
        const char *w = g->news == NEWS_OUT ? "Out!" : g->news == NEWS_SHORT ? "Too short!" : "Too slow!";
        int x = clampi(g->news_x, text_width(w) / 2 + 2, GW - text_width(w) / 2 - 2);
        text(x, g->news_y - (m->tick - g->news_t) / 8, w, RED);
    }
    // the top line
    if (g->phase == SCORE) {
        int best = -1, who = 0, all = 1;
        for (int i = 0; i < g->count; i++) { if (g->s[i].closest) { best = i; who++; } if (g->s[i].pts && g->t < g->s[i].at) all = 0; }
        if (!all) text(120, 9, "Points!", WHITE);
        else if (best < 0) text(120, 9, "Nobody in the rings", WHITE);
        else {
            if (who > 1) snprintf(t, sizeof t, "Closest: a tie!");
            else if (m->teams) snprintf(t, sizeof t, "Closest: %s team", g->s[best].team ? "Blue" : "Red");
            else snprintf(t, sizeof t, "Closest: %s", g->s[best].owner == me ? "You!" : names[m->who[(int)g->s[best].owner]]);
            text(120, 9, t, YELLOW);
        }
    } else if (p >= 0) {
        disc(9, 9, 4, 4, color_of(m, p));
        if (mine_turn) snprintf(t, sizeof t, "Your turn!");
        else snprintf(t, sizeof t, "%s's turn", names[m->who[p]]);
        text_at(17, 9, t, mine_turn ? YELLOW : WHITE);
        if (g->end == g->ends - 1) snprintf(t, sizeof t, "Last end, stone %d/%d", (int)g->turn + 1, (int)g->turns);
        else snprintf(t, sizeof t, "End %d, stone %d/%d", (int)g->end + 1, (int)g->turn + 1, (int)g->turns);
        text_at(GW - 4 - text_width(t), 9, t, WHITE);
    }
    // a new end
    if (m->tick - g->end_at < 90 && g->phase == AIM) {
        box(72, 36, 96, 24);
        if (g->end == g->ends - 1 && g->ends > 1) text(120, 48, "Last end!", DARK);
        else { snprintf(t, sizeof t, "End %d of %d", (int)g->end + 1, (int)g->ends); text(120, 48, t, DARK); }
    }
    // the clock for a slow turn
    if (g->phase == AIM && !g->charging && g->t >= THINK - 300 && p >= 0) { seconds_left(t, sizeof t, THINK - g->t); text_big(STARTX - 4, MIDY - 30, t, RED, 2); }
    // what to do
    if (mine_turn && g->phase == AIM) text_at(6, BOT - 9, g->charging ? "Let go of A to slide!" : "+: Aim, curl   Hold A: Power", g->charging ? RED : DARK);
    else if (g->phase == SLIDE && me >= 0 && m->here[me] && same_side(m, me, g->thrower) && g->sliding >= 0 && g->s[g->sliding].live && (g->s[g->sliding].vx || g->s[g->sliding].vy))
        text_at(6, BOT - 9, "B B B: Sweep!", RED);
    else if (g->phase == AIM && me >= 0 && m->here[me] && thrower_for(g, m, g->turn + 1) == me) text_at(6, BOT - 9, "You're next!", DARK);
    // the curl in words, above the hack
    if (g->phase == AIM && p >= 0 && !g->charging && m->here[p]) {
        const char *const curl_name[5] = { "Strong left", "Left", "Straight", "Right", "Strong right" };
        text_at(4, TOP + 9, curl_name[g->curl + CURLMAX], DARK);
    }
    draw_scores(g, m, me);
}

// ---- the game list picture: a stone slides into the rings
static void icon(int x, int y, int tick) {
    int t = tick % 200, d = t < 120 ? 34 - (120 - t) * (120 - t) * 30 / 14400 : 34;
    rect(x, y, 48, 32, ICE);
    rect(x, y, 48, 3, RGB(24, 112, 48));
    for (int k = 0; k < 4; k++) disc(x + 5 + k * 12, y + 2, 1, 1, k % 2 ? RGB(248, 216, 48) : RGB(248, 64, 64));
    rect(x + 20, y + 3, 2, 29, RGB(208, 64, 80));
    draw_house(x + 37, y + 18, 10, 6, 3);
    draw_stone(x + 4 + d - 4 + 4, y + 18, RGB(56, 160, 72), RGB(16, 104, 48), 0, 0);
    draw_stone(x + 41, y + 10, RGB(232, 48, 48), RGB(144, 16, 32), 0, 0);
}

// ---- CPUs and the how-to page
// aim: half pixels off the middle, power: of FULL. errors: how far off they may be
static int player(const Curl *g, const Match *m, int p, int aim_err, int power_err, int blunders, int line) {
    int k = g->end * 16 + g->turn;
    if (g->phase == SLIDE) {
        const Stone *s = g->sliding >= 0 ? &g->s[g->sliding] : NULL;
        if (!s || !s->live || (!s->vx && !s->vy) || !same_side(m, p, g->thrower)) return 0;
        int v = isqrt((int64_t)s->vx * s->vx + (int64_t)s->vy * s->vy), ahead = (int)((int64_t)v * v / (2 * FR)) * s->vx / (v ? v : 1);
        int want = line == 2 || luck(m->seed, k, p, 11, 3) == 0; // most CPUs forget to sweep
        if (want && s->x + ahead < (TEE - 6) * S) return (m->tick / 5) % 2 ? BTN_B : 0;
        return 0;
    }
    if (g->phase != AIM || g->thrower != p) return 0;
    int wait = 40 + luck(m->seed, k, p, 1, 70);
    int curl = line == 0 ? 2 : luck(m->seed, k, p, 6, 2 * CURLMAX + 1) - CURLMAX;
    if (line == 0) { if (g->t < 100) return g->t < 20 ? 0 : (g->t / 25) % 2 ? BTN_UP : BTN_DOWN; } // shows off aiming, then the curl
    else if (g->t < wait) return 0;
    if (!g->charging && g->curl != curl) return g->t % 8 >= 4 ? 0 : g->curl < curl ? BTN_RIGHT : BTN_LEFT; // tap, let go, tap
    int want = luck(m->seed, k, p, 2, 2 * aim_err + 1) - aim_err;
    if (curl) { // aim the other way so it bends back to the middle
        int px[64], py[64], n = path(0, power_to(0), curl, px, py, 64);
        want -= 2 * (py[n - 1] - MIDY);
        want = clampi(want, -AIMMAX, AIMMAX);
    }
    if (!g->charging) {
        if (g->aim < want - 1) return BTN_DOWN;
        if (g->aim > want + 1) return BTN_UP;
        return BTN_A;
    }
    int d = aim_len(want) / 2, target = (d - 40) * FULL / 240 + luck(m->seed, k, p, 3, 2 * power_err + 1) - power_err;
    if (blunders && luck(m->seed, k, p, 4, blunders) == 0) target += luck(m->seed, k, p, 5, 2) ? 220 : -220;
    target = clampi(target, 60, FULL - 30);
    return g->dir > 0 && g->power >= target ? 0 : BTN_A;
}
static int cpu(const void *state, const Match *m, int p) { return player(state, m, p, 28, 130, 5, -1); }
static int demo(const void *state, const Match *m, int p, int line) { return player(state, m, p, 12, 50, 0, line); }

const GameDef game_curling = { "Curling", "Slide closest to the middle!", { "+: Up/Down aim, Left/Right curl", "A: Hold, let go to slide", "B: Mash to sweep it farther" },
                             10, 0, SONG_BIGBALL, GAME(Curl), start, step, draw, TEAMS_CAN, icon, demo, cpu, .charge = 1, .shows = SHOWS_SCORE, .unit = "points" };
