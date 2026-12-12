// Penguin Slide (versus): everyone belly-slides down their own icy lane toward the end of the dock, all at once.
// Hold A: run, flop on your belly and glide (the speed tops out quickly, so it's steady and easy to read). Let go of A: you brake
// and slide on a bit. Past the edge: splash, no points. Five rounds; the closest gets 3 points, the second 2 (not with two people),
// everyone else still on the dock 1. The last round counts double. The ice changes every round: normal, smooth (you slide farther)
// or fresh snow (you stop sooner), and the dock is a bit longer or shorter. One button, everyone at once, one screen.
// Round 1 starts right after the room's own 3, 2, 1 (it only shows "GO!"); rounds 2 to 5 count "Ready... Set... GO!" first.
// Teams (0142, .add_up): the same rounds and points, but everyone's points go in m->own and the team's score is its people's
// points added up (the room evens the teams with CPUs). The lanes show your own points, the top right the two teams' totals.
#include "../park.h"

enum { ROUNDS = 5, READY = 110, LIMIT = 8 * 60, REVEAL = 240, SHOWN = 30, // frames: before GO, to get going, the answer, when the points show
       START = 44, FLOP = 16, ACC = 8, TOP = 320,                         // pixels: where you stand, how far you run before the flop; speed in 1/256 px a frame
       FIELD_Y = 26, FIELD_H = 132, CM = 4, NOSE = 7 }; // the lanes, top to bottom. A pixel is 4 cm. NOSE: from the middle of the picture to the nose
enum { GET_READY, RUN, ANSWER };
enum { ICE, SMOOTH, SNOW };                                               // kinds of rounds
enum { WAIT, GO, BRAKE, STOPPED, SPLASH, LATE };                          // a slider
typedef struct {
    int32_t x, v, st, t;                // x is the slider's nose, 1/256 px: past the edge is a splash. t: frames in this state
    int32_t place, points;              // this round: how many stopped closer, and what they got
} Slider;
typedef struct {
    int32_t round, phase, t, first;
    int32_t kind, edge, brake;          // edge in pixels; brake in 1/256 px a frame, every frame
    int32_t lanes, lane[MAXP];          // lane + 1, 0: not playing
    Slider s[MAXP];
    int32_t close, close_who;           // the closest stop of the game (1/256 px from the edge, + 1; 0: none) and whose, for the results page (0140)
} Penguin;

static const int brakes[3] = { 3, 2, 5 };
static void next_round(Penguin *g, Match *m) {
    g->phase = g->round == 0 ? RUN : GET_READY; // the room has just counted 3, 2, 1 and said GO, so round 1 goes at once (0139)
    g->t = 0;
    g->kind = g->round == 0 ? ICE : g->round < ROUNDS - 1 ? (g->first + g->round) % 3 : rnd(m, 3);
    g->edge = g->round == 0 ? 196 : 178 + rnd(m, 4) * 8;
    g->brake = brakes[g->kind];
    for (int p = 0; p < MAXP; p++) g->s[p] = (Slider){ START * ONE, 0, WAIT, 0, 0, 0 };
}
static void start(void *state, Match *m) {
    Penguin *g = state;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) g->lane[p] = ++g->lanes;
    g->first = rnd(m, 3);
    next_round(g, m);
}

static int last_round(const Penguin *g) { return g->round == ROUNDS - 1; }
static int off(const Penguin *g, int p) { return g->s[p].st == STOPPED ? g->edge * ONE - g->s[p].x : 1 << 30; } // 1/256 px from the edge
static int stops_at(const Penguin *g, const Slider *s) { return s->x + s->v * s->v / (2 * g->brake); } // if you let go now

static void give_points(Penguin *g, Match *m) {
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        Slider *s = &g->s[p];
        for (int q = 0; q < MAXP; q++) s->place += m->here[q] && off(g, q) < off(g, p);
        s->points = s->st != STOPPED ? 0 : !s->place ? 3 : s->place == 1 && m->players > 2 ? 2 : 1;
        s->points *= last_round(g) ? 2 : 1;
        if (s->st == STOPPED && (!g->close || off(g, p) < g->close - 1)) { g->close = off(g, p) + 1; g->close_who = p; } // only counted
        if (m->teams) m->own[p] += s->points; else m->score[p] += s->points;
    }
    team_sum(m); // teams: everyone's score is their team's points added up (nothing when alone)
}

static void step(void *state, Match *m) {
    Penguin *g = state;
    g->t++;
    if (g->phase == GET_READY) {
        if (g->t == 1) sfx(m, last_round(g) ? SFX_WHISTLE : SFX_SELECT, EVERYONE);
        if (g->t == READY - 60 || g->t == READY - 30) sfx(m, SFX_COUNTDOWN, EVERYONE);
        if (g->t < READY) return;
        g->phase = RUN;
        g->t = 0;
        sfx(m, SFX_GO, EVERYONE);
    } else if (g->phase == RUN) {
        int busy = 0;
        for (int p = 0; p < MAXP; p++) {
            if (!m->here[p]) continue;
            Slider *s = &g->s[p];
            int held = m->held[p] & BTN_A;
            s->t++;
            if (s->st == WAIT) {
                if (held) { s->st = GO; s->t = 0; }
                else if (g->t >= LIMIT) { s->st = LATE; s->t = 0; sfx(m, SFX_MISS, p); }
            } else if (s->st == GO && !held) { s->st = BRAKE; s->t = 0; sfx(m, SFX_SNOW_ROLL, p); }
            if (s->st == GO) {
                s->v = s->v + ACC < TOP ? s->v + ACC : TOP;
                if (s->x < (START + FLOP) * ONE && s->x + s->v >= (START + FLOP) * ONE) sfx(m, SFX_WHOOSH, p); // the belly flop
            } else if (s->st == BRAKE) {
                s->v -= g->brake;
                if (s->v <= 0) { s->v = 0; s->st = STOPPED; s->t = 0; sfx(m, SFX_LAND, p); }
            } else if (s->st == SPLASH) s->v = s->t < 24 ? s->v * 7 / 8 : 0;
            s->x += s->v;
            if ((s->st == GO || s->st == BRAKE) && s->x > g->edge * ONE) { s->st = SPLASH; s->t = 0; sfx(m, SFX_SPLASH, EVERYONE); }
            busy += s->st == WAIT || s->st == GO || s->st == BRAKE || (s->st == SPLASH && s->t < 40) || (s->st == STOPPED && s->t < 20);
        }
        if (busy) return;
        give_points(g, m);
        g->phase = ANSWER;
        g->t = 0;
    } else {
        if (g->t == SHOWN) {
            int best = 0;
            for (int p = 0; p < MAXP; p++) best |= m->here[p] && g->s[p].st == STOPPED;
            sfx(m, best ? SFX_CHEER : SFX_AWW, EVERYONE);
            for (int p = 0; p < MAXP; p++) if (m->here[p] && g->s[p].st == STOPPED && g->s[p].place) sfx(m, SFX_POINT, p);
        }
        if (g->t < REVEAL) return;
        if (last_round(g)) m->over = 1;
        else { g->round++; next_round(g, m); }
    }
}

// ---- the picture
static const char *const peng[2][12] = { // a penguin in a Santa hat, flippers down and up
    { "....RRw..", "...RRRR..", "..wwwwww.", "..kkkkk..", ".kkwkwkk.", ".kkkOkkk.", "kkwwwwwkk", "kkwwwwwkk", ".kwwwwwk.", ".kwwwwwk.", "..kkkkk..", "..OO.OO.." },
    { "....RRw..", "...RRRR..", "..wwwwww.", "k.kkkkk.k", "kkkwkwkkk", ".kkkOkkk.", "..wwwwww.", ".kwwwwwk.", ".kwwwwwk.", ".kwwwwwk.", "..kkkkk..", "..OO.OO.." } };
#define WATER RGB(40, 96, 176)

static void cm_text(char *t, int size, int off) { // 1/256 px from the edge as "12 cm" or "1.24 m"
    int cm = clampi(off, 0, 9999 * ONE) * CM / ONE;
    if (cm >= 100) snprintf(t, size, "%d.%02d m", cm / 100, cm % 100);
    else snprintf(t, size, "%d cm", cm);
}
static int lane_y(const Penguin *g, int p, int *h) { // the middle of p's lane
    int n = g->lanes ? g->lanes : 1, hh = FIELD_H / n, top = FIELD_Y + (FIELD_H - hh * n) / 2;
    if (h) *h = hh;
    return top + (g->lane[p] - 1) * hh + hh / 2;
}

static void scenery(const Penguin *g, const Match *m, int me) {
    int e = g->edge;
    // sky and the far shore
    rect(0, 0, GW, 8, RGB(88, 128, 208)); rect(0, 8, GW, 8, RGB(112, 152, 224)); rect(0, 16, GW, FIELD_Y - 16, RGB(136, 176, 232));
    for (int i = 0; i < 9; i++) disc(i * 31 + 8, FIELD_Y - 2, 20 + i * 7 % 9, 7 + i * 5 % 4, RGB(224, 236, 248)); // snowy hills
    // the water, all the way down the right
    rect(e, FIELD_Y - 4, GW - e, GH - FIELD_Y + 4, WATER);
    for (int i = 0; i < 18; i++) {
        int y = FIELD_Y + 2 + i * 9, x = e + 6 + (i * 13 + m->tick / 3) % (GW - e + 10);
        rect(x - 6, y, 7, 1, RGB(96, 152, 224)); rect(x - 4, y - 1, 3, 1, RGB(144, 192, 240));
    }
    // two ice floes with penguins watching
    for (int k = 0; k < 2; k++) {
        int fx = GW - 7, fy = k ? 150 : 44, bob = (m->tick / 20 + k) % 2;
        disc(fx, fy + bob, 13, 4, RGB(136, 176, 224)); disc(fx, fy - 1 + bob, 13, 3, RGB(240, 248, 248));
        art(peng[(m->tick / 14 + k * 3) % 5 == 0], 12, fx - 3 + k * 4, fy - 7 + bob, k);
    }
    // the dock: snow on the left, the ice lanes, the end
    rect(0, FIELD_Y - 4, e, FIELD_H + 8, RGB(196, 220, 244));
    rect(0, FIELD_Y - 4, 28, FIELD_H + 8, RGB(240, 244, 252));
    for (int x = 4; x < e - 2; x += 6) disc(x, FIELD_Y - 4, 3, 2, (x / 6 + m->tick / 20) % 4 == 0 ? RGB(248, 200, 48) : (x / 6) % 3 == 0 ? RGB(232, 48, 48) : (x / 6) % 3 == 1 ? RGB(64, 192, 96) : RGB(72, 120, 232)); // lights along the top
    line(0, FIELD_Y - 4, e - 1, FIELD_Y - 4, RGB(40, 72, 56));
    for (int p = 0; p < MAXP; p++) {
        if (!g->lane[p]) continue;
        int h, cy = lane_y(g, p, &h), top = cy - h / 2;
        uint16_t ice = g->kind == SNOW ? (g->lane[p] & 1 ? RGB(236, 240, 248) : RGB(224, 232, 244)) : g->kind == SMOOTH ? (g->lane[p] & 1 ? RGB(168, 216, 248) : RGB(152, 204, 244)) : (g->lane[p] & 1 ? RGB(200, 228, 248) : RGB(184, 216, 244));
        rect(28, top, e - 28, h, ice);
        if (g->kind != SNOW) for (int i = 0; i < 4; i++) { int sx = 40 + (i * 47 + g->lane[p] * 29) % (e - 60); line(sx, top + 2 + i % 3, sx + 8, top + 2 + i % 3, RGB(232, 244, 252)); } // shine
        else for (int i = 0; i < 6; i++) rect(36 + (i * 31 + g->lane[p] * 17) % (e - 44), top + 2 + i * 5 % (h > 4 ? h - 3 : 1), 2, 1, RGB(200, 212, 232));
        rect(28, top, e - 28, 1, RGB(136, 176, 216));
        for (int d = 8; d <= 48; d += 8) rect(e - d, top, 1, d % 16 ? 2 : 3, RGB(96, 136, 192)); // a ruler near the end
        if (p == me) { // your lane: a gold tint and gold lines, easy to find with 10 lanes
            shade(34, top + 1, e - 36, h - 2, RGB(248, 216, 96), 7);
            rect(34, top, e - 36, 1, RGB(232, 176, 32)); rect(34, top + h - 1, e - 36, 1, RGB(232, 176, 32));
        }
    }
    // the edge: a red line, then the ice drops into the water
    rect(e - 2, FIELD_Y - 4, 2, FIELD_H + 8, RGB(216, 40, 48));
    rect(e, FIELD_Y - 4, 3, FIELD_H + 8, RGB(96, 152, 208));
    // start line, checkered
    for (int y = FIELD_Y - 2; y < FIELD_Y + FIELD_H + 2; y += 3) { rect(28, y, 3, 3, (y / 3) & 1 ? RGB(232, 48, 48) : 0xFFFF); rect(31, y, 3, 3, (y / 3) & 1 ? 0xFFFF : RGB(232, 48, 48)); }
    // the snow bank at the bottom
    rect(0, FIELD_Y + FIELD_H + 4, GW, GH - FIELD_Y - FIELD_H - 4, RGB(240, 244, 252));
    for (int i = 0; i < 12; i++) disc(i * 22 + 6, FIELD_Y + FIELD_H + 5, 12, 3, RGB(240, 244, 252));
}

static void slider(const Penguin *g, const Match *m, int p, int me) {
    const Slider *s = &g->s[p];
    int cy = lane_y(g, p, NULL), x = (s->x >> 8) - NOSE, run = s->x - START * ONE;
    if (s->st == SPLASH) {
        x = clampi(x, g->edge + 10, GW - 26); // all of you in the water, next to the penguins
        int t = s->t, sink = t < 10 ? t : 10, bob = t > 16 ? (t / 12) % 2 : 0;
        if (t < 10) sprite(&art_mini[m->who[p]], MINI_HIT, x, cy - 2 + sink, 1);
        else {
            sprite(&art_mini[m->who[p]], MINI_HIT, x, cy + bob, 1);
            rect(x - 9, cy + 1 + bob, 19, 9, WATER);
            ellipse(x, cy + 2 + bob, 8, 3, shade_of(m, p)); ellipse(x, cy + 1 + bob, 8, 3, color_of(m, p)); // a swim ring
            if (p == me) sprite(&art_arrow, m->tick / 16 & 1, x, cy - 14 + bob, 0);
        }
        if (t < 24) for (int i = 0; i < 5; i++) sprite(&art_puff, t / 8, x - 8 + i * 4, cy - 2 - (i == 2 ? 2 : 1) * (t < 12 ? t : 24 - t) / 2 - abs(i - 2) * 2, i & 1);
        return;
    }
    int f = s->st == WAIT || s->st == LATE ? MINI_SIDE : s->st == GO && run < FLOP * ONE ? MINI_SIDE + walk_frame(s->t * 2) : MINI_LYING, flip = f == MINI_LYING;
    int y = cy - (f == MINI_LYING ? 0 : 3);
    if (g->phase == ANSWER && s->st == STOPPED && !s->place && g->t >= SHOWN) { f = MINI_CHEER; flip = 0; y = cy - 3 - (g->t / 8) % 2 * 2; }
    else if (s->st == STOPPED && s->t > 50) { f = MINI_SIDE; y = cy - 3; flip = 0; } // sits up after a while
    if (s->st == BRAKE) for (int i = 0; i < 3; i++) { int k = (s->t + i * 4) % 12; sprite(&art_puff, k / 4, x + 9 + k / 3, cy + 2 - i * 3 + 3, i & 1); } // snow sprays from the flippers
    if (s->st == GO && run >= FLOP * ONE) for (int i = 0; i < 3; i++) rect(x - 12 - i * 5 - m->tick % 4, cy - 2 + i * 2, 4, 1, RGB(248, 248, 248)); // speed lines
    mini(m, p, f, x, y, flip, me);
}

static void draw(const void *state, const Match *m, int me) {
    const Penguin *g = state;
    char t[48], d[20];
    scenery(g, m, me);
    for (int p = 0; p < MAXP; p++) if (g->lane[p] && m->here[p] && p != me) slider(g, m, p, me);
    if (me >= 0 && g->lane[me] && m->here[me]) slider(g, m, me, me); // yours last: with 10 lanes the people overlap their neighbours
    // the scores, at the start of every lane, and the new points in the water
    for (int p = 0; p < MAXP; p++) {
        if (!g->lane[p] || !m->here[p]) continue;
        int cy = lane_y(g, p, NULL), shown = g->phase == ANSWER && g->t >= SHOWN;
        disc(6, cy, 4, 4, shade_of(m, p)); disc(6, cy, 3, 3, color_of(m, p));
        snprintf(t, sizeof t, "%d", (int)((m->teams ? m->own[p] : m->score[p]) - (g->phase == ANSWER && !shown ? g->s[p].points : 0))); // teams: your own points
        text(19, cy, t, p == me ? RED : DARK);
        if (shown && g->s[p].st == STOPPED) { snprintf(t, sizeof t, "+%d", (int)g->s[p].points); text(clampi((g->s[p].x >> 8) + 15, 0, GW - 12), cy - 1, t, g->s[p].place ? WHITE : YELLOW); }
    }
    // the top line
    static const char *const kinds[3] = { "Ice", "Smooth ice: you slide far!", "Fresh snow: you stop soon" };
    static const char *const short_kinds[3] = { "Ice", "Smooth ice!", "Fresh snow!" }; // teams: shorter, next to the totals
    int mid = 120;
    if (m->teams) { // the teams' points added up, top right: red, then blue. Before they show, without this round's
        int total[2] = { 0, 0 }, right = GW - 3;
        for (int p = 0; p < MAXP; p++) if (m->own[p] != OWN_NONE) total[m->team[p] & 1] += m->own[p] - (g->phase == ANSWER && g->t < SHOWN ? g->s[p].points : 0);
        for (int b = 1; b >= 0; b--) {
            snprintf(t, sizeof t, "%d", (int)total[b]);
            int w = text_width(t) + 8;
            right -= w;
            rect(right, 2, w, 14, b ? RGB(24, 56, 144) : RGB(136, 24, 32)); rect(right + 1, 3, w - 2, 12, b ? RGB(56, 112, 232) : RGB(224, 56, 56));
            text(right + w / 2, 9, t, WHITE);
            if (b) { right -= 9; text(right + 4, 9, "-", WHITE); right -= 1; }
        }
        mid = right / 2 + 1; // the top line in the room that's left
    }
    if (g->phase == ANSWER && g->t >= SHOWN) {
        int winners = 0, who = 0, at = 0;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && g->s[p].st == STOPPED && !g->s[p].place) { winners++; who = m->who[p]; at = off(g, p); }
        cm_text(d, sizeof d, at);
        if (winners == 1) snprintf(t, sizeof t, "Closest: %s, %s", names[who], d);
        else snprintf(t, sizeof t, winners ? "A tie! %s" : "Everyone fell in!", d);
        text(mid, 9, t, YELLOW);
    } else {
        if (last_round(g)) snprintf(t, sizeof t, m->teams ? "Last round: double!" : "Last round: double points!");
        else if (g->kind == ICE) snprintf(t, sizeof t, "Round %d of %d", (int)g->round + 1, ROUNDS);
        else snprintf(t, sizeof t, "Round %d: %s", (int)g->round + 1, (m->teams ? short_kinds : kinds)[g->kind]);
        text(mid, 9, t, last_round(g) ? YELLOW : WHITE);
    }
    if (g->phase == GET_READY && g->t >= READY - 60) text_big(120, 92, g->t < READY - 30 ? "Ready..." : "Set...", WHITE, 2);
    if (g->phase == RUN && g->t < 40) text_big(120, 92, "GO!", YELLOW, 2);
    // your own line at the bottom
    if (me < 0 || !m->here[me] || !g->lane[me]) return;
    const Slider *s = &g->s[me];
    int y = 172;
    if (g->phase == GET_READY) text(120, y, g->kind == SMOOTH ? "Smooth ice: let go sooner!" : g->kind == SNOW ? "Fresh snow: let go later!" : "Hold A to slide, let go to stop", DARK);
    else if (g->phase == RUN) {
        if (s->st == WAIT) { snprintf(t, sizeof t, g->t > LIMIT - 4 * 60 ? "Hold A to go! %d" : "Hold A to go!", (int)(LIMIT - g->t + 59) / 60); text(120, y, t, RED); }
        else if (s->st == GO) text(120, y, "Let go of A to stop!", RED);
        else if (s->st == BRAKE) text(120, y, "Stopping...", DARK);
        else if (s->st == STOPPED) { cm_text(d, sizeof d, off(g, me)); snprintf(t, sizeof t, "You stopped %s from the edge", d); text(120, y, t, DARK); }
        else if (s->st == SPLASH) text(120, y, "Splash! Too far", RED);
        else text(120, y, "Too slow! Next round", RED);
    } else if (g->t >= SHOWN) {
        cm_text(d, sizeof d, off(g, me));
        if (s->st == STOPPED) snprintf(t, sizeof t, "You: %s, +%d", d, (int)s->points);
        text(120, y, s->st == STOPPED ? t : s->st == SPLASH ? "You fell in: no points" : "You didn't slide", s->st == STOPPED && !s->place ? RED : DARK);
    }
}

// ---- the game picker and the how-to
static void icon(int x, int y, int tick) { // someone belly-slides toward the water and stops right at the edge; a penguin cheers
    int k = tick % 150, sx = k < 70 ? 8 + k * (70 * 2 - k) * 16 / 4900 : 24, cheer = k >= 80 && k / 8 % 2;
    rect(x, y, 48, 10, RGB(112, 152, 224));
    disc(x + 10, y + 10, 12, 4, RGB(224, 236, 248)); disc(x + 34, y + 10, 10, 3, RGB(224, 236, 248));
    rect(x, y + 10, 38, 22, RGB(184, 216, 244)); rect(x + 38, y + 10, 10, 22, WATER);
    rect(x + 36, y + 10, 2, 22, RGB(216, 40, 48));
    rect(x + 39 + tick / 6 % 6, y + 26, 3, 1, RGB(144, 192, 240));
    line(x + 4, y + 14, x + 12, y + 14, RGB(232, 244, 252)); line(x + 16, y + 28, x + 26, y + 28, RGB(232, 244, 252));
    sprite(&art_mini[ADAM], k >= 80 ? MINI_SIDE : MINI_LYING, x + sx + 2, y + 21 - (k >= 80) * 2, k < 80);
    if (k > 20 && k < 70) rect(x + sx - 12, y + 20, 4, 1, 0xFFFF);
    disc(x + 43, y + 20, 5, 2, RGB(240, 248, 248));
    art(peng[cheer], 12, x + 43, y + 13 + (k >= 80 && !cheer), 1);
}

// The how-to: 4 people. Seat by seat, how far from the edge (pixels) they aim to stop; below 0 they fall in
static int demo(const void *state, const Match *m, int p, int line) {
    static const int8_t aim[4][4] = { { 6, 18, -10, 30 }, { 10, 4, 22, 14 }, { 2, 12, 26, 40 }, { -14, 8, -24, 16 } };
    const Penguin *g = state;
    const Slider *s = &g->s[p];
    (void)m;
    if (g->phase != RUN || g->t < 6 + p * 7) return 0;
    if (s->st == WAIT) return BTN_A;
    return s->st == GO && stops_at(g, s) < (g->edge - aim[line + 1][p & 3]) * ONE ? BTN_A : 0;
}

// A CPU waits a moment, slides, and lets go when it thinks it will stop a little before the edge. It misjudges by a lot:
// often too early, sometimes too late (a splash). A first-time player beats it about half the time.
// Its form (0144): how far off its aim is, an eighth less or more a step (and the scare of the water with it)
static int luck(uint32_t seed, int a, int b, int n) { uint32_t h = (seed ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
static int cpu(const void *state, const Match *m, int p) {
    const Penguin *g = state;
    const Slider *s = &g->s[p];
    uint32_t seed = m->luck + g->round * 7919u + g->edge * 31u;
    if (g->phase != RUN) return 0;
    if (s->st == WAIT) return g->t >= 10 + luck(seed, p, 1, 40) ? BTN_A : 0;
    if (s->st != GO) return 0;
    int aim = luck(seed, p, 2, 40) - 12;                       // -12 to 27 pixels before the edge
    if (!luck(seed, p, 3, 6)) aim += 20 + luck(seed, p, 4, 30); // scared of the water
    aim = aim * (8 - cpu_form(m, p)) / 8;
    return stops_at(g, s) < (g->edge - aim) * ONE ? BTN_A : 0;
}

// Records (0140): your own points, also in teams (where m->score is the team's)
static int own_points(const void *state, const Match *m, int p) { (void)state; return m->teams ? m->own[p] : m->score[p]; }

// The results page's fun line (0140): the closest stop of the game, if it was under a metre
static int fun(const void *state, const Match *m, char *t, int size) {
    const Penguin *g = state;
    char d[16];
    if (!g->close || (g->close - 1) * CM / ONE >= 100) return 0;
    cm_text(d, sizeof d, g->close - 1);
    snprintf(t, size, "Closest stop: %s, %s", names[m->who[g->close_who]], d);
    return 1;
}

const GameDef game_penguin = { "Penguin Slide", "Stop closest to the edge!", { "Hold A: Run and belly-slide", "Let go of A to stop", "Too far? Splash! No points" },
                               10, 0, SONG_FLAPPY, GAME(Penguin), start, step, draw, TEAMS_CAN, icon, demo, cpu, .charge = 1, .shows = SHOWS_SCORE, .unit = "points", .unused = BTN_B,
                               .best = BEST_SCORE, .best_of = own_points, .fun = fun,
                               .own = "points", .add_up = 1, .team_goal = "Most points together wins!" };
