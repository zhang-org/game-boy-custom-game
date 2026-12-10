// Stop the Clock: one big clock on the wall counts down from 10 and hides after a few seconds. Seen from the side, like a
// room in Pico Park: everyone has their own button on the floor, in their color. Walking onto a button presses it and
// stops the clock of that button's OWNER: step onto yours just before 0, or step onto someone else's and stop
// theirs early. A jumps (also while getting ready). People are solid: they block each other, and you can stand on heads (stacks), so you can stand
// in someone's way. You only press a button with your feet on the floor, not from someone's head.
// The round ends the moment the clock reaches 0: a clock still running then went over and gets nothing (decision 0132).
// After the round everyone's stopped time is shown, the closest last. Of the clocks stopped by 0 (by yourself or someone
// else), the closest gets 3 points, the next 2, the next 1.
// Three rounds; the clock hides a little sooner each round (4, 3.5, then 3 s). Equal points: less time off in total is better.
// This is the example game: a state struct, start, step, draw, and the GameDef at the bottom.
#include "../park.h"

enum { ROUNDS = 3, START = 600, MISSED = 300 }; // frames: the clock starts at 10.00 and the round ends at 0.00. Over (never stopped) counts as 5 s off
enum { READY_T = 100, REVEAL = 280, TOTALS = 200 };          // frames: before the clock starts, the answers, when they turn into the scores
enum { READY, RUN, ANSWER };
enum { FLOOR = 140, LEFT = 8, RIGHT = 232 };                 // where feet can be, in pixels
enum { HALF = 5, TALL = 14, REACH = 4 };                     // a body is 10 wide and 14 tall. Your middle within 4 of a button's middle presses it
enum { SPEED = 320, GRAVITY = 64, JUMP = 880, FALL = 1100 }; // in ONEs a frame: a jump is about 23 pixels high, over one person but not a stack of two
enum { AIR, FLOORED, ON_HEAD };
typedef struct {
    int32_t round, phase, t;
    int32_t bx[MAXP];                   // everyone's button, its middle in pixels (on the floor)
    int32_t x[MAXP], y[MAXP], vy[MAXP]; // everyone's feet, in ONEs
    int16_t flip[MAXP], moving[MAXP], stand[MAXP]; // stand: AIR, FLOORED, ON_HEAD
    int32_t stopped[MAXP];              // the frame of the round their clock was stopped, 0: not yet
    int32_t by_whom[MAXP];              // who pressed their button
    int32_t place[MAXP], points[MAXP];  // this round: how many people were closer, and what they got
    int32_t total[MAXP], won[MAXP];     // all rounds: frames off, and points
} Clock;

static int visible(const Clock *g) { return 240 - 30 * g->round; } // how long the numbers show: 4 s, 3.5 s, then 3 s
// time off, for the totals: stopped early by someone else counts no worse than going over
static int off(const Clock *g, int p) { return g->stopped[p] && START - g->stopped[p] < MISSED ? START - g->stopped[p] : MISSED; }
// the answers appear one by one, the closest person last
static int shown_at(const Clock *g, const Match *m, int p) { return 30 + 100 * (m->players - 1 - g->place[p]) / m->players; }

// The floor has 2 spots per person, start spots and buttons taking turns, spread evenly (at most 40 apart, so 2 people
// aren't lost in the room). Who starts where and whose button is where is new every round
static void next_round(Clock *g, Match *m) {
    int seat[MAXP], button[MAXP], n = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) seat[n] = button[n] = p, n++;
    for (int i = n - 1; i > 0; i--) { int j = rnd(m, i + 1), k = seat[i]; seat[i] = seat[j]; seat[j] = k; }
    for (int i = n - 1; i > 0; i--) { int j = rnd(m, i + 1), k = button[i]; button[i] = button[j]; button[j] = k; }
    int spots = 2 * n, wide = 40 * (spots - 1) < RIGHT - LEFT - 8 ? 40 * (spots - 1) : RIGHT - LEFT - 8, first = rnd(m, 2);
    for (int i = 0; i < n; i++) {
        int start = 2 * i + first, pad = 1 - first + 2 * i; // start spots and buttons take turns
        int p = seat[i], q = button[i];
        g->x[p] = (120 - wide / 2 + start * wide / (spots - 1)) * ONE;
        g->bx[q] = 120 - wide / 2 + pad * wide / (spots - 1);
    }
    for (int p = 0; p < MAXP; p++) {
        g->y[p] = FLOOR * ONE;
        g->vy[p] = g->flip[p] = g->moving[p] = 0;
        g->stand[p] = FLOORED;
        g->stopped[p] = g->by_whom[p] = g->place[p] = g->points[p] = 0;
    }
    g->phase = READY;
    g->t = 0;
}
static void start(void *state, Match *m) { next_round((Clock *)state, m); }

// The button under someone standing at x on the floor, -1: none
static int button_at(const Clock *g, const Match *m, int x) {
    for (int q = 0; q < MAXP; q++) if (m->here[q] && abs(x - g->bx[q] * ONE) <= REACH * ONE) return q;
    return -1;
}

static void score(Clock *g, Match *m) { // points first; equal points: less time off is better
    for (int p = 0; p < MAXP; p++) {
        m->score[p] = g->won[p] * 4096 - clampi(g->total[p], 0, 4095);
        m->shown[p] = g->total[p];
    }
}
static void give_points(Clock *g, Match *m) {
    int n = count_here(m);
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        for (int q = 0; q < MAXP; q++) g->place[p] += m->here[q] && g->stopped[q] && g->stopped[q] > g->stopped[p]; // only stopped clocks are ranked
        g->points[p] = !g->stopped[p] ? 0 : g->place[p] == 0 ? 3 : g->place[p] == 1 && n >= 3 ? 2 : g->place[p] == 2 && n >= 4 ? 1 : 0;
        g->won[p] += g->points[p];
        g->total[p] += off(g, p);
    }
    score(g, m);
}

// One person moves: walk (bodies block; only while the clock runs), jump, fall onto the floor or a head. Everyone moves one after the other,
// so two people never end up inside each other
static void move(Clock *g, Match *m, int p, int walk) {
    int b = m->held[p], dir = walk ? !!(b & BTN_RIGHT) - !!(b & BTN_LEFT) : 0;
    g->moving[p] = dir != 0;
    if (dir) {
        g->flip[p] = dir < 0;
        int x = g->x[p], to = clampi(x + dir * SPEED, LEFT * ONE, RIGHT * ONE);
        for (int q = 0; q < MAXP; q++) {
            if (q == p || !m->here[q] || abs(g->y[q] - g->y[p]) >= TALL * ONE) continue; // over or under them: no bump
            int wall = g->x[q] - dir * 2 * HALF * ONE;
            if ((g->x[q] - x) * dir >= 0 && (to - wall) * dir > 0) to = wall;
        }
        g->x[p] = (to - x) * dir > 0 ? to : x; // never pushed back
    }
    if (m->pressed[p] & BTN_A && g->stand[p] != AIR) { g->vy[p] = -JUMP; sfx(m, SFX_HOP, p); }
    g->vy[p] = g->vy[p] + GRAVITY > FALL ? FALL : g->vy[p] + GRAVITY;
    int y = g->y[p], to = y + g->vy[p];
    if (g->vy[p] >= 0) { // falling: the floor, or the highest head under you
        int land = FLOOR * ONE, head = 0;
        for (int q = 0; q < MAXP; q++) {
            if (q == p || !m->here[q] || abs(g->x[q] - g->x[p]) >= 2 * HALF * ONE) continue;
            int top = g->y[q] - TALL * ONE;
            if (y <= top && top < land) land = top, head = 1;
        }
        if (to >= land) {
            if (g->stand[p] == AIR && g->vy[p] > 400) sfx(m, head ? SFX_BUMP : SFX_LAND, p);
            to = land; g->vy[p] = 0;
        }
        g->stand[p] = to < land ? AIR : head ? ON_HEAD : FLOORED;
    } else { // rising: bump into the feet of someone over you
        for (int q = 0; q < MAXP; q++) {
            if (q == p || !m->here[q] || abs(g->x[q] - g->x[p]) >= 2 * HALF * ONE) continue;
            int bottom = g->y[q] + TALL * ONE;
            if (y >= bottom && to < bottom) to = bottom, g->vy[p] = 0;
        }
        g->stand[p] = AIR;
    }
    g->y[p] = to;
}

static void step(void *state, Match *m) {
    Clock *g = state;
    g->t++;
    if (g->phase == READY) {
        if (g->t == 1) sfx(m, g->round == ROUNDS - 1 ? SFX_WHISTLE : SFX_SELECT, EVERYONE); // look up, a new round
        for (int p = 0; p < MAXP; p++) if (m->here[p]) move(g, m, p, 0); // look for your button: no walking yet, but you can hop
        if (g->t < READY_T) return;
        g->phase = RUN;
        g->t = 0;
        sfx(m, SFX_GO, EVERYONE);
    } else if (g->phase == RUN) {
        if (g->t < visible(g) && g->t % 60 == 0) sfx(m, SFX_TICK, EVERYONE);
        if (g->t == visible(g)) sfx(m, SFX_WHOOSH, EVERYONE); // it hides: count on in your head
        for (int p = 0; p < MAXP; p++) if (m->here[p]) move(g, m, p, 1);
        for (int p = 0; p < MAXP; p++) {
            if (!m->here[p] || g->stand[p] != FLOORED) continue;
            int q = button_at(g, m, g->x[p]);
            if (q < 0 || g->stopped[q]) continue;
            g->stopped[q] = g->t;
            g->by_whom[q] = p;
            sfx(m, SFX_BUTTON, EVERYONE);
            if (q != p) sfx(m, SFX_BUMP, q); // someone else stopped yours
        }
        int waiting = 0;
        for (int p = 0; p < MAXP; p++) waiting += m->here[p] && !g->stopped[p];
        if (waiting && g->t < START) return; // the round ends at 0: a clock still running went over
        give_points(g, m);
        g->phase = ANSWER;
        g->t = 0;
    } else {
        for (int p = 0; p < MAXP; p++) if (m->here[p]) move(g, m, p, 0);
        for (int p = 0; p < MAXP; p++)
            if (m->here[p] && g->t == shown_at(g, m, p)) sfx(m, !g->stopped[p] ? SFX_AWW : off(g, p) <= 3 ? SFX_PERFECT : !g->place[p] ? SFX_CHEER : g->points[p] ? SFX_POINT : SFX_MISS, p);
        if (g->t < REVEAL) return;
        if (g->round == ROUNDS - 1) m->over = 1;
        else { g->round++; next_round(g, m); }
    }
}

// a clock's time as "3.50" or "-0.40"
static void seconds(char t[20], int frames) { snprintf(t, 20, "%s%d.%02d", frames < 0 ? "-" : "", abs(frames) / 60, abs(frames) % 60 * 100 / 60); }

static void draw_room(void) {
    rect(0, 0, GW, FLOOR, RGB(72, 40, 40));                        // the wall
    for (int x = 0; x < GW; x += 30) rect(x, 0, 14, FLOOR, RGB(84, 48, 46));
    rect(0, 56, GW, 3, RGB(48, 24, 24));                           // a shelf line under the clock
    for (int i = 0; i < 2; i++) {                                  // two windows with snow outside
        int x = i ? 188 : 16;
        rect(x, 72, 36, 30, RGB(48, 24, 24)); rect(x + 2, 74, 32, 26, RGB(40, 56, 120));
        rect(x + 2, 94, 32, 6, RGB(232, 240, 248)); rect(x + 17, 74, 2, 26, RGB(48, 24, 24));
    }
    rect(0, FLOOR, GW, 26, RGB(176, 120, 72));                      // the wooden floor, seen from the side
    rect(0, FLOOR, GW, 2, RGB(208, 152, 96));
    for (int x = 0; x < GW; x += 40) rect(x, FLOOR + 2, 1, 24, RGB(140, 88, 52));
    rect(0, FLOOR + 13, GW, 1, RGB(140, 88, 52));
    rect(0, 166, GW, 14, RGB(32, 24, 40));                         // your line
}

static void draw_clock(const Clock *g, const Match *m) {
    char t[20];
    rect(63, 15, 114, 40, RGB(40, 24, 24)); rect(64, 16, 112, 38, RGB(168, 104, 48)); rect(68, 20, 104, 30, RGB(24, 24, 40));
    for (int i = 0; i < 8; i++) disc(70 + i * 14, 16, 8, 2 + i * 7 % 3, RGB(232, 240, 248)); // snow on top
    if (g->phase == ANSWER) {
        int winners = 0, who = 0, at = 0;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && g->stopped[p] && !g->place[p]) { winners++; who = m->who[p]; at = shown_at(g, m, p); }
        text(120, 27, winners ? "Closest:" : "All went over!", WHITE);
        if (winners) text(120, 42, g->t < at ? "?" : winners > 1 ? "A tie!" : names[who], YELLOW);
        return;
    }
    int now = g->phase == RUN ? START - g->t : START, hidden = g->phase == RUN && g->t >= visible(g);
    seconds(t, now / 6 * 6); // the last number only moves 10 times a second, easier to read
    text_big(120, 35, hidden ? "?.??" : t, hidden ? RED : g->phase == READY ? YELLOW : GREEN, 2);
}

// Buttons are drawn in front of the people, so with 10 in the room you still see every button and its color.
// Yours has a yellow rim until it's pressed
static void draw_button(const Clock *g, const Match *m, int p, int me) {
    int x = g->bx[p], down = g->stopped[p] || g->phase == ANSWER;
    if (p == me && !down) rect(x - 10, FLOOR - 11, 20, 15, RGB(248, 216, 64));
    rect(x - 9, FLOOR - 3, 18, 4, RGB(64, 40, 24));                // its base
    if (down) { rect(x - 7, FLOOR - 5, 14, 2, shade_of(m, p)); return; }
    rect(x - 7, FLOOR - 9, 14, 6, shade_of(m, p));
    rect(x - 7, FLOOR - 9, 14, 4, color_of(m, p));
    rect(x - 5, FLOOR - 8, 4, 1, RGB(255, 255, 255));
}

// the numbers under the buttons, every other one a line lower so 10 of them fit
static int lower(const Clock *g, const Match *m, int p) {
    int left = 0;
    for (int q = 0; q < MAXP; q++) left += m->here[q] && g->bx[q] < g->bx[p];
    return left & 1;
}
static void draw_numbers(const Clock *g, const Match *m, int p) {
    char t[24];
    int x = g->bx[p], y = FLOOR + 8 + lower(g, m, p) * 12;
    if (g->phase == ANSWER && g->t >= shown_at(g, m, p) && g->t < TOTALS) { // their clock when it stopped
        if (!g->stopped[p]) { text(x, y, "over", RED); return; }
        seconds(t, START - g->stopped[p]);
        int w = text_width(t) + 4;
        rect(x - w / 2, y - 6, w, 12, RGB(24, 24, 40));
        text(x, y, t, g->place[p] ? WHITE : YELLOW);
        if (g->points[p]) { snprintf(t, sizeof t, "+%d", (int)g->points[p]); text(x, FLOOR - 26 - lower(g, m, p) * 12, t, GREEN); }
    } else if (g->phase == ANSWER && g->t >= TOTALS) {
        snprintf(t, sizeof t, "%d", (int)g->won[p]);
        text(x, y, t, YELLOW);
    }
}

static void draw(const void *state, const Match *m, int me) {
    const Clock *g = state;
    char t[48], s[20];
    draw_room();
    snprintf(t, sizeof t, "Round %d of %d", (int)g->round + 1, ROUNDS);
    text_at(4, 7, t, WHITE);
    draw_clock(g, m);
    // everyone, the lowest first so people on heads are in front
    for (int row = FLOOR; row >= 0; row--)
        for (int p = 0; p < MAXP; p++) {
            if (!m->here[p] || g->y[p] / ONE != row) continue;
            int won = g->phase == ANSWER && g->t >= shown_at(g, m, p) && g->stopped[p] && !g->place[p];
            int frame = won ? MINI_CHEER : g->stand[p] == AIR ? MINI_SIDE + 1 : g->moving[p] ? MINI_SIDE + walk_frame(m->tick) : MINI_DOWN;
            mini(m, p, frame, g->x[p] / ONE, row - 7 - (won ? g->t / 8 % 2 * 2 : 0), g->flip[p], me);
        }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) draw_button(g, m, p, me);
    for (int p = 0; p < MAXP; p++) if (m->here[p]) draw_numbers(g, m, p);
    if (g->phase != ANSWER && me >= 0 && m->here[me]) text(g->bx[me], FLOOR + 8, "you", YELLOW);
    // your own line at the bottom
    if (me < 0 || !m->here[me]) return;
    const char *say = t;
    if (g->phase == READY) say = g->round == 0 ? "Step on your button just before 0!" : g->round == ROUNDS - 1 ? "Last round!" : "Get ready to count!";
    else if (g->phase == RUN && g->stopped[me] && g->by_whom[me] != me) snprintf(t, sizeof t, "%s stopped your clock!", names[m->who[g->by_whom[me]]]);
    else if (g->phase == RUN && g->stopped[me]) say = "You stopped. Shh!";
    else if (g->phase == RUN) say = g->t < visible(g) ? "Count along with the clock!" : "Keep counting... step on before 0!";
    else if (g->t >= shown_at(g, m, me) && g->t < TOTALS) {
        seconds(s, START - g->stopped[me]); // the real time off, even when someone stopped it early
        snprintf(t, sizeof t, "You were %s seconds off", s);
        say = !g->stopped[me] ? "Too late: you went over 0!" : off(g, me) <= 3 ? "Perfect!" : t;
    } else say = "";
    text(120, 173, say, g->phase == RUN && g->stopped[me] && g->by_whom[me] != me ? RED : WHITE);
}

static void icon(int x, int y, int tick) { // the clock hides, then someone hops over a button and walks onto theirs
    int t = tick % 200, hidden = t >= 60, cx = x + 24, floor = y + 27;
    rect(x, y, 48, 32, RGB(72, 40, 40));
    rect(x, floor, 48, 5, RGB(176, 120, 72));
    rect(cx - 17, y + 1, 34, 11, RGB(24, 24, 40));
    char s[8];
    snprintf(s, sizeof s, "%d", 9 - t / 20);
    text(cx, y + 7, hidden ? "?" : s, hidden ? RED : GREEN);
    static const uint16_t c[2] = { RGB(48, 120, 232), RGB(232, 48, 64) };
    int walk = t < 70 ? 0 : t < 150 ? t - 70 : 80, px = x + 5 + walk * 34 / 80;       // walks from the left to the red button
    int hop = walk > 24 && walk < 59 ? (walk - 24) * (59 - walk) / 52 : 0, down = walk >= 80; // a hop over the blue one
    for (int i = 0; i < 2; i++) {
        int bx = x + 22 + i * 17;
        rect(bx - 6, floor - 1, 12, 2, RGB(64, 40, 24));
        rect(bx - 4, floor - (i && down ? 2 : 4), 8, i && down ? 1 : 3, c[i]);
    }
    rect(px - 3, floor - 11 - hop, 6, 5, RGB(248, 224, 176));                    // a little person
    rect(px - 3, floor - 6 - hop, 6, 5, RGB(232, 48, 64));
}

// A CPU (and the how-to's people) counts like a person: a bit off every round, now and then a lot. It aims at 0 itself,
// not a bit before, so about half its rounds go over and get nothing: that keeps it weak. It waits next to its
// button and steps on when it thinks the clock is at 0. On the way it hops over other buttons and people, but not always well.
// Some rounds one walks over to stop someone else's clock early, then goes back to its own button.
static int luck(uint32_t seed, int a, int b, int n) { uint32_t h = (seed ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
static int below(const Clock *g, const Match *m, int p) { // whose head p stands on, -1: nobody's
    for (int q = 0; q < MAXP; q++)
        if (g->stand[p] == ON_HEAD && q != p && m->here[q] && g->y[q] - TALL * ONE == g->y[p] && abs(g->x[q] - g->x[p]) < 2 * HALF * ONE) return q;
    return -1;
}
// the buttons to walk to x, hopping over every button that isn't "mine" (still up) and over people in the way
static int go_to(const Clock *g, const Match *m, int p, int to, int mine) {
    int x = g->x[p] / ONE, dx = to - x, dir = dx > 0 ? 1 : -1, walk = dir > 0 ? BTN_RIGHT : BTN_LEFT;
    int u = below(g, m, p);
    if (mine >= 0 && u >= 0 && abs(dx) < 2 * HALF + REACH) // on a head over the button: step off on the side nearest to it
        return abs(g->x[u] / ONE + 2 * HALF - to) < abs(g->x[u] / ONE - 2 * HALF - to) ? BTN_RIGHT : BTN_LEFT;
    if (abs(dx) <= 1) return 0;
    int danger_here = 0, danger_ahead = 0, body = 0;
    for (int q = 0; q < MAXP; q++) {
        if (!m->here[q]) continue;
        int ahead = (g->bx[q] - x) * dir;
        if (q != mine && !g->stopped[q]) {
            danger_here |= abs(g->bx[q] - x) <= REACH + 2;
            danger_ahead |= ahead > 0 && ahead <= 16 && (to - g->bx[q]) * dir > 0;
        }
        int gap = (g->x[q] - g->x[p]) / ONE * dir;
        if (q != p && abs(g->y[q] - g->y[p]) < TALL * ONE && gap > 0 && gap <= 2 * HALF + 2 && abs(dx) > 2 * HALF) body = 1;
    }
    int next = 0; // a step on: would it come down on a button?
    for (int q = 0; q < MAXP; q++) next |= m->here[q] && q != mine && !g->stopped[q] && abs(g->bx[q] - (x + dir * 3)) <= REACH + 2;
    // a jump over someone in the way comes at a random moment, so two people pushing at each other don't jump together for ever
    int jump = danger_ahead || (body && !luck(m->seed, m->tick, p, 10));
    if (g->stand[p] != AIR) {
        if (jump) return m->held[p] & BTN_A ? 0 : walk | BTN_A; // let go of A first: only a new press jumps
        return g->stand[p] == FLOORED && next && !danger_here ? 0 : walk; // no room to hop: wait
    }
    if (g->vy[p] < 0) return walk;
    if (!danger_here) return next ? 0 : walk; // falling: don't come down on a button
    for (int q = 0; q < MAXP; q++) // over one: get off it, on the nearer side
        if (m->here[q] && q != mine && !g->stopped[q] && abs(g->bx[q] - x) <= REACH + 2) return x < g->bx[q] ? BTN_LEFT : BTN_RIGHT;
    return walk;
}
static int plan(const Clock *g, const Match *m, int p, int when, int victim, int leave) {
    if (g->phase != RUN || g->t < 10 + 3 * (p * 7 % MAXP)) return 0; // not everyone sets off at once
    if (victim >= 0 && m->here[victim] && !g->stopped[victim] && g->t >= leave && g->t < START - 30) return go_to(g, m, p, g->bx[victim], victim);
    if (g->stopped[p]) { // done: get off whoever's head you're on, so they can go on
        int q = below(g, m, p);
        return q < 0 ? 0 : g->x[p] >= g->x[q] ? BTN_RIGHT : BTN_LEFT;
    }
    int x = g->x[p] / ONE, side = x < g->bx[p] ? -1 : 1, wait = g->bx[p] + side * 12;
    if (wait < LEFT + HALF || wait > RIGHT - HALF) wait = g->bx[p] - side * 12;
    int far = abs(x - g->bx[p]) - REACH;
    if (g->t >= when - far * ONE / SPEED) return go_to(g, m, p, g->bx[p], p); // step on
    return go_to(g, m, p, wait, -1);
}
static int cpu(const void *state, const Match *m, int p) {
    const Clock *g = state;
    uint32_t s = m->seed + g->round * 977;
    int when = START + luck(s, p, 1, 91) + luck(s, p, 2, 91) - 90; // up to 1.5 s off, mostly less: about half the time over 0
    if (!luck(s, p, 3, 6)) when += luck(s, p, 4, 2) ? 70 : -70;     // lost count
    int victim = -1, others = 0;
    for (int q = 0; q < MAXP; q++) others += q != p && m->here[q];
    if (g->round && others >= 2 && !luck(s, p, 5, 6)) {             // a bit of mischief
        int k = luck(s, p, 6, others);
        for (int q = 0; q < MAXP; q++) if (q != p && m->here[q] && !k--) { victim = q; break; }
    }
    return plan(g, m, p, when, victim, START - 400 + luck(s, p, 7, 120));
}
// Everyone walks to their button (hopping over the others) and steps on near 0, and seat 1 runs over to stop seat 3's clock first
static int demo(const void *state, const Match *m, int p, int line) {
    static const int16_t error[4] = { -5, -25, 20, -40 }; // seat 2 goes over
    (void)line; // the round has its own order, and the how-to lines follow it
    return plan(state, m, p, START + error[p & 3], p == 1 ? 3 : -1, 260);
}

const GameDef game_clock = { "Stop the Clock", "Stop it just before 0!",
                             { "+: Step on your button before 0", "A: Jump over buttons and heads", "+: Walk onto theirs to stop them" },
                             10, 0, SONG_NONE, GAME(Clock), start, step, draw, TEAMS_NO, icon, demo, cpu, // no music: it would help or spoil the counting
                             .shows = SHOWS_SECONDS, .unit = "off", .unused = BTN_B };
