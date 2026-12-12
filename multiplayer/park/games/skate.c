// Skate Race (versus, up to 10): top-down speed skating around one oval that is always fully in the picture. 2 laps (0134; it was 3), first one wins.
// Left and Right on the D-pad are your two feet: mash them one after the other, as fast as you can (0132). Every stroke with the other
// foot pushes you on; the same foot twice does nothing, and so does pressing both at once. Each push is a little smaller the faster you
// already go, so very fast mashing pays, but not endlessly. Whoever is behind gets up to 10% more push. With more than 5 people they
// start in two rows (the back row, a different one each race, has 14 px further to go), and skaters step sideways to make room, so a
// pack spreads over the ice. A race takes about 35 seconds (2 laps). It ends 10 seconds after the first finish, or after 2 minutes. The results
// show each time and the gap to 1st; who didn't finish is placed by how far they got.
// In teams (0142, .add_up): the race is the same, but your place over the line is points for your team (N people: 1st N, 2nd N-1 ... last 1; not
// over the line when it ends: 0), and the team with the most points wins. The room evens the teams with CPUs. Skaters wear the team's color, and
// after the start the team points show at the bottom left. Your own place ("3rd") and time stay yours, and a best is still your own time.
#include "../park.h"

enum { CX = 120, CY = 90, A = 46, R = 50, W = 18, // the oval: two straights 2A long, two half circles of radius R; the ice is 2W wide
       S = 2 * A, C = 157, HALF = S + C, LAP = 2 * HALF, LAPS = 2, START_S = 34, // C: the length of a corner, pi R
       PUSH = 26, TOP = 300, BAR_W = 64, // a stroke adds PUSH * (TOP - v) / TOP to v
       LAST = 120 * 60, WAIT = 10 * 60,
       EDGE = W - 4, ROOM_ALONG = 14, ROOM_ACROSS = 9 }; // EDGE: the furthest a skater goes from the middle line. ROOM: how close two skaters get
enum { W_NONE, W_FOOT, W_LAP, W_LAST };
typedef struct {
    int32_t prog, v, fin, last; // prog: how far along the race, in 1/256 px. last: the frame of the last stroke
    int16_t word_t, kick;       // frames: word left, stroke picture
    int8_t lane, home;          // where across the ice, in px from the middle line; home: where you start and drift back to
    uint8_t foot, word;         // foot: 1 left, 2 right, the last one used
    uint16_t strokes;
    int32_t lap_t;              // the frame this lap started, for the fastest lap (0140; only counted, never used in the race)
    int32_t key;                // the place: how far (still racing) or when they crossed the line (much bigger). Alone it is m->score
} Skater;
typedef struct {
    Skater s[MAXP];
    int32_t first; // the frame of the first finish
    int32_t best_lap, lap_who; // the fastest lap so far in frames (0: none yet) and whose, for the results page
} Skate;

// ---- the oval. s is along the middle line from the left end of the bottom straight, going right (counter-clockwise on screen); d is outwards
static int fsin(int a256) { int a = a256 >> 8 & 255, f = a256 & 255; return (isin(a) * (256 - f) + isin(a + 1) * f) >> 8; } // a256: angle * 256
static void spot(int32_t s, int d, int *x, int *y, int *head) { // x, y in 1/256 px; head: the way you go, 0 right, 64 down
    s %= LAP * ONE;
    if (s < 0) s += LAP * ONE;
    int half = s >= HALF * ONE, u = s - half * HALF * ONE, px, py, h;
    if (u < S * ONE) { px = (CX - A) * ONE + u; py = (CY + R + d) * ONE; h = 0; }
    else {
        int th = 64 * 256 - (int)((int64_t)(u - S * ONE) * 128 / C);
        px = (CX + A) * ONE + (R + d) * fsin(th + 64 * 256); py = CY * ONE + (R + d) * fsin(th);
        h = ((th >> 8) - 64) & 255;
    }
    if (half) { px = 2 * CX * ONE - px; py = 2 * CY * ONE - py; h = (h + 128) & 255; }
    *x = px; *y = py; *head = h;
}

static void start(void *state, Match *m) {
    Skate *g = state;
    int n = 0, k = 0;
    for (int p = 0; p < MAXP; p++) n += m->here[p];
    int row = n > 5 ? (n + 1) / 2 : n, gap = row > 1 ? clampi(2 * EDGE / (row - 1), 3, 14) : 0; // more than 5: two rows
    for (int p = 0; p < MAXP; p++) {
        Skater *s = &g->s[p];
        s->last = -99;
        if (!m->here[p]) continue;
        int i = (k + (uint32_t)m->luck % n) % n, odd = i / row; // who starts in the 2nd row (a few px further to go) changes every race
        i %= row;
        s->lane = s->home = -gap * (row - 1) / 2 + gap * i + (odd && n % 2 ? gap / 2 : 0);
        s->prog = -odd * ROOM_ALONG * ONE;
        k++;
    }
}

static void say(Skater *s, int word) { s->word = word; s->word_t = 50; }

static void move(Skate *g, Match *m, int p, int32_t leader) {
    Skater *s = &g->s[p];
    int pressed = s->fin ? 0 : m->pressed[p] & (BTN_LEFT | BTN_RIGHT);
    if (s->word_t) s->word_t--;
    if (s->kick) s->kick--;
    if (pressed == BTN_LEFT || pressed == BTN_RIGHT) { // both at once: nothing
        int foot = pressed == BTN_LEFT ? 1 : 2;
        if (foot == s->foot) { if (s->word != W_FOOT || s->word_t < 30) say(s, W_FOOT); } // the same foot twice: no push. No sound, "Other foot!" is enough
        else {
            int push = PUSH * clampi(TOP - s->v, 0, TOP) / TOP;
            push += push * clampi(leader - s->prog, 0, 200 * ONE) / (2000 * ONE); // catch-up
            s->v += push; s->foot = foot; s->last = m->tick; s->kick = 6; s->strokes++;
            if (s->strokes % 4 == 0) sfx(m, SFX_WHOOSH, p);
        }
    }
    // gliding
    s->v -= (s->v * 40 + 2048) >> 12;
    if (s->fin) s->v -= s->v / 40;
    if (s->v < 0) s->v = 0;
    int lap = s->prog / (LAP * ONE);
    s->prog += s->v;
    if (!s->fin && s->prog / (LAP * ONE) != lap) { // a lap done (the last one too): only counted for the results page
        int took = m->tick + 1 - s->lap_t;
        if (!g->best_lap || took < g->best_lap) { g->best_lap = took; g->lap_who = p; }
        s->lap_t = m->tick + 1;
    }
    if (!s->fin && s->prog / (LAP * ONE) != lap && s->prog < LAPS * LAP * ONE) { say(s, lap + 2 == LAPS ? W_LAST : W_LAP); sfx(m, SFX_POINT, p); }
}

// Make room: a skater who has someone just ahead or behind in nearly the same lane steps sideways, away from them, so a pack spreads
// across the ice and every skater stays visible. With nobody close, you drift slowly back to your own lane.
static void make_room(Skate *g, const Match *m) {
    for (int p = 0; p < MAXP; p++) {
        Skater *s = &g->s[p];
        if (!m->here[p]) continue;
        int away = 0;
        for (int q = 0; q < MAXP; q++) {
            if (q == p || !m->here[q]) continue;
            int d = ((s->prog - g->s[q].prog) >> 8) % LAP, side = s->lane - g->s[q].lane;
            if (d > LAP / 2) d -= LAP; else if (d < -LAP / 2) d += LAP;
            if (abs(d) < ROOM_ALONG && abs(side) < ROOM_ACROSS) away += side > 0 || (side == 0 && p > q) ? 1 : -1;
        }
        if (away > 0 && s->lane < EDGE && m->tick % 2 == 0) s->lane++;
        else if (away < 0 && s->lane > -EDGE && m->tick % 2 == 0) s->lane--;
        else if (!away && s->lane != s->home && m->tick % 8 == 0) s->lane += s->lane < s->home ? 1 : -1;
    }
}

static void step(void *state, Match *m) {
    Skate *g = state;
    int32_t leader = 0;
    int racing = 0, last = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && !g->s[p].fin && g->s[p].prog > leader) leader = g->s[p].prog;
    for (int p = 0; p < MAXP; p++) {
        Skater *s = &g->s[p];
        if (!m->here[p]) continue;
        move(g, m, p, leader);
        if (!s->fin && s->prog >= LAPS * LAP * ONE) {
            s->fin = m->tick + 1;
            m->shown[p] = s->fin; // the results: the time, and the gap to 1st (also in teams: a best is your own time)
            s->key = 100000000 - s->fin * 4096 + clampi((s->prog - LAPS * LAP * ONE) * 4095 / (s->v + 1), 0, 4095); // the same frame: who crossed first
            sfx(m, SFX_RECORD, p);
            if (!g->first) { g->first = s->fin; sfx(m, SFX_BELLS, EVERYONE); sfx(m, SFX_CHEER, p); }
        }
        if (!s->fin) s->key = s->prog >> 8;
        if (!m->teams) m->score[p] = s->key;
        racing += !s->fin;
        if (s->fin > last) last = s->fin;
    }
    if (m->teams) { // teams (0142): a place over the line is points for your team, 1st of N gets N ... last 1; not over the line: 0
        for (int p = 0; p < MAXP; p++) {
            int n = 1;
            for (int q = 0; q < MAXP; q++) n += g->s[q].fin && g->s[q].key > g->s[p].key;
            m->own[p] = g->s[p].fin ? place_points(m, n) : 0;
        }
        team_sum(m);
    }
    make_room(g, m);
    int left = g->first ? g->first + WAIT - m->tick : 9999;
    if (racing && left <= 180 && left > 0 && left % 60 == 0) sfx(m, SFX_COUNTDOWN, EVERYONE);
    if (left <= 0 || m->tick >= LAST || (!racing && m->tick > last + 100)) m->over = 1;
}

// ---- the picture
#define SNOW RGB(236, 242, 250)
#define INK RGB(32, 24, 40)
#define ICE RGB(196, 228, 248)
static const char *const tree_art[] = {
    "........Y........",
    ".......YYY.......",
    "........Y........",
    ".......gGg.......",
    "......gGGGg......",
    ".....gGRGGGg.....",
    "......gGGGg......",
    ".....gGGGGYg.....",
    "....gGGBGGGGg....",
    ".....gGGGGGg.....",
    "....gGYGGGRGg....",
    "...gGGGGGGGGGg...",
    "....gGGGBGGGg....",
    "...gGRGGGGGYGg...",
    "..gGGGGGGGGGGGg..",
    ".gGGGBGGGRGGGGGg.",
    "..gggggggggggggg.",
    ".......nNn.......",
    ".......nNn.......",
    ".....RRRrBBBb....",
    ".....RYRrBwBb....",
    ".....rrrrbbbb....",
};

static int ext(int dy, int r) { return abs(dy) > r ? -1 : A + isqrt((int64_t)r * r - dy * dy); } // how far out from CX a circle of radius r reaches in this row
static void band(int y, int r, int color) { int e = ext(y - CY, r); if (e >= 0) rect(CX - e, y, 2 * e + 1, 1, color); }

static int place(const Skate *g, const Match *m, int p) { int n = 1; for (int q = 0; q < MAXP; q++) n += m->here[q] && g->s[q].key > g->s[p].key; return n; } // your own place in the race, also in teams
// Teams (0142): the teams' points so far, a red and a blue box with the numbers, from x on
static void team_score(const Match *m, int x, int cy) {
    int total[2] = { 0, 0 };
    char t[8];
    for (int p = 0; p < MAXP; p++) total[m->team[p] & 1] = m->score[p]; // team_sum() gave every seat its team's points
    for (int b = 0; b < 2; b++) {
        snprintf(t, sizeof t, "%d", total[b]);
        int w = text_width(t) + 8;
        rect(x - 1, cy - 8, w + 2, 16, INK); rect(x, cy - 7, w, 14, b ? RGB(56, 112, 232) : RGB(224, 56, 56)); text(x + w / 2, cy, t, WHITE);
        x += w + 2;
        if (!b) { text(x + 4, cy, "-", WHITE); x += 10; }
    }
}
static void nth(char *t, int size, int n) { snprintf(t, size, "%d%s", n, n == 1 ? "st" : n == 2 ? "nd" : n == 3 ? "rd" : "th"); }
static void rink(int tick) {
    fill(SNOW);
    for (int i = 0; i < 60; i++) rect((i * 97 + 13) % GW, 18 + i * 53 % 150, 2, 1, RGB(208, 220, 240)); // snow specks
    for (int y = CY - R - W - 6; y <= CY + R + W + 6; y++) {
        int dy = abs(y - CY);
        band(y, R + W + 5, INK);
        band(y, R + W + 4, RGB(208, 40, 48)); // the red boards
        band(y, R + W + 2, RGB(248, 248, 248));
        band(y, R + W + 1, RGB(104, 136, 192));
        band(y, R + W, ICE);
        if (dy >= R - W - 1 && dy <= R + W) rect(CX - A, y, 2 * A + 1, 1, ICE); // the straights
        band(y, R - W, RGB(88, 128, 200));
        band(y, R - W - 1, RGB(248, 248, 248));
        band(y, R - W - 2, SNOW);
    }
    for (int i = 0; i < 50; i++) { // scratches in the ice
        int x, y, h, k = i * 7919 % LAP;
        spot(k * ONE, (i * 13 % 31) - 15, &x, &y, &h);
        rect((x >> 8) - 2, y >> 8, 5, 1, RGB(224, 244, 252));
    }
    for (int k = 0; k < LAP; k += 9) { int x, y, h; spot(k * ONE, 0, &x, &y, &h); rect(x >> 8, y >> 8, 2, 1, RGB(164, 200, 236)); } // the middle line
    for (int c = 0; c < 2; c++) for (int i = 0; i < 3; i++) { // arrows in the corners: the way to go
        int x, y, h;
        spot((c * HALF + S + 30 + i * 48) * ONE, 0, &x, &y, &h);
        x >>= 8; y >>= 8;
        int tx = x + (icos(h) * 4 >> 8), ty = y + (isin(h) * 4 >> 8); // a chevron: the tip in front, the wings behind
        for (int k = -1; k <= 1; k += 2) {
            int wx = x - (icos(h) * 3 >> 8) - (isin(h) * 5 * k >> 8), wy = y - (isin(h) * 3 >> 8) + (icos(h) * 5 * k >> 8);
            line(tx, ty, wx, wy, RGB(168, 160, 232)); line(tx + 1, ty, wx + 1, wy, RGB(168, 160, 232));
        }
    }
    // start and finish: a checkered line across the bottom straight
    for (int y = CY + R - W; y <= CY + R + W; y++) for (int c = 0; c < 2; c++) rect(CX - A + START_S + c * 3 - 3, y, 3, 1, ((y - CY) / 3 + c) & 1 ? INK : RGB(248, 248, 248));
    // the middle: a tree with lights around the edge
    for (int k = 0; k < LAP; k += 14) {
        int x, y, h;
        spot(k * ONE, -W - 4, &x, &y, &h);
        rect((x >> 8) - 1, (y >> 8) - 1, 3, 3, (k / 14 + tick / 20) % 3 == 0 ? RGB(248, 216, 64) : (k / 14) & 1 ? RGB(232, 56, 56) : RGB(72, 200, 96));
    }
    art(tree_art, 22, CX - 52, CY - 1, 0); art(tree_art, 22, CX + 52, CY - 1, 1);
    sprite(&art_obstacles, 0, 12, 160, 0); sprite(&art_obstacles, 1, 228, 160, 1);
}

static void pointer(int x, int y, int way, int color) { // a small triangle pointing left (0) or right (1)
    for (int e = 1; e >= 0; e--) for (int i = -e; i < 5 + e; i++) { int half = i + e; rect(x + (way ? 2 - i : i - 2), y - half, 1, half * 2 + 1, e ? INK : color); }
}

static void draw(const void *state, const Match *m, int me) {
    const Skate *g = state;
    static const char *const words[] = { "", "Other foot!", "Next lap!", "Last lap!" };
    char t[32];
    rink(m->tick);
    // the middle: your lap, big
    int eye = me >= 0 && m->here[me] ? me : -1;
    if (eye < 0) for (int p = 0; p < MAXP; p++) if (m->here[p] && (eye < 0 || g->s[p].key > g->s[eye].key)) eye = p; // watching: the leader
    if (eye >= 0) {
        const Skater *s = &g->s[eye];
        int lap = clampi(s->prog / (LAP * ONE) + 1, 1, LAPS);
        if (s->fin) nth(t, sizeof t, place(g, m, eye)); else snprintf(t, sizeof t, "%d/%d", lap, LAPS);
        text(CX, CY - 19, s->fin ? "Finished" : lap == LAPS ? "Last lap" : "Lap", lap == LAPS || s->fin ? RED : DARK);
        text_big(CX, CY + 7, t, lap == LAPS || s->fin ? RED : DARK, 2);
    }
    // everyone, from the back (top) to the front
    int who[MAXP], ys[MAXP], xs[MAXP], hs[MAXP], n = 0;
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        const Skater *s = &g->s[p];
        int x, y, h, i = n++;
        spot(START_S * ONE + s->prog, clampi(s->lane, -W + 2, W - 2), &x, &y, &h);
        while (i > 0 && ys[i - 1] > y) { who[i] = who[i - 1]; ys[i] = ys[i - 1]; xs[i] = xs[i - 1]; hs[i] = hs[i - 1]; i--; }
        who[i] = p; ys[i] = y; xs[i] = x; hs[i] = h;
    }
    for (int k = 0; k <= n; k++) { // you last, with a yellow outline, so you stand out of a pack
        int i = k < n ? k : 0;
        while (k == n && i < n && who[i] != me) i++;
        if (i >= n || (k < n && who[i] == me)) continue;
        int p = who[i], x = xs[i] >> 8, y = (ys[i] >> 8) - 5, h = hs[i];
        const Skater *s = &g->s[p];
        int right = h < 32 || h >= 224, left = h >= 96 && h < 160, f = right || left ? MINI_SIDE : h < 96 ? MINI_DOWN : MINI_UP, flip = left;
        if (s->fin && s->v < 60) { f = MINI_CHEER; y -= m->tick / 8 % 2; flip = 0; }
        else f += s->kick ? s->foot : 0;
        if (p == me) for (int d = 0; d < 9; d++) if (d != 4) sprite_flat(&art_mini[m->who[p]], f, x + d % 3 - 1, y + d / 3 - 1, flip, RGB(248, 224, 48));
        mini(m, p, f, x, y, flip, me);
    }

    // top: lap, time, place
    rect(0, 0, GW, 16, RGB(24, 32, 80)); rect(0, 16, GW, 1, INK);
    for (int i = 0; i < 12; i++) rect((i * 41 + 7) % GW, 2 + i * 5 % 11, 1, 1, (m->tick / 20 + i) % 5 ? RGB(136, 152, 216) : RGB(248, 248, 248));
    int left = g->first ? (g->first + WAIT - m->tick + 59) / 60 : 99;
    if (eye >= 0) {
        const Skater *s = &g->s[eye];
        if (s->fin) snprintf(t, sizeof t, "Done!"); else snprintf(t, sizeof t, "Lap %d/%d", clampi(s->prog / (LAP * ONE) + 1, 1, LAPS), LAPS);
        text_at(6, 8, t, s->prog / (LAP * ONE) == LAPS - 1 && !s->fin ? YELLOW : WHITE);
        if (m->tick > 60 || s->fin) { nth(t, sizeof t, place(g, m, eye)); text(GW - 20, 8, t, place(g, m, eye) == 1 ? YELLOW : WHITE); }
        int c = (s->fin ? s->fin : m->tick) * 100 / 60;
        if (left <= WAIT / 60 && left > 0 && !s->fin && !m->over) snprintf(t, sizeof t, "Ends in %d", left);
        else snprintf(t, sizeof t, "%d.%02d s", c / 100, c % 100);
        text(120, 8, t, s->fin ? YELLOW : WHITE);
    }

    // bottom: your speed, and which foot is next
    rect(0, 164, GW, 16, RGB(24, 32, 80)); rect(0, 164, GW, 1, INK);
    if (me >= 0 && m->here[me]) {
        const Skater *s = &g->s[me];
        int x0 = 88, w = BAR_W, fill = clampi(s->v * w / 220, 0, w);
        rect(x0 - 1, 167, w + 2, 10, INK);
        rect(x0, 168, w, 8, RGB(56, 64, 104));
        for (int i = 0; i < fill; i++) rect(x0 + i, 168, 1, 8, i < w / 2 ? RGB(80, 200, 96) : i < w * 4 / 5 ? RGB(232, 192, 64) : RGB(240, 96, 64));
        int next = s->foot == 1 ? 2 : s->foot == 2 ? 1 : 0, bob = m->tick / 4 % 2;
        pointer(x0 - 9 - (next != 2) * bob, 172, 0, next != 2 && !s->fin ? RGB(248, 224, 48) : RGB(96, 104, 144));
        pointer(x0 + w + 9 + (next != 1) * bob, 172, 1, next != 1 && !s->fin ? RGB(248, 224, 48) : RGB(96, 104, 144));
        if (s->word_t && s->word) text(202, 172, words[s->word], s->word == W_FOOT ? WHITE : YELLOW);
        else if (m->tick < 240 && !s->fin) text(40, 172, "Left Right", WHITE);
    }
    if (m->teams && (m->tick >= 240 || me < 0 || !m->here[me])) team_score(m, 6, 172); // after the "Left Right" hint
}

// ---- the game picker and the how-to
static void icon(int x, int y, int tick) { // two skaters race round a little oval
    rect(x, y, 48, 32, SNOW);
    disc(x + 24, y + 16, 22, 14, RGB(208, 40, 48));
    disc(x + 24, y + 16, 21, 13, ICE);
    disc(x + 24, y + 16, 11, 5, RGB(88, 128, 200));
    disc(x + 24, y + 16, 10, 4, SNOW);
    rect(x + 23, y + 13, 3, 4, RGB(72, 200, 96)); rect(x + 24, y + 11, 1, 2, RGB(248, 216, 64));
    for (int k = 0; k < 2; k++) {
        int a = (tick * 2 + k * 40) & 255, sx = x + 24 + icos(a) * 15 / 256, sy = y + 16 + isin(a) * 8 / 256 - 5;
        int h = (a + 64) & 255, left = h >= 96 && h < 160, f = h < 32 || h >= 224 || left ? MINI_SIDE : h < 96 ? MINI_DOWN : MINI_UP;
        sprite(&art_mini[k ? ADAM : CHARLY], f + (tick / 8 & 1) + 1, clampi(sx, x + 8, x + 40), clampi(sy, y + 8, y + 24), left);
    }
}

enum { CPU_GAP = 7, CPU_GAP_BAD = 14, CPU_SAME = 30, CPU_SAME_BAD = 70, CPU_REST = 25 }; // frames between strokes; per 1000 for SAME and REST
static int next_foot(const Skater *s) { return s->foot == 1 ? BTN_RIGHT : BTN_LEFT; }
static int same_foot(const Skater *s) { return s->foot == 2 ? BTN_RIGHT : BTN_LEFT; }
static int demo(const void *state, const Match *m, int p, int line) {
    const Skate *g = state;
    const Skater *s = &g->s[p];
    int gap = m->tick - s->last;
    if (s->fin) return 0;
    if (line == 1 && p == 0) return gap >= 3 ? next_foot(s) : 0; // mashing hard: the fastest one
    if (line == 2 && p == 0) return gap >= 10 && gap < 14 ? same_foot(s) : gap >= 18 ? next_foot(s) : 0; // the same foot again: no push, then the other one
    return gap >= 7 + p * 2 ? next_foot(s) : 0;
}

// A CPU has a form for each race (0144: from cpu_form, 26 is its best day, 74 its worst, 50 most often; it was luck 0 to 99). It mashes steadily, a stroke every 5 to 23 frames (slower on a
// bad day), now and then hits the same foot twice (which does nothing) or takes a short rest. Because the form changes from race to race,
// a better player wins more often, step by step: sim.sh against a mashing bot (build/skate-bots/mash.c), a sloppy beginner (about 5
// strokes a second, looking away now and then) wins about 40%, a steady one (7 a second) about 80%, a fast one nearly always.
// Luck: a hash of m->luck, the seat and the stroke
static int luck(const Match *m, int p, int a, int b, int n) { uint32_t h = ((uint32_t)m->luck ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu ^ p * 0x27D4EB2Fu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
static int cpu(const void *state, const Match *m, int p) {
    const Skate *g = state;
    const Skater *s = &g->s[p];
    int gap = m->tick - s->last, form = 50 - cpu_form(m, p) * 12, n = s->strokes; // 0144: the form is cpu_form (26 to 74, each step about 1/8 faster or slower), no longer its own luck
    if (s->fin) return 0;
    int want = CPU_GAP + form * CPU_GAP_BAD / 100 + luck(m, p, 4, n, 5) - 2, r = luck(m, p, 3, n, 1000);
    if (r < CPU_REST) want += 20 + r; // a short rest
    if (gap < want) return 0;
    if (luck(m, p, 7, n, 1000) < CPU_SAME + form * CPU_SAME_BAD / 100) return gap < want + 3 ? same_foot(s) : gap < want + 5 ? 0 : next_foot(s); // the same foot first
    return next_foot(s);
}

// The results page's fun line (0140): the fastest lap of the race
static int fun(const void *state, const Match *m, char *t, int size) {
    const Skate *g = state;
    if (!g->best_lap) return 0;
    int c = g->best_lap * 100 / 60;
    snprintf(t, size, "Fastest lap: %s, %d.%02d s", names[m->who[g->lap_who]], c / 100, c % 100);
    return 1;
}

const GameDef game_skate = { "Skate Race", "Two laps. First one wins!", { "Left, Right: Skate, one by one", "Mash Left, Right: Go faster!", "Same one twice: No push" },
                             10, 0, SONG_LIGHTS, GAME(Skate), start, step, draw, TEAMS_CAN, icon, demo, cpu, .shows = SHOWS_TIME, .unused = BTN_A | BTN_B,
                             .best = BEST_SHOWN, .fun = fun, .own = "points", .add_up = 1, .team_goal = "Places become team points!" };
