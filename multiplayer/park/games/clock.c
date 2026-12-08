// Stop the Clock: a clock ticks three times and hides. Keep counting and press A at the right moment. Five rounds.
// Rounds differ: counting up, counting down, bells, a clock that is too fast or too slow. The last one counts double.
// The closest person gets 3 points, the second 2 (not with two people), and everyone else who is less than a second off 1.
// B puts up your "OK" sign without stopping, once a round, to make the others nervous.
// This is the example game: a state struct, start, step, draw, and the GameDef at the bottom.
#include "../park.h"

enum { ROUNDS = 5, TICKS = 3, SHOW = 150, LATEST = 180, REVEAL = 280, TOTALS = 200, SECOND = 60 }; // frames: the task alone, how long after the target it waits, the answer, when it shows the scores
enum { READY, RUN, ANSWER };
enum { HIDE = 10 };                     // frames after the third tick when it hides: until then A does nothing, so tapping along with the ticks is safe
enum { UP, DOWN, BELLS, ODD };          // kinds of rounds
typedef struct {
    int32_t round, phase, t;
    int32_t first;                      // the kind of round 2
    int32_t kind, beat, count;          // a tick takes beat frames; the right moment is tick number count
    int32_t stopped[MAXP];              // the frame they pressed A, 0: not yet
    int32_t sign[MAXP];                 // the frame their OK sign went up (A or B), 0: not yet
    int32_t beeped;                     // the last time everyone heard a sign go up
    int32_t place[MAXP], points[MAXP];  // this round: how many people were closer, and what they got
} Clock;

static void next_round(Clock *g, Match *m) {
    g->phase = READY;
    g->t = g->round ? 0 : SECOND;       // the first task is easy to read, and everyone just waited for GO
    g->beeped = 0;
    g->kind = g->round == 0 ? UP : g->round < ROUNDS - 1 ? DOWN + (g->first + g->round) % 3 : rnd(m, 4);
    g->beat = g->kind == BELLS ? 40 + rnd(m, 3) * 15 : g->kind == ODD ? 40 + rnd(m, 2) * 45 : 60;
    g->count = 5 + rnd(m, !g->round ? 2 : g->beat > 60 ? 3 : 5); // the first round is short
    for (int p = 0; p < MAXP; p++) g->stopped[p] = g->sign[p] = g->place[p] = g->points[p] = 0;
}
static void start(void *state, Match *m) {
    Clock *g = state;
    g->first = rnd(m, 3);
    next_round(g, m);
}

static int off(const Clock *g, int p) { return g->stopped[p] ? abs(g->stopped[p] - g->count * g->beat) : 9999; }
static int last_round(const Clock *g) { return g->round == ROUNDS - 1; }
// the answers appear one by one, the closest person last
static int shown_at(const Clock *g, const Match *m, int p) { return 30 + 100 * (m->players - 1 - g->place[p]) / m->players; }

static void give_points(Clock *g, Match *m) {
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        for (int q = 0; q < MAXP; q++) g->place[p] += m->here[q] && off(g, q) < off(g, p);
        int won = !g->stopped[p] ? 0 : !g->place[p] ? 3 : g->place[p] == 1 && m->players > 2 ? 2 : off(g, p) < SECOND;
        g->points[p] = won * (last_round(g) ? 2 : 1);
        m->score[p] += g->points[p];
    }
}

static void step(void *state, Match *m) {
    Clock *g = state;
    g->t++;
    if (g->phase == READY && g->t == 1) sfx(m, last_round(g) ? SFX_WHISTLE : SFX_SELECT, EVERYONE); // look up, a new round
    if (g->phase == READY && g->t >= SHOW) {
        g->phase = RUN;
        g->t = 0;
        if (g->kind != BELLS) sfx(m, SFX_GO, EVERYONE); // with bells it would sound like the first one
    } else if (g->phase == RUN) {
        int hidden = g->t > TICKS * g->beat + HIDE, waiting = 0, stops = 0;
        if (g->t <= TICKS * g->beat && g->t > 0 && g->t % g->beat == 0) sfx(m, g->kind == BELLS ? SFX_BELLS : SFX_COUNTDOWN, EVERYONE);
        for (int p = 0; p < MAXP; p++) {
            if (!m->here[p]) continue;
            if (g->stopped[p]) { stops++; continue; }
            if (!hidden && m->pressed[p] & (BTN_A | BTN_B)) sfx(m, SFX_BACK, p); // too soon
            int stop = hidden && m->pressed[p] & BTN_A, fake = hidden && m->pressed[p] & BTN_B;
            if (stop) g->stopped[p] = g->t;
            else waiting++;
            if (!stop && (!fake || g->sign[p])) continue;
            int news = !g->sign[p] && (!g->beeped || g->t - g->beeped > 8); // it sounds the same, real or not. Many at once: one beep
            sfx(m, SFX_CONFIRM, news ? EVERYONE : p);
            if (news) g->beeped = g->t;
            if (!g->sign[p]) g->sign[p] = g->t;
        }
        if (waiting && g->t < g->count * g->beat + (stops < 3 ? LATEST : LATEST - SECOND)) return; // the round's time limit
        give_points(g, m);
        g->phase = ANSWER;
        g->t = 0;
    } else if (g->phase == ANSWER) {
        for (int p = 0; p < MAXP; p++)
            if (m->here[p] && g->t == shown_at(g, m, p)) sfx(m, !g->stopped[p] ? SFX_AWW : off(g, p) <= 3 ? SFX_PERFECT : !g->place[p] ? SFX_CHEER : g->points[p] ? SFX_POINT : SFX_MISS, p);
        if (g->t < REVEAL) return;
        if (last_round(g)) m->over = 1;
        else { g->round++; next_round(g, m); }
    }
}

static const char *const bell[] = { "....k....", "...kyk...", "..kYYyk..", "..kYYyk..", ".kYYYyyk.", ".kYYYyyk.", "kYYYYyyyk", "kkkkkkkkk", "...kRk...", "....k...." };
static const char *const grey_bell[] = { "....k....", "...kek...", "..keeek..", "..keeek..", ".keeeeek.", ".keeeeek.", "keeeeeeek", "kkkkkkkkk", "...kek...", "....k...." };

static void seconds(char t[20], int frames) { snprintf(t, 20, "%d.%02d", frames / 60, frames % 60 * 100 / 60); }

static void draw_clock(const Clock *g, const Match *m) {
    char t[40];
    int hidden = g->phase == RUN && g->t > TICKS * g->beat + HIDE, now = g->phase == RUN ? g->t : 0;
    rect(47, 23, 146, 56, RGB(40, 24, 24)); rect(48, 24, 144, 54, RGB(168, 104, 48)); rect(52, 28, 136, 46, RGB(24, 24, 40));
    for (int i = 0; i < 10; i++) disc(54 + i * 44 / 3, 24, 9, 3 + i * 7 % 4, RGB(232, 240, 248)); // snow on top
    if (g->phase == ANSWER) {
        int winners = 0, who = 0, at = 0;
        for (int p = 0; p < MAXP; p++) if (g->points[p] && !g->place[p]) { winners++; who = m->who[p]; at = shown_at(g, m, p); }
        text(120, 38, winners ? "Closest:" : "Nobody stopped!", WHITE);
        if (winners) text_big(120, 57, g->t < at ? "?" : winners > 1 ? "A tie!" : names[who], YELLOW, 2);
        return;
    }
    if (g->kind == DOWN) strcpy(t, "Count down to 0");
    else snprintf(t, sizeof t, "%s %d", g->kind == UP ? "Stop at" : g->kind == BELLS ? "Stop at bell" : g->beat < 60 ? "Fast clock! Stop at" : "Slow clock! Stop at", (int)g->count);
    text(120, 38, t, WHITE);
    if (g->kind == BELLS) { // one bell for every tick, the last one is the goal
        for (int i = 0; i < g->count; i++) {
            int rung = i < TICKS && now >= (i + 1) * g->beat, x = 120 + (i * 2 - g->count + 1) * 7, swing = rung && now < (i + 1) * g->beat + 12;
            if (i == g->count - 1) { rect(x - 6, 51, 13, 16, RGB(216, 40, 40)); frame(x - 6, 51, 13, 16, RGB(248, 224, 48)); }
            art(rung ? bell : grey_bell, 10, x, 59 - swing * 3, 0);
        }
        return;
    }
    int ticks = now * 60 / g->beat; // what the clock says, in its own seconds
    seconds(t, g->kind == DOWN ? g->count * 60 - ticks : ticks);
    text_big(120, 57, hidden ? "?.??" : t, hidden ? RED : g->phase == READY ? YELLOW : GREEN, 2);
}

static void draw_person(const Clock *g, const Match *m, int p, int x, int y, int me) {
    char t[24];
    int shown = g->phase == ANSWER && g->t >= shown_at(g, m, p), won = shown && g->stopped[p] && !g->place[p];
    int hop = g->phase == RUN && g->sign[p] && g->t - g->sign[p] < 10 ? 2 : won ? g->t / 8 % 2 * 2 : 0;
    mini(m, p, won ? MINI_CHEER : MINI_DOWN, x, y - hop, 0, me);
    if (g->phase == RUN && g->sign[p]) text(x + 17, y - hop, "OK", GREEN);
    if (shown && g->points[p]) { snprintf(t, sizeof t, "+%d", (int)g->points[p]); text(x + 17, y, t, GREEN); }
    if (shown && g->t < TOTALS) { // how far off: - is early, + is late
        char s[20];
        seconds(s, off(g, p));
        snprintf(t, sizeof t, "%s%s", g->stopped[p] < g->count * g->beat ? "-" : "+", s);
        text(x, y + 17, g->stopped[p] ? t : "---", won ? YELLOW : WHITE);
    } else { snprintf(t, sizeof t, "%d", (int)(m->score[p] - (g->phase == ANSWER && !shown ? g->points[p] : 0))); text(x, y + 17, t, YELLOW); }
}

static void draw(const void *state, const Match *m, int me) {
    const Clock *g = state;
    char t[40], s[20];
    backdrop(&art_night, 0, 0);
    snprintf(t, sizeof t, "Round %d of %d", (int)g->round + 1, ROUNDS);
    text(120, 9, last_round(g) ? "Last round: double points!" : t, last_round(g) ? YELLOW : WHITE);
    draw_clock(g, m);
    // everyone, in rows of five
    int n = 0, here = count_here(m), rows = here > 5 ? 2 : 1; // count who is still here, people may have left
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int in_row = n < 5 ? here < 5 ? here : 5 : here - 5;
        draw_person(g, m, p, 120 + (n % 5 * 2 - in_row + 1) * 23, rows == 1 ? 120 : 99 + n / 5 * 44, me); // far enough apart for an arrow under the numbers
        n++;
    }
    // your own line at the bottom
    if (me < 0 || !m->here[me]) return;
    if (g->phase == READY) text(120, 172, g->round == 1 ? "Less than 1 second off: 1 point" : last_round(g) ? "Get ready..." : "Get ready to count!", WHITE);
    else if (g->phase == RUN && g->t <= TICKS * g->beat + HIDE) {
        int early = m->held[me] & (BTN_A | BTN_B);
        text(120, 172, !early ? "Count along!" : g->kind == BELLS ? "Not yet! Wait for 3 bells" : "Not yet! Wait until it hides", early ? YELLOW : WHITE);
    } else if (g->phase == RUN) {
        if (g->stopped[me]) text(120, 172, "You stopped. Shh!", WHITE);
        else text(120, 172, g->sign[me] ? "Still counting!  A: Stop" : "A: Stop   B: Pretend", YELLOW);
    } else if (g->phase == ANSWER && g->t >= shown_at(g, m, me)) {
        seconds(s, off(g, me));
        snprintf(t, sizeof t, "You: %s seconds too %s", s, g->stopped[me] < g->count * g->beat ? "early" : "late");
        text(120, 172, !g->stopped[me] ? "You didn't stop!" : off(g, me) <= 3 ? "Perfect!" : t, off(g, me) <= 3 ? YELLOW : WHITE);
    }
}

static void icon(int x, int y, int tick) { // a stopwatch ticks three times and hides. Then A stops it
    int t = tick % 220, beat = t / 30, hidden = t >= 90 && t < 160, press = t >= 160 && t < 176, done = t >= 160, cx = x + 15, cy = y + 18;
    rect(x, y, 48, 32, done ? RGB(40, 152, 88) : RGB(48, 64, 136));
    rect(cx - 2, y + 2 + press, 5, 5, RGB(248, 200, 32)); rect(cx - 5, y + 1 + press, 11, 3, RGB(248, 200, 32));
    disc(cx, cy, 13, 13, RGB(24, 24, 40)); disc(cx, cy, 12, 12, RGB(248, 200, 32)); disc(cx, cy, 9, 9, hidden ? RGB(24, 24, 40) : 0xFFFF);
    if (hidden) text(cx + 1, cy + 1, "?", WHITE);
    else {
        int a = done ? 192 : 192 + beat * 32; // at the top again: exactly right
        for (int i = 0; i < 2; i++) line(cx + i, cy, cx + i + icos(a) * 7 / 256, cy + isin(a) * 7 / 256, RGB(216, 32, 48));
    }
    disc(x + 38, y + 20, 8, 8, RGB(96, 16, 32)); disc(x + 38, y + (press ? 19 : 17), 8, 8, RGB(232, 48, 64));
    text(x + 39, y + (press ? 20 : 18), "A", WHITE);
}

// Seat 0 pretends once and is exactly right. Seat 1 is a bit early, seat 2 pretends too, seat 3 is late
static int demo(const void *state, const Match *m, int p, int line) {
    static const int8_t error[4] = { 0, -38, 20, 48 };
    const Clock *g = state;
    (void)m; (void)line; // the round has its own order, and the how-to lines follow it
    if (g->phase != RUN) return 0;
    int since = g->t - TICKS * g->beat, stop = g->t - g->count * g->beat - error[p & 3];
    return stop >= 0 && stop < 24 ? BTN_A : p % 2 == 0 && since >= 25 + p * 15 && since < 49 + p * 15 ? BTN_B : 0;
}

// A CPU counts like a person: a bit too fast or too slow all game, and a bit off every round, more so the longer the clock is hidden.
// Some get nervous and hurry when the first sign goes up. Now and then they pretend
static int luck(uint32_t seed, int a, int b, int n) { uint32_t h = (seed ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
static int cpu(const void *state, const Match *m, int p) {
    const Clock *g = state;
    if (g->phase != RUN) return 0;
    if (g->stopped[p]) return g->t - g->stopped[p] < 6 ? BTN_A : 0;
    int hidden = TICKS * g->beat, gap = g->count * g->beat - hidden, sign = 0;
    if (g->t <= hidden + HIDE) return 0;
    int tempo = luck(g->first * 7 + m->who[p], p, 1, 101) - 50, slip = luck(m->seed, p, 2, 251) + luck(m->seed, p, 3, 251) - 250; // both in 1/1000 of the hidden time
    int when = g->count * g->beat + gap * (tempo + slip) / 1000 + luck(m->seed, p, 4, 23) - 11;
    if (!luck(m->seed, p, 5, 12)) when += luck(m->seed, p, 6, 2) ? g->beat * 2 / 3 : -g->beat * 2 / 3; // lost count
    for (int q = 0; q < MAXP; q++) if (q != p && m->here[q] && g->sign[q] && (!sign || g->sign[q] < sign)) sign = g->sign[q];
    if (sign && sign + 12 < when && g->t > sign + 12) when -= (when - sign - 12) * luck(m->seed, p, 7, 13) / 100;
    if (when <= hidden + HIDE) when = hidden + HIDE + 1;
    int fake = hidden + 25 + luck(m->seed, p, 8, gap > 60 ? gap - 50 : 10);
    if (g->t >= when) return (g->t - when) % 24 < 8 ? BTN_A : 0;
    return !luck(m->seed, p, 9, 4) && g->t >= fake && g->t < fake + 8 ? BTN_B : 0;
}

const GameDef game_clock = { "Stop the Clock", "Closest to the time wins!", { "After 3 ticks, keep counting!", "B: Pretend you stopped", "A: Stop when you think it's time" },
                             10, 0, SONG_NONE, GAME(Clock), start, step, draw, TEAMS_NO, icon, demo, cpu }; // no music: it would help or spoil the counting
