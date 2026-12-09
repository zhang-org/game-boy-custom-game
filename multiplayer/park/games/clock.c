// Stop the Clock: one big clock on the wall counts down from 10 and hides after a few seconds. Everyone has their own
// button on the floor, in their color, and starts standing on it. A on a button stops the clock of that button's OWNER:
// stand on yours and press A as close to 0 as you can, or walk over to someone else's and stop theirs early.
// After the round everyone's stopped time is shown, the closest last. Closest to 0 gets 3 points, the next 2, the next 1.
// Three rounds; the clock hides a little sooner each round (4, 3.5, then 3 s). Equal points: less time off in total is better.
// This is the example game: a state struct, start, step, draw, and the GameDef at the bottom.
#include "../park.h"

enum { ROUNDS = 3, START = 600, LATE = 120, MISSED = 300 }; // frames: the clock starts at 10.00 and the round ends at -2.00. Never stopped counts as 5 s off
enum { READY_T = 100, REVEAL = 280, TOTALS = 200 };          // frames: before the clock starts, the answers, when they turn into the scores
enum { READY, RUN, ANSWER };
enum { SPEED = 300, REACH_X = 11, REACH_Y = 9 };             // walking, and how close your feet must be to a button
enum { TOP = 72, BOTTOM = 160, LEFT = 12, RIGHT = 228 };     // where feet can go
typedef struct {
    int32_t round, phase, t;
    int32_t bx[MAXP], by[MAXP];         // everyone's button, in pixels
    int32_t x[MAXP], y[MAXP];           // everyone's feet, in ONEs
    int16_t face[MAXP], flip[MAXP], moving[MAXP]; // face: 0 down, 1 up, 2 side
    int32_t stopped[MAXP];              // the frame of the round their clock was stopped, 0: not yet
    int32_t by_whom[MAXP];              // who pressed their button
    int32_t place[MAXP], points[MAXP];  // this round: how many people were closer, and what they got
    int32_t total[MAXP], won[MAXP];     // all rounds: frames off, and points
} Clock;

static int visible(const Clock *g) { return 240 - 30 * g->round; } // how long the numbers show: 4 s, 3.5 s, then 3 s
// stopped early by someone else counts no worse than never stopped
static int off(const Clock *g, int p) { return g->stopped[p] ? abs(START - g->stopped[p]) < MISSED ? abs(START - g->stopped[p]) : MISSED : MISSED; }
// the answers appear one by one, the closest person last
static int shown_at(const Clock *g, const Match *m, int p) { return 30 + 100 * (m->players - 1 - g->place[p]) / m->players; }

// Everyone's button, in one row (up to 5) or two. A new order every round, and you start standing on yours
static void next_round(Clock *g, Match *m) {
    int order[MAXP], n = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) order[n++] = p;
    for (int i = n - 1; i > 0; i--) { int j = rnd(m, i + 1), k = order[i]; order[i] = order[j]; order[j] = k; }
    int top = n > 5 ? (n + 1) / 2 : n;
    for (int i = 0; i < n; i++) {
        int p = order[i], row = i >= top, k = row ? n - top : top, at = row ? i - top : i;
        g->bx[p] = 120 + (at * 2 - k + 1) * (k > 4 ? 22 : 26);
        g->by[p] = n > 5 ? 98 + row * 46 : 118;
        g->x[p] = g->bx[p] * ONE;
        g->y[p] = (g->by[p] - 4) * ONE;
        g->face[p] = g->flip[p] = g->moving[p] = 0;
        g->stopped[p] = g->by_whom[p] = g->place[p] = g->points[p] = 0;
    }
    g->phase = READY;
    g->t = 0;
}
static void start(void *state, Match *m) { next_round((Clock *)state, m); }

// The button under p's feet (the closest one), -1: none
static int button_at(const Clock *g, const Match *m, int x, int y) {
    int best = -1, far = 999;
    for (int q = 0; q < MAXP; q++) {
        if (!m->here[q]) continue;
        int dx = abs(x - g->bx[q]), dy = abs(y - g->by[q]);
        if (dx <= REACH_X && dy <= REACH_Y && dx + dy < far) { far = dx + dy; best = q; }
    }
    return best;
}
static int under(const Clock *g, const Match *m, int p) { return button_at(g, m, g->x[p] / ONE, g->y[p] / ONE); }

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
        for (int q = 0; q < MAXP; q++) g->place[p] += m->here[q] && off(g, q) < off(g, p);
        g->points[p] = !g->stopped[p] ? 0 : g->place[p] == 0 ? 3 : g->place[p] == 1 && n >= 3 ? 2 : g->place[p] == 2 && n >= 4 ? 1 : 0;
        g->won[p] += g->points[p];
        g->total[p] += off(g, p);
    }
    score(g, m);
}

static void walk(Clock *g, Match *m, int p) {
    int b = m->held[p], dx = !!(b & BTN_RIGHT) - !!(b & BTN_LEFT), dy = !!(b & BTN_DOWN) - !!(b & BTN_UP);
    g->moving[p] = dx || dy;
    if (!dx && !dy) return;
    int speed = dx && dy ? SPEED * 7 / 10 : SPEED;
    g->x[p] = clampi(g->x[p] + dx * speed, LEFT * ONE, RIGHT * ONE);
    g->y[p] = clampi(g->y[p] + dy * speed, TOP * ONE, BOTTOM * ONE);
    if (dx) { g->face[p] = 2; g->flip[p] = dx < 0; }
    else g->face[p] = dy < 0;
}

static void step(void *state, Match *m) {
    Clock *g = state;
    g->t++;
    if (g->phase == READY) {
        if (g->t == 1) sfx(m, g->round == ROUNDS - 1 ? SFX_WHISTLE : SFX_SELECT, EVERYONE); // look up, a new round
        for (int p = 0; p < MAXP; p++) if (m->here[p]) walk(g, m, p);
        if (g->t < READY_T) return;
        g->phase = RUN;
        g->t = 0;
        sfx(m, SFX_GO, EVERYONE);
    } else if (g->phase == RUN) {
        if (g->t < visible(g) && g->t % 60 == 0) sfx(m, SFX_TICK, EVERYONE);
        if (g->t == visible(g)) sfx(m, SFX_WHOOSH, EVERYONE); // it hides: count on in your head
        int waiting = 0;
        for (int p = 0; p < MAXP; p++) {
            if (!m->here[p]) continue;
            walk(g, m, p);
            if (m->pressed[p] & BTN_A) {
                int q = under(g, m, p);
                if (q < 0 || g->stopped[q]) sfx(m, SFX_BACK, p); // nothing there, or already stopped
                else {
                    g->stopped[q] = g->t;
                    g->by_whom[q] = p;
                    sfx(m, SFX_BUTTON, EVERYONE);
                    if (q != p) sfx(m, SFX_BUMP, q); // someone else stopped yours
                }
            }
        }
        for (int p = 0; p < MAXP; p++) waiting += m->here[p] && !g->stopped[p];
        if (waiting && g->t < START + LATE) return; // the round's time limit
        give_points(g, m);
        g->phase = ANSWER;
        g->t = 0;
    } else {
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
    rect(0, 0, GW, 60, RGB(72, 40, 40));                           // the wall
    for (int x = 0; x < GW; x += 30) rect(x, 0, 14, 60, RGB(84, 48, 46));
    rect(0, 56, GW, 4, RGB(48, 24, 24));
    rect(0, 60, GW, 106, RGB(176, 120, 72));                       // a wooden floor
    for (int y = 60; y < 166; y += 13) {
        rect(0, y, GW, 1, RGB(140, 88, 52));
        for (int x = (y / 13 % 2) * 40; x < GW; x += 80) rect(x, y, 1, 13, RGB(140, 88, 52));
    }
    rect(0, 166, GW, 14, RGB(32, 24, 40));                         // your line
}

static void draw_clock(const Clock *g, const Match *m) {
    char t[20];
    rect(63, 15, 114, 40, RGB(40, 24, 24)); rect(64, 16, 112, 38, RGB(168, 104, 48)); rect(68, 20, 104, 30, RGB(24, 24, 40));
    for (int i = 0; i < 8; i++) disc(70 + i * 14, 16, 8, 2 + i * 7 % 3, RGB(232, 240, 248)); // snow on top
    if (g->phase == ANSWER) {
        int winners = 0, who = 0, at = 0;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && g->stopped[p] && !g->place[p]) { winners++; who = m->who[p]; at = shown_at(g, m, p); }
        text(120, 27, winners ? "Closest:" : "Nobody stopped!", WHITE);
        if (winners) text(120, 42, g->t < at ? "?" : winners > 1 ? "A tie!" : names[who], YELLOW);
        return;
    }
    int now = g->phase == RUN ? START - g->t : START, hidden = g->phase == RUN && g->t >= visible(g);
    seconds(t, now / 6 * 6); // the last number only moves 10 times a second, easier to read
    text_big(120, 35, hidden ? "?.??" : t, hidden ? RED : g->phase == READY ? YELLOW : GREEN, 2);
}

static void draw_button(const Clock *g, const Match *m, int p) {
    int x = g->bx[p], y = g->by[p], down = g->stopped[p] && g->phase == RUN;
    if (g->phase == ANSWER) down = 1;
    disc(x, y + 2, 11, 5, RGB(64, 40, 24));                        // its base
    disc(x, y + (down ? 1 : -1), 9, 4, shade_of(m, p));
    if (!down) disc(x, y - 2, 9, 4, color_of(m, p));
    else disc(x, y, 6, 2, color_of(m, p));
}

static void draw_numbers(const Clock *g, const Match *m, int p) {
    char t[24];
    int x = g->bx[p], y = g->by[p] + 13;
    if (g->phase == ANSWER && g->t >= shown_at(g, m, p) && g->t < TOTALS) { // their clock when it stopped
        if (!g->stopped[p]) { text(x, y, "---", WHITE); return; }
        seconds(t, START - g->stopped[p]);
        int w = text_width(t) + 4;
        rect(x - w / 2, y - 6, w, 12, RGB(24, 24, 40));
        text(x, y, t, g->place[p] ? WHITE : YELLOW);
        if (g->points[p]) { snprintf(t, sizeof t, "+%d", (int)g->points[p]); text(x, y - 30, t, GREEN); }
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
    for (int p = 0; p < MAXP; p++) if (m->here[p]) draw_button(g, m, p);
    // everyone, the ones further back first
    for (int row = TOP; row <= BOTTOM; row++)
        for (int p = 0; p < MAXP; p++) {
            if (!m->here[p] || g->y[p] / ONE != row) continue;
            int won = g->phase == ANSWER && g->t >= shown_at(g, m, p) && g->stopped[p] && !g->place[p];
            int frame = won ? MINI_CHEER : (g->face[p] == 2 ? MINI_SIDE : g->face[p] ? MINI_UP : MINI_DOWN) + (g->moving[p] ? walk_frame(m->tick) : 0);
            mini(m, p, frame, g->x[p] / ONE, g->y[p] / ONE - 7 - (won ? g->t / 8 % 2 * 2 : 0), g->flip[p], me);
        }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) draw_numbers(g, m, p);
    if (g->phase != ANSWER && me >= 0 && m->here[me]) text(g->bx[me], g->by[me] + 12, "you", YELLOW); // over the crowd
    // your own line at the bottom
    if (me < 0 || !m->here[me]) return;
    const char *say = t;
    if (g->phase == READY) say = g->round == 0 ? "Your button is under you!" : g->round == ROUNDS - 1 ? "Last round!" : "Get ready to count!";
    else if (g->phase == RUN && g->stopped[me] && g->by_whom[me] != me) snprintf(t, sizeof t, "%s stopped your clock!", names[m->who[g->by_whom[me]]]);
    else if (g->phase == RUN && g->stopped[me]) say = "You stopped. Shh!";
    else if (g->phase == RUN) say = g->t < visible(g) ? "Count along with the clock!" : "Keep counting... A: Stop";
    else if (g->t >= shown_at(g, m, me) && g->t < TOTALS) {
        seconds(s, off(g, me));
        snprintf(t, sizeof t, "You were %s seconds off", s);
        say = !g->stopped[me] ? "Nobody stopped your clock!" : off(g, me) <= 3 ? "Perfect!" : t;
    } else say = "";
    text(120, 173, say, g->phase == RUN && g->stopped[me] && g->by_whom[me] != me ? RED : WHITE);
}

static void icon(int x, int y, int tick) { // the clock hides, then one person presses their button
    int t = tick % 200, hidden = t >= 60, press = t >= 130, cx = x + 24;
    rect(x, y, 48, 32, RGB(176, 120, 72));
    rect(x, y, 48, 13, RGB(72, 40, 40));
    rect(cx - 17, y + 1, 34, 11, RGB(24, 24, 40));
    char s[8];
    snprintf(s, sizeof s, "%d", 9 - t / 20);
    text(cx, y + 7, hidden ? "?" : s, hidden ? RED : GREEN);
    static const uint16_t c[3] = { RGB(232, 48, 64), RGB(48, 120, 232), RGB(64, 184, 88) };
    for (int i = 0; i < 3; i++) {
        int bx = x + 9 + i * 15, down = press && i == 1;
        disc(bx, y + 25, 6, 3, RGB(64, 40, 24));
        disc(bx, y + 24 - !down, 5, 2, c[i]);
    }
    rect(x + 22, y + 15 + press, 5, 6, RGB(248, 224, 176)); // a foot coming down
}

// A CPU (and the how-to's people) counts like a person: a bit off every round, now and then a lot.
// Some rounds one walks over to stop someone else's clock early, then goes back to its own button.
static int luck(uint32_t seed, int a, int b, int n) { uint32_t h = (seed ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
static int go_to(const Clock *g, int p, int x, int y) { // buttons to walk there
    int dx = x - g->x[p] / ONE, dy = y - g->y[p] / ONE;
    return (dx > 2 ? BTN_RIGHT : dx < -2 ? BTN_LEFT : 0) | (dy > 2 ? BTN_DOWN : dy < -2 ? BTN_UP : 0);
}
static int plan(const Clock *g, const Match *m, int p, int when, int victim, int leave) {
    if (g->phase != RUN) return 0;
    if (victim >= 0 && m->here[victim] && !g->stopped[victim] && g->t >= leave && g->t < START - 30) {
        if (under(g, m, p) == victim) return g->t % 12 < 3 ? BTN_A : 0;
        return go_to(g, p, g->bx[victim], g->by[victim]);
    }
    if (g->stopped[p]) return 0;
    if (under(g, m, p) != p) return go_to(g, p, g->bx[p], g->by[p]);
    return g->t >= when && (g->t - when) % 12 < 3 ? BTN_A : 0;
}
static int cpu(const void *state, const Match *m, int p) {
    const Clock *g = state;
    uint32_t s = m->seed + g->round * 977;
    int when = START + luck(s, p, 1, 91) + luck(s, p, 2, 91) - 90; // up to 1.5 s off, mostly less
    if (!luck(s, p, 3, 6)) when += luck(s, p, 4, 2) ? 70 : -70;     // lost count
    int victim = -1, others = 0;
    for (int q = 0; q < MAXP; q++) others += q != p && m->here[q];
    if (g->round && others >= 2 && !luck(s, p, 5, 6)) {             // a bit of mischief
        int k = luck(s, p, 6, others);
        for (int q = 0; q < MAXP; q++) if (q != p && m->here[q] && !k--) { victim = q; break; }
    }
    return plan(g, m, p, when, victim, START - 400 + luck(s, p, 7, 120));
}
// Everyone stops near 0, and seat 1 runs over to stop seat 3's clock first
static int demo(const void *state, const Match *m, int p, int line) {
    static const int16_t error[4] = { 4, -25, 18, 40 };
    (void)line; // the round has its own order, and the how-to lines follow it
    return plan(state, m, p, START + error[p & 3], p == 1 ? 3 : -1, 260);
}

const GameDef game_clock = { "Stop the Clock", "Stop the clock at 0!",
                             { "A: Stop your clock near 0", "+: Walk to other buttons", "A on theirs: stop them early!" },
                             10, 0, SONG_NONE, GAME(Clock), start, step, draw, TEAMS_NO, icon, demo, cpu, // no music: it would help or spoil the counting
                             .shows = SHOWS_SECONDS, .unit = "off", .unused = BTN_B };
