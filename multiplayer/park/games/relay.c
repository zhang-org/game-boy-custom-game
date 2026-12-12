// Reindeer Relay (teams): a side view race. Red runs in the top lane, blue in the bottom one. Each person runs one leg
// with a candy cane for a baton: mash A to run faster (nobody stands still: without A you jog slowly).
// The next runner waits at the end of the leg. The track before them turns yellow, then green: press A while your
// teammate is on the GREEN and you start with a big boost. Press on the yellow (too early) and you fumble the cane:
// a short stop. Not pressing at all is a normal start. The team whose last runner crosses the line first wins.
// Both teams run as many legs as the bigger team has people: a smaller team's people take turns (0137), so in a 1 v 9
// the lone player runs every leg. Passing to yourself just goes on running: no A, no fumble. With one on each team (two
// people in the game) it's three legs: you, your team's reindeer, you again. The reindeer also runs the leg of anyone who
// left. Results: the team's time, and under it everyone's own time for their leg, their split (0134), like
// "12.4 s", fastest first; someone who ran more legs all of them together. A leg cut short by the end is counted at the
// pace it had so far, for the whole leg. Someone who never ran shows "-", and so does a team not over the line.
#include "../park.h"

enum { JOG = 128, KICK = 56, CAP = 450, BOOST = 620, DEER = 300 }; // speeds in ONEs a frame: 0.5 px without A, a casual masher about 1.2, at most 1.75
enum { NEAR = 40, FAR = 76, STOP = 45, AFTER = 300 };          // pixels before the handoff; frames of a fumble; frames the race goes on after a winner
enum { NONE, GOOD, EARLY };
enum { LANE = 76, TOP = 16 };                                      // the two lanes: TOP and TOP + LANE, 74 pixels tall
#define DEERSEAT -1

typedef struct {
    int32_t legs, len;              // legs per team, pixels a leg
    int8_t runner[2][MAXP];         // who runs each leg; DEERSEAT: the reindeer
    int32_t x[2], v[2];             // where the candy cane is (ONEs from the start line), and how fast it goes
    int32_t leg[2], since[2];       // the leg now, and the frame it started
    int32_t stop[2], grab[2];       // frames of a fumble left; what the next runner pressed: NONE, GOOD, EARLY
    int32_t said[2], said_at[2];    // the last pass, for the picture: GOOD, EARLY or NONE, and when
    int32_t finish[2], first;       // frame + 1 a team crossed the line, and the first one
    int32_t time[MAXP];             // everyone's leg time in frames
    uint8_t ran[MAXP];              // how many legs they finished
    int32_t fast, fast_who;         // the fastest leg a person ran (frames, 0: none yet) and who, for the results page (0140)
} Relay;

static int total(const Relay *g) { return g->legs * g->len; }
static int end_of(const Relay *g, int leg) { return (leg + 1) * g->len * ONE; }
static int person(const Match *m, int p) { return p >= 0 && m->here[p]; } // a person runs it, else the reindeer
static int receiver(const Relay *g, int t) { return g->leg[t] + 1 < g->legs ? g->runner[t][g->leg[t] + 1] : DEERSEAT; }
static int self_pass(const Relay *g, int t, int leg) { return leg + 1 < g->legs && g->runner[t][leg] >= 0 && g->runner[t][leg + 1] == g->runner[t][leg]; } // a team of one passes to itself
static int to_go(const Relay *g, int t) { return (end_of(g, g->leg[t]) - g->x[t]) / ONE; } // pixels to the next runner

static void start(void *state, Match *m) {
    Relay *g = state;
    int n[2] = { 0, 0 };
    int8_t order[2][MAXP];
    for (int p = 0; p < MAXP; p++) if (m->here[p]) { int t = m->teams ? m->team[p] & 1 : 0; order[t][n[t]++] = (int8_t)p; }
    for (int t = 0; t < 2; t++) for (int i = n[t] - 1; i > 0; i--) { int j = rnd(m, i + 1); int8_t k = order[t][i]; order[t][i] = order[t][j]; order[t][j] = k; }
    g->legs = n[0] > n[1] ? n[0] : n[1];
    if (g->legs < 2) g->legs = 3; // one each: you, the reindeer, you
    g->len = clampi(1800 / g->legs, 360, 600);
    for (int t = 0; t < 2; t++)
        for (int i = 0; i < g->legs; i++)
            g->runner[t][i] = n[t] == 1 && n[!t] == 1 ? (i == 1 ? DEERSEAT : order[t][0]) : n[t] ? order[t][i % n[t]] : DEERSEAT; // the smaller team takes turns (0137)
    for (int t = 0; t < 2; t++) g->v[t] = JOG;
}

static void score(Relay *g, Match *m) {
    for (int p = 0; p < MAXP; p++) {
        int t = m->teams ? m->team[p] & 1 : 0;
        m->score[p] = g->finish[t] ? 1000000 - g->finish[t] : g->x[t] / ONE;
        m->shown[p] = g->finish[t]; // the team's time (0: not over the line)
        int run = g->ran[p] * g->len, frames = g->time[p];  // pixels and frames of their legs, the one they are on now too
        if (!g->finish[t] && g->runner[t][g->leg[t]] == p) { run += (g->x[t] - g->leg[t] * g->len * ONE) / ONE; frames += m->tick + 1 - g->since[t]; }
        // the results page shows m->own[p] as a time in frames, "12.4 s", fastest first (GameDef .own_time, 0134)
        int legs = g->ran[p] + (run > g->ran[p] * g->len); // legs they ran, the one cut short too
        m->own[p] = frames > 0 && run > 0 ? (int)((int64_t)frames * legs * g->len / run) : OWN_NONE; // their split: the time for their leg(s)
    }
}

static void pass(Relay *g, Match *m, int t) { // the runner reaches the next one
    int was = g->runner[t][g->leg[t]];
    if (was >= 0) { g->time[was] += m->tick + 1 - g->since[t]; g->ran[was]++; }
    if (was >= 0 && m->here[was] && (!g->fast || m->tick + 1 - g->since[t] < g->fast)) { g->fast = m->tick + 1 - g->since[t]; g->fast_who = was; } // only counted
    g->since[t] = m->tick + 1;
    if (g->leg[t] + 1 >= g->legs) { // over the line
        g->finish[t] = m->tick + 1;
        if (!g->first) g->first = m->tick + 1;
        g->x[t] = total(g) * ONE;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && (m->teams ? m->team[p] & 1 : 0) == t) sfx(m, g->first == g->finish[t] ? SFX_WIN : SFX_CHEER, p);
        return;
    }
    g->x[t] = end_of(g, g->leg[t]);
    g->leg[t]++;
    int r = g->runner[t][g->leg[t]];
    if (r == was && was >= 0) { g->grab[t] = NONE; return; } // passed to yourself: keep running as you were
    g->said[t] = person(m, r) ? g->grab[t] : NONE;
    g->said_at[t] = m->tick + 1;
    if (!person(m, r)) g->v[t] = DEER;
    else if (g->grab[t] == GOOD) { g->v[t] = BOOST; sfx(m, SFX_PERFECT, r); }
    else if (g->grab[t] == EARLY) { g->v[t] = JOG; g->stop[t] = STOP; sfx(m, SFX_MISS, r); }
    else { g->v[t] = JOG * 2; sfx(m, SFX_WHOOSH, r); }
    g->grab[t] = NONE;
}

static void run(Relay *g, Match *m, int t) {
    if (g->finish[t]) return;
    int p = g->runner[t][g->leg[t]], r = receiver(g, t), d = to_go(g, t);
    // the next runner's A: only near the handoff, and only the first press counts
    if (person(m, r) && r != p && g->grab[t] == NONE && (m->pressed[r] & BTN_A) && d <= FAR) {
        g->grab[t] = d <= NEAR ? GOOD : EARLY;
        sfx(m, d <= NEAR ? SFX_SELECT : SFX_BACK, r);
    }
    if (g->stop[t]) { g->stop[t]--; return; } // picking up the cane
    if (person(m, p)) {
        if (m->pressed[p] & BTN_A) { int top = g->v[t] > CAP ? g->v[t] : CAP; g->v[t] = clampi(g->v[t] + KICK, 0, top); }
        g->v[t] -= (g->v[t] - JOG + 31) / 32;
        if (g->v[t] < JOG) g->v[t] = JOG;
    } else g->v[t] += (DEER - g->v[t]) / 16;
    g->x[t] += g->v[t];
    if (g->x[t] >= end_of(g, g->leg[t]) - 6 * ONE) pass(g, m, t);
}

static void step(void *state, Match *m) {
    Relay *g = state;
    for (int t = 0; t < 2; t++) run(g, m, t);
    score(g, m);
    if ((g->finish[0] && g->finish[1]) || (g->first && m->tick + 1 - g->first >= AFTER)) m->over = 1;
}

// ---- the picture
static const Match both = { .teams = 1, .team = { 0, 1 } }; // the colors of the teams themselves
#define OUTLINE RGB(40, 40, 72)
static const char *const deer_run[2][12] = {
    { "..........n..n..", "..........nn.n..", "...........nnn..", "..........NNNN..", "..........NkNNNR", ".n........NNNN..",
      ".NNNNNNNNNNNN...", ".NNNNNNNNNRYt...", "..NNNNNNNNNNt...", "..NtttttttNN....", "..N.N....N.N....", "..n.n....n.n...." },
    { "..........n..n..", "..........nn.n..", "...........nnn..", "..........NNNN..", "..........NkNNNR", ".n........NNNN..",
      ".NNNNNNNNNNNN...", ".NNNNNNNNNRYt...", "..NNNNNNNNNNt...", "..NtttttttNN....", ".N...N..N...N...", "n.....nn.....n.." },
};
static const char *const antlers[] = { "n.n......n.n", ".nn......nn.", "..n......n.." };
static const char *const cane[] = { ".RR.", "R..w", "w..R", "R...", "w...", "R...", "w..." };
static const char *const tree[] = { "...g...", "..gGg..", ".gGGGg.", "..gGg..", ".gGGGg.", "gGGGGGg", "...n..." };

static int team_of(const Match *m, int p) { return m->teams ? m->team[p] & 1 : 0; }
static int cam_of(const Relay *g, int t) { return clampi(g->x[t] / ONE - 84, -24, total(g) - 150); }

static void draw_deer(int x, int gy, int frame, int flip) { art(deer_run[frame & 1], 12, x, gy - 6, flip); }
static void draw_person(const Match *m, int p, int frame, int x, int gy, int flip, int me) {
    mini(m, p, frame, x, gy - 8, flip, me);
    art(antlers, 3, x, gy - 17, 0); // everyone is a reindeer today
}

static void draw_lane(const Relay *g, const Match *m, int t, int me) {
    int y0 = TOP + t * LANE, cam = cam_of(g, t), gy = y0 + 60, end = total(g), cur = g->leg[t];
    char s[40];
    rect(0, y0, GW, 24, t ? RGB(150, 186, 228) : RGB(168, 196, 232)); // the sky
    rect(0, y0 + 24, GW, 16, t ? RGB(170, 202, 236) : RGB(188, 210, 240));
    for (int i = -1; i < 5; i++) { int hx = i * 80 - (cam / 4) % 80 + 40; disc(hx, y0 + 42, 52, 14, RGB(222, 232, 246)); } // hills
    for (int i = -1; i < 6; i++) { int tx = i * 46 - (cam / 2) % 46 + 20; art(tree, 7, tx, y0 + 35 + (i + cam / 2 / 46) % 2 * 2, 0); }
    rect(0, y0 + 40, GW, 34, RGB(240, 244, 252)); // snow
    rect(0, y0 + 50, GW, 16, RGB(214, 226, 242)); // the track
    rect(0, y0 + 50, GW, 1, RGB(176, 192, 222)); rect(0, y0 + 65, GW, 1, RGB(176, 192, 222));
    for (int k = (cam > 0 ? cam / 50 : 0) * 50; k < cam + GW; k += 50) if (k > 0 && k < end) rect(k - cam, y0 + 66, 1, 3, RGB(176, 192, 222));
    for (int i = 0; i + 1 < g->legs; i++) { // the handoffs: yellow, then green
        int b = (i + 1) * g->len - cam;
        if (b < -NEAR || b - FAR > GW || self_pass(g, t, i)) continue; // no handoff zone when you pass to yourself
        shade(b - FAR, y0 + 51, FAR - NEAR, 14, RGB(248, 216, 64), 20);
        shade(b - NEAR, y0 + 51, NEAR, 14, RGB(64, 200, 96), 20);
        rect(b, y0 + 48, 1, 20, color_of(&both, t));
    }
    rect(-cam, y0 + 50, 2, 16, RGB(248, 248, 248)); // the start line
    if (end - cam < GW + 8) { // the finish: a checkered banner
        int fx = end - cam;
        for (int k = 0; k < 7; k++) for (int j = 0; j < 2; j++) rect(fx - 1 + j * 2, y0 + 51 + k * 2, 2, 2, (k + j) % 2 ? RGB(24, 24, 40) : RGB(248, 248, 248));
        rect(fx - 14, y0 + 20, 2, 46, RGB(112, 72, 40)); rect(fx + 14, y0 + 20, 2, 46, RGB(112, 72, 40));
        for (int k = 0; k < 14; k++) for (int j = 0; j < 2; j++) rect(fx - 12 + k * 2, y0 + 20 + j * 3, 2, 3, (k + j) % 2 ? RGB(24, 24, 40) : RGB(248, 248, 248));
    }
    // the others: waiting at their leg (each person once), or done at the end of theirs
    for (int i = 0; i < g->legs; i++) {
        if (i == cur) continue; // the runner comes last
        int p = g->runner[t][i], dup = 0, waiting = i > cur;
        if (waiting) for (int j = cur; j < i; j++) dup |= g->runner[t][j] == p;
        else for (int j = i + 1; j < g->legs; j++) dup |= g->runner[t][j] == p;
        if (dup) continue;
        int x = (waiting ? i * g->len + 6 : (i + 1) * g->len - 30) - cam, fy = waiting ? gy : gy - 10;
        if (x < -16 || x > GW + 16) continue;
        if (!person(m, p)) { draw_deer(x, fy, 0, waiting); continue; }
        if (waiting && i == cur + 1) { // the next one: get ready
            int d = to_go(g, t), on = d <= FAR;
            if (on && g->grab[t] == NONE) ellipse(x, gy - 1, 12, 5, d <= NEAR ? RGB(48, 200, 80) : RGB(248, 200, 32));
            draw_person(m, p, on ? MINI_SIDE + (g->grab[t] == EARLY ? 0 : walk_frame(m->tick * 2)) : MINI_SIDE, x, gy, !on, me);
            if (on && g->grab[t] == NONE && d <= NEAR) text(x, gy - 30, "A!", GREEN);
            else if (g->grab[t] == EARLY) text(x, gy - 30, "Oops", RED);
            else if (g->grab[t] == GOOD) text(x, gy - 30, "Yes!", YELLOW);
            continue;
        }
        draw_person(m, p, waiting ? MINI_SIDE : g->finish[t] ? MINI_CHEER : MINI_DOWN, x, fy - (!waiting && g->finish[t] ? m->tick / 8 % 2 * 2 : 0), waiting, me);
    }
    // the runner with the cane
    int p = g->runner[t][cur], x = g->x[t] / ONE - cam, fast = g->v[t] > 360;
    if (g->finish[t]) x = end - cam + 10;
    if (!g->finish[t] && fast) for (int k = 0; k < 3; k++) rect(x - 14 - k * 5 - m->tick % 4, gy - 12 + k * 4, 6, 1, RGB(248, 248, 248)); // whoosh
    if (!g->finish[t] && g->v[t] > JOG && !g->stop[t] && m->tick % 6 < 3) sprite(&art_puff, m->tick / 6 % 3, x - 8, gy - 1, 0);
    if (!person(m, p)) draw_deer(x, gy, g->finish[t] ? 0 : g->x[t] / ONE / 6, 0);
    else {
        int frame = g->finish[t] ? MINI_CHEER : g->stop[t] ? MINI_HIT : MINI_SIDE + walk_frame(g->x[t] / ONE * 3 / 2);
        draw_person(m, p, frame, x, gy - (g->finish[t] ? m->tick / 8 % 2 * 2 : 0), 0, me);
    }
    if (g->stop[t]) art(cane, 7, x + 10, gy - 4 - abs(isin(g->stop[t] * 6)) / 40, 0); // dropped
    else if (!g->finish[t]) art(cane, 7, x + 7, gy - 10, 0);
    // what just happened
    int age = m->tick - g->said_at[t];
    if (g->said[t] && age < 70 && !g->finish[t]) {
        const char *w = g->said[t] == GOOD ? "Great pass!" : "Fumble!";
        int tw = text_width(w) + 10;
        rect(150 - tw / 2, y0 + 22, tw, 15, OUTLINE);
        text(150, y0 + 30, w, g->said[t] == GOOD ? YELLOW : RED);
    }
    // the lane's label: the team, and the leg
    int mine = me >= 0 && m->here[me] && team_of(m, me) == t;
    rect(0, y0, 4, 74, color_of(&both, t));
    if (g->finish[t]) snprintf(s, sizeof s, "%s: %s!", t ? "Blue" : "Red", g->finish[t] == g->first ? "First" : "Finished");
    else snprintf(s, sizeof s, "%s leg %d/%d: %s", t ? "Blue" : "Red", (int)cur + 1, (int)g->legs, me >= 0 && p == me ? "You!" : person(m, p) ? names[m->who[p]] : "Reindeer");
    int w = text_width(s) + 8;
    rect(6, y0 + 2, w, 14, shade_of(&both, t));
    text_at(10, y0 + 9, s, mine ? YELLOW : WHITE);
    rect(0, y0 + 74, GW, 2, OUTLINE);
}

static void draw_bar(const Relay *g, int me_team) { // the whole race at the top
    rect(0, 0, GW, TOP, OUTLINE);
    int x0 = 14, w = 200, end = total(g);
    rect(x0, 7, w, 2, RGB(176, 192, 222));
    for (int i = 1; i < g->legs; i++) rect(x0 + w * i / g->legs, 5, 1, 6, RGB(176, 192, 222));
    for (int k = 0; k < 3; k++) for (int j = 0; j < 2; j++) rect(x0 + w + 2 + j * 3, 2 + k * 4, 3, 4, (k + j) % 2 ? RGB(24, 24, 40) : RGB(248, 248, 248));
    for (int i = 0; i < 2; i++) {
        int t = me_team < 0 ? i : i ? me_team : !me_team, y = t ? 10 : 5; // yours on top; red a bit above the line, blue below
        int x = x0 + (int)((int64_t)g->x[t] / ONE * w / end);
        disc(x, y, 4, 4, shade_of(&both, t)); disc(x, y, 3, 3, color_of(&both, t));
    }
}

static void draw(const void *state, const Match *m, int me) {
    const Relay *g = state;
    int mine = me >= 0 && m->here[me] ? team_of(m, me) : -1;
    draw_bar(g, mine);
    for (int t = 0; t < 2; t++) draw_lane(g, m, t, me);
    rect(0, TOP + 2 * LANE - 2, GW, GH - TOP - 2 * LANE + 2, OUTLINE);
    if (mine < 0) return;
    // your own line at the bottom
    const char *say = "";
    char s[48];
    int t = mine, cur = g->leg[t], ink = WHITE, later = -1, done = 0;
    for (int i = 0; i < g->legs; i++) if (g->runner[t][i] == me) { if (i > cur && later < 0) later = i; if (i < cur) done = 1; }
    if (g->finish[t]) { say = g->finish[t] == g->first ? (g->finish[!t] == g->first ? "A tie!" : "Your team won!") : "Finished!"; ink = YELLOW; }
    else if (g->runner[t][cur] == me) {
        say = g->stop[t] ? "Fumbled! Picking it up..." : m->tick - g->since[t] < 50 && g->said[t] == GOOD ? "Great start! Mash A!" : "Mash A to run!";
        ink = g->stop[t] ? RED : YELLOW;
    } else if (later == cur + 1) {
        int d = to_go(g, t);
        if (g->grab[t] == EARLY) { say = "Too early! You'll fumble"; ink = RED; }
        else if (g->grab[t] == GOOD) { say = "Got it! Get ready to mash!"; ink = GREEN; }
        else if (d <= NEAR) { say = "NOW! Press A!"; ink = GREEN; }
        else if (d <= FAR) { say = "Wait for the green..."; ink = YELLOW; }
        else say = "You're next! A on the green";
    } else if (later > 0) { snprintf(s, sizeof s, "You run leg %d. Get ready!", later + 1); say = s; }
    else if (done) say = "Cheer on your team!";
    text(120, 173, say, ink);
}

// ---- the game picker and the how-to
static void icon(int x, int y, int tick) { // a reindeer runs over the green handoff to a waiting friend
    int k = tick % 96, rx = x + 6 + k / 3;
    rect(x, y, 48, 18, RGB(168, 196, 232));
    rect(x, y + 18, 48, 14, RGB(240, 244, 252));
    rect(x, y + 22, 48, 8, RGB(214, 226, 242));
    shade(x + 20, y + 23, 10, 6, RGB(248, 216, 64), 20);
    shade(x + 30, y + 23, 10, 6, RGB(64, 200, 96), 20);
    art(tree, 7, x + 6, y + 13, 0); art(tree, 7, x + 42, y + 12, 0);
    disc(x + 41, y + 26, 3, 2, RGB(56, 112, 232)); rect(x + 39, y + 14, 5, 10, RGB(56, 112, 232)); disc(x + 41, y + 12, 3, 3, RGB(248, 208, 168)); // the friend
    art(antlers, 3, x + 41, y + 8, 0);
    if (rx > x + 34) rx = x + 34;
    art(deer_run[k / 4 & 1], 12, rx, y + 20, 0);
    art(cane, 7, rx + 9, y + 18, 0);
}

static uint32_t luck(const Match *m, int p, int k) { uint32_t h = (m->seed ^ (uint32_t)k * 2246822519u) + (uint32_t)(p + 1) * 2654435761u; h = (h ^ h >> 15) * 3266489917u; return (h ^ h >> 13) & 0xFFFF; }
// mash every 'every' frames; as the next runner, press A that many pixels before the handoff (0: never)
static int act(const Relay *g, const Match *m, int p, int every, int phase, int at) {
    int t = team_of(m, p), cur = g->leg[t];
    if (g->finish[t]) return 0;
    if (g->runner[t][cur] == p) return !g->stop[t] && (m->tick + phase) % every == 0 ? BTN_A : 0;
    if (receiver(g, t) == p && g->grab[t] == NONE && at && to_go(g, t) <= at) return m->held[p] & BTN_A ? 0 : BTN_A;
    return 0;
}
// A weak CPU: mashes a bit slower than a person, takes a breather now and then, and gets about half the handoffs right.
// Its form for this game (0144, cpu_form -2 to 2): each step mashes about 1/8 faster or slower and gets 6 in 100 more or fewer handoffs right
static int cpu(const void *state, const Match *m, int p) {
    const Relay *g = state;
    int form = cpu_form(m, p), t = team_of(m, p), every = 8 + (int)(luck(m, p, 1) % 3), plan = (int)(luck(m, p, 50 + g->leg[t]) % 100);
    every -= form * every / 8;
    if (luck(m, p, m->tick / 90 + 100) % 100 < 20) every += 5; // tired for a moment
    int at = plan < 50 + form * 6 ? 10 + (int)(luck(m, p, 70 + g->leg[t]) % 26) : plan < 78 ? 46 + (int)(luck(m, p, 90 + g->leg[t]) % 24) : 0;
    return act(g, m, p, every, (int)(luck(m, p, 2) % 8), at);
}
// line 0: everyone mashes, line 1: perfect passes on the green, line 2: too early on the yellow
static int demo(const void *state, const Match *m, int p, int line) {
    const Relay *g = state;
    if (line < 0) return cpu(state, m, p);
    return act(g, m, p, 6 + p % 2, p, line == 1 ? 24 : line == 2 ? 64 : 0);
}

static int result(const void *state, const Match *m, int p, char *t, int size) { // the team's time, on top of its column
    int f = m->shown[p];
    (void)state;
    if (!f) { snprintf(t, size, "-"); return 1; } // not over the line
    snprintf(t, size, "%d.%02d s", f / 60, f % 60 * 100 / 60);
    return 1;
}

// The results page's fun line (0140): the fastest leg anyone ran
static int fun(const void *state, const Match *m, char *t, int size) {
    const Relay *g = state;
    if (!g->fast) return 0;
    int c = g->fast * 100 / 60;
    snprintf(t, size, "Fastest leg: %s, %d.%02d s", names[m->who[g->fast_who]], c / 100, c % 100);
    return 1;
}

const GameDef game_relay = { "Reindeer Relay", "Run, then pass the cane!", { "A: Mash to run your leg", "A on the green: a fast start", "A on the yellow: you fumble" },
                             10, 0, SONG_HORSE, GAME(Relay), start, step, draw, TEAMS_ALWAYS, icon, demo, cpu, .result = result, .balance = 1, .unused = BTN_B,
                             .own = "s", .own_time = 1, .best = BEST_OWN, .fun = fun }; // the best: your split, as on the results page (a time: smaller is better)
