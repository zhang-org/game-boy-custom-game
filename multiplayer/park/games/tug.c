// Tug of War (teams, decision 0129): red pulls left, blue pulls right. Mash A to pull: faster is stronger, up to about 6 presses a second, so nobody has
// to hurt their thumb. A ring closes in over the rope every 2.5 seconds: press B as it closes for a Heave!, a big pull. B at the wrong moment makes you
// stumble for half a second; another B in the same ring after a good Heave! does nothing (0137).
// A team's strength is the AVERAGE of its people, so a team that lost someone isn't weaker.
// The bow in the middle of the rope must reach your team's line, or after 20 seconds the side the bow is on wins the round. First to 2 rounds, at most 5.
// Random teams: the room adds a CPU to the smaller team (.balance); teams chosen by hand may be uneven, the average keeps it fair.
// A bar at the top on each side shows how close that team is to being pulled over. The results list everyone's pulls.
#include "../park.h"

enum { LINE = 28, ROUND_TIME = 20 * 60, ROUNDS = 5, WINS = 2 };  // LINE: pixels from the middle to a team's line
enum { PRESS = 64, CAP = 100, HEAVE = 170, STUMBLE = 30 };     // pull: +PRESS per press, loses 1/16 a frame, at most CAP. HEAVE: a good B adds this
enum { CYCLE = 150, BEAT = 110, RING = 70, EARLY = 10, LATE = 14 }; // the Heave! ring: it closes at BEAT of every CYCLE frames, shown RING frames before
enum { READY, PULL, END };
enum { READY_TIME = 110, END_TIME = 160 };

typedef struct {
    int32_t phase, t, round, time;     // time: frames left in this round
    int32_t rope, vel;                 // the bow, from the middle (ONE is a pixel): below 0 is toward red
    int32_t wins[2], winner;           // winner of the last round: 0, 1, or -1 for a draw
    int32_t cue, beats;                // cue: frames into the Heave! cycle; beats: rings so far
    int32_t big;                       // 1: at most two a side, so everyone is drawn twice as big
    int32_t pull[MAXP], boost[MAXP];   // how hard everyone pulls now: mashing, and a Heave!
    int32_t heaved[MAXP];              // the last ring (beats + 1) that person heaved on
    int32_t stumble[MAXP], star[MAXP], steps[MAXP]; // frames left of a stumble and of a Heave! star; steps: presses, for the feet
    int32_t counted[MAXP];             // frames until a press counts again for the "pulls" on the results (at most 6 a second)
    int32_t heaves[MAXP];              // the results page (0140): good Heave!s each. Only counted
} Tug;

// late: the button delay (m->lag, 0134); a press is judged by where the ring was when it was made. The window (cue 100 to 124) never wraps.
static int in_window(const Tug *g, int late) { int c = g->cue - late - BEAT; return c >= -EARLY && c <= LATE; }

static void new_round(Tug *g, Match *m) {
    g->phase = READY;
    g->t = 0;
    g->rope = g->vel = g->cue = 0;
    g->time = ROUND_TIME;
    for (int p = 0; p < MAXP; p++) g->pull[p] = g->boost[p] = g->stumble[p] = g->star[p] = g->heaved[p] = 0; // heaved too: cue starts over
    (void)m;
}

static void start(void *state, Match *m) {
    Tug *g = state;
    if (!m->teams) { // never in a room (TEAMS_ALWAYS); for the bots in sim.c
        m->teams = 1;
        for (int p = 0, k = 0; p < MAXP; p++) if (m->here[p]) m->team[p] = k++ % 2;
    }
    g->big = team_count(m, 0) <= 2 && team_count(m, 1) <= 2;
    new_round(g, m);
    g->phase = PULL; // the room just said GO
}

// everyone's average, so that the numbers of people don't matter
static int strength(const Tug *g, const Match *m, int team) {
    int sum = 0, n = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && m->team[p] == team) { sum += g->pull[p] + g->boost[p]; n++; }
    return n ? sum / n : 0;
}

static void end_round(Tug *g, Match *m, int winner) {
    g->phase = END;
    g->t = 0;
    g->winner = winner;
    g->round++;
    if (winner >= 0) g->wins[winner]++;
    for (int p = 0; p < MAXP; p++) m->score[p] = g->wins[m->team[p]];
    if (winner < 0) sfx(m, SFX_WHISTLE, EVERYONE);
    else for (int p = 0; p < MAXP; p++) if (m->here[p]) sfx(m, m->team[p] == winner ? SFX_CHEER : SFX_AWW, p); // the losers don't hear applause
}

static void step(void *state, Match *m) {
    Tug *g = state;
    g->t++;
    for (int p = 0; p < MAXP; p++) {
        g->pull[p] -= (g->pull[p] + 15) / 16;
        g->boost[p] -= (g->boost[p] + 15) / 16;
        if (g->stumble[p]) g->stumble[p]--;
        if (g->star[p]) g->star[p]--;
        if (g->counted[p]) g->counted[p]--;
    }
    if (g->phase == READY) {
        if (g->t == 1) sfx(m, SFX_SELECT, EVERYONE);
        if (g->t >= READY_TIME) { g->phase = PULL; g->t = 0; sfx(m, SFX_GO, EVERYONE); }
        return;
    }
    if (g->phase == END) {
        if (g->winner >= 0 && g->t < 14) g->rope += (g->winner ? 1 : -1) * ONE * (14 - g->t) / 14; // the losers get dragged over
        if (g->t < END_TIME) return;
        if (g->wins[0] >= WINS || g->wins[1] >= WINS || g->round >= ROUNDS) m->over = 1;
        else new_round(g, m);
        return;
    }
    // PULL
    if (++g->cue >= CYCLE) { g->cue = 0; g->beats++; }
    if (g->cue == BEAT) sfx(m, SFX_BELLS, EVERYONE);
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int late = clampi(m->lag[p], 0, LAG_MAX);
        if (m->pressed[p] & BTN_B && g->heaved[p] == g->beats + 1 && g->cue - late - BEAT <= LATE + 10) {
            // another B in the same ring (while it's still shown) after a good Heave!: nothing at all (0137)
        } else if (m->pressed[p] & BTN_B) {
            if (!g->stumble[p] && in_window(g, late) && g->heaved[p] != g->beats + 1) {
                g->heaved[p] = g->beats + 1;
                g->boost[p] += HEAVE;
                g->star[p] = 30;
                m->own[p] += 3;
                g->heaves[p]++;
                sfx(m, SFX_PERFECT, p);
            } else if (!g->stumble[p]) {
                g->stumble[p] = STUMBLE;
                g->pull[p] /= 2;
                sfx(m, SFX_MISS, p);
            }
        }
        if (m->pressed[p] & BTN_A && !g->stumble[p]) {
            g->pull[p] = clampi(g->pull[p] + PRESS, 0, CAP > g->pull[p] ? CAP : g->pull[p]);
            g->steps[p]++;
            if (!g->counted[p]) { m->own[p]++; g->counted[p] = 10; } // mashing faster doesn't pull harder, so it doesn't count more
        }
    }
    int force = strength(g, m, 1) - strength(g, m, 0); // blue pulls to the right
    g->vel = (g->vel * 3 + force * 3 / 4) / 4;
    g->rope += g->vel;
    if (g->rope <= -LINE * ONE) end_round(g, m, 0);
    else if (g->rope >= LINE * ONE) end_round(g, m, 1);
    else if (--g->time <= 0) end_round(g, m, g->rope < -2 * ONE ? 0 : g->rope > 2 * ONE ? 1 : -1);
}

// ---- drawing
#define OUTLINE RGB(40, 40, 72)
static const Match both = { .teams = 1, .team = { 0, 1 } }; // to ask for the colors of the teams themselves
#define TEAM(t) color_of(&both, t)
static const char *const pine[] = {
    "....kk....", "...kGGk...", "..kGGGgk..", "...kGgk...", "..kGGGGk..", ".kGGGGGgk.", "..kGGGgk..", ".kGGGGGGk.", "kGGGGGGGgk", "kkkkkkkkkk", "....nn....", "....nn...." };
static const char *const snowy_pine[] = {
    "....kk....", "...kwwk...", "..kGwwgk..", "...kGgk...", "..kwwGGk..", ".kGGGwwgk.", "..kGGGgk..", ".kwwGGGGk.", "kGGGGwwwgk", "kkkkkkkkkk", "....nn....", "....nn...." };
static const char *const bow[] = {
    "kk.....kk", "kRRk.kRRk", "kRRRkRRRk", "kRrRYRrRk", "kRRRkRRRk", "kRRk.kRRk", "kk.kRk.kk", "..kRrRk..", "..kRkRk..", ".kRk.kRk.", ".kk...kk." };

enum { ROPE_Y = 120 };

static int team_x(const Tug *g, int i, int team, int n) { // where the i-th of a team of n holds the rope, from the bow
    // 5 a side fit when the rope is dragged past a line (120 + 28 + 34 + 4 * 12 = 230); more than 5 stand closer, in the same room
    int gap = g->big ? 44 : 34, apart = g->big ? 32 : n > 5 ? 48 / (n - 1) : 12; // the first one stands outside the lines
    return (team ? 1 : -1) * (gap + i * apart);
}

static void person(const Tug *g, const Match *m, int p, int x, int y, int me) {
    int t = m->team[p], z = g->big ? 2 : 1, flip = t == 1, f = MINI_SIDE, lean = 0, hop = 0;
    if (g->phase == END && g->winner >= 0) {
        if (t == g->winner) { f = MINI_CHEER; hop = abs(isin(g->t * 6 + p * 40)) * 3 * z / 256; }
        else f = g->t < 30 ? MINI_HIT : MINI_LYING;
    } else if (g->stumble[p]) f = MINI_HIT;
    else if (g->phase == PULL) {
        f = MINI_SIDE + (g->steps[p] % 2 ? 1 : 2) * (g->pull[p] > 20);
        lean = g->pull[p] + g->boost[p] > 50 ? z : 0;
        if (g->star[p] > 12) lean = 3 * z; // a Heave!: thrown right back (0144: easy to see on anyone, CPUs too)
    }
    x += (t ? lean : -lean);
    disc(x, y + 6 * z + 1, 9 * z, 4 * z, shade_of(m, p)); // the ring in the team's color
    disc(x, y + 6 * z, 9 * z, 4 * z, color_of(m, p));
    disc(x, y + 6 * z, 7 * z, 3 * z, p == me ? RGB(248, 224, 48) : RGB(216, 228, 240));
    if (g->phase == PULL && g->star[p] > 12) sprite(&art_puff, (30 - g->star[p]) / 6 % 3, x + (t ? 10 : -10) * z, y + 4 * z, flip); // a Heave!'s burst of snow
    else if (g->phase == PULL && g->pull[p] > 70 && (m->tick + p * 7) % 18 < 9) // kicked-up snow behind the feet
        sprite(&art_puff, (m->tick + p) / 6 % 3, x + (t ? 8 : -8) * z, y + 6 * z, flip);
    if (z == 2) sprite_big(&art_mini[m->who[p]], f, x, y - hop, flip, 2);
    else sprite(&art_mini[m->who[p]], f, x, y - hop, flip);
    if (g->star[p]) sprite(&art_stars, g->star[p] / 5 % 3, x, y - 12 * z - (30 - g->star[p]) / 3, 0);
}

static void overlay(const Tug *g, const Match *m, int p, int x, int y, int me) {
    int z = g->big ? 2 : 1;
    if (p != me) return;
    sprite(&art_arrow, m->tick / 16 & 1, x, y - 10 * z - 8, 0);
    if (g->phase == PULL) { // your own pull, under you
        int w = 18, v = clampi((g->pull[p] + g->boost[p]) * w / CAP, 0, w);
        rect(x - w / 2 - 1, y + 10 * z + 2, w + 2, 4, OUTLINE);
        rect(x - w / 2, y + 10 * z + 3, v, 2, g->boost[p] > 30 ? RGB(248, 224, 48) : RGB(96, 224, 240));
    }
}

static void scenery(const Tug *g, const Match *m, int mid) {
    static const uint16_t sky[5] = { RGB(120, 168, 232), RGB(136, 180, 236), RGB(152, 192, 240), RGB(172, 206, 244), RGB(192, 220, 248) };
    for (int i = 0; i < 5; i++) rect(0, 15 + i * 14, GW, 14, sky[i]);
    disc(40, 96, 70, 22, RGB(214, 226, 244)); disc(190, 98, 80, 24, RGB(206, 220, 240)); disc(120, 100, 60, 16, RGB(222, 232, 246));
    for (int i = 0; i < 9; i++) art(i % 3 ? pine : snowy_pine, 12, 8 + i * 28 + (i % 2) * 6, 80 + (i * 5) % 8, i & 1);
    rect(0, 92, GW, GH - 92, RGB(236, 242, 250));
    for (int i = 0; i < 6; i++) rect(0, 140 + i * 7, GW, 1, RGB(220, 230, 244)); // the snow's ripples
    rect(0, 92, GW, 1, RGB(200, 214, 236));
    // the lines on the snow, going back: red, the middle, blue
    for (int k = 0; k < 3; k++) {
        int lx = 120 + (k - 1) * LINE;
        for (int y = 100; y < 152; y++) {
            int dx = (y - 126) / 6, w = 2 + (y - 100) / 18;
            if (k == 1 && y / 4 % 2) continue;
            rect(lx + dx * (k - 1) - w / 2, y, w, 1, k == 1 ? RGB(168, 184, 208) : TEAM(k / 2));
        }
        if (k != 1) { // a little flag on each line
            int fx = lx + (k - 1) * 4, wave = (m->tick / 10 + k) % 2;
            rect(fx, 84, 2, 18, OUTLINE);
            rect(fx + (k ? 2 : -10), 84 + wave, 10, 7, TEAM(k / 2));
            frame(fx + (k ? 2 : -10), 84 + wave, 10, 7, OUTLINE);
        }
    }
    (void)g; (void)mid;
}

static void rope(const Tug *g, int x0, int x1, int bx) {
    rect(x0, ROPE_Y - 1, x1 - x0, 4, RGB(96, 64, 32));
    rect(x0, ROPE_Y, x1 - x0, 2, RGB(216, 176, 112));
    for (int x = x0 + ((bx - x0) % 4 + 4) % 4; x < x1; x += 4) rect(x, ROPE_Y, 1, 2, RGB(160, 112, 56)); // the twist moves with the rope
    art(bow, 11, bx, ROPE_Y + 4, 0);
    (void)g;
}

static void ring_cue(const Tug *g, const Match *m) {
    int c = g->cue - BEAT, x = 120, y = 44;
    if (g->phase != PULL || c < -RING || c > LATE + 10) return;
    if (c <= 0) {
        int r = 12 - c * 24 / RING;
        disc(x, y, 12, 12, OUTLINE);
        disc(x, y, 11, 11, in_window(g, 0) ? RGB(248, 224, 48) : RGB(232, 240, 248));
        text(x, y + 1, "B", DARK);
        ellipse(x, y, r, r, OUTLINE); ellipse(x, y, r + 1, r + 1, RGB(248, 248, 248)); ellipse(x, y, r + 2, r + 2, OUTLINE);
    } else {
        text_big(x, y, "Heave!", c / 4 % 2 ? YELLOW : RED, 2);
    }
    (void)m;
}

static void draw(const void *state, const Match *m, int me) {
    const Tug *g = state;
    char t[40];
    int bx = 120 + g->rope / ONE, z = g->big ? 2 : 1, y = ROPE_Y - 3 * z, left = bx, right = bx;
    scenery(g, m, bx);
    // who is where: in seat order, the first one nearest the bow. Every other one stands a little further back
    int px[MAXP], py[MAXP], n[2] = { 0, 0 };
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int t2 = m->team[p], i = n[t2]++;
        px[p] = clampi(bx + team_x(g, i, t2, team_count(m, t2)), 10 * z, GW - 10 * z); // the far end stays on the screen when the rope is dragged over
        py[p] = y - (i % 2) * 4;
        if (px[p] - 10 * z < left) left = px[p] - 10 * z;
        if (px[p] + 10 * z > right) right = px[p] + 10 * z;
    }
    for (int k = 0; k < 2; k++) { // behind the rope, then in front of it
        for (int p = 0; p < MAXP; p++) if (m->here[p] && p != me && (py[p] < y) == !k) person(g, m, p, px[p], py[p], me);
        if (me >= 0 && m->here[me] && (py[me] < y) == !k) person(g, m, me, px[me], py[me], me); // you last, never hidden behind a teammate
        if (!k) rope(g, left, right, bx);
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) overlay(g, m, p, px[p], py[p], me);
    ring_cue(g, m);

    // the power bars: who pulls harder right now
    if (g->phase == PULL) {
        int s0 = clampi(strength(g, m, 0) * 90 / (CAP + 40), 0, 90), s1 = clampi(strength(g, m, 1) * 90 / (CAP + 40), 0, 90);
        rect(26, 162, 188, 10, OUTLINE);
        rect(119 - s0, 164, s0, 6, TEAM(0));
        rect(121, 164, s1, 6, TEAM(1));
        rect(119, 162, 2, 10, RGB(248, 248, 248));
    }

    // how close each team is to falling: under its name, a bar that fills toward the middle as the bow nears the other team's line (full: pulled over)
    if (g->phase != READY) for (int i = 0; i < 2; i++) {
        int w = 80, x = i ? GW - 6 - w : 6, near = clampi((i ? -g->rope : g->rope) * w / (LINE * ONE), 0, w);
        int blink = near * 4 >= w * 3 && g->phase == PULL && m->tick / 8 % 2;
        rect(x - 1, 17, w + 2, 7, OUTLINE);
        rect(x, 18, w, 5, RGB(232, 240, 248));
        int from = i ? x + w - near : x;
        rect(from, 18, near, 5, blink ? RGB(248, 224, 48) : TEAM(i));
        for (int k = 0; k < near; k += 6) rect(from + (i ? k : clampi(near - 2 - k, 0, near)), 18, near < 2 ? near : 2, 5, blink ? RGB(248, 144, 40) : shade_of(&both, i)); // warning stripes, moving with the front
        rect(i ? x - 1 : x + w, 15, 1, 11, OUTLINE); // the end: over it, the team falls
    }

    // the top bar
    rect(0, 0, GW, 15, OUTLINE);
    for (int i = 0; i < 2; i++) {
        int bxx = i ? GW - 92 : 0, mine = me >= 0 && m->team[me] == i;
        rect(bxx, 0, 92, 14, shade_of(&both, i));
        rect(bxx, 0, 92, 2, TEAM(i));
        strcpy(t, i ? "Blue" : "Red");
        if (mine) strcat(t, " (you)");
        text(i ? GW - 34 : 34, 8, t, mine ? YELLOW : WHITE);
        for (int k = 0; k < WINS; k++) { // round wins
            int cx = i ? GW - 73 - k * 11 : 73 + k * 11; // a gap after "Blue (you)"
            disc(cx, 7, 4, 4, OUTLINE);
            disc(cx, 7, 3, 3, g->wins[i] > k ? RGB(248, 224, 48) : RGB(88, 88, 112));
        }
    }
    int sec = g->phase == READY ? ROUND_TIME / 60 : (g->time + 59) / 60;
    snprintf(t, sizeof t, "%d", sec);
    text(120, 8, t, g->phase == PULL && sec <= 5 ? RED : WHITE);

    // words
    const char *say = NULL;
    int ink = YELLOW;
    if (g->phase == READY) {
        if (g->t < 70) { snprintf(t, sizeof t, g->round == ROUNDS - 1 ? "Last round!" : "Round %d", (int)g->round + 1); say = t; }
        else say = "Ready...";
    } else if (g->phase == PULL && g->t < 40 && g->round) say = "Pull!";
    else if (g->phase == END) {
        say = g->winner < 0 ? "A draw!" : g->winner ? "Blue wins the round!" : "Red wins the round!";
        if (g->winner >= 0 && (g->wins[0] >= WINS || g->wins[1] >= WINS)) say = g->winner ? "Blue wins!" : "Red wins!";
        ink = g->winner < 0 ? WHITE : g->winner ? BLUE : RED;
    }
    if (say) {
        int w = text_width(say) + 14;
        rect(120 - w / 2, 56, w, 18, OUTLINE);
        rect(120 - w / 2 + 1, 57, w - 2, 16, ink == WHITE || ink == YELLOW ? OUTLINE : RGB(248, 244, 232));
        text(120, 65, say, ink);
    }
    if (g->phase == PULL && me >= 0 && !g->round && g->t < 150) {
        snprintf(t, sizeof t, m->team[me] ? "You are blue: pull right!" : "You are red: pull left!");
        rect(30, 146, 180, 14, shade_of(m, me));
        text(120, 153, t, WHITE);
    }
}

// ---- the game picker and the how-to
static void icon(int x, int y, int tick) { // two people pull, the bow wobbles between the lines
    static const char *const small_bow[] = { "k...k", "RkRkR", "RRYRR", "kRkRk", ".k.k." };
    int k = isin(tick * 3) * 6 / 256;
    rect(x, y, 48, 20, RGB(152, 192, 240));
    rect(x, y + 20, 48, 12, RGB(236, 242, 250));
    rect(x + 16, y + 19, 2, 13, RGB(224, 64, 64));
    rect(x + 31, y + 19, 2, 13, RGB(72, 128, 240));
    rect(x + 4, y + 17, 40, 3, RGB(96, 64, 32));
    rect(x + 4, y + 18, 40, 1, RGB(216, 176, 112));
    art(small_bow, 5, x + 24 + k, y + 21, 0);
    sprite(&art_mini[ADAM], MINI_SIDE + (tick / 8 % 2), x + 8, y + 15, 0);
    sprite(&art_mini[CHARLY], MINI_SIDE + (tick / 8 % 2 ? 2 : 0), x + 40, y + 15, 1);
}

static uint32_t luck(const Match *m, int p, int k) { uint32_t h = (m->seed ^ (uint32_t)k * 2246822519u) + (uint32_t)(p + 1) * 2654435761u; h = (h ^ h >> 15) * 3266489917u; return (h ^ h >> 13) & 0xFFFF; }

// Mashing at "period" frames a press, and B on the ring "off" frames after it closes (if heave)
static int play(const Tug *g, const Match *m, int p, int period, int rest, int heave, int off) {
    int b = 0;
    if (g->phase != PULL) return 0;
    if (!rest && (m->tick + p * 3) % period < period / 2) b |= BTN_A;
    if (heave && g->cue - BEAT >= off && g->cue - BEAT < off + 4 && g->heaved[p] != g->beats + 1) b |= BTN_B;
    return b;
}

static int demo(const void *state, const Match *m, int p, int line) {
    const Tug *g = state;
    int t = m->team[p];
    if (line == 0) return play(g, m, p, 9 + p % 3, 0, 0, 0);
    if (line == 1) return play(g, m, p, 10 + p % 2, 0, 1, (p % 3) * 3 - 3);
    if (line == 2) return play(g, m, p, t == m->team[0] ? 9 : 20, 0, t == m->team[0], 0); // your team (seat 0's) pulls harder: the bow goes to your line
    return play(g, m, p, 10 + p % 3, 0, (m->tick / CYCLE + p) % 2, 0);
}

// CPU: about 4.5 to 5 presses a second, a short rest now and then. It goes for about 3 rings in 4, and about 1 try in 4 is too
// early or too late, so it stumbles like a person (0144: before, it went for half the rings and nearly never missed).
// Its form (cpu_form, 0144) makes it mash a little faster or slower, go for more or fewer rings and miss less or more
static int cpu(const void *state, const Match *m, int p) {
    const Tug *g = state;
    int form = cpu_form(m, p), chunk = m->tick / 150;
    int period = (10 + (int)luck(m, p, g->round) % 4) * (12 - form) / 12; // some rounds a little stronger than others
    int rest = luck(m, p, chunk + 100) % 100 < 15 && m->tick % 150 > 100;
    int spread = 32 - form * 3, heave = (int)(luck(m, p, g->beats + 1000) % 100) < 75 + form * 8; // the ring is good from -10 to +14
    int off = (int)luck(m, p, g->beats + 2000) % spread - spread / 2 + 2;
    return play(g, m, p, period, rest, heave, off);
}

static int fun(const void *state, const Match *m, char *t, int size) { // who heaved best (two on a tie, then just how many)
    const Tug *g = state;
    int best = -1, other = -1, tied = 0;
    for (int p = 0; p < MAXP; p++) if (g->heaves[p] >= 2 && (best < 0 || g->heaves[p] > g->heaves[best])) best = p;
    if (best < 0) return 0;
    for (int p = 0; p < MAXP; p++) if (p != best && g->heaves[p] == g->heaves[best]) { other = p; tied++; }
    if (!tied) snprintf(t, size, "Most Heave!s: %s, %d", names[m->who[best]], (int)g->heaves[best]);
    else if (tied == 1) snprintf(t, size, "%s and %s: %d Heave!s", names[m->who[best]], names[m->who[other]], (int)g->heaves[best]);
    else snprintf(t, size, "%d people tied: %d Heave!s", tied + 1, (int)g->heaves[best]);
    return 1;
}

const GameDef game_tug = { "Tug of War", "Pull the rope over the line!", { "A: Mash to pull the rope", "B: Heave! as the ring closes", "Bow on your side wins the round" },
                             10, 0, SONG_CLIMB_GIFT, GAME(Tug), start, step, draw, TEAMS_ALWAYS, icon, demo, cpu,
                             .shows = SHOWS_SCORE, .unit = "rounds", .own = "pulls", .balance = 1, .fun = fun };
