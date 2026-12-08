// Red Light, Santa: sneak to the presents while Santa looks away. Hold RIGHT to walk or A to run: you are half as fast again,
// but a run takes about 19 frames to slow down, so you must let go early. Walking stops at once. Santa hums, sometimes turns round,
// sometimes only starts to. If you let go as soon as you see that, you are safe; running on is a gamble, as he isn't always as fast.
// B rings your bell, once a game (also when you lie in the snow or are there already): Santa turns round at once.
// Whoever moves while he looks gets a snowball and slides back a quarter of the way they came. First at the presents wins. It ends when
// three are there (or all but one), after 75 seconds, or 30 seconds after the first one arrived. Ranking: arrival, then distance.
#include "../park.h"

enum { LEFT_X = 14, FIELD = 164 * ONE, PRESENT_X = 192, SANTA_X = 221, SANTA_Y = 124, // the yard; Santa's feet
       LIMIT = 75 * 60, AFTER_FIRST = 30 * 60, END = 80, GRACE = 18, // GRACE: frames after he looks before you count as moving
       STILL = 9, TIE = 1,                      // STILL: a speed this slow is a last bit of sliding. TIE: arrivals this close share a place
       HURT = 84, FLY = 12, WALK = 36, RUN = 52, QUIET = 30 }; // frames: from the throw until you can walk again, the snowball's flight; speeds;
                                                // QUIET: how long after he turns away before a bell works (longer with many people, or it rings all the time)
enum { AWAY, FAKE, RUNG, TURN, LOOK };           // FAKE looks just like TURN, but he turns back
typedef struct {
    int32_t phase, t, length, fakes;            // fakes: how many in a row
    int32_t deadline, arrived, done;            // done: frames since the race was decided
    int32_t lane[MAXP], x[MAXP], speed[MAXP];   // lane counts from 0; x is how far they are
    int32_t hurt[MAXP], slide[MAXP];            // counts down; how far they still slide back
    int32_t place[MAXP], since[MAXP], hop[MAXP]; // place 1, 2, 3: has a present; since: when
    int32_t lastplace, lasttick;                // the newest place given, and when
    int32_t rang[MAXP];                         // when they rang their bell (+1), 0: they still have it
} Yard;

static void phase(Yard *g, int phase, int length) { g->phase = phase; g->length = length; g->t = 0; }

static void start(void *state, Match *m) {
    Yard *g = state;
    for (int p = 0, n = 0; p < MAXP; p++) if (m->here[p]) g->lane[p] = n++;
    g->deadline = LIMIT;
    phase(g, AWAY, 130 + rnd(m, 80));
}

static void santa(Yard *g, Match *m) {
    if (++g->t < g->length) return;
    int turn = 26 + rnd(m, 18);                 // with GRACE at least 44 frames: 24 to see it and 19 to stop from a full run
    if (g->phase == AWAY) {
        if (g->fakes < 2 && rnd(m, 10) < 3) { g->fakes++; phase(g, FAKE, 20); }
        else { g->fakes = 0; phase(g, TURN, turn); }
        sfx(m, SFX_GLINT, EVERYONE);           // also for a fake. High, so a small speaker can play it
    } else if (g->phase == FAKE) phase(g, AWAY, 30 + rnd(m, 100));
    else if (g->phase == RUNG) phase(g, TURN, turn);
    else if (g->phase == TURN) { phase(g, LOOK, 65 + rnd(m, 50)); sfx(m, SFX_WHISTLE, EVERYONE); }
    else { phase(g, AWAY, rnd(m, 5) ? 45 + rnd(m, 105) : 20); // now and then he looks again at once
           sfx(m, SFX_HOP, EVERYONE); }
}

static int bell_works(const Yard *g, const Match *m) { // not before he really had his back to you, and not while all are still at the start
    return !g->done && g->phase == AWAY && g->t >= QUIET + 4 * m->players && m->tick >= 120;
}

static void step(void *state, Match *m) {
    Yard *g = state;
    if (!g->done) santa(g, m);
    int before = g->arrived, waiting = 0, thrown = 0, ring = 0, quiet = bell_works(g, m);
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        if (g->hop[p]) g->hop[p]--;
        if (m->pressed[p] & BTN_B && !g->rang[p]) {
            if (quiet && !ring) { g->rang[p] = m->tick + 1; ring = 1; }
            else sfx(m, SFX_BACK, p);           // too early, or somebody else just rang: keep it for later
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
        } else if (g->done) g->speed[p] = 0;
        else {
            int want = m->held[p] & BTN_A ? RUN : m->held[p] & BTN_RIGHT ? WALK : 0, v = g->speed[p];
            if (v < want) { v += v < WALK ? 6 : 1; if (v > want) v = want; }
            else if (v > want) { v -= v > WALK ? 1 : 15; if (v < want) v = want; } // full speed: 19 frames to stop
            g->speed[p] = v;
            g->x[p] += v;
            if (v > STILL && g->phase == LOOK && g->t > GRACE) { g->hurt[p] = HURT; g->speed[p] = 0; thrown = 1; }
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
        m->score[p] = g->place[p] ? 100000 - g->place[p] * 1000 : g->x[p] / ONE;
    }
    if (ring) { g->fakes = 0; phase(g, RUNG, 8); sfx(m, SFX_KEY, EVERYONE); }
    if (thrown) sfx(m, SFX_WHOOSH, EVERYONE);
    if (g->arrived > before) {
        sfx(m, before ? SFX_POINT : SFX_RECORD, EVERYONE);
        if (!before && m->tick + AFTER_FIRST < g->deadline) g->deadline = m->tick + AFTER_FIRST;
    }
    if (g->done) { if (++g->done > END) m->over = 1; }
    else if (g->arrived >= 3 || waiting <= (m->players > 1) || m->tick >= g->deadline) g->done = 1;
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
    int x = SANTA_X, y = SANTA_Y, look = g->phase == LOOK, turn = g->phase == TURN || g->phase == FAKE, black = RGB(24, 16, 32);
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
    else if (g->fakes && g->t < 45) text(x - 1, y - 58, "Ho ho!", RED); // fooled you
    else if (g->t / 40 % 2 && g->length - g->t > 10) text(x - 1, y - 58, "la la", BLUE); // he sings to himself
}

static void draw(const void *state, const Match *m, int me) {
    const Yard *g = state;
    int look = g->phase == LOOK && !g->done, warn = g->phase != AWAY && g->phase != LOOK && !g->done, throwing = 0, ringer = -1;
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
        else if (g->speed[p]) f += walk_frame(m->tick * (g->speed[p] > WALK ? 2 : 1));
        mini(m, p, f, x, y, 0, tight ? -1 : me);
        if (p == me && tight) art(pointer, 9, x + (x < 36 ? 17 : -17) + (m->tick / 16 & 1), y, x < 36);
        int skid = g->speed[p] > WALK && !(m->held[p] & BTN_A);
        if (skid || (g->speed[p] > 44 && m->tick / 6 % 2)) sprite(&art_puff, m->tick / 4 % 3, x + (skid ? 9 : -9), y + 6, 0);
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
    else if (!g->done) text(120, 8, look ? "FREEZE!" : warn ? "Hmm...?" : "Sneak!", look ? RED : warn ? YELLOW : GREEN);
    else text(120, 8, g->arrived ? "Merry Christmas!" : "Time's up!", YELLOW);
    int goal = n > 3 ? 3 : n > 1 ? n - 1 : 1;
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

// Seat 0 is the one to look at: it walks, runs or rings, and always stops in time. Seat 1 runs too long, so a bell gets it. Seat 3 only walks
static int demo(const void *state, const Match *m, int p, int line) {
    const Yard *g = state;
    int warned = g->phase != AWAY && (g->phase == LOOK || g->phase == TURN || g->t > 12), b = 0;
    if (g->place[p]) return m->tick % 40 < 8 ? BTN_A : 0;
    if (line == 2 && bell_works(g, m) && !g->rang[p] && (!p || g->rang[0]) && p != 1 && m->tick % 180 < 120) b = BTN_B; // line 2 comes back: then a friend rings
    if (p == 2 && line >= 0 && line < 2 && m->tick >= 260 && bell_works(g, m) && !g->rang[0] && !g->rang[2]) b = BTN_B; // so that Santa has his back to you when line 2 comes
    if (g->hurt[p] || (warned && (p != 1 || line < 1 || (g->phase == LOOK && g->t > 20)))) return b;
    if (!p && line == 0) return m->tick % 60 < 42 ? BTN_RIGHT : 0;
    if (!p && line == 1) return m->tick % 80 < 50 ? BTN_A : 0;
    if (!p && line == 2) return b; // stands still and rings
    if (p == 1 && line == 2) return BTN_A;
    return b | (p == 3 || (m->tick + p * 37) % 120 < 40 ? BTN_RIGHT : BTN_A);
}

// A CPU sees Santa move a moment late, like a person, and can't tell a fake from a real turn. Sometimes it walks, sometimes it gambles and runs
// on for a bit (so now and then it gets a snowball). It rings its bell when someone ahead of it runs, or out of revenge
static int luck(uint32_t seed, int a, int b, int n) { uint32_t h = (seed ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
static int cpu(const void *state, const Match *m, int p) {
    const Yard *g = state;
    uint32_t now = m->seed; // a new one whenever Santa does something, so every time they decide again
    int lead = 0, others = 0, rest = 0, style = luck(m->who[p] * 31 + m->players, p, 1, 3), b = 0, when = 16 + luck(now, p, 2, 70); // style: 0 walks more, 2 runs more and takes more risks
    if (g->done) return 0;
    if (g->place[p] && m->tick - g->since[p] > 20 && (m->tick - g->since[p]) % (50 + style * 13 + p * 3) < 7) return BTN_A; // hops for joy
    for (int q = 0; q < MAXP; q++) if (q != p && m->here[q] && !g->place[q] && !g->hurt[q] && g->speed[q] >= WALK && g->x[q] > g->x[p] + (g->place[p] || g->hurt[p] ? -FIELD : 6 * ONE) && g->x[q] > lead) lead = g->x[q];
    if (!g->rang[p] && lead > FIELD * 2 / 5 && bell_works(g, m) && luck(now, p, 3, 10) < (lead > FIELD * 3 / 4 ? 6 : 3)) {
        int t = g->t - QUIET - 4 * m->players - when / 2;
        if (t >= 0 && t < 7) b = BTN_B;
    }
    if (g->place[p] || g->hurt[p]) return b;
    for (int q = 0; q < MAXP; q++) if (q != p && m->here[q]) { others++; rest += g->x[q]; }
    if (g->phase == AWAY) { // off again, some sooner than others
        if (g->t < 10 + luck(now, p, 4, 18) && !(m->held[p] & (BTN_A | BTN_RIGHT)) && m->tick > 40) return b;
        if (m->tick <= 40 && m->tick < 8 + luck(now, p, 4, 18)) return b;
        int walk = luck(now, p, 5, 10) < 3 - style, tired = 80 + luck(now, p, 6, 110); // after a while they expect him to turn, and walk. Who is well ahead is careful too
        return b | (walk || g->t > tired || (others && g->x[p] > rest / others + (12 + luck(now, p, 10, 14)) * ONE) ? BTN_RIGHT : BTN_A);
    }
    int stop = 14 + luck(now, p, 7, 11);
    if (luck(now, p, 8, 100) < 34 + style * 4) stop += 14 + luck(now, p, 9, 36); // gambles, or didn't look
    int seen = g->t + (g->phase == LOOK ? 34 : 0); // he looks: they know for sure
    return g->phase == RUNG || seen < stop ? b | (m->held[p] & (BTN_A | BTN_RIGHT)) : b;
}

const GameDef game_redlight = { "Red Light, Santa", "Sneak up. Freeze when Santa looks", { "+: Right: walk. Let go: freeze", "A: Run. But then you slide!", "B: Ring once. Santa turns round!" },
                                10, 0, SONG_VAULT, GAME(Yard), start, step, draw, TEAMS_NO, icon, demo, cpu };
