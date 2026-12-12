// Checks on the Mac, no Miyoo needed.
//   test GAME [PICTURE_DIR]   one game: random buttons with 2 and with the most players, people leaving, replays, and pictures
//   test net                  up to 10 players over a simulated bad Wi-Fi: everyone must see exactly the same game. Also lost connections, pauses and the host's choices (decision 0127)
#include <assert.h>
#include <time.h>
#include "net.h"

static uint32_t dice = 12345;
static int roll(int n) { dice ^= dice << 13; dice ^= dice >> 17; dice ^= dice << 5; return dice % n; }

static void picture(const Room *r, int me, const char *dir, const char *name) {
    char path[600];
    room_draw(r, me);
    if (!dir) return;
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE *f = fopen(path, "wb");
    fprintf(f, "P6 %d %d 255\n", GW, GH);
    for (int i = 0; i < GW * GH; i++) { int c = small[i]; fputc((c >> 11) * 255 / 31, f); fputc((c >> 5 & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); }
    fclose(f);
}
// Holds a direction for a while, sometimes with L or R, and taps A, B, X and Y.
static int buttons(int p, int f) {
    static int dir[MAXP], until[MAXP];
    if (f >= until[p] || f < 5) { static const uint16_t d[12] = { 0, 1, 2, 4, 8, 5, 6, 9, 10, BTN_L, BTN_R, BTN_L | BTN_RIGHT }; dir[p] = d[roll(12)]; until[p] = f + 5 + roll(40); }
    return dir[p] | (roll(7) == 0 ? BTN_A : 0) | (roll(12) == 0 ? BTN_B : 0) | (roll(20) == 0 ? BTN_X : 0) | (roll(20) == 0 ? BTN_Y : 0);
}

static int test_teams; // one_game() in teams: 1 random, 2 chosen by hand, seat 1 alone against everyone (0142, .add_up)
static void one_game(int g, int n, int leave, const char *dir) {
    static Room r, was, again;
    static Row log[32];
    static uint16_t before[GW * GH];
    char name[80];
    int f = 0, t = 0, shots = 0;
    double slow = 0, spent = 0;
    int most = 0, dir_ok = g & ENDLESS ? 100 : 0;
    int moved = 0;
    room_start(&r, 77 + n, g);
    r.team_mode = test_teams;
    int cap = strcmp(games[g & 31]->name, "Find the Elf") ? 11 : 30; // Find the Elf has no clock: 10 random button-mashers can take long (0143)
    for (; f < 60 * 60 * cap; f++) {
        Row row = { .present = (1 << n) - 1 };
        for (int p = 0; p < n; p++) row.in[p] = f == 0 ? p : leave == 2 ? 0 : buttons(p, f);
        if (leave == 3) { // the same people, but in seats 0, 9, 8, ...: what happens after others left the room
            Row far = { .present = 1 };
            far.in[0] = row.in[0];
            for (int p = 1; p < n; p++) { far.present |= 1 << (MAXP - p); far.in[MAXP - p] = row.in[p]; }
            row = far;
        }
        if (leave == 1 && r.phase == PLAY) for (int p = 1; p < n; p++) if (r.m.tick > 400 + p * 300 || !r.seat[p].on) row.present &= ~(1 << p);
        if (r.phase == LOBBY) for (int p = 0; p < MAXP; p++) if (f) row.in[p] = p == 0 && f == 40 ? BTN_A : 0;
        if (r.phase == TEAMS) for (int p = 0; p < MAXP; p++) row.in[p] = f & 1 ? BTN_A : 0;
        if (r.phase == TEAMS && f % 16 == 0 && !moved) { moved = 1; for (int p = 0; p < MAXP; p++) r.seat[p].side = p != 1; } // before the copy for the replays
        if (r.phase == RESULT) memset(row.in, 0, sizeof row.in);
        if (r.phase == HOWTO) for (int p = 0; p < MAXP; p++) row.in[p] = f & 1 ? BTN_A : 0;
        if (f % 16 == 0) was = r;
        log[f % 16] = row;
        int phase = r.phase;
        clock_t c = clock();
        room_step(&r, &row);
        double ms = (clock() - c) / 1000.0;
        if (phase == HOWTO && r.phase != HOWTO && r.m.teams && (games[g & 31]->balance || games[g & 31]->add_up) && team_count(&r.m, 0) != team_count(&r.m, 1) && r.m.players < games[g & 31]->max) { printf("%s: the room didn't even out the teams with a CPU\n", game_name(g)); exit(1); }
        if (phase == PLAY) { spent += ms; if (ms > slow) slow = ms; t = r.m.tick; if (r.m.points < most) { printf("%s: the points went down\n", game_name(g)); exit(1); } most = r.m.points; }
        if (f % 16 == 15) { // replay 16 frames: first with wrong buttons, then the right ones
            again = was;
            for (int k = 0; k < 16; k++) { Row bad = log[k]; bad.in[n - 1] ^= BTN_A | BTN_RIGHT; room_step(&again, &bad); }
            again = was;
            for (int k = 0; k < 16; k++) room_step(&again, &log[k]);
            if (memcmp(&again, &r, sizeof r)) { printf("%s: a replay gave a DIFFERENT game (frame %d). Is there a static, global or uninitialized variable in step()?\n", game_name(g), f); exit(1); }
        }
        if (f % 97 == 0) { // drawing must not change anything, and must fill the whole picture
            again = r;
            fill(0x1234); room_draw(&r, f % 3 ? (f / 97) % MAXP : -1); memcpy(before, small, sizeof small);
            fill(0xEDCB); room_draw(&r, f % 3 ? (f / 97) % MAXP : -1);
            if (memcmp(before, small, sizeof small)) { printf("%s: draw() leaves old pixels or isn't the same twice (frame %d)\n", game_name(g), f); exit(1); }
            if (memcmp(&again, &r, sizeof r)) { printf("%s: draw() changed the state\n", game_name(g)); exit(1); }
        }
        static const int at[6] = { 60, 400, 900, 1500, 2400, 3600 };
        if (dir && !leave && r.phase == PLAY && shots < 6 && r.m.tick == at[shots]) { snprintf(name, sizeof name, "%dp-%d", n + dir_ok, at[shots++]); picture(&r, 0, dir, name); }
        if (dir && !leave && r.phase == HOWTO && r.timer == 20) { snprintf(name, sizeof name, "%dp-howto", n + dir_ok); picture(&r, 1, dir, name); }
        if (dir && !leave && r.phase == FINISH && r.timer == 50) { snprintf(name, sizeof name, "%dp-finish", n + dir_ok); picture(&r, 0, dir, name); }
        if (r.phase == RESULT && r.timer == 100) {
            const GameDef *d = games[g & 31];
            char fun[64] = "";
            if (!leave) scores_add(&r, 0); // bests, wins, "Your best" (0140): seat 0 is this Miyoo
            if (d->fun && d->fun(r.state, &r.m, fun, sizeof fun) && text_width(fun) > 200) printf("  the fun line is too wide: %d pixels of 200: %s\n", text_width(fun), fun);
            if (dir && !leave) { snprintf(name, sizeof name, "%dp-result", n + dir_ok); picture(&r, 0, dir, name); }
            break;
        }
    }
    printf("  %2d players%s%s: %d s", n, test_teams == 1 ? " in random teams" : test_teams == 2 ? " in teams 1 against the rest" : "", leave == 1 ? ", all but one leave" : leave == 2 ? ", nobody presses anything" : leave == 3 ? ", far seats" : "", t / 60);
    if (r.m.endless) printf(", ENDLESS: %d points", (int)r.m.points);
    else if (games[g & 31]->together) printf(", %d stars", (int)r.m.stars);
    else { printf(", scores"); for (int p = 0; p < MAXP; p++) if (r.m.here[p] || p < n) printf(" %d", (int)r.m.score[p]); }
    printf("; step %.3f ms on average, %.2f at most (with the sanitizers)\n", t ? spent / t : 0, slow);
    if (leave == 2 && (!strcmp(games[g & 31]->name, "Ping Pong") || !strcmp(games[g & 31]->name, "Find the Elf"))) { assert(r.phase == PLAY && t > 60 * 600 && !r.m.score[0] && !r.m.score[1]); return; } // no clock: it waits for the serve, or for someone to find the elf (0127)
    if (r.phase != RESULT) { printf("%s NEVER ENDS\n", game_name(g)); exit(1); }
    if (r.m.endless && leave == 2 && t > 120 * 60) { printf("%s: nobody presses anything, and it goes on for more than 2 minutes\n", game_name(g)); exit(1); }
}

// "Play again" (0134): the host chooses it on a single game's results and everyone presses A. change: 0 the same people, 1 the last one leaves on the results, 2 someone joins there.
// The same game and teams with a new run; with nobody gone or new also exactly the same CPUs. Random teams stay at most one apart, and an .even game (Curling) even
static void again_story(int g, int n, int change) {
    static Room r;
    const GameDef *d = games[g];
    Row row = { .present = (1 << n) - 1 };
    int side[MAXP], cpu[MAXP], run, f;
    room_start(&r, 31 + n + change, g);
    for (int p = 0; p < n; p++) row.in[p] = p;
    room_step(&r, &row); memset(row.in, 0, sizeof row.in);
    for (f = 0; f < 40; f++) room_step(&r, &row);
    if (d->teams == TEAMS_CAN && n > 2) r.team_mode = 1; // random teams
    row.in[0] = BTN_A; room_step(&r, &row); row.in[0] = 0;
    for (f = 0; f < 60 * 60 * 3 && r.phase != RESULT; f++) {
        for (int p = 0; p < MAXP; p++) row.in[p] = r.phase == HOWTO && f & 1 ? BTN_A : 0;
        if (r.phase == PLAY && r.m.tick > 120) r.m.over = 1; // the end of the game doesn't matter here
        room_step(&r, &row);
    }
    memset(row.in, 0, sizeof row.in);
    assert(r.phase == RESULT && r.party_at < 0);
    for (int p = 0; p < MAXP; p++) { side[p] = r.seat[p].on ? r.seat[p].side : -1; cpu[p] = r.seat[p].on && r.seat[p].cpu ? r.seat[p].cursor : -1; }
    run = r.run;
    if (change == 1) row.present &= ~(1 << (n - 1));
    if (change == 2) { int p = 0; while (p < MAXP && r.seat[p].on) p++; if (p == MAXP) return; row.present |= 1 << p; row.in[p] = pick_order[9 - p % 10]; room_step(&r, &row); row.in[p] = 0; }
    for (f = 0; f < 400; f++) room_step(&r, &row);
    row.in[0] = BTN_RIGHT; room_step(&r, &row); row.in[0] = 0; room_step(&r, &row);
    assert(r.again == 1);
    for (int p = 0; p < MAXP; p++) row.in[p] = BTN_A;
    room_step(&r, &row); memset(row.in, 0, sizeof row.in);
    for (f = 0; f < 5 && r.phase == RESULT; f++) room_step(&r, &row);
    int total = people(&r);
    if (total < 2 || total > d->max) { assert(r.phase == LOBBY); return; } // too few or too many: the lobby
    if (d->even && r.m.teams && r.phase == LOBBY) return; // Curling that can't be made even: the lobby
    assert(r.phase == HOWTO && r.game == g && r.run != run && r.m.players == total);
    int a = team_count(&r.m, 0), b = team_count(&r.m, 1);
    if (!change) for (int p = 0; p < MAXP; p++) assert(side[p] == (r.seat[p].on ? r.seat[p].side : -1) && cpu[p] == (r.seat[p].on && r.seat[p].cpu ? r.seat[p].cursor : -1));
    if (r.m.teams) assert(a && b && abs(a - b) <= 1);
    if (r.m.teams && (d->even || (d->balance && total < d->max))) assert(a == b);
    if (!r.m.teams) assert(!a || !b); // everyone for themselves stays that way
}
static void again_stories(int g) {
    const GameDef *d = games[g];
    for (int change = 0; change < 3; change++) {
        again_story(g, 2, change);
        if (d->max > 3) { again_story(g, 3, change); again_story(g, 4, change); }
        if (d->max > 5) again_story(g, d->max - 1, change);
    }
}

static void alone_story(int g, int at) { // the only other person leaves during the how-to or 3-2-1: back to the lobby, no game, no results for one
    static Room r;
    Row row = { .present = 3, .in = { 0, 1 } };
    room_start(&r, 9, g);
    room_step(&r, &row); memset(row.in, 0, sizeof row.in);
    for (int f = 0; f < 40; f++) room_step(&r, &row);
    row.in[0] = BTN_A; room_step(&r, &row); row.in[0] = 0;
    for (int f = 0; f < 600 && r.phase != at; f++) { row.in[0] = row.in[1] = r.phase == HOWTO && f & 1 ? BTN_A : 0; room_step(&r, &row); }
    assert(r.phase == at);
    row.present = 1; memset(row.in, 0, sizeof row.in);
    for (int f = 0; f < 3; f++) room_step(&r, &row);
    assert(r.phase == LOBBY && people(&r) == 1);
}

// ---- the simulated Wi-Fi
typedef struct { int at, from, to, size; void *data; } Packet;
static Packet air[20000];
static int in_air, now_ms, bytes, packets;
static int patient; // the host is far away, see LATE_MAX
static struct Wifi { int delay, jitter, loss, hiccup; } wifi; // ms, ms, percent, one in this many packets waits 150 ms more
static Net net[MAXP];
static int ids[MAXP], owner[64], cut[MAXP]; // everyone's address, whose address it is, and who is out of reach
static void air_send(void *ctx, int to, const void *d, int size) {
    int from = *(int *)ctx;
    packets++; bytes += size;
    if (roll(100) < wifi.loss || cut[owner[from]]) return;
    assert(in_air < 20000);
    Packet *k = &air[in_air++];
    *k = (Packet){ now_ms + wifi.delay + roll(wifi.jitter + 1) + (wifi.hiccup && roll(wifi.hiccup) == 0 ? 150 : 0), from, to, size, malloc(size) };
    memcpy(k->data, d, size);
}
static void deliver(void) {
    for (int i = 0; i < in_air;) {
        if (air[i].at > now_ms) { i++; continue; }
        Packet k = air[i];
        air[i] = air[--in_air];
        int i = owner[k.to];
        if (net[i].status != NET_OFF && !cut[i] && ids[i] == k.to) net_receive(&net[i], k.from, k.data, k.size);
        free(k.data);
    }
}
static void network(int n, struct Wifi w, const char *what, int trouble, int cpus) { // cpus: the host adds 3, then one person joins in the lobby and one in the middle of a game, both in a CPU's seat
    static Room truth[HISTORY * 4];
    int checks = 0, wrong = 0, seconds = getenv("SECONDS_LONG") ? atoi(getenv("SECONDS_LONG")) : 60;
    wifi = w; in_air = now_ms = bytes = packets = 0; memset(truth, 0, sizeof truth);
    memset(net, 0, sizeof net);
    for (int i = 0; i < MAXP; i++) ids[i] = owner[i] = i;
    int begin[MAXP], played = 0, rejoined = 0, gone = 0, delayed = 0, lagged = 0; // frames with a delay, and with Match.lag (0134) in a game
    net_host(&net[0], air_send, &ids[0], 0, 0, 99); net[0].patient = patient;
    for (int i = 0; i < n; i++) begin[i] = cpus ? i * i * 5000 : i * 400;
    for (now_ms = 0; now_ms < seconds * 1000; now_ms++) {
        deliver();
        for (int i = 0; i < n; i++) {
            int ms = now_ms + i * 5, frame = (int)(ms * (int64_t)(60000 + i * 20) / 1000000); // screens differ a little: 60.00 to 60.18 a second
            if (frame == (int)((ms - 1) * (int64_t)(60000 + i * 20) / 1000000) || now_ms < begin[i]) continue;
            Net *me = &net[i];
            if (i && me->status == NET_OFF) net_join(me, air_send, &ids[i], i % 3, 100 + i); // some like the same character
            if (trouble && i == n - 1 && now_ms > 20000 && now_ms < 24000) continue; // one freezes for 4 seconds
            if (trouble && i == n - 2 && i && now_ms > 30000 && now_ms < 45000) continue; // one is switched off and joins again later
            if (trouble && i == n - 2 && i && now_ms >= 45000 && !rejoined) { rejoined = 1; net_join(me, air_send, &ids[i], 1, 100 + i); }
            int b = buttons(i, frame);
            if (me->status == NET_ON && me->live.phase == LOBBY) b = i ? frame & 16 ? BTN_A | BTN_RIGHT : 0 : humans(&me->live) >= (cpus ? 2 : n) ? b & BTN_A : 0;
            if (me->status == NET_ON && me->live.phase == LOBBY && i && me->live.seat[i].locked) b = 0;
            if (me->status == NET_ON && me->live.phase != LOBBY && me->live.phase != PLAY) b = frame & 16 ? BTN_A : 0; // everyone gets ready
            if (cpus && !i && frame < 200) b = frame % 10 ? 0 : frame == 40 ? BTN_UP : frame == 50 || frame == 70 || frame == 90 ? BTN_A : frame == 60 || frame == 80 ? BTN_RIGHT : frame == 100 ? BTN_B : 0;
            if (cpus && !i && frame == 150) assert(people(&me->live) == 4 && humans(&me->live) == 1);
            int old = me->basef;
            net_tick(me, b);
            if (i == 0) for (int f = old; f < me->basef; f++) if (f == me->basef - 1) truth[(f + 1) % (HISTORY * 4)] = me->base;
            if (me->live.phase == PLAY) played++;
            if (i == 0 && me->base.phase == PLAY && me->base.m.tick > 1) { delayed += me->delay > 0; lagged += me->base.m.lag[0] > 0; for (int p = 0; p < MAXP; p++) assert(me->base.m.lag[p] <= LAG_MAX && (!me->base.seat[p].cpu || !me->base.m.lag[p])); }
            if (i == 0 && now_ms > 40000 && now_ms < 44000) gone = humans(&me->live) == n && me->live.gone;
            if (i && me->status == NET_ON && me->basef != old && me->basef <= net[0].basef) {
                const Room *t = &truth[me->basef % (HISTORY * 4)];
                if (t->frame == me->basef) { checks++; wrong += memcmp(t, &me->base, sizeof *t) != 0; }
            }
        }
    }
    int on = 0, apart = 0;
    for (int i = 0; i < n; i++) { on += net[i].status == NET_ON; if (i && net[i].status == NET_ON && abs(net[i].livef - net[0].livef) > apart) apart = abs(net[i].livef - net[0].livef); }
    printf("  %2d players, %-22s: %d compared, %d different; host replays %.1f frames a second, deepest %d, too late %d; delay %d; joiner %.1f, deepest %d; at most %d frames apart; resyncs %d; host %d kB/s, %d packets/s\n", n, what, checks, wrong,
           net[0].replayed / (float)seconds, net[0].deepest, net[0].late, net[0].delay, net[1].replayed / (float)seconds, net[1].deepest, apart, abs(net[n - 1].resyncs), bytes / 1000 / seconds, packets / seconds);
    assert(!wrong && checks > 1000 && played > 1000 && apart <= 8 + (w.delay + w.jitter) / 16);
    assert(!delayed == !lagged); // the delay reaches the games as m->lag
    assert(on == n && gone == trouble);
    assert(humans(&net[0].live) == n && people(&net[0].live) == (cpus ? cpus : n));
    for (int i = 0; i < in_air; i++) free(air[i].data);
}

// ---- stories: what happens when people drop out, walk away or leave. n devices that behave normally, until the story changes something
static int n_dev, lazy[MAXP], press[MAXP], press_for[MAXP], waited, changes, counted, told_cpu;
static void run(int ms) {
    static int was;
    for (int end = now_ms + ms; now_ms < end; now_ms++) {
        deliver();
        for (int i = 0; i < n_dev; i++) {
            if ((now_ms + i * 5) * 60 / 1000 == (now_ms - 1 + i * 5) * 60 / 1000 || net[i].status == NET_OFF) continue;
            Net *me = &net[i];
            const Room *r = &me->live;
            int b = buttons(i, me->clock) & 15, tap = me->clock % 16 < 8 ? BTN_A : 0;
            if (me->status == NET_ON && me->seat >= 0 && r->phase != PLAY) b = r->phase == LOBBY ? i && !r->seat[me->seat].locked ? tap | BTN_RIGHT * !!tap : 0 : r->phase == COUNT ? 0 : tap;
            if (me->status == NET_ON && r->phase == PLAY && r->game < game_count && !strcmp(games[r->game]->name, "Ping Pong") && me->clock % 64 < 4) b |= me->clock & 64 ? BTN_B : BTN_A; // it waits for a pick and a serve (0146: also in Party Mode): A or B now and then
                                                                                                                       // (B too: a B kept down after a pause (.charge) waits for a new press)
            if (lazy[i]) b = 0;
            if (press_for[i]) { press_for[i]--; b = press[i]; }
            net_tick(me, b);
        }
        const Room *h = &net[0].live;
        waited |= h->wait; changes += !!(h->wait) != was; was = !!h->wait; counted |= h->thaw > 0 && !h->wait && !h->pause; told_cpu |= h->news == 3 && h->news_at > h->frame - 5;
    }
}
static void tap(int i, int b) { press[i] = b; press_for[i] = 8; run(400); }
static void until_(int phase, int line) {
    for (int k = 0; k < 8000 && net[0].live.phase != phase; k++) run(100);
    if (net[0].live.phase != phase) { const Room *r = &net[0].live; printf("line %d: phase %d, not %d. Waits for %x, gone %x, paused by %d\n", line, (int)r->phase, phase, waits(r), (int)r->gone, (int)r->pause); exit(1); }
}
#define until(phase) until_(phase, __LINE__)
static void fresh(void) { waited = changes = counted = told_cpu = 0; }
static void begin(int n, int game, struct Wifi w) {
    for (int i = 0; i < in_air; i++) free(air[i].data);
    wifi = w; in_air = now_ms = bytes = 0; n_dev = n;
    memset(net, 0, sizeof net); memset(lazy, 0, sizeof lazy); memset(cut, 0, sizeof cut); memset(press_for, 0, sizeof press_for);
    for (int i = 0; i < MAXP; i++) ids[i] = owner[i] = i;
    net_host(&net[0], air_send, &ids[0], 0, game, 99);
    for (int i = 1; i < n; i++) net_join(&net[i], air_send, &ids[i], i, 100 + i);
    run(3000);
    assert(humans(&net[0].live) == n);
    fresh();
}
static void move_house(int i) { static int next; next = next % 50 + 1; ids[i] = 10 + next; owner[ids[i]] = i; } // a new address
static void all_same(const char *what) { // after 1.5 good seconds: the host's game and everyone's, at the same frame
    static Room a;
    struct Wifi w = wifi;
    wifi = (struct Wifi){ 3, 3, 0, 0 };
    run(1500);
    int n = 0;
    for (int i = 1; i < n_dev; i++) if (net[i].status == NET_ON) {
        Net *x = net[0].basef < net[i].basef ? &net[0] : &net[i], *y = x == &net[0] ? &net[i] : &net[0];
        a = x->base;
        for (int f = x->basef; f < y->basef; f++) { Row r = y->rows[f & (HISTORY - 1)]; r.known = 0; for (int p = 0; p < MAXP; p++) if (!(r.present >> p & 1)) r.in[p] = 0; room_step(&a, &r); }
        assert(!memcmp(&a, &y->base, sizeof a) && abs(net[i].livef - net[0].livef) < 8 && !net[i].resyncs);
        n++;
    }
    wifi = w;
    printf("  ok: %s (%d devices the same)\n", what, n + 1);
}
static int seat_of(int i) { return net[i].seat; }
#define H net[0].live
static void stories(void) {
    struct Wifi good = { 3, 6, 0, 0 }, ok = { 6, 20, 2, 400 }, bad = { 15, 50, 10, 100 };
    begin(3, 0, ok); tap(0, BTN_A); until(PLAY); fresh();
    cut[1] = 1; run(1000); cut[1] = 0; run(3000);
    assert(!waited && !counted); all_same("1 second hiccup: no pause");

    run(8000); fresh(); // a 3 second drop
    cut[1] = 1; run(1800); assert(!H.wait);
    run(600); assert(H.wait == 1 << seat_of(1) && H.phase == PLAY && net[2].live.wait == H.wait);
    int s = seat_of(1), t = H.m.tick, chr = H.m.who[s], points = H.m.score[s];
    run(600); assert(H.m.tick == t && net[1].lost);
    cut[1] = 0; run(400); assert(H.wait);
    for (int k = 0; k < 20 && H.wait; k++) run(100); // back within 2.4 s: a lost first state copy is only sent again 0.5 to 2 s later, so the Wi-Fi's luck decides
    assert(!H.wait && H.thaw && H.m.tick == t && !net[1].lost); run(1000); assert(H.m.tick == t); run(1600);
    assert(H.m.tick > t && seat_of(1) == s && H.m.who[s] == chr && H.m.score[s] >= points && counted && changes == 2 && net[1].live.m.here[s]);
    all_same("3 second drop: pause, back, 3-2-1, same seat and score");

    t = H.m.tick; points = H.m.score[s]; fresh(); cut[1] = 1; run(120000); assert(H.wait && H.m.tick < t + 200 && net[1].status == NET_ON && net[1].lost);
    move_house(1); cut[1] = 0; run(1500); assert(!H.wait); run(1500);
    assert(seat_of(1) == s && H.m.here[s] && H.m.who[s] == chr && H.m.score[s] >= points && humans(&H) == 3 && changes == 2 && !told_cpu);
    all_same("gone for 2 minutes, back from a new address");

    fresh(); cut[1] = 1; run(2500); assert(!waited && told_cpu && H.seat[s].stand && net[2].live.seat[s].stand); t = H.m.tick; run(1000); assert(H.m.tick > t + 50);
    cut[1] = 0; run(1200); assert(!H.seat[s].stand && H.news == 4 && H.seat[s].helped && H.m.here[s] && !net[1].live.seat[s].stand);
    all_same("3rd drop: a CPU, no pause, and the place back");

    begin(3, 0, ok); tap(0, BTN_A); until(PLAY); fresh(); // flapping
    s = seat_of(2); cut[2] = 1; run(2500); for (int k = 0; k < 20; k++) { cut[2] = k & 1; run(k & 1 ? 500 : 250); }
    assert(H.wait && changes == 1 && H.seat[s].drops == 1); cut[2] = 0; run(4000); assert(!H.wait && changes == 2); all_same("flapping: one pause, no flicker");
    fresh(); cut[2] = 1; run(5000); net_leave(&net[2]); ids[2] = 2; move_house(2); cut[2] = 0; net_join(&net[2], air_send, &ids[2], 5, 102); run(4000);
    assert(seat_of(2) == s && !H.wait && humans(&H) == 3 && H.m.here[s]); all_same("switched off and joined again: the old seat");

    begin(4, 0, ok); tap(0, BTN_A); until(PLAY); s = seat_of(1); // the host's choices
    lazy[1] = 1; run(1000); net_order(&net[0], ORDER_CPU | s); run(1000); assert(H.seat[s].stand && H.news == 3); run(3000); assert(H.seat[s].stand);
    tap(1, BTN_LEFT); assert(!H.seat[s].stand && H.news == 4); all_same("CPU for someone who walked away, until they press something");
    cut[1] = 1; run(2500); assert(H.wait); net_order(&net[0], ORDER_CPU | s); run(3000); assert(!H.wait && H.seat[s].stand && !H.thaw); cut[1] = 0; run(1500); assert(!H.seat[s].stand); all_same("CPU for someone who is gone, until they are back");
    cut[1] = 1; run(2500); assert(H.wait); // the 2nd time it still waits
    net_order(&net[0], ORDER_WITHOUT | s); run(3500); assert(!H.wait && !H.m.here[s] && H.seat[s].on && H.phase == PLAY); cut[1] = 0; run(1500); assert(H.seat[s].on && !H.m.here[s] && net[1].status == NET_ON); all_same("going on without someone: they keep their seat and watch");
    lazy[1] = 0; s = seat_of(2); cut[2] = 1; run(2500); assert(H.wait); net_order(&net[0], ORDER_REMOVE | s); run(3500); assert(!H.wait && humans(&H) == 3 && H.news == 2);
    cut[2] = 0; run(2000); assert(net[2].status == NET_OUT && humans(&H) == 3); net_join(&net[2], air_send, &ids[2], 2, 102); run(1500); assert(net[2].status == NET_ON && humans(&H) == 4); all_same("removed while gone: told when back, can join again");
    net_order(&net[0], ORDER_REMOVE | seat_of(3)); run(1000); assert(net[3].status == NET_OUT && humans(&H) == 3); run(5000); assert(humans(&H) == 3); all_same("removed: doesn't come back by itself");
    cut[1] = 1; run(2500); net_order(&net[0], ORDER_LOBBY); run(500); assert(H.phase == LOBBY && !H.wait && H.gone); cut[1] = 0; run(1500); assert(!H.gone && humans(&H) == 3 && H.phase == LOBBY); all_same("back to the lobby while someone is gone");

    begin(3, 0, ok); tap(0, BTN_A); until(PLAY); run(1000); s = seat_of(1); // START
    press[1] = BTN_PAUSE; press_for[1] = 12; run(400); assert(H.pause == s + 1 && net[2].live.pause == s + 1); t = H.m.tick; run(60000); assert(H.m.tick == t);
    tap(2, BTN_GO); assert(H.pause); press[0] = BTN_GO; press_for[0] = 12; run(1000); assert(!H.pause && H.thaw && H.m.tick == t); run(2000); assert(H.m.tick > t);
    tap(1, BTN_PAUSE); assert(H.pause == s + 1); tap(1, BTN_GO); assert(!H.pause); run(2500); tap(1, BTN_PAUSE); net_leave(&net[1]); run(400); assert(!H.pause && H.phase == PLAY); all_same("START by a guest; only they or the host continue; pauser leaves");
    run(2500); fresh(); net_leave(&net[2]); run(500); assert(!waited && H.phase == FINISH && H.news == 1); until(RESULT); until(LOBBY); all_same("leaving on purpose: no pause, and the result with too few people");

    for (int k = 0; k < 2; k++) { // gone in the lobby, the how-to, the teams, the results
        begin(3, k ? 2 : 0, ok); s = seat_of(1); cut[1] = 1; run(5000); assert(humans(&H) == 3 && H.gone == 1 << s); cut[1] = 0; run(1500); assert(!H.gone && H.phase == LOBBY);
        if (k) { for (int q = 0; q < 3; q++) tap(0, BTN_RIGHT); tap(0, BTN_A); tap(0, BTN_RIGHT); } // Choose teams
        lazy[1] = 1; press[0] = BTN_A; press_for[0] = 8; run(250);
        assert(H.phase == (k ? TEAMS : HOWTO));
        cut[1] = 1; run(60000); assert(H.phase == (k ? TEAMS : HOWTO) && waits(&H) == 1 << s); lazy[1] = 0; cut[1] = 0; until(PLAY); assert(!H.wait && H.m.here[s]);
        until(FINISH); lazy[1] = 1; until(RESULT); cut[1] = 1; run(60000); assert(H.phase == RESULT && waits(&H) == 1 << s); cut[1] = 0; run(3000); assert(H.phase == RESULT); lazy[1] = 0; until(LOBBY);
        all_same(k ? "gone in the lobby, the teams and the results" : "gone in the lobby, the how-to and the results");
    }
    begin(3, 0, ok); s = seat_of(1); tap(0, BTN_A); lazy[1] = 1; run(30000); assert(H.phase == HOWTO); net_order(&net[0], ORDER_GO); run(500); assert(H.phase == COUNT && !H.seat[s].stand); until(RESULT); run(60000); assert(H.phase == RESULT); net_order(&net[0], ORDER_GO); run(500); assert(H.phase == LOBBY); all_same("the host goes on from the how-to and the results");

    begin(4, game_count, ok); tap(0, BTN_A); // Party Mode, someone gone in every kind of screen
    s = seat_of(3); until(HOWTO); lazy[3] = 1; cut[3] = 1; run(5000); assert(H.phase == HOWTO); lazy[3] = 0; cut[3] = 0; until(PLAY); run(3000); cut[3] = 1; run(4000); assert(H.wait == 1 << s); cut[3] = 0; until(RESULT); points = H.seat[s].points;
    lazy[3] = 1; cut[3] = 1; run(20000); assert(H.phase == RESULT && H.party_at == 0); cut[3] = 0; move_house(3); run(2000); lazy[3] = 0; until(PLAY); assert(H.party_at == 1 && H.seat[s].points == points && H.m.here[s]);
    cut[3] = 1; run(3000); net_order(&net[0], ORDER_CPU | s); until(RESULT); until(PLAY); assert(H.party_at == 2 && H.seat[s].stand); cut[3] = 0; until(PODIUM); lazy[2] = 1; run(90000); assert(H.phase == PODIUM && waits(&H) == 1 << seat_of(2)); lazy[2] = 0; until(LOBBY);
    all_same("Party Mode: gone in the how-to, the game and the results");

    begin(4, 0, ok); tap(0, BTN_A); until(PLAY); // the host is the one who is gone
    for (int k = 0; k < 4; k++) { cut[0] = 1; run(4000); assert(net[1].lost && net[2].lost && H.wait); cut[0] = 0; run(4500); assert(!H.wait && !net[1].lost && humans(&H) == 4 && !told_cpu); }
    all_same("the host's own connection, 4 times: everyone waits, no CPUs");

    begin(2, 0, good); net_join(&net[2], air_send, &ids[2], 7, 101); n_dev = 3; run(6000); assert(humans(&H) == 3 && seat_of(1) != seat_of(2)); all_same("two copies of one SD card");

    begin(2, 1, ok); tap(0, BTN_A); until(PLAY); lazy[0] = lazy[1] = 1; run(15 * 60000); assert(H.phase == PLAY && !H.m.score[0] && !H.m.score[1]); all_same("Ping Pong: 15 minutes without a button, it still waits");

    begin(10, 0, bad); tap(0, BTN_A); until(PLAY); fresh();
    cut[4] = cut[7] = 1; run(4000); assert(H.wait == (1 << seat_of(4) | 1 << seat_of(7))); cut[4] = 0; run(2500); assert(H.wait == 1 << seat_of(7)); move_house(7); cut[7] = 0; run(6000); assert(!H.wait && humans(&H) == 10);
    all_same("10 players on bad Wi-Fi, two gone at once");

    for (int round = 0; round < (getenv("ROUNDS") ? atoi(getenv("ROUNDS")) : 12); round++) { // anything, at any moment
        static const int orders[] = { ORDER_CPU, ORDER_REMOVE, ORDER_WITHOUT, ORDER_LOBBY, ORDER_GO };
        int n = 2 + roll(7);
        begin(n, round % 3 == 2 ? game_count : round % 3 * 2, round & 1 ? bad : ok);
        for (int k = 0; k < 120; k++) {
            int i = 1 + roll(n - 1), what = roll(12);
            if (what < 4) cut[i] ^= 1;
            if (what == 4) move_house(i);
            if (what == 5) { press[i] = roll(2) ? BTN_PAUSE : BTN_GO; press_for[i] = 12; }
            if (what == 6) { press[0] = roll(2) ? BTN_PAUSE : BTN_GO; press_for[0] = 12; }
            if (what == 7) net_order(&net[0], orders[roll(5)] | i);
            if (what == 8) { if (roll(2)) net_leave(&net[i]); net_join(&net[i], air_send, &ids[i], i, 100 + i); }
            if (what == 9) lazy[i] ^= 1;
            if (what == 10) cut[0] = !roll(3);
            if (what == 11) { press[i] = WISH(roll(3)); if (!roll(3)) press[i] = BTN_WISH | roll(63); press_for[i] = 12; }
            if (H.phase == LOBBY && roll(2)) { press[0] = BTN_A; press_for[0] = 8; }
            run(roll(3000));
        }
        memset(cut, 0, sizeof cut); memset(lazy, 0, sizeof lazy); run(3000);
        for (int i = 1; i < n; i++) if (net[i].status != NET_ON) net_join(&net[i], air_send, &ids[i], i, 100 + i);
        run(6000);
        if (H.gone || H.wait || humans(&H) != n) { printf("round %d: %d of %d people, gone %x, waits for %x\n", round, humans(&H), n, (int)H.gone, (int)H.wait); for (int i = 0; i < n; i++) printf("  %d: status %d seat %d lost %d stalled %d final %d live %d base %d resyncs %d drift %.1f\n", i, net[i].status, net[i].seat, net[i].lost, net[i].stalled, net[i].final, net[i].livef, net[i].basef, net[i].resyncs, net[i].drift); exit(1); }
        press[0] = BTN_GO; press_for[0] = 12; run(4000); assert(!H.pause && !H.thaw);
        until(H.phase == LOBBY ? LOBBY : H.party_at >= 0 ? PODIUM : RESULT);
        all_same("chaos");
    }
}
static void wish_(int i, int b) { press[i] = b; press_for[i] = 12; run(500); }
static int wants(int i) { for (int k = 1; k < n_dev; k++) if (net[k].status == NET_ON) assert(net[k].live.seat[seat_of(i)].wish == H.seat[seat_of(i)].wish); return H.seat[seat_of(i)].wish - 1; } // the same on every device. -1: nothing
static void wish_stories(void) { // Stop the Clock 0, Ping Pong 1 (2 to 10 people, 0146), Ice Hockey 2
    struct Wifi ok = { 6, 20, 2, 400 }, bad = { 15, 50, 10, 100 };
    begin(4, 0, ok);
    wish_(1, WISH(2)); assert(wants(1) == 2 && top_wish(&H) == 2); wish_(1, WISH(PARTY)); assert(wants(1) == PARTY && top_wish(&H) == PARTY); wish_(1, NO_WISH); assert(wants(1) < 0 && top_wish(&H) < 0);
    wish_(0, WISH(2)); wish_(2, WISH(0 | ENDLESS)); wish_(3, WISH(20)); assert(wants(0) < 0 && wants(2) < 0 && wants(3) < 0); // the host, and games that don't exist
    wish_(1, WISH(1)); wish_(2, WISH(1)); wish_(3, WISH(2)); assert(wants(1) == 1 && top_wish(&H) == 1 && H.phase == LOBBY && !H.game && !H.picking && !H.focus && H.seat[1].locked); // Ping Pong fits 4 people since 0146: two wish it
    all_same("wishes: set, moved, taken back; nothing else changes");
    int s = seat_of(3); cut[3] = 1; run(5000); assert(H.gone && wants(3) == 2); cut[3] = 0; run(1500); assert(seat_of(3) == s && wants(3) == 2);
    cut[3] = 1; run(5000); move_house(3); cut[3] = 0; run(2000); assert(!H.gone && wants(3) == 2); all_same("a wish stays when the connection drops");
    net_leave(&net[3]); run(500); assert(top_wish(&H) == 1); // 1 and 2 still wish Ping Pong (fits 3 since 0146)
    net_join(&net[3], air_send, &ids[3], 3, 103); run(1500); assert(humans(&H) == 4 && wants(3) < 0); all_same("a wish goes when they leave");
    wish_(1, WISH(0)); wish_(2, WISH(2)); wish_(3, WISH(PARTY)); lazy[1] = 1;
    press[0] = BTN_A; press_for[0] = 8; run(30); press[1] = WISH(19); press_for[1] = 60; run(3000); assert(H.phase == HOWTO && !H.seat[seat_of(1)].page && !H.seat[seat_of(1)].ready && wants(1) == 0); // still sending a wish when the host starts: not a button
    lazy[1] = 0; until(PLAY); run(300); assert(wants(1) < 0 && wants(2) == 2 && wants(3) == PARTY); until(LOBBY); assert(wants(2) == 2); all_same("a wish goes once the game was played");
    begin(4, PARTY, ok); wish_(1, WISH(0)); wish_(2, WISH(2)); wish_(3, WISH(PARTY)); tap(0, BTN_A); until(PLAY); run(300); assert(wants(3) < 0 && (wants(1) < 0) == !H.game && (wants(2) < 0) == (H.game == 2)); all_same("Party Mode, and the games in it");
    begin(10, 0, bad); for (int i = 1; i < 10; i++) { press[i] = WISH(i % 3 ? 2 : PARTY); press_for[i] = 12; } run(2000); for (int i = 1; i < 10; i++) assert(wants(i) == (i % 3 ? 2 : PARTY));
    assert(top_wish(&H) == 2); cut[4] = 1; run(4000); for (int i = 1; i < 10; i += 2) { press[i] = NO_WISH; press_for[i] = 12; } run(2000); cut[4] = 0; run(3000); assert(wants(4) == 2 && wants(5) < 0 && wants(6) == PARTY); all_same("10 people wish at once on bad Wi-Fi");
}
static void pingpong_teams(void) { // Ping Pong in teams (0146): 3 against 3 pick their partners at the same moment on bad Wi-Fi, then CPUs play for everyone but the host
    struct Wifi bad = { 15, 50, 10, 100 };
    int g = -1;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Ping Pong")) g = k;
    if (g < 0) return;
    begin(6, g, bad); tap(0, BTN_A); until(PLAY); run(1000); assert(H.m.teams && H.phase == PLAY && !H.m.over);
    for (int i = 0; i < 6; i++) { press[i] = BTN_A; press_for[i] = 20; }
    run(3000); all_same("Ping Pong in teams: everyone picks at once on bad Wi-Fi");
    for (int i = 1; i < 6; i++) { lazy[i] = 1; net_order(&net[0], ORDER_CPU | seat_of(i)); run(300); }
    for (int k = 0; k < 3000 && H.phase != FINISH && H.phase != RESULT; k++) { press[0] = k & 1 ? BTN_A : 0; press_for[0] = 30; run(500); } // the host serves now and then
    until(RESULT); assert(H.m.teams && count_here(&H.m) == 6);
    all_same("Ping Pong in teams: CPUs play for five, every match ends");
    for (int n = 2; n <= 3; n++) { // Party Mode has Ping Pong since 0146: 2 people 1 v 1, 3 in teams with a CPU; it never stalls the party
        int played = 0;
        begin(n, game_count, (struct Wifi){ 6, 20, 2, 400 }); tap(0, BTN_A);
        for (int k = 0; k < 20000 && H.phase != PODIUM; k++) { run(100); if (H.phase == PLAY && H.game == g) { played = 1; assert(H.m.teams == (n > 2)); } }
        assert(played && H.phase == PODIUM);
        all_same(n > 2 ? "Party Mode: Ping Pong in teams for 3" : "Party Mode: Ping Pong 1 v 1 for 2");
    }
}
// Ping Pong's pick screen and leavers (0146), on the game alone. PongHead: the start of games/pingpong.c's Pong (keep it the same)
typedef struct { int32_t stage, timer, tables, hold; int8_t table[MAXP], cur[MAXP]; } PongHead;
static void pong_frame(const GameDef *d, void *st, Match *m, const uint16_t *b) { // b: people's buttons; CPUs (and nobody) by d->cpu
    for (int p = 0; p < MAXP; p++) { int now = !m->here[p] ? 0 : b ? b[p] : d->cpu(st, m, p); m->pressed[p] = now & ~m->held[p]; m->held[p] = now; m->lag[p] = 0; }
    d->step(st, m); m->tick++;
}
static void pong_picks(void) {
    const GameDef *d = NULL;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Ping Pong")) d = games[k];
    if (!d) return;
    static uint64_t mem[GAME_BYTES / 8];
    static Match m;
    void *st = mem;
    const PongHead *P = (const PongHead *)st;
    uint16_t none[MAXP] = { 0 }, b[MAXP];
    memset(&m, 0, sizeof m); memset(mem, 0, sizeof mem);
    m.seed = 4242; m.luck = 77; m.teams = 1; m.players = 6;
    for (int p = 0; p < 6; p++) { m.here[p] = 1; m.who[p] = p; m.team[p] = p & 1; } // red 0, 2, 4; blue 1, 3, 5
    d->start(st, &m);
    for (int f = 0; f < 30; f++) pong_frame(d, st, &m, none);
    assert(P->stage == 0 && P->cur[0] == 1 && P->cur[2] == 3 && P->cur[4] == 5); // everyone points at someone on the other team
    memcpy(b, none, sizeof b); b[2] = BTN_UP; pong_frame(d, st, &m, b); pong_frame(d, st, &m, none); assert(P->cur[2] == 1); // 2 moves onto 1 too
    memcpy(b, none, sizeof b); b[0] = b[2] = BTN_A; pong_frame(d, st, &m, b); pong_frame(d, st, &m, none); // the same frame: the lower seat gets 1
    assert(P->table[0] >= 0 && P->table[0] == P->table[1] && P->table[2] < 0 && P->cur[2] == 1); // 2 lost the race: nothing, the cursor stays on 1
    memcpy(b, none, sizeof b); b[2] = BTN_A; pong_frame(d, st, &m, b); pong_frame(d, st, &m, none);
    assert(P->table[2] < 0 && P->cur[2] == 1 && P->tables == 1); // a late press at someone taken: still nothing
    assert(P->cur[5] == 0); // 5 pointed at 0, who is taken now: the cursor stays there
    memcpy(b, none, sizeof b); b[5] = BTN_A; b[2] = BTN_DOWN; pong_frame(d, st, &m, b); pong_frame(d, st, &m, none); // 5 picks 0 anyway (a miss) while 2 moves on to 3
    assert(P->table[5] < 0 && P->cur[5] == 0 && P->table[2] < 0 && P->cur[2] == 3);
    m.here[5] = 0; pong_frame(d, st, &m, none); // 4 pointed at 5, who leaves: the cursor moves by itself (to 3), and A right after doesn't pick
    assert(P->cur[4] == 3 && P->stage == 0);
    memcpy(b, none, sizeof b); b[4] = BTN_A; pong_frame(d, st, &m, b); pong_frame(d, st, &m, none); assert(P->table[4] < 0);
    memcpy(b, none, sizeof b); b[2] = BTN_A; pong_frame(d, st, &m, b); // 2 and 3: the last free pair on blue. 4 is left over: a CPU plays for 5, who left
    assert(P->stage != 0 && P->tables == 3 && P->table[2] == P->table[3] && P->table[4] >= 0 && P->table[4] == P->table[5]);
    for (int f = 0; f < 60 * 60 * 30 && !m.over; f++) { if (f == 600) m.here[1] = 0; pong_frame(d, st, &m, NULL); } // 1 leaves mid-match: a CPU finishes it
    assert(m.over && m.score[0] == m.score[2] && m.score[1] == m.score[3] && m.score[0] / 4096 + m.score[1] / 4096 == 3); // every match ended and counted
    printf("  ok: Ping Pong picks: a lost race is a miss, the cursor stays; a CPU plays for who left, also in the middle of a match\n");
}
static int held_for; // the host's finger on A for some frames, like core.c counts it
static void finger(int frames, int b) { press[0] = b; press_for[0] = 9999; for (int was = net[0].clock, last = held_for < 0; frames > 0; run(1)) if (net[0].clock != was) { was = net[0].clock; held_for = hold_on(&H, held_for < 0 ? 0 : held_for, b, last ? 0 : b); last = 1; frames--; } press_for[0] = b ? 9999 : 0; }
static void hold_stories(void) {
    struct Wifi ok = { 6, 20, 2, 400 };
    begin(3, 0, ok); tap(0, BTN_A); lazy[0] = lazy[1] = 1; held_for = 0; run(1500); assert(H.phase == HOWTO);
    tap(0, BTN_A); assert(!H.seat[0].ready); finger(1, BTN_A); held_for = -1; finger(200, BTN_A); assert(H.seat[0].ready && held_for == 0); // the press that made them ready
    finger(5, 0); finger(80, BTN_A); assert(held_for == 80); finger(2, 0); assert(!held_for && H.phase == HOWTO); finger(HOLD_GO, BTN_A); assert(held_for == HOLD_GO && waits(&H) == 1 << seat_of(1)); finger(2, 0);
    net_order(&net[0], ORDER_GO); run(300); assert(H.phase == COUNT); finger(40, BTN_A); assert(!held_for); finger(2, 0); // nobody to wait for
    lazy[0] = 0; until(RESULT); run(6000); assert(H.seat[0].ready && H.phase == RESULT); lazy[0] = 1; run(200); finger(60, BTN_A); assert(held_for == 60); lazy[1] = 0; finger(60, BTN_A); assert(!held_for && H.phase == LOBBY); // they came back while the host held it
    all_same("the host holds A to go on");
}
static void wish_endless(int g) { // the endless version is its own wish
    static Room r;
    room_start(&r, 5, g | ENDLESS);
    for (int f = 0; f < 2000 && r.phase != PLAY; f++) {
        Row row = { .present = 7, .in = { 0, 1, 2 } };
        if (f) for (int p = 0; p < 3; p++) row.in[p] = f == 10 && p ? WISH(p == 1 ? g : g | ENDLESS) : (f == 40 && !p) || (r.phase == HOWTO && f & 1) ? BTN_A : 0;
        room_step(&r, &row);
        if (f == 20) assert(r.seat[1].wish == (games[g]->endless->only ? 0 : g + 1) && r.seat[2].wish == (g | ENDLESS) + 1);
    }
    assert(r.phase == PLAY && r.seat[1].wish == (games[g]->endless->only ? 0 : g + 1) && !r.seat[2].wish);
}
static void pause_buttons(void) { // a charge held into the pause doesn't fire, a button pressed during it doesn't either
    static Room r;
    Row row = { .present = 3 };
    room_start(&r, 5, 1);
#define STEP(k, a, b) for (int i = 0; i < (k); i++) { row.in[0] = r.frame ? (a) : 0; row.in[1] = r.frame ? (b) : 1; room_step(&r, &row); }
    STEP(40, 0, 0) STEP(2, BTN_A, 0) while (r.phase != PLAY) { STEP(1, 0, 0) STEP(1, r.phase == HOWTO ? BTN_A : 0, r.phase == HOWTO ? BTN_A : 0) }
    STEP(30, 0, 0) STEP(5, BTN_A, 0) STEP(1, BTN_A | BTN_PAUSE, BTN_A)
    STEP(50, 0, BTN_B) assert(r.pause == 1 && r.m.held[0] == BTN_A);
    STEP(1, BTN_GO, BTN_B) STEP(134, 0, BTN_B) assert(r.thaw == 1); STEP(3, 0, BTN_B) assert(!r.thaw && r.m.held[0] == BTN_A && !r.m.held[1] && !r.m.pressed[1]);
    STEP(2, BTN_A, 0) assert(r.m.held[0] == BTN_A && !r.m.pressed[0]); STEP(1, 0, BTN_B) assert(!r.m.held[0] && r.m.pressed[1] == BTN_B);
    STEP(5, 0, 0) row.present = 7; STEP(5, 0, 0) row.in[2] = BTN_PAUSE; STEP(2, 0, 0) assert(r.seat[2].on && !r.m.here[2] && !r.pause); row.in[2] = 0; // someone who watches can't pause it
    room_start(&r, 5, 0); row.present = 3; // a game without charging: let go during the pause is let go, and the next press counts
    STEP(40, 0, 0) STEP(2, BTN_A, 0) while (r.phase != PLAY) { STEP(1, 0, 0) STEP(1, r.phase == HOWTO ? BTN_A : 0, r.phase == HOWTO ? BTN_A : 0) }
    STEP(5, 0, 0) STEP(5, BTN_B, BTN_B) STEP(1, BTN_PAUSE, BTN_B) STEP(9, 0, BTN_B) STEP(1, BTN_GO, BTN_B) STEP(137, 0, BTN_B) assert(!r.thaw && !r.m.held[0] && r.m.held[1] == BTN_B && !r.m.pressed[1]);
    STEP(1, BTN_B, 0) assert(r.m.pressed[0] == BTN_B && !r.m.held[1]);
    STEP(3, 0, 0) STEP(1, BTN_L, BTN_R | BTN_A) assert(r.m.held[0] == BTN_L && r.m.pressed[0] == BTN_L && r.m.held[1] == (BTN_R | BTN_A)); // L and R reach the game (0130)
    STEP(5, BTN_L, 0) STEP(1, BTN_L | BTN_PAUSE, BTN_R) STEP(9, BTN_L, BTN_R) STEP(1, BTN_GO, BTN_R) STEP(137, BTN_L, BTN_R) assert(!r.thaw && r.m.held[0] == BTN_L && !r.m.held[1]); // L held into the pause counts, R pressed during it doesn't
    STEP(1, 0, 0) STEP(1, 0, BTN_R) assert(r.m.pressed[1] == BTN_R);
    STEP(3, 0, 0) STEP(1, BTN_X, BTN_Y | BTN_UP) assert(r.m.held[0] == BTN_X && r.m.pressed[0] == BTN_X && r.m.held[1] == (BTN_Y | BTN_UP) && r.m.pressed[1] == (BTN_Y | BTN_UP)); // X and Y too (0132)
    STEP(5, 0, 0) STEP(1, BTN_PAUSE, 0) STEP(9, 0, BTN_X) STEP(1, BTN_GO, BTN_X) STEP(137, 0, BTN_X) assert(!r.thaw && !r.m.held[1]); STEP(1, 0, 0) STEP(1, 0, BTN_X) assert(r.m.pressed[1] == BTN_X);
    printf("  ok: buttons held into a pause or pressed during it, L, R, X and Y\n");
}
static void chosen_teams(void) { // 0132: the host moves CPUs, uneven teams stay uneven (no extra CPU), and nobody starts with an empty team
    static Room r;
    int hockey = 0;
    while (hockey < game_count && strcmp(games[hockey]->name, "Ice Hockey")) hockey++;
    if (hockey == game_count) return;
    Row row = { .present = 3 };
    room_start(&r, 5, hockey);
    STEP(40, 0, 0)
    for (int p = 2; p < 5; p++) r.seat[p] = (Seat){ .on = 1, .locked = 1, .ready = 1, .cpu = 1, .cursor = p + 3, .side = p & 1 };
    r.team_mode = 2; r.focus = 0;
    STEP(2, BTN_A, 0) assert(r.phase == TEAMS && !r.pick);
    for (int p = 0; p < 5; p++) r.seat[p].side = p > 1; // red: the host and the guest, blue: 3 CPUs
    STEP(1, 0, BTN_RIGHT) STEP(1, 0, 0) assert(r.seat[1].side == 1);
    for (int k = 0; k < 8 && r.seat[r.pick].cpu == 0; k++) { STEP(1, BTN_DOWN, 0) STEP(1, 0, 0) }
    int c = r.pick; assert(r.seat[c].cpu && r.seat[c].side == 1);
    STEP(1, BTN_LEFT, 0) STEP(1, 0, 0) assert(r.seat[c].side == 0 && !r.seat[0].ready); // the host moved a CPU to red: 2 against 3
    for (int p = 0; p < 5; p++) r.seat[p].side = 1; // everyone blue: it can't start
    STEP(40, BTN_A, BTN_A) STEP(1, 0, 0) STEP(1, BTN_A, BTN_A) STEP(30, 0, 0) assert(r.phase == TEAMS);
    STEP(1, 0, BTN_LEFT) STEP(1, 0, 0) STEP(1, 0, BTN_A) STEP(1, 0, 0) STEP(1, BTN_A, 0) STEP(5, 0, 0) // the guest alone on red: 1 against 4
    assert(r.phase == HOWTO && people(&r) == 5 && team_count(&r.m, 0) == 1 && team_count(&r.m, 1) == 4 && r.m.team[1] == 0);
    static GameDef sum; // the same with .add_up (0142): CPUs even out the teams also when they were chosen by hand
    const GameDef *was = games[hockey];
    sum = *was; sum.add_up = 1; games[hockey] = &sum;
    { Row back = { .present = 3, .order = ORDER_LOBBY }; room_step(&r, &back); }
    assert(r.phase == LOBBY);
    STEP(40, 0, 0)
    for (int p = 2; p < 5; p++) r.seat[p] = (Seat){ .on = 1, .locked = 1, .ready = 1, .cpu = 1, .cursor = p + 3, .side = 1 };
    r.team_mode = 2; r.focus = 0;
    STEP(2, BTN_A, 0) assert(r.phase == TEAMS);
    for (int p = 0; p < 5; p++) r.seat[p].side = p > 0;
    STEP(40, BTN_A, BTN_A) STEP(1, 0, 0) STEP(1, BTN_A, BTN_A) STEP(5, 0, 0)
    assert(r.phase == HOWTO && team_count(&r.m, 0) == 4 && team_count(&r.m, 1) == 4);
    games[hockey] = was;
    printf("  ok: teams chosen by hand, with CPUs, uneven; with .add_up evened out\n");
}
// Team Party (0142): Party Mode's settings box, teams made once (random or chosen) and kept, a CPU for odd numbers, only team games, 1 point a game, the Decider, the podium
static void party_step(Room *r, Row *row, int n, int win) { // one frame of a party: everyone presses A on the how-to and the results; a game ends after 2 seconds, won by team win (-1: a tie)
    for (int p = 0; p < MAXP; p++) row->in[p] = (r->phase == HOWTO || ((r->phase == RESULT || r->phase == PODIUM) && r->timer > 200)) && r->frame & 1 && p < n ? BTN_A : 0;
    if (r->phase == PLAY && r->m.tick > 120) r->m.over = 1;
    if (r->phase == FINISH) for (int p = 0; p < MAXP; p++) r->m.score[p] = win >= 0 && r->m.team[p] == win; // after the game's last step
    room_step(r, row);
}
static void team_party_story(int n, int chosen, int first_win) {
    static Room r;
    Row row = { .present = (1 << n) - 1 };
    int side[MAXP], games_ = 0, at = -1, deciders = first_win < 0 ? DECIDERS : 0;
    room_start(&r, 11 + n, PARTY);
    for (int p = 0; p < n; p++) row.in[p] = p;
    room_step(&r, &row); memset(row.in, 0, sizeof row.in);
    for (int f = 0; f < 40; f++) room_step(&r, &row);
    r.party = 0; r.focus = 3; // 3 games. The settings box: A opens it, Right, Down, Right (Random teams), Right again (Choose), A closes
    int keys[] = { BTN_A, BTN_RIGHT, BTN_DOWN, BTN_RIGHT, chosen ? BTN_RIGHT : 0, BTN_A };
    for (int k = 0; k < 6; k++) { row.in[0] = keys[k]; room_step(&r, &row); row.in[0] = 0; room_step(&r, &row); if (!k) assert(r.picking == 3); }
    assert(!r.picking && r.party == 1 && r.party_teams == 1 + chosen);
    r.party = 0; r.focus = 0;
    row.in[0] = BTN_A; room_step(&r, &row); row.in[0] = 0;
    if (chosen) { // everyone on red but seat 1: 1 against n - 1
        assert(r.phase == TEAMS && r.game == PARTY && room_song(&r) == SONG_MAP);
        for (int p = 0; p < n; p++) r.seat[p].side = p == 1;
        for (int f = 0; f < 60; f++) { for (int p = 0; p < n; p++) row.in[p] = f & 1 && f > 30 ? BTN_A : 0; room_step(&r, &row); }
        if (n - 1 > PARTY_MAX / 2) { // more than 5 on a team: no CPU could even it out, so it doesn't start (0143): not with A, not with the hold-to-go
            assert(r.phase == TEAMS && !r.seat[0].ready && news_width(&r) && news_width(&r) <= 236); // the news line: "Too many on one team! Even them out"
            row.order = ORDER_GO; room_step(&r, &row); row.order = 0;
            assert(r.phase == TEAMS && !r.seat[0].ready);
            for (int p = 0; p < n; p++) assert(r.seat[p].side == (p == 1)); // nobody was moved
            for (int p = 2, red = n - 1; red > PARTY_MAX / 2; p++) { r.seat[p].side = 1; red--; } // they even it out themselves: 5 against the rest
            for (int f = 0; f < 60 && r.phase == TEAMS; f++) { for (int p = 0; p < n; p++) row.in[p] = f & 1 && f > 30 ? BTN_A : 0; room_step(&r, &row); }
        }
    }
    for (int f = 0; f < 60 * 60 * 10 && r.phase != PODIUM; f++) {
        if (r.phase == HOWTO && r.party_at != at) { // a new game of the party
            const GameDef *d = games[r.game];
            int extra = 0;
            at = r.party_at; games_++;
            for (int p = 0; p < MAXP; p++) extra += r.seat[p].on && r.seat[p].extra == EXTRA_PARTY;
            assert(r.m.teams && d->teams != TEAMS_NO && !d->together && team_count(&r.m, 0) == team_count(&r.m, 1));
            assert(extra == (chosen ? n - 1 > PARTY_MAX / 2 ? PARTY_MAX - n : n - 2 : n % 2));
            if (games_ == 1) for (int p = 0; p < MAXP; p++) side[p] = r.seat[p].on ? r.seat[p].side : -1;
            for (int p = 0; p < MAXP; p++) assert(side[p] == (r.seat[p].on ? r.seat[p].side : -1)); // the same teams, the same CPU
            assert(r.decider == (at >= 3 ? at - 2 : 0));
        }
        party_step(&r, &row, n, games_ == 1 ? first_win : -1);
    }
    assert(r.phase == PODIUM && games_ == 3 + deciders && r.decider == deciders);
    if (first_win >= 0) assert(r.tally[first_win] == 3 && r.tally[!first_win] == 2);
    else assert(r.tally[0] == 3 + DECIDERS && r.tally[1] == 3 + DECIDERS);
    for (int p = 0; p < MAXP; p++) if (r.seat[p].on) assert(r.seat[p].points == r.tally[r.seat[p].side]);
    int got = scores_party(&r, 0); // Party wins: everyone on the winning team (no CPUs); none in a tie
    assert(first_win < 0 ? !got : got > 0); assert(!scores_party(&r, 0)); // only once
    for (int f = 0; f < 400 && r.phase == PODIUM; f++) party_step(&r, &row, n, -1);
    assert(r.phase == LOBBY);
    for (int p = 0; p < MAXP; p++) assert(!r.seat[p].extra);
}
static void team_parties(void) {
    int hockey = 0;
    while (hockey < game_count && strcmp(games[hockey]->name, "Ice Hockey")) hockey++;
    if (hockey == game_count) return;
    team_party_story(3, 0, 1); team_party_story(4, 0, 0); team_party_story(5, 0, -1); team_party_story(3, 1, 0); team_party_story(4, 1, 1); team_party_story(8, 1, 0); team_party_story(9, 1, 1); // 1 v 7 and 1 v 8 by hand: at most 5 on a team, it won't start until they move
    Match m = { .players = 6, .teams = 1, .team = { 0, 1, 0, 1, 0, 1 }, .own = { 3, 1, 2, OWN_NONE, 0, 4 } };
    team_sum(&m); assert(m.score[0] == 5 && m.score[2] == 5 && m.score[1] == 5 && m.score[5] == 5 && m.score[3] == 5); m.own[0] = 4; team_sum(&m); assert(m.score[4] == 6 && m.score[1] == 5);
    assert(place_points(&m, 1) == 6 && place_points(&m, 6) == 1 && place_points(&m, 0) == 0);
    printf("  ok: Team Party: random and chosen teams kept, a CPU evens them, only team games, the Decider\n");
}
static void guesses(void) { // a joiner guesses that the host keeps holding what it held, also when it plays several frames past the host's newest row
    begin(2, 0, (struct Wifi){ 200, 0, 0, 0 }); // longer than the longest delay
    press[0] = BTN_RIGHT; press_for[0] = 99999;
    run(2000);
    int wrong = 0, ahead = 0;
    for (int ms = 0; ms < 1000; ms++) { run(1); wrong += net[1].used[(net[1].livef - 1) & (HISTORY - 1)].in[0] != BTN_RIGHT; ahead += net[1].livef - 1 > net[1].newest + 1; }
    press_for[0] = 0;
    assert(ahead > 500 && !wrong);
    printf("  ok: guesses\n");
}
static void hints(void) { // "Waiting for" any two people fits in the bottom line
    static Room r;
    Row row = { .present = 1023 };
    for (int p = 0; p < 10; p++) row.in[p] = p;
    room_start(&r, 5, 2); room_step(&r, &row); memset(row.in, 0, sizeof row.in);
    for (int f = 0; f < 60; f++) room_step(&r, &row);
    static const int at[] = { LOBBY, TEAMS, HOWTO, RESULT, PODIUM };
    for (int k = 0; k < 5; k++) for (int a = 0; a < 10; a++) for (int b = 0; b < a; b++) for (int me = 0; me < 10; me++) {
        if (me == a || me == b || (me && me != (b ? 0 : a == 1 ? 2 : 1))) continue; // the host, and one guest if the host is waited for
        r.phase = at[k]; r.timer = 400; r.gone = 1 << a | 1 << b;
        for (int p = 0; p < 10; p++) { r.m.here[p] = 1; r.m.who[p] = pick_order[r.seat[p].cursor]; r.seat[p].ready = p != a && p != b; }
        room_draw(&r, me);
        for (int y = 165; y < GH; y++) for (int x = 0; x < 4; x++) if (small[y * GW + x] != small[165 * GW] || small[y * GW + GW - 1 - x] != small[165 * GW]) { printf("phase %d: the hint is too wide for %s\n", at[k], who_are(&r, r.gone)); exit(1); }
    }
    printf("  ok: hints with two names\n");
}
static void records(void) { // the old file still loads, wins are counted right, and the records of games that were taken out stay in the file
    static Room r;
    const char *path = "build/net/scores";
    FILE *f = fopen(path, "w"); fprintf(f, "1 30 3 0 Stop the Clock\n1 40 3 0 1 Stop the Clock\nwin 1 7 Ping Pong\n3 412 1023 0 1 Avalanche Run\nwin 4 3 Gift Vault\n"
                                         "best 1 5 3 0 1 Ping Pong\nbest 4 9 1023 0 2 Ping Pong\nbest 12 9 3 0 1 Ping Pong\nmine 1 4 99 Stop the Clock\nparty 2 4\nbest 0 3 1 0 1 Gift Vault\n"); fclose(f); // 0140's lines
    scores_load(path); assert(scores_best(0, -1, NULL) == 40 && scores_best(1 | BESTS, -1, NULL) == 9 && scores_best(1 | BESTS, 1, NULL) == 5 && !scores_best(1, -1, NULL));
    room_start(&r, 5, 1); r.run = 77;
    for (int p = 0; p < 3; p++) { r.m.here[p] = 1; r.m.who[p] = p; r.seat[p].place = p == 2; } // 0 and 1 share the first place, but a CPU helped 0
    r.seat[0].helped = 1; scores_add(&r, 0); scores_add(&r, 0);
    char all[400] = ""; f = fopen(path, "r"); all[fread(all, 1, 399, f)] = 0; fclose(f);
    assert(strstr(all, "win 1 8 Ping Pong") && !strstr(all, "win 0") && strstr(all, "1 30 3 0 -1 Stop the Clock") && strstr(all, "1 40 3 0 1 Stop the Clock") && strstr(all, "3 412 1023 0 1 Avalanche Run\n") && strstr(all, "win 4 3 Gift Vault\n"));
    assert(strstr(all, "best 1 5 3 0 1 Ping Pong\n") && strstr(all, "best 4 9 1023 0 2 Ping Pong\n") && !strstr(all, "best 12") && strstr(all, "mine 1 1 40 Stop the Clock\n") && strstr(all, "mine 1 4 99 Stop the Clock\n")
           && strstr(all, "party 2 4\n") && strstr(all, "best 0 3 1 0 1 Gift Vault\n"));
    printf("  ok: records\n");
}

int main(int argc, char **argv) {
    if (argc < 2) return 1;
    setvbuf(stdout, NULL, _IONBF, 0); // a failed check still shows the lines before it
    if (!strcmp(argv[1], "net")) {
        guesses(); pause_buttons(); chosen_teams(); team_parties(); hints(); records(); wish_stories(); hold_stories(); pingpong_teams(); stories();
        for (int g = 0; g < game_count; g++) { again_stories(g); alone_story(g, HOWTO); alone_story(g, COUNT); }
        printf("  ok: Play again in %d games, also when someone leaves or joins on the results; alone in the how-to or 3-2-1: the lobby\n", game_count);
        struct Wifi good = { 3, 6, 0, 0 }, ok = { 6, 20, 2, 400 }, bad = { 15, 50, 10, 100 }, hotspot = { 60, 70, 5, 60 }, steady = { 70, 10, 1, 0 };
        network(2, good, "good Wi-Fi", 0, 0); network(2, bad, "bad Wi-Fi", 0, 0); network(4, ok, "normal Wi-Fi", 0, 0);
        network(10, ok, "normal Wi-Fi", 0, 0); network(4, ok, "freeze and rejoin", 1, 0); network(10, bad, "bad, freeze and rejoin", 1, 0);
        network(3, bad, "bad, with CPUs", 0, 5);
        patient = 1; network(2, steady, "far away", 0, 0); network(2, hotspot, "far away, hotspot", 0, 0); network(4, hotspot, "far away, hotspot", 1, 0);
        return 0;
    }
    for (int g = 0; g < game_count; g++) {
        if (strcmp(games[g]->name, argv[1]) && atoi(argv[1]) != g + 1) continue;
        const GameDef *d = games[g];
        printf("%s: state %d of %d bytes\n", d->name, d->size, GAME_BYTES);
        assert(d->size <= GAME_BYTES && strlen(d->name) <= 16 && strlen(d->goal) <= 38);
        if (text_width(d->goal) > 165 && !(d->endless && d->endless->only)) printf("  goal is too wide: %d pixels of 165\n", text_width(d->goal)); // the lobby's box
        for (int i = 0; i < 3; i++) if (d->how[i] && text_width(d->how[i]) > 190) printf("  how-to line %d is too wide\n", i + 1);
        if (d->team_goal && text_width(d->team_goal) > 165) printf("  team goal is too wide: %d pixels of 165\n", text_width(d->team_goal));
        for (int i = 0; i < 3; i++) if (d->team_how[i] && text_width(d->team_how[i]) > 190) printf("  team how-to line %d is too wide\n", i + 1);
        one_game(g, 2, 0, argc > 2 ? argv[2] : NULL);
        if (d->max > 2) one_game(g, d->max, 0, argc > 2 ? argv[2] : NULL);
        one_game(g, d->max, 1, NULL);
        one_game(g, d->max, 2, NULL);
        one_game(g, 2, 3, NULL);
        if (d->max > 2) one_game(g, 4, 3, NULL);
        if (d->balance && d->max > 3) { one_game(g, 3, 0, NULL); if (d->max > 5) one_game(g, 5, 0, NULL); } // the room adds a CPU to the smaller team
        if (d->add_up && d->max > 3) { // the team version that adds up (0142): random teams, and teams chosen by hand 1 against 3 or 4. CPUs even them out
            test_teams = 1; one_game(g, 3, 0, argc > 2 ? argv[2] : NULL); one_game(g, 5, 0, NULL); one_game(g, 4, 1, NULL);
            test_teams = 2; one_game(g, 4, 0, NULL); if (d->max > 5) one_game(g, 5, 0, NULL);
            test_teams = 0;
        }
        if (!strcmp(d->name, "Ping Pong")) pong_picks();
        again_stories(g); printf("  ok: Play again, also when someone leaves or joins on the results\n");
        if (!d->endless) return 0;
        wish_endless(g);
        assert(strlen(d->endless->goal) <= 38 && d->endless->unit && d->endless->min > 0);
        if (text_width(d->endless->goal) > 165) printf("  endless goal is too wide: %d pixels of 165\n", text_width(d->endless->goal));
        for (int i = 0; i < 3; i++) if (d->endless->how[i] && text_width(d->endless->how[i]) > 190) printf("  endless how-to line %d is too wide\n", i + 1);
        g |= ENDLESS; // pictures: 102p is 2 people
        if (d->endless->min == 1) { one_game(g, 1, 0, argc > 2 ? argv[2] : NULL); one_game(g, 1, 2, NULL); }
        one_game(g, 2, 0, argc > 2 ? argv[2] : NULL); one_game(g, d->max, 0, argc > 2 ? argv[2] : NULL);
        one_game(g, d->max, 1, NULL); one_game(g, d->max, 2, NULL); one_game(g, 2, 3, NULL);
        return 0;
    }
    printf("no such game\n");
    return 1;
}
