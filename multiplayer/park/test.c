// Checks on the Mac, no Miyoo needed.
//   test GAME [PICTURE_DIR]   one game: random buttons with 2 and with the most players, people leaving, replays, and pictures
//   test lagtest              measures Far away with a connection of its own for each Miyoo, and with a server (decision 0147)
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
// Seat 0 stands in front of the game cabinet when the room opens (0145), facing down (0148): Up turns to it, A opens it, A again on Start!, then the 3 seconds of "starts in 3...". Others press nothing
static void cabinet_start(Room *r, Row *row) {
    uint16_t keep[MAXP];
    memcpy(keep, row->in, sizeof keep); memset(row->in, 0, sizeof row->in);
    for (int f = 0; f < 6; f++) { row->in[0] = f == 0 ? BTN_UP : f == 2 || f == 4 ? BTN_A : 0; room_step(r, row); }
    for (int f = 0; f < 200 && r->phase == LOBBY && r->starting; f++) room_step(r, row);
    memcpy(row->in, keep, sizeof keep);
}
// Holds a direction for a while, sometimes with L or R, and taps A, B, X and Y.
static int buttons(int p, int f) {
    static int dir[MAXP + 2], until[MAXP + 2]; // by device: a Park server and 11 people in the tests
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
    int cap = strcmp(games[g & 31]->name, "Find the Elf") ? 11 : 40; // Find the Elf has no clock: random button-mashers can take long (0143; 4 in far seats took 35 minutes once)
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
        if (r.phase == LOBBY) for (int p = 0; p < MAXP; p++) if (f) row.in[p] = p == 0 && (f == 40 || f == 45) ? BTN_A : p == 0 && f == 35 ? BTN_UP : 0; // seat 0 stands at the game cabinet: Up faces it (0148), A opens it, A on Start! (0145)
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
    cabinet_start(&r, &row);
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
    assert(r.again == 1 && r.phase == RESULT && r.boss == 0 && waits(&r) == 1); // "Play again" first; only the one who picked chooses (0145)
    for (int p = 1; p < MAXP; p++) row.in[p] = BTN_A; // the others press A: nothing happens
    room_step(&r, &row); memset(row.in, 0, sizeof row.in); room_step(&r, &row);
    assert(r.phase == RESULT && !r.sure);
    for (int k = 0; k < 4; k++) { row.in[0] = k % 2 ? 0 : BTN_A; room_step(&r, &row); if (!k) assert(r.sure && r.phase == RESULT); } // A, and A again: "This is for everyone"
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
    cabinet_start(&r, &row);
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
static int server_room; // device 0 is a Park server (0147): no seat, presses nothing. The people are devices 1 and up
#define DEVS (MAXP + 2) // devices: a Park server, 10 people and one more who finds the room full
static struct Wifi { int delay, jitter, loss, hiccup; } wifi; // ms, ms, percent, one in this many packets waits 150 ms more
static Net net[DEVS];
static int ids[DEVS], owner[80], cut[DEVS]; // everyone's address, whose address it is, and who is out of reach
// lagtest: every Miyoo has its own way to the internet (a "leg"). A packet from a to b goes a's leg, then b's leg, like through Cloudflare's relay
typedef struct { int delay, jitter, loss, stall_every, stall_ms; } Leg; // one way: ms, up to this many ms more, per thousand lost, one stall of up to stall_ms about every stall_every ms
static Leg leg[DEVS];
static int per_leg, stall_until[DEVS];
static void legs_tick(void) { // a phone's hotspot sometimes stops for a moment: what is sent or arrives then waits until it's over
    for (int i = 0; i < DEVS; i++)
        if (leg[i].stall_every && stall_until[i] < now_ms && roll(leg[i].stall_every) == 0) stall_until[i] = now_ms + leg[i].stall_ms / 3 + roll(leg[i].stall_ms * 2 / 3 + 1);
}
static void air_send(void *ctx, int to, const void *d, int size) {
    int from = *(int *)ctx;
    packets++; bytes += size;
    int a = owner[from], b = owner[to], at;
    if (per_leg) {
        if (roll(1000) < leg[a].loss || roll(1000) < leg[b].loss || cut[a]) return;
        at = (stall_until[a] > now_ms ? stall_until[a] : now_ms) + leg[a].delay + roll(leg[a].jitter + 1) + leg[b].delay + roll(leg[b].jitter + 1);
        if (at < stall_until[b]) at = stall_until[b];
    } else {
        if (roll(100) < wifi.loss || cut[owner[from]]) return;
        at = now_ms + wifi.delay + roll(wifi.jitter + 1) + (wifi.hiccup && roll(wifi.hiccup) == 0 ? 150 : 0);
    }
    assert(in_air < 20000);
    Packet *k = &air[in_air++];
    *k = (Packet){ at, from, to, size, malloc(size) };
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
static void host_up(int game) { if (server_room) net_host_server(&net[0], air_send, &ids[0], game, 99); else net_host(&net[0], air_send, &ids[0], 0, game, 99); }
static void network(int n, struct Wifi w, const char *what, int trouble, int cpus) { // cpus: the host adds 3, then one person joins in the lobby and one in the middle of a game, each in a seat of their own: the CPUs stay (0145)
    static Room truth[HISTORY * 4];
    int checks = 0, wrong = 0, seconds = getenv("SECONDS_LONG") ? atoi(getenv("SECONDS_LONG")) : 60;
    wifi = w; in_air = now_ms = bytes = packets = 0; memset(truth, 0, sizeof truth);
    memset(net, 0, sizeof net);
    for (int i = 0; i < DEVS; i++) ids[i] = owner[i] = i;
    int begin[DEVS], played = 0, rejoined = 0, gone = 0, delayed = 0, lagged = 0; // frames with a delay, and with Match.lag (0134) in a game
    host_up(0); if (!server_room) net[0].patient = patient;
    int folk = n - server_room; // people: a Park server is none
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
            int b = buttons(i, frame), lead = server_room ? me->status == NET_ON && me->seat == 0 : !i; // lead: in seat 0, starts the games (on a Park server a person like the others)
            if (me->status == NET_ON && me->live.phase == LOBBY) b = !lead ? frame & 16 ? BTN_A | BTN_RIGHT : 0 : humans(&me->live) >= (cpus ? 2 : folk) ? frame % 64 < 4 && me->live.picker != 1 ? BTN_UP : b & BTN_A : 0; // the room starter turns to the cabinet now and then (0148)
            if (me->status == NET_ON && me->live.phase == LOBBY && !lead && i && me->live.seat[server_room ? me->seat : i].locked) b &= 15 | BTN_B; // they walk and run round the park map (0145), never at the cabinet
            if (me->status == NET_ON && me->live.phase != LOBBY && me->live.phase != PLAY) b = frame & 16 ? BTN_A : 0; // everyone gets ready
            if (cpus && !i && frame < 200) b = frame % 10 ? 0 : frame == 40 || frame == 60 || frame == 80 || frame == 100 ? BTN_A : frame == 50 || frame == 30 ? BTN_UP : frame == 70 || frame == 90 ? BTN_RIGHT : frame == 110 || frame == 120 ? BTN_B : 0; // open the cabinet, 3 CPUs, close it
            if (cpus && !i && frame == 150) assert(people(&me->live) == 4 && humans(&me->live) == 1);
            int old = me->basef;
            net_tick(me, b);
            if (i == 0) for (int f = old; f < me->basef; f++) if (f == me->basef - 1) truth[(f + 1) % (HISTORY * 4)] = me->base;
            if (me->live.phase == PLAY) played++;
            if (i == 0 && me->base.phase == PLAY && me->base.m.tick > 1) { delayed += me->delay > 0; lagged += me->base.m.lag[0] > 0; for (int p = 0; p < MAXP; p++) assert(me->base.m.lag[p] <= LAG_MAX && (!me->base.seat[p].cpu || !me->base.m.lag[p])); }
            if (i == 0 && now_ms > 40000 && now_ms < 44000) gone = humans(&me->live) == folk && me->live.gone;
            if (i && me->status == NET_ON && me->basef != old && me->basef <= net[0].basef) {
                const Room *t = &truth[me->basef % (HISTORY * 4)];
                if (t->frame == me->basef) { checks++; wrong += memcmp(t, &me->base, sizeof *t) != 0; }
            }
        }
    }
    int on = 0, apart = 0;
    for (int i = 0; i < n; i++) { on += net[i].status == NET_ON; if (i && net[i].status == NET_ON && abs(net[i].livef - net[0].livef) > apart) apart = abs(net[i].livef - net[0].livef); }
    printf("  %2d players, %-22s: %d compared, %d different; %s replays %.1f frames a second, deepest %d, too late %d; delay %d; joiner %.1f, deepest %d; at most %d frames apart; resyncs %d; host %d kB/s, %d packets/s\n", folk, what, checks, wrong, server_room ? "server" : "host",
           net[0].replayed / (float)seconds, net[0].deepest, net[0].late, net[0].delay, net[1].replayed / (float)seconds, net[1].deepest, apart, abs(net[n - 1].resyncs), bytes / 1000 / seconds, packets / seconds);
    if (wrong || checks <= 1000 || played <= 1000) printf("    wrong %d checks %d played %d apart %d\n", wrong, checks, played, apart);
    assert(!wrong && checks > 1000 && played > 1000 && apart <= 8 + (w.delay + w.jitter) / 16);
    assert(!delayed == !lagged); // the delay reaches the games as m->lag
    assert(on == n && gone == trouble);
    assert(humans(&net[0].live) == folk && people(&net[0].live) == (cpus ? cpus : folk));
    if (server_room) assert(net[0].seat < 0 && net[0].live.server && net[0].peer[0].used); // seat 0 is a person's
    for (int i = 0; i < in_air; i++) free(air[i].data);
}

// ---- lagtest (decision 0147): what people feel Far away, when each Miyoo has its own connection. Measures, checks nothing but "everyone sees the same game".
// server: device 0 is the Park server in a data centre (net_host_server): no seat, never plays. Whoever is in seat 0 starts the games.
// own_delay: each person's buttons wait as long as their own connection needs, instead of everyone the worst one's (overrides Net.delay from outside, Row.lag is then wrong for the games)
typedef struct { double play, delay, rollbacks, replayed, deep[64], stalled, frames, cut, presses, lost, late; } Feel;
static struct Hand { int dir, until, a_from, a_to, b_from, b_to; } hand[DEVS]; // cleared for each run
static int human(int p, int f) { // more like a person than buttons(): a direction for 0.2 to 0.8 s, a tap of A (5 to 8 frames) about every second, B now and then, sometimes held
    struct Hand *h = &hand[p];
    if (f >= h->until) { static const uint16_t d[9] = { 0, 1, 2, 4, 8, 5, 6, 9, 10 }; h->dir = d[roll(9)]; h->until = f + 12 + roll(38); }
    if (f >= h->a_to + 4 && roll(60) == 0) { h->a_from = f; h->a_to = f + 5 + roll(4); }
    if (f >= h->b_to + 4 && roll(150) == 0) { h->b_from = f; h->b_to = f + 5 + (roll(3) ? roll(4) : 20 + roll(30)); }
    return h->dir | (f >= h->a_from && f < h->a_to ? BTN_A : 0) | (f >= h->b_from && f < h->b_to ? BTN_B : 0);
}
static Feel feel[DEVS];
static uint16_t sent[DEVS][4096]; static int sent_f[DEVS][4096];
static double paused, play_seconds;
static int press_ok[DEVS];
static void lagrun(int n, int game, int server, int own_delay, int seconds) {
    static Room truth[HISTORY * 4];
    static uint16_t known[HISTORY];
    int checks = 0, wrong = 0, filled[DEVS], mine[MAXP] = { 0 };
    in_air = now_ms = bytes = packets = 0; memset(truth, 0, sizeof truth); memset(stall_until, 0, sizeof stall_until);
    memset(net, 0, sizeof net); memset(sent_f, -1, sizeof sent_f); memset(hand, 0, sizeof hand);
    for (int i = 0; i < DEVS; i++) { ids[i] = owner[i] = i; filled[i] = -1; }
    server_room = server; host_up(game); server_room = 0; net[0].patient = 1;
    for (now_ms = 0; now_ms < seconds * 1000; now_ms++) {
        legs_tick();
        deliver();
        for (int i = 0; i < n; i++) {
            int ms = now_ms + i * 5, frame = (int)(ms * (int64_t)(60000 + i * 20) / 1000000);
            if (frame == (int)((ms - 1) * (int64_t)(60000 + i * 20) / 1000000) || now_ms < i * 400) continue;
            Net *me = &net[i];
            if (i && me->status == NET_OFF) net_join(me, air_send, &ids[i], i % 3, 100 + i);
            int b = human(i, frame), lead = me->status == NET_ON && me->seat == 0; // the room starter, or on a Park server the person in seat 0: starts the games
            if (me->status == NET_ON && me->live.phase == LOBBY) b = !lead ? frame & 16 ? BTN_A | BTN_RIGHT : 0 : humans(&me->live) >= n - server ? frame % 64 < 4 && me->live.picker != 1 ? BTN_UP : b & BTN_A : 0; // Up: faces the cabinet (0148)
            if (me->status == NET_ON && me->live.phase == LOBBY && !lead && me->seat >= 0 && me->live.seat[me->seat].locked) b = 0;
            if (me->status == NET_ON && me->live.phase != LOBBY && me->live.phase != PLAY) b = frame & 16 ? BTN_A : 0;
            if (own_delay && me->status == NET_ON) { // each their own: what the host measured for their buttons, with the in-game rule of measure()
                if (!i && me->clock % 30 == 0) for (int p = 0; p < MAXP; p++) mine[p] = clampi(me->peer[p].slow - 1, 0, DELAY_MAX);
                me->delay = i ? mine[me->seat >= 0 ? me->seat : 0] : 0; // the host's own buttons need no wait to reach the host (the server has none)
            }
            int old = me->basef, rb = me->rollbacks, rp = me->replayed, final = me->final;
            if (!i) for (int f = me->final + 1; f <= me->livef; f++) known[f & (HISTORY - 1)] = me->rows[f & (HISTORY - 1)].known;
            net_tick(me, b);
            int s = me->seat; // a Miyoo host: 0, the server: -1
            if (me->status == NET_ON && s >= 0) {
                if (me->filled < filled[i]) filled[i] = me->filled;
                for (int k = filled[i] + 1; k <= me->filled; k++) { sent[i][k & 4095] = me->rows[k & (HISTORY - 1)].in[s]; sent_f[i][k & 4095] = k; }
                filled[i] = me->filled;
            }
            if (i == 0) for (int f = old; f < me->basef; f++) if (f == me->basef - 1) truth[(f + 1) % (HISTORY * 4)] = me->base;
            if (i && me->status == NET_ON && me->basef != old && me->basef <= net[0].basef) {
                const Room *t = &truth[me->basef % (HISTORY * 4)];
                if (t->frame == me->basef) { checks++; wrong += memcmp(t, &me->base, sizeof *t) != 0; }
            }
            if (net[0].live.phase != PLAY) continue;
            Feel *e = &feel[i];
            e->play++; e->delay += me->delay; e->stalled += me->stalled || me->lost || me->status != NET_ON;
            if (me->rollbacks > rb) { e->rollbacks++; e->replayed += me->replayed - rp; e->deep[clampi(me->replayed - rp, 0, 63)]++; }
            if (i) continue;
            play_seconds += 1 / 60.0;
            paused += (me->live.wait || me->live.gone || me->live.pause) / 60.0;
            for (int f = final + 1; f <= me->final; f++) { // frames that just became certain: whose buttons came too late, and were presses lost?
                const Row *r = &me->rows[f & (HISTORY - 1)];
                for (int d = 1; d < n; d++) {
                    int p = net[d].seat;
                    if (net[d].status != NET_ON || p < 0 || !(r->present >> p & 1)) continue;
                    Feel *x = &feel[d];
                    x->frames++; x->cut += !(known[f & (HISTORY - 1)] >> p & 1);
                    if (sent_f[d][f & 4095] != f) continue;
                    int a = sent[d][f & 4095] & BTN_A, before = sent_f[d][(f - 1) & 4095] == f - 1 && sent[d][(f - 1) & 4095] & BTN_A, got = r->in[p] & BTN_A;
                    if (a && !before) { x->presses++; x->late += !got; press_ok[d] = got; } // a press: does any of its frames count? Does it start on time?
                    else if (a) press_ok[d] |= got;
                    else if (before) x->lost += !press_ok[d];
                }
            }
        }
    }
    for (int i = 0; i < in_air; i++) free(air[i].data);
    assert(!wrong && checks > 1000);
}
static void lagtest(const char *what, int n, int game, int server, int own_delay, Leg host, Leg guest, Leg odd, int odd_one) { // odd: the leg of device odd_one (a guest), -1: none
    static const int seeds[] = { 12345, 777, 4242 };
    double sec = 0, pause = 0;
    Feel good = { 0 }, bad = { 0 };
    for (int s = 0; s < 3; s++) {
        dice = seeds[s]; per_leg = 1; memset(feel, 0, sizeof feel); paused = play_seconds = 0;
        for (int i = 0; i < DEVS; i++) leg[i] = i ? i == odd_one ? odd : guest : host;
        lagrun(n, game, server, own_delay, 90);
        sec += play_seconds; pause += paused;
        for (int i = server; i < n; i++) { // the referee isn't a person
            Feel *to = (i == 0 && host.delay > guest.delay && !server) || i == odd_one ? &bad : &good, *e = &feel[i];
            double *a = (double *)to, *b = (double *)e;
            for (unsigned k = 0; k < sizeof(Feel) / sizeof(double); k++) a[k] += b[k];
        }
    }
    per_leg = 0;
    for (int w = 0; w < 2; w++) {
        Feel *e = w ? &bad : &good;
        if (!e->play) continue;
        double all = 0, sum = 0; int p95 = 0, most = 0;
        for (int k = 0; k < 64; k++) { all += e->deep[k]; if (e->deep[k]) most = k; }
        for (; p95 < 63 && (sum += e->deep[p95]) < all * 0.95; p95++) {}
        printf("| %s | %d | %s | %.1f (%.0f ms) | %.1f | %.1f | %d | %d | %.1f%% | %.1f%% | %.2f%% | %.2f%% | %.1f s |\n", w ? "" : what, n - server, w ? "on the hotspot" : "good Wi-Fi",
               e->delay / e->play, e->delay / e->play * 1000 / 60, e->rollbacks / e->play * 60, e->rollbacks ? e->replayed / e->rollbacks : 0, p95, most,
               e->frames ? 100 * e->cut / e->frames : 0, e->presses ? 100 * e->late / e->presses : 0, e->presses ? 100 * e->lost / e->presses : 0, 100 * e->stalled / e->play, sec ? pause / sec * 60 : 0);
    }
}
static void lagtests(void) {
    // ms one way from a Miyoo to Cloudflare (or to the server), up to +jitter, lost per thousand, stalls
    Leg good = { 40, 10, 5, 0, 0 }, hotspot = { 120, 60, 30, 5000, 400 }, dc = { 8, 2, 0, 0, 0 }, near = { 20, 6, 5, 0, 0 }; // dc: the referee in a data centre near the family
    printf("| scenario | players | who | button delay, frames | rollbacks a second | frames replayed, average | 95%% at most | most | buttons cut | presses late | presses lost | frames stalled | paused, s a minute |\n");
    printf("|---|---|---|---|---|---|---|---|---|---|---|---|---|\n");
    for (int g = 0; g < game_count; g++) {
        const char *name = games[g]->name;
        int sizes[3] = { 4, 8, 2 }; // 2: only Ping Pong, 1 against 1 (0147: with a server that takes no seat, now it can be measured)
        for (int z = 0; z < 3; z++) {
            if (z == 2 && strcmp(name, "Ping Pong")) continue;
            int n = sizes[z];
            if (n > games[g]->max) { if (z == 1) continue; n = games[g]->max; }
            char t[80];
            snprintf(t, sizeof t, "%s a) everyone good", name); lagtest(t, n, g, 0, 0, good, good, good, -1);
            if (!g && !z) { snprintf(t, sizeof t, "%s a') everyone good, 20 ms", name); lagtest(t, n, g, 0, 0, near, near, near, -1); }
            snprintf(t, sizeof t, "%s b) host on hotspot", name); lagtest(t, n, g, 0, 0, hotspot, good, good, -1);
            snprintf(t, sizeof t, "%s b+e) b + own delay each", name); lagtest(t, n, g, 0, 1, hotspot, good, good, -1);
            snprintf(t, sizeof t, "%s c) a guest on hotspot", name); lagtest(t, n, g, 0, 0, good, good, hotspot, n - 1);
            snprintf(t, sizeof t, "%s e) c + own delay each", name); lagtest(t, n, g, 0, 1, good, good, hotspot, n - 1);
            snprintf(t, sizeof t, "%s d) server, everyone good", name); lagtest(t, n + 1, g, 1, 0, dc, good, good, -1);
            snprintf(t, sizeof t, "%s d) server, one on hotspot", name); lagtest(t, n + 1, g, 1, 0, dc, good, hotspot, n);
            snprintf(t, sizeof t, "%s d+e) server, hotspot, own delay", name); lagtest(t, n + 1, g, 1, 1, dc, good, hotspot, n);
        }
    }
}

// ---- stories: what happens when people drop out, walk away or leave. n devices that behave normally, until the story changes something
static int n_dev, lead, lazy[DEVS], press[DEVS], press_for[DEVS], waited, changes, counted, told_cpu;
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
            if (me->status == NET_ON && me->seat == r->boss && r->phase == RESULT && r->party_at < 0 && r->again && again_fits(r)) b = tap ? r->sure ? BTN_B : BTN_RIGHT : 0; // the boss chooses "Back to the park", then A, A
            if (me->status == NET_ON && r->phase == PLAY && r->game < game_count && !strcmp(games[r->game]->name, "Ping Pong") && me->clock % 64 < 4) b |= me->clock & 64 ? BTN_B : BTN_A; // it waits for a pick and a serve (0146: also in Party Mode): A or B now and then
                                                                                                                       // (B too: a B kept down after a pause (.charge) waits for a new press)
            if (lazy[i]) b = 0;
            if (press_for[i]) { press_for[i]--; b = press[i]; }
            if (!i && !me->server && me->status == NET_ON && me->base.kick > 1 && me->base.kick <= MAXP && me->peer[me->base.kick - 1].used) net_order(me, ORDER_REMOVE | (me->base.kick - 1)); // as core.c: the boss removed someone
            net_tick(me, b);
        }
        const Room *h = &net[0].live;
        waited |= h->wait; changes += !!(h->wait) != was; was = !!h->wait; counted |= h->thaw > 0 && !h->wait && !h->pause; told_cpu |= h->news == 3 && h->news_at > h->frame - 5;
    }
}
static void tap(int i, int b) { press[i] = b; press_for[i] = 8; run(400); }
static void start(void) { tap(lead, BTN_UP); tap(lead, BTN_A); tap(lead, BTN_A); } // the room starter (on a Park server whoever is in seat 0) opens the game cabinet and starts (0145). Then 3 seconds of "starts in 3..."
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
    for (int i = 0; i < DEVS; i++) ids[i] = owner[i] = i;
    host_up(game);
    for (int i = 1; i < n; i++) net_join(&net[i], air_send, &ids[i], i, 100 + i);
    run(3000);
    assert(humans(&net[0].live) == n - server_room);
    lead = 0;
    for (int i = 1; i < n && server_room; i++) if (net[i].seat == 0) lead = i; // on a Park server the first to arrive has seat 0
    assert(net[lead].seat == 0);
    tap(lead, BTN_UP); assert(at_cabinet(&net[0].live, 0)); // the room starter faces down at first (0148): Up turns to the cabinet
    fresh();
}
static void move_house(int i) { static int next; next = next % 50 + 1; ids[i] = 20 + next; owner[ids[i]] = i; } // a new address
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
static int dev_of(int seat) { for (int i = 1; i < n_dev; i++) if (net[i].status == NET_ON && net[i].seat == seat) return i; return -1; }
static int boss_dev(void) { for (int i = net[0].server; i < n_dev; i++) if (net[i].status == NET_ON && net[i].seat == H.boss) return i; return -1; }
static void stories(void) {
    struct Wifi good = { 3, 6, 0, 0 }, ok = { 6, 20, 2, 400 }, bad = { 15, 50, 10, 100 };
    begin(3, 0, ok); start(); until(PLAY); fresh();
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

    begin(3, 0, ok); start(); until(PLAY); fresh(); // flapping
    s = seat_of(2); cut[2] = 1; run(2500); for (int k = 0; k < 20; k++) { cut[2] = k & 1; run(k & 1 ? 500 : 250); }
    assert(H.wait && changes == 1 && H.seat[s].drops == 1); cut[2] = 0; run(4000); assert(!H.wait && changes == 2); all_same("flapping: one pause, no flicker");
    fresh(); cut[2] = 1; run(5000); net_leave(&net[2]); ids[2] = 2; move_house(2); cut[2] = 0; net_join(&net[2], air_send, &ids[2], 5, 102); run(4000);
    assert(seat_of(2) == s && !H.wait && humans(&H) == 3 && H.m.here[s]); all_same("switched off and joined again: the old seat");

    begin(4, 0, ok); start(); until(PLAY); s = seat_of(1); // the host's choices
    lazy[1] = 1; run(1000); net_order(&net[0], ORDER_CPU | s); run(1000); assert(H.seat[s].stand && H.news == 3); run(3000); assert(H.seat[s].stand);
    tap(1, BTN_LEFT); assert(!H.seat[s].stand && H.news == 4); all_same("CPU for someone who walked away, until they press something");
    cut[1] = 1; run(2500); assert(H.wait); net_order(&net[0], ORDER_CPU | s); run(3000); assert(!H.wait && H.seat[s].stand && !H.thaw); cut[1] = 0; run(1500); assert(!H.seat[s].stand); all_same("CPU for someone who is gone, until they are back");
    cut[1] = 1; run(2500); assert(H.wait); // the 2nd time it still waits
    net_order(&net[0], ORDER_WITHOUT | s); run(3500); assert(!H.wait && !H.m.here[s] && H.seat[s].on && H.phase == PLAY); cut[1] = 0; run(1500); assert(H.seat[s].on && !H.m.here[s] && net[1].status == NET_ON); all_same("going on without someone: they keep their seat and watch");
    lazy[1] = 0; s = seat_of(2); cut[2] = 1; run(2500); assert(H.wait); net_order(&net[0], ORDER_REMOVE | s); run(3500); assert(!H.wait && humans(&H) == 3 && H.news == 2);
    cut[2] = 0; run(2000); assert(net[2].status == NET_OUT && humans(&H) == 3); net_join(&net[2], air_send, &ids[2], 2, 102); run(1500); assert(net[2].status == NET_ON && humans(&H) == 4); all_same("removed while gone: told when back, can join again");
    net_order(&net[0], ORDER_REMOVE | seat_of(3)); run(1000); assert(net[3].status == NET_OUT && humans(&H) == 3); run(5000); assert(humans(&H) == 3); all_same("removed: doesn't come back by itself");
    cut[1] = 1; run(2500); net_order(&net[0], ORDER_LOBBY); run(500); assert(H.phase == LOBBY && !H.wait && H.gone); cut[1] = 0; run(1500); assert(!H.gone && humans(&H) == 3 && H.phase == LOBBY); all_same("back to the lobby while someone is gone");

    begin(3, 0, ok); start(); until(PLAY); run(1000); s = seat_of(1); // START
    press[1] = BTN_PAUSE; press_for[1] = 12; run(400); assert(H.pause == s + 1 && net[2].live.pause == s + 1); t = H.m.tick; run(60000); assert(H.m.tick == t);
    tap(2, BTN_GO); assert(H.pause); press[0] = BTN_GO; press_for[0] = 12; run(1000); assert(!H.pause && H.thaw && H.m.tick == t); run(2000); assert(H.m.tick > t);
    tap(1, BTN_PAUSE); assert(H.pause == s + 1); tap(1, BTN_GO); assert(!H.pause); run(2500); tap(1, BTN_PAUSE); net_leave(&net[1]); run(400); assert(!H.pause && H.phase == PLAY); all_same("START by a guest; only they or the host continue; pauser leaves");
    run(2500); fresh(); net_leave(&net[2]); run(500); assert(!waited && H.phase == FINISH && H.news == 1); until(RESULT); until(LOBBY); all_same("leaving on purpose: no pause, and the result with too few people");

    for (int k = 0; k < 2; k++) { // gone in the lobby, the how-to, the teams, the results
        begin(3, k ? 2 : 0, ok); s = seat_of(1); cut[1] = 1; run(5000); assert(humans(&H) == 3 && H.gone == 1 << s); cut[1] = 0; run(1500); assert(!H.gone && H.phase == LOBBY);
        tap(0, BTN_A); // the cabinet
        if (k) { for (int q = 0; q < 3; q++) tap(0, BTN_RIGHT); tap(0, BTN_A); tap(0, BTN_RIGHT); } // Choose teams
        lazy[1] = 1; press[0] = BTN_A; press_for[0] = 8; run(3400);
        assert(H.phase == (k ? TEAMS : HOWTO));
        cut[1] = 1; run(60000); assert(H.phase == (k ? TEAMS : HOWTO) && waits(&H) == 1 << s); lazy[1] = 0; cut[1] = 0; until(PLAY); assert(!H.wait && H.m.here[s]);
        until(FINISH); lazy[1] = 1; lazy[0] = 1; until(RESULT); cut[1] = 1; run(60000); assert(H.phase == RESULT && waits(&H) == 1 && H.boss == 0); lazy[0] = 0; until(LOBBY); cut[1] = 0; lazy[1] = 0; run(3000);
        all_same(k ? "gone in the lobby and the teams; the results only wait for who picked (0145)" : "gone in the lobby and the how-to; the results only wait for who picked (0145)");
    }
    begin(3, 0, ok); s = seat_of(1); start(); lazy[1] = 1; run(30000); assert(H.phase == HOWTO); net_order(&net[0], ORDER_GO); run(500); assert(H.phase == COUNT && H.seat[s].stand); until(RESULT); lazy[0] = 1; run(60000); assert(H.phase == RESULT); lazy[0] = 0; until(LOBBY); all_same("the host goes on from the how-to (a CPU plays for who wasn't ready, 0148); the results wait for them only");

    begin(4, game_count, ok); start(); // Party Mode, someone gone in every kind of screen
    s = seat_of(3); until(HOWTO); lazy[3] = 1; cut[3] = 1; run(5000); assert(H.phase == HOWTO); lazy[3] = 0; cut[3] = 0; until(PLAY); run(3000); cut[3] = 1; run(4000); assert(H.wait == 1 << s); cut[3] = 0; until(RESULT); points = H.seat[s].points;
    lazy[3] = 1; cut[3] = 1; lazy[0] = 1; run(20000); assert(H.phase == RESULT && H.party_at == 0 && waits(&H) == 1); // Party Mode's pages between games: only the picker goes on (0145), not someone who is gone
    cut[3] = 0; move_house(3); run(2000); lazy[0] = 0; until(HOWTO); lazy[3] = 0; until(PLAY); assert(H.party_at == 1 && H.seat[s].points == points && H.m.here[s]);
    cut[3] = 1; run(3000); net_order(&net[0], ORDER_CPU | s); until(RESULT); until(PLAY); assert(H.party_at == 2 && H.seat[s].stand); cut[3] = 0; until(PODIUM); lazy[2] = lazy[0] = 1; run(90000); assert(H.phase == PODIUM && waits(&H) == 1); lazy[0] = 0; until(LOBBY); lazy[2] = 0; // the podium too: only the picker
    all_same("Party Mode: gone in the how-to, the game and the results");

    begin(4, 0, ok); start(); until(PLAY); // the host is the one who is gone
    for (int k = 0; k < 4; k++) { cut[0] = 1; run(4000); assert(net[1].lost && net[2].lost && H.wait); cut[0] = 0; run(4500); assert(!H.wait && !net[1].lost && humans(&H) == 4 && !told_cpu); }
    all_same("the host's own connection, 4 times: everyone waits, no CPUs");

    begin(2, 0, good); net_join(&net[2], air_send, &ids[2], 7, 101); n_dev = 3; run(6000); assert(humans(&H) == 3 && seat_of(1) != seat_of(2)); all_same("two copies of one SD card");

    begin(2, 1, ok); start(); until(PLAY); lazy[0] = lazy[1] = 1; run(15 * 60000); assert(H.phase == PLAY && !H.m.score[0] && !H.m.score[1]); all_same("Ping Pong: 15 minutes without a button, it still waits");

    begin(10, 0, bad); start(); until(PLAY); fresh();
    cut[4] = cut[7] = 1; run(4000); assert(H.wait == (1 << seat_of(4) | 1 << seat_of(7))); cut[4] = 0; run(2500); assert(H.wait == 1 << seat_of(7)); move_house(7); cut[7] = 0; run(6000); assert(!H.wait && humans(&H) == 10);
    all_same("10 players on bad Wi-Fi, two gone at once");

    for (int round = 0; round < (getenv("ROUNDS") ? atoi(getenv("ROUNDS")) : 12); round++) { // anything, at any moment
        static const int orders[] = { ORDER_CPU, ORDER_REMOVE, ORDER_WITHOUT, ORDER_LOBBY, ORDER_GO };
        int srv = round % 4 == 3, n = 2 + roll(7) + srv; // every 4th round on a Park server: device 0 has no seat
        server_room = srv; begin(n, round % 3 == 2 ? game_count : round % 3 * 2, round & 1 ? bad : ok); server_room = 0;
        for (int k = 0; k < 120; k++) {
            int i = 1 + roll(n - 1), what = roll(12), boss = srv ? boss_dev() : 0;
            if (what < 4) cut[i] ^= 1;
            if (what == 4) move_house(i);
            if (what == 5) { press[i] = roll(2) ? BTN_PAUSE : BTN_GO; press_for[i] = 12; }
            if (what == 6 && boss >= 0) { press[boss] = roll(2) ? BTN_PAUSE : BTN_GO; press_for[boss] = 12; }
            if (what == 7 && !srv) net_order(&net[0], orders[roll(5)] | i);
            if (what == 7 && srv && boss > 0) { press[boss] = BTN_CMD | orders[roll(5)] | (net[i].seat >= 0 ? net[i].seat : 0); press_for[boss] = 12; } // the boss's orders as commands
            if (what == 8) { if (roll(2)) net_leave(&net[i]); net_join(&net[i], air_send, &ids[i], i, 100 + i); }
            if (what == 9) lazy[i] ^= 1;
            if (what == 10) cut[0] = !roll(3);
            if (what == 11) { press[i] = WISH(roll(3)); if (!roll(3)) press[i] = BTN_WISH | roll(63); press_for[i] = 12; }
            int l = srv ? dev_of(0) : 0;
            if (H.phase == LOBBY && roll(2) && l >= 0) { press[l] = BTN_A; press_for[l] = 8; }
            run(roll(3000));
        }
        memset(cut, 0, sizeof cut); memset(lazy, 0, sizeof lazy); run(3000);
        for (int i = 1; i < n; i++) if (net[i].status != NET_ON) net_join(&net[i], air_send, &ids[i], i, 100 + i);
        run(6000);
        if (H.gone || H.wait || humans(&H) != n - srv) { printf("round %d%s: %d of %d people, gone %x, waits for %x\n", round, srv ? " (Park server)" : "", humans(&H), n - srv, (int)H.gone, (int)H.wait); for (int i = 0; i < n; i++) printf("  %d: status %d seat %d lost %d stalled %d final %d live %d base %d resyncs %d drift %.1f\n", i, net[i].status, net[i].seat, net[i].lost, net[i].stalled, net[i].final, net[i].livef, net[i].basef, net[i].resyncs, net[i].drift); exit(1); }
        int boss = srv ? boss_dev() : 0; assert(boss >= 0);
        press[boss] = BTN_GO; press_for[boss] = 12; run(4000); assert(!H.pause && !H.thaw);
        until(H.phase == LOBBY ? LOBBY : H.party_at >= 0 ? PODIUM : RESULT);
        all_same(srv ? "chaos on a Park server" : "chaos");
    }
}
static void wish_(int i, int b) { press[i] = b; press_for[i] = 12; run(500); }
static int wants(int i) { for (int k = 1; k < n_dev; k++) if (net[k].status == NET_ON) assert(net[k].live.seat[seat_of(i)].wish == H.seat[seat_of(i)].wish); return H.seat[seat_of(i)].wish - 1; } // the same on every device. -1: nothing
static void wish_stories(void) { // Stop the Clock 0, Ping Pong 1 (2 to 10 people, 0146), Ice Hockey 2
    struct Wifi ok = { 6, 20, 2, 400 }, bad = { 15, 50, 10, 100 };
    begin(4, 0, ok);
    wish_(1, WISH(2)); assert(wants(1) == 2 && top_wish(&H) == 2); wish_(1, WISH(PARTY)); assert(wants(1) == PARTY && top_wish(&H) == PARTY); wish_(1, NO_WISH); assert(wants(1) < 0 && top_wish(&H) < 0);
    wish_(0, WISH(2)); wish_(2, WISH(0 | ENDLESS)); wish_(3, WISH(20)); assert(wants(0) == 2 && wants(2) < 0 && wants(3) < 0); wish_(0, NO_WISH); assert(wants(0) < 0); // the room starter too (0145); games that don't exist
    wish_(1, WISH(1)); wish_(2, WISH(1)); wish_(3, WISH(2)); assert(wants(1) == 1 && top_wish(&H) == 1 && H.phase == LOBBY && !H.game && !H.picking && !H.focus && H.seat[1].locked); // Ping Pong fits 4 people since 0146: two wish it
    all_same("wishes: set, moved, taken back; nothing else changes");
    int s = seat_of(3); cut[3] = 1; run(5000); assert(H.gone && wants(3) == 2); cut[3] = 0; run(1500); assert(seat_of(3) == s && wants(3) == 2);
    cut[3] = 1; run(5000); move_house(3); cut[3] = 0; run(2000); assert(!H.gone && wants(3) == 2); all_same("a wish stays when the connection drops");
    net_leave(&net[3]); run(500); assert(top_wish(&H) == 1); // 1 and 2 still wish Ping Pong (fits 3 since 0146)
    net_join(&net[3], air_send, &ids[3], 3, 103); run(1500); assert(humans(&H) == 4 && wants(3) < 0); all_same("a wish goes when they leave");
    wish_(1, WISH(0)); wish_(2, WISH(2)); wish_(3, WISH(PARTY)); lazy[1] = 1;
    tap(0, BTN_A); press[0] = BTN_A; press_for[0] = 8; run(30); press[1] = WISH(19); press_for[1] = 60; run(6000); assert(H.phase == HOWTO && !H.seat[seat_of(1)].page && !H.seat[seat_of(1)].ready && wants(1) == 0); // still sending a wish when the host starts: not a button
    lazy[1] = 0; until(PLAY); run(300); assert(wants(1) < 0 && wants(2) == 2 && wants(3) == PARTY); until(LOBBY); assert(wants(2) == 2); all_same("a wish goes once the game was played");
    begin(4, PARTY, ok); wish_(1, WISH(0)); wish_(2, WISH(2)); wish_(3, WISH(PARTY)); start(); until(PLAY); run(300); assert(wants(3) < 0 && (wants(1) < 0) == !H.game && (wants(2) < 0) == (H.game == 2)); all_same("Party Mode, and the games in it");
    begin(10, 0, bad); for (int i = 1; i < 10; i++) { press[i] = WISH(i % 3 ? 2 : PARTY); press_for[i] = 12; } run(2000); for (int i = 1; i < 10; i++) assert(wants(i) == (i % 3 ? 2 : PARTY));
    assert(top_wish(&H) == 2); cut[4] = 1; run(4000); for (int i = 1; i < 10; i += 2) { press[i] = NO_WISH; press_for[i] = 12; } run(2000); cut[4] = 0; run(3000); assert(wants(4) == 2 && wants(5) < 0 && wants(6) == PARTY); all_same("10 people wish at once on bad Wi-Fi");
}
static void pingpong_teams(void) { // Ping Pong in teams (0146): 3 against 3 pick their partners at the same moment on bad Wi-Fi, then CPUs play for everyone but the host
    struct Wifi bad = { 15, 50, 10, 100 };
    int g = -1;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Ping Pong")) g = k;
    if (g < 0) return;
    begin(6, g, bad); start(); until(PLAY); run(1000); assert(H.m.teams && H.phase == PLAY && !H.m.over);
    for (int i = 0; i < 6; i++) { press[i] = BTN_A; press_for[i] = 20; }
    run(3000); all_same("Ping Pong in teams: everyone picks at once on bad Wi-Fi");
    for (int i = 1; i < 6; i++) lazy[i] = 1;
    run(500); // their last taps are on their way: a press that arrives after the order would end the CPU's turn at once
    for (int i = 1; i < 6; i++) { net_order(&net[0], ORDER_CPU | seat_of(i)); run(300); }
    for (int k = 0; k < 3000 && H.phase != FINISH && H.phase != RESULT; k++) { press[0] = k & 1 ? BTN_A : 0; press_for[0] = 30; run(500); } // the host serves now and then
    until(RESULT); assert(H.m.teams && count_here(&H.m) == 6);
    all_same("Ping Pong in teams: CPUs play for five, every match ends");
    for (int n = 2; n <= 3; n++) { // Party Mode has Ping Pong since 0146: 2 people 1 v 1, 3 in teams with a CPU; it never stalls the party
        int played = 0;
        begin(n, game_count, (struct Wifi){ 6, 20, 2, 400 }); start();
        for (int k = 0; k < 20000 && H.phase != PODIUM; k++) { run(100); if (H.phase == PLAY && H.game == g) { played = 1; assert(H.m.teams == (n > 2)); } }
        assert(played && H.phase == PODIUM);
        all_same(n > 2 ? "Party Mode: Ping Pong in teams for 3" : "Party Mode: Ping Pong 1 v 1 for 2");
    }
}
// Ping Pong's pick screen and leavers (0146), on the game alone. PongHead: the start of games/pingpong.c's Pong (keep it the same)
typedef struct { int32_t stage, timer, tables, hold, holder, finish; int8_t table[MAXP], cur[MAXP], watch[MAXP]; } PongHead;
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
static void pong_hold(void) { // "Hold A: Pair the rest" belongs to the boss (m->boss, 0145), not to seat 0: Dad holding A to pick someone pairs nobody else
    const GameDef *d = NULL;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Ping Pong")) d = games[k];
    if (!d) return;
    static uint64_t mem[GAME_BYTES / 8];
    static Match m;
    void *st = mem;
    const PongHead *P = (const PongHead *)st;
    uint16_t none[MAXP] = { 0 }, b[MAXP];
    memset(&m, 0, sizeof m); memset(mem, 0, sizeof mem);
    m.seed = 99; m.luck = 5; m.teams = 1; m.players = 10; m.boss = 3; // a guest picked the game
    for (int p = 0; p < 10; p++) { m.here[p] = 1; m.who[p] = p; m.team[p] = p & 1; }
    d->start(st, &m);
    for (int f = 0; f < 30; f++) pong_frame(d, st, &m, none);
    memcpy(b, none, sizeof b); b[0] = BTN_A;
    for (int f = 0; f < 200; f++) pong_frame(d, st, &m, b); // seat 0 picks someone and keeps holding A: only their own pair
    assert(P->stage == 0 && P->tables == 1 && P->table[0] >= 0 && !P->hold);
    memcpy(b, none, sizeof b); b[3] = BTN_A;
    for (int f = 0; f < 60; f++) pong_frame(d, st, &m, b); // the boss picks too, and holds
    assert(P->stage == 0 && P->tables == 2 && P->table[3] >= 0 && P->hold == 60);
    m.boss = 5; pong_frame(d, st, &m, b); assert(!P->hold && P->holder == 5); // the powers moved (3 dropped them): 3's hold no longer counts
    m.boss = 3; for (int f = 0; f < 10; f++) pong_frame(d, st, &m, b); assert(!P->hold); // back to 3, still holding: it needs a new press
    pong_frame(d, st, &m, none);
    for (int f = 0; f < 89; f++) pong_frame(d, st, &m, b);
    assert(P->stage == 0 && P->tables == 2);
    pong_frame(d, st, &m, b); // HOLD_PAIR (90) frames: the rest at random
    assert(P->stage != 0 && P->tables == 5);
    for (int p = 0; p < 10; p++) assert(P->table[p] >= 0);
    printf("  ok: Ping Pong: the boss (not seat 0) holds A to pair the rest; a new boss starts again\n");
}
// 0148: after your match you watch a match still on, and the boss (only after their own match) holds A: CPUs finish the other matches from the score as it is.
// Seat 1 is a person who never presses anything: their match can't end by itself (it waits for their serve), only the CPUs finish it
static void pong_mixed(const GameDef *d, void *st, Match *m, const int *b) { // b[p] < 0: a CPU
    for (int p = 0; p < MAXP; p++) { int now = !m->here[p] ? 0 : b[p] < 0 ? d->cpu(st, m, p) : b[p]; m->pressed[p] = now & ~m->held[p]; m->held[p] = now; m->lag[p] = 0; }
    d->step(st, m); m->tick++;
}
static void pong_finish(void) {
    const GameDef *d = NULL;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Ping Pong")) d = games[k];
    if (!d) return;
    static uint64_t mem[GAME_BYTES / 8];
    static Match m;
    void *st = mem;
    const PongHead *P = (const PongHead *)st;
    int b[MAXP];
    memset(&m, 0, sizeof m); memset(mem, 0, sizeof mem);
    m.seed = 31; m.luck = 8; m.teams = 1; m.players = 6; m.boss = 0;
    for (int p = 0; p < MAXP; p++) b[p] = p < 6 ? -1 : 0;
    for (int p = 0; p < 6; p++) { m.here[p] = 1; m.who[p] = p; m.team[p] = p & 1; } // red 0, 2, 4; blue 1, 3, 5
    d->start(st, &m);
    b[1] = 0; for (int f = 0; f < 30; f++) pong_mixed(d, st, &m, b);
    b[1] = BTN_A; pong_mixed(d, st, &m, b); b[1] = 0; pong_mixed(d, st, &m, b); // 1 picks 2; the CPUs pair up by themselves
    assert(P->stage != 0 && P->tables == 3 && P->table[1] == P->table[2] && P->table[0] != P->table[1]);
    int f = 0;
    for (; f < 60 * 60 * 20 && P->watch[0] < 0; f++) pong_mixed(d, st, &m, b); // a CPU plays the boss's match
    assert(P->watch[0] >= 0 && !m.over && !P->finish);
    assert(P->watch[0] != P->table[0]); // a match is still on (at least 1's): they watch one of those, not their own finished table
    b[0] = BTN_A; for (int k = 0; k < 89; k++) pong_mixed(d, st, &m, b);
    assert(!P->finish && P->hold == 89);
    pong_mixed(d, st, &m, b); assert(P->finish && P->watch[1] == P->table[1]); // HOLD_PAIR frames: CPUs finish; 1 now watches their own table
    b[0] = 0;
    for (f = 0; f < 60 * 60 * 20 && !m.over; f++) pong_mixed(d, st, &m, b);
    assert(m.over && m.score[0] / 4096 + m.score[1] / 4096 == 3); // every match ended (1's too, without a button from 1) and counted
    printf("  ok: Ping Pong: you watch a match still on, and only the boss after their match lets CPUs finish the rest\n");
}
// Curling 2 v 2 (version 24): each person throws 2 stones in a row, the teams taking turns; someone who leaves: the teammate throws the rest.
// CurlHead: the start of games/curling.c's Curl (keep it the same)
typedef struct { int32_t phase, t, end, turn, turns, lead, thrower; } CurlHead;
static int curl_game(const GameDef *d, int leave_at, int threw[2][8], int *left) { // leave_at: in end 0 at this turn, the thrower leaves while aiming (-1: nobody). Returns who left
    static uint64_t mem[GAME_BYTES / 8];
    static Match m;
    const CurlHead *g = (const CurlHead *)mem;
    memset(&m, 0, sizeof m); memset(mem, 0, sizeof mem);
    m.seed = 31337; m.luck = 9; m.teams = 1; m.players = 4;
    for (int p = 0; p < 4; p++) { m.here[p] = 1; m.who[p] = p; m.team[p] = p & 1; } // red 0, 2; blue 1, 3
    for (int e = 0; e < 2; e++) for (int i = 0; i < 8; i++) threw[e][i] = -1;
    d->start(mem, &m);
    int gone = -1, was = g->phase, score_seen = 0;
    for (int f = 0; f < 60 * 60 * 20 && !m.over; f++) {
        if (gone < 0 && leave_at >= 0 && g->end == 0 && g->phase == 0 && g->turn == leave_at && g->t >= 5) { gone = g->thrower; m.here[gone] = 0; } // AIM, before the CPU presses A
        pong_frame(d, mem, &m, NULL);
        if (was == 0 && g->phase == 1 && g->end < 2 && g->turn >= 0 && g->turn < 8) threw[g->end][g->turn] = g->thrower; // AIM to SLIDE: they threw
        score_seen |= g->phase == 2;
        was = g->phase;
        if (g->phase == 0 && g->turn == 0 && g->end < 2) left[g->end] = g->lead; // who threw first in each end
    }
    assert(m.over && score_seen);
    return gone;
}
static void curling_pairs(void) {
    const GameDef *d = NULL;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Curling")) d = games[k];
    if (!d) return;
    int threw[2][8], lead[2] = { -1, -1 };
    curl_game(d, -1, threw, lead);
    for (int e = 0; e < 2; e++) {
        int n[4] = { 0 };
        for (int i = 0; i < 8; i++) {
            int team = i % 2 ? !lead[e] : lead[e], k = i / 2, want = team + 2 * ((k / 2 + e) % 2); // red 0, 2; blue 1, 3: two in a row, a different one starts each end
            if (threw[e][i] != want) { printf("Curling 2 v 2: end %d, stone %d thrown by %d, not %d\n", e, i, threw[e][i], want); exit(1); }
            n[want]++;
        }
        for (int p = 0; p < 4; p++) assert(n[p] == 2);
    }
    int gone = curl_game(d, 2, threw, lead), mate = gone ^ 2; // 2 v 2: the teammate is 2 seats away
    assert(gone >= 0 && threw[0][2] == mate); // left while aiming: the teammate throws that same stone
    for (int e = 0; e < 2; e++) for (int i = e ? 0 : 2; i < 8; i++) {
        int team = i % 2 ? !lead[e] : lead[e];
        assert(threw[e][i] >= 0 && threw[e][i] != gone); // no stone skipped
        if (team == (gone & 1)) assert(threw[e][i] == mate);
    }
    printf("  ok: Curling 2 v 2: two stones each in a row; one who leaves while aiming: the teammate throws the rest, every end scores\n");
}
// Snow Brawl's Up+B (version 24): once each time in the air; landing, a hit or the edge gives it back.
// BrawlMan: games/brawl.c's Man (keep it the same; start() is checked against it below)
typedef struct {
    int32_t x, y, vx, vy, cx, cy, out_at, by_at;
    int16_t dmg, lives, face, ground, jumps, lift, drop, stun, safe;
    int16_t atk, atk_t, charge, cool, want_a, hitmask, boost, kos, by, resp, cloud, idle, walking;
    int16_t shield, guard, dizzy, roll, roll_dir, roll_cool, hang, hang_side, regrab, freeze, chain, chain_t, hold_a;
    int16_t throw_cool, drop_wait;
    int16_t age_a, age_up, age_down, age_side;
} BrawlMan;
static void brawl_frame(const GameDef *d, void *st, Match *m, int b0, int b1) { uint16_t b[MAXP] = { b0, b1 }; pong_frame(d, st, m, b); }
static void brawl_start(const GameDef *d, void *st, Match *m) {
    memset(m, 0, sizeof *m); memset(st, 0, GAME_BYTES);
    m->seed = 777; m->luck = 3; m->players = 2;
    for (int p = 0; p < 2; p++) { m->here[p] = 1; m->who[p] = p; }
    d->start(st, m);
    const BrawlMan *q = (const BrawlMan *)st;
    for (int p = 0; p < 2; p++) assert(q[p].lives == 3 && q[p].ground == 1 && q[p].lift == 1 && q[p].by == -1 && (q[p].face == 1 || q[p].face == -1)); // the mirror fits
}
static void brawl_lift(void) {
    const GameDef *d = NULL;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Snow Brawl")) d = games[k];
    if (!d) return;
    static uint64_t mem[GAME_BYTES / 8];
    static Match m;
    BrawlMan *q = (BrawlMan *)mem;
    brawl_start(d, mem, &m);
    brawl_frame(d, mem, &m, BTN_UP, 0); brawl_frame(d, mem, &m, BTN_UP | BTN_B, 0); // Up+B on the ground
    assert(q[0].vy < 0 && !q[0].lift && !q[0].ground && q[0].atk);
    int f = 0;
    for (; f < 30 && q[0].atk; f++) brawl_frame(d, mem, &m, 0, 0); // the rising hit ends in the air
    assert(!q[0].atk && !q[0].ground);
    brawl_frame(d, mem, &m, BTN_UP, 0);
    int vy = q[0].vy;
    brawl_frame(d, mem, &m, BTN_UP | BTN_B, 0); // a second Up+B in the air: the hit, but no lift
    assert(q[0].atk && !q[0].lift && q[0].vy == vy + 52 && !q[0].ground); // only gravity (GRAV)
    for (f = 0; f < 300 && !q[0].ground; f++) brawl_frame(d, mem, &m, 0, 0);
    assert(q[0].ground && q[0].lift); // landing gives it back
    for (f = 0; f < 30 && q[0].atk; f++) brawl_frame(d, mem, &m, 0, 0);
    brawl_frame(d, mem, &m, BTN_UP, 0); brawl_frame(d, mem, &m, BTN_UP | BTN_B, 0);
    for (f = 0; f < 30 && q[0].atk; f++) brawl_frame(d, mem, &m, 0, 0);
    assert(!q[0].lift && !q[0].ground && !q[0].atk && !q[0].dmg);
    q[1].x = q[0].x + 6 * ONE; q[1].y = q[0].y; q[1].vx = 0; q[1].vy = q[0].vy; q[1].ground = 0; q[1].atk = 0; q[1].cool = 0; // seat 1 next to them in the air: A, an air hit all around
    brawl_frame(d, mem, &m, 0, BTN_A);
    for (f = 0; f < 20 && !q[0].dmg; f++) { assert(!q[0].ground); brawl_frame(d, mem, &m, 0, 0); }
    assert(q[0].dmg > 0 && q[0].lift); // a hit gives it back
    brawl_start(d, mem, &m); // the edge: falling next to the main floor's left side (240 wide: the floor is 34 to 206)
    q[0].x = (120 - 240 * 36 / 100 - 10) * ONE; q[0].y = (126 + 20) * ONE; q[0].vx = q[0].vy = 0; q[0].ground = 0; q[0].lift = 0;
    brawl_frame(d, mem, &m, 0, 0);
    assert(q[0].hang && q[0].lift); // the edge gives it back
    printf("  ok: Snow Brawl: Up+B lifts once in the air; landing, a hit or the edge gives it back\n");
}
static int held_for; // the host's finger on A for some frames, like core.c counts it
static void finger(int frames, int b) { press[0] = b; press_for[0] = 9999; for (int was = net[0].clock, last = held_for < 0; frames > 0; run(1)) if (net[0].clock != was) { was = net[0].clock; held_for = hold_on(&H, 0, held_for < 0 ? 0 : held_for, b, last ? 0 : b); last = 1; frames--; } press_for[0] = b ? 9999 : 0; }
static void hold_stories(void) {
    struct Wifi ok = { 6, 20, 2, 400 };
    begin(3, 0, ok); start(); lazy[0] = lazy[1] = 1; held_for = 0; run(4500); assert(H.phase == HOWTO);
    tap(0, BTN_A); assert(!H.seat[0].ready); finger(1, BTN_A); held_for = -1; finger(200, BTN_A); assert(H.seat[0].ready && held_for == 0); // the press that made them ready
    finger(5, 0); finger(80, BTN_A); assert(held_for == 80); finger(2, 0); assert(!held_for && H.phase == HOWTO); finger(HOLD_GO, BTN_A); assert(held_for == HOLD_GO && waits(&H) == 1 << seat_of(1)); finger(2, 0);
    net_order(&net[0], ORDER_GO); run(300); assert(H.phase == COUNT); finger(40, BTN_A); assert(!held_for); finger(2, 0); // nobody to wait for
    lazy[0] = 0; until(RESULT); lazy[0] = 1; run(6000); finger(60, BTN_A); assert(!held_for && H.phase == RESULT); finger(2, 0); lazy[0] = lazy[1] = 0; until(LOBBY); // a single game's results: only the boss chooses, nobody to wait for (0145)
    all_same("the host holds A to go on");
}
static void wish_endless(int g) { // the endless version is its own wish
    static Room r;
    room_start(&r, 5, g | ENDLESS);
    for (int f = 0; f < 2000 && r.phase != PLAY; f++) {
        Row row = { .present = 7, .in = { 0, 1, 2 } };
        if (f) for (int p = 0; p < 3; p++) row.in[p] = f == 10 && p ? WISH(p == 1 ? g : g | ENDLESS) : f == 38 && !p ? BTN_UP : ((f == 40 || f == 42) && !p) || (r.phase == HOWTO && f & 1) ? BTN_A : 0; // Up faces the cabinet (0148), A opens it, Start!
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
#define CABINET_START STEP(1, BTN_UP, 0) STEP(1, 0, 0) STEP(1, BTN_A, 0) STEP(1, 0, 0) STEP(1, BTN_A, 0) STEP(181, 0, 0) // open the cabinet, Start!, 3 seconds (0145)
    STEP(40, 0, 0) CABINET_START while (r.phase != PLAY) { STEP(1, 0, 0) STEP(1, r.phase == HOWTO ? BTN_A : 0, r.phase == HOWTO ? BTN_A : 0) }
    STEP(30, 0, 0) STEP(5, BTN_A, 0) STEP(1, BTN_A | BTN_PAUSE, BTN_A)
    STEP(50, 0, BTN_B) assert(r.pause == 1 && r.m.held[0] == BTN_A);
    STEP(1, BTN_GO, BTN_B) STEP(134, 0, BTN_B) assert(r.thaw == 1); STEP(3, 0, BTN_B) assert(!r.thaw && r.m.held[0] == BTN_A && !r.m.held[1] && !r.m.pressed[1]);
    STEP(2, BTN_A, 0) assert(r.m.held[0] == BTN_A && !r.m.pressed[0]); STEP(1, 0, BTN_B) assert(!r.m.held[0] && r.m.pressed[1] == BTN_B);
    STEP(5, 0, 0) row.present = 7; STEP(5, 0, 0) row.in[2] = BTN_PAUSE; STEP(2, 0, 0) assert(r.seat[2].on && !r.m.here[2] && !r.pause); row.in[2] = 0; // someone who watches can't pause it
    room_start(&r, 5, 0); row.present = 3; // a game without charging: let go during the pause is let go, and the next press counts
    STEP(40, 0, 0) CABINET_START while (r.phase != PLAY) { STEP(1, 0, 0) STEP(1, r.phase == HOWTO ? BTN_A : 0, r.phase == HOWTO ? BTN_A : 0) }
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
    r.team_mode = 2;
    CABINET_START assert(r.phase == TEAMS && !r.pick);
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
    r.team_mode = 2;
    CABINET_START assert(r.phase == TEAMS);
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
    row.in[0] = BTN_UP; room_step(&r, &row); row.in[0] = BTN_A; room_step(&r, &row); row.in[0] = 0; room_step(&r, &row); assert(r.picker == 1); // the cabinet: Up faces it (0148)
    r.party = 0; r.focus = 3; // 3 games. The settings box: A opens it, Right, Down, Right (Random teams), Right again (Choose), A closes
    int keys[] = { BTN_A, BTN_RIGHT, BTN_DOWN, BTN_RIGHT, chosen ? BTN_RIGHT : 0, BTN_A };
    for (int k = 0; k < 6; k++) { row.in[0] = keys[k]; room_step(&r, &row); row.in[0] = 0; room_step(&r, &row); if (!k) assert(r.picking == 3); }
    assert(!r.picking && r.party == 1 && r.party_teams == 1 + chosen);
    r.party = 0; r.focus = 0;
    row.in[0] = BTN_A; room_step(&r, &row); row.in[0] = 0;
    for (int f = 0; f < 200 && r.phase == LOBBY; f++) room_step(&r, &row); // "Party Mode starts in 3..."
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

// The park map (0145): the cabinet's lock, the 3 seconds, joining while a game is on, the boss's powers
static void step_(Room *r, Row *row, int frames) { for (int f = 0; f < frames; f++) room_step(r, row); }
static void press_(Room *r, Row *row, int p, int b) { row->in[p] = b; room_step(r, row); row->in[p] = 0; room_step(r, row); }
static void walk_to(Room *r, Row *row, int p, int cx, int cy, int face) { // straight there, the long way first; then turn
    static const int bits[4] = { BTN_DOWN, BTN_UP, BTN_LEFT, BTN_RIGHT };
    for (int k = 0; k < 600 && (r->walk[p].cx != cx || r->walk[p].cy != cy || r->walk[p].left); k++) {
        const Walker *w = &r->walk[p];
        int ys = w->cy == CAB_Y && w->cy != cy ? w->cy < cy ? BTN_DOWN : BTN_UP : 0; // off the cabinet's row first
        row->in[p] = w->left ? bits[w->face] : ys ? ys : w->cx < cx ? BTN_RIGHT : w->cx > cx ? BTN_LEFT : w->cy < cy ? BTN_DOWN : BTN_UP;
        room_step(r, row);
    }
    row->in[p] = 0; room_step(r, row);
    assert(r->walk[p].cx == cx && r->walk[p].cy == cy);
    if (r->walk[p].face != face) { press_(r, row, p, bits[face]); }
    assert(r->walk[p].face == face && !r->walk[p].left);
}
static void park_stories(void) {
    static Room r;
    Row row = { .present = 15, .in = { 0, 1, 2, 3 } };
    room_start(&r, 5, 0);
    step_(&r, &row, 1); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    assert(r.phase == LOBBY && !at_cabinet(&r, 0) && r.walk[0].face == FACE_DOWN && !at_cabinet(&r, 1) && on_map(&r, 3)); // the room starter faces down too (0148)
    press_(&r, &row, 0, BTN_A); assert(!r.picker); press_(&r, &row, 0, BTN_UP); assert(at_cabinet(&r, 0) && r.walk[0].cy == 18); // a curious A: a snowball, not the cabinet. Up turns to it
    walk_to(&r, &row, 1, 14, 17, FACE_RIGHT); walk_to(&r, &row, 2, 16, 17, FACE_LEFT); // three people at the cabinet
    assert(at_cabinet(&r, 1) && at_cabinet(&r, 2));
    row.in[2] = row.in[1] = BTN_A; room_step(&r, &row); memset(row.in, 0, sizeof row.in); room_step(&r, &row);
    assert(r.picker == 2 && r.boss == 1); // the same frame: the lower seat
    press_(&r, &row, 0, BTN_A); press_(&r, &row, 2, BTN_A); assert(r.picker == 2); // no taking over
    press_(&r, &row, 1, BTN_RIGHT); press_(&r, &row, 1, BTN_A); assert(r.picking == 1); // the game list
    int pong = 0; while (pong < game_count && lobby_size(pong) != 2) pong++;
    if (pong < game_count) { int was = r.game; r.pick = pong; r.tab = TAB_ALL; press_(&r, &row, 1, BTN_A); assert(r.game == was && r.picking == 1); } // 4 people: a game for 2 is gray, and can't be picked
    press_(&r, &row, 1, BTN_B); press_(&r, &row, 1, BTN_B); assert(!r.picker); // closed: free again
    press_(&r, &row, 2, BTN_A); assert(r.picker == 3 && r.boss == 2);
    row.in[2] = CMD_WHO; step_(&r, &row, 12); row.in[2] = 0; step_(&r, &row, 1); assert(!r.picker && !r.seat[2].locked); // the picker chose another character
    press_(&r, &row, 2, BTN_RIGHT); press_(&r, &row, 2, BTN_A); assert(r.seat[2].locked && r.seat[2].cursor == 4 && !at_cabinet(&r, 2)); // back, next to the tree, facing down
    press_(&r, &row, 1, BTN_A); assert(r.picker == 2); press_(&r, &row, 1, BTN_A); assert(r.starting > 170); // Start!
    step_(&r, &row, 60); press_(&r, &row, 1, BTN_B); assert(!r.starting && r.picker == 2 && r.phase == LOBBY); // changed their mind
    press_(&r, &row, 1, BTN_A); step_(&r, &row, 60); row.present = 13; step_(&r, &row, 2); assert(r.starting && !r.picker && r.boss == 2 && r.phase == LOBBY); // the picker left during the 3 seconds:
    step_(&r, &row, 200); assert(r.phase == HOWTO && r.boss == 2 && r.m.players == 3 && !r.seat[1].on);                                                         // it starts anyway, the boss passes on (0148)
    row.order = ORDER_LOBBY; step_(&r, &row, 1); row.order = 0; step_(&r, &row, 40); assert(r.phase == LOBBY && !r.picker);
    row.present = 15; row.in[1] = 7; step_(&r, &row, 1); row.in[1] = 0; step_(&r, &row, 40); assert(r.seat[1].locked && r.news == 8); // "NAME joined!"
    walk_to(&r, &row, 3, 15, 18, FACE_UP); press_(&r, &row, 3, BTN_A); assert(r.picker == 4); press_(&r, &row, 3, BTN_A); step_(&r, &row, 200);
    assert(r.phase == HOWTO && r.boss == 3 && !r.picker && r.m.here[0] && r.m.here[3]);
    for (int f = 0; f < 600 && r.phase != PLAY; f++) { for (int p = 0; p < 4; p++) row.in[p] = f & 1 ? BTN_A : 0; room_step(&r, &row); }
    memset(row.in, 0, sizeof row.in);
    row.present = 31; row.in[4] = 9; step_(&r, &row, 1); row.in[4] = 0; step_(&r, &row, 5); // someone joins while the game is on
    assert(r.phase == PLAY && r.seat[4].on && r.seat[4].locked && !r.m.here[4] && on_map(&r, 4) && r.m.players == 4);
    int x = r.walk[4].cx; row.in[4] = BTN_LEFT | BTN_B; step_(&r, &row, 30); row.in[4] = 0; step_(&r, &row, 20); assert(r.walk[4].cx < x); // they walk on their own
    row.present = 31 & ~8; step_(&r, &row, 2); assert(r.boss == 0); // the boss left: the next one by seat (the room starter here)
    row.present = 31 & ~(8 | 4 | 2); step_(&r, &row, 2); // too few left: the park, everyone round the cabinet
    for (int f = 0; f < 600 && r.phase != RESULT; f++) room_step(&r, &row);
    assert(r.phase == RESULT && waits(&r) == 1 && r.again == 1); // the results: Play again first, only the boss chooses
    step_(&r, &row, 300); press_(&r, &row, 4, BTN_A); assert(r.phase == RESULT && !r.sure); // the one who wasn't playing can't
    press_(&r, &row, 0, BTN_RIGHT); assert(!r.again); press_(&r, &row, 0, BTN_A); assert(r.sure && r.phase == RESULT); press_(&r, &row, 0, BTN_A); step_(&r, &row, 5);
    assert(r.phase == LOBBY && !r.picker && r.seat[4].shown == 1 && r.again == 1);
    printf("  ok: the park map: the cabinet's lock, the 3 seconds, a new character, joining while a game is on, the boss passes on\n");
}
static int heard(const Room *r, int id, int who);
static void extras_stories(void) { // 0145's fun on the map: a snowball only splats, the benches, the reindeer
    static Room r;
    Row row = { .present = 3, .in = { 0, 1 } };
    room_start(&r, 5, 0);
    step_(&r, &row, 1); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    walk_to(&r, &row, 1, 15, 21, FACE_DOWN); walk_to(&r, &row, 0, 15, 19, FACE_DOWN);
    Seat was = r.seat[1];
    press_(&r, &row, 0, BTN_A); assert(r.walk[0].ball > 0 && r.walk[0].hit == 2 && !r.picker); // facing someone 2 cells away: at them
    step_(&r, &row, 30); assert(r.walk[1].splat > 0 && !r.walk[0].ball && !memcmp(&was, &r.seat[1], sizeof was)); // a splat, nothing else
    assert(heard(&r, SFX_THUD, 0) && heard(&r, SFX_THUD, 1) && !heard(&r, SFX_LAND, 1)); // with its own thud (0148), for the thrower and who it hit
    step_(&r, &row, 60); assert(!r.walk[1].splat);
    press_(&r, &row, 0, BTN_A); walk_to(&r, &row, 1, 15, 18, FACE_UP); step_(&r, &row, 30); assert(r.walk[1].splat > 0); // it follows them, even past the thrower
    walk_to(&r, &row, 1, 14, 18, FACE_LEFT); press_(&r, &row, 1, BTN_A); assert(r.walk[1].ball > 0 && !r.walk[1].hit); step_(&r, &row, 30); assert(r.walk[1].ball < 0); // nobody: on the snow
    walk_to(&r, &row, 1, 12, 18, FACE_LEFT); walk_to(&r, &row, 1, 12, 7, FACE_UP); walk_to(&r, &row, 1, 8, 7, FACE_UP);
    press_(&r, &row, 1, BTN_A); assert(r.walk[1].sit == 3); step_(&r, &row, 30); assert(r.walk[1].sit == 3); // a bench
    press_(&r, &row, 1, BTN_DOWN); assert(!r.walk[1].sit && r.walk[1].cy == 7); // any button stands up, where they were
    walk_to(&r, &row, 1, 5, 6, FACE_UP); press_(&r, &row, 1, BTN_A); assert(r.deer && r.glow > 200 && !r.walk[1].ball); // the reindeer
    step_(&r, &row, 240); assert(!r.deer && !r.glow);
    row.present = 1; step_(&r, &row, 2); assert(r.walk[1].puff < 0); step_(&r, &row, 40); assert(!r.walk[1].puff); // left: a puff of snow
    printf("  ok: the map's extras: snowballs, benches, the reindeer, a puff when someone leaves\n");
}
static void to_cabinet_by(int i, int s) { // Miyoo i (seat s) walks to the cabinet's left side: 14,17 facing right
    for (int k = 0; k < 400 && !at_cabinet(&H, s); k++) {
        const Walker *w = &net[i].live.walk[s];
        press[i] = w->left ? 0 : w->cy == 17 && w->cx != 14 ? BTN_DOWN : w->cx > 14 ? BTN_LEFT : w->cx < 14 ? BTN_RIGHT : w->cy > 17 ? BTN_UP : w->cy < 17 ? BTN_DOWN : BTN_RIGHT; press_for[i] = 1; run(20);
    }
    assert(at_cabinet(&H, s));
}
static void to_cabinet(int s) { to_cabinet_by(1, s); }
static void boss_stories(void) { // a guest picks: the host's old powers are theirs, sent as commands; the room starter's Miyoo removes for them
    struct Wifi ok = { 6, 20, 2, 400 };
    begin(4, 0, ok);
    int s = seat_of(1), t = seat_of(2), u = seat_of(3);
    to_cabinet(s);
    tap(1, BTN_A); assert(H.picker == s + 1 && H.boss == s);
    tap(0, BTN_A); assert(H.picker == s + 1); // the room starter is just another guest now
    tap(1, BTN_A); until(HOWTO); assert(H.boss == s && net[2].live.boss == s);
    lazy[2] = 1; run(5000); assert(H.phase == HOWTO && waits(&H) == 1 << t);
    press[1] = BTN_CMD | ORDER_GO; press_for[1] = 12; run(600); assert(H.phase == COUNT); // the boss's "Don't wait any longer"
    lazy[2] = 0; until(PLAY); run(2000);
    press[1] = BTN_PAUSE; press_for[1] = 12; run(500); assert(H.pause == s + 1); // the boss paused, then chose in the START menu: the order also lets the game go on (core.c, close_menu)
    lazy[3] = 1; fresh(); press[1] = BTN_CMD | ORDER_CPU | u; press_for[1] = 12; run(600); assert(!H.pause && H.seat[u].stand && told_cpu); lazy[3] = 0;
    press[1] = BTN_CMD | ORDER_CPU | 12; press_for[1] = 12; run(300); assert(H.phase == PLAY); // a number past the seats: nothing
    press[1] = BTN_CMD | ORDER_REMOVE | u; press_for[1] = 12; run(1500); assert(net[3].status == NET_OUT && !H.seat[u].on && humans(&H) == 3 && !H.kick); // removed by a guest boss
    press[2] = BTN_CMD | ORDER_LOBBY; press_for[2] = 12; run(500); assert(H.phase == PLAY); // not the boss: nothing
    press[1] = BTN_CMD | ORDER_LOBBY; press_for[1] = 12; run(500); assert(H.phase == LOBBY); // the boss: back to the park
    all_same("a guest picks: their orders, also removing someone");
    net_join(&net[3], air_send, &ids[3], 3, 103); run(2000); assert(humans(&H) == 4);
    to_cabinet(s); tap(1, BTN_A); tap(1, BTN_A); until(HOWTO); cut[1] = 1; run(5000); assert(H.boss != s && H.gone >> s & 1); cut[1] = 0; run(3000); assert(H.boss != s); // dropped: the powers moved on and stay there
    all_same("the boss drops: the next one by seat");
}
static void net_review_stories(void) { // Adam's answers to the review of 0145, over the simulated Wi-Fi: the same on every Miyoo
    struct Wifi ok = { 6, 20, 2, 400 };
    // A CPU makes room: 2 people fill the room with CPUs at the cabinet (R: as many as fit), then a 3rd joins in a CPU's seat
    begin(2, 0, ok); n_dev = 3;
    tap(0, BTN_A); tap(0, BTN_UP); tap(0, BTN_TAB | BTN_RIGHT); assert(people(&H) == 10 && humans(&H) == 2);
    tap(0, BTN_B); tap(0, BTN_B); assert(!H.picker);
    net_join(&net[2], air_send, &ids[2], 9, 102); run(300); int s = seat_of(2);
    assert(net[2].status == NET_ON && s > 1 && humans(&H) == 3 && people(&H) == 10 && !H.seat[s].cpu); // never "room full" while CPUs sit there
    run(3000); assert(on_map(&H, s)); all_same("a person joins a full room of CPUs: a CPU gives way");
    // ... and during a game: a running game never loses a CPU (0148). They wait on "Joining after this game..." until the results, then a CPU makes room
    start(); until(PLAY); run(1000); n_dev = 4; net_join(&net[3], air_send, &ids[3], 8, 103); run(13000);
    assert(H.phase == PLAY && net[3].status == NET_JOINING && net[3].later && humans(&H) == 3 && count_here(&H.m) == 10); // not "Couldn't join" after 10 seconds either
    until(RESULT); run(1500); int t = seat_of(3);
    assert(net[3].status == NET_ON && t > 1 && !H.seat[t].cpu && humans(&H) == 4 && people(&H) == 10);
    all_same("a person joins a full room during a game: they wait until the results, then a CPU makes room");
    // Late joiners wait: someone joins during "starts in 3..."
    begin(3, 0, ok); n_dev = 4; tap(0, BTN_A); press[0] = BTN_A; press_for[0] = 8; run(500); assert(H.starting);
    net_join(&net[3], air_send, &ids[3], 7, 103); run(800); s = seat_of(3); assert(s > 0 && H.phase == LOBBY && H.starting && H.seat[s].late);
    until(HOWTO); assert(!H.m.here[s] && H.m.players == 3 && on_map(&H, s)); until(PLAY); assert(!H.m.here[s]);
    all_same("someone joins during the 3 seconds: the game starts without them");
    // ... and on the teams screen (Ice Hockey, Choose teams)
    begin(3, 2, ok); n_dev = 4; tap(0, BTN_A); for (int q = 0; q < 3; q++) tap(0, BTN_RIGHT); tap(0, BTN_A); tap(0, BTN_RIGHT); // the teams button: Choose teams
    lazy[1] = 1; press[0] = BTN_A; press_for[0] = 8; run(3400); assert(H.phase == TEAMS);
    net_join(&net[3], air_send, &ids[3], 7, 103); run(1500); s = seat_of(3); assert(H.phase == TEAMS && H.seat[s].late && on_map(&H, s));
    lazy[1] = 0; until(HOWTO); assert(!H.m.here[s] && H.m.players == 3); until(PLAY);
    all_same("someone joins on the teams screen: the game starts without them");
    // The picker keeps the cabinet through a short hiccup (under 1 second); a real drop frees it
    begin(3, 0, ok); s = seat_of(1); to_cabinet(s); tap(1, BTN_A); assert(H.picker == s + 1);
    cut[1] = 1; run(900); cut[1] = 0; run(1500); assert(H.picker == s + 1 && H.boss == s);
    tap(1, BTN_A); assert(H.starting); cut[1] = 1; run(700); cut[1] = 0; until(HOWTO); assert(H.boss == s); // also during the 3 seconds
    all_same("the picker keeps the cabinet through a hiccup under a second");
    press[1] = BTN_CMD | ORDER_LOBBY; press_for[1] = 12; run(1000); assert(H.phase == LOBBY);
    to_cabinet(s); tap(1, BTN_A); assert(H.picker == s + 1); cut[1] = 1; run(4000); assert(!H.picker); cut[1] = 0; run(3000); assert(!H.picker);
    all_same("a picker gone for longer: the cabinet is free");
}
// ---- the Park server (0147): device 0 is the server, with no seat. The people are devices 1 to n, the first to arrive in seat 0
static void begin_server(int n, int game, struct Wifi w) { server_room = 1; begin(n + 1, game, w); server_room = 0; }
static void server_stories(void) {
    struct Wifi ok = { 6, 20, 2, 400 }, bad = { 15, 50, 10, 100 };
    begin_server(3, 0, ok); // who joins: seats 0, 1 and 2, none for the server
    assert(net[0].seat < 0 && H.server && net[1].live.server && humans(&H) == 3 && people(&H) == 3 && lead > 0 && !H.seat[3].on);
    for (int i = 1; i < 4; i++) assert(net[i].seat >= 0 && net[i].seat < 3 && H.seat[net[i].seat].on && !H.seat[net[i].seat].cpu);
    start(); until(PLAY); assert(H.m.players == 3 && H.boss == 0 && H.m.here[0]); // seat 0 picked and plays like anyone
    all_same("Park server: 3 people in seats 0 to 2, the one in seat 0 picks and plays");
    lazy[lead] = 1; until(RESULT); run(4000); assert(H.phase == RESULT && H.again); // only the boss goes on: Play again is first (0145)
    tap(lead, BTN_A); tap(lead, BTN_A); run(500); assert(H.phase != RESULT && H.phase != LOBBY && H.m.players == 3); lazy[lead] = 0;
    until(PLAY); all_same("Park server: Play again");
    int s = seat_of(2), t = seat_of(3), copies = net[0].copies;
    fresh(); cut[2] = 1; run(3000); assert(H.wait == 1 << s); cut[2] = 0; for (int k = 0; k < 30 && H.wait; k++) run(100); assert(!H.wait); run(3000);
    assert(seat_of(2) == s && H.m.here[s] && !told_cpu); all_same("Park server: a 3 second drop, back in the same seat");
    cut[lead] = 1; run(3000); assert(H.wait == 1); cut[lead] = 0; for (int k = 0; k < 30 && H.wait; k++) run(100); assert(!H.wait && seat_of(lead) == 0); run(3000);
    all_same("Park server: seat 0 drops like anyone; the room waits for them, nobody closes it");
    cut[2] = 1; run(60000); move_house(2); cut[2] = 0; run(4000); assert(seat_of(2) == s && humans(&H) == 3 && !H.wait); all_same("Park server: gone for a minute, back from a new address");
    assert(net[0].copies > copies && !net[0].differ); // copies for who came back, never because a game differed
    printf("  ok: the server sent %d copies of the whole game (3 people came, 3 came back), no game differed\n", net[0].copies);
    fresh(); cut[0] = 1; run(4000); assert(net[1].lost && net[2].lost && H.wait); cut[0] = 0; run(4500); assert(!H.wait && !net[1].lost && humans(&H) == 3 && !told_cpu);
    all_same("Park server: the server's own line drops: everyone waits, no CPUs");
    int b = boss_dev(), o = 0;
    for (int i = 1; i < 4; i++) if (i != b && i != lead) o = i; // neither the boss nor in seat 0
    assert(b > 0 && o > 0 && seat_of(lead) == 0);
    press[o] = BTN_CMD | ORDER_REMOVE | 0; press_for[o] = 12; run(800); assert(net[lead].status == NET_ON); // not the boss: nothing
    t = seat_of(o); press[b] = BTN_CMD | ORDER_REMOVE | t; press_for[b] = 12; run(1500); assert(net[o].status == NET_OUT && !H.seat[t].on && humans(&H) == 2 && !H.kick); // the boss removes: the server does it
    all_same("Park server: the boss removes someone, the server takes them out");
    net_join(&net[o], air_send, &ids[o], 3, 100 + o); run(2000); assert(net[o].status == NET_ON && humans(&H) == 3);
    press[b] = BTN_CMD | ORDER_LOBBY; press_for[b] = 12; run(1000); assert(H.phase == LOBBY);
    t = seat_of(o); to_cabinet_by(o, t); tap(o, BTN_A); assert(H.picker == t + 1 && H.boss == t); tap(o, BTN_A); until(HOWTO);
    press[o] = BTN_CMD | ORDER_REMOVE | 0; press_for[o] = 12; run(1500); assert(net[lead].status == NET_OUT && !H.seat[0].on && humans(&H) == 2 && !H.kick); // seat 0 too: it's a person here
    all_same("Park server: a guest boss removes the person in seat 0");
    net_join(&net[lead], air_send, &ids[lead], 4, 100 + lead); run(2000); assert(net[lead].status == NET_ON && humans(&H) == 3 && seat_of(lead) == 0);
    until(PLAY); run(1000); assert(count_here(&H.m) == 2 && !H.m.here[0] && on_map(&H, 0)); all_same("... and comes back to the park map: the game goes on without them");
    // Breaks: seat 0 takes a break; a CPU plays the next game for them
    press[o] = BTN_CMD | ORDER_LOBBY; press_for[o] = 12; run(800); until(LOBBY);
    press[lead] = CMD_BREAK; press_for[lead] = 12; lazy[lead] = 1; run(600); assert(H.seat[0].stand && H.seat[0].brk && H.walk[0].sit);
    to_cabinet_by(o, t); tap(o, BTN_A); tap(o, BTN_A); until(PLAY); run(2000); assert(H.m.here[0] && H.seat[0].stand && H.seat[0].helped && H.boss == t);
    all_same("Park server: seat 0 on a break, a CPU plays for them");
    lazy[lead] = 0; run(1500); assert(!H.seat[0].stand);
    // Everyone leaves: nothing breaks; the next to come gets seat 0 and picks
    for (int i = 1; i < 4; i++) net_leave(&net[i]);
    run(2000); assert(humans(&H) == 0 && net[0].status == NET_ON);
    net_join(&net[2], air_send, &ids[2], 2, 102); run(3000); assert(net[2].status == NET_ON && seat_of(2) == 0 && humans(&H) == 1);
    net_join(&net[1], air_send, &ids[1], 1, 101); run(3000); assert(humans(&H) == 2);
    lead = 2; until(LOBBY); start(); until(PLAY); assert(H.boss == 0 && H.m.players == 2); all_same("Park server: everyone left; who comes next has seat 0 and plays");
    // A place on the park map that never comes back is freed, seat 0 too
    begin_server(3, 0, ok); cut[lead] = 1; run(62000); assert(!H.seat[0].on && humans(&H) == 2 && !net[0].peer[0].used);
    cut[lead] = 0; run(6000); assert(net[lead].status == NET_ON && humans(&H) == 3); all_same("Park server: seat 0 silent for a minute is freed, and joins again");
    // Ping Pong 1 against 1: 2 people fill it, the server takes no seat
    begin_server(2, 1, ok); start(); until(PLAY); assert(H.m.players == 2 && count_here(&H.m) == 2 && !strcmp(games[H.game]->name, "Ping Pong")); run(5000);
    all_same("Park server: Ping Pong, 1 against 1");
    // 10 people: every seat is a person's. An 11th finds it full
    begin_server(10, 0, bad); assert(humans(&H) == 10 && people(&H) == 10);
    n_dev = 12; net_join(&net[11], air_send, &ids[11], 3, 111); run(2000); assert(net[11].status == NET_FULL); n_dev = 11;
    start(); until(PLAY); assert(H.m.players == 10); all_same("Park server: 10 people, and the 11th is told it's full");
}
// Not next to each other (Adam, 2026-12-12): the room starter walks off, the room starter's own Wi-Fi drops, a late joiner on a full room of CPUs
static void play_to(Room *r, Row *row, int n, int phase) { for (int f = 0; f < 60 * 60 * 3 && r->phase != phase; f++) { for (int p = 0; p < n; p++) row->in[p] = (r->phase == HOWTO || r->phase == TEAMS) && f & 1 ? BTN_A : 0; if (r->phase == PLAY && r->m.tick > 120) r->m.over = 1; room_step(r, row); } memset(row->in, 0, sizeof row->in); assert(r->phase == phase); }
static void starter_stories(void) {
    static Room r;
    Row row = { .present = 7, .in = { 0, 1, 2 } };
    room_start(&r, 31, 0); step_(&r, &row, 1); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    walk_to(&r, &row, 1, 14, 17, FACE_RIGHT); press_(&r, &row, 1, BTN_A); assert(r.picker == 2);
    press_(&r, &row, 1, BTN_A); assert(r.starting > 170);
    row.in[2] = CMD_WHO; step_(&r, &row, 12); row.in[2] = 0; step_(&r, &row, 1); assert(r.starting && r.seat[2].locked && r.picker == 2); // "Change character" never calls the start off (0145)
    step_(&r, &row, 60); row.in[1] = CMD_WHO; step_(&r, &row, 12); row.in[1] = 0; step_(&r, &row, 1); assert(r.starting && r.picker == 2); // not even the picker's: only B
    play_to(&r, &row, 3, PLAY); assert(r.boss == 1 && r.m.here[0]);
    row.order = ORDER_CPU | 0; room_step(&r, &row); row.order = 0; assert(r.seat[0].stand && r.boss == 1); // the boss lets a CPU play for the room starter, who walked off
    step_(&r, &row, 120); assert(r.seat[0].stand && r.phase == PLAY);
    press_(&r, &row, 0, BTN_LEFT); assert(!r.seat[0].stand && r.m.here[0]); // back: any button
    row.order = ORDER_WITHOUT | 0; room_step(&r, &row); row.order = 0; assert(!r.m.here[0] && on_map(&r, 0) && r.seat[0].on && r.boss == 1); // or the game goes on without them
    row.order = ORDER_REMOVE | 0; room_step(&r, &row); row.order = 0; assert(!r.kick && r.seat[0].on); // never removed: that would close the room
    // Someone on the map wishes during a game: it counts (START > Games)
    row.present |= 8; row.in[3] = pick_order[5]; step_(&r, &row, 1); row.in[3] = 0; step_(&r, &row, 5); assert(on_map(&r, 3) && !r.m.here[3]);
    row.in[3] = WISH(2); step_(&r, &row, 12); row.in[3] = 0; step_(&r, &row, 1); assert(r.seat[3].wish == 3);
    // The boss changes on the results: the new one starts on "Play again" (0145)
    play_to(&r, &row, 4, RESULT); step_(&r, &row, 400); assert(r.boss == 1 && r.again);
    press_(&r, &row, 1, BTN_RIGHT); assert(!r.again);
    row.present &= ~2; step_(&r, &row, 2); assert(r.boss != 1 && r.again == again_fits(&r));
    printf("  ok: the room starter walks off: a CPU plays for them or the game goes on without them; no new character in the 3 seconds; wishes during a game\n");
}
static void opener_cut(void) { // the room starter's own Wi-Fi drops for 30 seconds: a guest keeps the open cabinet, a guest boss keeps the results
    struct Wifi ok = { 6, 20, 2, 400 };
    begin(4, 0, ok);
    int s = seat_of(1);
    to_cabinet(s); tap(1, BTN_A); assert(H.picker == s + 1 && H.boss == s);
    cut[0] = 1; run(30000); cut[0] = 0; run(5000);
    assert(H.picker == s + 1 && H.boss == s && net[1].live.picker == s + 1);
    all_same("the room starter's Wi-Fi drops for 30 seconds: the picker keeps the cabinet");
    tap(1, BTN_A); until(HOWTO);
    for (int k = 0; k < 8000 && H.phase != FINISH; k++) run(50);
    lazy[1] = 1; until(RESULT); assert(H.boss == s);
    cut[0] = 1; run(30000); cut[0] = 0; run(5000);
    assert(H.phase == RESULT && H.boss == s);
    lazy[1] = 0;
    all_same("... and a guest boss keeps the results");
}
static void full_join_story(void) { // a full room of CPUs: someone who joins during "starts in 3..." waits until it is over, so no CPU leaves the game that starts
    struct Wifi ok = { 6, 20, 2, 400 };
    begin(2, 0, ok); n_dev = 3;
    tap(0, BTN_A); tap(0, BTN_UP); tap(0, BTN_TAB | BTN_RIGHT); assert(people(&H) == 10 && humans(&H) == 2);
    tap(0, BTN_B); tap(0, BTN_B); assert(!H.picker);
    tap(0, BTN_A); press[0] = BTN_A; press_for[0] = 8; run(500); assert(H.starting);
    net_join(&net[2], air_send, &ids[2], 9, 102); run(800); assert(H.starting && net[2].status == NET_JOINING && humans(&H) == 2);
    until(HOWTO); assert(H.m.players == 10 && people(&H) == 10);
    run(3000); assert(net[2].status == NET_JOINING && net[2].later && H.m.players == 10); // "Joining after this game..." (0148): no CPU leaves the game
    until(RESULT); run(1500); int s = seat_of(2); assert(net[2].status == NET_ON && s > 1 && !H.seat[s].cpu && H.seat[s].on && people(&H) == 10); // a CPU makes room on the results
    all_same("someone joins a full room of CPUs during the 3 seconds: they wait until the results, the start stays as it was");
}
// Someone joins on the teams screen, also when the room is now too big for the game (0145, Adam's answers to the review): the game starts without them,
// they walk the map and play the next one. Never a game for more than .max
static void teams_join_story(int g) {
    static Room r;
    const GameDef *d = games[g];
    if (d->max >= MAXP || d->even || (d->teams != TEAMS_ALWAYS && (d->teams != TEAMS_CAN || d->max < 3))) return;
    Row row = { .present = (1 << d->max) - 1 };
    room_start(&r, 9, g);
    for (int p = 0; p < d->max; p++) row.in[p] = p;
    step_(&r, &row, 1); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    r.team_mode = 2; // teams chosen by hand
    cabinet_start(&r, &row); assert(r.phase == TEAMS);
    int j = d->max;
    row.present |= 1 << j; row.in[j] = j; step_(&r, &row, 1); row.in[j] = 0; step_(&r, &row, 2);
    assert(r.phase == TEAMS && r.seat[j].late && on_map(&r, j) && people(&r) == d->max && humans(&r) == d->max + 1); // still the teams screen, without them
    for (int f = 0; f < 120 && r.phase == TEAMS; f++) { for (int p = 0; p <= j; p++) row.in[p] = f & 1 ? BTN_A : 0; room_step(&r, &row); } // their A: a snowball on the map
    assert(r.phase == HOWTO && !r.m.here[j] && r.m.players == d->max && !r.seat[j].late && on_map(&r, j));
    for (int f = 0; f < 60 * 60 * 3 && r.phase != RESULT; f++) { for (int p = 0; p <= j; p++) row.in[p] = r.phase == HOWTO && f & 1 ? BTN_A : 0; if (r.phase == PLAY && r.m.tick > 120) r.m.over = 1; room_step(&r, &row); }
    memset(row.in, 0, sizeof row.in);
    assert(r.phase == RESULT && !again_fits(&r)); // too many for "Play again": only "Back to the park"
    step_(&r, &row, 400); press_(&r, &row, r.boss, BTN_A); press_(&r, &row, r.boss, BTN_A); step_(&r, &row, 2);
    assert(r.phase == LOBBY && on_map(&r, j));
    printf("  ok: someone joins on the teams screen (%d people is too many): the game starts without them\n", d->max + 1);
}

// Adam's answers to the review of 0145 (2026-12-12)
static void to_lobby_(Room *r, Row *row) { row->order = ORDER_LOBBY; room_step(r, row); row->order = 0; step_(r, row, 40); }
static void join_seat(Room *r, Row *row, int p, int chr) { row->present |= 1 << p; row->in[p] = chr; room_step(r, row); row->in[p] = 0; room_step(r, row); }
static void cpu_room(Room *r, Row *row, int humans_, int g) { // humans_ people in seats 0.., CPUs in every other seat: 10 seats taken
    room_start(r, 21, g);
    *row = (Row){ .present = (1 << humans_) - 1 };
    for (int p = 0; p < humans_; p++) row->in[p] = pick_order[p];
    step_(r, row, 1); memset(row->in, 0, sizeof row->in); step_(r, row, 40);
    for (int p = humans_; p < MAXP; p++) r->seat[p] = (Seat){ .on = 1, .locked = 1, .ready = 1, .cpu = 1, .cursor = p, .side = p & 1 };
    step_(r, row, 2);
}
static void hush(Room *r) { for (int i = 0; i < 16; i++) r->m.noise[i].id = -1; }
static void free_one(Room *r, Row *row, int p) { for (int k = 0; k < 10 && !r->seat[p].locked; k++) { press_(r, row, p, BTN_RIGHT); press_(r, row, p, BTN_A); } } // "Who are you?": the next free one
static int heard(const Room *r, int id, int who) { int n = 0; for (int i = 0; i < 16; i++) n += r->m.noise[i].id == id && r->m.noise[i].who == who; return n; }
static void review_stories(void) {
    static Room r;
    Row row;
    // A CPU makes room: 2 people and 8 CPUs, a person joins in a CPU's seat. The CPU leaves with a puff of snow; the room is only full with 10 people
    cpu_room(&r, &row, 2, 0); assert(people(&r) == 10 && humans(&r) == 2 && r.seat[5].cpu && on_map(&r, 5));
    join_seat(&r, &row, 5, pick_order[5]); // as the character the CPU was
    assert(r.seat[5].on && !r.seat[5].cpu && r.seat[5].locked && r.poof > 20 && people(&r) == 10 && humans(&r) == 3);
    step_(&r, &row, 40); assert(r.news == 8 && !r.poof && on_map(&r, 5)); // "NAME joined!"
    for (int p = 2; p < MAXP; p++) if (p != 5) join_seat(&r, &row, p, pick_order[p]); // 10 people: every CPU gave way
    assert(humans(&r) == 10 && people(&r) == 10);
    for (int p = 0; p < MAXP; p++) assert(!r.seat[p].cpu);
    // ... also while a game is on: the CPU leaves the game, the person walks the map and plays the next one
    cpu_room(&r, &row, 2, 0); cabinet_start(&r, &row);
    for (int f = 0; f < 600 && r.phase != PLAY; f++) { for (int p = 0; p < 2; p++) row.in[p] = f & 1 ? BTN_A : 0; room_step(&r, &row); }
    memset(row.in, 0, sizeof row.in); step_(&r, &row, 30);
    assert(r.phase == PLAY && r.m.here[7] && r.m.players == 10);
    join_seat(&r, &row, 7, pick_order[7]); step_(&r, &row, 5);
    assert(r.phase == PLAY && !r.m.here[7] && !r.seat[7].cpu && on_map(&r, 7) && count_here(&r.m) == 9);
    // Late joiners wait: someone joins during "starts in 3..."; it isn't called off, the game starts without them, and they play the next one
    room_start(&r, 23, 0); row = (Row){ .present = 7, .in = { 0, 1, 2 } }; step_(&r, &row, 1); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    press_(&r, &row, 0, BTN_UP); press_(&r, &row, 0, BTN_A); press_(&r, &row, 0, BTN_A); assert(r.starting > 170);
    step_(&r, &row, 40); join_seat(&r, &row, 3, pick_order[8]); assert(r.starting && r.seat[3].late && on_map(&r, 3)); // a free character: on the map at once
    step_(&r, &row, 20); join_seat(&r, &row, 4, pick_order[0]); assert(r.starting && r.seat[4].late && !r.seat[4].locked); // someone's character: still choosing, that doesn't call it off either
    for (int f = 0; f < 200 && r.phase == LOBBY; f++) room_step(&r, &row);
    assert(r.phase == HOWTO && r.m.players == 3 && !r.m.here[3] && !r.m.here[4] && on_map(&r, 3) && !r.seat[3].late);
    for (int f = 0; f < 60 * 60 && r.phase != RESULT; f++) { for (int p = 0; p < 3; p++) row.in[p] = r.phase == HOWTO && f & 1 ? BTN_A : 0; if (r.phase == PLAY && r.m.tick > 120) r.m.over = 1; room_step(&r, &row); }
    memset(row.in, 0, sizeof row.in); step_(&r, &row, 400);
    press_(&r, &row, 4, BTN_RIGHT); press_(&r, &row, 4, BTN_RIGHT); press_(&r, &row, 4, BTN_A); assert(r.seat[4].locked); // they choose someone free meanwhile
    assert(r.phase == RESULT && r.again && again_fits(&r)); press_(&r, &row, 0, BTN_A); press_(&r, &row, 0, BTN_A); step_(&r, &row, 2);
    assert(r.phase == HOWTO && r.m.here[3] && r.m.here[4] && r.m.players == 5); // "Play again": now they play
    // ... and B calls the 3 seconds off: who joined meanwhile is no longer late
    to_lobby_(&r, &row); press_(&r, &row, 0, BTN_A); press_(&r, &row, 0, BTN_A); step_(&r, &row, 30); row.present &= ~16; step_(&r, &row, 2);
    join_seat(&r, &row, 4, pick_order[7]); assert(r.seat[4].late); press_(&r, &row, 0, BTN_B); assert(!r.starting && !r.seat[4].late && people(&r) == 5);
    printf("  ok: a CPU makes room for a person (also in a game); late joiners during the 3 seconds wait for the next game\n");

    // Join sounds: one door for everyone per join on the park; while a game is on only the one who joins hears theirs (not over everyone's game)
    room_start(&r, 31, 0); row = (Row){ .present = 7, .in = { 0, 1, 2 } }; step_(&r, &row, 1); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    hush(&r); join_seat(&r, &row, 3, pick_order[8]); step_(&r, &row, 5); // a free character
    assert(heard(&r, SFX_DOOR, EVERYONE) == 1 && heard(&r, SFX_CONFIRM, EVERYONE) == 0 && on_map(&r, 3));
    hush(&r); join_seat(&r, &row, 4, pick_order[0]); step_(&r, &row, 5); assert(!r.seat[4].locked && heard(&r, SFX_DOOR, EVERYONE) == 0); // someone's character: choosing, quiet
    free_one(&r, &row, 4); step_(&r, &row, 3);
    assert(r.seat[4].locked && heard(&r, SFX_CONFIRM, 4) == 1 && heard(&r, SFX_CONFIRM, EVERYONE) == 0 && heard(&r, SFX_DOOR, EVERYONE) == 1);
    cabinet_start(&r, &row); play_to(&r, &row, 5, PLAY);
    hush(&r); join_seat(&r, &row, 5, pick_order[0]); step_(&r, &row, 2); free_one(&r, &row, 5); step_(&r, &row, 3);
    assert(r.phase == PLAY && r.seat[5].locked && on_map(&r, 5) && heard(&r, SFX_DOOR, EVERYONE) == 0 && heard(&r, SFX_CONFIRM, EVERYONE) == 0 && heard(&r, SFX_DOOR, 5) == 1);
    printf("  ok: one join sound for everyone on the park, none over a game\n");

    // Party Mode's pages between games: only the picker presses A, like a single game's results
    room_start(&r, 25, PARTY); row = (Row){ .present = 7, .in = { 0, 1, 2 } }; step_(&r, &row, 1); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    r.party = 0; cabinet_start(&r, &row); assert(r.phase == HOWTO && r.party_at == 0 && r.boss == 0);
    for (int f = 0; f < 60 * 60 && r.phase != RESULT; f++) { for (int p = 0; p < 3; p++) row.in[p] = r.phase == HOWTO && f & 1 ? BTN_A : 0; if (r.phase == PLAY && r.m.tick > 120) r.m.over = 1; room_step(&r, &row); }
    memset(row.in, 0, sizeof row.in); step_(&r, &row, 400);
    assert(r.phase == RESULT && waits(&r) == 1);
    for (int k = 0; k < 4; k++) { press_(&r, &row, 1, BTN_A); press_(&r, &row, 2, BTN_A | BTN_B); } assert(r.phase == RESULT && r.party_at == 0); // the others: nothing
    press_(&r, &row, 0, BTN_A); step_(&r, &row, 2); assert(r.phase == HOWTO && r.party_at == 1); // the picker: the next game
    printf("  ok: Party Mode's pages between games: only the picker goes on\n");

    // A Team Party's win only counts for people who played at least one of its games: someone who joins during its last game isn't counted
    const char *path = "build/net/scores-party";
    remove(path); scores_load(path);
    room_start(&r, 27, PARTY); row = (Row){ .present = 15, .in = { 0, 1, 2, 3 } }; step_(&r, &row, 1); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    r.party = 0; r.party_teams = 1; cabinet_start(&r, &row); assert(r.phase == HOWTO && team_party(&r));
    for (int f = 0; f < 60 * 60 * 10 && r.phase != PODIUM; f++) {
        if (r.phase == PLAY && r.party_at == 2 && !r.seat[4].on) { row.present |= 16; row.in[4] = ALYSSA; room_step(&r, &row); row.in[4] = 0; continue; } // joins during the last game
        party_step(&r, &row, 4, r.party_at == 2 ? -1 : 0);
    }
    assert(r.phase == PODIUM && r.seat[4].on && !r.seat[4].played && r.seat[0].played && r.tally[0] > r.tally[1]);
    r.seat[4].side = 0; // on the winning team, but didn't play
    assert(scores_party(&r, 4) > 0);
    { char all[400] = ""; FILE *f = fopen(path, "r"); all[fread(all, 1, sizeof all - 1, f)] = 0; fclose(f);
      char not_[20]; snprintf(not_, sizeof not_, "party %d ", ALYSSA); assert(!strstr(all, not_) && strstr(all, "party ")); }
    printf("  ok: a Team Party's win only counts for who played one of its games\n");
}

// 0148: people who step away, the picker and the boss who walk off, joining and leaving. One room, no network
enum { NEWS_BACK = 4, NEWS_BREAK = 11, NEWS_GOES_ON = 12 }; // Room.news, as in room.c
static void cmd_(Room *r, Row *row, int p, int c) { row->in[p] = c; step_(r, row, 12); row->in[p] = 0; step_(r, row, 1); } // a command from p's Miyoo (core.c sends it for 12 frames)
static void room_of(Room *r, Row *row, int n, int g, uint32_t seed) { room_start(r, seed, g); *row = (Row){ .present = (1 << n) - 1 }; for (int p = 0; p < n; p++) row->in[p] = p; step_(r, row, 1); memset(row->in, 0, sizeof row->in); step_(r, row, 40); }
static void howto_by(Room *r, Row *row, int mask) { // only these press A, until they are ready. If that is everyone, until the how-to is over
    for (int f = 0; f < 600 && r->phase == HOWTO && ((waits(r) & mask) || f < 2 || !(waits(r) & ~mask)); f++) { for (int p = 0; p < MAXP; p++) row->in[p] = mask >> p & 1 && waits(r) >> p & 1 && f & 1 ? BTN_A : 0; room_step(r, row); }
    memset(row->in, 0, sizeof row->in);
}
static void to_results(Room *r, Row *row) { for (int f = 0; f < 60 * 60 && r->phase != RESULT; f++) { if (r->phase == PLAY && r->m.tick > 120) r->m.over = 1; room_step(r, row); } assert(r->phase == RESULT); }
// 0148's looks and sounds: random Ping Pong teams put 2 people on opposite sides; the teams screen plays the park's song, the how-to the game's
static void looks_stories(void) {
    static Room r;
    Row row;
    int pong = -1, hockey = -1;
    for (int g = 0; g < game_count; g++) { if (!strcmp(games[g]->name, "Ping Pong")) pong = g; if (!strcmp(games[g]->name, "Ice Hockey")) hockey = g; }
    for (int seed = 1; pong >= 0 && seed <= 40; seed++) { // 2 people and a CPU: always 2 v 2, each person with a CPU, so the people play each other
        room_of(&r, &row, 2, pong, seed);
        r.seat[2] = (Seat){ .on = 1, .locked = 1, .ready = 1, .cpu = 1, .cursor = 5, .shown = 1 }; step_(&r, &row, 2);
        cabinet_start(&r, &row); assert(r.phase == HOWTO && r.m.teams && r.m.here[0] && r.m.here[1]);
        assert(r.seat[0].side != r.seat[1].side && people(&r) == 4);
    }
    if (pong >= 0) for (int tab = TAB_VERSUS; tab <= TAB_TEAMS; tab++) { int list[48], n = grid_list(tab, 0, list), at = 0; while (at < n && list[at] != pong) at++; assert(at < n); } // on the Versus and the Teams tab
    if (hockey >= 0) {
        r.game = hockey; r.party_at = -1; r.phase = TEAMS; assert(room_song(&r) == SONG_MAP);
        r.phase = HOWTO; assert(room_song(&r) == games[hockey]->song);
        r.phase = LOBBY; assert(room_song(&r) == SONG_MAP);
    }
    printf("  ok: Ping Pong's random teams put 2 people on opposite sides, it is on Versus and Teams; the teams screen plays the park's song\n");
}
static void break_stories(void) {
    static Room r;
    Row row;
    // The room opener faces down like everyone else: a curious first A is a snowball, not the cabinet
    room_of(&r, &row, 3, 0, 41);
    assert(r.walk[0].face == FACE_DOWN && !at_cabinet(&r, 0)); press_(&r, &row, 0, BTN_A); assert(!r.picker && r.walk[0].ball > 0);
    // Take a break on the map: a bench, nobody moves them, and the next game a CPU plays for them
    cmd_(&r, &row, 1, CMD_BREAK);
    assert(r.seat[1].stand && r.seat[1].rest && r.walk[1].sit >= 1 && r.walk[1].sit <= 3 && r.news == NEWS_BREAK && r.news_who == pick_order[r.seat[1].cursor]);
    Walker was = r.walk[1]; step_(&r, &row, 300); assert(r.walk[1].sit == was.sit && r.walk[1].cx == was.cx && r.walk[1].cy == was.cy && r.seat[1].stand);
    cabinet_start(&r, &row); assert(r.phase == HOWTO && r.m.here[1] && r.seat[1].ready && !(waits(&r) >> 1 & 1)); // never waited for
    howto_by(&r, &row, 1 | 4); assert(r.phase == COUNT && r.seat[1].stand);
    for (int f = 0; f < 200 && r.phase != PLAY; f++) room_step(&r, &row);
    step_(&r, &row, 60); assert(r.phase == PLAY && r.seat[1].stand && r.seat[1].helped);
    // ... and in a game: someone pauses, then takes a break from the START menu. The pause lifts, a CPU plays for them
    row.in[2] = BTN_PAUSE; step_(&r, &row, 2); row.in[2] = 0; step_(&r, &row, 2); assert(r.pause == 3);
    cmd_(&r, &row, 2, CMD_BREAK); assert(!r.pause && r.seat[2].stand && r.news == NEWS_BREAK);
    to_results(&r, &row); step_(&r, &row, 400); press_(&r, &row, 0, BTN_A); press_(&r, &row, 0, BTN_A); step_(&r, &row, 2);
    assert(r.phase == HOWTO && r.m.here[1] && r.m.here[2] && r.seat[1].stand && r.seat[2].stand); // "Play again": still on their break, every next game
    row.order = ORDER_LOBBY; step_(&r, &row, 1); row.order = 0; step_(&r, &row, 5);
    assert(r.phase == LOBBY && r.walk[1].sit && r.walk[2].sit && r.walk[1].sit != r.walk[2].sit && r.walk[1].sit <= 3 && r.walk[2].sit <= 3); // back in the park: each on a bench of their own
    // Any button brings them back: they stand up next to the bench
    press_(&r, &row, 1, BTN_LEFT); assert(!r.seat[1].stand && !r.seat[1].rest && !r.walk[1].sit && r.news == NEWS_BACK);
    printf("  ok: take a break on the map and in a game: a bench and a Break tag, a CPU plays every game, any button brings them back\n");

    // The picker puts someone on the map on a break; nobody else can, and never more than a break
    press_(&r, &row, 0, BTN_A); assert(r.picker == 1); // the room starter is round the cabinet again, facing it
    row.order = ORDER_CPU | 1; step_(&r, &row, 1); row.order = 0; step_(&r, &row, 2); assert(r.seat[1].stand && r.walk[1].sit && r.seat[1].on);
    press_(&r, &row, 1, BTN_A); assert(!r.seat[1].stand);
    cmd_(&r, &row, 1, BTN_CMD | ORDER_CPU | 0); assert(!r.seat[0].stand); // not the picker: nothing
    press_(&r, &row, 2, BTN_UP); assert(!r.seat[2].stand); // seat 2 was still on a break: a button brings them back
    press_(&r, &row, 0, BTN_B); assert(!r.picker); // closed
    cmd_(&r, &row, 2, CMD_TREE); walk_to(&r, &row, 2, 14, 17, FACE_RIGHT); press_(&r, &row, 2, BTN_A); assert(r.picker == 3); // a guest picks
    row.order = ORDER_CPU | 1; step_(&r, &row, 1); row.order = 0; step_(&r, &row, 2); assert(!r.seat[1].stand); // the room starter isn't the picker now
    cmd_(&r, &row, 2, BTN_CMD | ORDER_CPU | 0); assert(r.seat[0].stand && r.walk[0].sit && r.seat[0].on); // the guest picker puts the room starter on a break
    cmd_(&r, &row, 2, BTN_CMD | ORDER_REMOVE | 1); assert(r.seat[1].on && !r.kick); // never more than a break
    press_(&r, &row, 0, BTN_RIGHT); assert(!r.seat[0].stand);
    printf("  ok: the picker puts someone on a break on the map, nobody else can, never more than that\n");

    // "Don't wait any longer" gives a CPU to everyone it skips (0148); they take it back with any button
    room_of(&r, &row, 3, 0, 43); cabinet_start(&r, &row); howto_by(&r, &row, 1); assert(r.phase == HOWTO && waits(&r) == 6);
    row.order = ORDER_GO; step_(&r, &row, 1); row.order = 0; step_(&r, &row, 50);
    assert(r.phase == COUNT && r.seat[1].stand && r.seat[2].stand && !r.seat[0].stand);
    for (int f = 0; f < 200 && r.phase != PLAY; f++) room_step(&r, &row);
    press_(&r, &row, 2, BTN_UP); assert(!r.seat[2].stand && r.seat[1].stand && r.m.here[2]);
    printf("  ok: \"Don't wait any longer\": a CPU plays for whom it skips, until their next button\n");

    // The picker leaves, or takes a break, during "starts in 3...": it starts anyway, the boss passes on
    room_of(&r, &row, 3, 0, 45); walk_to(&r, &row, 1, 14, 17, FACE_RIGHT); press_(&r, &row, 1, BTN_A); press_(&r, &row, 1, BTN_A); assert(r.starting > 170 && r.picker == 2);
    step_(&r, &row, 30); cmd_(&r, &row, 1, CMD_BREAK); assert(r.starting && !r.picker && r.boss != 1);
    for (int f = 0; f < 200 && r.phase == LOBBY; f++) room_step(&r, &row);
    assert(r.phase == HOWTO && r.m.here[1] && r.seat[1].stand && r.boss == 2 && r.m.players == 3);
    printf("  ok: the picker takes a break or leaves during the 3 seconds: the game starts anyway\n");
}
static void fixer_stories(void) { // the review of 0148
    static Room r;
    Row row;
    // A short Wi-Fi drop never ends a break: only their own button does (Seat.brk). On the map, then in a game
    room_of(&r, &row, 3, 0, 61); cmd_(&r, &row, 1, CMD_BREAK); assert(r.seat[1].stand && r.seat[1].brk && r.walk[1].sit);
    row.away = 2; step_(&r, &row, 200); row.away = 0; step_(&r, &row, 5); assert(r.seat[1].stand && r.walk[1].sit && r.news == NEWS_BREAK);
    cmd_(&r, &row, 1, CMD_ALIVE); assert(r.seat[1].stand); // a button in their menu doesn't either
    cabinet_start(&r, &row); howto_by(&r, &row, 1 | 4); for (int f = 0; f < 300 && r.phase != PLAY; f++) room_step(&r, &row);
    cmd_(&r, &row, 2, CMD_BREAK); row.away = 6; step_(&r, &row, 180); row.away = 0; step_(&r, &row, 5); assert(r.phase == PLAY && r.seat[1].stand && r.seat[2].stand && !r.wait);
    press_(&r, &row, 2, BTN_UP); assert(!r.seat[2].stand && !r.seat[2].brk);
    printf("  ok: a short Wi-Fi drop never ends a break, a button does\n");
    // Everyone on a break: the results wait, CPUs never start games by themselves
    cmd_(&r, &row, 0, CMD_BREAK); cmd_(&r, &row, 2, CMD_BREAK); assert(r.seat[0].stand && r.seat[1].stand && r.seat[2].stand);
    to_results(&r, &row); step_(&r, &row, 60 * 60 * 5); assert(r.phase == RESULT && r.timer > 60 * 60 * 4);
    press_(&r, &row, 2, BTN_LEFT); assert(!r.seat[2].stand && r.boss == 2 && r.phase == RESULT && waits(&r) == 4); // back: they choose
    printf("  ok: everyone on a break: the results wait for someone to come back\n");
    // A button in a menu counts: a picker busy in Settings (CMD_ALIVE every 5 s) is never gone on for
    room_of(&r, &row, 3, 0, 63); walk_to(&r, &row, 0, 14, 17, FACE_RIGHT); press_(&r, &row, 0, BTN_A); assert(r.picker == 1);
    walk_to(&r, &row, 1, 16, 17, FACE_LEFT); assert(at_cabinet(&r, 1));
    for (int k = 0; k < 30; k++) { step_(&r, &row, 300); cmd_(&r, &row, 0, CMD_ALIVE); assert(!can_take(&r, 1)); }
    assert(r.picker == 1 && !r.seat[0].stand); step_(&r, &row, IDLE_CABINET); assert(can_take(&r, 1));
    printf("  ok: a picker who presses buttons in a menu is never gone on for\n");
    // A boss who is ready on the how-to waits like everyone else: 60 seconds before someone else goes on, not 30
    room_of(&r, &row, 3, 0, 65); cabinet_start(&r, &row); howto_by(&r, &row, 1 | 2); assert(r.phase == HOWTO && waits(&r) == 4 && r.seat[0].ready);
    step_(&r, &row, IDLE_BOSS + 60); assert(!can_take(&r, 1)); step_(&r, &row, IDLE_READY - IDLE_BOSS); assert(can_take(&r, 1));
    printf("  ok: a ready boss on the how-to: 60 seconds\n");
}
static void take_stories(void) { // after a long time without a button, someone goes on for the picker or the boss (0148)
    static Room r;
    Row row;
    // The cabinet: never while the picker presses buttons; after 60 seconds without one, someone else at the cabinet
    room_of(&r, &row, 3, 0, 51); cabinet_start(&r, &row); row.order = ORDER_LOBBY; step_(&r, &row, 1); row.order = 0; step_(&r, &row, 2); // back round the cabinet
    press_(&r, &row, 0, BTN_A); assert(r.picker == 1);
    walk_to(&r, &row, 1, 14, 17, FACE_RIGHT); assert(!at_cabinet(&r, 2));
    for (int k = 0; k < 100; k++) { step_(&r, &row, 98); press_(&r, &row, 0, k & 1 ? BTN_LEFT : BTN_RIGHT); assert(!can_take(&r, 1)); } // 2.7 minutes of a picker who looks round
    cmd_(&r, &row, 1, CMD_TAKE); assert(r.picker == 1);
    step_(&r, &row, IDLE_CABINET - 200); assert(!can_take(&r, 1)); cmd_(&r, &row, 1, CMD_TAKE); assert(r.picker == 1); // 59 seconds: not yet
    step_(&r, &row, 200); assert(can_take(&r, 1) && !can_take(&r, 2) && !can_take(&r, 0)); // 2 isn't at the cabinet
    cmd_(&r, &row, 1, CMD_TAKE);
    assert(r.picker == 2 && r.boss == 1 && r.news == NEWS_GOES_ON && r.news_who == pick_order[r.seat[1].cursor] && r.news_by == pick_order[r.seat[0].cursor] && !can_take(&r, 0));
    printf("  ok: the cabinet: never while the picker presses buttons, after 60 seconds someone at it goes on for them\n");

    // The boss on the how-to: 30 seconds, then anyone ready goes on. A CPU plays for who isn't ready (and the boss)
    room_of(&r, &row, 3, 0, 53); cabinet_start(&r, &row); howto_by(&r, &row, 2); assert(r.phase == HOWTO && r.boss == 0 && waits(&r) == 5);
    step_(&r, &row, IDLE_BOSS - 60); assert(!can_take(&r, 1)); step_(&r, &row, 60); assert(can_take(&r, 1) && !can_take(&r, 2)); // 2 isn't ready
    cmd_(&r, &row, 1, CMD_TAKE); step_(&r, &row, 40); assert(r.phase == COUNT && r.boss == 1 && r.seat[0].stand && r.seat[2].stand && r.news == NEWS_GOES_ON);
    // ... in a "Waiting for" pause: a CPU plays for whom it waits for
    for (int f = 0; f < 200 && r.phase != PLAY; f++) room_step(&r, &row);
    press_(&r, &row, 0, BTN_UP); press_(&r, &row, 2, BTN_UP); assert(!r.seat[0].stand && !r.seat[2].stand); step_(&r, &row, 60);
    row.away = 4; step_(&r, &row, 5); assert(r.wait == 4 && r.boss == 1);
    step_(&r, &row, IDLE_BOSS - 30); assert(!can_take(&r, 0)); step_(&r, &row, 40); assert(can_take(&r, 0) && !can_take(&r, 1));
    cmd_(&r, &row, 0, CMD_TAKE); assert(!r.wait && r.seat[2].stand && r.boss == 0);
    row.away = 0; step_(&r, &row, 200); assert(!r.seat[2].stand && r.phase == PLAY && !r.thaw); // connected again: theirs again
    // ... in a START pause, when neither who paused it nor the boss presses anything
    row.in[2] = BTN_PAUSE; step_(&r, &row, 2); row.in[2] = 0; step_(&r, &row, IDLE_BOSS + 10); assert(r.pause == 3 && can_take(&r, 1) && can_take(&r, 2));
    cmd_(&r, &row, 1, CMD_TAKE); assert(!r.pause && r.boss == 1 && r.thaw);
    // ... on the results: on with the choice that shows ("Play again")
    to_results(&r, &row); step_(&r, &row, 300); assert(r.boss == 1 && !can_take(&r, 0)); step_(&r, &row, IDLE_BOSS); assert(can_take(&r, 0) && can_take(&r, 2));
    cmd_(&r, &row, 2, CMD_TAKE); assert(r.phase == HOWTO && r.boss == 2 && r.m.players == 3);
    printf("  ok: the boss, 30 seconds: the how-to, a lost connection's pause, a START pause, the results\n");

    // ... the teams screen (Ice Hockey, choose teams)
    room_of(&r, &row, 4, 2, 55); r.team_mode = 2; cabinet_start(&r, &row); assert(r.phase == TEAMS);
    step_(&r, &row, 30); press_(&r, &row, 1, BTN_A); press_(&r, &row, 2, BTN_A); step_(&r, &row, IDLE_BOSS + 10); assert(can_take(&r, 1) && !can_take(&r, 3));
    cmd_(&r, &row, 1, CMD_TAKE); assert(r.phase == HOWTO && r.boss == 1 && r.seat[0].stand && r.seat[3].stand);
    // ... and Party Mode's pages between games and its podium
    room_of(&r, &row, 3, PARTY, 57); r.party = 0; cabinet_start(&r, &row); assert(r.party_at == 0);
    for (int k = 0; k < 3; k++) {
        howto_by(&r, &row, 7); to_results(&r, &row); step_(&r, &row, 400 + IDLE_BOSS); int b = r.boss, q = (b + 1) % 3;
        assert(can_take(&r, q)); cmd_(&r, &row, q, CMD_TAKE); assert(r.boss == q && (k < 2 ? r.phase == HOWTO && r.party_at == k + 1 : r.phase == PODIUM));
    }
    step_(&r, &row, 180 + IDLE_BOSS); assert(can_take(&r, (r.boss + 1) % 3)); cmd_(&r, &row, (r.boss + 1) % 3, CMD_TAKE); assert(r.phase == LOBBY);
    printf("  ok: the boss, 30 seconds: the teams screen, Party Mode's pages and its podium\n");
}
static void net_away_stories(void) { // 0148 over the simulated Wi-Fi: the same on every Miyoo
    struct Wifi ok = { 6, 20, 2, 400 };
    // Take a break on the map: a CPU plays the next game for them; a button brings them back
    begin(3, 0, ok); int s = seat_of(1), t = seat_of(2);
    press[1] = CMD_BREAK; press_for[1] = 12; run(600); assert(H.seat[s].stand && H.walk[s].sit && net[2].live.seat[s].stand);
    lazy[1] = 1; start(); until(PLAY); run(2000); assert(H.m.here[s] && H.seat[s].stand && H.seat[s].helped);
    all_same("take a break on the map: a CPU plays the next game for them");
    lazy[1] = 0; run(1500); assert(!H.seat[s].stand);
    press[2] = BTN_PAUSE; press_for[2] = 12; run(300); assert(H.pause == t + 1); press[2] = CMD_BREAK; press_for[2] = 12; lazy[2] = 1; run(600); assert(!H.pause && H.seat[t].stand); // in a game, from the START menu
    all_same("take a break in a game: the pause lifts, a CPU plays"); lazy[2] = 0; run(1500); assert(!H.seat[t].stand);
    // The picker leaves during "starts in 3...": the game starts anyway
    begin(3, 0, ok); s = seat_of(1); to_cabinet(s); tap(1, BTN_A); assert(H.picker == s + 1); press[1] = BTN_A; press_for[1] = 8; run(600); assert(H.starting);
    net_leave(&net[1]); run(400); assert(H.starting && !H.picker && H.boss != s); until(HOWTO); assert(H.m.players == 2 && H.boss == seat_of(2) || H.boss == 0);
    all_same("the picker leaves during the 3 seconds: the game starts anyway");
    // The cabinet: a picker who doesn't press anything for a minute; Miyoo 1 goes on for them
    begin(3, 0, ok); s = seat_of(1); tap(0, BTN_A); assert(H.picker == 1); to_cabinet(s);
    for (int k = 0; k < 4; k++) { run(20000); tap(0, k & 1 ? BTN_LEFT : BTN_RIGHT); } // the picker looks round now and then: never taken over
    press[1] = CMD_TAKE; press_for[1] = 12; run(500); assert(H.picker == 1);
    run(61000); assert(can_take(&H, s)); press[1] = CMD_TAKE; press_for[1] = 12; run(500); assert(H.picker == s + 1 && H.boss == s && net[2].live.picker == s + 1);
    all_same("a picker who pressed nothing for a minute: someone at the cabinet goes on for them");
    // The boss on the how-to: 30 seconds, then Miyoo 1 goes on; a CPU plays for the others
    begin(3, 0, ok); s = seat_of(1); t = seat_of(2); lazy[0] = lazy[2] = 1; start(); until(HOWTO); run(29000); press[1] = CMD_TAKE; press_for[1] = 12; run(500); assert(H.phase == HOWTO);
    run(2000); assert(can_take(&H, s)); press[1] = CMD_TAKE; press_for[1] = 12; run(1000); assert(H.phase == COUNT && H.boss == s && H.seat[0].stand && H.seat[t].stand);
    until(PLAY); run(1000); all_same("a boss who pressed nothing for 30 seconds on the how-to: someone goes on, CPUs play for who wasn't ready");
    lazy[0] = lazy[2] = 0; run(2000); assert(!H.seat[0].stand && !H.seat[t].stand);
    // A Miyoo that never comes back: its place on the park map is freed after a minute (not while it knocks, not in a game); it can join again
    begin(3, 0, ok); s = seat_of(2); cut[2] = 1; run(55000); assert(H.seat[s].on && H.gone >> s & 1);
    run(7000); assert(!H.seat[s].on && humans(&H) == 2 && !(net[0].peer[s].used) && !net[1].live.seat[s].on);
    printf("  ok: a place on the park map silent for a minute is freed\n");
    cut[2] = 0; run(6000); assert(net[2].status == NET_ON && humans(&H) == 3 && H.seat[seat_of(2)].on);
    all_same("... and that Miyoo joins again by itself");
    s = seat_of(2); press[2] = CMD_BREAK; press_for[2] = 12; lazy[2] = 1; run(600); assert(H.seat[s].brk); cut[2] = 1; run(120000); assert(H.seat[s].on && H.seat[s].stand && H.walk[s].sit); // on a break, put down: 10 minutes
    cut[2] = 0; run(4000); assert(H.seat[s].on && H.seat[s].stand); lazy[2] = 0; press[2] = BTN_UP; press_for[2] = 8; run(1500); assert(!H.seat[s].stand);
    all_same("a Miyoo on a break that sleeps for 2 minutes keeps its place and its break");
    start(); until(PLAY); s = seat_of(2); cut[2] = 1; run(70000); assert(H.seat[s].on && H.wait >> s & 1); cut[2] = 0; run(4000); assert(!H.wait && H.seat[s].on);
    all_same("in a game a lost place waits, also for over a minute");
}
int main(int argc, char **argv) {
    if (argc < 2) return 1;
    setvbuf(stdout, NULL, _IONBF, 0); // a failed check still shows the lines before it
    if (!strcmp(argv[1], "lagtest")) { lagtests(); return 0; }
    if (!strcmp(argv[1], "net")) {
        guesses(); pause_buttons(); chosen_teams(); team_parties(); hints(); records(); park_stories(); extras_stories(); wish_stories(); hold_stories(); boss_stories(); starter_stories(); opener_cut(); net_review_stories(); full_join_story(); review_stories(); looks_stories(); break_stories(); fixer_stories(); take_stories(); net_away_stories(); pingpong_teams(); server_stories(); stories();
        for (int g = 0; g < game_count; g++) { again_stories(g); alone_story(g, HOWTO); alone_story(g, COUNT); }
        printf("  ok: Play again in %d games, also when someone leaves or joins on the results; alone in the how-to or 3-2-1: the lobby\n", game_count);
        struct Wifi good = { 3, 6, 0, 0 }, ok = { 6, 20, 2, 400 }, bad = { 15, 50, 10, 100 }, hotspot = { 60, 70, 5, 60 }, steady = { 70, 10, 1, 0 };
        network(2, good, "good Wi-Fi", 0, 0); network(2, bad, "bad Wi-Fi", 0, 0); network(4, ok, "normal Wi-Fi", 0, 0);
        network(10, ok, "normal Wi-Fi", 0, 0); network(4, ok, "freeze and rejoin", 1, 0); network(10, bad, "bad, freeze and rejoin", 1, 0);
        network(3, bad, "bad, with CPUs", 0, 6);
        server_room = 1; network(3, ok, "Park server", 0, 0); network(11, ok, "Park server, 10 people", 0, 0); network(5, bad, "Park server, freeze", 1, 0); network(3, hotspot, "Park server, hotspot", 0, 0); server_room = 0;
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
        if (!strcmp(d->name, "Ping Pong")) { pong_picks(); pong_hold(); pong_finish(); }
        if (!strcmp(d->name, "Curling")) curling_pairs();
        if (!strcmp(d->name, "Snow Brawl")) brawl_lift();
        again_stories(g); printf("  ok: Play again, also when someone leaves or joins on the results\n");
        teams_join_story(g);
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
