// Skate Race (versus, up to 10): top-down speed skating around one oval that is always fully in the picture. 3 laps, first one wins.
// Left and Right, one after the other, are your two feet. A stroke in the green part of your beat bar (GOOD_LO to GOOD_HI frames after the
// last one) is a full push; earlier is half a push, and the same foot twice is a weak one. Strokes faster than FAST frames apart wobble you,
// and three wobbles in a row make you slip and fall. In the two corners (the lilac ice) hold A to lean: without it you skid out and slow down.
// Leaning on a straight drags a little. Whoever is behind gets up to 10% more push. With more than 5 people they start in two rows (the
// back row, a different one each race, has 14 px further to go), and skaters step sideways to make room, so a pack spreads over the ice.
// A race takes about 50 seconds. It ends 10 seconds after the first finish, or after 2 minutes. The results show each time and the gap
// to 1st; who didn't finish is placed by how far they got.
#include "../park.h"

enum { CX = 120, CY = 90, A = 46, R = 50, W = 18, // the oval: two straights 2A long, two half circles of radius R; the ice is 2W wide
       S = 2 * A, C = 157, HALF = S + C, LAP = 2 * HALF, LAPS = 3, START_S = 34, // C: the length of a corner, pi R
       FAST = 7, GOOD_LO = 14, GOOD_HI = 26, BAR = 32, PUSH = 25, // frames between strokes; a stroke adds gap * PUSH / 16 to v
       SAFE = 124, SLIP = 45, LAST = 120 * 60, WAIT = 10 * 60,
       EDGE = W - 4, ROOM_ALONG = 14, ROOM_ACROSS = 9 }; // EDGE: the furthest a skater goes from the middle line. ROOM: how close two skaters get
enum { W_NONE, W_GOOD, W_EARLY, W_FAST, W_FOOT, W_LEAN, W_SLIP, W_LAP, W_LAST };
typedef struct {
    int32_t prog, v, fin, last; // prog: how far along the race, in 1/256 px. last: the frame of the last stroke
    int16_t down, word_t, skid, wob_t, kick; // frames: lying down, word left, skidding out (0 to 10), wobbles forgotten, stroke picture
    int8_t lane, home;          // where across the ice, in px from the middle line; home: where you start and drift back to
    uint8_t foot, wob, word, lean, strokes; // foot: 1 left, 2 right, the last one used
} Skater;
typedef struct {
    Skater s[MAXP];
    int32_t first; // the frame of the first finish
} Skate;

// ---- the oval. s is along the middle line from the left end of the bottom straight, going right (counter-clockwise on screen); d is outwards
static int fsin(int a256) { int a = a256 >> 8 & 255, f = a256 & 255; return (isin(a) * (256 - f) + isin(a + 1) * f) >> 8; } // a256: angle * 256
static int corner_at(int32_t s) { s %= LAP * ONE; return s % (HALF * ONE) >= S * ONE; }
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
    int pressed = s->fin ? 0 : m->pressed[p], held = s->fin ? 0 : m->held[p];
    int32_t at = START_S * ONE + s->prog;
    int corner = corner_at(at);
    if (s->word_t) s->word_t--;
    if (s->kick) s->kick--;
    if (s->wob_t && !--s->wob_t) s->wob = 0;
    s->lean = (held & BTN_A) && !s->down;
    if (s->down) { if (!--s->down) s->last = m->tick; }
    else if (pressed & (BTN_LEFT | BTN_RIGHT)) {
        int foot = pressed & BTN_LEFT ? 1 : 2, gap = m->tick - s->last;
        if ((pressed & BTN_LEFT) && (pressed & BTN_RIGHT)) foot = s->foot == 1 ? 2 : 1; // both at once: the right one
        s->last = m->tick; s->kick = 10; s->strokes++; // every stroke, even a hurried one
        if (gap < FAST) { // mashing
            s->wob++; s->wob_t = 50;
            if (s->wob >= 3) { s->down = SLIP; s->wob = 0; s->v -= s->v / 4; s->kick = 0; say(s, W_SLIP); sfx(m, SFX_WIPEOUT, p); }
            else { say(s, W_FAST); sfx(m, SFX_HB_TIRED, p); }
        } else {
            int push = clampi(gap, 0, GOOD_HI) * PUSH / 16;
            if (gap < GOOD_LO) { push /= 2; say(s, W_EARLY); }
            else if (foot != s->foot) { say(s, W_GOOD); sfx(m, SFX_WHOOSH, p); }
            if (foot == s->foot) { push /= 3; say(s, W_FOOT); sfx(m, SFX_MISS, p); }
            push += push * clampi(leader - s->prog, 0, 200 * ONE) / (2000 * ONE); // catch-up
            s->v += push; s->foot = foot;
        }
    }
    // gliding
    s->v -= (s->v * 40 + 2048) >> 12;
    if (s->down) s->v -= s->v / 24;
    else if (s->fin) s->v -= s->v / 40;
    else if (corner && !s->lean && s->v > SAFE) { // skidding out
        s->v -= (s->v - SAFE + 7) / 8;
        if (!s->skid) { say(s, W_LEAN); sfx(m, SFX_SNOW_ROLL, p); }
        if (s->skid < 10) s->skid++;
    } else {
        if (s->skid) s->skid--;
        if (!corner && s->lean) s->v -= s->v / 160;
    }
    if (s->v < 0) s->v = 0;
    int lap = s->prog / (LAP * ONE);
    s->prog += s->v;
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
            m->shown[p] = s->fin; // the results: the time, and the gap to 1st
            m->score[p] = 100000000 - s->fin * 4096 + clampi((s->prog - LAPS * LAP * ONE) * 4095 / (s->v + 1), 0, 4095); // the same frame: who crossed first
            sfx(m, SFX_RECORD, p);
            if (!g->first) { g->first = s->fin; sfx(m, SFX_BELLS, EVERYONE); sfx(m, SFX_CHEER, p); }
        }
        if (!s->fin) m->score[p] = s->prog >> 8;
        racing += !s->fin;
        if (s->fin > last) last = s->fin;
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
#define BEND RGB(216, 212, 248)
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

static int place(const Match *m, int p) { int n = 1; for (int q = 0; q < MAXP; q++) n += m->here[q] && m->score[q] > m->score[p]; return n; }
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
        band(y, R + W, BEND);
        if (dy >= R - W - 1 && dy <= R + W) rect(CX - A, y, 2 * A + 1, 1, ICE); // the straights
        band(y, R - W, RGB(88, 128, 200));
        band(y, R - W - 1, RGB(248, 248, 248));
        band(y, R - W - 2, SNOW);
    }
    for (int i = 0; i < 50; i++) { // scratches in the ice
        int x, y, h, k = i * 7919 % LAP;
        spot(k * ONE, (i * 13 % 31) - 15, &x, &y, &h);
        rect((x >> 8) - 2, y >> 8, 5, 1, corner_at(k * ONE) ? RGB(232, 228, 252) : RGB(224, 244, 252));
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
    static const char *const words[] = { "", "Good!", "Early", "Too fast!", "Other foot!", "Hold A!", "Slip!", "Next lap!", "Last lap!" };
    char t[32];
    rink(m->tick);
    // the middle: your lap, big
    int eye = me >= 0 && m->here[me] ? me : -1;
    if (eye < 0) for (int p = 0; p < MAXP; p++) if (m->here[p] && (eye < 0 || m->score[p] > m->score[eye])) eye = p; // watching: the leader
    if (eye >= 0) {
        const Skater *s = &g->s[eye];
        int lap = clampi(s->prog / (LAP * ONE) + 1, 1, LAPS);
        if (s->fin) nth(t, sizeof t, place(m, eye)); else snprintf(t, sizeof t, "%d/%d", lap, LAPS);
        text(CX, CY - 19, s->fin ? "Finished" : lap == LAPS ? "Last lap" : "Lap", lap == LAPS || s->fin ? RED : DARK);
        text_big(CX, CY + 7, t, lap == LAPS || s->fin ? RED : DARK, 2);
    }
    // everyone, from the back (top) to the front
    int who[MAXP], ys[MAXP], xs[MAXP], hs[MAXP], n = 0;
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        const Skater *s = &g->s[p];
        int x, y, h, i = n++;
        spot(START_S * ONE + s->prog, clampi(s->lane + s->skid / 2, -W + 2, W - 2), &x, &y, &h);
        while (i > 0 && ys[i - 1] > y) { who[i] = who[i - 1]; ys[i] = ys[i - 1]; xs[i] = xs[i - 1]; hs[i] = hs[i - 1]; i--; }
        who[i] = p; ys[i] = y; xs[i] = x; hs[i] = h;
    }
    for (int i = 0; i < n; i++) {
        int p = who[i], x = xs[i] >> 8, y = (ys[i] >> 8) - 5, h = hs[i];
        const Skater *s = &g->s[p];
        int right = h < 32 || h >= 224, left = h >= 96 && h < 160, f = right || left ? MINI_SIDE : h < 96 ? MINI_DOWN : MINI_UP;
        if (s->wob) x += m->tick / 2 % 2 * 2 - 1;
        if (s->skid > 2) for (int k = 0; k < 2; k++) { int sx, sy, sh; spot(START_S * ONE + s->prog - (6 + k * 6) * ONE, s->lane + s->skid / 2 + 3 + k * 2, &sx, &sy, &sh); sprite(&art_puff, (m->tick / 6 + k) % 3, sx >> 8, sy >> 8, k); }
        if (s->down) mini(m, p, MINI_LYING, x, y + 2, left, me);
        else if (s->fin && s->v < 60) mini(m, p, MINI_CHEER, x, y - m->tick / 8 % 2, 0, me);
        else mini(m, p, f + (s->kick ? s->foot : 0), x, y, left, me);
    }
    // your corner hint, right over you
    if (me >= 0 && m->here[me]) {
        const Skater *s = &g->s[me];
        int x, y, h;
        spot(START_S * ONE + s->prog, s->lane, &x, &y, &h);
        if (!s->fin && !s->down && !s->lean && corner_at(START_S * ONE + s->prog) && s->v > SAFE - 10 && m->tick / 10 % 3) text(clampi(x >> 8, 30, GW - 30), clampi((y >> 8) - 30, 24, 150), "Hold A!", RED);
    }

    // top: lap, time, place
    rect(0, 0, GW, 16, RGB(24, 32, 80)); rect(0, 16, GW, 1, INK);
    for (int i = 0; i < 12; i++) rect((i * 41 + 7) % GW, 2 + i * 5 % 11, 1, 1, (m->tick / 20 + i) % 5 ? RGB(136, 152, 216) : RGB(248, 248, 248));
    int left = g->first ? (g->first + WAIT - m->tick + 59) / 60 : 99;
    if (eye >= 0) {
        const Skater *s = &g->s[eye];
        if (s->fin) snprintf(t, sizeof t, "Done!"); else snprintf(t, sizeof t, "Lap %d/%d", clampi(s->prog / (LAP * ONE) + 1, 1, LAPS), LAPS);
        text_at(6, 8, t, s->prog / (LAP * ONE) == LAPS - 1 && !s->fin ? YELLOW : WHITE);
        if (m->tick > 60 || s->fin) { nth(t, sizeof t, place(m, eye)); text(GW - 20, 8, t, place(m, eye) == 1 ? YELLOW : WHITE); }
        int c = (s->fin ? s->fin : m->tick) * 100 / 60;
        if (left <= WAIT / 60 && left > 0 && !s->fin && !m->over) snprintf(t, sizeof t, "Ends in %d", left);
        else snprintf(t, sizeof t, "%d.%02d s", c / 100, c % 100);
        text(120, 8, t, s->fin ? YELLOW : WHITE);
    }

    // bottom: your beat bar
    rect(0, 164, GW, 16, RGB(24, 32, 80)); rect(0, 164, GW, 1, INK);
    if (me >= 0 && m->here[me]) {
        const Skater *s = &g->s[me];
        int x0 = 88, gap = clampi(m->tick - s->last, 0, BAR);
        rect(x0 - 1, 167, BAR * 2 + 3, 10, INK);
        rect(x0, 168, FAST * 2, 8, RGB(200, 64, 64));
        rect(x0 + FAST * 2, 168, (GOOD_LO - FAST) * 2, 8, RGB(232, 192, 64));
        rect(x0 + GOOD_LO * 2, 168, (GOOD_HI - GOOD_LO) * 2, 8, RGB(80, 200, 96));
        rect(x0 + GOOD_HI * 2, 168, (BAR - GOOD_HI) * 2 + 1, 8, RGB(112, 128, 168));
        if (!s->fin && !s->down) rect(x0 + gap * 2 - 1, 166, 3, 12, gap >= GOOD_LO && gap <= GOOD_HI ? RGB(248, 248, 248) : RGB(248, 232, 120));
        int next = s->foot == 1 ? 2 : 1, bob = m->tick / 8 % 2;
        pointer(x0 - 9 - (next == 1) * bob, 172, 0, next == 1 && !s->fin ? RGB(248, 224, 48) : RGB(96, 104, 144));
        pointer(x0 + BAR * 2 + 10 + (next == 2) * bob, 172, 1, next == 2 && !s->fin ? RGB(248, 224, 48) : RGB(96, 104, 144));
        if (s->down) text(42, 172, "Slip!", WHITE);
        else if (s->word_t && s->word) text(202, 172, words[s->word], s->word == W_GOOD || s->word == W_LAP || s->word == W_LAST ? YELLOW : WHITE);
        else if (m->tick < 240 && !s->fin) text(40, 172, "Left Right", WHITE);
    }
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

enum { CPU_BEAT = 19, CPU_BEAT_BAD = 12, CPU_LEAN = 80, CPU_LEAN_BAD = 50, CPU_SAME = 20, CPU_SAME_BAD = 60, CPU_HURRY = 8, CPU_REST = 40 }; // per 1000 for SAME, HURRY, REST
static int next_foot(const Skater *s) { return s->foot == 1 ? BTN_RIGHT : BTN_LEFT; }
static int demo(const void *state, const Match *m, int p, int line) {
    const Skate *g = state;
    const Skater *s = &g->s[p];
    int gap = m->tick - s->last, b = 0, corner = corner_at(START_S * ONE + s->prog);
    if (s->fin || s->down) return 0;
    if (corner && !(line == 2 && p == 1)) b |= BTN_A; // line 2: seat 1 forgets to lean and skids
    if (line == 1 && p == 0) return gap >= 3 ? next_foot(s) : 0; // mashing: wobble, wobble, slip
    if (gap >= 16 + p * 3) b |= next_foot(s);
    return b;
}

// A CPU has a form for each race (luck 5: 0 is its best day, 99 its worst). Its beat is steady, 17 to 25 frames, but slower on a bad day;
// it leans in 85% of the corners on a good day and 40% on a bad one, and leans a little late. Now and then it uses the same foot twice,
// takes a rest, or (rarely) hurries three strokes and slips. Because the form changes from race to race, a better player wins more
// often, step by step: sim.sh against a casual bot (build/skate-bots), a sloppy beginner wins about a third, a steady one about two thirds.
// Luck: a hash of m->luck, the seat, the corner and the stroke
static int luck(const Match *m, int p, int a, int b, int n) { uint32_t h = ((uint32_t)m->luck ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu ^ p * 0x27D4EB2Fu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
static int cpu(const void *state, const Match *m, int p) {
    const Skate *g = state;
    const Skater *s = &g->s[p];
    int32_t at = START_S * ONE + s->prog;
    int gap = m->tick - s->last, b = 0, bend = at / (HALF * ONE), into = (at % (HALF * ONE) - S * ONE) >> 8;
    int form = luck(m, p, 5, 0, 100), n = s->strokes;
    if (s->fin || s->down) return 0;
    if (corner_at(at) && luck(m, p, 1, bend, 100) < CPU_LEAN - form * CPU_LEAN_BAD / 100 && into > 8 + luck(m, p, 2, bend, 30)) b |= BTN_A;
    int r = luck(m, p, 3, n, 1000), want = CPU_BEAT + form * CPU_BEAT_BAD / 100 + luck(m, p, 4, n, 9) - 4;
    if (r < CPU_HURRY || (s->wob && luck(m, p, 6, s->strokes, 3))) want = 4; // hurrying: wobble, wobble, slip (usually)
    else if (r < CPU_HURRY + CPU_REST) want += 12 + r % 10;  // a short rest
    if (gap < want) return b;
    int same = luck(m, p, 7, n, 1000) < CPU_SAME + form * CPU_SAME_BAD / 100;
    return b | (same ? (s->foot == 2 ? BTN_RIGHT : BTN_LEFT) : next_foot(s));
}

const GameDef game_skate = { "Skate Race", "Three laps. First one wins!", { "Left, Right: Skate in rhythm", "Mash: You wobble and slip!", "Hold A: Lean in the corners" },
                             10, 0, SONG_LIGHTS, GAME(Skate), start, step, draw, TEAMS_NO, icon, demo, cpu, .shows = SHOWS_TIME, .unused = BTN_B };
