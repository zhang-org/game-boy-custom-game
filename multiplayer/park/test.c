// Checks on the Mac, no Miyoo needed.
//   test GAME [PICTURE_DIR]   one game: random buttons with 2 and with the most players, people leaving, replays, and pictures
//   test net                  up to 10 players over a simulated bad Wi-Fi: everyone must see exactly the same game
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
// Holds a direction for a while, and taps A and B.
static int buttons(int p, int f) {
    static int dir[MAXP], until[MAXP];
    if (f >= until[p] || f < 5) { static const uint8_t d[9] = { 0, 1, 2, 4, 8, 5, 6, 9, 10 }; dir[p] = d[roll(9)]; until[p] = f + 5 + roll(40); }
    return dir[p] | (roll(7) == 0 ? BTN_A : 0) | (roll(12) == 0 ? BTN_B : 0);
}

static void one_game(int g, int n, int leave, const char *dir) {
    static Room r, was, again;
    static Row log[32];
    static uint16_t before[GW * GH];
    char name[80];
    int f = 0, t = 0, shots = 0;
    double slow = 0, spent = 0;
    int most = 0, dir_ok = g & ENDLESS ? 100 : 0;
    room_start(&r, 77 + n, g);
    for (; f < 60 * 60 * 11; f++) {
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
        if (r.phase == RESULT) memset(row.in, 0, MAXP);
        if (r.phase == HOWTO) for (int p = 0; p < MAXP; p++) row.in[p] = f & 1 ? BTN_A : 0;
        if (f % 16 == 0) was = r;
        log[f % 16] = row;
        int phase = r.phase;
        clock_t c = clock();
        room_step(&r, &row);
        double ms = (clock() - c) / 1000.0;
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
            if (dir && !leave) { snprintf(name, sizeof name, "%dp-result", n + dir_ok); picture(&r, 0, dir, name); }
            break;
        }
    }
    printf("  %2d players%s: %d s", n, leave == 1 ? ", all but one leave" : leave == 2 ? ", nobody presses anything" : leave == 3 ? ", far seats" : "", t / 60);
    if (r.m.endless) printf(", ENDLESS: %d points", (int)r.m.points);
    else if (games[g & 31]->together) printf(", %d stars", (int)r.m.stars);
    else { printf(", scores"); for (int p = 0; p < MAXP; p++) if (r.m.here[p] || p < n) printf(" %d", (int)r.m.score[p]); }
    printf("; step %.3f ms on average, %.2f at most (with the sanitizers)\n", t ? spent / t : 0, slow);
    if (r.phase != RESULT) { printf("%s NEVER ENDS\n", game_name(g)); exit(1); }
    if (r.m.endless && leave == 2 && t > 120 * 60) { printf("%s: nobody presses anything, and it goes on for more than 2 minutes\n", game_name(g)); exit(1); }
}

// ---- the simulated Wi-Fi
typedef struct { int at, from, to, size; void *data; } Packet;
static Packet air[20000];
static int in_air, now_ms, bytes, packets;
static struct Wifi { int delay, jitter, loss, hiccup; } wifi; // ms, ms, percent, one in this many packets waits 150 ms more
static Net net[MAXP];
static int ids[MAXP];
static void air_send(void *ctx, int to, const void *d, int size) {
    int from = *(int *)ctx;
    packets++; bytes += size;
    if (roll(100) < wifi.loss) return;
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
        if (net[k.to].status != NET_OFF) net_receive(&net[k.to], k.from, k.data, k.size);
        free(k.data);
    }
}
static void network(int n, struct Wifi w, const char *what, int trouble, int cpus) { // cpus: the host adds 3, then one person joins in the lobby and one in the middle of a game, both in a CPU's seat
    static Room truth[HISTORY * 4];
    int checks = 0, wrong = 0, seconds = getenv("SECONDS_LONG") ? atoi(getenv("SECONDS_LONG")) : 60;
    wifi = w; in_air = now_ms = bytes = packets = 0;
    memset(net, 0, sizeof net);
    for (int i = 0; i < n; i++) ids[i] = i;
    int begin[MAXP], played = 0, rejoined = 0, gone = 0;
    net_host(&net[0], air_send, &ids[0], 0, 0, 99);
    for (int i = 0; i < n; i++) begin[i] = cpus ? i * i * 5000 : i * 400;
    for (now_ms = 0; now_ms < seconds * 1000; now_ms++) {
        deliver();
        for (int i = 0; i < n; i++) {
            int ms = now_ms + i * 5, frame = (int)(ms * (int64_t)(60000 + i * 20) / 1000000); // screens differ a little: 60.00 to 60.18 a second
            if (frame == (int)((ms - 1) * (int64_t)(60000 + i * 20) / 1000000) || now_ms < begin[i]) continue;
            Net *me = &net[i];
            if (i && me->status == NET_OFF) net_join(me, air_send, &ids[i], i % 3); // some like the same character
            if (trouble && i == n - 1 && now_ms > 20000 && now_ms < 24000) continue; // one freezes for 4 seconds
            if (trouble && i == n - 2 && i && now_ms > 30000 && now_ms < 45000) continue; // one is switched off and joins again later
            if (trouble && i == n - 2 && i && now_ms >= 45000 && !rejoined) { rejoined = 1; net_join(me, air_send, &ids[i], 1); }
            int b = buttons(i, frame);
            if (me->status == NET_ON && me->live.phase == LOBBY) b = i ? frame & 16 ? BTN_A | BTN_RIGHT : 0 : humans(&me->live) >= (cpus ? 2 : n) ? b & BTN_A : 0;
            if (me->status == NET_ON && me->live.phase == LOBBY && i && me->live.seat[i].locked) b = 0;
            if (cpus && !i && frame < 200) b = frame % 10 ? 0 : frame == 40 ? BTN_UP : frame == 50 || frame == 70 || frame == 90 ? BTN_A : frame == 60 || frame == 80 ? BTN_RIGHT : frame == 100 ? BTN_B : 0;
            if (cpus && !i && frame == 150) assert(people(&me->live) == 4 && humans(&me->live) == 1);
            int old = me->basef;
            net_tick(me, b);
            if (i == 0) for (int f = old; f < me->basef; f++) if (f == me->basef - 1) truth[(f + 1) % (HISTORY * 4)] = me->base;
            if (me->live.phase == PLAY) played++;
            if (i == 0 && now_ms > 40000 && now_ms < 44000) gone = humans(&me->live) == n - 1;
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
    assert(on == n && gone == trouble);
    assert(humans(&net[0].live) == n && people(&net[0].live) == (cpus ? cpus : n));
    for (int i = 0; i < in_air; i++) free(air[i].data);
}

int main(int argc, char **argv) {
    if (argc < 2) return 1;
    if (!strcmp(argv[1], "net")) {
        struct Wifi good = { 3, 6, 0, 0 }, ok = { 6, 20, 2, 400 }, bad = { 15, 50, 10, 100 }, hotspot = { 60, 70, 5, 60 }, steady = { 70, 10, 1, 0 };
        network(2, good, "good Wi-Fi", 0, 0); network(2, bad, "bad Wi-Fi", 0, 0); network(4, ok, "normal Wi-Fi", 0, 0);
        network(10, ok, "normal Wi-Fi", 0, 0); network(4, ok, "freeze and rejoin", 1, 0); network(10, bad, "bad, freeze and rejoin", 1, 0);
        network(3, bad, "bad, with CPUs", 0, 5);
        network(2, steady, "far away", 0, 0); network(2, hotspot, "far away, hotspot", 0, 0); network(4, hotspot, "far away, hotspot", 1, 0);
        return 0;
    }
    for (int g = 0; g < game_count; g++) {
        if (strcmp(games[g]->name, argv[1]) && atoi(argv[1]) != g + 1) continue;
        const GameDef *d = games[g];
        printf("%s: state %d of %d bytes\n", d->name, d->size, GAME_BYTES);
        assert(d->size <= GAME_BYTES && strlen(d->name) <= 16 && strlen(d->goal) <= 38);
        if (text_width(d->goal) > 208) printf("  goal is too wide: %d pixels of 208\n", text_width(d->goal));
        for (int i = 0; i < 3; i++) if (d->how[i] && text_width(d->how[i]) > 190) printf("  how-to line %d is too wide\n", i + 1);
        one_game(g, 2, 0, argc > 2 ? argv[2] : NULL);
        if (d->max > 2) one_game(g, d->max, 0, argc > 2 ? argv[2] : NULL);
        one_game(g, d->max, 1, NULL);
        one_game(g, d->max, 2, NULL);
        one_game(g, 2, 3, NULL);
        if (d->max > 2) one_game(g, 4, 3, NULL);
        if (!d->endless) return 0;
        assert(strlen(d->endless->goal) <= 38 && d->endless->unit && d->endless->min > 0);
        if (text_width(d->endless->goal) > 208) printf("  endless goal is too wide: %d pixels of 208\n", text_width(d->endless->goal));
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
