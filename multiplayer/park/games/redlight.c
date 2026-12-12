// Red Light, Santa: sneak to the presents while Santa looks away. Hold RIGHT or A to sneak; let go and you stop (a tiny skid, shown
// with a puff, that never counts). Before Santa looks he always warns you: the lights and the yard go yellow, his head turns, and a
// bar shows how long until he looks. The warning is sometimes long, sometimes very short (0.3 to 1.2 s), he looks for a random time,
// and now and then he fakes it: he starts to turn, then turns back ("Ho ho!"). When he has turned there is still half a second of
// grace. After that, whoever
// still holds RIGHT or A and moves gets a snowball and slides back a quarter of the way they came. Ringing the bell (B, once a game)
// makes Santa turn round, with the same warning; it never moves you, so it never gets you caught. First at the presents wins.
// It ends when three are there (or all but one), after 75 seconds, or 30 seconds after the first one arrived. Ranking: arrival, then distance.
// In teams (0142, .add_up): reaching the presents is points for your team (N people: 1st N, 2nd N-1, 3rd N-2; not there when it ends: 0), and
// the team with the most points wins. It ends when one whole team is there (everyone on it who is still here, 0143), or when the time runs out
// (75 seconds; no 30-second cut after the first one, 0143), not after three. The room evens the teams with CPUs. Everyone
// wears the team's color, and the team points show at the top right instead of the three presents. A CPU only rings its bell when the other team
// is close to being all there: its last one still on the way is far ahead of my team's last one.
#include "../park.h"

enum { LEFT_X = 14, FIELD = 164 * ONE, PRESENT_X = 192, SANTA_X = 221, SANTA_Y = 124, // the yard; Santa's feet
       LIMIT = 75 * 60, AFTER_FIRST = 30 * 60, END = 80,
       WARN = 18, WARN_MORE = 55, GRACE = 30,   // frames: the yellow warning before he looks (18 to 72); after he looks, before moving counts
       STARE = 45, STARE_MORE = 130, FAKE = 4,  // he looks 45 to 174 frames; one turn in FAKE is a fake (never two in a row, never after the bell)
       TIE = 1,                                 // arrivals this close share a place
       HURT = 84, FLY = 12, SPEED = 46, SKID = 5, QUIET = 30, METRES = 40 }; // frames: from the throw until you can walk again, the
                                                // snowball's flight; speed, and how fast you stop (9 frames, under a pixel: never caught);
                                                // QUIET: how long after he turns away before a bell works (longer with many people, or it rings all the time)
enum { AWAY, RUNG, TURN, LOOK };
typedef struct {
    int32_t phase, t, length;
    int32_t deadline, arrived, done;            // done: frames since the race was decided
    int32_t lane[MAXP], x[MAXP], speed[MAXP];   // lane counts from 0; x is how far they are
    int32_t hurt[MAXP], slide[MAXP];            // counts down; how far they still slide back
    int32_t place[MAXP], since[MAXP], hop[MAXP]; // place 1, 2, 3: has a present; since: when
    int32_t lastplace, lasttick;                // the newest place given, and when
    int32_t rang[MAXP];                         // when they rang their bell (+1), 0: they still have it
    int32_t pace[MAXP];                         // CPUs only: how slow to set off this game (some games a CPU is quick, some slow)
    int32_t fake, faked;                        // this turn is a fake; the last turn was one (until he really looks)
    uint8_t hits[MAXP];                         // snowballs each one got, for the results page (0140; only counted)
} Yard;

static int luck(uint32_t seed, int a, int b, int n) { uint32_t h = (seed ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
enum { OFF = 3, PACE = 16, CARELESS = 35 }; // CPU: frames before it sets off, plus up to PACE more for the whole game; % of warnings it misses
static void phase(Yard *g, int phase, int length) { g->phase = phase; g->length = length; g->t = 0; }

static void start(void *state, Match *m) {
    Yard *g = state;
    for (int p = 0, n = 0; p < MAXP; p++) if (m->here[p]) { g->lane[p] = n++; g->pace[p] = luck(m->seed, p, 11, PACE); }
    g->deadline = LIMIT;
    phase(g, AWAY, 150 + rnd(m, 80));
}

static void santa(Yard *g, Match *m) {
    if (++g->t < g->length) return;
    if (g->phase == AWAY || g->phase == RUNG) {
        int rung = g->phase == RUNG;
        phase(g, TURN, WARN + rnd(m, WARN_MORE));
        g->fake = !rung && !g->faked && !rnd(m, FAKE);
        sfx(m, SFX_GLINT, EVERYONE);           // high, so a small speaker can play it
    } else if (g->phase == TURN && g->fake) {  // he doesn't look after all
        g->fake = 0; g->faked = 1;
        phase(g, AWAY, 50 + rnd(m, 80));
        sfx(m, SFX_HOP, EVERYONE);
    } else if (g->phase == TURN) { g->faked = 0; phase(g, LOOK, STARE + rnd(m, STARE_MORE)); sfx(m, SFX_WHISTLE, EVERYONE); }
    else { phase(g, AWAY, rnd(m, 5) ? 60 + rnd(m, 110) : 30); // now and then he looks again soon (still with the warning)
           sfx(m, SFX_HOP, EVERYONE); }
}

static int bell_works(const Yard *g, const Match *m) { // not before he really had his back to you, and not while all are still at the start
    return !g->done && g->phase == AWAY && g->t >= QUIET + 4 * m->players && m->tick >= 120;
}
static int watching(const Yard *g) { return g->phase == LOOK && g->t >= GRACE && !g->done; } // now moving counts

static void step(void *state, Match *m) {
    Yard *g = state;
    if (!g->done) santa(g, m);
    int before = g->arrived, waiting = 0, thrown = 0, ring = 0, quiet = bell_works(g, m), in = 0, out = 0; // in, out: a bit per team with someone there, on the way
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        if (g->hop[p]) g->hop[p]--;
        if (m->pressed[p] & BTN_B && !g->rang[p]) { // only rings: B never moves you
            if (quiet && !ring) { g->rang[p] = m->tick + 1; ring = 1; } // too early, or somebody else just rang: nothing happens (no sound), keep it for later
        }
        if (g->place[p]) {                      // there already: A hops for joy
            if (m->pressed[p] & BTN_A && !g->hop[p]) { g->hop[p] = 20; sfx(m, SFX_JUMP, p); }
            continue;
        }
        if (g->hurt[p]) {
            if (g->hurt[p] > 1 || g->phase != LOOK || g->done) g->hurt[p]--; // stays down until Santa turns away
            if (g->hurt[p] == HURT - FLY) g->slide[p] = g->x[p] / 4; // the leaders lose the most, a beginner isn't stuck at the start
            if (g->hurt[p] == HURT - FLY - p / 4) sfx(m, SFX_SNOWED, p); // not all in one frame: there is room for 8 sounds
            if (g->done) g->slide[p] = 0;       // the race is over: nobody loses a place now
            int back = g->slide[p] < 2 * ONE ? g->slide[p] : 2 * ONE;
            g->slide[p] -= back;
            g->x[p] = g->x[p] > back ? g->x[p] - back : 0;
            g->speed[p] = 0;
        } else if (g->done) g->speed[p] = 0;
        else {
            int go = m->held[p] & (BTN_RIGHT | BTN_A), v = g->speed[p], was = g->x[p];
            v = go ? (v + 8 < SPEED ? v + 8 : SPEED) : v > SKID ? v - SKID : 0;
            g->speed[p] = v;
            g->x[p] += v;
            if (go && g->x[p] != was && watching(g)) { g->hurt[p] = HURT; g->speed[p] = 0; thrown = 1; if (g->hits[p] < 255) g->hits[p]++; } // only a real step while holding
            else if (g->x[p] >= FIELD) {
                g->x[p] = FIELD;
                if (g->arrived && m->tick - g->lasttick <= TIE) g->place[p] = g->lastplace; // close together: shared place, whatever the seat
                else g->place[p] = g->lastplace = g->arrived + 1, g->lasttick = m->tick;
                g->since[p] = m->tick;
                g->arrived++;
                sfx(m, SFX_CHEER, p);
            }
        }
        if (!g->place[p]) waiting++;
        if (m->teams) m->own[p] = place_points(m, g->place[p]); // teams (0142): reaching the presents is points for your team; not there: 0
        else m->score[p] = g->place[p] ? 100000 - g->place[p] * 1000 : g->x[p] / ONE;
    }
    team_sum(m);
    for (int p = 0; p < MAXP; p++) if (m->teams && m->here[p]) { if (g->place[p]) in |= 1 << (m->team[p] & 1); else out |= 1 << (m->team[p] & 1); } // teams: bits per team
    if (ring) { phase(g, RUNG, 8); sfx(m, SFX_KEY, EVERYONE); }
    if (thrown) sfx(m, SFX_WHOOSH, EVERYONE);
    if (g->arrived > before) {
        sfx(m, before ? SFX_POINT : SFX_RECORD, EVERYONE);
        if (!before && !m->teams && m->tick + AFTER_FIRST < g->deadline) g->deadline = m->tick + AFTER_FIRST;
    }
    if (g->done) { if (++g->done > END) m->over = 1; }
    else if (m->teams ? (in & ~out) || !waiting || m->tick >= g->deadline : g->arrived >= 3 || waiting <= (m->players > 1) || m->tick >= g->deadline) g->done = 1; // teams (0143): a whole team is there
    else if (g->deadline - m->tick <= 300 && (g->deadline - m->tick) % 60 == 0) sfx(m, SFX_COUNTDOWN, EVERYONE);
}

// ---- Santa
#define HAT \
    "..........kkkkk.........", \
    "........kkRRRRRkk.......", \
    ".......kRRRRRRRRRkk.....", \
    "......kRRRRRRRRRRRRk....", \
    ".....kRRRRRRRRRRrrRRkk..", \
    ".....kRRRRRRRRRrrkkrkwk.", \
    "....kRRRRRRRRRRRrk.kwwwk", \
    "...kkkkkkkkkkkkkkkkkwwSk", \
    "..kwwwwwwwwwwwwwwwwwkkk.", \
    "..kwwwwwwwwwwwwwwwwwk...", \
    "..kkSSSSSSSSSSSSSSSkk..."
static const char *const head_front[24] = { HAT,
    "..kTkkkTTTTTTTTTkkkTk...",
    "..kTTTkkkTTTTTkkkTTTk...",
    "..kTTYYYkTTTTTkYYYTTk...",
    "..kTTYRYYTTTTTYYRYTTk...",
    "..kwTTTTTTPRPTTTTTTwk...",
    "..kwwwwwwwRRRwwwwwwwk...",
    "..kwwwwwwwwwwwwwwwwwk...",
    "..kwwwwwwkkkkkwwwwwwk...",
    "...kwwwwkwwwwwkwwwwk....",
    "...kSwwwwwwwwwwwwwSk....",
    "....kSwwwwwwwwwwwSk.....",
    ".....kkSSwwwwwSSkk......",
    ".......kkkkkkkkk........" };
static const char *const head_side[24] = { HAT,
    "..kTTTTTTTTTwwwwwwwSk...",
    "..kTkkTTTTTTwwwwwwwSk...",
    "..kTkkTTTTTTwwwwwwwSk...",
    ".kRTTTTTTTTTwwwwwwwSk...",
    "kRRRTTTPPTTwwwwwwwwSk...",
    "kRRwwwwwTTTwwwwwwwwSk...",
    ".kwwwwwwwwwwwwwwwwSk....",
    "kwwwwwwwwwwwwwwwwwSk....",
    "kwwwwwwwwwwwwwwwSSk.....",
    "kSwwwwwwwwwwSSkkkk......",
    ".kSwwwwwwwSSkk..........",
    "..kkSSSSSkk.............",
    "....kkkkk..............." };
static const char *const head_back[24] = { HAT,
    "..kSwwwwwwwwwwwwwwwSk...",
    "..kSwwwwwwwwwwwwwwwSk...",
    "..kSwwwSwwwwwwwSwwwSk...",
    "..kSwwwSwwwSwwwSwwwSk...",
    "..kSwwwSwwwSwwwSwwwSk...",
    "...kSwwSwwwSwwwSwwSk....",
    "...kSSwwSwwSwwSwwSSk....",
    "....kSSwSwSSSwSwSSk.....",
    ".....kkSSSkkkSSSkk......",
    ".......kkk...kkk........",
    "........................",
    "........................",
    "........................" };

static const char *const bell[10] = {
    "....kk....",
    "...kYYk...",
    "..kYwYyk..",
    "..kYwYyk..",
    "..kYwYyk..",
    ".kYwYYyyk.",
    "kYYYYYyyyk",
    "kkkkkkkkkk",
    "...kOOk...",
    "....kk...." };

static const char *const pointer[9] = { // you, from the left: with many people an arrow over your head would be on somebody else
    "kk......",
    "kYkk....",
    "kYYYkk..",
    "kYYYYYkk",
    "kYYYYYYk",
    "kYYYYYkk",
    "kyyykk..",
    "kykk....",
    "kk......" };

static void draw_santa(const Yard *g, int throwing) {
    int x = SANTA_X, y = SANTA_Y, look = g->phase == LOOK, turn = g->phase == TURN, black = RGB(24, 16, 32);
    int red = RGB(216, 40, 48), dark = RGB(152, 24, 48), white = RGB(248, 248, 248), pale = RGB(184, 208, 240);
    if (look && g->t < 12) x += g->t / 2 % 2 * 2 - 1;
    int up = g->phase == AWAY && g->t < 12 ? 2 : 0; // a small hop when he turns back
    disc(x, y, 18, 4, pale);
    y -= up;
    for (int s = -1; s <= 1; s += 2) { disc(x + s * 7, y - 2, 7, 4, black); rect(x + s * 7 - 3, y - 3, 5, 1, RGB(88, 80, 104)); }
    disc(x, y - 15, 16, 13, black); disc(x, y - 15, 15, 12, dark); disc(x - 1, y - 16, 13, 11, red);
    rect(x - 14, y - 8, 29, 5, black); rect(x - 13, y - 7, 27, 3, white); rect(x - 13, y - 5, 27, 1, pale);
    rect(x - 15, y - 15, 31, 4, black);
    if (look) { rect(x - 1, y - 23, 3, 16, white); rect(x - 4, y - 16, 9, 6, RGB(248, 200, 48)); rect(x - 2, y - 14, 5, 2, black); }
    if (turn) { rect(x - 13, y - 16, 5, 6, RGB(248, 200, 48)); rect(x - 12, y - 14, 3, 2, black); }
    for (int s = -1; s <= 1; s += 2) {              // arms; the left one throws
        int raised = s < 0 && throwing, ay = raised ? y - 26 : y - 18, hx = x + s * (raised ? 19 : 15), hy = raised ? y - 32 : y - 11;
        disc(x + s * 14, ay, 5, 6, black); disc(x + s * 14, ay, 4, 5, red);
        disc(hx, hy, 4, 4, black); disc(hx, hy, 3, 3, RGB(40, 136, 72)); rect(hx - 3, hy + (raised ? 3 : -4), 7, 2, white);
    }
    int wiggle = g->phase == RUNG ? (g->t / 4 % 2 * 2 - 1) : 0;
    art(look ? head_front : turn ? head_side : head_back, 24, x + wiggle, y - 35, 0);
    if (look) {                                     // glowing eyes and a "!"
        for (int s = -1; s <= 1; s += 2) shade(x - 1 + s * 6 - 4, y - 36, 9, 6, RGB(255, 240, 64), 3 + g->t / 4 % 3 * 3);
        text_big(x, y - 63 - (g->t < 8 ? 8 - g->t : 0), "!", RED, 2);
    } else if (turn || g->phase == RUNG) text_big(x, y - 63, "?", BLUE, 2);
    else if (g->faked && g->t < 45) text(x - 3, y - 64, "Ho ho!", RED); // he fooled you
    else if (g->t / 40 % 2 && g->length - g->t > 10) text(x - 1, y - 58, "la la", BLUE); // he sings to himself
}

static void draw(const void *state, const Match *m, int me) {
    const Yard *g = state;
    int look = g->phase == LOOK && !g->done, warn = (g->phase == TURN || g->phase == RUNG) && !g->done, throwing = 0, ringer = -1;
    int n = m->players, gap = n > 1 ? clampi(126 / (n - 1), 14, 30) : 0, top = 104 - gap * (n - 1) / 2;
    int blue = RGB(184, 208, 240);
    char t[24];
    // the yard
    backdrop(&art_night, 0, 0);
    for (int i = 0; i < 9; i++) sprite(&art_obstacles, i % 2, i * 30, 27 - i % 3, 0);
    rect(0, 36, GW, GH - 36, RGB(232, 240, 248));
    for (int i = 0; i < 9; i++) { disc(i * 30, 38, 18, 4, RGB(232, 240, 248)); disc(i * 47 % 230 + 8, 48 + i * 37 % 124, 9, 2, RGB(216, 228, 246)); }
    if (look) shade(0, 36, GW, GH - 36, RGB(248, 64, 64), g->t < 8 ? 12 - g->t / 2 : 8);
    if (warn) shade(0, 36, GW, GH - 36, RGB(255, 200, 24), g->phase != RUNG && g->t < 6 ? 14 : 9); // you look at your own person, not at Santa
    for (int y = 40; y < GH; y += 6) { rect(LEFT_X + 10, y, 1, 3, RGB(120, 152, 208)); rect(PRESENT_X - 11, y, 2, 3, RGB(216, 40, 48)); } // start, finish
    // a string of lights in Santa's mood
    int bulb = look ? RGB(255, 56, 56) : warn ? RGB(255, 216, 48) : RGB(72, 232, 96);
    for (int i = 0, last = 17; i <= 240; i += 6) {
        int y = 17 + isin(i % 48 * 128 / 48) * 5 / 256;
        if (i) line(i - 6, last, i, y, RGB(16, 40, 40));
        last = y;
        if (i % 12 == 6) { disc(i, y + 2, 2, 2, RGB(24, 16, 32)); rect(i - 1, y + 1, 3, 3, bulb); rect(i - 1, y + 1, 1, 1, 0xFFFF); }
    }
    // the rest of the pile, and Santa
    for (int i = 0; i < 6; i++) sprite(&art_present, (i + 1) % 3, 212 + i % 2 * 15, 142 + i / 2 * 11 + i % 2 * 3, 0);
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->hurt[p] > HURT - FLY) throwing = 1;
    draw_santa(g, throwing);
    int tight = gap < 25, tall = gap < 17 ? 7 : 8;
    // everyone in their lane, from back to front (lanes follow the seats)
    if (me >= 0 && m->here[me]) shade(0, top + g->lane[me] * gap + 2, PRESENT_X - 11, 8, RGB(255, 224, 96), 14);
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int y = top + g->lane[p] * gap, x = LEFT_X + g->x[p] / ONE, flying = g->hurt[p] - (HURT - FLY), f = MINI_SIDE;
        for (int i = LEFT_X - 4; i < x - 6; i += 5) rect(i, y + 6 + i / 5 % 2 * 2, 2, 1, RGB(128, 160, 216)); // footprints
        if (g->place[p]) {
            int age = m->tick - g->since[p], hop = g->hop[p] ? isin((20 - g->hop[p]) * 128 / 20) * 9 / 256 : age < 60 ? isin(age % 20 * 128 / 20) * 5 / 256 : 0;
            mini(m, p, MINI_CHEER, x, y - hop, 0, -1);
            sprite(&art_present, g->lane[p] % 3, x + 11, y - hop, 0);
            snprintf(t, sizeof t, "%d", g->place[p]); // a badge: red digits vanish on a red ring. Here, so that people in front of it stay in front
            disc(x - 17, y, 6, tall, RGB(24, 16, 32)); disc(x - 17, y, 5, tall - 1, RGB(248, 248, 248));
            text(x - 17, y, t, RED);
            continue;
        }
        if (!g->done || !g->arrived) sprite(&art_present, g->lane[p] % 3, PRESENT_X, y, 0); // at the end only the winners have one
        if (flying <= 0 && g->hurt[p]) f = g->hurt[p] < 22 ? MINI_HIT : MINI_LYING;
        else if (g->speed[p]) f += walk_frame(m->tick * 2);
        mini(m, p, f, x, y, 0, tight ? -1 : me);
        if (p == me && tight) art(pointer, 9, x + (x < 36 ? 17 : -17) + (m->tick / 16 & 1), y, x < 36);
        int skid = g->speed[p] && !(m->held[p] & (BTN_RIGHT | BTN_A)) && !g->done; // let go: a short skid, with a puff in front
        if (skid || (g->speed[p] == SPEED && m->tick / 6 % 2)) sprite(&art_puff, m->tick / 4 % 3, x + (skid ? 9 : -9), y + 6, 0);
        if (g->slide[p] && x > LEFT_X) { sprite(&art_puff, m->tick / 4 % 3, x - 9, y + 5, 0); rect(x + 6, y + 7, 14, 1, blue); }
    }
    // snowballs and words on top of everyone
    for (int p = 0; p < MAXP; p++) {
        int y = top + g->lane[p] * gap, x = LEFT_X + g->x[p] / ONE;
        int rings = m->here[p] && g->rang[p] && m->tick + 1 - g->rang[p] < 90, side = x < 36 ? 1 : -1; // next to them: pointer, bell, words, never on top of each other
        int at = g->place[p] ? 31 : p == me && tight ? 30 : 17, word = rings ? at + 31 : at > 17 ? at + 16 : 40;
        if (rings) {                            // who rang? A bell shakes next to them, not over the presents
            int age = m->tick + 1 - g->rang[p];
            if (age < 50) ringer = p;
            art(bell, 10, x + side * at + (age < 50 ? age / 3 % 2 * 4 - 2 : 0), y - 1, 0);
        }
        if (p == me && m->here[p] && g->place[p]) text(x - (rings ? 51 : 38), y, "YOU", DARK);
        if (!m->here[p] || !g->hurt[p]) continue;
        int k = HURT - g->hurt[p], hx = SANTA_X - 19, hy = SANTA_Y - 34;
        if (k < FLY) sprite(&art_fx, 3, hx + (x - hx) * k / FLY, hy + (y - 2 - hy) * k / FLY - isin(k * 128 / FLY) * 10 / 256, 0);
        else if (k < FLY + 15) sprite(&art_splat, (k - FLY) / 5, x, y - 3, 0);
        if (p == me && k >= FLY && k < 60) text(x < 110 ? x + (side > 0 ? word : 40) : x - word, y, "Caught!", DARK); // in your own lane
    }
    // the top line: time, what to do, presents taken
    int left = clampi((g->deadline - m->tick + 59) / 60, 0, 99);
    snprintf(t, sizeof t, "%d", left);
    if (!g->done) text_at(5, 8, t, left <= 10 ? RED : WHITE);
    if (me >= 0 && m->here[me] && !g->rang[me] && !g->done) { // you still have your bell. Dark: it doesn't work now
        art(bell, 10, 34, 8, 0); text_at(42, 8, "B", YELLOW);
        if (!bell_works(g, m)) shade(28, 1, 24, 15, RGB(16, 24, 72), 22);
    }
    if (warn && ringer >= 0) { snprintf(t, sizeof t, "%s rang!", names[m->who[ringer]]); text(120, 8, t, YELLOW); }
    else if (!g->done) text(120, 8, look ? "FREEZE!" : warn ? "Stop!" : "Sneak!", look ? RED : warn ? YELLOW : GREEN);
    else text(120, 8, g->arrived ? "Merry Christmas!" : "Time's up!", YELLOW);
    if (warn) {                                 // how long until he looks: the bar runs out
        int all = g->phase == RUNG ? 1 : g->length, gone = g->phase == RUNG ? 0 : g->t, w = 58 * (all - gone) / all;
        rect(90, 17, 62, 7, RGB(24, 16, 32)); rect(92, 19, w, 3, RGB(255, 216, 48));
    }
    int goal = n > 3 ? 3 : n > 1 ? n - 1 : 1;
    if (m->teams) { // the teams' points so far, a red and a blue box with the numbers, ending at the right edge
        int total[2] = { 0, 0 }, x = GW - 3;
        for (int p = 0; p < MAXP; p++) total[m->team[p] & 1] = m->score[p]; // team_sum() gave every seat its team's points
        for (int b = 1; b >= 0; b--) {
            snprintf(t, sizeof t, "%d", total[b]);
            int w = text_width(t) + 8;
            x -= w;
            rect(x - 1, 0, w + 2, 16, RGB(24, 16, 32)); rect(x, 1, w, 14, b ? RGB(56, 112, 232) : RGB(224, 56, 56)); text(x + w / 2, 8, t, WHITE);
            if (b) { x -= 12; text(x + 5, 8, "-", WHITE); }
        }
        goal = 0;
    }
    for (int i = 0; i < goal; i++) {
        if (i < g->arrived) sprite(&art_present, i, 230 - (goal - 1 - i) * 15, 8, 0);
        else sprite_flat(&art_present, i, 230 - (goal - 1 - i) * 15, 8, 0, RGB(72, 80, 128));
    }
}

static void icon(int x, int y, int tick) { // green: his back, and somebody sneaks. Red: he looks, and they stand still
    int t = tick % 130, look = t >= 75, turn = t >= 62 && !look;
    rect(x, y, 48, 32, look ? RGB(232, 40, 56) : turn ? RGB(248, 192, 40) : RGB(48, 168, 80));
    rect(x, y + 25, 48, 7, RGB(240, 248, 255));
    art(look ? head_front : turn ? head_side : head_back, 24, x + 34 + (look && t < 85 ? t / 2 % 2 : 0), y + 17, 0);
    sprite(&art_mini[BILLY], MINI_SIDE + (look || turn ? 1 : walk_frame(tick)), x + 9 + (t < 62 ? t / 12 : 5), y + 21, 0);
    if (look) { rect(x + 13, y + 3, 3, 6, 0xFFFF); rect(x + 13, y + 10, 3, 2, 0xFFFF); }
}

// Seat 0 is the one to look at: it sneaks, stops as soon as the warning comes, and rings on line 2. Seat 1 is careless on line 2
// and gets a snowball. Seat 2 rings before line 2, so that Santa has his back to you when line 2 comes
static int demo(const void *state, const Match *m, int p, int line) {
    const Yard *g = state;
    int b = 0;
    if (g->place[p]) return m->tick % 40 < 8 ? BTN_A : 0;
    if (line == 2 && !p && bell_works(g, m) && !g->rang[0]) b = BTN_B;
    if (p == 2 && line >= 0 && line < 2 && m->tick >= 260 && bell_works(g, m) && !g->rang[0] && !g->rang[2]) b = BTN_B;
    if (g->hurt[p]) return b;
    if (p == 1 && line == 2 && g->phase != AWAY) return b | BTN_A; // doesn't look: caught
    if (g->phase != AWAY) return b;                                // the warning: let go
    if (g->t < 10 + p * 6) return b;
    if (!p && line == 2) return b;                                 // stands still and rings
    return b | (p % 2 ? BTN_A : BTN_RIGHT);
}

// A CPU is a so-so sneaker: each game it has its own pace (some games quick to set off, some slow), it stops now and then to look,
// and it stops a moment after the warning, sometimes too late for a short one. About one warning in three it doesn't look (more just
// after a fake-out: it thinks he's faking again), and then it is caught a bit more than half the time (0132: caught more often, about
// twice a game; it sets off a little quicker to make up for it, so a casual player still beats one about half the time). It rings its bell only now and then, when someone is far ahead
// (in teams: when the other team's last one on the way is far ahead of its own team's last one, 0143).
// Its form (0144), on top of its pace: it misses a warning an eighth less or more often a step, and stops a bit sooner or later after one
static int cpu(const void *state, const Match *m, int p) {
    const Yard *g = state;
    uint32_t now = m->seed; // a new one whenever Santa does something, so every time they decide again
    int lead = 0, mine = g->x[p], b = 0, go = m->held[p] & (BTN_RIGHT | BTN_A);
    if (g->done) return 0;
    if (g->place[p]) return m->tick - g->since[p] > 20 && (m->tick - g->since[p]) % (50 + p * 7) < 7 ? BTN_A : 0; // hops for joy
    if (m->teams) { // teams (0143): the race is to get the whole team there, so it is the last one on the way of each team that counts
        int last[2] = { FIELD, FIELD };
        for (int q = 0; q < MAXP; q++) if (m->here[q] && !g->place[q] && g->x[q] < last[m->team[q] & 1]) last[m->team[q] & 1] = g->x[q];
        lead = last[!(m->team[p] & 1)]; mine = last[m->team[p] & 1];
        if (lead >= FIELD) lead = 0; // nobody of theirs on the way (they can't be all there: then it's over)
    } else for (int q = 0; q < MAXP; q++) if (q != p && m->here[q] && !g->place[q] && g->x[q] > lead) lead = g->x[q];
    if (!g->rang[p] && lead > FIELD / 2 && lead > mine + 24 * ONE && bell_works(g, m) && luck(now, p, 3, 10) < 2) {
        int t = g->t - QUIET - 4 * m->players - luck(now, p, 2, 60);
        if (t >= 0 && t < 7) b = BTN_B;
    }
    if (g->hurt[p]) return b;
    if (g->phase == AWAY) {
        int off = OFF + g->pace[p] + luck(now, p, 4, 14), rest = luck(now, p, 5, 10) < 2 ? off + 30 + luck(now, p, 6, 50) : 1 << 20; // sets off late; sometimes stops to look
        if (g->t < off || (g->t >= rest && g->t < rest + 20 + luck(now, p, 7, 20))) return b;
        return b | BTN_RIGHT;
    }
    if (g->phase == LOOK) return g->t < GRACE - 10 + luck(now, p, 10, 24) ? b | go : b; // still going: it didn't look, caught or just in time
    int form = cpu_form(m, p);
    if (g->phase == TURN && luck(now, p, 8, 100) < (g->faked ? 2 * CARELESS : CARELESS) * (8 - form) / 8) return b | go;
    return g->t < 14 - form * 3 + luck(now, p, 9, 30) ? b | go : b; // the warning: it lets go a moment later
}

static int result(const void *state, const Match *m, int p, char *t, int size) { // the winner's time, the others' gap to it, or how far to go
    const Yard *g = state;
    int best = 0;
    for (int q = 0; q < MAXP; q++) if (g->place[q] && (!best || g->since[q] < best)) best = g->since[q];
    if (g->place[p]) {
        int gap = g->since[p] - best, cs = (gap ? gap : g->since[p]) * 100 / 60;
        snprintf(t, size, "%s%d.%02d s", gap ? "+" : "", cs / 100, cs % 100);
    } else snprintf(t, size, "%d m to go", (int)(((int64_t)(FIELD - g->x[p]) * METRES + FIELD - 1) / FIELD));
    (void)m;
    return 1;
}

// Records (0140): the frame you reached the presents, smaller is better (the time the results page shows for the winner)
static int arrival(const void *state, const Match *m, int p) { const Yard *g = state; (void)m; return g->place[p] ? g->since[p] : 0; }
// The results page's fun line: who got the most snowballs, or nobody got one
static int fun(const void *state, const Match *m, char *t, int size) {
    const Yard *g = state;
    int best = -1, most = 0, tie = 0;
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        if (g->hits[p] > most) { most = g->hits[p]; best = p; tie = 0; } else if (g->hits[p] == most) tie = 1;
    }
    if (!most && g->arrived) { snprintf(t, size, "Nobody got a snowball!"); return 1; }
    if (best < 0 || most < 2 || tie) return 0;
    snprintf(t, size, "Most snowballs: %s, %d", names[m->who[best]], most);
    return 1;
}

const GameDef game_redlight = { "Red Light, Santa", "Freeze when Santa looks!", { "+: Right or A: sneak forward", "+: Let go when it goes yellow!", "B: Ring once. Santa turns round!" },
                                10, 0, SONG_VAULT, GAME(Yard), start, step, draw, TEAMS_CAN, icon, demo, cpu, .result = result,
                                .best_of = arrival, .best_time = 1, .fun = fun, .own = "points", .add_up = 1, .team_goal = "Get your whole team in!" };
