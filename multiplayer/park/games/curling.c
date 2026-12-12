// Curling, like real curling (0134): two teams, red and blue, 1 against 1 or 2 against 2 (2 or 4 people), seen from above.
// Every end each team slides 4 stones, the teams taking turns (1 v 1: 4 stones each; 2 v 2: 2 each, one after the other: each throws 2 in a row, the teams still taking turns).
// Someone who leaves in 2 v 2: their teammate throws the rest of their stones, also the one they were about to throw.
// On your turn: up and down aim, left and right pick the curl (very strong, strong and plain left, straight, and the same
// to the right: 7 choices). A dotted line shows where the stone goes, bending with the curl, with an arrow at its end.
// Hold A: a marker runs out along the line and back (slower since 0134), and where it is when you let go is where the stone
// stops. The stone curls as it slides. While your team's stone slides, mash B to sweep: it slows down a little less.
// Stones bump each other, and can be knocked out. A stone that stops before the red line is taken away, and one that
// touches the boards or goes past the back line is out.
// After the 8 stones of an end, only the team with the stone closest to the middle scores: 1 point for each of its stones
// in the rings (touching the blue ring counts) that is closer than the other team's closest. The team that didn't score
// throws last in the next end (the last stone is the best one); with no score, the team that threw last keeps that.
// The first end's last stone is random. 2 ends. Ties are a shared place.
// A turn that nobody plays is skipped after 12 seconds, so a game never waits for ever. Its last 5 seconds count down for
// everyone (0137): a big blinking number over the thrower, "Hold A now! Skipped in 3" on the thrower's line, and "Bo is
// skipped in 3" on everyone else's, with a tick each second for the thrower in the last 3, so nobody is surprised.
// A let go of A is judged by the frame it was made (0134's button delay, m->lag).
#include "../park.h"

#define S 4096 // positions: 1/4096 of a pixel
enum { TOP = 24, BOT = 152, MIDY = 88, STARTX = 26, HOG = 110, TEE = 188, BACK = 222, R = 5, RING3 = 8, RING2 = 19, RING1 = 30, AIMX = TEE - STARTX };
enum { CURL = 6, CURLMAX = 3, CURL3 = 20 }; // CURL: the sideways push each frame for each step of curl, 1/4096 px; the strongest (3) pushes CURL3.
                                            // Strong (2) bends about 20 px by the target, very strong about 33
enum { FR = 48, FR_SWEEP = 40, SWEEP = 10, CHARGE = 10, FULL = 1000, THINK = 12 * 60, HURRY = 5 * 60, LONGEST = 16 * 60, SETTLE = 40, AIMMAX = 96 };
// FR: how much a stone slows each frame (FR_SWEEP while swept). CHARGE: the marker per frame, of FULL (15 before 0134). THINK: frames for a turn,
// HURRY: its last frames, when everyone sees the countdown
enum { STONES = 4, MAXS = 2 * STONES, ENDS = 2 }; // stones per team in an end
enum { AIM, SLIDE, SCORE };
enum { NEWS_NONE, NEWS_SHORT, NEWS_OUT, NEWS_SLOW };

typedef struct {
    int32_t x, y, vx, vy;
    int8_t owner, team, live, pts;      // pts: 1 if it scores this end
    int16_t at;                         // SCORE: frame its point shows up
    int8_t shot;                        // SCORE: the closest stone of all
    int8_t curl;                        // -3 to 3: which way it bends (+ is right from the thrower, down on the screen). 0 once it hits something
} Stone;
typedef struct {
    int32_t phase, t, end, turn, turns, lead;  // lead: the team that throws first this end (the other one throws last)
    int32_t thrower, aim, power, dir, charging, sweep, sliding, still, curl;
    int32_t news, news_t, news_x, news_y, news_who;
    int32_t team_pts[2], in, len, last_hit, end_at;
    int32_t scored, gain, beat;         // SCORE: the team that scores (-1 nobody), how many points, the other team's closest + 1 (S units, 0: none)
    int16_t was[8];                     // the marker in the last frames, by m->tick: a let go of A that arrives late is judged by when it was made
    int8_t side[MAXP];                  // everyone's team (m->team, or every other seat when not played in teams)
    int8_t order[MAXS];                 // the team for each turn
    Stone s[MAXS];
    int32_t count;
    int32_t push_at[MAXP];              // the tick of each seat's last sweep sound + 1: at most one every 12 frames, so mashing B doesn't stack them
    int32_t closest, closest_by;        // the results page (0140): the stone closest to the middle at the end of any end, + 1 (S units, 0: none), and whose. Only counted
} Curl;

static int luck(uint32_t seed, int a, int b, int c, int n) { uint32_t h = (seed ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu ^ c * 0x27D4EB2Fu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
static int reach(int power) { return 40 + power * 240 / FULL; } // pixels the stone slides
static int aim_len(int aim) { return isqrt((int64_t)AIMX * 2 * AIMX * 2 + (int64_t)aim * aim); } // aim is in half pixels
static int power_to(int aim) { return (aim_len(aim) / 2 - 40) * FULL / 240; } // the power that slides as far as the aim point at the target
static int push_of(int curl) { int a = curl < 0 ? -curl : curl, k = a >= 3 ? CURL3 : a * CURL; return curl < 0 ? -k : k; }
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
    if (s->curl) { int k = push_of(s->curl); s->vx -= (int32_t)((int64_t)vy * k / v); s->vy += (int32_t)((int64_t)vx * k / v); }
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
static int dist_s(const Stone *s) { return isqrt((int64_t)(s->x - TEE * S) * (s->x - TEE * S) + (int64_t)(s->y - MIDY * S) * (s->y - MIDY * S)); } // to the middle, S units
static int in_house(const Stone *s) { return s->live && dist_s(s) < (RING1 + R) * S; } // touching the blue ring counts

static int team_color(int t) { return t ? RGB(56, 112, 232) : RGB(224, 56, 56); } // the room's team colors
static int team_shade(int t) { return t ? RGB(24, 56, 144) : RGB(136, 24, 32); }

// who throws turn i: each of the team's people throws 2 stones in a row, then the next one (Adam, 2026-12-12; a different one starts each end).
// The teams still take turns stone by stone: R1 B1 R1 B1 R2 B2 R2 B2
static int thrower_for(const Curl *g, const Match *m, int i) {
    if (i < 0 || i >= g->turns) return -1;
    int team = g->order[i], k = 0, list[MAXP], n = 0;
    for (int j = 0; j < i; j++) k += g->order[j] == team;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->side[p] == team) list[n++] = p;
    return n ? list[(k / 2 + g->end) % n] : -1;
}
static int same_side(const Curl *g, int p, int q) { return p == q || (p >= 0 && q >= 0 && g->side[p] == g->side[q]); }

static void begin_score(Curl *g, Match *m) {
    g->phase = SCORE; g->t = 0;
    int best[2] = { 0, 0 }; // the closest in the rings, + 1 (0: none)
    for (int i = 0; i < g->count; i++) {
        Stone *s = &g->s[i];
        s->pts = s->shot = 0; s->at = 0;
        if (in_house(s) && (!best[(int)s->team] || dist_s(s) + 1 < best[(int)s->team])) best[(int)s->team] = dist_s(s) + 1;
        if (in_house(s) && s->owner >= 0 && s->owner < MAXP && (!g->closest || dist_s(s) + 1 < g->closest)) { g->closest = dist_s(s) + 1; g->closest_by = s->owner; }
    }
    g->scored = -1; g->gain = 0; g->beat = 0;
    if (best[0] != best[1] && (best[0] || best[1])) {
        int w = !best[1] || (best[0] && best[0] < best[1]) ? 0 : 1;
        g->scored = w; g->beat = best[!w];
        for (int i = 0; i < g->count; i++) { Stone *s = &g->s[i]; if (s->team == w && in_house(s) && (!g->beat || dist_s(s) + 1 < g->beat)) s->pts = 1; }
        // closest first
        for (int k = 0;; k++) {
            int pick = -1;
            for (int i = 0; i < g->count; i++) if (g->s[i].pts && !g->s[i].at && (pick < 0 || dist_s(&g->s[i]) < dist_s(&g->s[pick]))) pick = i;
            if (pick < 0) break;
            g->s[pick].at = (int16_t)(40 + 30 * k); g->s[pick].shot = k == 0;
            g->gain++;
            if (g->s[pick].owner >= 0 && g->s[pick].owner < MAXP) m->own[(int)g->s[pick].owner]++;
        }
        g->team_pts[w] += g->gain;
        g->lead = w; // the team that scored throws first next end: the other one has the last stone
    }
    g->len = 40 + 30 * g->gain + 150;
    for (int p = 0; p < MAXP; p++) if (g->in >> p & 1) m->score[p] = g->team_pts[(int)g->side[p]];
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
    if (g->end == 0) g->lead = rnd(m, 2);
    g->turns = MAXS;
    for (int i = 0; i < g->turns; i++) g->order[i] = (int8_t)(i % 2 ? !g->lead : g->lead);
    g->turn = -1;
    next_turn(g, m);
}

static void start(void *state, Match *m) {
    Curl *g = state;
    int k = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) { g->in |= 1 << p; g->side[p] = (int8_t)(m->teams ? m->team[p] : k++ % 2); }
    begin_end(g, m);
}

static void say(Curl *g, Match *m, int news, int x, int y, int who) { g->news = news; g->news_t = m->tick; g->news_x = x; g->news_y = y; g->news_who = who; }

static void throw_stone(Curl *g, Match *m) {
    Stone *s = &g->s[g->count];
    *s = (Stone){ 0 };
    launch(s, g->aim, g->power, g->curl);
    s->owner = (int8_t)g->thrower; s->team = g->side[g->thrower]; s->live = 1;
    g->sliding = g->count++;
    g->phase = SLIDE; g->t = 0; g->charging = 0; g->still = 0;
    sfx(m, SFX_WHOOSH, EVERYONE);
}

static void aim_step(Curl *g, Match *m) {
    int p = g->thrower;
    if (!m->here[p]) { // they left on their turn: a teammate throws this stone (2 v 2), else it's skipped
        int q = thrower_for(g, m, g->turn);
        if (q < 0) { next_turn(g, m); return; }
        g->thrower = p = q; g->t = 0;
        g->aim = g->power = g->charging = g->sweep = g->still = g->curl = 0; g->dir = 1; g->sliding = -1;
        sfx(m, SFX_SELECT, p);
        return;
    }
    if (!g->charging) {
        if (m->held[p] & BTN_UP) g->aim = clampi(g->aim - 1, -AIMMAX, AIMMAX);
        if (m->held[p] & BTN_DOWN) g->aim = clampi(g->aim + 1, -AIMMAX, AIMMAX);
        if (m->pressed[p] & (BTN_LEFT | BTN_RIGHT)) { g->curl = clampi(g->curl + (m->pressed[p] & BTN_LEFT ? -1 : 1), -CURLMAX, CURLMAX); sfx(m, SFX_TICK, p); }
        if (g->t >= 15 && m->pressed[p] & BTN_A) { g->charging = 1; g->power = 0; g->dir = 1; for (int i = 0; i < 8; i++) g->was[i] = 0; return; }
        if (g->t >= THINK - 180 && (THINK - g->t) % 60 == 0) sfx(m, SFX_TICK, p);
        if (g->t >= THINK) { say(g, m, NEWS_SLOW, STARTX + 10, MIDY - 20, p); sfx(m, SFX_AWW, p); next_turn(g, m); }
        return;
    }
    if (!(m->held[p] & BTN_A)) { // let go: where the marker was when they let go (the button may arrive a few frames late)
        int late = clampi(m->lag[p], 0, LAG_MAX);
        if (late) g->power = g->was[(m->tick - 1 - late) & 7];
        throw_stone(g, m);
        return;
    }
    if (g->t >= LONGEST) { throw_stone(g, m); return; }
    g->power += g->dir * CHARGE;
    if (g->power >= FULL) { g->power = FULL; g->dir = -1; }
    if (g->power <= 0) { g->power = 0; g->dir = 1; }
    g->was[m->tick & 7] = (int16_t)g->power;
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
        for (int q = 0; q < MAXP; q++) if (m->here[q] && m->pressed[q] & BTN_B && same_side(g, q, g->thrower)) {
            g->sweep = SWEEP;
            if (!g->push_at[q] || m->tick + 1 - g->push_at[q] >= 12) { g->push_at[q] = m->tick + 1; sfx(m, SFX_PUSH, q); }
        }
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
            for (int q = 0; q < MAXP; q++) if (m->here[q] && same_side(g, q, s->owner)) sfx(m, SFX_MISS, q); // only its team: knocking the other team's stone out is good
        } else moving |= s->vx || s->vy;
    }
    if (moving) { g->still = 0; return; }
    if (++g->still == 1 && mine && mine->live && mine->x < HOG * S) { // it has to get past the red line
        mine->live = 0;
        say(g, m, NEWS_SHORT, (STARTX + HOG) / 2, mine->y / S - 14, mine->owner); // in the middle before the red line, clear of it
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
        for (int i = 0; i < g->count; i++) if (g->s[i].pts && g->t == g->s[i].at) sfx(m, g->s[i].shot ? SFX_PERFECT : SFX_POINT, EVERYONE);
        if (g->t >= g->len) {
            if (++g->end >= ENDS) m->over = 1;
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
static void draw_stone(int x, int y, int team, int mine, int dim) { stone_r(x, y, R, team_color(team), team_shade(team), mine, dim); }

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

// a team in words: "You", a name when one person is on it, otherwise "Red team"
static void team_name(const Curl *g, const Match *m, int team, int me, char *t, int size) {
    int n = 0, who = -1;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->side[p] == team) { n++; who = p; }
    if (n == 1 && who == me) snprintf(t, size, "You");
    else if (n == 1) snprintf(t, size, "%s", names[m->who[who]]);
    else snprintf(t, size, "%s team", team ? "Blue" : "Red");
}
static int team_size(const Curl *g, const Match *m, int team) { int n = 0; for (int p = 0; p < MAXP; p++) n += m->here[p] && g->side[p] == team; return n; }
// 0148: the order in a team of 2 this end, for the box at its start: "Red: Bo, then Cher" (you: "You"). 0: one person, nothing to say
static int order_line(const Curl *g, const Match *m, int team, int me, char *t, int size) {
    int list[MAXP], n = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->side[p] == team) list[n++] = p;
    if (n < 2) return 0;
    int a = list[g->end % n], b = list[(g->end + 1) % n]; // like thrower_for(): the team's stones 1 and 2, then 3 and 4
    snprintf(t, size, "%s: %s, then %s", team ? "Blue" : "Red", a == me ? "You" : names[m->who[a]], b == me ? "you" : names[m->who[b]]);
    return 1;
}
static int team_shown(const Curl *g, int team) { // the team's points, without the ones not shown yet
    int v = g->team_pts[team];
    if (g->phase == SCORE) for (int i = 0; i < g->count; i++) if (g->s[i].pts && g->t < g->s[i].at && g->s[i].team == team) v -= g->s[i].pts;
    return v;
}
static int stones_left(const Curl *g, int team) { // not thrown yet in this end
    int n = 0;
    if (g->phase == SCORE) return 0;
    for (int i = g->turn + (g->phase == AIM ? 0 : 1); i < g->turns; i++) n += i >= 0 && g->order[i] == team;
    return n;
}

static void draw_scores(const Curl *g, const Match *m, int me) {
    char t[24];
    rect(0, BOT + 5, GW, GH - BOT - 5, RGB(24, 32, 64));
    int cy = (BOT + 5 + GH) / 2;
    for (int k = 0; k < 2; k++) {
        int x0 = k ? 120 : 0;
        if (g->phase != SCORE && g->thrower >= 0 && g->side[g->thrower] == k) rect(x0 + 1, BOT + 5, 118, GH - BOT - 5, RGB(56, 72, 120));
        draw_stone(x0 + 10, cy, k, 0, 0);
        snprintf(t, sizeof t, "%s %d", k ? "Blue" : "Red", team_shown(g, k));
        int lit = 0;
        for (int i = 0; i < g->count; i++) lit |= g->phase == SCORE && g->s[i].pts && g->s[i].team == k && g->t >= g->s[i].at && g->t < g->s[i].at + 60;
        text_at(x0 + 19, cy, t, lit ? YELLOW : WHITE);
        if (me >= 0 && m->here[me] && g->side[me] == k) text_at(x0 + 24 + text_width(t), cy, "(you)", WHITE);
        for (int i = 0, n = stones_left(g, k); i < n; i++) disc(x0 + 114 - i * 6, cy, 2, 2, team_color(k)); // stones left this end
    }
}

static void draw(const void *state, const Match *m, int me) {
    const Curl *g = state;
    char t[40], who[24];
    draw_rink();
    int p = g->thrower, mine_turn = me >= 0 && p == me && m->here[me], team = p >= 0 ? g->side[p] : 0;
    // the aim line, bending with the curl, and an arrow at its end. While A is held: where it will stop
    if (g->phase == AIM && p >= 0) {
        int px[64], py[64], c = team_color(team), sh = team_shade(team);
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
        draw_stone(s->x / S, s->y / S, s->team, me >= 0 && s->owner == me, 0);
    }
    if (g->phase == AIM && p >= 0 && m->here[p]) {
        draw_stone(STARTX, MIDY, team, mine_turn, 0);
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
    // points: a close look at the rings, the other team's closest stone as a circle, and the points one by one, closest first
    if (g->phase == SCORE) {
        enum { Z = 2, CX = 120 };
        rect(0, TOP, GW, BOT - TOP, ICE);
        shade(0, TOP, GW, BOT - TOP, RGB(40, 64, 120), 4);
        draw_house(CX, MIDY, RING1 * Z, RING2 * Z, RING3 * Z);
        line(CX, TOP, CX, BOT - 1, RGB(120, 136, 168));
        line(0, MIDY, GW - 1, MIDY, RGB(120, 136, 168));
        rect(CX + (BACK - TEE) * Z, TOP, 2, BOT - TOP, RGB(56, 72, 136));
        int ring = (g->beat - 1) * Z / S;
        if (g->t >= 30 && g->scored >= 0 && g->beat && ring <= MIDY - TOP - 2) { ellipse(CX, MIDY, ring - 1, ring - 1, RGB(40, 40, 56)); ellipse(CX, MIDY, ring, ring, 0xFFFF); ellipse(CX, MIDY, ring + 1, ring + 1, RGB(40, 40, 56)); }
        for (int i = 0; i < g->count; i++) {
            const Stone *s = &g->s[i];
            int x = CX + (s->x - TEE * S) * Z / S, y = MIDY + (s->y - MIDY * S) * Z / S;
            if (!s->live || y < TOP + R * Z || y > BOT - R * Z || x < -R * Z || x > GW + R * Z) continue;
            int keep = in_house(s) && (s->pts || g->scored < 0 || s->team != g->scored); // grey: out of the rings, or the scoring team's stones outside the circle
            stone_r(x, y, R * Z, team_color(s->team), team_shade(s->team), me >= 0 && s->owner == me, g->t >= 30 && !keep);
        }
        for (int i = 0; i < g->count; i++) {
            const Stone *s = &g->s[i];
            if (!s->live || !s->pts || g->t < s->at) continue;
            int x = CX + (s->x - TEE * S) * Z / S, y = MIDY + (s->y - MIDY * S) * Z / S - 14 - (g->t - s->at < 8 ? 8 - (g->t - s->at) : 0), w = text_width("+1") + 4;
            rect(x - w / 2, y - 5, w, 11, s->shot ? RGB(176, 32, 48) : RGB(32, 40, 72));
            text(x, y, "+1", s->shot ? YELLOW : WHITE);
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
        int any = 0;
        for (int i = 0; i < g->count; i++) any |= in_house(&g->s[i]);
        if (g->scored >= 0 && g->t < 40 + 30 * g->gain) text(120, 9, "Points!", WHITE);
        else if (g->scored >= 0) {
            team_name(g, m, g->scored, me, who, sizeof who);
            snprintf(t, sizeof t, "%s: %d point%s!", who, (int)g->gain, g->gain == 1 ? "" : "s");
            text(120, 9, t, YELLOW);
        } else text(120, 9, any ? "A tie: no points" : "Nobody in the rings", WHITE);
    } else if (p >= 0) {
        disc(9, 9, 4, 4, team_color(team));
        if (mine_turn) snprintf(t, sizeof t, "Your turn!");
        else snprintf(t, sizeof t, "%s's turn", names[m->who[p]]);
        text_at(17, 9, t, mine_turn ? YELLOW : WHITE);
        if (g->end == ENDS - 1) snprintf(t, sizeof t, "Last end, stone %d/%d", (int)g->turn + 1, (int)g->turns);
        else snprintf(t, sizeof t, "End %d, stone %d/%d", (int)g->end + 1, (int)g->turn + 1, (int)g->turns);
        text_at(GW - 4 - text_width(t), 9, t, WHITE);
    }
    // a new end: who has the last stone
    char order[2][48]; // 2 v 2 (0148): who of each team throws first, so nobody wonders whose turn it is
    int lines = 0, wide = 128;
    for (int k = 0; k < 2; k++) if (order_line(g, m, k, me, order[lines], sizeof order[lines])) { if (text_width(order[lines]) > wide) wide = text_width(order[lines]); lines++; }
    if (m->tick - g->end_at < (lines ? 200 : 120) && g->phase == AIM) {
        int gap = lines ? 12 : 15; // closer lines with the order: clear of the news above and the GO! below
        int bw = (wide + 24 + 7) / 8 * 8; // box() draws whole 8 px tiles: round up, so the border is at least 12 px from the text
        if (bw > GW - 8) bw = GW - 8;
        // y 35: 3 px under the news ("Charly takes a break", y 17 to 31)
        box(120 - bw / 2, 35, bw, lines ? 56 : 40);
        if (g->end == ENDS - 1) text(120, 47 - !!lines, "Last end!", DARK);
        else { snprintf(t, sizeof t, "End %d of %d", (int)g->end + 1, (int)ENDS); text(120, 47 - !!lines, t, DARK); }
        team_name(g, m, !g->lead, me, who, sizeof who);
        snprintf(t, sizeof t, "%s throw%s last", who, strcmp(who, "You") ? "s" : "");
        text(120, 47 - !!lines + gap, t, g->lead ? RED : BLUE);
        for (int i = 0; i < lines; i++) text(120, 46 + gap * (2 + i), order[i], DARK);
    }
    // the clock for a slow turn (0137): its last 5 seconds, big over the thrower on a dark box, and in words on the line below the ice
    int hurry = g->phase == AIM && !g->charging && g->t >= THINK - HURRY && p >= 0 && m->here[p];
    if (hurry) {
        seconds_left(t, sizeof t, THINK - g->t);
        int w = text_width(t) * 2 + 8;
        rect(STARTX - 4 - w / 2, MIDY - 44, w, 20, RGB(24, 24, 40));
        text_big(STARTX - 4, MIDY - 28, t, (THINK - g->t) / 10 % 6 ? RED : YELLOW, 2); // a blink each second
    }
    // what to do
    if (mine_turn && g->phase == AIM && hurry) { snprintf(t, sizeof t, "Hold A now! Skipped in %d", (THINK - g->t + 59) / 60); text_at(6, BOT - 9, t, RED); }
    else if (hurry) { snprintf(t, sizeof t, "%s is skipped in %d", names[m->who[p]], (THINK - g->t + 59) / 60); text_at(6, BOT - 9, t, RED); }
    else if (mine_turn && g->phase == AIM) text_at(6, BOT - 9, g->charging ? "Let go of A to slide!" : "+: Aim, curl   Hold A: Power", g->charging ? RED : DARK);
    else if (g->phase == SLIDE && me >= 0 && m->here[me] && same_side(g, me, g->thrower) && g->sliding >= 0 && g->s[g->sliding].live && (g->s[g->sliding].vx || g->s[g->sliding].vy))
        text_at(6, BOT - 9, "B B B: Sweep!", RED);
    else if (g->phase == AIM && me >= 0 && m->here[me] && thrower_for(g, m, g->turn + 1) == me) { // "You're up again!" for the second of your 2 stones in a row (2 v 2, 0148)
        int j = g->turn; while (j >= 0 && g->order[j] != g->order[g->turn + 1]) j--;
        text_at(6, BOT - 9, team_size(g, m, g->side[me]) > 1 && thrower_for(g, m, j) == me ? "You're up again!" : "You're next!", DARK);
    }
    // the curl in words, above the hack
    if (g->phase == AIM && p >= 0 && !g->charging && m->here[p]) {
        const char *const curl_name[2 * CURLMAX + 1] = { "Very strong left", "Strong left", "Left", "Straight", "Right", "Strong right", "Very strong right" };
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
    draw_stone(x + 4 + d, y + 18, 1, 0, 0);
    draw_stone(x + 41, y + 10, 0, 0, 0);
}

// ---- CPUs and the how-to page
// aim: half pixels off the middle, power: of FULL. errors: how far off they may be
static int player(const Curl *g, const Match *m, int p, int aim_err, int power_err, int blunders, int line) {
    int k = g->end * 16 + g->turn;
    if (g->phase == SLIDE) {
        const Stone *s = g->sliding >= 0 ? &g->s[g->sliding] : NULL;
        if (!s || !s->live || (!s->vx && !s->vy) || !same_side(g, p, g->thrower)) return 0;
        int v = isqrt((int64_t)s->vx * s->vx + (int64_t)s->vy * s->vy), ahead = (int)((int64_t)v * v / (2 * FR) * s->vx / (v ? v : 1));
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
// How good it is this game (0144): cpu_form() (f, -2 to 2) makes each step aim and throw about 1/8 closer (or farther off)
static int cpu(const void *state, const Match *m, int p) { int f = cpu_form(m, p); return player(state, m, p, 28 - f * 28 / 8, 130 - f * 130 / 8, 5, -1); }
static int demo(const void *state, const Match *m, int p, int line) { return player(state, m, p, 12, 50, 0, line); }

static int fun(const void *state, const Match *m, char *t, int size) { // the closest stone of the game
    const Curl *g = state;
    if (!g->closest) return 0;
    int px = (g->closest - 1 + S / 2) / S;
    if (!px) snprintf(t, size, "%s's stone hit the middle!", names[m->who[g->closest_by]]);
    else snprintf(t, size, "Closest stone: %s, %d px off", names[m->who[g->closest_by]], px);
    return 1;
}

// TEAMS_ALWAYS: red against blue, 1 v 1 or 2 v 2. .balance: 3 people in random teams get a CPU, so it's 2 v 2. .even: always random teams, so never 2 v 1 or 3 v 1
const GameDef game_curling = { "Curling", "Slide closest to the middle!", { "+: Up/Down aim, Left/Right curl", "A: Hold, let go to slide", "B: Mash to sweep it farther" },
                             4, 0, SONG_BIGBALL, GAME(Curl), start, step, draw, TEAMS_ALWAYS, icon, demo, cpu, .charge = 1, .shows = SHOWS_SCORE, .unit = "points",
                             .own = "points", .balance = 1, .even = 1, .fun = fun };
