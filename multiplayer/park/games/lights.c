// Light Trails: everyone keeps running and leaves a string of Christmas lights. Touch a string (your own too) or the
// fence and you're out. A point for everyone you outlast.
// - Turn in four directions on a grid. A hops over a string (then it recharges), B sprints while the energy lasts.
// - Strings have small gaps. The string of someone who is out blinks and goes off after a second.
// - The first CALM frames are for spreading out: no strings yet, and people run through each other.
// - Until EASY, who forgets to turn at the fence turns by themselves, so nobody is out right away.
// - The fence closes in later, so a round always ends. 2 people: first to 3 wins. More: 3 rounds.
// - Teams: a round is won when the whole other team is out (your own team's strings count too). First to 2, or 3 if there
//   are few people. If a team is smaller, its first one out comes back,
//   as long as the other team still has more people in. Bots: 2 against 1 and 3 against 2 are then about even. 4 against 3 is about 62 to 38 without it and 41 to 59 with it, so without.
// - Kind to thumbs and Wi-Fi: after a bump you still have GRACE frames to turn or hop, a turn that is a bit too early
//   waits until there's room, and people who are out within TIE frames of each other tie.
#include "../park.h"

enum { W = 56, H = 36, CELL = 4, LEFT = 8, TOP = 17 };  // the grid, and where it is on the screen
enum { STEP = 1024, GRACE = 7, TIE = 10, WAIT = 14, AIR = 4, HOP_WAIT = 300, ENERGY = 90 * 4, OFF = 60, CALM = 80, EASY = 240 };
enum { LOOK_TIME = 80, END_TIME = 130, LAST_START = 70 * 60 }; // with 2 people, no new round after LAST_START
enum { RUN, LOOK, END };
enum { RIGHT, DOWN, WEST, UP, NONE = 9 };               // d ^ 2 is the opposite of d
static const int DX[4] = { 1, 0, -1, 0 }, DY[4] = { 0, 1, 0, -1 };

typedef struct {
    int32_t phase, t, wait, round;      // t: frames of running this round
    int32_t around;                     // the turn that keeps you running around the ring: 1 or 3
    int16_t out[MAXP];                  // the frame they went out, 0: still in
    int16_t prog[MAXP];                 // on the way to the next cell, 0 to STEP
    int16_t hop[MAXP], energy[MAXP];    // frames until the next hop; sprint energy
    int16_t total[MAXP];                // points of the earlier rounds
    uint8_t in[MAXP];                   // plays this round
    uint8_t spare[2], back[MAXP];       // teams: how many may still come back, and who is about to
    uint8_t x[MAXP], y[MAXP], dir[MAXP], came[MAXP]; // came: the direction they entered this cell
    uint8_t want[MAXP], then[MAXP], keep[MAXP];      // the next turn, the one after it, and how long they're remembered
    uint8_t stuck[MAXP], air[MAXP], extra[MAXP], len[MAXP];
    uint8_t grid[H][W];                 // 0, or seat + 1, the direction in (<< 4) and out (<< 6)
} Lights;

static int close_time(const Match *m) { return (m->players < 3 ? 10 : m->players < 6 ? 16 : 12) * 60; } // with many people those who are out shouldn't wait long
static int shut_time(const Match *m) { return (m->players < 6 ? 12 : 9) * 60; }
// the fence: how many cells are closed on the left and right, and at the top and bottom
static void fence(const Match *m, int t, int *fx, int *fy) {
    int w = m->players < 3 ? 22 : m->players < 5 ? 25 : 28, h = m->players < 3 ? 14 : m->players < 5 ? 16 : 17;
    int shut = clampi(t - close_time(m), 0, shut_time(m)), full = shut_time(m);
    *fx = W / 2 - w + w * shut / full;
    *fy = H / 2 - h + h * shut / full;
}

static void ready(Lights *g, int p, int x, int y, int d) {
    g->x[p] = x;
    g->y[p] = y;
    g->dir[p] = g->came[p] = d;
    g->want[p] = g->then[p] = NONE;
    g->out[p] = g->prog[p] = g->hop[p] = 0;
    g->energy[p] = ENERGY;
    g->stuck[p] = g->air[p] = g->extra[p] = g->len[p] = g->keep[p] = g->back[p] = 0;
}
static void next_round(Lights *g, Match *m) {
    int seat[MAXP], n = 0, fx, fy;
    memset(g->grid, 0, sizeof g->grid);
    g->t = g->wait = 0;
    for (int p = 0; p < MAXP; p++) {
        g->in[p] = m->here[p];
        if (m->here[p]) seat[n++] = p;
    }
    for (int i = n - 1; i > 0; i--) { int j = rnd(m, i + 1), s = seat[i]; seat[i] = seat[j]; seat[j] = s; }
    if (m->teams) { // red, blue, red, blue around the ring
        int red = team_count(m, 0), blue = team_count(m, 1), big = blue > red;
        g->spare[0] = clampi(blue - red - (n > 6), 0, MAXP); // 4 against 3: the bigger team wins more, but with an extra life the smaller one would
        g->spare[1] = clampi(red - blue - (n > 6), 0, MAXP);
        for (int i = 0; i < n; i++) for (int j = i; j < n; j++) if (m->team[seat[j]] == (big ^ (i & 1))) { int s = seat[i]; seat[i] = seat[j]; seat[j] = s; break; }
    }
    // a ring around the middle, everyone running around it the same way
    fence(m, 0, &fx, &fy);
    int turn = rnd(m, 256), mirror = rnd(m, 2);
    g->around = mirror ? 3 : 1;
    for (int i = 0; i < n; i++) {
        int p = seat[i], a = (turn + i * 256 / n) & 255;
        int x = (W / 2 - fx) * 5 / 8 * icos(a) / 256, y = (H / 2 - fy) * 5 / 8 * isin(a) / 256, d = ((a + 76) >> 6) & 3;
        if (mirror) { x = -x; if (!(d & 1)) d ^= 2; }
        ready(g, p, W / 2 + x - (x < 0), H / 2 + y - (y < 0), d);
    }
}
static void start(void *state, Match *m) { next_round(state, m); } // the countdown already shows where you are: run at GO

static int running(const Lights *g, int p) { return g->in[p] && !g->out[p]; }
static int inside(const Lights *g, const Match *m, int x, int y) {
    int fx, fy;
    fence(m, g->t, &fx, &fy);
    return x >= fx && x < W - fx && y >= fy && y < H - fy;
}
static int taken(const Lights *g, int p, int x, int y) { // by a string or someone's feet
    if (g->grid[y][x]) return 1;
    if (g->t < CALM) return 0;
    for (int q = 0; q < MAXP; q++) if (q != p && running(g, q) && !g->air[q] && g->x[q] == x && g->y[q] == y) return 1;
    return 0;
}
static int can_go(const Lights *g, const Match *m, int p, int d) {
    int x = g->x[p] + DX[d], y = g->y[p] + DY[d];
    return inside(g, m, x, y) && (g->air[p] || !taken(g, p, x, y));
}

static int points(const Lights *g, int p) { // how many they outlasted this round
    int n = 0;
    for (int q = 0; q < MAXP; q++) if (g->in[p] && q != p && g->in[q] && g->out[q] && (!g->out[p] || g->out[q] + TIE < g->out[p])) n++;
    return n;
}

static int alive(const Lights *g, const Match *m, int team) { // who is running or about to come back
    int n = 0;
    for (int p = 0; p < MAXP; p++) n += m->team[p] == team && (running(g, p) || (g->in[p] && g->back[p]));
    return n;
}
static int team_won(const Lights *g, const Match *m, int team) { // this round
    int last[2] = { 0 };
    for (int p = 0; p < MAXP; p++) if (g->in[p] && g->out[p] > last[m->team[p]]) last[m->team[p]] = g->out[p];
    return !alive(g, m, !team) && (alive(g, m, team) || last[!team] + TIE < last[team]);
}
static void scores(const Lights *g, Match *m) {
    int won[2] = { m->teams && team_won(g, m, 0), m->teams && team_won(g, m, 1) };
    for (int p = 0; p < MAXP; p++) m->score[p] = g->total[p] + (m->teams ? won[m->team[p]] : points(g, p));
}
static int room_ahead(const Lights *g, const Match *m, int p, int x, int y, int d, int max) { // free cells
    int n = 0;
    while (n < max && inside(g, m, x += DX[d], y += DY[d]) && !taken(g, p, x, y)) n++;
    return n;
}
static void come_back(Lights *g, Match *m, int p) { // on the emptiest spot, looking where there's room. None left: stays out
    int best = 3, bx = 0, by = 0, bd = NONE;
    g->back[p] = 0;
    for (int y = 2; y < H; y += 4) for (int x = 2; x < W; x += 4) {
        if (!inside(g, m, x, y) || taken(g, p, x, y)) continue;
        int near = 12, far = 0, d = 0;
        for (int q = 0; q < MAXP; q++) if (running(g, q)) near = clampi(abs(g->x[q] - x) + abs(g->y[q] - y), 0, near);
        for (int k = 0; k < 4; k++) { int n = room_ahead(g, m, p, x, y, k, 16); if (n > far) { far = n; d = k; } }
        if (near > 3 && far > 3 && near + far > best) { best = near + far; bx = x; by = y; bd = d; }
    }
    if (bd == NONE) return;
    ready(g, p, bx, by, bd);
    g->hop[p] = HOP_WAIT;
    sfx(m, SFX_GO, p);
}

static void buttons(Lights *g, Match *m, int p) {
    static const uint8_t pad[4] = { BTN_RIGHT, BTN_DOWN, BTN_LEFT, BTN_UP };
    if (g->keep[p] && !--g->keep[p]) g->want[p] = g->then[p] = NONE;
    int now = m->pressed[p], course = g->want[p] == NONE ? g->dir[p] : g->want[p];
    int both = now & (BTN_LEFT | BTN_RIGHT) && now & (BTN_UP | BTN_DOWN); // the thumb landed on a diagonal: one turn, not two
    for (int d = 0; d < 4; d++) {
        if (!(now & pad[d]) || (both && !((d ^ course) & 1))) continue;
        if (g->want[p] == NONE) { if ((d ^ g->dir[p]) & 1) { g->want[p] = d; g->keep[p] = WAIT; } }
        else if ((d ^ g->want[p]) & 1) { g->then[p] = d; g->keep[p] = WAIT; }
        else { g->want[p] = d; g->then[p] = NONE; g->keep[p] = WAIT; } // changed their mind
    }
}

static void run(Lights *g, Match *m) {
    uint8_t go[MAXP] = {0}, dead[MAXP] = {0}, tx[MAXP], ty[MAXP];
    int t = ++g->t, pace = t < 60 ? 110 + t * 7 / 4 : clampi(215 + (t - 60) / 14, 215, 280); // a slow start, then a bit faster (50 to 66 pixels a second)
    if (t == close_time(m)) sfx(m, SFX_RUMBLE, EVERYONE);
    if (t == CALM) sfx(m, SFX_GLINT, EVERYONE); // the strings start
    int dark = 0;
    for (int p = 0; p < MAXP; p++) {
        if (g->in[p] && g->out[p] && t == g->out[p] + OFF) { // their lights go off
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if ((g->grid[y][x] & 15) == p + 1) g->grid[y][x] = 0;
            if (!dark++) sfx(m, SFX_LIGHT_OUT, EVERYONE);
            if (g->back[p] && m->here[p]) come_back(g, m, p);
            g->back[p] = 0;
            continue;
        }
        if (!m->here[p]) g->back[p] = 0;
        if (!running(g, p)) continue;
        if (!m->here[p]) { dead[p] = 1; continue; }
        buttons(g, m, p);
        if (g->hop[p] && !--g->hop[p]) sfx(m, SFX_GLINT, p);
        if ((m->pressed[p] & BTN_A) && !g->hop[p]) { g->air[p] = AIR; g->extra[p] = 0; g->hop[p] = HOP_WAIT; sfx(m, SFX_JUMP, p); }
        int speed = pace;
        if (!(m->held[p] & BTN_B)) g->energy[p] = clampi(g->energy[p] + 1, 0, ENERGY);
        else if (g->energy[p] >= 4) {
            if (m->pressed[p] & BTN_B) sfx(m, SFX_WHOOSH, p);
            g->energy[p] -= 4;
            speed = pace * 8 / 5;
        }
        g->prog[p] += speed;
    }
    // where everyone wants to go, all from the same picture, so the order of the seats doesn't matter
    for (int p = 0; p < MAXP; p++) {
        if (!running(g, p) || dead[p] || g->prog[p] < STEP) continue;
        if (g->want[p] != NONE && (can_go(g, m, p, g->want[p]) || !can_go(g, m, p, g->dir[p]))) {
            g->dir[p] = g->want[p];
            g->want[p] = g->then[p];
            g->then[p] = NONE;
            g->keep[p] = g->want[p] == NONE ? 0 : WAIT;
        }
        tx[p] = g->x[p] + DX[g->dir[p]];
        ty[p] = g->y[p] + DY[g->dir[p]];
        go[p] = can_go(g, m, p, g->dir[p]) ? 1 : 2; // 2: bump
    }
    for (int p = 0; p < MAXP; p++) for (int q = 0; q < p; q++) // two for the same cell: both bump (not if they still run on top of each other)
        if (t >= CALM && go[p] && go[q] && (g->x[p] != g->x[q] || g->y[p] != g->y[q]) && !g->air[p] && !g->air[q] && tx[p] == tx[q] && ty[p] == ty[q]) go[p] = go[q] = 2;
    for (int p = 0; p < MAXP; p++) {
        if (go[p] == 2) {
            g->prog[p] = STEP;
            if (++g->stuck[p] <= GRACE) continue;
            int d = (g->dir[p] + g->around) & 3, other = d ^ 2; // the same way around as everyone else, if there's room
            if (room_ahead(g, m, p, g->x[p], g->y[p], d, 4) < 4 && room_ahead(g, m, p, g->x[p], g->y[p], other, 4) > 0) d = other;
            if (t < EASY && !inside(g, m, tx[p], ty[p]) && can_go(g, m, p, d)) { g->dir[p] = d; go[p] = 0; sfx(m, SFX_BUMP, p); }
            else dead[p] = 1;
        } else if (go[p]) {
            g->len[p] = (g->len[p] + 1) % 25;
            if (t >= CALM && !g->air[p] && g->len[p] > 3) g->grid[g->y[p]][g->x[p]] = (p + 1) | g->came[p] << 4 | g->dir[p] << 6;
            g->x[p] = tx[p];
            g->y[p] = ty[p];
            g->came[p] = g->dir[p];
            g->prog[p] = g->stuck[p] ? 0 : g->prog[p] - STEP;
            g->stuck[p] = 0;
        }
    }
    for (int p = 0; p < MAXP; p++) { // landing; on top of a string the hop goes on a little
        if (go[p] != 1 || !g->air[p] || --g->air[p]) continue;
        if (!taken(g, p, g->x[p], g->y[p])) sfx(m, SFX_LAND, p);
        else if (g->extra[p] < 3) { g->extra[p]++; g->air[p] = 1; sfx(m, SFX_HOP, p); }
        else dead[p] = 1;
    }
    // ran into each other: both out
    uint8_t both[MAXP] = {0};
    for (int p = 0; p < MAXP; p++) for (int q = 0; q < MAXP; q++)
        if (t >= CALM && dead[p] && m->here[p] && go[p] == 2 && go[q] == 2 && !g->air[p] && !g->air[q] &&
            ((tx[p] == g->x[q] && ty[p] == g->y[q] && tx[q] == g->x[p] && ty[q] == g->y[p]) || ((g->x[p] != g->x[q] || g->y[p] != g->y[q]) && tx[p] == tx[q] && ty[p] == ty[q] && !taken(g, p, tx[p], ty[p])))) both[q] = 1;
    int left = 0, last = 0, crash = 0, many[2] = { alive(g, m, 0), alive(g, m, 1) };
    for (int p = 0; p < MAXP; p++) {
        if (running(g, p) && (dead[p] || both[p])) {
            g->out[p] = t;
            g->air[p] = 0;
            if (!crash++) sfx(m, SFX_CRASH, EVERYONE);
            sfx(m, SFX_HURT, p);
            if (!m->teams) continue;
            int a = m->team[p]; // the smaller team: back once, if the others are still with more
            if (m->here[p] && g->spare[a] && many[a] < many[!a]) { g->spare[a]--; g->back[p] = 1; }
        }
    }
    for (int p = 0; p < MAXP; p++) {
        left += running(g, p);
        if (g->in[p] && g->out[p] > last) last = g->out[p];
    }
    if (m->teams ? (!alive(g, m, 0) || !alive(g, m, 1)) && t > last + TIE + 2 : left <= 1 && t > last + TIE + 2) {
        g->phase = END;
        if (!left) sfx(m, SFX_AWW, EVERYONE); // a tie
        for (int p = 0; p < MAXP; p++) {
            if (left && g->in[p]) sfx(m, running(g, p) || (m->teams && team_won(g, m, m->team[p])) ? SFX_RECORD : SFX_CHEER, p);
            g->air[p] = 0;
        }
    }
}

static int goal(const Match *m) { return m->players < 5 ? 3 : 2; } // rounds to win, for 2 people and for teams
static void step(void *state, Match *m) {
    Lights *g = state;
    if (g->phase == RUN) {
        run(g, m);
        scores(g, m);
    } else if (g->phase == LOOK) {
        for (int p = 0; p < MAXP; p++) if (running(g, p)) { buttons(g, m, p); if (g->keep[p]) g->keep[p] = WAIT; } // a first turn may be chosen already
        if (++g->wait >= LOOK_TIME) { g->phase = RUN; sfx(m, SFX_GO, EVERYONE); }
    } else if (++g->wait >= END_TIME && !m->over) {
        int best = 0, done;
        for (int p = 0; p < MAXP; p++) { g->total[p] = m->score[p]; if (m->score[p] > best) best = m->score[p]; }
        done = m->players < 3 || m->teams ? best >= goal(m) || g->round >= 6 || m->tick > LAST_START : g->round >= 2;
        if (done || (m->teams && (!team_count(m, 0) || !team_count(m, 1))) || count_here(m) < 2) { m->over = 1; return; }
        g->round++;
        g->phase = LOOK;
        next_round(g, m);
        sfx(m, SFX_COUNTDOWN, EVERYONE);
    }
}

// ---- the picture
#define SNOW RGB(96, 120, 184)
#define SNOW_DARK RGB(80, 104, 168)
#define SNOW_LIGHT RGB(128, 152, 208)
#define WOODS RGB(32, 40, 88)
#define WIRE RGB(16, 32, 40)

static const char *const tree[] = {
    "....w....", "...wSk...", "..kwGgk..", "..wGGgk..", ".kGGgggk.", "..wwGgk..", ".wGGGggk.", "kGGGggggk", ".kkknkkk.", "...knk...",
};

static void bulb(int x, int y, int color, int dark, int shine, int edge) { // x, y: the middle
    rect(x - 2, y - 1, 5, 3, edge);
    rect(x - 1, y - 2, 3, 5, edge);
    rect(x - 1, y - 1, 3, 3, color);
    if (shine == 0) rect(x - 1, y - 1, 2, 2, RGB(255, 255, 255));
    else if (shine == 1) { rect(x - 1, y + 1, 3, 1, dark); rect(x + 1, y, 1, 1, dark); }
    else rect(x - 1, y - 1, 1, 1, RGB(255, 255, 255));
}
static void wire(int x, int y, int side) { // from the middle of a cell to one side
    if (side == RIGHT) rect(x, y, 3, 1, WIRE);
    else if (side == DOWN) rect(x, y, 1, 3, WIRE);
    else if (side == WEST) rect(x - 1, y, 2, 1, WIRE);
    else rect(x, y - 1, 1, 2, WIRE);
}

static void draw_field(const Lights *g, const Match *m, int ox, int oy, int me) {
    int fx, fy;
    fence(m, g->t, &fx, &fy);
    int x0 = ox + fx * CELL, y0 = oy + fy * CELL, w = (W - 2 * fx) * CELL, h = (H - 2 * fy) * CELL;
    fill(WOODS);
    for (int i = 0; i < 130; i++) rect(i * 89 % 240, 14 + i * 53 % 152, 1 + i % 2, 1, RGB(56, 72, 128));
    for (int r = 0; r < 14; r++) for (int c = 0; c < 18; c++) { // trees wherever the fence leaves room
        int x = c * 14 + r % 2 * 7 + c * r % 3, y = 20 + r * 11;
        if (y < 165 && (x + 5 < x0 - 4 || x - 5 > x0 + w + 4 || y + 5 < y0 - 4 || y - 5 > y0 + h + 4)) art(tree, 10, x, y, 0);
    }
    if (w > 0 && h > 0) {
        rect(x0 - 5, y0 - 5, w + 10, h + 10, RGB(24, 16, 32)); // the fence: rails, then posts with snow on top
        rect(x0 - 4, y0 - 4, w + 8, h + 8, RGB(168, 104, 56));
        rect(x0 - 2, y0 - 2, w + 4, h + 4, RGB(104, 56, 32));
        for (int x = x0 - 4; x < x0 + w + 4; x += 8) for (int s = 0; s < 2; s++) { int y = s ? y0 + h : y0 - 5; rect(x, y, 4, 5, RGB(104, 56, 32)); rect(x, y, 4, 2, RGB(240, 248, 255)); }
        for (int y = y0 + 4; y < y0 + h; y += 8) for (int s = 0; s < 2; s++) { int x = s ? x0 + w : x0 - 4; rect(x, y, 4, 4, RGB(104, 56, 32)); rect(x, y, 4, 2, RGB(240, 248, 255)); }
        rect(x0, y0, w, h, SNOW);
        for (int i = 0; i < 150; i++) { // little dents and sparkles
            int x = ox + i * 97 % (W * CELL - 4), y = oy + i * 61 % (H * CELL - 2);
            if (x < x0 || y < y0 || x + 4 > x0 + w || y + 2 > y0 + h) continue;
            if (i % 3) rect(x, y, 3, 1, SNOW_DARK); else rect(x, y, 2, 1, SNOW_LIGHT);
        }
        if (g->t > close_time(m) - 90 && m->tick / 8 % 2) { frame(x0, y0, w, h, RGB(248, 64, 56)); frame(x0 + 1, y0 + 1, w - 2, h - 2, RGB(248, 64, 56)); }
    }
    // the strings: first the glow on the snow, then wire, then bulbs. Your own have a white edge, so you needn't go by color
    for (int pass = 0; pass < 3; pass++) for (int y = fy; y < H - fy; y++) for (int x = fx; x < W - fx; x++) {
        int c = g->grid[y][x], p = (c & 15) - 1, cx = ox + x * CELL + 1, cy = oy + y * CELL + 1;
        if (!c) continue;
        int lit = !g->out[p] || m->tick / 5 % 2;
        if (pass == 1) { wire(cx, cy, (c >> 4 & 3) ^ 2); wire(cx, cy, c >> 6); }
        else if ((x + y) & 1) continue;
        else if (pass == 0) { if (lit) shade(cx - 4, cy - 4, 9, 9, color_of(m, p), 9); }
        else bulb(cx, cy, lit ? color_of(m, p) : RGB(56, 64, 88), shade_of(m, p), lit ? (x * 5 + y * 3 + m->tick / 14) & 3 : 3, p == me && !g->out[p] ? 0xFFFF : WIRE);
    }
}

static void bar(int x, int y, int w, int now, int full, int color) {
    rect(x - 1, y - 1, w + 2, 4, RGB(16, 16, 32));
    rect(x, y, w, 2, RGB(72, 80, 120));
    rect(x, y, w * clampi(now, 0, full) / full, 2, color);
}

static void ring(const Match *m, int p, int x, int y) { // like mini(), but smaller
    ellipse(x, y + 1, 7, 3, shade_of(m, p));
    ellipse(x, y, 7, 3, color_of(m, p));
}
static void where(const Lights *g, int p, int ox, int oy, int *x, int *y) { // their feet on the screen
    int d = g->dir[p], go = g->stuck[p] ? 2 : g->prog[p] * CELL / STEP;
    *x = ox + g->x[p] * CELL + 1 + DX[d] * go;
    *y = oy + g->y[p] * CELL + 1 + DY[d] * go;
}
static int height(const Lights *g, int p, int y) { // of a hop, or of the winner's jumps
    int full = AIR * STEP, now = g->extra[p] ? full / 2 : (AIR - g->air[p]) * STEP + g->prog[p];
    int up = g->phase == END && !g->out[p] ? abs(isin(g->wait * 6)) / 48 : g->air[p] ? 3 + 9 * (now / 64) * ((full - now) / 64) / (32 * 32) : 0;
    return clampi(up, 0, y - 14); // not out of the picture
}
static int out_age(const Lights *g, int p) { return g->t - g->out[p] + (g->phase == END ? g->wait : 0); }
static int sprints(const Lights *g, const Match *m, int p) { return g->phase == RUN && g->t && (m->held[p] & BTN_B) && g->energy[p] >= 4; }

static void you(const Lights *g, const Match *m, int p, int ox, int oy) { // the arrow: above you, or below if the score bar or the dots to where you'll run are there
    int x, y, dots = g->phase == LOOK || (g->phase == RUN && !g->t);
    where(g, p, ox, oy, &x, &y);
    if (y >= 38 && !(dots && g->dir[p] == UP)) { sprite(&art_arrow, m->tick / 16 & 1, x, y - 20 - height(g, p, y), 0); return; }
    for (int i = 0; i < 7; i++) { rect(x - i, y + 15 + i + m->tick / 16 % 2, 2 * i + 1, 1, WIRE); if (i > 1) rect(x - i + 2, y + 15 + i - (i == 6) + m->tick / 16 % 2, 2 * i - 3, 1, RGB(248, 216, 64)); }
}
static void draw_ground(const Lights *g, const Match *m, int p, int ox, int oy, int me) { // what lies on the snow, so it's never over anyone
    int d = g->dir[p], cx = ox + g->x[p] * CELL + 1, cy = oy + g->y[p] * CELL + 1, x, y;
    where(g, p, ox, oy, &x, &y);
    if (g->out[p]) {
        int age = out_age(g, p);
        if (age < OFF || (age <= 90 && age / 4 % 2)) { ellipse(x, y + 2, 9, 4, shade_of(m, p)); ellipse(x, y + 1, 9, 4, color_of(m, p)); ellipse(x, y + 1, 8, 3, color_of(m, p)); }
        return;
    }
    int up = height(g, p, y), moving = g->phase == RUN && g->t, sprint = sprints(g, m, p);
    if (!g->air[p] && (g->len[p] + 1) % 25 > 3 && g->phase != LOOK && g->t >= CALM) { wire(cx, cy, g->came[p] ^ 2); line(cx, cy, x, y, WIRE); }
    if (g->air[p]) disc(x, y + 1, 5, 2, RGB(48, 64, 120));
    if (sprint || (g->air[p] && up < 6)) for (int i = 0; i < 2; i++) // snow behind the shoes
        sprite(&art_puff, (m->tick / 3 + i) % 3, x - DX[d] * (6 + i * 5), y - DY[d] * (6 + i * 5), 0);
    if (!moving && g->phase != END) for (int i = 0; i < 3; i++) { // where you'll run. Up: starts above your head
        int far = (d == UP ? 18 : 11) + i * 5 + (p == me ? m->tick / 8 % 3 : 0);
        if (!inside(g, m, g->x[p] + DX[d] * (far + 2) / CELL, g->y[p] + DY[d] * (far + 2) / CELL)) break; // not over the fence
        rect(x + DX[d] * far - 1, y + DY[d] * far - 1, 3, 3, WIRE);
        rect(x + DX[d] * far - (p == me), y + DY[d] * far - (p == me), p == me ? 2 : 1, p == me ? 2 : 1, p == me ? RGB(255, 255, 255) : color_of(m, p));
    }
    if (!up) ring(m, p, x, y);
    if (p == me && g->hop[p] && moving) bar(x - 5, y + 6, 10, HOP_WAIT - g->hop[p], HOP_WAIT, RGB(248, 216, 64)); // the hop is recharging
    if (sprint && p == me) bar(x - 5, y + 9, 10, g->energy[p], ENERGY, RGB(80, 232, 248));
}
static void draw_person(const Lights *g, const Match *m, int p, int ox, int oy) {
    static const int look[4] = { MINI_SIDE, MINI_DOWN, MINI_SIDE, MINI_UP };
    int d = g->dir[p], x, y;
    where(g, p, ox, oy, &x, &y);
    if (g->out[p]) {
        int age = out_age(g, p);
        if (age < 18) sprite(&art_splat, age / 6, x, y - 3, 0);
        if (age < OFF || (age <= 90 && age / 4 % 2)) sprite(&art_mini[m->who[p]], age < 10 ? MINI_HIT : MINI_LYING, x, y - 4 - (age < 10 ? isin(age * 12) / 40 : 0), d == WEST);
        return;
    }
    int up = height(g, p, y), end = g->phase == END, moving = g->phase == RUN && g->t, lit = end || g->t >= CALM;
    if (up) ring(m, p, x, y - up);
    sprite(&art_mini[m->who[p]], end ? MINI_CHEER : look[d] + (moving && !up ? walk_frame(m->tick * (1 + sprints(g, m, p))) : up ? 1 : 0), x, y - 6 - up, !end && d == WEST);
    if (!up) bulb(x, y, lit ? color_of(m, p) : RGB(56, 64, 88), shade_of(m, p), lit ? m->tick / 6 % 2 * 2 : 3, WIRE); // on the exact spot that touches things
}

static void score_bulb(const Lights *g, const Match *m, int p, int x, int me) {
    if (p == me) rect(x - 4, 11, 9, 1, RGB(248, 216, 64));
    disc(x, 6, 3, 3, running(g, p) ? color_of(m, p) : shade_of(m, p));
    if (running(g, p)) rect(x - 1, 4, 2, 2, RGB(255, 255, 255));
    else { rect(x - 2, 6, 5, 1, RGB(16, 16, 40)); } // out: dark and broken
}
static void banner(const Lights *g, const char *t, int zoom) { // in the middle, or where it hides the fewest people
    static const uint8_t at[3] = { 88, 48, 128 };
    int y = 88, least = MAXP * MAXP + 1;
    for (int k = 0; k < 3; k++) {
        int hides = 0;
        for (int p = 0; p < MAXP; p++) { // below it there must be room for an arrow too
            int dy = TOP + g->y[p] * CELL - 5 - at[k];
            int seen = running(g, p) ? MAXP : g->in[p] && g->t - g->out[p] <= 90; // runners count most, then who still lies there
            hides += seen * (dy > -12 - 5 * zoom && dy < 20 + 5 * zoom && abs(LEFT + g->x[p] * CELL - 120) < text_width(t) * zoom / 2 + 10);
        }
        if (hides < least) { least = hides; y = at[k]; }
    }
    text_big(120, y, t, YELLOW, zoom);
}
static void draw(const void *state, const Match *m, int me) {
    const Lights *g = state;
    char t[40];
    int ox = LEFT, oy = TOP, n = 0, i = 0;
    for (int p = 0; p < MAXP; p++) {
        if (g->phase == RUN && g->in[p] && g->out[p] && g->t - g->out[p] < 8) oy = TOP + g->t % 2; // a little shake
        n += m->here[p];
    }
    draw_field(g, m, ox, oy, me);

    int order[MAXP], key[MAXP], count = 0; // people: lower on the screen is in front. Just as low: who is out lies behind, then by seat
    for (int p = 0; p < MAXP; p++) {
        if (!g->in[p]) continue;
        int x, y, at = count++;
        where(g, p, ox, oy, &x, &y);
        y = y * 2 + !g->out[p];
        for (; at && key[at - 1] > y; at--) { key[at] = key[at - 1]; order[at] = order[at - 1]; }
        key[at] = y; order[at] = p;
    }
    for (int k = 0; k < count; k++) draw_ground(g, m, order[k], ox, oy, me);

    // top: everyone's points; a bulb goes dark when they're out. Before the people, so nobody at the top loses their head
    rect(0, 0, GW, 12, RGB(16, 16, 40));
    if (m->teams) for (int b = 0; b < 2; b++) {
        int x = 8 + b * 120, pts = 0;
        for (int p = 0; p < MAXP; p++) if (m->team[p] == b && g->in[p]) pts = m->score[p];
        snprintf(t, sizeof t, "%s %d", b ? "Blue" : "Red", pts);
        text_at(x, 6, t, me >= 0 && m->team[me] == b ? YELLOW : WHITE);
        for (int p = 0, k = 0; p < MAXP; p++) if (g->in[p] && m->team[p] == b) score_bulb(g, m, p, x + 48 + k++ * 12, me);
    } else for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int wide = n < 4 ? 80 : 240 / n, x = 120 - n * wide / 2 + i++ * wide;
        if (n < 4) snprintf(t, sizeof t, "%s %d", names[m->who[p]], (int)m->score[p]); else snprintf(t, sizeof t, "%d", (int)m->score[p]);
        x += (wide - text_width(t) - 9) / 2;
        if (p == me) rect(x - 3, 11, text_width(t) + 14, 1, RGB(248, 216, 64));
        score_bulb(g, m, p, x + 3, -1);
        text_at(x + 9, 6, t, p == me ? YELLOW : WHITE);
    }

    for (int k = 0; k < count; k++) draw_person(g, m, order[k], ox, oy);
    int lx[MAXP], ly[MAXP], labels = 0;
    for (int k = -1; k < MAXP; k++) { // "Out!": yours first, and only one for a crash together
        int p = k < 0 ? me : k, hide = k == me;
        if (p < 0 || hide || !g->in[p] || !g->out[p]) continue;
        int age = g->t - g->out[p] + (g->phase == END ? g->wait : 0), x = clampi(ox + g->x[p] * CELL, 18, 222), y = oy + g->y[p] * CELL;
        y += y < 48 ? 18 - age / 8 : -18 - age / 8; // below them if there's no room above
        for (int j = 0; j < labels; j++) if (abs(x - lx[j]) < 32 && abs(y - ly[j]) < 12) hide = 1;
        if (age >= 50 || hide) continue;
        lx[labels] = x; ly[labels++] = y;
        text(x, y, "Out!", p == me ? YELLOW : WHITE);
    }
    if (me >= 0 && running(g, me)) you(g, m, me, ox, oy); // over the words too: where you are matters most

    // bottom: your hop and sprint
    rect(0, 167, GW, 13, RGB(16, 16, 40));
    int warn = g->t - close_time(m), before = g->phase == LOOK || !g->t, left = 0;
    for (int p = 0; p < MAXP; p++) left += running(g, p);
    if (g->phase == RUN && warn > -60 && warn < 80) text(120, 173, "The fence closes in!", warn / 8 % 2 ? YELLOW : RED);
    else if (before && m->teams && g->spare[0] + g->spare[1]) text(120, 173, g->spare[0] ? "Red is smaller: an extra life!" : "Blue is smaller: an extra life!", YELLOW);
    else if (me >= 0 && running(g, me)) {
        text_at(22, 173, g->hop[me] ? "A: wait" : "A: Hop!", g->hop[me] ? WHITE : YELLOW);
        bar(68, 173, 40, HOP_WAIT - g->hop[me], HOP_WAIT, RGB(248, 216, 64));
        text_at(128, 173, "B: Sprint", WHITE);
        bar(184, 173, 40, g->energy[me], ENERGY, RGB(80, 232, 248));
    } else if (g->phase == RUN && me >= 0 && g->back[me]) text(120, 173, "Extra life! You come back", YELLOW);
    else if (g->phase == RUN && left) {
        snprintf(t, sizeof t, me >= 0 && g->in[me] ? "Out! %d still running" : "%d still running", left);
        text(120, 173, t, WHITE);
    }

    if (g->phase == LOOK) {
        snprintf(t, sizeof t, m->players < 3 || m->teams ? "Round %d" : "Round %d of 3", (int)g->round + 1);
        banner(g, t, 1 + (m->players < 3));
    } else if (g->phase == END && !m->over) {
        int won = -1;
        for (int p = 0; p < MAXP; p++) if (running(g, p)) won = p;
        if (won >= 0) snprintf(t, sizeof t, won == me ? "You win!" : "%s wins!", names[m->who[won]]);
        else strcpy(t, "A tie!");
        if (m->teams) for (int b = 0; b < 2; b++) if (team_won(g, m, b)) strcpy(t, b ? "Blue team wins!" : "Red team wins!");
        banner(g, t, 2);
    }
}

// ---- the game list and the how-to
static void icon(int x, int y, int tick) { // two strings of lights and the one who hangs up the red one
    static const uint8_t red[][2] = { { 6, 6 }, { 6, 13 }, { 6, 20 }, { 6, 27 }, { 13, 27 }, { 20, 27 } }, green[][2] = { { 15, 6 }, { 22, 6 }, { 29, 6 }, { 36, 6 }, { 43, 6 }, { 43, 13 }, { 43, 20 }, { 43, 27 } };
    rect(x, y, 48, 32, SNOW);
    for (int i = 0; i < 12; i++) rect(x + 2 + i * 17 % 43, y + 2 + i * 11 % 28, 2, 1, SNOW_LIGHT);
    rect(x + 6, y + 2, 1, 26, WIRE); rect(x + 6, y + 27, 24, 1, WIRE); rect(x + 12, y + 6, 32, 1, WIRE); rect(x + 43, y + 6, 1, 24, WIRE);
    for (int i = 0; i < 14; i++) {
        int r = i < 6, cx = x + (r ? red[i][0] : green[i - 6][0]), cy = y + (r ? red[i][1] : green[i - 6][1]), on = (i + tick / 15) % 3;
        disc(cx, cy, 3, 3, WIRE);
        disc(cx, cy, 2, 2, r ? on ? RGB(240, 48, 48) : RGB(255, 152, 136) : on ? RGB(48, 216, 80) : RGB(184, 255, 176));
        if (!on) rect(cx - 1, cy - 1, 2, 2, 0xFFFF);
    }
    sprite(&art_mini[ADAM], MINI_SIDE + walk_frame(tick), x + 30, y + 20, 0);
}
static int space(const Lights *g, const Match *m, int p, int x, int y) { // how many cells you can still reach from here, up to 150
    uint8_t seen[H][W] = {{0}}, qx[160], qy[160];
    int n = 1;
    qx[0] = x; qy[0] = y; seen[y][x] = 1;
    for (int i = 0; i < n && n < 150; i++) for (int k = 0; k < 4; k++) {
        int a = qx[i] + DX[k], b = qy[i] + DY[k];
        if (inside(g, m, a, b) && !seen[b][a] && !taken(g, p, a, b)) { seen[b][a] = 1; qx[n] = a; qy[n++] = b; }
    }
    return n;
}
// Seat 0 is the one to look at: turns a lot, then hops over a string, then sprints. When seat 0 is out, the others give up too.
static int demo(const void *state, const Match *m, int p, int line) {
    static const uint8_t pad[4] = { BTN_RIGHT, BTN_DOWN, BTN_LEFT, BTN_UP };
    const Lights *g = state;
    int d = g->dir[p], x = g->x[p], y = g->y[p], best = -1, go = d, b = 0, wish = !p && line == 1 && !g->hop[p];
    if (g->phase != RUN || !running(g, p) || (p && !running(g, 0))) return 0;
    for (int k = 0; k < 4; k++) { // the way with the most room, and room to turn at its end
        if (k == (d ^ 2)) continue;
        int n = room_ahead(g, m, p, x, y, k, 16), side = 0, v, sx = x + DX[k] * (n + 1), sy = y + DY[k] * (n + 1);
        for (int i = 1; i <= n; i += 3) for (int s = 1; s < 4; s += 2) side += room_ahead(g, m, p, x + DX[k] * i, y + DY[k] * i, (k + s) & 3, 6);
        v = n < 4 ? n : n * 4 + side + (k == d ? 24 : 0);
        if (!p && n) v += space(g, m, p, x + DX[k], y + DY[k]) * 4;
        if (!p && line == 0 && k != d && n > 7 && m->tick % 45 < 3) v += 120;
        if (wish && k == ((d + g->around) & 3) && n > 3 && m->tick % 28 < 2) v += 120; // circles back to their own string
        if (wish && (k == d || n > 2) && inside(g, m, sx, sy) && g->grid[sy][sx] && room_ahead(g, m, p, sx, sy, k, 8) > 5) { // a string with room behind it
            if (k == d && n < 3) return BTN_A;
            v += 1000 - n * 8;
        }
        if (v > best) { best = v; go = k; }
    }
    if (go != d && g->want[p] == NONE && !g->air[p]) b = pad[go] & ~m->held[p];
    else b = m->held[p] & (m->tick % 10 ? 15 | BTN_A : 0); // long enough to see it on the buttons
    if (!p && line == 2 && g->energy[p] > (m->held[p] & BTN_B ? 8 : 100)) b |= BTN_B;
    return b;
}

// ---- the CPU players
static uint32_t luck(const Match *m, int p, int k) { uint32_t h = (m->seed ^ (uint32_t)k * 2246822519u) + (uint32_t)(p + 1) * 2654435761u; h = (h ^ h >> 15) * 3266489917u; return (h ^ h >> 13) & 0xFFFF; }
typedef struct { const uint8_t (*grid)[W]; int x0, y0, x1, y1; } Field; // the fence only once: it's slow
static int is_free(const Field *f, int x, int y) { return x >= f->x0 && x < f->x1 && y >= f->y0 && y < f->y1 && !f->grid[y][x]; }
static int pocket(const Field *f, int x, int y, int most) { // how many cells can be reached from here
    uint64_t seen[H] = { 0 };
    uint8_t qx[128], qy[128];
    int n = 1;
    qx[0] = x; qy[0] = y; seen[y] = 1ull << x;
    for (int i = 0; i < n && n < most; i++) for (int k = 0; k < 4; k++) {
        int a = qx[i] + DX[k], b = qy[i] + DY[k];
        if (is_free(f, a, b) && !(seen[b] >> a & 1)) { seen[b] |= 1ull << a; qx[n] = a; qy[n++] = b; }
    }
    return n;
}
// Looks again every 6 to 8 frames (a cell and a half), a few cells ahead, and sometimes looks at somebody else for a moment.
static int cpu(const void *state, const Match *m, int p) {
    static const uint8_t pad[4] = { BTN_RIGHT, BTN_DOWN, BTN_LEFT, BTN_UP };
    const Lights *g = state;
    int d = g->dir[p], x = g->x[p], y = g->y[p], every = 6 + (int)luck(m, p, 0) % 3, at = (m->tick + p * 3) % every, was = m->held[p], w = m->tick / 32, fx, fy;
    if (g->phase != RUN || !running(g, p)) return 0;
    if (at) return at < 5 ? was : was & BTN_B;
    if (g->t > EASY && luck(m, p, w + 99) % 100 < 9 + luck(m, p, 2) % 5) return was & BTN_B; // not looking
    fence(m, g->t + 20, &fx, &fy);
    Field f = { g->grid, fx, fy, W - fx, H - fy };
    int look = 4 + (int)luck(m, p, w) % 6, best = -1, go = d, ahead = 0, room = 0, b = 0, foe = -1, fd = 18;
    for (int q = 0; q < MAXP; q++) if (q != p && running(g, q) && !(m->teams && m->team[q] == m->team[p])) { int e = abs(g->x[q] - x) + abs(g->y[q] - y); if (e < fd) { fd = e; foe = q; } }
    for (int k = 0; k < 4; k++) {
        if (k == (d ^ 2)) continue;
        int n = 0, side = 0, v;
        while (n < look && is_free(&f, x + DX[k] * (n + 1), y + DY[k] * (n + 1))) n++;
        if (k == d) ahead = n;
        if (!n) continue;
        for (int q = 0; q < MAXP; q++) if (q != p && running(g, q)) for (int i = 0; i < 3; i++) // someone's feet, and the cells right in front of them
            if (g->t > CALM - 20) for (int j = 1; j <= n && j < 4; j++) if (g->x[q] + DX[g->dir[q]] * i == x + DX[k] * j && g->y[q] + DY[g->dir[q]] * i == y + DY[k] * j) n = j - 1;
        for (int s = 1; s < 4; s += 2) { int a = x + DX[k] * n, c = y + DY[k] * n, e = (k + s) & 3; for (int i = 0; i < 5 && is_free(&f, a += DX[e], c += DY[e]); i++) side++; }
        int open = n ? pocket(&f, x + DX[k], y + DY[k], 50) : 0;
        if (open > room) room = open;
        v = n * 5 + side * 2 + open + (k == d ? 16 : 0) + (int)luck(m, p, m->tick / 48 * 4 + k) % 45;
        if (foe >= 0 && n > 3 && luck(m, p, 1) % 3) { // cut them off
            int a = g->x[foe] + DX[g->dir[foe]] * 6 - x, c = g->y[foe] + DY[g->dir[foe]] * 6 - y;
            if (a * DX[k] + c * DY[k] > 2) v += 14;
        }
        if (v > best) { best = v; go = k; }
    }
    if (!g->hop[p] && ahead < 3 && room < 40) { // closed in: over it, if there's room behind it
        int a = x + DX[d] * (AIR + 1), c = y + DY[d] * (AIR + 1);
        if (is_free(&f, a, c) && pocket(&f, a, c, 60) > room) return (was & BTN_B) | (BTN_A & ~was);
    }
    if (go != d && g->want[p] == NONE && !g->air[p]) b = pad[go] & ~was;
    if (ahead > 4 && g->energy[p] > (was & BTN_B ? 30 : 160) && luck(m, p, m->tick / 64) % 5 < 2) b |= BTN_B;
    return b;
}

const GameDef game_lights = { "Light Trails", "Last one running wins!", { "+: Turn. Don't hit anything!", "A: Hop over a string of lights", "B: Hold to sprint" },
                              8, 0, SONG_LIGHTS, GAME(Lights), start, step, draw, TEAMS_CAN, icon, demo, cpu };
