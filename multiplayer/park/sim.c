// Bots that play a game, to measure balance and to film it. Make a bot file, for example build/dodge/bot.c:
//   #include "games/dodge.c"
//   static int bot(const void *state, const Match *m, int p, int skill) { ... return BTN_...; }   // skill 0 beginner, 1 normal, 2 good
//   #include "sim.c"
// and run ./sim.sh dodge build/dodge/bot.c play 4 200      200 games with 4 people: wins by seat and by skill, length, stars
//         ./sim.sh dodge build/dodge/bot.c film 10 600 6 3  12 pictures from tick 600, 6 ticks apart, as seat 3 sees it: build/dodge/film.png
// Bots see the game as it was 24, 18 or 12 frames ago (a person's reaction time), and sometimes press nothing for a moment.
// ENDLESS=1 ./sim.sh ... plays the endless version and shows the points.
// TEAMS=1 ./sim.sh ... plays it in teams (the wins by seat then count the team's first place).
// LAG=4 ./sim.sh ... plays with a slow connection (0134): every bot's buttons reach the game 4 frames later, and m->lag[p] is 4 (at most LAG_MAX).
// The state and Match they get are from then; m->held is what they hold now.
#include "room.h"
static uint32_t dice = 2463534242u;
static int roll(int n) { dice ^= dice << 13; dice ^= dice >> 17; dice ^= dice << 5; return dice % n; }
static struct { Match m; _Alignas(8) uint8_t state[GAME_BYTES]; } past[32], now;
static int skill[MAXP], lapse[MAXP], order[MAXP], lag;
static uint16_t sent[32][MAXP]; // what the bots pressed, by tick: with LAG they reach the game later

static void begin(const GameDef *g, int n) {
    memset(&now, 0, sizeof now);
    now.m.seed = dice | 1; now.m.luck = dice; now.m.players = n; now.m.endless = getenv("ENDLESS") != NULL;
    for (int i = 0; i < MAXP; i++) order[i] = i;
    for (int i = MAXP - 1; i; i--) { int j = roll(i + 1), t = order[i]; order[i] = order[j]; order[j] = t; }
    now.m.teams = getenv("TEAMS") != NULL; // TEAMS=1: two teams, seats 0, 2, 4 ... red, 1, 3, 5 ... blue (no CPUs to even them out)
    for (int p = 0; p < MAXP; p++) { now.m.here[p] = p < n; now.m.who[p] = order[p]; now.m.team[p] = now.m.teams && p & 1; skill[p] = roll(3); lapse[p] = 0; }
    g->start(now.state, &now.m);
    for (int i = 0; i < 32; i++) past[i] = now;
    lag = getenv("LAG") ? clampi(atoi(getenv("LAG")), 0, LAG_MAX) : 0;
    memset(sent, 0, sizeof sent);
}
static void tick(const GameDef *g, int n) {
    Match *m = &now.m;
    past[m->tick & 31] = now;
    for (int p = 0; p < n; p++) {
        int late = 24 - skill[p] * 6, b = 0;
        if (lapse[p]) lapse[p]--; else if (!roll(400 + skill[p] * 400)) lapse[p] = 20 + roll(30);
        if (!lapse[p]) { Match seen = past[(m->tick > late ? m->tick - late : 0) & 31].m; memcpy(seen.held, m->held, sizeof seen.held); b = bot(past[(m->tick > late ? m->tick - late : 0) & 31].state, &seen, p, skill[p]) & GAME_KEYS; }
        sent[m->tick & 31][p] = b;
        b = m->tick >= lag ? sent[(m->tick - lag) & 31][p] : 0;
        m->pressed[p] = b & ~m->held[p]; m->held[p] = b; m->lag[p] = lag;
    }
    g->step(now.state, m);
    m->tick++;
}
int main(int argc, char **argv) {
    const GameDef *g = games[0];
    int n = argc > 2 ? clampi(atoi(argv[2]), getenv("ENDLESS") ? 1 : 2, g->max) : 2, a = argc > 3 ? atoi(argv[3]) : 100, gap = argc > 4 ? atoi(argv[4]) : 6, me = argc > 5 ? atoi(argv[5]) : 0;
    Match *m = &now.m;
    if (argc > 1 && !strcmp(argv[1], "film")) {
        begin(g, n);
        while (m->tick < a && !m->over) tick(g, n);
        for (int i = 0; i < 12; i++) {
            char path[300];
            snprintf(path, sizeof path, "%s/film-%02d.ppm", getenv("OUT"), i);
            g->draw(now.state, m, me);
            FILE *f = fopen(path, "wb");
            fprintf(f, "P6 %d %d 255\n", GW, GH);
            for (int k = 0; k < GW * GH; k++) { int c = small[k]; fputc((c >> 11) * 255 / 31, f); fputc((c >> 5 & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); }
            fclose(f);
            for (int k = 0; k < gap && !m->over; k++) tick(g, n);
        }
        return 0;
    }
    double seat[MAXP] = { 0 }, by[3] = { 0 }, fair[3] = { 0 };
    int stars[4] = { 0 }, ties = 0, shortest = 1 << 30, longest = 0, endless = 0;
    double total = 0, points = 0;
    int low = 1 << 30, high = 0;
    for (int k = 0; k < a; k++) {
        begin(g, n);
        while (!m->over && m->tick < 60 * (m->endless ? 3600 : 600)) tick(g, n);
        points += m->points; if (m->points < low) low = m->points; if (m->points > high) high = m->points;
        endless += !m->over; total += m->tick;
        if (m->tick < shortest) shortest = m->tick;
        if (m->tick > longest) longest = m->tick;
        stars[clampi(m->stars, 0, 3)]++;
        int best = m->score[0], first = 0;
        for (int p = 1; p < n; p++) if (m->score[p] > best) best = m->score[p];
        for (int p = 0; p < n; p++) first += m->score[p] == best;
        ties += first > 1;
        for (int p = 0; p < n; p++) { fair[skill[p]] += 1.0 / n; if (m->score[p] == best) { seat[p] += 1.0 / first; by[skill[p]] += 1.0 / first; } }
    }
    printf("%s, %d people, %d games: %.0f s on average, %d to %d s%s\n", g->name, n, a, total / a / 60, shortest / 60, longest / 60, endless ? ", SOME NEVER END" : "");
    if (m->endless) { printf("points: %.0f on average, %d to %d\n", points / a, low, high); return 0; }
    if (g->together) { printf("stars 0/1/2/3: %d %d %d %d\n", stars[0], stars[1], stars[2], stars[3]); return 0; }
    printf("wins by seat (%.0f%% is fair):", 100.0 / n);
    for (int p = 0; p < n; p++) printf(" %.0f%%", 100 * seat[p] / a);
    printf("; shared first place in %d games\nwins compared with luck (1.0): beginner %.2f, normal %.2f, good %.2f\n", ties, by[0] / fair[0], by[1] / fair[1], by[2] / fair[2]);
}
