// Stop the Clock: the timer disappears, the closest press to the target time wins the round. Five rounds.
// This is the example game: a state struct, start, step, draw, and the GameDef at the bottom.
#include "../park.h"

enum { ROUNDS = 5, SHOW = 110, LATEST = 240, REVEAL = 230 }; // frames: the target alone, how long after the target it waits, the answer
enum { READY, RUN, ANSWER };
typedef struct {
    int32_t round, phase, t, target;    // target in frames
    int32_t stopped[MAXP];              // the frame they pressed, 0: not yet
    int32_t won[MAXP];                  // this round
} Clock;

static void next_round(Clock *g, Match *m) {
    g->phase = READY;
    g->t = 0;
    g->target = (4 + rnd(m, 6)) * 60 + rnd(m, 2) * 30; // 4 to 9.5 seconds
    for (int p = 0; p < MAXP; p++) g->stopped[p] = g->won[p] = 0;
}
static void start(void *state, Match *m) { next_round(state, m); }

static int off(const Clock *g, int p) { return g->stopped[p] ? abs(g->stopped[p] - g->target) : 9999; }

static void step(void *state, Match *m) {
    Clock *g = state;
    g->t++;
    if (g->phase == READY && g->t >= SHOW) { g->phase = RUN; g->t = 0; sfx(m, SFX_GO, EVERYONE); }
    else if (g->phase == RUN) {
        int waiting = 0;
        for (int p = 0; p < MAXP; p++) {
            if (!m->here[p] || g->stopped[p]) continue;
            if (m->pressed[p] & BTN_A) { g->stopped[p] = g->t; sfx(m, SFX_CONFIRM, p); }
            else waiting++;
        }
        if (g->t <= 120 && g->t % 60 == 0) sfx(m, SFX_COUNTDOWN, EVERYONE);
        if (waiting && g->t < g->target + LATEST) return;
        int best = 9999;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && off(g, p) < best) best = off(g, p);
        for (int p = 0; p < MAXP; p++) if (m->here[p] && best < 9999 && off(g, p) == best) { g->won[p] = 1; m->score[p]++; sfx(m, SFX_POINT, p); }
        g->phase = ANSWER;
        g->t = 0;
    } else if (g->phase == ANSWER && g->t >= REVEAL) {
        if (++g->round >= ROUNDS) { g->round = ROUNDS - 1; m->over = 1; }
        else next_round(g, m);
    }
}

static void seconds(char t[20], int frames) { snprintf(t, 20, "%d.%02d", frames / 60, frames % 60 * 100 / 60); }

static void draw(const void *state, const Match *m, int me) {
    const Clock *g = state;
    char t[40];
    backdrop(&art_night, 0, 0);
    snprintf(t, sizeof t, "Round %d of %d", g->round + 1, ROUNDS);
    text(120, 10, t, WHITE);
    // the clock
    rect(60, 22, 120, 56, RGB(104, 56, 24)); rect(62, 24, 116, 52, RGB(168, 104, 48)); rect(66, 28, 108, 44, RGB(24, 24, 40));
    seconds(t, g->target);
    if (g->phase == READY) { text(120, 36, "Stop at", WHITE); text_big(120, 56, t, YELLOW, 2); }
    else if (g->phase == RUN) {
        char goal[60];
        snprintf(goal, sizeof goal, "Stop at %s", t);
        text(120, 36, goal, WHITE);
        if (g->t < 120) seconds(t, g->t); else strcpy(t, "?.??"); // hidden after 2 seconds
        text_big(120, 56, t, g->t < 120 ? GREEN : RED, 2);
    } else { text(120, 36, "It was", WHITE); text_big(120, 56, t, YELLOW, 2); }
    // everyone, in rows of five
    int n = 0, rows = m->players > 5 ? 2 : 1;
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int in_row = n < 5 ? m->players < 5 ? m->players : 5 : m->players - 5, x = 120 + (n % 5 * 2 - in_row + 1) * 23, y = rows == 1 ? 120 : 106 + n / 5 * 42;
        n++;
        mini(m, p, g->phase == ANSWER && g->won[p] ? MINI_CHEER : MINI_DOWN, x, y - (g->phase == ANSWER && g->won[p] ? g->t / 8 % 2 * 2 : 0), 0, me);
        if (g->phase == ANSWER) {
            if (g->stopped[p]) seconds(t, g->stopped[p]); else strcpy(t, "---");
            text(x, y + 18, t, g->won[p] ? YELLOW : WHITE);
        } else if (g->stopped[p]) text(x, y + 18, "OK", GREEN);
        for (int i = 0; i < m->score[p]; i++) rect(x - 10 + i * 4, y + 26, 3, 3, RGB(248, 224, 48));
    }
    if (g->phase == RUN && me >= 0 && !g->stopped[me]) text(120, 172, "A: Stop!", YELLOW);
}

const GameDef game_clock = { "Stop the Clock", "Press A at exactly the right time", { "A: Stop your clock", "It hides after 2 seconds", "Count in your head. 5 rounds" },
                             10, 0, SONG_CATCH, GAME(Clock), start, step, draw };
