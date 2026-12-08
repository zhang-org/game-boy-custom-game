// The RetroArch core: title screen, menus, room list, sound, and the network socket. The room itself is room.c, the connection net.c.
// On a Miyoo, PARK_WIFI names wifi.sh, which does the Wi-Fi in the background and reports in /tmp/park. Without it (Mac), everyone
// joins PARK_HOST, normally this computer.
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "../core/libretro.h"
#include "net.h"

#define RATE 48000
#define PER_FRAME (RATE / 60)
#define PORT 55445
enum { TITLE, WHO, MENU, PICK_GAME, ROOMS, LINKING, ROOM, MESSAGE };

static retro_environment_t env;
static retro_video_refresh_t video;
static retro_audio_sample_batch_t audio;
static retro_input_poll_t poll_input;
static retro_input_state_t input;

static Net net;
static int where, since, ticks, cursor, top, me_chr, game, leaving, hosting, beep, end_game, quit;
static const char *message = "";
static struct { char ssid[33]; int chr, game, signal; } rooms[12];
static int room_count;

// ---- the socket. Joiners only talk to the host; the host remembers everyone by address.
static int sock = -1;
static struct sockaddr_in others[64];
static int other_count, me_ctx;
static void udp_send(void *ctx, int to, const void *d, int n) { (void)ctx; if (sock >= 0) sendto(sock, d, n, 0, (struct sockaddr *)&others[to], sizeof *others); }
static bool udp_open(int port, const char *host) {
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port) };
    int tos = 0xB8, big = 256 * 1024; // "voice": the Wi-Fi sends it first
    if (sock >= 0) close(sock);
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) return false;
    fcntl(sock, F_SETFL, O_NONBLOCK); fcntl(sock, F_SETFD, FD_CLOEXEC);
    setsockopt(sock, IPPROTO_IP, IP_TOS, &tos, sizeof tos); setsockopt(sock, SOL_SOCKET, SO_RCVBUF, &big, sizeof big); setsockopt(sock, SOL_SOCKET, SO_SNDBUF, &big, sizeof big);
    other_count = 0;
    if (host) { others[0] = (struct sockaddr_in){ .sin_family = AF_INET, .sin_port = htons(PORT) }; inet_pton(AF_INET, host, &others[0].sin_addr); other_count = 1; }
    return bind(sock, (struct sockaddr *)&a, sizeof a) == 0;
}
static void udp_receive(void) {
    static _Alignas(8) uint8_t buffer[65536];
    struct sockaddr_in from;
    for (int i = 0; i < 400 && sock >= 0; i++) {
        socklen_t n = sizeof from;
        int size = recvfrom(sock, buffer, sizeof buffer, 0, (struct sockaddr *)&from, &n), k = 0;
        if (size < 0) { if (errno == EAGAIN || errno == EWOULDBLOCK) return; continue; } // others: an answer that nobody was listening
        while (k < other_count && (others[k].sin_addr.s_addr != from.sin_addr.s_addr || others[k].sin_port != from.sin_port)) k++;
        if (k == other_count) {
            if (!hosting) continue;
            if (k == 64) { // forget the oldest that isn't in the room
                for (k = 0; k < 63; k++) { int used = 0; for (int p = 1; p < MAXP; p++) used |= net.peer[p].used && net.peer[p].addr == k; if (!used) break; }
            } else other_count++;
            others[k] = from;
        }
        net_receive(&net, k, buffer, size);
    }
}

// ---- the Wi-Fi script
static void wifi(const char *what, const char *name) {
    const char *script = getenv("PARK_WIFI");
    char cmd[300];
    if (!script) return;
    mkdir("/tmp/park", 0777);
    unlink("/tmp/park/status"); unlink("/tmp/park/rooms");
    snprintf(cmd, sizeof cmd, "LD_PRELOAD= sh %s %s '%s' >>/tmp/park/wifi.log 2>&1 </dev/null &", script, what, name);
    if (system(cmd)) {}
}
static int wifi_status(void) { // 0 busy, 1 ready, -1 failed
    char t[16] = "";
    if (!getenv("PARK_WIFI")) return 1;
    FILE *f = fopen("/tmp/park/status", "r");
    if (!f) return 0;
    if (!fgets(t, sizeof t, f)) t[0] = 0;
    fclose(f);
    return !strncmp(t, "ok", 2) ? 1 : !strncmp(t, "fail", 4) ? -1 : 0;
}
static void read_rooms(void) { // lines of "signal name"; a name is XPark-<game letter><character digit>-<anything>
    char line[80];
    if (!getenv("PARK_WIFI")) { room_count = 1; rooms[0].chr = rooms[0].game = -1; strcpy(rooms[0].ssid, "local"); return; }
    FILE *f = fopen("/tmp/park/rooms", "r");
    if (!f) return;
    char keep[33] = "";
    if (cursor < room_count) strcpy(keep, rooms[cursor].ssid);
    room_count = 0;
    while (room_count < 12 && fgets(line, sizeof line, f)) {
        int signal = 0;
        char name[33] = "";
        if (sscanf(line, "%d %32s", &signal, name) < 2 || strncmp(name, "XPark-", 6) || strlen(name) < 9) continue;
        int g = name[6] - 'A', c = name[7] - '0';
        if (g < 0 || g > game_count || c < 0 || c > 9) continue;
        strcpy(rooms[room_count].ssid, name);
        rooms[room_count].game = g; rooms[room_count].chr = c; rooms[room_count].signal = signal;
        if (!strcmp(name, keep)) cursor = room_count;
        room_count++;
    }
    fclose(f);
    if (cursor >= room_count) cursor = room_count ? room_count - 1 : 0;
}
static const char *save_path(void) { const char *p = getenv("PARK_SAVE"); return p ? p : "/tmp/park-who"; }

// ---- menus
static void go(int to) { where = to; since = 0; cursor = top = 0; }
static void say(const char *t) { go(MESSAGE); message = t; }
static void close_room(void) {
    if (net.status != NET_OFF) net_leave(&net);
    if (sock >= 0) close(sock);
    sock = -1; net.status = NET_OFF; leaving = 0;
}
static void note(const char *path, const char *what) {
    if (!getenv("PARK_WIFI")) return;
    FILE *f = fopen(path, "w");
    if (f) { fputs(what, f); fclose(f); }
}
static void next_program(const char *what) { note("/tmp/park/next", what); } // park.sh reads this after we close
// In a room, Onion's MENU button does nothing and the Miyoo doesn't fall asleep: either would end it for everyone.
static void guard_room(void) {
    static int on;
    if (on == (where == ROOM)) return;
    on = where == ROOM;
    if (on) { note("/tmp/disable_menu_button", ""); note("/tmp/stay_awake", ""); }
    else if (getenv("PARK_WIFI")) { unlink("/tmp/disable_menu_button"); unlink("/tmp/stay_awake"); }
}
static void host_room(void) {
    char name[40];
    hosting = 1;
    snprintf(name, sizeof name, "XPark-%c%d-%03x", 'A' + game, me_chr, (unsigned)time(NULL) & 0xFFF);
    wifi("host", name);
    go(LINKING);
}
static void link_ready(void) {
    if (hosting) {
        if (!udp_open(PORT, NULL)) { say("This Miyoo can't open a room.\nTry again."); wifi("off", ""); return; }
        net_host(&net, udp_send, &me_ctx, me_chr, game, (uint32_t)time(NULL) * 2654435761u);
    } else {
        const char *h = getenv("PARK_HOST");
        udp_open(0, h ? h : getenv("PARK_WIFI") ? "10.76.0.1" : "127.0.0.1");
        net_join(&net, udp_send, &me_ctx, me_chr);
    }
    go(ROOM);
}

static void menus(int press) {
    int a = press & BTN_A, b = press & BTN_B, up = press & BTN_UP ? 1 : 0, down = press & BTN_DOWN ? 1 : 0, was = cursor;
    switch (where) {
    case TITLE:
        if (up | down) cursor ^= 1;
        if (a) { if (cursor) go(WHO); else { next_program("single"); quit = 1; } for (int i = 0; i < 10; i++) if (where == WHO && pick_order[i] == me_chr) was = cursor = i; }
        break;
    case WHO:
        if (press & BTN_LEFT) cursor = cursor % 5 ? cursor - 1 : cursor + 4;
        if (press & BTN_RIGHT) cursor = cursor % 5 < 4 ? cursor + 1 : cursor - 4;
        if (up | down) cursor = (cursor + 5) % 10;
        if (a) {
            me_chr = pick_order[cursor];
            FILE *f = fopen(save_path(), "w");
            if (f) { fprintf(f, "%d\n", me_chr); fclose(f); }
            go(MENU);
        } else if (b) { go(TITLE); was = cursor = 1; }
        break;
    case MENU:
        if (up | down) cursor ^= 1;
        if (a) { if (cursor) { hosting = 0; room_count = 0; wifi("scan", ""); go(ROOMS); } else go(PICK_GAME); }
        else if (b) { go(WHO); for (int i = 0; i < 10; i++) if (pick_order[i] == me_chr) was = cursor = i; }
        break;
    case PICK_GAME: {
        int n = game_count + 1;
        cursor = (cursor + down - up + n) % n;
        if (cursor < top) top = cursor;
        if (cursor > top + 6) top = cursor - 6;
        if (a) { game = cursor ? cursor - 1 : PARTY; host_room(); } // Party Mode comes first
        else if (b) go(MENU);
        break;
    }
    case ROOMS:
        if (since % 30 == 1) read_rooms();
        if (room_count) cursor = (cursor + down - up + room_count) % room_count;
        if (a && room_count) { char name[33]; strcpy(name, rooms[cursor].ssid); wifi("join", name); go(LINKING); }
        else if (b) { wifi("off", ""); go(MENU); was = cursor = 1; }
        break;
    case LINKING: {
        int s = since % 10 == 5 ? wifi_status() : 0;
        if (s > 0) link_ready();
        else if (s < 0 || since > 60 * 60) { wifi("off", ""); say(hosting ? "The room couldn't be opened.\nTry again." : "Couldn't join that room.\nStand closer and try again."); }
        else if (b) { wifi("off", ""); go(MENU); }
        break;
    }
    case MESSAGE: if ((a || b) && since > 30) go(MENU); break;
    }
    if (a) beep = SFX_CONFIRM;
    else if (b) beep = SFX_BACK;
    else if (cursor != was) beep = SFX_SELECT;
}

static void in_room(int held, int press, int start) {
    int send = held;
    udp_receive();
    if (start) { leaving = !leaving; cursor = 0; beep = SFX_SELECT; }
    else if (leaving) {
        int n = hosting && net.live.phase != LOBBY ? 3 : 2; // keep playing, (stop this game,) leave
        if (press & (BTN_UP | BTN_DOWN)) { cursor = (cursor + (press & BTN_UP ? n - 1 : 1)) % n; beep = SFX_SELECT; }
        if (press & BTN_B) leaving = 0;
        if (press & BTN_A) {
            if (cursor == n - 1) { close_room(); wifi("off", ""); go(MENU); return; }
            if (cursor) end_game = 4;
            leaving = 0;
        }
        if (cursor >= n) cursor = 0;
    }
    static int swallow; // a button that closed this menu doesn't count in the game until it's let go
    if (leaving || start) swallow = 63;
    swallow &= held;
    send = leaving ? 0 : held & ~swallow;
    if (end_game) { end_game--; send = BTN_END; }
    net_tick(&net, send);
    const char *why = net.status == NET_CLOSED ? "The host closed the room." : net.status == NET_LOST ? "The connection was lost." : net.status == NET_FULL ? "That room is full." :
        net.status == NET_OLD ? "That Miyoo has another version\nof Christmas Park." : NULL;
    if (why) { close_room(); wifi("off", ""); say(why); }
}

static void lines(int cy, const char *t, int ink) {
    char part[80];
    while (*t) { int n = strcspn(t, "\n"); snprintf(part, sizeof part, "%.*s", n, t); text(120, cy, part, ink); cy += 18; t += n + (t[n] == '\n'); }
}
static void choice(int cx, int y, const char *t, int on) { text(cx, y, t, on ? YELLOW : WHITE); if (on) { int w = text_width(t) / 2 + 10; text(cx - w - (ticks / 20 & 1), y, ">", YELLOW); } }
static void blue(const char *title) { fill(RGB(112, 160, 232)); snow(ticks); text(120, 14, title, WHITE); }
static const char *dots(const char *t) { static char s[60]; snprintf(s, sizeof s, "%s%.*s", t, ticks / 30 % 4, "..."); return s; }

static void draw(void) {
    char t[80];
    switch (where) {
    case TITLE:
        backdrop(&art_title, 0, 0);
        for (int i = 0; i < 10; i++) { // the family, half on each side of the tree
            int k = i % 5, x = i < 5 ? 14 + k * 15 : 226 - k * 15;
            sprite(&art_people[pick_order[i]], i == ticks / 90 % 10 ? MAN_CHEER : MAN_DOWN, x, 112 + k % 2 * 10, 0);
        }
        snow(ticks);
        sprite(&art_logo, 0, 120, 26, 0);
        box(64, 134, 112, 40);
        text(124, 147, "Single player", cursor ? DARK : RED); text(124, 161, "Multiplayer", cursor ? RED : DARK);
        text(76 + (ticks / 20 & 1), cursor ? 161 : 147, ">", RED);
        break;
    case WHO:
        blue("Who are you?");
        for (int i = 0; i < 10; i++) {
            int x = 24 + i % 5 * 48, y = 62 + i / 5 * 50;
            if (i == cursor) sprite(&art_select, 0, x, y, 0);
            sprite(&art_people[pick_order[i]], i == cursor ? walk_frame(ticks) : 0, x, y, 0);
        }
        text(120, 148, names[pick_order[cursor]], YELLOW); text(120, 166, "A: Choose   B: Back", WHITE);
        break;
    case MENU:
        blue("Multiplayer");
        sprite_big(&art_people[me_chr], walk_frame(ticks), 120, 60, 0, 2);
        choice(120, 112, "Host a game", !cursor); choice(120, 130, "Join a game", cursor);
        text(120, 166, cursor ? "Join a room near you" : "Open a room. The others join you", WHITE);
        break;
    case PICK_GAME:
        blue("Choose a game");
        box(16, 24, 208, 120);
        for (int i = top; i < top + 7 && i <= game_count; i++) {
            int g = i ? i - 1 : PARTY, y = 38 + (i - top) * 15;
            if (i == cursor) rect(24, y - 7, 192, 15, RGB(248, 216, 120));
            text_at(32, y, game_name(g), i == cursor ? RED : DARK);
            snprintf(t, sizeof t, lobby_size(g) > 2 ? "2-%d" : "%d", lobby_size(g)); text_at(208 - text_width(t), y, t, DARK);
        }
        if (top) text(120, 22, "^", WHITE);
        if (top + 7 <= game_count) text(228, 136, "v", WHITE);
        text(120, 153, game_goal(cursor ? cursor - 1 : PARTY), YELLOW);
        text(120, 169, "A: Open the room   B: Back", WHITE);
        break;
    case ROOMS:
        blue("Join a game");
        box(16, 24, 208, 120);
        for (int i = cursor > 4 ? cursor - 4 : 0, n = 0; i < room_count && n < 5; i++, n++) {
            int y = 44 + n * 21;
            if (i == cursor) rect(24, y - 10, 192, 20, RGB(248, 216, 120));
            if (rooms[i].chr < 0) { text_at(32, y, "This computer", DARK); continue; }
            sprite(&art_mini[rooms[i].chr], MINI_DOWN, 36, y, 0);
            snprintf(t, sizeof t, "%s's room", names[rooms[i].chr]); text_at(48, y, t, i == cursor ? RED : DARK);
            text_at(212 - text_width(game_name(rooms[i].game)), y, game_name(rooms[i].game), DARK);
        }
        if (!room_count) { text(120, 74, dots("Looking for rooms"), DARK); text(120, 94, "Someone else has to host", DARK); }
        text(120, 160, room_count ? "A: Join   B: Back" : "B: Back", WHITE);
        break;
    case LINKING: blue("Multiplayer"); text(120, 84, dots(hosting ? "Opening your room" : "Joining"), WHITE); text(120, 166, "B: Cancel", WHITE); break;
    case MESSAGE: blue("Multiplayer"); lines(78, message, WHITE); text(120, 166, "A: OK", WHITE); break;
    case ROOM:
        if (net.status != NET_ON) { blue("Multiplayer"); text(120, 84, dots("Joining"), WHITE); }
        else {
            room_draw(&net.live, net.seat);
            if (!net.hosting && net.clock - net.heard > 60) { shade(0, 76, GW, 24, 0, 20); text(120, 88, dots("Waiting for the host"), YELLOW); }
        }
        if (leaving) {
            int three = hosting && net.live.phase != LOBBY;
            shade(0, 0, GW, GH, 0, 16);
            box(40, 48, 160, 88);
            const char *c[3] = { "Keep playing", three ? "Back to the lobby" : hosting ? "Close the room" : "Leave the room", "Close the room" };
            for (int i = 0; i < 2 + three; i++) { text(124, 72 + i * 20, c[i], i == cursor ? RED : DARK); if (i == cursor) text(52, 72 + i * 20, ">", RED); }
        }
        break;
    }
}

// ---- sound. What is playing is kept outside the room, so a replay never cuts a sound short.
static void play_sound(void) {
    static struct { int id, tick, at, room; } voices[8];
    static int next, song, song_at;
    static int16_t out[PER_FRAME * 2];
    const Room *r = &net.live;
    int on = where == ROOM && net.status == NET_ON, now = r->frame, want = on ? room_song(r) : SONG_MAP;
    for (int i = 0; on && i < 8; i++) {
        const Noise *n = &r->m.noise[i];
        if (n->id <= 0 || n->id >= SFX_COUNT || (n->who != EVERYONE && n->who != net.seat) || now - n->tick > 12 || now < n->tick) continue;
        bool known = false; // a replay can move a sound by a few frames: don't play it twice
        for (int v = 0; v < 8; v++) known |= voices[v].room && voices[v].id == n->id && abs(voices[v].tick - n->tick) <= 5;
        if (known) continue;
        voices[next].id = n->id; voices[next].tick = n->tick; voices[next].at = 0; voices[next].room = 1;
        next = (next + 1) % 8;
    }
    if (beep) { voices[next].id = beep; voices[next].at = voices[next].room = 0; next = (next + 1) % 8; beep = 0; }
    if (want != song) { song = want; song_at = 0; }
    for (int i = 0; i < PER_FRAME / 2; i++) {
        int v = song ? songs[song].data[song_at] * 100 : 0;
        if (song && ++song_at >= songs[song].length) song_at = 0;
        for (int k = 0; k < 8; k++) if (voices[k].at < sounds[voices[k].id].length) v += sounds[voices[k].id].data[voices[k].at++] * 140;
        v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
        out[i * 4] = out[i * 4 + 1] = out[i * 4 + 2] = out[i * 4 + 3] = v;
    }
    audio(out, PER_FRAME);
}

// For tests without hands: PARK_AUTO=host or join goes straight into a room, PARK_BOT=1 also presses buttons there.
// Every 5 seconds /tmp/park/stats gets a line about the connection.
static int automatic(int held) {
    static int done;
    const char *a = getenv("PARK_AUTO");
    if (!a) return held;
    if (!done && where == TITLE && ticks > 60) { done = 1; const char *g = getenv("PARK_GAME"); game = g ? atoi(g) : 0; if (*a == 'h') host_room(); else { hosting = 0; room_count = 0; wifi("scan", ""); go(ROOMS); } }
    if (where == ROOMS && room_count && since > 120) { wifi("join", rooms[0].ssid); go(LINKING); }
    if (where != ROOM || !getenv("PARK_BOT")) return held;
    static unsigned dice = 7;
    if (ticks % 12 == 0) dice = dice * 1103515245u + 12345u + me_chr + hosting;
    return net.live.phase == LOBBY ? (ticks % 64 < 8 && (hosting ? people(&net.live) > 1 : !net.live.seat[net.seat < 0 ? 0 : net.seat].locked) ? BTN_A : 0) : net.live.phase == PLAY ? dice >> 16 & 63 : ticks % 64 < 8 ? BTN_A : 0;
}
static void stats(void) {
    static int64_t last, worst, sum, count, busy;
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    int64_t now = t.tv_sec * 1000000LL + t.tv_nsec / 1000, gap = last ? now - last : 0;
    last = now; sum += gap; count++;
    if (gap > worst) worst = gap;
    busy += gap > 35000;
    if (ticks % 300 || !getenv("PARK_AUTO")) return;
    FILE *f = fopen("/tmp/park/stats", "a");
    if (f) {
        fprintf(f, "%d screen %d status %d seat %d people %d phase %d game %d frame %d final -%d | fps %.1f worst gap %d ms, over 35 ms %d | replays %d, frames %d, deepest %d, drift %.1f, resyncs %d, late %d\n", ticks, where, net.status, net.seat,
                people(&net.live), (int)net.live.phase, (int)net.live.game, net.livef, net.livef - net.final, sum ? count * 1e6 / sum : 0, (int)(worst / 1000), (int)busy, net.rollbacks, net.replayed, net.deepest, net.drift, net.resyncs, net.late);
        fclose(f);
    }
    worst = sum = count = busy = net.rollbacks = net.replayed = net.deepest = net.late = 0;
}

void retro_run(void) {
    static const uint8_t keys[][2] = { { RETRO_DEVICE_ID_JOYPAD_LEFT, BTN_LEFT }, { RETRO_DEVICE_ID_JOYPAD_RIGHT, BTN_RIGHT }, { RETRO_DEVICE_ID_JOYPAD_UP, BTN_UP },
        { RETRO_DEVICE_ID_JOYPAD_DOWN, BTN_DOWN }, { RETRO_DEVICE_ID_JOYPAD_A, BTN_A }, { RETRO_DEVICE_ID_JOYPAD_B, BTN_B }, { RETRO_DEVICE_ID_JOYPAD_START, 64 } };
    static int last = 127;
    int held = 0;
    poll_input();
    for (int k = 0; k < 7; k++) if (input(0, RETRO_DEVICE_JOYPAD, 0, keys[k][0])) held |= keys[k][1];
    held = automatic(held);
    int press = held & ~last;
    last = held;
    ticks++; since++;
    if (where == ROOM) in_room(held & 63, press & 63, press & 64);
    else menus(press & 64 && where == TITLE ? BTN_A : press & 63);
    guard_room();
    draw();
    scale();
    video(screen, SW, SH, SW * 2);
    play_sound();
    stats();
    if (quit) env(RETRO_ENVIRONMENT_SHUTDOWN, NULL);
}

void retro_set_environment(retro_environment_t cb) { bool yes = true; env = cb; env(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &yes); }
bool retro_load_game(const struct retro_game_info *info) {
    (void)info;
    enum retro_pixel_format fmt = RETRO_PIXEL_FORMAT_RGB565;
    FILE *f = fopen(save_path(), "r");
    if (f) { if (fscanf(f, "%d", &me_chr) != 1 || me_chr < 0 || me_chr > 9) me_chr = 0; fclose(f); }
    const char *w = getenv("PARK_WHO");
    if (w) me_chr = atoi(w) % 10;
    unlink("/tmp/park/stats");
    next_program("menu");
    return env(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &fmt);
}
void retro_unload_game(void) { close_room(); }
void retro_get_system_info(struct retro_system_info *i) { memset(i, 0, sizeof *i); i->library_name = "Christmas Park"; i->library_version = "1"; i->valid_extensions = "park"; }
void retro_get_system_av_info(struct retro_system_av_info *i) {
    memset(i, 0, sizeof *i);
    i->geometry = (struct retro_game_geometry){ SW, SH, SW, SH, 4.0f / 3 };
    i->timing = (struct retro_system_timing){ 60, RATE };
}
size_t retro_serialize_size(void) { return 0; } // no save states: RetroArch must not jump around in a room
bool retro_serialize(void *d, size_t n) { (void)d; (void)n; return false; }
bool retro_unserialize(const void *d, size_t n) { (void)d; (void)n; return false; }
void retro_reset(void) {}
void retro_init(void) {}
void retro_deinit(void) {}
unsigned retro_api_version(void) { return RETRO_API_VERSION; }
unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }
void retro_set_video_refresh(retro_video_refresh_t cb) { video = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb) { (void)cb; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { audio = cb; }
void retro_set_input_poll(retro_input_poll_t cb) { poll_input = cb; }
void retro_set_input_state(retro_input_state_t cb) { input = cb; }
void retro_set_controller_port_device(unsigned port, unsigned device) { (void)port; (void)device; }
bool retro_load_game_special(unsigned t, const struct retro_game_info *i, size_t n) { (void)t; (void)i; (void)n; return false; }
void retro_cheat_reset(void) {}
void retro_cheat_set(unsigned i, bool e, const char *c) { (void)i; (void)e; (void)c; }
void *retro_get_memory_data(unsigned id) { (void)id; return NULL; }
size_t retro_get_memory_size(unsigned id) { (void)id; return 0; }
