// Stop the Clock: one big clock on the wall counts down from 10 and hides after a few seconds. Seen from the side, like a
// room in Pico Park: everyone has their own small button, in their color, and starts the round right next to it. Walking
// onto a button presses it (it goes flat) and stops the clock of that button's OWNER: step onto yours just before 0, or
// step onto someone else's and stop theirs early. A jumps (also while getting ready). People are solid: they block each
// other, and you can stand on heads (stacks), so you can stand in someone's way. You only press a button with your feet
// on its floor, not from someone's head.
// With more than 5 people (decision 0134) a shelf runs across the middle of the room, a second level with some of the
// buttons on it. A launch pad at each side of the room throws whoever steps on it up onto the shelf (a pad isn't a clock
// button); you come down by walking off the shelf's edge. You can jump up through the shelf from below, so a stack of two
// can climb it too.
// Sounds (0137): a button's click and a launch pad's throw are heard only by whoever made them (CPUs too, so nobody hears a CPU's);
// the owner of a clock someone else stopped hears the hurt sound; landing on a head is a bump.
// The round ends the moment the clock reaches 0: a clock still running then went over and gets nothing (decision 0132).
// With a button delay (0134) a press counts from when it was made (m->lag), and the round waits those few frames past 0 for it.
// After the round everyone's stopped time is shown, the closest last. Of the clocks stopped by 0 (by yourself or someone
// else), the closest gets 3 points, the next 2, the next 1.
// Three rounds; the clock hides a little sooner each round (4, 3.5, then 3 s). Equal points: less time off in total is better.
// Teams (0142, .add_up): the same rounds and points, and every button still stops its owner's clock, a friend's too. Your points
// go in m->own and your team's score is its people's points added up (the room evens the teams with CPUs); equal totals are a tie.
// Buttons are in their team's color, the teams' totals show at the top right, and CPUs only stop the other team's clocks.
// This is the example game: a state struct, start, step, draw, and the GameDef at the bottom.
#include "../park.h"

enum { ROUNDS = 3, START = 600, MISSED = 300 }; // frames: the clock starts at 10.00 and the round ends at 0.00. Over (never stopped) counts as 5 s off
enum { READY_T = 100, REVEAL = 280, TOTALS = 200 };          // frames: before the clock starts, the answers, when they turn into the scores
enum { READY, RUN, ANSWER };
enum { FLOOR = 140, LEFT = 8, RIGHT = 232 };                 // where feet can be, in pixels
enum { SHELF = 100, SHELF_L = 56, SHELF_R = 184 };           // the shelf (6+ people): its top, and where your middle can be to stand on it
enum { PAD_L = 16, PAD_R = 224, PAD_REACH = 6 };             // the launch pads on the floor, at the room's sides
enum { HALF = 5, TALL = 14, REACH = 4, NEXT_TO = 11 };       // a body is 10 wide and 14 tall. Your middle within 4 of a button's middle presses it.
                                                             // You start 11 from your button's middle
enum { SPEED = 320, GRAVITY = 64, JUMP = 880, FALL = 1100 }; // in ONEs a frame: a jump is about 23 pixels high, over one person but not a stack of two
enum { LAUNCH = 1400, LAUNCH_X = 356 };                      // a pad's throw: about 57 pixels up, landing a little way onto the shelf
enum { AIR, FLOORED, ON_HEAD, ON_SHELF };
typedef struct {
    int32_t round, phase, t, shelf;     // shelf: 1 with more than 5 people
    int32_t bx[MAXP];                   // everyone's button, its middle in pixels
    int16_t up[MAXP];                   // 1: their button is on the shelf
    int32_t x[MAXP], y[MAXP], vy[MAXP], vx[MAXP]; // everyone's feet, in ONEs. vx: thrown by a pad (walking doesn't steer then)
    int16_t flip[MAXP], moving[MAXP], stand[MAXP]; // stand: AIR, FLOORED, ON_HEAD, ON_SHELF
    int32_t stopped[MAXP];              // the frame of the round their clock was stopped, 0: not yet
    int32_t by_whom[MAXP];              // who pressed their button
    int32_t place[MAXP], points[MAXP];  // this round: how many people were closer, and what they got
    int32_t total[MAXP], won[MAXP];     // all rounds: frames off, and points
    int32_t close_off, close_p;         // the closest anyone stopped their own clock (frames before 0) and who (seat + 1, 0: nobody yet), for the results page (0140)
} Clock;

static int visible(const Clock *g) { return 240 - 30 * g->round; } // how long the numbers show: 4 s, 3.5 s, then 3 s
// time off, for the totals: stopped early by someone else counts no worse than going over
static int off(const Clock *g, int p) { return g->stopped[p] && START - g->stopped[p] < MISSED ? START - g->stopped[p] : MISSED; }
// the answers appear one by one, the closest person last
static int shown_at(const Clock *g, const Match *m, int p) { return 30 + 100 * (m->players - 1 - g->place[p]) / m->players; }
static int level_y(int up) { return up ? SHELF : FLOOR; }

// count people in a row between a and b (pixels), each with a slot: their button and, right next to it, where they start.
// side: which side of the button they start on, 0: each their own (only when the slots are wide enough)
static void lay_out(Clock *g, Match *m, const int *who, int count, int a, int b, int up) {
    if (!count) return;
    int w = (b - a) / count < 44 ? (b - a) / count : 44, left = (a + b) / 2 - w * count / 2;
    int all = w < 2 * NEXT_TO ? (rnd(m, 2) ? 1 : -1) : 0;
    for (int i = 0; i < count; i++) {
        int p = who[i], c = left + w * i + w / 2, side = all ? all : rnd(m, 2) ? 1 : -1;
        g->bx[p] = c + side * (NEXT_TO / 2);
        g->x[p] = (g->bx[p] - side * NEXT_TO) * ONE;
        g->y[p] = level_y(up) * ONE;
        g->stand[p] = up ? ON_SHELF : FLOORED;
        g->up[p] = up;
    }
}
// Who stands where is new every round. With the shelf, half of the people (rounded down) are up there
static void next_round(Clock *g, Match *m) {
    int seat[MAXP], n = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) seat[n++] = p;
    for (int i = n - 1; i > 0; i--) { int j = rnd(m, i + 1), k = seat[i]; seat[i] = seat[j]; seat[j] = k; }
    int top = g->shelf ? n / 2 : 0;
    for (int p = 0; p < MAXP; p++) {
        g->vy[p] = g->vx[p] = g->flip[p] = g->moving[p] = 0;
        g->stopped[p] = g->by_whom[p] = g->place[p] = g->points[p] = 0;
    }
    lay_out(g, m, seat, top, SHELF_L + 12, SHELF_R - 12, 1);
    lay_out(g, m, seat + top, n - top, g->shelf ? PAD_L + 14 : LEFT, g->shelf ? PAD_R - 14 : RIGHT, 0);
    g->phase = READY;
    g->t = 0;
}
static void start(void *state, Match *m) {
    Clock *g = state;
    g->shelf = m->players > 5;
    next_round(g, m);
}

// The button under someone standing at x on a level, -1: none
static int button_at(const Clock *g, const Match *m, int x, int up) {
    for (int q = 0; q < MAXP; q++) if (m->here[q] && g->up[q] == up && abs(x - g->bx[q] * ONE) <= REACH * ONE) return q;
    return -1;
}
// the button p's feet are pressing (on the floor or on the shelf), -1: none
static int pressing(const Clock *g, const Match *m, int p) {
    return g->stand[p] == FLOORED ? button_at(g, m, g->x[p], 0) : g->stand[p] == ON_SHELF ? button_at(g, m, g->x[p], 1) : -1;
}
static int over_shelf(const Clock *g, int x) { return g->shelf && x >= SHELF_L * ONE && x <= SHELF_R * ONE; }

static void score(Clock *g, Match *m) { // points first; equal points: less time off is better. Teams: the team's points added up
    for (int p = 0; p < MAXP; p++) {
        if (m->teams) m->own[p] = g->won[p]; else m->score[p] = g->won[p] * 4096 - clampi(g->total[p], 0, 4095);
        m->shown[p] = g->total[p];
    }
    team_sum(m);
}
static void give_points(Clock *g, Match *m) {
    int n = count_here(m);
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        for (int q = 0; q < MAXP; q++) g->place[p] += m->here[q] && g->stopped[q] && g->stopped[q] > g->stopped[p]; // only stopped clocks are ranked
        g->points[p] = !g->stopped[p] ? 0 : g->place[p] == 0 ? 3 : g->place[p] == 1 && n >= 3 ? 2 : g->place[p] == 2 && n >= 4 ? 1 : 0;
        g->won[p] += g->points[p];
        g->total[p] += off(g, p);
        if (g->stopped[p] && g->by_whom[p] == p && (!g->close_p || START - g->stopped[p] < g->close_off)) { g->close_off = START - g->stopped[p]; g->close_p = p + 1; }
    }
    score(g, m);
}

// One person moves: walk (bodies block; only while the clock runs) or fly from a pad, jump, fall onto the floor, the shelf or a head.
// Everyone moves one after the other, so two people never end up inside each other
static void move(Clock *g, Match *m, int p, int walk) {
    int b = m->held[p], dir = walk ? !!(b & BTN_RIGHT) - !!(b & BTN_LEFT) : 0;
    if (g->shelf && g->stand[p] == FLOORED) // a launch pad: up and over onto the shelf
        for (int i = 0; i < 2; i++) {
            int pad = i ? PAD_R : PAD_L;
            if (abs(g->x[p] - pad * ONE) > PAD_REACH * ONE) continue;
            g->vy[p] = -LAUNCH; g->vx[p] = i ? -LAUNCH_X : LAUNCH_X; g->stand[p] = AIR;
            sfx(m, SFX_BOUNCE, p); // only the one thrown hears it
        }
    int dx = g->vx[p] ? g->vx[p] : dir * SPEED;
    g->moving[p] = dir != 0 && !g->vx[p];
    if (dx) {
        int d = dx > 0 ? 1 : -1;
        g->flip[p] = d < 0;
        int x = g->x[p], to = clampi(x + dx, LEFT * ONE, RIGHT * ONE);
        for (int q = 0; q < MAXP; q++) {
            if (q == p || !m->here[q] || abs(g->y[q] - g->y[p]) >= TALL * ONE) continue; // over or under them: no bump
            int wall = g->x[q] - d * 2 * HALF * ONE;
            if ((g->x[q] - x) * d >= 0 && (to - wall) * d > 0) to = wall;
        }
        g->x[p] = (to - x) * d > 0 ? to : x; // never pushed back
    }
    if (m->pressed[p] & BTN_A && g->stand[p] != AIR) { g->vy[p] = -JUMP; sfx(m, SFX_HOP, p); }
    g->vy[p] = g->vy[p] + GRAVITY > FALL ? FALL : g->vy[p] + GRAVITY;
    int y = g->y[p], to = y + g->vy[p];
    if (g->vy[p] >= 0) { // falling: the floor, the shelf (only from above), or the highest head under you
        int land = FLOOR * ONE, on = FLOORED;
        if (over_shelf(g, g->x[p]) && y <= SHELF * ONE) land = SHELF * ONE, on = ON_SHELF;
        for (int q = 0; q < MAXP; q++) {
            if (q == p || !m->here[q] || abs(g->x[q] - g->x[p]) >= 2 * HALF * ONE) continue;
            int top = g->y[q] - TALL * ONE;
            if (y <= top && top < land) land = top, on = ON_HEAD;
        }
        if (to >= land) {
            if (g->stand[p] == AIR && g->vy[p] > 400) sfx(m, on == ON_HEAD ? SFX_BUMP : SFX_LAND, p);
            to = land; g->vy[p] = 0;
        }
        g->stand[p] = to < land ? AIR : on;
        if (g->stand[p] != AIR) g->vx[p] = 0;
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
        for (int p = 0; p < MAXP; p++) if (m->here[p]) move(g, m, p, 0); // look at your button: no walking yet, but you can hop
        if (g->t < READY_T) return;
        g->phase = RUN;
        g->t = 0;
        sfx(m, SFX_GO, EVERYONE);
    } else if (g->phase == RUN) {
        if (g->t < visible(g) && g->t % 60 == 0) sfx(m, SFX_TICK, EVERYONE);
        if (g->t == visible(g)) sfx(m, SFX_WHOOSH, EVERYONE); // it hides: count on in your head
        for (int p = 0; p < MAXP; p++) if (m->here[p]) move(g, m, p, 1);
        for (int p = 0; p < MAXP; p++) {
            if (!m->here[p]) continue;
            int q = pressing(g, m, p), when = g->t - m->lag[p] > 1 ? g->t - m->lag[p] : 1; // button delay: when their feet really got there
            if (q < 0 || g->stopped[q] || when > START) continue;
            g->stopped[q] = when;
            g->by_whom[q] = p;
            sfx(m, SFX_BUTTON, p);              // the click: only for whoever pressed it (a CPU's goes to its own seat, so nobody hears it)
            if (q != p) sfx(m, SFX_HURT, q);    // someone else stopped yours
        }
        int waiting = 0, late = 0;
        for (int p = 0; p < MAXP; p++) {
            waiting += m->here[p] && !g->stopped[p];
            if (m->here[p] && m->lag[p] > late) late = m->lag[p];
        }
        // the round ends at 0: a clock still running went over. With a button delay it waits those few frames for steps made before 0
        if (waiting && g->t < START + late) return;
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

static void draw_room(const Clock *g) {
    rect(0, 0, GW, FLOOR, RGB(72, 40, 40));                        // the wall
    for (int x = 0; x < GW; x += 30) rect(x, 0, 14, FLOOR, RGB(84, 48, 46));
    rect(0, 56, GW, 3, RGB(48, 24, 24));                           // a shelf line under the clock
    for (int i = 0; i < 2; i++) {                                  // two windows with snow outside
        int x = i ? 188 : 16;
        rect(x, 64, 36, 30, RGB(48, 24, 24)); rect(x + 2, 66, 32, 26, RGB(40, 56, 120));
        rect(x + 2, 86, 32, 6, RGB(232, 240, 248)); rect(x + 17, 66, 2, 26, RGB(48, 24, 24));
    }
    rect(0, FLOOR, GW, 26, RGB(176, 120, 72));                      // the wooden floor, seen from the side
    rect(0, FLOOR, GW, 2, RGB(208, 152, 96));
    for (int x = 0; x < GW; x += 40) rect(x, FLOOR + 2, 1, 24, RGB(140, 88, 52));
    rect(0, FLOOR + 13, GW, 1, RGB(140, 88, 52));
    rect(0, 166, GW, 14, RGB(32, 24, 40));                         // your line
    if (!g->shelf) return;
    for (int i = 0; i < 2; i++) {                                  // the shelf's brackets on the wall (you walk under it)
        int x = i ? SHELF_R - 10 : SHELF_L;
        for (int k = 0; k < 8; k++) rect(i ? x + k : x, SHELF + 6 + k, 8 - k, 1, RGB(48, 24, 24));
    }
    rect(SHELF_L - 6, SHELF, SHELF_R - SHELF_L + 12, 6, RGB(176, 120, 72)); // the shelf: the floor's wood
    rect(SHELF_L - 6, SHELF, SHELF_R - SHELF_L + 12, 2, RGB(208, 152, 96));
    rect(SHELF_L - 6, SHELF + 5, SHELF_R - SHELF_L + 12, 1, RGB(140, 88, 52));
    for (int i = 0; i < 2; i++) {                                  // the launch pads: a green spring, and an arrow on the wall to the shelf
        int x = i ? PAD_R : PAD_L, s = i ? -1 : 1;
        rect(x - 7, FLOOR - 2, 14, 2, RGB(40, 40, 48));
        for (int k = 0; k < 3; k++) rect(x - 5 + (k & 1), FLOOR - 4 - k, 10, 1, RGB(200, 200, 208)); // the spring
        rect(x - 7, FLOOR - 7, 14, 2, RGB(64, 200, 96));
        rect(x - 5, FLOOR - 7, 4, 1, RGB(176, 248, 184));
        // the way a pad throws you, as dots on the wall (the same sums as move()), ending in an arrow down onto the shelf
        int ax = x * ONE, ay = (FLOOR - 10) * ONE, vy = -LAUNCH;
        for (int f = 1; vy < 0 || ay < (SHELF - 10) * ONE; f++) {
            ax += s * LAUNCH_X; vy += GRAVITY; ay += vy;
            if (f % 4 == 0 && f > 4) rect(ax / ONE - 1, ay / ONE - 1, 2, 2, RGB(64, 200, 96));
        }
        line(ax / ONE, ay / ONE - 2, ax / ONE, ay / ONE + 3, RGB(64, 200, 96));
        line(ax / ONE - 2, ay / ONE + 1, ax / ONE, ay / ONE + 3, RGB(64, 200, 96));
        line(ax / ONE + 2, ay / ONE + 1, ax / ONE, ay / ONE + 3, RGB(64, 200, 96));
    }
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

// Buttons are small (smaller than a person) and drawn in front of the people, so with 10 in the room you still see every
// button and its color. Yours has a yellow rim until it's pressed. Someone standing on one presses it flat, with a little
// click on each side; a stopped one stays flat
static void draw_button(const Clock *g, const Match *m, int p, int me) {
    int x = g->bx[p], y = level_y(g->up[p]), on = 0;
    for (int q = 0; q < MAXP; q++) on |= m->here[q] && pressing(g, m, q) == p;
    int down = on || g->stopped[p] || g->phase == ANSWER;
    if (p == me && !g->stopped[p] && g->phase != ANSWER) rect(x - 5, y - (down ? 4 : 7), 10, down ? 4 : 7, RGB(248, 216, 64));
    rect(x - 6, y - 2, 12, 2, RGB(64, 40, 24));                    // its base
    if (down) {
        rect(x - 4, y - 3, 8, 1, on ? color_of(m, p) : shade_of(m, p));
        if (on) for (int s = -1; s <= 1; s += 2) { // click!
            line(x + s * 8, y - 2, x + s * 10, y - 2, RGB(255, 255, 255));
            line(x + s * 7, y - 5, x + s * 9, y - 7, RGB(255, 255, 255));
        }
        return;
    }
    rect(x - 4, y - 5, 8, 3, shade_of(m, p));
    rect(x - 4, y - 5, 8, 2, color_of(m, p));
    rect(x - 3, y - 5, 2, 1, RGB(255, 255, 255));
}

// the numbers under the buttons, every other one a line lower so 10 of them fit
static int lower(const Clock *g, const Match *m, int p) {
    int left = 0;
    for (int q = 0; q < MAXP; q++) left += m->here[q] && g->up[q] == g->up[p] && g->bx[q] < g->bx[p];
    return left & 1;
}
static int answering(const Clock *g, const Match *m, int p) { return g->phase == ANSWER && g->t >= shown_at(g, m, p) && g->t < TOTALS; }
// "+3" for the round's points, on a small dark box. Over a button on the floor; with the shelf, just over the floor's buttons
// (higher up it would land on the shelf's numbers). Drawn before all the numbers, so it never covers one
static void draw_gain(const Clock *g, const Match *m, int p) {
    char t[8];
    if (!answering(g, m, p) || !g->points[p]) return;
    int x = g->bx[p], y = g->up[p] || !g->shelf ? level_y(g->up[p]) - 24 - lower(g, m, p) * 10 : FLOOR - 11;
    snprintf(t, sizeof t, "+%d", (int)g->points[p]);
    rect(x - text_width(t) / 2 - 2, y - 6, text_width(t) + 4, 12, RGB(24, 24, 40));
    text(x, y, t, GREEN);
}
static void draw_numbers(const Clock *g, const Match *m, int p) {
    char t[24];
    int x = g->bx[p], y = level_y(g->up[p]) + 8 + lower(g, m, p) * 12;
    if (answering(g, m, p)) { // their clock when it stopped
        if (!g->stopped[p]) strcpy(t, "over"); else seconds(t, START - g->stopped[p]);
        int w = text_width(t) + 4;
        rect(x - w / 2, y - 6, w, 12, RGB(24, 24, 40));
        text(x, y, t, !g->stopped[p] ? RED : g->place[p] ? WHITE : YELLOW);
    } else if (g->phase == ANSWER && g->t >= TOTALS) {
        snprintf(t, sizeof t, "%d", (int)g->won[p]);
        rect(x - 6, y - 6, 12, 12, RGB(24, 24, 40));
        text(x, y, t, YELLOW);
    }
}

static void draw(const void *state, const Match *m, int me) {
    const Clock *g = state;
    char t[48], s[20];
    draw_room(g);
    snprintf(t, sizeof t, "Round %d of %d", (int)g->round + 1, ROUNDS);
    text_at(4, 7, t, WHITE);
    if (m->teams) { // the teams' points added up, top right: red, then blue. They change when the totals show under the buttons
        int total[2] = { 0, 0 }, right = GW - 3;
        for (int p = 0; p < MAXP; p++) if (m->own[p] != OWN_NONE) total[m->team[p] & 1] += m->own[p] - (g->phase == ANSWER && g->t < TOTALS ? g->points[p] : 0);
        for (int b = 1; b >= 0; b--) {
            snprintf(t, sizeof t, "%d", (int)total[b]);
            int w = text_width(t) + 8;
            right -= w;
            rect(right, 0, w, 14, b ? RGB(24, 56, 144) : RGB(136, 24, 32)); rect(right + 1, 1, w - 2, 12, b ? RGB(56, 112, 232) : RGB(224, 56, 56));
            text(right + w / 2, 7, t, WHITE);
            if (b) { right -= 9; text(right + 4, 7, "-", WHITE); right -= 1; }
        }
    }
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
    for (int p = 0; p < MAXP; p++) if (m->here[p]) draw_gain(g, m, p);
    for (int p = 0; p < MAXP; p++) if (m->here[p]) draw_numbers(g, m, p); // last: over people and the "+3"s, so every time can be read
    if (g->phase != ANSWER && me >= 0 && m->here[me]) text(g->bx[me], level_y(g->up[me]) + 8, "you", YELLOW);
    // your own line at the bottom
    if (me < 0 || !m->here[me]) return;
    const char *say = t;
    if (g->phase == READY) say = g->round == 0 ? "Step on your button just before 0!" : g->round == ROUNDS - 1 ? "Last round!" : g->shelf ? "Green pads launch you up top!" : "Get ready to count!";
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
        rect(bx - 4, floor - 1, 8, 2, RGB(64, 40, 24));
        rect(bx - 3, floor - (i && down ? 2 : 4), 6, i && down ? 1 : 3, c[i]);
    }
    rect(px - 3, floor - 11 - hop, 6, 5, RGB(248, 224, 176));                    // a little person
    rect(px - 3, floor - 6 - hop, 6, 5, RGB(232, 48, 64));
}

// A CPU (and the how-to's people) counts like a person: a bit off every round, now and then a lot. It aims at 0 itself,
// not a bit before, so about half its rounds go over and get nothing: that keeps it weak. It waits next to its
// button and steps on when it thinks the clock is at 0. On the way it hops over other buttons and people, but not always well.
// Some rounds one walks over to stop someone else's clock early, then goes back to its own button. To reach the shelf it walks
// onto a launch pad; to come down it walks off the shelf's end nearer to where it's going.
static int luck(uint32_t seed, int a, int b, int n) { uint32_t h = (seed ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
static int below(const Clock *g, const Match *m, int p) { // whose head p stands on, -1: nobody's
    for (int q = 0; q < MAXP; q++)
        if (g->stand[p] == ON_HEAD && q != p && m->here[q] && g->y[q] - TALL * ONE == g->y[p] && abs(g->x[q] - g->x[p]) < 2 * HALF * ONE) return q;
    return -1;
}
static int level_of(const Clock *g, int p) { return over_shelf(g, g->x[p]) && g->y[p] <= SHELF * ONE; } // 1: on (or over) the shelf
// the buttons to walk to x on your own level, hopping over every button on it that isn't "mine" (still up) and over people in the way
static int go_to(const Clock *g, const Match *m, int p, int to, int mine) {
    int x = g->x[p] / ONE, dx = to - x, dir = dx > 0 ? 1 : -1, walk = dir > 0 ? BTN_RIGHT : BTN_LEFT, lv = level_of(g, p);
    int u = below(g, m, p);
    if (mine >= 0 && u >= 0 && abs(dx) < 2 * HALF + REACH) // on a head over the button: step off on the side nearest to it
        return abs(g->x[u] / ONE + 2 * HALF - to) < abs(g->x[u] / ONE - 2 * HALF - to) ? BTN_RIGHT : BTN_LEFT;
    if (abs(dx) <= 1) return 0;
    int danger_here = 0, danger_ahead = 0, body = 0;
    for (int q = 0; q < MAXP; q++) {
        if (!m->here[q]) continue;
        int ahead = (g->bx[q] - x) * dir;
        if (q != mine && !g->stopped[q] && g->up[q] == lv) {
            danger_here |= abs(g->bx[q] - x) <= REACH + 2;
            danger_ahead |= ahead > 0 && ahead <= 16 && (to - g->bx[q]) * dir > 0;
        }
        int gap = (g->x[q] - g->x[p]) / ONE * dir;
        if (q != p && abs(g->y[q] - g->y[p]) < TALL * ONE && gap > 0 && gap <= 2 * HALF + 2 && abs(dx) > 2 * HALF) body = 1;
    }
    int next = 0; // a step on: would it come down on a button?
    for (int q = 0; q < MAXP; q++) next |= m->here[q] && q != mine && !g->stopped[q] && g->up[q] == lv && abs(g->bx[q] - (x + dir * 3)) <= REACH + 2;
    // a jump over someone in the way comes at a random moment, so two people pushing at each other don't jump together for ever
    int jump = danger_ahead || (body && !luck(m->seed, m->tick, p, 10));
    if (g->stand[p] != AIR) {
        if (jump) return m->held[p] & BTN_A ? 0 : walk | BTN_A; // let go of A first: only a new press jumps
        return g->stand[p] != ON_HEAD && next && !danger_here ? 0 : walk; // no room to hop: wait
    }
    if (g->vy[p] < 0) return walk;
    if (!danger_here) return next ? 0 : walk; // falling: don't come down on a button
    for (int q = 0; q < MAXP; q++) // over one: get off it, on the nearer side
        if (m->here[q] && q != mine && !g->stopped[q] && g->up[q] == lv && abs(g->bx[q] - x) <= REACH + 2) return x < g->bx[q] ? BTN_LEFT : BTN_RIGHT;
    return walk;
}
// the buttons to get to x on a level: on the same level walk there; up: walk onto the nearer launch pad; down: walk off the
// shelf's end on the side of x
static int route(const Clock *g, const Match *m, int p, int to, int up, int mine) {
    int x = g->x[p] / ONE, lv = level_of(g, p);
    if (g->vx[p]) return 0; // thrown by a pad: nothing to do
    if (lv == up) return go_to(g, m, p, to, mine);
    if (up) return go_to(g, m, p, x - PAD_L < PAD_R - x ? PAD_L : PAD_R, -1);
    return go_to(g, m, p, to < (SHELF_L + SHELF_R) / 2 ? SHELF_L - 2 * HALF : SHELF_R + 2 * HALF, -1);
}
static int plan(const Clock *g, const Match *m, int p, int when, int victim, int leave) {
    if (g->phase != RUN || g->t < 10 + 3 * (p * 7 % MAXP)) return 0; // not everyone sets off at once
    if (victim >= 0 && m->here[victim] && !g->stopped[victim] && g->t >= leave && g->t < START - 30) return route(g, m, p, g->bx[victim], g->up[victim], victim);
    if (g->stopped[p]) { // done: get off whoever's head you're on, so they can go on
        int q = below(g, m, p);
        return q < 0 ? 0 : g->x[p] >= g->x[q] ? BTN_RIGHT : BTN_LEFT;
    }
    if (level_of(g, p) != g->up[p] || g->vx[p]) return route(g, m, p, g->bx[p], g->up[p], p); // not on your button's level: go back now
    int x = g->x[p] / ONE, side = x < g->bx[p] ? -1 : 1, wait = g->bx[p] + side * 12;
    int lo = g->up[p] ? SHELF_L + HALF : g->shelf ? PAD_L + PAD_REACH + HALF + 2 : LEFT + HALF, hi = g->up[p] ? SHELF_R - HALF : g->shelf ? PAD_R - PAD_REACH - HALF - 2 : RIGHT - HALF;
    if (wait < lo || wait > hi) wait = g->bx[p] - side * 12;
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
    for (int q = 0; q < MAXP; q++) others += q != p && m->here[q] && (!m->teams || m->team[q] != m->team[p]); // in teams only the other team's
    if (g->round && others >= (m->teams ? 1 : 2) && !luck(s, p, 5, 6)) { // a bit of mischief
        int k = luck(s, p, 6, others);
        for (int q = 0; q < MAXP; q++) if (q != p && m->here[q] && (!m->teams || m->team[q] != m->team[p]) && !k--) { victim = q; break; }
    }
    return plan(g, m, p, when, victim, START - 400 + luck(s, p, 7, 120));
}
// Everyone waits next to their button and steps on near 0, and seat 1 runs over to stop seat 3's clock first (in teams: seat 3 or 2,
// whichever is on the other team), hopping over buttons
static int demo(const void *state, const Match *m, int p, int line) {
    static const int16_t error[4] = { -5, -25, 20, -40 }; // seat 2 goes over
    (void)line; // the round has its own order, and the how-to lines follow it
    int victim = m->teams && m->team[3] == m->team[1] ? 2 : 3;
    return plan(state, m, p, START + error[p & 3], p == 1 ? victim : -1, 260);
}

// The results page: the places come from the points, and equal points from less time off, so show both. With more than 5 people
// the page has two columns and the number goes on a line of its own: "7 pts, 13.05 s" (0140: shorter, so it stays under its own row). With 5 or fewer it goes next to the
// name, where Party Mode leaves only about 50 pixels: just the points
static int result(const void *state, const Match *m, int p, char *t, int size) {
    const Clock *g = state;
    char s[20];
    seconds(s, g->total[p]);
    if (count_here(m) > 5) snprintf(t, size, "%d pt%s, %s s", (int)g->won[p], g->won[p] == 1 ? "" : "s", s);
    else snprintf(t, size, "%d point%s", (int)g->won[p], g->won[p] == 1 ? "" : "s");
    return 1;
}

// The results page (0140): the closest anyone stopped their own clock, if it was close
static int fun(const void *state, const Match *m, char *t, int size) {
    const Clock *g = state;
    char s[20];
    if (!g->close_p || g->close_off >= 120) return 0;
    seconds(s, g->close_off);
    snprintf(t, size, "Closest stop: %s, %s s", names[m->who[g->close_p - 1]], s);
    return 1;
}

const GameDef game_clock = { "Stop the Clock", "Stop it just before 0!",
                             { "+: Step on your button before 0", "A: Jump over buttons", "+: Walk onto theirs to stop them" },
                             10, 0, SONG_NONE, GAME(Clock), start, step, draw, TEAMS_CAN, icon, demo, cpu, // no music: it would help or spoil the counting
                             .result = result, .unused = BTN_B, .fun = fun,
                             .own = "points", .add_up = 1, .team_goal = "Most points together wins!",
                             .team_how = { "+: Step on your button before 0", "A: Jump over buttons", "+: Stop the other team's clocks" } };
