// Jump Rope (together, + endless): two elves swing a long candy-cane rope and everyone stands in one row in the middle.
// A jumps. When the rope sweeps under your feet you must be in the air. Everyone clears it: the count goes up by one.
// Anyone still on the ground trips: the count starts again from 0 and the rope starts slow again.
// - One button, a big forgiving window (in the air at any point but the first and last few frames of a jump).
//   After landing you stand for a moment before the next jump, so jumping all the time doesn't work. The hard part is that up to 10 people must all clear it.
// - The rope turns a little faster with every jump in a row, and is back to slow after a trip.
// - Normal: 100 seconds. Stars for the best count in a row: a third of the goal, two thirds, the goal (the game ends
//   there). The goal is smaller with more people: 20 for 1 or 2, 15 for 3 or 4, 10 for 5 or 6, 8 for 7, 6 for 8 to 10.
// - Someone who trips without having pressed A at all that turn steps aside to rest (a "Zz" over them) and doesn't
//   count until they press A again, so one person who put the handheld down doesn't spoil it for everyone. If nobody is
//   left jumping, the rope trips over everyone as usual.
// - Endless: no clock, hearts: 3, or 4 for 4 to 6 people, 5 for 7 to 10 (a trip costs one). After about 40 in a row
//   the rope is as fast as it gets and the safe moment in the jump gets shorter, until nobody can clear it. Points are the best count in a row.
#include "../park.h"

enum { J = 34, HIGH = 20, EDGE = 3, REST = 8 };                  // a jump: frames in the air, pixels high, the start and end that don't count, frames on the ground before the next one
enum { SLOW = 100, FAST = 44, TIME = 100 * 60, TRIES = 5 };      // frames per turn at first and at most, the normal game's clock, most endless hearts
enum { READY_T = 60, RISE = 60, AGAIN = 30, CHEER = 120 };       // frames: before the first turn, the rope going back up after a trip, still at the top, the end
enum { R_READY, R_TURN, R_OOPS, R_DONE };
enum { TURN = 65536, GROUND = 150, HY = 134, REACH = 20, HAND = 8, HALF = 100 }; // the rope: one turn, where the feet are, the hands' middle, how far it swings, the hands' circle, half its width
typedef struct {
    int32_t phase, t, clock;            // clock: frames played (normal: up to TIME)
    int32_t ang, speed;                 // the rope: 0 at your feet, TURN / 2 at the top. Turning toward you from the top
    int32_t streak, lost, best, goal, tries, hearts, turns, tripped_n, news; // news: frames since a new star or a round number
    int32_t jump[MAXP];                 // frames since the jump began, 0 on the ground, below 0: just landed (so jumping all the time doesn't work)
    int32_t x[MAXP];                    // where they stand, pixels
    uint8_t tripped[MAXP], tried[MAXP], away[MAXP], zero[2]; // tried: pressed A since the rope last came down. away: resting, see the top
} Rope;

static int period(int n) { return n * 7 / 5 >= SLOW - FAST ? FAST : SLOW - n * 7 / 5; }
static int edge(int n) { return EDGE + (n > 40 ? (n - 40) / 4 : 0); } // endless only gets that far: the safe part of a jump shrinks
static int stars_for(const Rope *g, int best) { return best >= g->goal ? 3 : best * 3 >= g->goal * 2 ? 2 : best * 3 >= g->goal ? 1 : 0; }

static void start(void *state, Match *m) {
    Rope *g = state;
    int order[MAXP], n = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) order[n++] = p;
    for (int i = n - 1; i > 0; i--) { int j = rnd(m, i + 1), k = order[i]; order[i] = order[j]; order[j] = k; }
    int gap = n <= 1 ? 0 : n <= 4 ? 30 : 162 / (n - 1);
    for (int i = 0; i < n; i++) g->x[order[i]] = 120 + (2 * i - n + 1) * gap / 2;
    int k = m->players;
    g->goal = k <= 2 ? 20 : k <= 4 ? 15 : k <= 6 ? 10 : k <= 7 ? 8 : 6;
    g->hearts = g->tries = k <= 3 ? 3 : k <= 6 ? 4 : TRIES;
    g->ang = TURN / 2;
    g->news = 999;
}

static void trip(Rope *g, Match *m) {
    g->phase = R_OOPS; g->t = 0; g->lost = g->streak; g->streak = 0; g->speed = 0;
    sfx(m, SFX_MISS, EVERYONE);
    if (m->endless && --g->tries <= 0) { g->phase = R_DONE; sfx(m, SFX_LOSE, EVERYONE); }
}

static void cross(Rope *g, Match *m) { // the rope is at everyone's feet
    int n = 0, active = 0;
    g->turns++;
    for (int p = 0; p < MAXP; p++) active += m->here[p] && !g->away[p];
    for (int p = 0; p < MAXP; p++) {
        g->tripped[p] = m->here[p] && (active ? !g->away[p] : 1) && (g->jump[p] < edge(g->streak) || g->jump[p] > J - edge(g->streak));
        if (g->tripped[p] && !g->tried[p]) g->away[p] = 1; // didn't even try: rest until they press A
        n += g->tripped[p];
        g->tried[p] = 0;
    }
    g->tripped_n = n;
    if (n) {
        for (int p = 0; p < MAXP; p++) if (g->tripped[p]) { g->jump[p] = 0; sfx(m, SFX_HURT, p); }
        trip(g, m);
        return;
    }
    g->streak++;
    int star = stars_for(g, g->streak) > stars_for(g, g->best);
    if (g->streak > g->best) g->best = g->streak;
    if (m->endless) m->points = g->best;
    else m->stars = stars_for(g, g->best);
    if (!m->endless && star) { g->news = 0; sfx(m, SFX_PERFECT, EVERYONE); }
    else if (g->streak % 10 == 0) { g->news = 0; sfx(m, SFX_CHEER, EVERYONE); }
    else sfx(m, g->streak % 5 ? SFX_HOP : SFX_POINT, EVERYONE);
    if (!m->endless && g->best >= g->goal) { g->phase = R_DONE; g->t = 0; g->lost = g->streak; sfx(m, SFX_WIN, EVERYONE); return; }
    g->speed = TURN / period(g->streak);
}

static void step(void *state, Match *m) {
    Rope *g = state;
    if (count_here(m) == 0) { m->over = 1; return; }
    g->t++;
    g->news++;
    if (g->phase == R_DONE) { if (g->t >= CHEER) m->over = 1; return; }
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) { g->jump[p] = 0; g->away[p] = 0; continue; }
        if (g->phase == R_OOPS && g->tripped[p]) continue; // lying in the snow for a moment
        if (g->jump[p] < 0) g->jump[p]++;
        else if (g->jump[p] && ++g->jump[p] > J) g->jump[p] = -REST;
        if (m->pressed[p] & BTN_A) { g->tried[p] = 1; g->away[p] = 0; }
        if (m->pressed[p] & BTN_A && !g->jump[p]) { g->jump[p] = 1; sfx(m, SFX_JUMP, p); }
    }
    if (!m->endless && ++g->clock >= TIME) { if (g->phase != R_OOPS) g->lost = g->streak; g->phase = R_DONE; g->t = 0; sfx(m, SFX_WHISTLE, EVERYONE); return; }
    if (g->phase == R_READY) {
        if (g->t < (g->turns ? AGAIN : READY_T)) return;
        g->phase = R_TURN; g->t = 0;
        g->speed = TURN / period(0);
        sfx(m, SFX_GO, EVERYONE);
    } else if (g->phase == R_OOPS) {
        g->ang = g->t * (TURN / 2) / RISE; // the rope goes back up behind everyone
        if (g->t < RISE) return;
        g->ang = TURN / 2;
        g->phase = R_READY; g->t = 0;
        memset(g->tripped, 0, sizeof g->tripped);
    } else {
        g->ang += g->speed;
        if (g->ang >= TURN) { g->ang -= TURN; cross(g, m); }
    }
}

// ---- drawing
static const char *const elf[] = {
    "......kk....",
    ".....kwwk...",
    "....kGGk....",
    "...kGGGGk...",
    "..kGGGGGGk..",
    ".kRRRRRRRRk.",
    "kTkTTTTTTkTk",
    ".kTTkTTkTTk.",
    "..kTTTTTTk..",
    "..kTTPPTTk..",
    "...kkkkkk...",
    "..kGGGGGGk..",
    ".kGGGGGGGGk.",
    ".kkkkYYkkkk.",
    ".kGGGGGGGGk.",
    "..kGGkkGGk..",
    "..kRRkkRRk..",
    "..kkk..kkk..",
};
static const char *const star_on[] = { "...k...", "..kYk..", "kkkYkkk", "kYYYYYk", ".kYYYk.", ".kYkYk.", ".kk.kk." };
static const char *const star_off[] = { "...k...", "..kek..", "kkkekkk", "keeeeek", ".keeek.", ".kekek.", ".kk.kk." };
static const char *const heart[] = { ".kk.kk.", "kRRkRRk", "kRwRRRk", "kRRRRrk", ".kRRrk.", "..krk..", "...k..." };
static const char *const no_heart[] = { ".kk.kk.", "keekeek", "keeeeek", "keeeeek", ".keeek.", "..kek..", "...k..." };

static void draw_park(int tick) {
    static const uint16_t sky[5] = { RGB(16, 20, 56), RGB(20, 28, 72), RGB(28, 36, 88), RGB(36, 48, 104), RGB(48, 64, 120) };
    for (int i = 0; i < 5; i++) rect(0, i * 22, GW, i == 4 ? 40 : 22, sky[i]);
    for (int i = 0; i < 24; i++) { int x = (i * 73 + 11) % GW, y = (i * 41 + 7) % 84; rect(x, y, 1, 1, (i + tick / 30) % 7 ? RGB(200, 208, 232) : RGB(248, 248, 200)); }
    disc(60, 136, 110, 34, RGB(168, 192, 228));          // snowy hills
    disc(200, 140, 100, 30, RGB(184, 204, 236));
    for (int h = 0; h < 2; h++) {                         // two houses with warm windows
        int x = h ? 176 : 22, y = h ? 98 : 94;
        rect(x, y, 40, 22, RGB(120, 56, 48));
        for (int r = 0; r < 12; r++) rect(x - 4 + r, y - r, 48 - 2 * r, 1, RGB(232, 240, 248));
        rect(x + 6, y + 6, 8, 8, RGB(248, 208, 96)); rect(x + 26, y + 6, 8, 8, RGB(248, 208, 96));
        for (int i = 0; i < 6; i++) disc(x - 2 + i * 9, y + 1, 1, 1, (i + h + tick / 20) % 3 == 0 ? RGB(248, 64, 64) : (i + h + tick / 20) % 3 == 1 ? RGB(80, 224, 96) : RGB(248, 224, 64));
    }
    for (int i = 0; i < 2; i++) { // trees
        int x = i ? 146 : 92, y = 112;
        for (int r = 0; r < 18; r++) rect(x - r / 2 - 1, y - 18 + r, r + 2, 1, RGB(24, 96, 56));
        rect(x - 1, y, 3, 4, RGB(96, 56, 32));
        disc(x, y - 19, 1, 1, RGB(248, 224, 64));
    }
    rect(0, 140, GW, 26, RGB(232, 238, 248));            // the snow they stand on
    rect(0, 140, GW, 1, RGB(200, 214, 236));
    disc(120, GROUND + 3, 112, 6, RGB(210, 220, 238));    // trodden snow
    rect(0, 166, GW, 14, RGB(32, 24, 40));                // your line
}

// The rope from hand to hand, red and white like a candy cane. Its ends follow the hands, its middle swings further
static void draw_rope(const Rope *g) {
    int a = g->ang >> 8, c = icos(a);
    int hand = HY + HAND * c / 256, mid = HY + REACH * c / 256;
    int px = 0, py = 0;
    for (int x = 120 - HALF; x <= 120 + HALF; x += 4) {
        int u = (x - 120) * 256 / HALF, u2 = u * u >> 8, u4 = u2 * u2 >> 8, u8 = u4 * u4 >> 8;
        int y = hand + (mid - hand) * (256 - u8) / 256;
        if (x > 120 - HALF) {
            int col = (x / 8) % 2 ? RGB(232, 40, 48) : RGB(248, 248, 248);
            line(px, py, x, y, col); line(px, py + 1, x, y + 1, col);
        }
        px = x; py = y;
    }
}
static int behind(const Rope *g) { return g->phase == R_OOPS || isin(g->ang >> 8) > 0; }

static void draw_elves(const Rope *g) {
    int a = g->ang >> 8, hand = HY + HAND * icos(a) / 256;
    for (int s = 0; s < 2; s++) {
        int x = s ? 230 : 10, hx = s ? 120 + HALF : 120 - HALF, sx = x + (s ? -4 : 4);
        art(elf, 18, x, GROUND - 9, s);
        line(sx, GROUND - 7, hx, hand, RGB(16, 88, 40)); line(sx, GROUND - 6, hx, hand + 1, RGB(48, 168, 72));
        disc(hx, hand, 2, 2, RGB(208, 152, 88));
    }
}

static int height(int j) { return j > 0 ? 4 * HIGH * j * (J - j) / (J * J) : 0; }

static void draw_people(const Rope *g, const Match *m, int me) {
    for (int p = 0; p < MAXP; p++) if (m->here[p]) disc(g->x[p], GROUND, 7 - height(g->jump[p]) / 5, 2, RGB(176, 190, 216)); // shadows
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int x = g->x[p], h = height(g->jump[p]), won = g->phase == R_DONE && (m->endless ? 0 : m->stars == 3);
        int lying = g->phase == R_OOPS && g->tripped[p];
        int f = lying ? MINI_LYING : won ? MINI_CHEER : h ? MINI_CHEER : MINI_DOWN;
        mini(m, p, f, x, GROUND - 8 - h - (won ? g->t / 8 % 2 * 3 : 0), 0, me);
        if (lying) { disc(x, GROUND - 31, 6, 7, RGB(248, 248, 248)); text_big(x, GROUND - 30, "!", RED, 1); }
        else if (g->away[p]) { int zy = GROUND - (p == me ? 42 : 31); disc(x, zy, 9, 7, RGB(248, 248, 248)); text(x, zy, "Zz", BLUE); } // above your arrow
    }
}

static void draw(const void *state, const Match *m, int me) {
    const Rope *g = state;
    char t[48];
    draw_park(m->tick);
    if (behind(g)) draw_rope(g);
    draw_people(g, m, me);
    if (!behind(g)) draw_rope(g);
    draw_elves(g);
    for (int p = 0; p < MAXP; p++) if (m->here[p]) person_tag(m, p, g->x[p], 159, -1);

    // the count, big
    int count = g->phase == R_OOPS || g->phase == R_DONE ? g->lost : g->streak; // where it ended, until the rope is back up
    snprintf(t, sizeof t, "%d", count);
    text_big(120, 38, t, g->phase == R_OOPS || (g->phase == R_DONE && m->endless) ? RED : YELLOW, 3);
    text(120, 62, count == 1 ? "jump in a row" : "jumps in a row", WHITE);
    snprintf(t, sizeof t, "Best %d", (int)g->best);
    text_at(4, 8, t, WHITE);
    if (m->endless) {
        for (int i = 0; i < g->hearts; i++) art(i < g->tries ? heart : no_heart, 7, GW - 6 - (g->hearts - i) * 10, 9, 0);
    } else {
        for (int i = 0; i < 3; i++) art(i < m->stars ? star_on : star_off, 7, 8 + i * 10, 22, 0);
        snprintf(t, sizeof t, "Goal %d", (int)g->goal);
        text_at(40, 22, t, WHITE);
        int left = (TIME - g->clock + 59) / 60;
        snprintf(t, sizeof t, "%d:%02d", left / 60, left % 60);
        text_at(GW - 4 - text_width(t), 8, t, left <= 10 ? RED : WHITE);
    }

    // news in the middle of the sky
    if (g->phase == R_OOPS && g->t < RISE) {
        int who = -1;
        for (int p = 0; p < MAXP; p++) if (g->tripped[p]) who = p;
        if (me >= 0 && me < MAXP && g->tripped[me]) snprintf(t, sizeof t, "Oops! You tripped");
        else if (g->tripped_n == 1 && who >= 0) snprintf(t, sizeof t, "Oops! %s tripped", names[m->who[who]]);
        else snprintf(t, sizeof t, "Oops! %d tripped", (int)g->tripped_n);
        int w = (text_width(t) + 24 + 7) / 8 * 8;
        box(120 - w / 2, 76, w, 24);
        text(120, 88, t, DARK);
    } else if (g->phase == R_READY) {
        box(80, 76, 80, 24);
        text(120, 88, g->turns ? "Again!" : "Ready...", DARK);
    } else if (g->phase == R_DONE) {
        const char *say = m->endless ? "That's it!" : m->stars == 3 ? "You did it!" : "Time's up!";
        box(64, 76, 112, 24);
        text(120, 88, say, DARK);
    } else if (g->news < 60) {
        snprintf(t, sizeof t, !m->endless && stars_for(g, g->streak) > stars_for(g, g->streak - 1) ? "A star!" : "%d in a row!", (int)g->streak);
        text(120, 84, t, GREEN);
    }

    // your own line at the bottom
    if (me < 0 || me >= MAXP || !m->here[me]) return;
    const char *say = "A: Jump when it comes down";
    if (g->phase == R_OOPS && g->tripped[me]) say = "You tripped! Shake it off";
    else if (g->away[me]) say = "Resting. A: Jump back in";
    else if (g->phase == R_OOPS) say = "The count starts over";
    else if (g->phase == R_DONE) say = "";
    else if (m->endless && g->tries == 1) say = "Last try! A: Jump";
    text(120, 173, say, WHITE);
}

static void icon(int x, int y, int tick) { // three people jump a turning rope
    rect(x, y, 48, 22, RGB(28, 36, 88));
    rect(x, y + 22, 48, 10, RGB(232, 238, 248));
    int a = tick * 4 & 255, c = icos(a), hand = y + 17 + 3 * c / 256, mid = y + 17 + 12 * c / 256, front = isin(a) <= 0;
    int px = 0, py = 0;
    static const uint16_t col[3] = { RGB(232, 48, 64), RGB(48, 120, 232), RGB(64, 184, 88) };
    for (int pass = 0; pass < 2; pass++) {
        if (pass == front)
            for (int i = 0; i <= 10; i++) {
                int u = (i - 5) * 256 / 5, u2 = u * u >> 8, u4 = u2 * u2 >> 8;
                int xx = x + 4 + i * 4, yy = hand + (mid - hand) * (256 - u4) / 256;
                if (i) line(px, py, xx, yy, i % 2 ? RGB(232, 40, 48) : RGB(248, 248, 248));
                px = xx; py = yy;
            }
        if (pass == 0)
            for (int k = 0; k < 3; k++) {
                int up = c < -80 ? 0 : (c + 80) / 40, bx = x + 14 + k * 10, by = y + 25 - up;
                rect(bx - 2, by - 7, 5, 6, col[k]);
                disc(bx, by - 10, 2, 2, RGB(248, 208, 160));
            }
    }
    rect(x + 1, y + 13, 3, 10, RGB(48, 168, 72)); rect(x + 44, y + 13, 3, 10, RGB(48, 168, 72)); // the elves
    rect(x + 1, y + 11, 3, 2, RGB(232, 48, 48)); rect(x + 44, y + 11, 3, 2, RGB(232, 48, 48));
}

// A CPU (and the how-to's people) jumps when the rope is about halfway down: a little early or late, and now and then
// it loses the beat and jumps much too early or not at all. That gets likelier as the count grows. Rare at first, so a
// row of 10 CPUs usually reaches the goal and the people are what decides it.
static int luck(uint32_t seed, int a, int b, int n) { uint32_t h = (seed ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
static int jump_at(const Rope *g, int when) { // A for the two frames when the rope is "when" frames from the feet
    if (g->phase != R_TURN || !g->speed) return 0;
    int left = (TURN - g->ang + g->speed - 1) / g->speed;
    return left == when || left == when - 1 ? BTN_A : 0;
}
static int cpu(const void *state, const Match *m, int p) {
    const Rope *g = state;
    uint32_t s = m->seed + g->turns * 7919u;
    int when = J / 2 + luck(s, p, 1, 9) + luck(s, p, 2, 9) - 8; // 9 to 25 frames before: always fine
    int slip = g->streak * 5 > 235 ? 15 : 250 - g->streak * 5; // one jump in 250 goes wrong at first, one in 15 after about 47
    if (!luck(s, p, 3, slip)) when = luck(s, p, 4, 2) ? J + 4 : 1;
    return jump_at(g, when);
}
// Everyone jumps well. On the second line ("Everyone must clear it!") person 3 jumps too late once
static int demo(const void *state, const Match *m, int p, int line) {
    const Rope *g = state;
    (void)m;
    if (line == 1 && p == 3 && g->streak >= 1) return jump_at(g, 1);
    return jump_at(g, J / 2 + (p & 3) * 2 - 3);
}

static const Endless forever = { "How many jumps in a row?", { "A: Jump when it comes down", "A trip starts the count over", "Out of hearts: it ends!" }, "jumps", 1, 0 };
const GameDef game_jumprope = { "Jump Rope", "Jump the rope together!", { "A: Jump when it comes down", "Everyone must clear it!", "It speeds up as you count" },
                                10, 1, SONG_PARTY, GAME(Rope), start, step, draw, TEAMS_NO, icon, demo, cpu, .endless = &forever, .unused = BTN_B };
