// Snowball Dodge: snowballs fly in from every side. Last one standing wins.
// 2 or 3 people play short rounds, the first with 2 wins is the winner. A tied round counts for nobody. With four or more it's one long round.
// Everyone has 2 hearts (3 with four or more people). A roll goes through snowballs, once every 1.5 seconds.
// A pressed up to 8 frames too early still counts.
// Now and then a heart lands on the ice: whoever is hurt and touches it first gets one more, up to 3.
// People who stand in the same place slowly slide apart.
// Every ball shows a red mark at the edge before it enters. Waves: aimed balls, rows with a gap, a spray from a corner,
// big bouncing balls. At the end comes the blizzard, walls without a gap: nobody survives those for long.
// Without hearts you become a snowman: walk around the outside and throw slow balls. Hit someone and you are back in
// with 1 heart. Not anymore in the blizzard, so the game always ends.
// The arena uses the whole screen, whatever the number of people. Balls are slow and few at first, and the waves come gently (decision 0129).
// Endless: everyone together against numbered waves, about 10 seconds each. Every wave has one kind of snow, from wave 10 two.
// Snowmen don't throw: they walk to a friend. When someone on the ice stands in the snowman's circle for a moment, they are
// back with 1 heart. After every third wave everyone gets a heart, and all snowmen are back. Everybody out: the end.
// In teams (0142, not endless): the rounds stay as they are (short rounds only at 1 v 1, as the room evens the teams with CPUs).
// A snowman's ball flies through friends: only someone of the other team gets them back in. A round ends when one team has nobody
// left on the ice: that team loses the round. When time is up the team with the most hearts on the ice wins it; the same: nobody.
// Everyone of the round's team still on the ice gets a star (m->own), and the team's stars added up are the score: most rounds won wins.
#include "../park.h"

enum { BALLS = 64, WAVE_BALLS = 54, PUFFS = 10, FX = 34 };  // effects: the puffs have their own places, so they never wipe a text. the last 10 balls are kept for the snowmen, one each
enum { CX = 120, CY = 97, RING = 9 };           // middle of the arena; how far outside it the snowmen walk
enum { WALK = 350, WALK_DIAG = 250, ROLL = 650, ROLL_DIAG = 460, ROLL_TIME = 22, ROLL_WAIT = 90, SAFE = 80, READY = 16, SOON = 8 };
enum { BLIZZARD = 64 * 60, SHORT_BLIZZARD = 22 * 60, STORM_TIME = 16 * 60, SAME_MOMENT = 4, STILL_IN = 100000 };
enum { WINS = 2, WIN = 1000000, MAX_ROUNDS = 5, ROUND_END = 150 };  // short rounds: wins you need, what one counts in the score, the pause after a round
enum { MAX_HEARTS = 3, FALL = 40, HEART_TIME = 360, GRAB = 6 }; // the heart on the ice: frames it falls, stays, and the time in which two people can both touch it
enum { WAVE_TIME = 390, WARM = 45, CIRCLE = 15, BONUS = 3 }; // endless: frames with new snowballs in a wave, frames to get a snowman back, how near, waves until everyone gets a heart
enum { AIMED, ROWS, GIANTS, CORNERS, RAIN, SPIN, KINDS };
enum { NONE, SMALL, BIG };
enum { FX_PUFF, FX_SPLAT, FX_OUT, FX_BACK, FX_HEART, FX_STAR };
typedef struct { int32_t x, y; int16_t vx, vy; uint8_t kind, warn, bounces, target, owner, sound, zero[2]; } Ball; // target, owner: seat + 1, or 0. sound: when it starts to fly
typedef struct { int32_t x, y; int8_t dx, dy, look; uint8_t hearts, flip, roll, wait, safe, moving, snowman, hop, ready, warm, soon, zero[2]; } Guy; // look: 0 down, 1 up, 2 side. ready: the roll is just back. warm: endless, a friend is getting them back. soon: A was just pressed. zero: no padding, everyone's state must be the same
typedef struct { int16_t x, y; uint8_t kind, t; } Fx;
typedef struct {
    int32_t hw, hh;                     // half the arena, in pixels. All places are measured from its middle
    int32_t t, round, blizzard;         // frames since this round began, its number from 0, when its blizzard starts
    int32_t wins[MAXP];
    int32_t wave, next, out_tick, ending, next_fx, next_puff;
    int32_t heart_x, heart_y, heart, grab, grabbed; // frames the heart is there, frames since the first touch, who touched it (bits)
    int32_t wt, kind, kind2, attacks;   // endless: frames since this wave began (its number from 0 is in wave), its kinds of snow (kind2 can be -1)
    int32_t aimed[MAXP];                // how many balls were aimed at them, so everyone gets the same
    Guy guy[MAXP];
    Ball ball[BALLS];
    Fx fx[FX];
    int32_t clean[MAXP], clean_t, clean_p; // the results page (0140): frames each person has been on the ice without a hit, the longest of all and who (seat + 1, 0: nobody yet)
    int32_t round_won;                  // in teams: the team that won the last round + 1, 0: nobody (yet)
} Dodge;

static int sign(int v) { return (v > 0) - (v < 0); }
static int in(const Dodge *g, const Match *m, int p) { return m->here[p] && g->guy[p].hearts; }
static void effect(Dodge *g, int kind, int x, int y) {
    g->fx[kind == FX_PUFF ? g->next_puff++ % PUFFS : PUFFS + g->next_fx++ % (FX - PUFFS)] = (Fx){ x / ONE, y / ONE, kind, 1 };
}

static int rounds(const Match *m) { return m->players < 4 && !m->endless; }
static int team_in(const Dodge *g, const Match *m, int t) { int n = 0; for (int p = 0; p < MAXP; p++) n += in(g, m, p) && m->team[p] == t; return n; } // on the ice
static int friends(const Match *m, int p, int q) { return m->teams && m->team[p] == m->team[q]; } // never in versus
static int storm(const Dodge *g) { return g->t >= g->blizzard - 100; }
static int best_now(const Match *m) { // the best score of this round
    int best = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && m->score[p] % WIN > best) best = m->score[p] % WIN;
    return best;
}
static int sole_winner(const Match *m) { // 1 if exactly one person has the best score
    int best = best_now(m), n = 0;
    for (int p = 0; p < MAXP; p++) n += m->here[p] && m->score[p] % WIN == best;
    return n == 1;
}
static void set_score(const Dodge *g, Match *m, int p, int v) { if (!m->teams) m->score[p] = g->wins[p] * WIN + v; } // in teams the stars are the score (team_end_round)

static void next_round(Dodge *g, Match *m) {
    g->t = g->wave = g->ending = g->heart = g->grab = g->grabbed = g->round_won = 0;
    g->next = g->round ? 80 : 50;
    g->out_tick = -100;
    memset(g->ball, 0, sizeof g->ball);
    memset(g->aimed, 0, sizeof g->aimed);
    int here = count_here(m), n = rnd(m, here), turn = here == 2 ? 0 : 192; // a circle, with a random first place
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int a = turn + n++ * 256 / here;
        g->guy[p] = (Guy){ .x = icos(a) * g->hw * 6 / 10, .y = isin(a) * g->hh * 6 / 10, .dy = 1, .hearts = rounds(m) ? 2 : 3 };
        set_score(g, m, p, STILL_IN + g->guy[p].hearts);
    }
}
static void start(void *state, Match *m) {
    Dodge *g = state;
    g->hw = 102;                // the whole screen: the snowmen walk just inside its edge
    g->hh = rounds(m) ? 60 : 66; // short rounds have a line of text at the bottom
    g->blizzard = rounds(m) ? SHORT_BLIZZARD : BLIZZARD;
    if (m->endless) { g->blizzard = 1 << 30; g->kind2 = -1; }
    next_round(g, m);
    if (m->teams) { for (int p = 0; p < MAXP; p++) m->own[p] = 0; team_sum(m); } // no stars yet
}

// ---- waves
static Ball *add(Dodge *g, int kind, int x, int y, int angle, int speed, int warn) {
    for (int i = 0; i < WAVE_BALLS; i++) {
        Ball *b = &g->ball[i];
        if (b->kind) continue;
        *b = (Ball){ .x = x * ONE, .y = y * ONE, .vx = icos(angle) * speed / 256, .vy = isin(angle) * speed / 256, .kind = kind, .warn = warn };
        return b;
    }
    return NULL;
}
// A random place on the edge
static void edge(const Dodge *g, Match *m, int *x, int *y) {
    int at = rnd(m, 2 * (g->hw + g->hh)), side = rnd(m, 2) ? 1 : -1;
    if (at < 2 * g->hw) { *x = at - g->hw; *y = side * g->hh; }
    else { *x = side * g->hw; *y = at - 2 * g->hw - g->hh; }
}
// Aims at the people who were aimed at the least
static void aimed(Dodge *g, Match *m, int count, int speed) {
    while (count-- > 0) {
        int best = -1, from = rnd(m, MAXP), x, y;
        for (int i = 0; i < MAXP; i++) {
            int p = (from + i) % MAXP;
            if (in(g, m, p) && (best < 0 || g->aimed[p] < g->aimed[best])) best = p;
        }
        if (best < 0) return;
        g->aimed[best]++;
        // not from right next to them
        for (int tries = 0; tries < 8; tries++) {
            edge(g, m, &x, &y);
            if (abs(x - g->guy[best].x / ONE) + abs(y - g->guy[best].y / ONE) > 70) break;
        }
        Ball *b = add(g, SMALL, x, y, iatan(-y, -x), speed, 55);
        if (b) b->target = best + 1;
    }
}
// A row over a whole side. gap: how wide, 0 for a closed wall. side: 0 from the left, 1 top, 2 right, 3 bottom
static void row(Dodge *g, Match *m, int side, int gap, int speed, int warn) {
    Ball *b = NULL;
    int half = side & 1 ? g->hw : g->hh, n = half * 2 / 12 + 1, room = 0, gaps = side & 1 || m->players > 5 ? 2 : 1, at[2];
    for (int i = 0; i < WAVE_BALLS; i++) room += !g->ball[i].kind;
    if (room < n) return;
    for (int i = 0; i < 2; i++) { // one gap somewhere, or one in each half
        int len = half * 2 / gaps, free = len - gap;
        at[i] = -half + i % gaps * len + gap / 2 + rnd(m, free);
    }
    for (int i = 0; i < n; i++) {
        int s = -half + i * half * 2 / (n - 1), open = 0;
        for (int k = 0; k < gaps; k++) open |= abs(s - at[k]) < gap / 2;
        if (open) continue;
        int far = side == 0 || side == 1 ? -1 : 1;
        b = add(g, SMALL, side & 1 ? s : far * g->hw, side & 1 ? far * g->hh : s, side * 64, speed, warn);
    }
    if (b) b->sound = SFX_WHOOSH;
}
static void spray(Dodge *g, Match *m, int sec, int speed) {
    int corner = rnd(m, 4), back = rnd(m, 2), n = 5 + sec / 12;
    for (int i = 0; i < n; i++) {
        int k = i * 23 % 104;               // swings to and fro between 6 and 58
        k = k < 52 ? k : 104 - k;
        int a = corner * 64 + 6 + (back ? 52 - k : k);
        Ball *b = add(g, SMALL, corner == 0 || corner == 3 ? -g->hw : g->hw, corner < 2 ? -g->hh : g->hh, a, speed, 55 + i * 12);
        if (b && !i) b->sound = SFX_CAST;
    }
}
static void big(Dodge *g, Match *m, int sec, int speed) {
    for (int n = m->players > 6 ? 2 : 1; n > 0; n--) {
        int x, y;
        edge(g, m, &x, &y);
        Ball *b = add(g, BIG, x, y, iatan(-y, -x) + rnd(m, 41) - 20, speed, 70);
        if (!b) return;
        b->bounces = 1 + sec / 20;
        if (n == 1) b->sound = SFX_RUMBLE;
    }
}
static void next_wave(Dodge *g, Match *m) {
    // how hard it is, in seconds of a long round. Short rounds go faster, and every next one starts harder
    int sec = rounds(m) ? clampi(g->t / 36 + g->round * 4, 0, 60) : g->t / 60, left = 0, speed = 230 + sec * 3;
    for (int p = 0; p < MAXP; p++) left += in(g, m, p);
    int few = (left + 2) / 3;
    if (g->t >= g->blizzard) {
        row(g, m, g->wave++ & 3, 0, 520, 40);
        g->next = 60;
        return;
    }
    g->next = 190 - sec;
    if (storm(g)) { g->next = g->blizzard - g->t; return; } // a breath before the blizzard
    int kind = sec < 7 ? 0 : g->wave++ % 6;
    if (kind == 1 || kind == 4) {
        int side = rnd(m, 4);
        row(g, m, side, 52 - sec / 6, speed, 70);
        if (sec >= 50) row(g, m, (side + 1) & 3, 52 - sec / 6, speed, 115);
        g->next += 40;
    } else if (kind == 2) { spray(g, m, sec, speed); g->next += 40; }
    else if (kind == 3) big(g, m, sec, speed * 3 / 4);
    if (kind == 0 || kind == 3 || kind == 5) aimed(g, m, few, speed + 50);
    else if (sec >= 40) aimed(g, m, (few + 1) / 2, speed);
}

// ---- endless: the waves
static int level(const Dodge *g, const Match *m) { int l = g->wave * (6 + m->players) / 9; return clampi(l + l * l / 60, 0, 200); } // how hard it is. Goes up faster with more people: they help each other
static int warm_time(const Dodge *g, const Match *m) { return WARM + clampi(level(g, m) - 20, 0, 120); } // later it takes longer to get someone back
static void attack(Dodge *g, Match *m, int kind) {
    int left = 0, hard = level(g, m), sec = clampi(hard * 2, 0, 60), speed = 220 + clampi(hard, 0, 60) * 5, wait;
    for (int p = 0; p < MAXP; p++) left += in(g, m, p);
    int few = (left + 2) / 3;
    if (kind == AIMED) { aimed(g, m, few, speed + 40); wait = 115; }
    else if (kind == ROWS) { row(g, m, rnd(m, 4), clampi(54 - hard / 3, 38, 54), speed, 70); wait = 160; }
    else if (kind == GIANTS) { big(g, m, sec, speed * 3 / 4); aimed(g, m, (few + 1) / 2, speed); wait = 150; }
    else if (kind == CORNERS) { spray(g, m, sec, speed); wait = 160; }
    else if (kind == RAIN) { // straight down, here and there
        for (int n = g->hw / 28; n > 0; n--) add(g, SMALL, rnd(m, g->hw * 2 - 15) - g->hw + 8, -g->hh, 64, speed - 20 + rnd(m, 60), 55 + rnd(m, 60));
        wait = 85;
    } else { // one after the other around the edge, all to the middle
        int from = rnd(m, 256), turn = rnd(m, 2) ? 1 : -1;
        for (int i = 0; i < 7; i++) {
            int a = from + turn * i * 36, x = icos(a), y = isin(a), far = abs(x) * g->hh > abs(y) * g->hw ? g->hw * 256 / abs(x) : g->hh * 256 / abs(y);
            add(g, SMALL, x * far / 256, y * far / 256, iatan(-y, -x), speed, 55 + i * 14);
        }
        wait = 150;
    }
    g->next = wait * 135 / (100 + hard * 3);
}
static void back_in(Dodge *g, Match *m, int p);
static void step_waves(Dodge *g, Match *m) {
    int flying = 0;
    if (++g->wt < WAVE_TIME) {
        if (--g->next > 0) return;
        attack(g, m, g->kind);
        if (g->kind2 >= 0 && g->attacks++ & 1) { int next = g->next; attack(g, m, g->kind2); g->next = next; }
        return;
    }
    for (int i = 0; i < BALLS; i++) { g->ball[i].bounces = 0; flying += !!g->ball[i].kind; }
    if (flying) return;
    m->points = ++g->wave;
    g->wt = g->attacks = 0;
    g->next = 110; // a breather between waves
    int last = g->kind; // first every kind once, then any
    g->kind = g->wave < KINDS ? g->wave : (last + 1 + rnd(m, KINDS - 1)) % KINDS;
    g->kind2 = g->wave < 9 ? -1 : (g->kind + 1 + rnd(m, KINDS - 1)) % KINDS;
    sfx(m, g->wave % BONUS ? SFX_BELLS : SFX_CHEER, EVERYONE);
    for (int p = 0; p < MAXP && g->wave % BONUS == 0; p++) {
        Guy *u = &g->guy[p];
        if (!m->here[p]) continue;
        if (u->snowman) back_in(g, m, p);
        else if (u->hearts < MAX_HEARTS) { u->hearts++; effect(g, FX_HEART, u->x, u->y); }
    }
}
// The place on the ice next to a snowman: a friend stands there to get them back, and that's where they come in
static void spot(const Dodge *g, const Guy *u, int *x, int *y) { *x = clampi(u->x, (8 - g->hw) * ONE, (g->hw - 8) * ONE); *y = clampi(u->y, (9 - g->hh) * ONE, (g->hh - 11) * ONE); }
static int helper(const Dodge *g, const Match *m, int p) { // who stands in p's circle, or -1
    int x, y;
    spot(g, &g->guy[p], &x, &y);
    for (int q = 0; q < MAXP; q++) if (in(g, m, q) && abs(g->guy[q].x - x) < CIRCLE * ONE && abs(g->guy[q].y - y) < CIRCLE * ONE) return q;
    return -1;
}

// ---- people
static int wants(const Match *m, int p, Guy *u) { // A or B, now or a moment ago
    if (m->pressed[p] & (BTN_A | BTN_B)) u->soon = SOON + 1; else if (u->soon) u->soon--;
    return u->soon;
}
static void walk(Dodge *g, Match *m, int p, int dx, int dy) {
    Guy *u = &g->guy[p];
    int roll = wants(m, p, u);
    if (u->ready) u->ready--;
    if (u->wait && !--u->wait) { u->ready = READY; sfx(m, SFX_TICK, p); }
    if (u->safe) u->safe--;
    u->moving = dx || dy;
    if (!u->roll) {
        if (u->moving) {
            u->dx = dx; u->dy = dy;
            u->look = dx ? 2 : dy < 0;
            if (dx) u->flip = dx < 0;
        }
        if (roll && !u->wait) { u->soon = 0; u->roll = ROLL_TIME; u->wait = ROLL_WAIT; sfx(m, SFX_JUMP, p); effect(g, FX_PUFF, u->x, u->y + 6 * ONE); }
    }
    int diag = u->dx && u->dy, v = u->roll ? diag ? ROLL_DIAG : ROLL : u->moving ? diag ? WALK_DIAG : WALK : 0;
    u->x = clampi(u->x + u->dx * v, (8 - g->hw) * ONE, (g->hw - 8) * ONE);
    u->y = clampi(u->y + u->dy * v, (9 - g->hh) * ONE, (g->hh - 11) * ONE);
    if (u->roll) u->roll--;
}
static void apart(Dodge *g, const Match *m) {
    for (int p = 0; p < MAXP; p++)
        for (int q = p + 1; q < MAXP; q++) {
            Guy *a = &g->guy[p], *b = &g->guy[q];
            int dx = b->x - a->x, dy = b->y - a->y, w = (g->hw - 8) * ONE;
            if (abs(dx) >= 11 * ONE || abs(dy) >= 9 * ONE || !in(g, m, p) || !in(g, m, q) || a->roll || b->roll) continue;
            int x = dx < 0 ? -90 : 90, y = sign(dy) * 45;
            a->x = clampi(a->x - x, -w, w); a->y = clampi(a->y - y, (9 - g->hh) * ONE, (g->hh - 11) * ONE);
            b->x = clampi(b->x + x, -w, w); b->y = clampi(b->y + y, (9 - g->hh) * ONE, (g->hh - 11) * ONE);
        }
}
// Moves a new snowman along the edge to the nearest free place
static void find_room(Dodge *g, const Match *m, int p) {
    Guy *u = &g->guy[p];
    int w = g->hw + RING, h = g->hh + RING, x = u->x / ONE, y = u->y / ONE, all = 4 * (w + h);
    int at = y == -h ? x + w : x == w ? 2 * w + y + h : y == h ? 2 * w + 2 * h + w - x : 4 * w + 2 * h + h - y; // clockwise from the top left
    for (int i = 0; i < 40; i++) {
        int k = (at + (i & 1 ? 1 : -1) * ((i + 1) / 2) * 8 + all) % all, free = 1;
        if (k < 2 * w) { x = k - w; y = -h; }
        else if (k < 2 * w + 2 * h) { x = w; y = k - 2 * w - h; }
        else if (k < 4 * w + 2 * h) { x = w - (k - 2 * w - 2 * h); y = h; }
        else { x = -w; y = h - (k - 4 * w - 2 * h); }
        for (int q = 0; q < MAXP; q++) free &= q == p || !m->here[q] || !g->guy[q].snowman || abs(g->guy[q].x / ONE - x) >= 15 || abs(g->guy[q].y / ONE - y) >= 18;
        if (free) break;
    }
    u->x = x * ONE; u->y = y * ONE;
}
static void snowman(Dodge *g, Match *m, int p, int dx, int dy) {
    Guy *u = &g->guy[p];
    int w = (g->hw + RING) * ONE, h = (g->hh + RING) * ONE, x = u->x, y = u->y;
    if (abs(y) == h) u->x = clampi(x + dx * WALK, -w, w);               // along the top or bottom
    if (u->x == x && abs(x) == w) u->y = clampi(y + dy * WALK, -h, h);  // along a side
    for (int q = 0; q < MAXP; q++) { // not onto another snowman (unless that moves apart)
        const Guy *o = &g->guy[q];
        int nx = abs(o->x - u->x), ny = abs(o->y - u->y);
        if (q == p || !m->here[q] || !o->snowman || nx >= 13 * ONE || ny >= 16 * ONE) continue;
        if (nx + ny < abs(o->x - x) + abs(o->y - y)) { u->x = x; u->y = y; break; }
    }
    u->moving = u->x != x || u->y != y;
    if (u->hop) u->hop--;
    if (m->endless) {
        int q = u->hop ? -1 : helper(g, m, p);
        if (q < 0) { if (u->warm && m->tick & 1) u->warm--; }
        else if (++u->warm >= warm_time(g, m)) { sfx(m, SFX_RESCUE, q); back_in(g, m, p); }
        else if (u->warm % 12 == 1) { sfx(m, SFX_TICK, p); sfx(m, SFX_TICK, q); }
        return;
    }
    int throw = wants(m, p, u);
    if (u->wait && !--u->wait) sfx(m, SFX_SELECT, p);
    Ball *b = &g->ball[WAVE_BALLS + p];
    if (throw && !u->wait && !b->kind && !g->ending) {
        u->soon = 0;
        // straight in, or to the middle from a corner
        int sx = abs(u->x) > g->hw * ONE ? -sign(u->x) : 0, sy = abs(u->y) > g->hh * ONE ? -sign(u->y) : 0, v = sx && sy ? 230 : 320;
        *b = (Ball){ .x = clampi(u->x, -g->hw * ONE, g->hw * ONE), .y = clampi(u->y, -g->hh * ONE, g->hh * ONE), .vx = sx * v, .vy = sy * v, .kind = SMALL, .warn = 25, .owner = p + 1 };
        u->wait = m->players < 7 ? 110 : 150;
        u->hop = 14;
        sfx(m, SFX_CAST, p);
    }
}
static void hit(Dodge *g, Match *m, int p) {
    Guy *u = &g->guy[p];
    u->safe = SAFE;
    g->clean[p] = 0;
    effect(g, FX_SPLAT, u->x, u->y);
    if (--u->hearts) { set_score(g, m, p, STILL_IN + u->hearts); sfx(m, SFX_HURT, p); return; }
    // out: they go to the nearest place around the arena. Out at almost the same moment is the same place
    if (m->tick - g->out_tick > SAME_MOMENT) { g->out_tick = m->tick; if (rounds(m)) sfx(m, SFX_CRASH, EVERYONE); }
    if (!rounds(m)) sfx(m, SFX_CRASH, p); // a big or endless game: only the one who went out, or the room hears crashes all the time
    set_score(g, m, p, g->out_tick + 1);
    effect(g, FX_OUT, u->x, u->y);
    sfx(m, SFX_SNOWED, p);
    int w = g->hw + RING, h = g->hh + RING;
    if (w * ONE - abs(u->x) < h * ONE - abs(u->y)) u->x = (u->x < 0 ? -w : w) * ONE;
    else u->y = (u->y < 0 ? -h : h) * ONE;
    u->snowman = 1; u->roll = u->ready = 0; u->hop = 30; u->wait = 60;
    find_room(g, m, p);
}
// A snowman hit someone (endless: a friend helped): back on the ice, at the edge where they stand
static void back_in(Dodge *g, Match *m, int p) {
    Guy *u = &g->guy[p];
    int x, y;
    spot(g, u, &x, &y);
    *u = (Guy){ .x = x, .y = y, .dy = 1, .hearts = 1, .safe = SAFE + 10 };
    set_score(g, m, p, STILL_IN + 1);
    for (int q = 0; q < MAXP; q++) if (in(g, m, q) && g->aimed[q] > g->aimed[p]) g->aimed[p] = g->aimed[q]; // not the next target for ages
    effect(g, FX_BACK, x, y);
    effect(g, FX_PUFF, x, y);
    sfx(m, SFX_RESCUE, p);
}
static void step_heart(Dodge *g, Match *m) {
    if (!g->heart) {
        if (g->t % (rounds(m) ? 8 * 60 : m->endless ? 10 * 60 : 13 * 60) || g->t + FALL + 120 > g->blizzard) return;
        int best = -1;
        for (int i = 0; i < 8; i++) { // a place that's far from everyone
            int x = (rnd(m, g->hw * 2 - 40) - g->hw + 20) * ONE, y = (rnd(m, g->hh * 2 - 44) - g->hh + 22) * ONE, near = 9999;
            for (int p = 0; p < MAXP; p++) {
                int d = (abs(g->guy[p].x - x) + abs(g->guy[p].y - y)) / ONE;
                if (in(g, m, p) && d < near) near = d;
            }
            if (near > best) { best = near; g->heart_x = x; g->heart_y = y; }
        }
        g->heart = 1;
        g->grab = g->grabbed = 0;
        sfx(m, SFX_GLINT, EVERYONE);
        return;
    }
    g->heart++;
    if (g->heart > FALL)
        for (int p = 0; p < MAXP; p++)
            if (in(g, m, p) && g->guy[p].hearts < MAX_HEARTS && abs(g->guy[p].x - g->heart_x) < 12 * ONE && abs(g->guy[p].y - g->heart_y) < 12 * ONE) g->grabbed |= 1 << p;
    if (g->grabbed && ++g->grab >= GRAB) {
        for (int p = 0; p < MAXP; p++) {
            Guy *u = &g->guy[p];
            if (!(g->grabbed >> p & 1) || !in(g, m, p)) continue;
            if (u->hearts < MAX_HEARTS) u->hearts++;
            set_score(g, m, p, STILL_IN + u->hearts);
            effect(g, FX_HEART, u->x, u->y);
            sfx(m, SFX_CATCH, p);
        }
        g->heart = 0;
    } else if (g->heart > FALL + HEART_TIME || storm(g)) g->heart = 0;
}

static void move_ball(Dodge *g, Match *m, Ball *b) {
    if (b->warn) {
        // aimed balls follow their target until shortly before they fly
        if (b->target && b->warn > 16 && in(g, m, b->target - 1)) {
            const Guy *u = &g->guy[b->target - 1];
            int v = isqrt(b->vx * b->vx + b->vy * b->vy), a = iatan((u->y - b->y) / 16, (u->x - b->x) / 16);
            if (b->warn % 4 == 0) { b->vx = icos(a) * (v + 1) / 256; b->vy = isin(a) * (v + 1) / 256; }
        }
        if (!--b->warn && b->sound) sfx(m, b->sound, EVERYONE);
        return;
    }
    b->x += b->vx;
    b->y += b->vy;
    int w = g->hw * ONE, h = g->hh * ONE;
    if (b->bounces) {
        int r = 9 * ONE, bx = abs(b->x) > w - r && sign(b->x) == sign(b->vx), by = abs(b->y) > h - r && sign(b->y) == sign(b->vy);
        if (bx) b->vx = -b->vx;
        if (by) b->vy = -b->vy;
        if (bx || by) { b->bounces--; effect(g, FX_PUFF, b->x, b->y); sfx(m, SFX_BOUNCE, EVERYONE); }
    } else if (abs(b->x) > w + ONE || abs(b->y) > h + ONE) { effect(g, FX_PUFF, b->x, b->y); b->kind = NONE; }
}

// Whoever is best in this round gets a win. A tie: nobody does
static void end_round(Dodge *g, Match *m) {
    int best = best_now(m), winners = 0;
    for (int p = 0; p < MAXP; p++) winners += m->here[p] && m->score[p] % WIN == best;
    if (winners != 1) { sfx(m, SFX_AWW, EVERYONE); return; }
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int won = m->score[p] % WIN == best;
        if (won) { g->wins[p]++; m->score[p] += WIN; }
        sfx(m, won ? SFX_CHEER : SFX_AWW, p);
    }
}

// In teams: the team with nobody left on the ice loses the round; time up: the most hearts on the ice win it, the same: nobody.
// The winners still on the ice get a star each (all snowmen, as the other team left: all of them), and everyone of the team a win (short rounds: 2 wins end the game)
static void team_end_round(Dodge *g, Match *m) {
    int in_t[2] = { 0 }, hearts[2] = { 0 }, here[2] = { 0 };
    for (int p = 0; p < MAXP; p++) if (m->here[p]) { here[m->team[p] & 1]++; if (in(g, m, p)) { in_t[m->team[p] & 1]++; hearts[m->team[p] & 1] += g->guy[p].hearts; } }
    int none = !in_t[0] && !in_t[1]; // both out at the same moment: a tie, unless the other team all left
    if (none) { in_t[0] = here[0]; in_t[1] = here[1]; }
    int w = in_t[0] && !in_t[1] ? 0 : in_t[1] && !in_t[0] ? 1 : !in_t[0] || hearts[0] == hearts[1] ? -1 : hearts[1] > hearts[0];
    g->round_won = w + 1;
    if (w < 0) { sfx(m, SFX_AWW, EVERYONE); return; }
    for (int p = 0; p < MAXP; p++) {
        int won = m->here[p] && m->team[p] == w;
        if (won) g->wins[p]++;
        if (won && (in(g, m, p) || none)) { m->own[p]++; effect(g, FX_STAR, g->guy[p].x, g->guy[p].y); }
        if (m->here[p]) sfx(m, won ? SFX_CHEER : SFX_AWW, p);
    }
    team_sum(m);
}

static void step(void *state, Match *m) {
    Dodge *g = state;
    g->t++;
    for (int i = 0; i < FX; i++) if (g->fx[i].t && ++g->fx[i].t > (g->fx[i].kind >= FX_OUT ? 50 : 18)) g->fx[i].t = 0;
    if (!g->ending && g->t == g->blizzard - 100) sfx(m, SFX_BELLS, EVERYONE);
    if (!g->ending && g->t == g->blizzard) sfx(m, SFX_AVALANCHE, EVERYONE);
    if (m->endless) { if (!g->ending) step_waves(g, m); }
    else if (!g->ending && --g->next <= 0) next_wave(g, m);
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int b = m->held[p], dx = !!(b & BTN_RIGHT) - !!(b & BTN_LEFT), dy = !!(b & BTN_DOWN) - !!(b & BTN_UP);
        if (g->guy[p].snowman) snowman(g, m, p, dx, dy); else walk(g, m, p, dx, dy);
    }
    apart(g, m);
    if (!g->ending) step_heart(g, m);
    for (int i = 0; i < BALLS; i++) {
        Ball *b = &g->ball[i];
        if (!b->kind) continue;
        move_ball(g, m, b);
        if (!b->kind || b->warn || g->ending > SAME_MOMENT) continue;
        int r = (b->kind == BIG ? 13 : 7) * ONE, gone = 0;
        for (int p = 0; p < MAXP; p++) {
            const Guy *u = &g->guy[p];
            int dx = abs(u->x - b->x), dy = abs(u->y + ONE - b->y);
            if (dx >= r || dy >= r || dx * dx + dy * dy >= r * r || !in(g, m, p) || u->roll || u->safe || (b->owner && friends(m, p, b->owner - 1))) continue;
            hit(g, m, p);
            gone = b->kind == SMALL; // two people in one place are both hit
        }
        if (!gone) continue;
        b->kind = NONE;
        int o = b->owner - 1;
        if (o >= 0 && m->here[o] && g->guy[o].snowman && !g->ending && !storm(g)) back_in(g, m, o);
    }
    int left = 0;
    for (int p = 0; p < MAXP; p++) left += in(g, m, p);
    int going = m->teams ? team_in(g, m, 0) && team_in(g, m, 1) : left >= 2; // in teams: until one team has nobody left
    for (int p = 0; p < MAXP; p++) { // only counted for the results page: on the ice and not hit (a new round or a snowman starts again from 0)
        if (!in(g, m, p) || g->ending) { g->clean[p] = 0; continue; }
        if (++g->clean[p] > g->clean_t) { g->clean_t = g->clean[p]; g->clean_p = p + 1; }
    }
    if (m->endless) { // everybody out: the end
        if (left && !g->ending) return;
        if (++g->ending == 1) sfx(m, SFX_AWW, EVERYONE);
        if (g->ending > 80) m->over = 1;
        return;
    }
    // a moment to see who won. Balls still fly for the first part, so almost the same moment is a tie
    if (going && !g->ending && g->t < g->blizzard + STORM_TIME) return;
    if (going && !g->ending) g->ending = SAME_MOMENT + 1; // time is up: the most hearts win (in teams: the team's on the ice)
    if (++g->ending == SAME_MOMENT + 2) {
        for (int i = 0; i < BALLS; i++) if (g->ball[i].kind) { effect(g, FX_PUFF, g->ball[i].x, g->ball[i].y); g->ball[i].kind = NONE; }
        g->heart = 0;
        if (m->teams) team_end_round(g, m);
        else if (rounds(m)) end_round(g, m);
    }
    int done = !rounds(m) || count_here(m) < 2 || g->round == MAX_ROUNDS - 1;
    for (int p = 0; p < MAXP; p++) done |= m->here[p] && g->wins[p] >= WINS;
    if (g->ending > 70 && done) m->over = 1;
    else if (g->ending >= ROUND_END) { g->round++; next_round(g, m); sfx(m, SFX_GO, EVERYONE); }
}

// ---- picture
static const char *const heart[] = { ".k.k.", "kRkRk", "kRRRk", ".kRk.", "..k.." };
static const char *const star[] = { "...k...", "..kYk..", "kkkYkkk", "kYYYYYk", ".kYYYk.", ".kYkYk.", ".kk.kk." };
static const char *const man[] = {
    "....kkkkkk....", "....keeeek....", "....kRRRRk....", "..kkkkkkkkkk..", "...kwwwwwwk...", "...kwkwwkwk...", "...kwwOOwwk...", "...kwwwwwSk...",
    "....kkkkkk....", "..kkwwwwwwkk..", ".kwwwwkwwwwSk.", ".kwwwwwwwwwSk.", ".kwwwwkwwwSSk.", "..kwwwwwwSSk..", "...kkkkkkkk..." };

static void draw_warning(const Ball *b, int tick, int x, int y) {
    if (b->warn > 60 || b->owner) return;
    int v = isqrt(b->vx * b->vx + b->vy * b->vy) + 1, r = b->kind == BIG ? 6 : 3, hot = b->warn < 16 || tick / 5 & 1;
    for (int i = 1; i < 4; i++) { // dots show where it will go
        int at = i * (r + 3) + (60 - b->warn) / 6 % 4;
        rect(x + b->vx * at / v - 1, y + b->vy * at / v - 1, 2, 2, RGB(216, 40, 56));
    }
    disc(x, y, r + 1, r + 1, RGB(80, 16, 40));
    disc(x, y, r, r, hot ? RGB(248, 72, 64) : RGB(248, 200, 64));
}
static void draw_ball(const Match *m, const Ball *b, int x, int y) {
    int dark = b->owner ? shade_of(m, b->owner - 1) : RGB(40, 56, 104); // a snowman's ball: their color (in teams the team's)
    if (b->kind == BIG) {
        int turn = (b->x + b->y) / ONE * 3; // rolls
        disc(x, y + 5, 10, 8, RGB(96, 136, 192));
        disc(x, y, 10, 10, dark); disc(x, y, 9, 9, RGB(184, 208, 240)); disc(x - 1, y - 1, 7, 7, RGB(248, 248, 248));
        for (int i = 0; i < 3; i++) rect(x + icos(turn + i * 85) * 5 / 256 - 1, y + isin(turn + i * 85) * 5 / 256 - 1, 2, 2, RGB(144, 176, 224));
        return;
    }
    disc(x + 1, y + 3, 4, 3, RGB(96, 136, 192));
    disc(x, y, 4, 4, dark); disc(x, y, 3, 3, RGB(200, 216, 248)); disc(x - 1, y - 1, 2, 2, RGB(248, 248, 248));
}
static void draw_ring(const Dodge *g, const Match *m, int p, int x, int y, int me) { // on the ice, under everyone: never over the feet of whoever stands next to them
    const Guy *u = &g->guy[p];
    if (u->snowman) {
        if (p == me && y < 40) for (int i = 0; i < 16; i++) { // no room for the arrow above you: it points up from below
            Sheet row = { 16, 1, 1, art_arrow.px + (m->tick / 16 & 1) * 256 + i * 16 };
            sprite(&row, 0, x, y + 21 - i, 0);
        }
        return;
    }
    ellipse(x, y + 6, 9, 4, shade_of(m, p)); ellipse(x, y + 5, 9, 4, color_of(m, p)); ellipse(x, y + 5, 8, 3, color_of(m, p));
    if (p == me && u->ready / 4 & 1) { ellipse(x, y + 5, 10, 5, RGB(248, 248, 248)); ellipse(x, y + 5, 9, 4, RGB(248, 248, 248)); } // the roll is back
}
static void draw_circle(const Dodge *g, const Match *m, int p, int cx, int cy) { // endless: stand here to get this snowman back
    const Guy *u = &g->guy[p];
    int x, y, r = m->tick / 12 & 1, all = warm_time(g, m);
    spot(g, u, &x, &y);
    x = cx + x / ONE; y = cy + y / ONE + 4;
    disc(x, y, 14 + r, 8 + r, seat_shade[p]); disc(x, y, 13 + r, 7 + r, RGB(216, 232, 248));
    if (u->warm) disc(x, y, 13 * u->warm / all, 7 * u->warm / all, seat_color[p]);
}
static void draw_guy(const Dodge *g, const Match *m, int p, int x, int y, int me) {
    const Guy *u = &g->guy[p];
    if (u->snowman) {
        int up = u->hop ? isin((u->hop % 15) * 9) * 5 / 256 : u->moving ? m->tick / 5 & 1 : 0;
        up = clampi(up, 0, y - 21); // the hat stays under the top line
        disc(x, y + 7, 7, 2, RGB(136, 160, 208));
        art(man, 15, x, y - up, 0);
        rect(x - 4, y - up, 8, 3, shade_of(m, p)); rect(x - 4, y - up, 8, 2, color_of(m, p)); rect(x + 2, y - up + 2, 2, 4, color_of(m, p)); // scarf, in teams the team's color
        if (p == me && y >= 40) sprite(&art_arrow, m->tick / 16 & 1, x, y - 14, 0);
        return;
    }
    int f = u->look == 2 ? MINI_SIDE : u->look ? MINI_UP : MINI_DOWN, won = !m->endless && g->ending > SAME_MOMENT + 2 && (m->teams ? g->round_won == m->team[p] + 1 : m->score[p] % WIN == best_now(m) && (!rounds(m) || sole_winner(m)));
    if (won) f = MINI_CHEER;
    else if (u->roll) f = MINI_ROLL + (ROLL_TIME - 1 - u->roll) * 4 / ROLL_TIME;
    else if (u->safe > SAFE - 16) f = MINI_HIT;
    else if (u->moving) f += walk_frame(m->tick);
    int flip = u->look == 2 || u->roll ? u->flip : 0, up = won ? g->ending / 6 % 2 * 3 : 0;
    sprite(&art_mini[m->who[p]], f, x, y - up, flip);
    if (p == me) sprite(&art_arrow, m->tick / 16 & 1, x, y - up - 14, 0);
    if (!won && u->safe / 4 & 1) sprite_flat(&art_mini[m->who[p]], f, x, y, flip, color_of(m, p)); // flashes while nothing can hit them
    for (int i = 0; i < u->hearts; i++) art(heart, 5, x + i * 6 - (u->hearts - 1) * 3, y + 13, 0);
}
static void draw_heart(const Dodge *g, int x, int y) { sprite(&art_heart, 0, x, y - (g->heart < FALL ? (FALL - g->heart) * 3 : g->heart / 12 & 1), 0); }
static void put(int (*list)[2], int n, int y, int what) { // adds to a list from back to front. In the same place: the new one in front
    for (; n > 0 && list[n - 1][0] > y; n--) memcpy(list[n], list[n - 1], sizeof *list);
    list[n][0] = y; list[n][1] = what;
}

static void draw(const void *state, const Match *m, int me) {
    const Dodge *g = state;
    const Guy *mine = me >= 0 ? &g->guy[me] : NULL;
    int ox = mine && mine->safe > SAFE - 10 && !m->over ? (mine->safe & 2) * 2 - 2 : 0, cx = CX + ox, cy = rounds(m) ? CY - 6 : CY, left = 0; // a shake when you are hit
    int x0 = cx - g->hw, y0 = cy - g->hh, w = g->hw * 2, h = g->hh * 2;
    backdrop(&art_arena, 0, 0);
    // the ice, with a candy cane edge
    rect(x0 - 3, y0 - 3, w + 7, h + 8, RGB(144, 168, 216));
    rect(x0 - 3, y0 - 3, w + 6, h + 6, RGB(88, 24, 48));
    for (int i = 0; i < w + 4; i++) { int c = (i / 5 & 1) ? RGB(224, 48, 56) : RGB(248, 248, 248); rect(x0 - 2 + i, y0 - 2, 1, 2, c); rect(x0 - 2 + i, y0 + h, 1, 2, c); }
    for (int i = 0; i < h + 4; i++) { int c = (i / 5 & 1) ? RGB(224, 48, 56) : RGB(248, 248, 248); rect(x0 - 2, y0 - 2 + i, 2, 1, c); rect(x0 + w, y0 - 2 + i, 2, 1, c); }
    rect(x0, y0, w, h, RGB(152, 192, 232));
    rect(x0, y0, w, 3, RGB(112, 152, 208));
    for (int i = 0; i < 14; i++) { // scratches on the ice
        int x = x0 + 8 + (i * 89 + i * i * 7) % (w - 24), y = y0 + 10 + i * 41 % (h - 20);
        line(x, y, x + 6 + i % 3 * 3, y - 3 - i % 2 * 2, i & 1 ? RGB(184, 216, 248) : RGB(136, 176, 224));
    }
    // a snowflake in the middle
    for (int i = 0; i < 6; i++) {
        int a = i * 256 / 6 + 21, x = cx + icos(a) * 24 / 256, y = cy + isin(a) * 24 / 256, bx = cx + icos(a) * 15 / 256, by = cy + isin(a) * 15 / 256;
        line(cx, cy, x, y, RGB(184, 216, 248));
        line(bx, by, bx + icos(a + 36) * 8 / 256, by + isin(a + 36) * 8 / 256, RGB(184, 216, 248));
        line(bx, by, bx + icos(a - 36) * 8 / 256, by + isin(a - 36) * 8 / 256, RGB(184, 216, 248));
    }
    int heart_on = g->heart && (g->heart < FALL + HEART_TIME - 90 || g->heart / 5 & 1);
    if (heart_on) { // the heart's shadow
        int x = cx + g->heart_x / ONE, y = cy + g->heart_y / ONE, r = g->heart < FALL ? g->heart / 8 : 5;
        disc(x, y + 8, r + 2, r / 2 + 1, RGB(96, 136, 192));
        if (g->heart >= FALL) ellipse(x, y, 10 + g->heart / 8 % 3, 10 + g->heart / 8 % 3, RGB(248, 248, 248));
    }
    char t[40];
    if (rounds(m) && g->round && g->t < 60) { // under the people
        snprintf(t, sizeof t, "Round %d", (int)g->round + 1);
        text_big(CX, cy, t, YELLOW, 2);
    }
    if (m->endless && !g->ending && (g->wave ? g->wt < 100 : m->tick >= 40 && g->wt < 140)) { // the first one after GO!
        static const char *const kinds[KINDS] = { "Snowballs", "Rows", "Giants", "Corners", "Snowfall", "Circle" };
        int by = cy; // away from you when you stand by the middle line, so it never hides you
        if (mine && mine->hearts && abs(mine->y / ONE) < 30) by = mine->y > 0 ? cy - 36 : cy + 30;
        snprintf(t, sizeof t, "Wave %d", (int)g->wave + 1);
        text_big(CX, by - 12, t, YELLOW, 2);
        snprintf(t, sizeof t, g->kind2 < 0 ? "%s!" : "%s + %s!", kinds[g->kind], g->kind2 < 0 ? "" : kinds[g->kind2]);
        text(CX, by + 8, t, WHITE);
        if (g->wave && g->wave % BONUS == 0) text(CX, by + 24, "+1 life for everyone!", GREEN);
    }
    for (int p = 0; p < MAXP && m->endless; p++) if (m->here[p] && g->guy[p].snowman && !g->ending) draw_circle(g, m, p, cx, cy);
    // a snowman sees where the ball will go
    if (mine && mine->snowman && !m->endless && !mine->wait && !g->ending) {
        int x = mine->x / ONE, y = mine->y / ONE, sx = abs(x) > g->hw ? -sign(x) : 0, sy = abs(y) > g->hh ? -sign(y) : 0;
        for (int i = 0; i < 5; i++) rect(cx + x + sx * (14 + i * 7 + m->tick / 6 % 7) - 1, cy + y + sy * (14 + i * 7 + m->tick / 6 % 7) - 1, 2, 2, shade_of(m, me));
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) draw_ring(g, m, p, cx + g->guy[p].x / ONE, cy + g->guy[p].y / ONE, me);
    // people, snowballs and the heart from back to front, by where they touch the ice
    int list[MAXP + BALLS + 1][2], n = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) { left += g->guy[p].hearts > 0; put(list, n++, g->guy[p].y / ONE + 7, p); }
    if (heart_on) put(list, n++, g->heart_y / ONE + 8, 100);
    for (int i = 0; i < BALLS; i++) if (g->ball[i].kind && (!g->ball[i].warn || g->ball[i].owner)) put(list, n++, g->ball[i].y / ONE + (g->ball[i].kind == BIG ? 11 : 8), 200 + i);
    for (int i = 0; i < n; i++) {
        int k = list[i][1];
        if (k >= 200) draw_ball(m, &g->ball[k - 200], cx + g->ball[k - 200].x / ONE, cy + g->ball[k - 200].y / ONE);
        else if (k == 100) draw_heart(g, cx + g->heart_x / ONE, cy + g->heart_y / ONE);
        else draw_guy(g, m, k, cx + g->guy[k].x / ONE, cy + g->guy[k].y / ONE, me);
    }
    if (mine && mine->hearts && (mine->wait || mine->ready) && g->ending <= SAME_MOMENT + 2) { // your roll comes back
        int x = cx + mine->x / ONE, y = cy + mine->y / ONE, full = (ROLL_WAIT - mine->wait) * 12 / ROLL_WAIT;
        rect(x + 11, y - 7, 4, 14, RGB(32, 24, 40));
        rect(x + 12, y + 6 - full, 2, full, RGB(96, 224, 240));
    }
    for (int i = 0; i < BALLS; i++) if (g->ball[i].kind && g->ball[i].warn) draw_warning(&g->ball[i], m->tick, cx + g->ball[i].x / ONE, cy + g->ball[i].y / ONE);
    int tx[FX + 1], ty[FX + 1], tw[FX + 1], texts = 0; // texts never go over each other or over your arrow
    if (mine && mine->hearts) { tx[0] = cx + mine->x / ONE; ty[0] = cy + mine->y / ONE - 14; tw[0] = 6; texts = 1; }
    for (int i = 0; i < FX; i++) {
        const Fx *f = &g->fx[i];
        int x = cx + f->x, y = cy + f->y;
        if (!f->t) continue;
        if (f->kind == FX_PUFF) sprite(&art_puff, (f->t - 1) / 6 % 3, x, y - f->t / 5, 0);
        else if (f->kind == FX_SPLAT) sprite(&art_splat, (f->t - 1) / 6 % 3, x, y, 0);
        else {
            const char *say = f->kind == FX_OUT ? "Out!" : f->kind == FX_BACK ? "I'm back!" : f->kind == FX_STAR ? "+1 star" : "+1";
            int half = text_width(say) / 2 + 1, top = clampi(y - 8 - f->t / 4, 24, GH);
            x = clampi(x, 32, GW - 32); y = top;
            for (int k = 0, tries = 0; k < texts && tries < 40; k++) if (abs(tx[k] - x) < tw[k] + half && abs(ty[k] - y) < 11) {
                y = ty[k] - 11;
                if (y < 21) { x = tx[k] + tw[k] + half; if (x + half > GW) x = tx[k] - tw[k] - half; y = top; } // no room above: next to it, on the screen
                k = -1; tries++;
            }
            tx[texts] = x; ty[texts] = y; tw[texts++] = half;
            text(x, y, say, f->kind == FX_OUT ? RED : f->kind == FX_BACK || f->kind == FX_STAR ? YELLOW : GREEN);
        }
    }
    // falling snow, a lot of it in the blizzard
    int stormy = storm(g);
    for (int i = 0; i < (stormy ? 70 : 18); i++) {
        int x = (i * 73 + m->tick * (stormy ? 3 : 1) / (1 + i % 2)) % GW, y = (i * 47 + m->tick * (stormy ? 2 : 1) / (1 + i % 3)) % GH;
        rect(x, y, 1 + (i % 4 == 0), 1, RGB(248, 248, 248));
    }
    // the top line
    rect(0, 0, GW, 14, RGB(24, 32, 72));
    if (m->endless) {
        int out = 0, who = 0;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && g->guy[p].snowman) { out++; who = m->who[p]; }
        snprintf(t, sizeof t, "Wave %d", (int)g->wave + 1);
        text_at(GW - 6 - text_width(t), 7, t, YELLOW);
        snprintf(t, sizeof t, "Help %s!", out > 1 ? "your friends" : names[who]);
        if (g->ending) text(CX, 7, m->players > 1 ? "Everybody is out!" : "Out!", RED);
        else if (out && mine && !mine->snowman) text(CX, 7, t, WHITE);
    } else if (rounds(m)) { // everyone's face and their wins
        int x = GW - 4;
        for (int p = MAXP - 1; p >= 0; p--) {
            if (!m->here[p]) continue;
            x -= 31;
            rect(x - 5, 0, 15, 14, color_of(m, p)); // in teams the team's color
            Sheet face = art_mini[m->who[p]]; // without the shoes: they don't fit on the line
            face.h = 14;
            sprite(&face, 0, x + 2, 7, 0);
            for (int i = 0; i < WINS; i++) if (i < g->wins[p]) art(star, 7, x + 14 + i * 8, 7, 0); else rect(x + 13 + i * 8, 6, 3, 3, RGB(88, 104, 160));
        }
    } else if (m->teams) { // how many of each team are still on the ice: a red and a blue box, then "left"
        int right = GW - 6 - text_width("left");
        text_at(right, 7, "left", WHITE);
        right -= 4;
        for (int k = 1; k >= 0; k--) { // blue on the right, red left of it, like the teams on the results page
            snprintf(t, sizeof t, "%d", team_in(g, m, k));
            int w = text_width(t) + 8;
            right -= w;
            rect(right, 1, w, 12, k ? RGB(56, 112, 232) : RGB(224, 56, 56)); // color_of()'s team colors
            text(right + w / 2, 7, t, WHITE);
            right -= 3;
        }
    } else {
        snprintf(t, sizeof t, "%d left", left);
        text_at(GW - 6 - text_width(t), 7, t, WHITE);
    }
    if (mine && mine->snowman) {
        if (!g->ending) text_at(6, 7, m->endless ? mine->warm ? "Almost back..." : "Walk to a friend!" : stormy ? mine->wait ? "Snowman" : "A: Throw!" : mine->wait ? m->teams ? "Hit the other team!" : "Hit someone: back in!" : "A: Throw! Hit: back in", mine->wait && !m->endless ? WHITE : YELLOW);
    } else if (mine) for (int i = 0; i < mine->hearts; i++) sprite(&art_heart, 0, 12 + i * 15, 7, 0);
    // between the rounds, when nothing flies
    if (rounds(m) && !g->round && g->t < 150) text(CX, 170, "Win 2 rounds!", RED);
    else if (rounds(m) && m->teams && g->ending > SAME_MOMENT + 2 && !m->over) { // in teams (1 v 1): the team's one person, or the team
        int n = 0, who = 0;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && m->team[p] == g->round_won - 1) { n++; who = m->who[p]; }
        snprintf(t, sizeof t, n == 1 ? "%s wins the round!" : "%s team wins the round!", n == 1 ? names[who] : g->round_won == 1 ? "The red" : "The blue");
        text(CX, 171, g->round_won ? t : "A tie! Nobody wins.", RED);
    }
    else if (rounds(m) && g->ending > SAME_MOMENT + 2 && !m->over) {
        int best = best_now(m), winners = 0, who = 0;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && m->score[p] % WIN == best) { winners++; who = m->who[p]; }
        snprintf(t, sizeof t, "%s wins the round!", names[who]);
        text(CX, 171, winners == 1 ? t : "A tie! Nobody wins.", RED);
    }
    if (stormy && (m->tick / 10 & 3)) text(rounds(m) ? 98 : CX, 7, "Blizzard!", RED);
}

// ---- for the menus
static void icon(int x, int y, int tick) { // someone runs from a big snowball
    int k = tick / 4 % 12, snow = RGB(248, 248, 248), ink = RGB(40, 56, 104);
    k = k < 6 ? k : 12 - k;
    rect(x, y, 48, 32, RGB(120, 176, 232));
    for (int i = 0; i < 24; i++) rect(x + i * 2, y + 30, 2, 2, i / 2 & 1 ? RGB(224, 48, 56) : snow);
    disc(x + 34, y + 27, 11, 2, RGB(80, 120, 184));
    sprite_big(&art_mini[ADAM], MINI_SIDE + walk_frame(tick), x + 33, y + 16, 0, 2);
    for (int i = 0; i < 3; i++) rect(x + 1, y + 10 + i * 5, 2 + k / 2 + (i == 1) * 2, 2, snow);
    disc(x + 11 + k / 2, y + 15, 8, 8, ink); disc(x + 11 + k / 2, y + 15, 7, 7, RGB(184, 208, 240)); disc(x + 10 + k / 2, y + 14, 5, 5, snow);
}
static int go(int dx, int dy) { return (dx > 5 ? BTN_RIGHT : dx < -5 ? BTN_LEFT : 0) | (dy > 5 ? BTN_DOWN : dy < -5 ? BTN_UP : 0); }
// In how many frames a ball hits p who walks this way (60: none). brave: not afraid of the snowman in this seat
static int trouble(const Dodge *g, int p, int dx, int dy, int brave) {
    const Guy *u = &g->guy[p];
    int v = dx && dy ? WALK_DIAG : WALK, first = 60;
    for (int i = 0; i < BALLS; i++) {
        const Ball *b = &g->ball[i];
        int r = (b->kind == BIG ? 17 : 10) * ONE;
        if (!b->kind || b->owner == brave + 1) continue;
        for (int t = b->warn > u->safe ? b->warn : u->safe; t < first; t += 3) {
            int x = clampi(u->x + dx * v * t, (8 - g->hw) * ONE, (g->hw - 8) * ONE), y = clampi(u->y + dy * v * t, (9 - g->hh) * ONE, (g->hh - 11) * ONE);
            if (abs(b->x + b->vx * (t - b->warn) - x) < r && abs(b->y + b->vy * (t - b->warn) - y) < r) first = t;
        }
    }
    return first;
}
// Where p can meet a ball first
static int meet(const Dodge *g, int p, int *x, int *y) {
    const Guy *u = &g->guy[p];
    for (int t = 0; t < 120; t += 3)
        for (int i = 0; i < BALLS; i++) {
            const Ball *b = &g->ball[i];
            if (!b->kind || b->warn > t) continue;
            int bx = b->x + b->vx * (t - b->warn), by = b->y + b->vy * (t - b->warn), dx = abs(bx - u->x), dy = abs(by - u->y);
            if (abs(bx) > (g->hw - 8) * ONE || abs(by) > (g->hh - 11) * ONE || (dx > dy ? dx : dy) > t * WALK_DIAG + 4 * ONE) continue;
            *x = bx / ONE; *y = by / ONE;
            return 1;
        }
    return 0;
}
// Seat 0 is the one to look at. It first walks into two snowballs, so it's out when the line about that comes, and a friend lets it back in
static int demo(const void *state, const Match *m, int p, int line) {
    const Dodge *g = state;
    const Guy *u = &g->guy[p], *s = &g->guy[0];
    int x = u->x / ONE, y = u->y / ONE, tap = m->tick % 8 < 4 ? BTN_A : 0, near = -1, best = 9999, tx, ty;
    if (g->ending) return 0;
    if (u->snowman) { // in front of the nearest person (in teams of the other team), and throw
        int flat = abs(y) > g->hh;
        for (int q = 0; q < MAXP; q++) if (in(g, m, q) && !friends(m, p, q)) { int d = abs(g->guy[q].x / ONE - x) + abs(g->guy[q].y / ONE - y); if (d < best) { best = d; near = q; } }
        if (near < 0) return 0;
        int dx = g->guy[near].x / ONE - x, dy = g->guy[near].y / ONE - y, off = flat ? dx : dy;
        if (abs(off) < 7) return u->wait || m->endless ? 0 : tap;
        return flat ? go(dx, 0) : go(0, dy);
    }
    int friend = 0, part = (m->tick / 50 + p * 2) & 3; // everyone walks around in their own part
    tx = (p & 1 ? 1 : -1) * g->hw / 2 + (part == 0 || part == 3 ? -18 : 18);
    ty = (p & 2 ? 1 : -1) * g->hh / 2 + (part < 2 ? -12 : 12);
    if (!p && line >= 0) {
        int found = meet(g, p, &tx, &ty);
        if (line == 1 && !u->wait && !u->roll && found) // at a snowball, and roll through it
            for (int i = 0; i < BALLS; i++) {
                const Ball *b = &g->ball[i];
                int dx = (b->x - u->x) / ONE, dy = (b->y - u->y) / ONE;
                if (b->kind && !b->warn && abs(dx) < 24 && abs(dy) < 24 && !u->safe) return go(dx, dy) | BTN_A;
            }
        if (found && !u->safe && (line == 2 || (line == 1 && (!u->wait || u->hearts > 1)) || (line == 0 && u->hearts == MAX_HEARTS))) return go(tx - x, ty - y);
        if (found) { tx = (part == 0 || part == 3 ? -1 : 1) * 30; ty = part < 2 ? -20 : 20; }
    }
    if (g->heart > FALL && u->hearts < MAX_HEARTS && (line != 2 || p)) { tx = g->heart_x / ONE; ty = g->heart_y / ONE; }
    if (p && line >= 0 && s->snowman && m->here[0]) { // the nearest friend stands in the way (in teams someone of the other team: its ball flies through friends)
        for (int q = 1; q < MAXP; q++) if (in(g, m, q) && !friends(m, 0, q)) { int d = abs(g->guy[q].x - s->x) / ONE + abs(g->guy[q].y - s->y) / ONE; if (d < best) { best = d; near = q; } }
        if (near == p) {
            friend = 1;
            tx = clampi(s->x / ONE, 30 - g->hw, g->hw - 30); ty = clampi(s->y / ONE, 30 - g->hh, g->hh - 30);
            if (m->endless) { spot(g, s, &tx, &ty); tx /= ONE; ty /= ONE; }
        }
    }
    // the safest way, and then the one to that place. Not a new choice every frame
    int way = m->held[p] & 15, good = -99999;
    if (m->tick % 6 == 0)
        for (int d = 0; d < 9; d++) {
            int dx = (d + 1) % 3 - 1, dy = (d / 3 + 1) % 3 - 1;
            int v = trouble(g, p, dx, dy, friend ? 0 : -2) * 100 - abs(x + dx * 8 - tx) - abs(y + dy * 8 - ty);
            if (v > good) { good = v; way = (dx > 0 ? BTN_RIGHT : dx < 0 ? BTN_LEFT : 0) | (dy > 0 ? BTN_DOWN : dy < 0 ? BTN_UP : 0); }
        }
    int dx = !!(way & BTN_RIGHT) - !!(way & BTN_LEFT), dy = !!(way & BTN_DOWN) - !!(way & BTN_UP);
    return way | (!u->wait && (p || line) && !friend && trouble(g, p, dx, dy, -2) < 10 ? tap : 0);
}

// ---- a CPU player. It decides again a few times a second and holds its buttons until then, like a person
static unsigned luck(const Match *m, int p, unsigned what, unsigned when) { // 0 to 99. The same numbers give the same luck, all game long
    unsigned game = m->luck, h = what * 0x9E3779B1u ^ (when + 1) * 0x85EBCA6Bu ^ (game * 10 + p + 1) * 0xC2B2AE35u; // not m->seed: that changes with every rnd()
    h = (h ^ h >> 15) * 0x2C1B3C6Du; h = (h ^ h >> 12) * 0x297A2D39u;
    return (h ^ h >> 15) % 100;
}
// How good it is this game (0144): cpu_form() (sk, -2 to 2) makes each step about 1/8 fewer (or more) moments of not looking
// and aim about 1/8 closer (or farther off) as a snowman, and it misses about 1/16 fewer (or more) balls, on top of its form (luck 99)
static int cpu(const void *state, const Match *m, int p) {
    const Dodge *g = state;
    const Guy *u = &g->guy[p];
    int sk = cpu_form(m, p);
    int k = (m->tick + p * 5) % 14, x = u->x / ONE, y = u->y / ONE, best = 9999, near = -1;
    if (g->ending) return 0;
    if (k) return k < 6 ? m->held[p] : m->held[p] & 15;
    if (!u->snowman && (int)luck(m, p, 40, m->tick / 14) < 12 - sk * 12 / 8) return m->held[p] & 15; // a moment of not looking
    if (u->snowman) { // in front of somebody (in teams of the other team), and throw
        int flat = abs(y) > g->hh;
        for (int q = 0; q < MAXP; q++) if (in(g, m, q) && !friends(m, p, q)) {
            int d = abs(g->guy[q].x / ONE - x) + abs(g->guy[q].y / ONE - y) + luck(m, p, q, m->tick / 200) / 2;
            if (d < best) { best = d; near = q; }
        }
        if (near < 0) return 0;
        if (m->endless) { int dx = g->guy[near].x / ONE - x, dy = g->guy[near].y / ONE - y; return flat ? go(dx, 0) : go(0, dy); } // to a friend
        int miss = ((int)luck(m, p, 20, m->tick / 100) / 3 - 16) * (8 - sk) / 8, off = (flat ? g->guy[near].x / ONE - x : g->guy[near].y / ONE - y) + miss;
        int stuck = m->held[p] & 15 && !u->moving; // another snowman or a corner is in the way
        if (abs(off) < 9 || stuck) return !u->wait && luck(m, p, 21, m->tick) < 22 ? BTN_A : stuck && luck(m, p, 22, m->tick) < 50 ? go(-off * flat * 9, -off * !flat * 9) : 0;
        return flat ? go(off, 0) : go(0, off);
    }
    int lead = 0; // ahead of the others: it gets careless
    for (int q = 0; q < MAXP; q++) if (m->here[q] && q != p) lead += (u->hearts - g->guy[q].hearts) + (g->wins[p] - g->wins[q]) * 2;
    lead = clampi(lead * 5 / clampi(count_here(m) - 1, 1, MAXP), -8, 18);
    // where to: a heart, or just some place
    unsigned form = luck(m, p, 99, 0), now = m->tick / 110;
    int tx = ((int)luck(m, p, 1, now) - 50) * g->hw / 75, ty = ((int)luck(m, p, 2, now) - 50) * g->hh / 75, hurry = 0;
    if (g->heart > 25 && u->hearts < MAX_HEARTS && luck(m, p, 3, g->heart_x) < 50) { tx = g->heart_x / ONE; ty = g->heart_y / ONE; hurry = 1; }
    if (m->endless && !hurry && luck(m, p, 4, m->tick / 300) < 75) // endless: gets the nearest snowman back, unless two others are nearer
        for (int q = 0; q < MAXP; q++) {
            int sx, sy;
            if (!m->here[q] || !g->guy[q].snowman) continue;
            spot(g, &g->guy[q], &sx, &sy);
            int d = abs(sx - u->x) / ONE + abs(sy - u->y) / ONE, nearer = 0;
            for (int o = 0; o < MAXP; o++) nearer += o != p && in(g, m, o) && abs(sx - g->guy[o].x) / ONE + abs(sy - g->guy[o].y) / ONE < d;
            if (nearer < 2 && d < best) { best = d; tx = sx / ONE; ty = sy / ONE; hurry = 1; }
        }
    // the balls it sees: marks at the edge only late, many balls much too late, and it's never sure how wide they are
    struct { int x, y, vx, vy, warn, r; } see[BALLS];
    int n = 0;
    for (int i = 0; i < BALLS; i++) {
        const Ball *b = &g->ball[i];
        if (!b->kind || b->owner == p + 1 || (b->owner && friends(m, p, b->owner - 1))) continue; // in teams a friend's ball flies through
        int dx = b->x - u->x, dy = b->y - u->y, key = i * 8 + g->round + (m->endless ? g->t / 300 * 512 : 0);
        unsigned eye = luck(m, p, key, abs(b->vx) + (b->warn ? 0 : 1));
        if (b->warn > 8 + (int)eye / 6) continue;
        int blind = 52 + (int)form / 5;
        if (eye < (unsigned)(blind - sk * blind / 16 + lead) && (b->warn || abs(dx) + abs(dy) > 20 * ONE)) continue;
        int r = (b->kind == BIG ? 11 : 6) * ONE + (int)luck(m, p, key, 7) * 14;
        int reach = r + 45 * WALK;
        if (abs(dx + b->vx * 20) > reach + abs(b->vx) * 25 || abs(dy + b->vy * 20) > reach + abs(b->vy) * 25) continue;
        see[n].x = b->x; see[n].y = b->y; see[n].vx = b->vx; see[n].vy = b->vy; see[n].warn = b->warn; see[n++].r = r;
    }
    int way = 0, good = -99999, soon = 99, on = 99, far = abs(tx - x) > 9 || abs(ty - y) > 9;
    for (int d = 0; d < 9; d++) {
        int dx = (d + 1) % 3 - 1, dy = (d / 3 + 1) % 3 - 1, v = dx && dy ? WALK_DIAG : WALK, first = 45;
        int wx = (g->hw - 8) * ONE, top = (9 - g->hh) * ONE, low = (g->hh - 11) * ONE;
        for (int i = 0; i < n; i++)
            for (int t = see[i].warn > u->safe ? see[i].warn : u->safe; t < first; t += 4) {
                int px = clampi(u->x + dx * v * t, -wx, wx), py = clampi(u->y + dy * v * t, top, low);
                if (abs(see[i].x + see[i].vx * (t - see[i].warn) - px) < see[i].r && abs(see[i].y + see[i].vy * (t - see[i].warn) - py) < see[i].r) first = t;
            }
        int b = (dx > 0 ? BTN_RIGHT : dx < 0 ? BTN_LEFT : 0) | (dy > 0 ? BTN_DOWN : dy < 0 ? BTN_UP : 0);
        int to = abs(x + dx * 10 - tx) + abs(y + dy * 10 - ty), s = first * 10 - (far ? to * (hurry ? 3 : 1) : !!b * 12) + (b == (m->held[p] & 15)) * 14;
        if (b == (m->held[p] & 15)) on = first;
        if (s > good) { good = s; way = b; soon = first; }
    }
    // a roll when it gets close, also when walking away would do
    return way | (way && !u->wait && !u->safe && luck(m, p, 30, m->tick) < (soon < 20 ? 36 - form / 5 : on < 16 ? 22u : 0) ? BTN_A : 0);
}

// The results page: wins with short rounds; in one long round the hearts left, or how long they lasted
static int result(const void *state, const Match *m, int p, char *t, int size) {
    const Dodge *g = state;
    int n = rounds(m) ? g->wins[p] : g->guy[p].hearts;
    if (rounds(m) || n) return snprintf(t, size, "%d %s%s", n, rounds(m) ? "win" : "heart", n == 1 ? "" : "s");
    return snprintf(t, size, "%d s", (int)(m->score[p] % WIN) / 60);
}

// The results page (0140): the longest anyone stayed on the ice without a hit, if it was long
static int fun(const void *state, const Match *m, char *t, int size) {
    const Dodge *g = state;
    if (!g->clean_p || g->clean_t < 15 * 60) return 0;
    snprintf(t, size, "%s: %d s without a hit", names[m->who[g->clean_p - 1]], (int)g->clean_t / 60);
    return 1;
}

static const Endless together = { "Dodge every wave together!", { "+: Move. Hearts give +1 life", "A: Roll through snowballs", "Out? Go to a friend: back in!" }, "waves", 1, 0 };
const GameDef game_dodge = { "Snowball Dodge", "Dodge! Last one in wins!", { "+: Move. Hearts give +1 life", "A: Roll through snowballs", "Out? A: Throw. Hit = back in!" },
                             10, 0, SONG_AVALANCHE, GAME(Dodge), start, step, draw, TEAMS_CAN, icon, demo, cpu, &together, .result = result, .fun = fun,
                             .add_up = 1, .own = "stars", // in teams (0142): a star for every round won still on the ice, the team's added up
                             .team_goal = "Dodge! Last team in wins!", .team_how = { "+: Move. Hearts give +1 life", "A: Roll through snowballs", "Out? Hit the other team: back in!" } };
