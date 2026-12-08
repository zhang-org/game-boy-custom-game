// The RetroArch core: title screen, menus, room list, sound, and the network socket. The room itself is room.c, the connection net.c.
// On a Miyoo, PARK_WIFI names wifi.sh, which does the Wi-Fi in the background and reports in /tmp/park. Without it (Mac), everyone
// joins PARK_HOST, normally this computer.
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "../core/libretro.h"
#include "link.h"
#include "net.h"

#define RATE 48000
#define PER_FRAME (RATE / 60)
enum { TITLE, WHO, MENU, PICK_GAME, HOW, ROOMS, CODE, LINKING, ROOM, MESSAGE };
enum { NEAR, LAN, FAR }; // the Miyoos' own Wi-Fi, the same home Wi-Fi, or over the internet

static retro_environment_t env;
static retro_video_refresh_t video;
static retro_audio_sample_batch_t audio;
static retro_input_poll_t poll_input;
static retro_input_state_t input;

static Net net;
static int where, since, ticks, cursor, top, me_chr, game, leaving, hosting, beep, end_game, quit;
static const char *message = "";
static struct Listed { char ssid[33]; int chr, game, people, max; uint32_t ip; } rooms[24]; // ip: on the same Wi-Fi
static int mode, stage, near_count;
static uint32_t host_ip;
static char code[5] = "BBBB", secret[64];
static int room_count;

// ---- packets
static int me_ctx;
static void got(int from, const void *d, int n) { net_receive(&net, from, d, n); }
static bool busy(int from) { for (int p = 1; p < MAXP; p++) if (net.peer[p].used && net.peer[p].addr == from) return true; return false; }

// ---- the Wi-Fi script
static const char *run_file(const char *name) { // in /tmp/park
    static char path[4][200];
    static int k;
    const char *d = getenv("PARK_RUN");
    k = (k + 1) & 3;
    snprintf(path[k], sizeof path[k], "%s/%s", d ? d : "/tmp/park", name);
    return path[k];
}
static void wifi(const char *what, const char *name) {
    const char *script = getenv("PARK_WIFI");
    char cmd[300];
    if (!script) return;
    unlink(run_file("status"));
    unlink(run_file("rooms"));
    snprintf(cmd, sizeof cmd, "LD_PRELOAD= sh %s %s '%s' >>/tmp/park/wifi.log 2>&1 </dev/null &", script, what, name);
    if (system(cmd)) {}
}
static int status(const char *file) { // 0 busy, 1 ready, -1 failed
    char t[16] = "";
    FILE *f = fopen(run_file(file), "r");
    if (!f) return 0;
    if (!fgets(t, sizeof t, f)) t[0] = 0;
    fclose(f);
    return !strncmp(t, "ok", 2) ? 1 : !strncmp(t, "fail", 4) ? -1 : 0;
}
static int wifi_status(void) { return getenv("PARK_WIFI") ? status("status") : 1; }
static void far(const char *what) { // the room code service; far.sh is next to wifi.sh
    const char *script = getenv("PARK_FAR");
    char cmd[500];
    unlink(run_file("farstatus"));
    snprintf(cmd, sizeof cmd, "LD_PRELOAD= sh %s %s </dev/null >/dev/null 2>&1 &", script ? script : "/mnt/SDCARD/ChristmasPark/far.sh", what);
    if (system(cmd)) {}
}
static void read_lines(const char *file, char out[4][512]) {
    FILE *f = fopen(run_file(file), "r");
    for (int i = 0; i < 4; i++) { out[i][0] = 0; if (f && fgets(out[i], 512, f)) out[i][strcspn(out[i], "\r\n")] = 0; }
    if (f) fclose(f);
}
static uint32_t server_ip(const char *name) {
    struct addrinfo hint = { .ai_family = AF_INET, .ai_socktype = SOCK_DGRAM }, *a;
    const char *own = getenv("PARK_TURN"); // for tests
    if (getaddrinfo(own ? own : name, NULL, &hint, &a)) return 0;
    uint32_t ip = ((struct sockaddr_in *)a->ai_addr)->sin_addr.s_addr;
    freeaddrinfo(a);
    return ip;
}
static bool same_room(const struct Listed *a, const struct Listed *b) { return a->ip == b->ip && !strcmp(a->ssid, b->ssid); }
static void read_rooms(void) { // lines of "signal name"; a name is XPark-<game letter><character digit>-<anything>. Then the rooms on this Wi-Fi
    char line[80];
    struct Listed keep = { .ip = 1 };
    if (cursor < room_count) keep = rooms[cursor];
    FILE *f = fopen(run_file("rooms"), "r");
    if (f) {
        near_count = 0;
        while (near_count < 12 && fgets(line, sizeof line, f)) {
            int signal = 0;
            char name[33] = "";
            if (sscanf(line, "%d %32s", &signal, name) < 2 || strncmp(name, "XPark-", 6) || strlen(name) < 9) continue;
            int g = name[6] - 'A', c = name[7] - '0';
            if (g < 0 || g > game_count || c < 0 || c > 9) continue;
            struct Listed *r = &rooms[near_count++];
            memset(r, 0, sizeof *r);
            strcpy(r->ssid, name); r->game = g; r->chr = c;
        }
        fclose(f);
    }
    room_count = near_count;
    for (int i = 0; i < found_count; i++) if (found[i].game >= 0 && found[i].game <= game_count && found[i].chr >= 0 && found[i].chr < 10)
        rooms[room_count++] = (struct Listed){ "", found[i].chr, found[i].game, found[i].people, found[i].max, found[i].ip };
    int old = cursor;
    cursor = keep.ip == 1 && old ? room_count : 0; // stay on the same room, or on "Enter a code"
    for (int i = 0; i < room_count; i++) if (same_room(&rooms[i], &keep)) cursor = i;
}
static const char *save_path(void) { const char *p = getenv("PARK_SAVE"); return p ? p : "/tmp/park-who"; }

// ---- menus
static void go(int to) { where = to; since = 0; cursor = top = 0; }
static void say(const char *t) { go(MESSAGE); message = t; }
static void close_room(void) {
    if (net.status != NET_OFF) net_leave(&net);
    link_close();
    unlink(run_file("far.pid")); // stops far.sh
    net.status = NET_OFF; leaving = 0;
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
static void host_room(int how) {
    char name[40];
    hosting = 1; mode = how;
    snprintf(name, sizeof name, "XPark-%c%d-%03x", 'A' + game, me_chr, (unsigned)time(NULL) & 0xFFF);
    if (mode == NEAR) wifi("host", name); else wifi("lan", "");
    go(LINKING); stage = 0;
}
static void join_room(int how, const char *ssid) {
    hosting = 0; mode = how;
    if (mode == NEAR) wifi("join", ssid); else wifi("lan", "");
    go(LINKING); stage = 0;
}
static void scan_rooms(void) { hosting = 0; room_count = near_count = found_count = 0; wifi("scan", ""); link_open(0); go(ROOMS); }
static void fail(const char *why) { close_room(); wifi("off", ""); say(why); }
static void enter(void) {
    if (hosting) net_host(&net, link_send, &me_ctx, me_chr, game, (uint32_t)time(NULL) * 2654435761u);
    else net_join(&net, link_send, &me_ctx, me_chr);
    go(ROOM);
}
static void linking(void) { // runs until we are in the room
    char l[4][512], t[200];
    link_tick();
    link_receive(got, hosting, busy);
    if (since > 60 * 60) { fail(hosting ? "The room couldn't be opened.\nTry again." : "Couldn't join that room.\nTry again."); return; }
    if (stage == 0 && since % 10 == 5) { // the Wi-Fi first
        int s = wifi_status();
        if (s < 0) fail(mode != NEAR ? "This Miyoo isn't on Wi-Fi.\nConnect it in Onion's Settings." : hosting ? "The room couldn't be opened.\nTry again." : "Couldn't join that room.\nStand closer and try again.");
        if (s <= 0) return;
        if (!link_open(hosting ? PORT : 0)) { fail("The room couldn't be opened.\nTry again."); return; }
        if (mode == NEAR && !hosting) { const char *h = getenv("PARK_HOST"); link_host_is(inet_addr(h ? h : "10.76.0.1"), PORT); }
        if (mode == LAN && !hosting) link_host_is(host_ip, PORT);
        if (mode != FAR) { enter(); return; }
        uint32_t ip = hosting ? 0 : server_ip("stun.cloudflare.com");
        if (hosting) far("host"); else if (ip) link_ask_address(ip, 3478); else { fail("No internet here."); return; }
        stage = 1;
    } else if (stage == 1 && hosting && since % 10 == 5) { // far away: a code and a relay
        int s = status("farstatus");
        if (s < 0) fail("The room service doesn't answer.\nIs there internet here?");
        if (s <= 0) return;
        uint32_t ip = server_ip("turn.cloudflare.com");
        read_lines("far", l);
        snprintf(code, sizeof code, "%.4s", l[0]); snprintf(secret, sizeof secret, "%.60s", l[1]);
        link_relay(ip, 3478, l[2], l[3]);
        stage = 2;
    } else if (stage == 2 && hosting) {
        if (link_relay_state() < 0) fail("The relay doesn't answer.\nTry again.");
        if (link_relay_state() <= 0) return;
        char relay[32];
        link_relay_address(relay);
        snprintf(t, sizeof t, "open %s %s %s %d", code, secret, relay, (int)getpid());
        far(t);
        stage = 3;
    } else if (stage == 3 && hosting && since % 10 == 5) {
        int s = status("farstatus");
        if (s < 0) fail("The room service doesn't answer.\nTry again.");
        if (s > 0) enter();
    } else if (stage == 1 && !hosting && link_my_address()) {
        struct in_addr a = { link_my_address() };
        snprintf(t, sizeof t, "join %s %s", code, inet_ntoa(a));
        far(t);
        stage = 2;
    } else if (stage == 2 && !hosting && since % 10 == 5) {
        int s = status("farstatus");
        if (s < 0) fail("No room has that code.\nAsk the host for it again.");
        if (s <= 0) return;
        read_lines("far", l);
        char *colon = strchr(l[0], ':');
        if (!colon) { fail("No room has that code."); return; }
        *colon = 0;
        link_host_is(inet_addr(l[0]), atoi(colon + 1));
        enter();
    }
}
static void keep_open(void) { // a host answers people who search, and lets people in who used the code
    if (!hosting || ticks % 30) return;
    int g = net.live.party_at >= 0 ? PARTY : net.live.game;
    link_answer(me_chr, mode == LAN ? g : -1, people(&net.live), lobby_size(g));
    FILE *f = mode == FAR ? fopen(run_file("who"), "r") : NULL;
    char line[40];
    while (f && fgets(line, sizeof line, f)) { uint32_t ip = inet_addr(strtok(line, "\r\n") ? line : "0"); if (ip && ip != INADDR_NONE) link_permit(ip); }
    if (f) fclose(f);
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
        if (a) { if (cursor) scan_rooms(); else go(PICK_GAME); }
        else if (b) { go(WHO); for (int i = 0; i < 10; i++) if (pick_order[i] == me_chr) was = cursor = i; }
        break;
    case PICK_GAME: {
        int n = game_count + 1;
        cursor = (cursor + down - up + n) % n;
        if (cursor < top) top = cursor;
        if (cursor > top + 6) top = cursor - 6;
        if (a) { game = cursor ? cursor - 1 : PARTY; go(HOW); } // Party Mode comes first
        else if (b) go(MENU);
        break;
    }
    case HOW:
        cursor = (cursor + down - up + 3) % 3;
        if (a) host_room(cursor); else if (b) go(PICK_GAME);
        break;
    case ROOMS:
        link_search(since);
        link_receive(got, false, busy);
        if (since % 30 == 1) read_rooms();
        was = cursor;
        cursor = (cursor + down - up + room_count + 1) % (room_count + 1);
        if (a && cursor == room_count) go(CODE);
        else if (a) { struct Listed r = rooms[cursor]; host_ip = r.ip; join_room(r.ip ? LAN : NEAR, r.ssid); }
        else if (b) { link_close(); wifi("off", ""); go(MENU); was = cursor = 1; }
        break;
    case CODE: {
        static const char letters[] = "BCDFGHJKLMNPRSTVWXZ";
        int at = strchr(letters, code[cursor]) - letters;
        if (up | down) { code[cursor] = letters[(at + (down ? 1 : 18)) % 19]; beep = SFX_SELECT; }
        if (press & BTN_RIGHT) cursor = (cursor + 1) % 4;
        if (press & BTN_LEFT) cursor = (cursor + 3) % 4;
        if (a && cursor < 3) cursor++;
        else if (a) join_room(FAR, "");
        else if (b) scan_rooms();
        break;
    }
    case LINKING: if (b) { close_room(); wifi("off", ""); go(MENU); } else linking(); break;
    case MESSAGE: if ((a || b) && since > 30) go(MENU); break;
    }
    if (a) beep = SFX_CONFIRM;
    else if (b) beep = SFX_BACK;
    else if (cursor != was) beep = SFX_SELECT;
}

static void in_room(int held, int press, int start) {
    int send = held;
    link_tick();
    link_receive(got, hosting, busy);
    keep_open();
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
    if (why) fail(why);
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
    case HOW: {
        static const char *const how[3] = { "Nearby", "Home Wi-Fi", "Far away" };
        static const char *const what[3][2] = { { "Everyone is in the same room.", "No Wi-Fi needed" }, { "Everyone is on the same Wi-Fi,", "anywhere in the house" }, { "Over the internet, with a code.", "Everyone needs Wi-Fi" } };
        blue("Where is everyone?");
        for (int i = 0; i < 3; i++) choice(120, 56 + i * 22, how[i], i == cursor);
        text(120, 128, what[cursor][0], WHITE); text(120, 144, what[cursor][1], WHITE);
        text(120, 168, "A: Open the room   B: Back", WHITE);
        break;
    }
    case CODE:
        blue("Enter the room's code");
        for (int i = 0; i < 4; i++) {
            char one[2] = { code[i], 0 };
            box(44 + i * 40, 60, 32, 40);
            text_big(60 + i * 40, 81, one, i == cursor ? RED : DARK, 2);
            if (i == cursor) { text(60 + i * 40, 50 - (ticks / 20 & 1), "^", YELLOW); text(60 + i * 40, 110 + (ticks / 20 & 1), "v", YELLOW); }
        }
        text(120, 134, "The host sees it in the lobby", WHITE);
        text(120, 166, cursor == 3 ? "A: Join   B: Back" : "A: Next   B: Back", WHITE);
        break;
    case ROOMS:
        blue("Join a game");
        box(16, 24, 208, 120);
        for (int i = cursor > 4 ? cursor - 4 : 0, n = 0; i <= room_count && n < 5; i++, n++) {
            int y = 44 + n * 21;
            if (i == cursor) rect(24, y - 10, 192, 20, RGB(248, 216, 120));
            if (i == room_count) { text_at(32, y, "Far away: enter a code", i == cursor ? RED : DARK); continue; }
            sprite(&art_mini[rooms[i].chr], MINI_DOWN, 36, y, 0);
            snprintf(t, sizeof t, rooms[i].ip ? "%s  %d/%d" : "%s", names[rooms[i].chr], rooms[i].people, rooms[i].max); text_at(48, y, t, i == cursor ? RED : DARK);
            text_at(212 - text_width(game_name(rooms[i].game)), y, game_name(rooms[i].game), DARK);
        }
        if (!room_count) { text(120, 90, dots("Looking for rooms"), DARK); text(120, 110, "Someone else has to host", DARK); }
        text(120, 160, cursor < room_count ? "A: Join   B: Back" : "A: Enter a code   B: Back", WHITE);
        break;
    case LINKING: blue("Multiplayer"); text(120, 84, dots(hosting ? "Opening your room" : "Joining"), WHITE); text(120, 166, "B: Cancel", WHITE); break;
    case MESSAGE: blue("Multiplayer"); lines(78, message, WHITE); text(120, 166, "A: OK", WHITE); break;
    case ROOM:
        if (net.status != NET_ON) { blue("Multiplayer"); text(120, 84, dots("Joining"), WHITE); }
        else {
            room_draw(&net.live, net.seat);
            if (mode == FAR && net.live.phase == LOBBY) text(216, 12, code, YELLOW);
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
    const char *g = getenv("PARK_GAME"), *how = getenv("PARK_MODE");
    int by = how ? *how == 'l' ? LAN : *how == 'f' ? FAR : NEAR : NEAR;
    if (!done && where == TITLE && ticks > 60) {
        if (*a == 'h') { done = 1; game = g ? atoi(g) : 0; host_room(by); }
        else if (by == FAR) { char l[4][512]; if (ticks % 30 == 0) { read_lines("code", l); if (strlen(l[0]) == 4) { done = 1; strcpy(code, l[0]); join_room(FAR, ""); } } }
        else { done = 1; scan_rooms(); }
    }
    if (where == ROOMS && since > 120) for (int i = 0; i < room_count; i++) if ((by == LAN) == (rooms[i].ip != 0)) { struct Listed r = rooms[i]; host_ip = r.ip; join_room(by, r.ssid); break; }
    if (where != ROOM || !getenv("PARK_BOT")) return held;
    static unsigned dice = 7;
    if (ticks % 12 == 0) dice = dice * 1103515245u + 12345u + me_chr + hosting;
    if (hosting && getenv("PARK_ALL") && net.live.phase == LOBBY && net.live.timer < 12) return net.live.timer > 4 && net.live.frame > 600 ? BTN_RIGHT : 0; // the next game every time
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
    FILE *f = fopen(run_file("stats"), "a");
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
    mkdir(run_file(""), 0777);
    unlink(run_file("stats"));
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
