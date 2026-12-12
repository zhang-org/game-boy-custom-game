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
enum { TITLE, WHO, MENU, HOW, ROOMS, CODE, LINKING, ROOM, MESSAGE, SCORES, SETTINGS };
enum { NEAR, LAN, FAR, SRV, WAYS }; // the Miyoos' own Wi-Fi, the same home Wi-Fi, over the internet straight to the Miyoo that opened the room ("Direct" on screen, 0147), or through the Park server (0147)

static retro_environment_t env;
static retro_video_refresh_t video;
static retro_audio_sample_batch_t audio;
static retro_input_poll_t poll_input;
static retro_input_state_t input;

static Net net;
static int where, since, ticks, cursor, top, me_chr, game, leaving, hosting, beep, quit, back, known; // known: they chose a character before. leaving: the START menu is open, see build_menu()
static const char *message = "";
static struct Listed { char ssid[33]; int chr, game, people, max, playing; uint32_t ip; } rooms[24], to; // people -1: not known. ip: on the same Wi-Fi. to: the one we join
static int seek; // the room list still looks for the room they were in, to put the cursor on it
static int mode, stage, near_count, changed, scanning; // scanning: wifi.sh still looks for rooms
static int wins, look = -1, look_list, who_from = MENU; // the records page's tab. look: a game's top 5 is open over everything, and for which group. who_from: where "Who are you?" goes back to, MENU or SETTINGS
static uint32_t host_ip, far_ip, my_id; // far_ip: who tells us our address. my_id: this device's number, see net.h
static int join_tab; // Join's tab: NEAR, LAN, FAR or SRV (decisions 0138, 0147)
static int opener; // this Miyoo opened a Park server room. Everyone is a guest there (hosting is 0): the server is the host (0147)
static int srv_on = -1, srv_asking, srv_at, srv_wait; // the Park server tab: -1 not known yet, 0 off, 1 on, -2 couldn't ask; far.sh is asking; when it asked; when we showed our ticket
static char gone_ssid[33]; static int gone_at; // a Nearby room that couldn't be joined: hidden for a minute (the chip lists closed rooms a while)
static char wifi_name[40]; // the normal Wi-Fi this Miyoo is on, ready to draw (short enough, plain letters), or ""
static char code[5] = "0000", secret[64], relay[32]; // relay: the host's address that the code leads to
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
    scanning = !strcmp(what, "scan");
    if (!script) return;
    unlink(run_file("status"));
    unlink(run_file("rooms"));
    if (strcmp(what, "off")) { unlink(run_file("ssid")); wifi_name[0] = 0; }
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
static void read_ssid(void);
static int wifi_status(void) { // the name is read as soon as it is on the Wi-Fi, so it never shows "On Wi-Fi:" without it (on the Miyoo, 0138)
    static int last;
    int now = getenv("PARK_WIFI") ? status("status") : 1;
    if (now == 1 && last != 1) read_ssid();
    return last = now;
}
// wifi.sh writes the Wi-Fi's name as iw shows it: other bytes as \xNN. The font has plain letters only: a curly quote becomes ', anything else ?
static void read_ssid(void) {
    char raw[200] = "", t[40];
    FILE *f = fopen(run_file("ssid"), "r");
    if (!f) return;
    if (!fgets(raw, sizeof raw, f)) raw[0] = 0;
    fclose(f);
    unsigned char b[64];
    int n = 0;
    for (const char *s = raw; *s && *s != '\n' && *s != '\r' && n < 63; s++) {
        unsigned v;
        if (s[0] == '\\' && s[1] == 'x' && sscanf(s + 2, "%2x", &v) == 1) { b[n++] = v; s += 3; } else b[n++] = (unsigned char)*s;
    }
    int k = 0;
    for (int i = 0; i < n && k < 32; i++) {
        if (b[i] < 0x80) { t[k++] = b[i] >= ' ' && b[i] < 127 ? b[i] : '?'; continue; }
        int len = b[i] >= 0xF0 ? 4 : b[i] >= 0xE0 ? 3 : 2;
        t[k++] = len == 3 && i + 2 < n && b[i] == 0xE2 && b[i + 1] == 0x80 && (b[i + 2] == 0x98 || b[i + 2] == 0x99) ? '\'' : '?';
        i += len - 1;
    }
    t[k] = 0;
    snprintf(wifi_name, sizeof wifi_name, "%s", t);
}
// t shortened with "..." until it is at most w pixels wide (long Wi-Fi names)
static const char *fit_width(const char *t, int w) {
    static char s[48];
    snprintf(s, sizeof s, "%s", t);
    for (int n = strlen(s); n > 0 && text_width(s) > w; n--) snprintf(s, sizeof s, "%.*s...", n - 1, t);
    return s;
}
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
static uint32_t lookup(const char *name) {
    struct addrinfo hint = { .ai_family = AF_INET, .ai_socktype = SOCK_DGRAM }, *a;
    if (getaddrinfo(name, NULL, &hint, &a)) return 0;
    uint32_t ip = ((struct sockaddr_in *)a->ai_addr)->sin_addr.s_addr;
    freeaddrinfo(a);
    return ip;
}
static uint32_t server_ip(const char *name) { const char *own = getenv("PARK_TURN"); return lookup(own ? own : name); } // PARK_TURN: for tests
static bool same_room(const struct Listed *a, const struct Listed *b) { return a->ip == b->ip && !strcmp(a->ssid, b->ssid); }
static bool full(const struct Listed *r) { return r->people >= r->max; }
static void read_rooms(void) { // lines of "signal name people max game playing", the last four may be missing. A name is XPark-<game letter><character digit>-<anything>. Then the rooms on this Wi-Fi
    char line[80];
    struct Listed keep = { .ip = 1 }; // nothing yet
    if (cursor < room_count) keep = rooms[cursor];
    FILE *f = fopen(run_file("rooms"), "r");
    if (f) {
        near_count = 0;
        while (near_count < 12 && fgets(line, sizeof line, f)) {
            int signal = 0, people = -1, max = 0, g = -1, playing = 0;
            char name[33] = "";
            if (sscanf(line, "%d %32s %d %d %d %d", &signal, name, &people, &max, &g, &playing) < 2 || strncmp(name, "XPark-", 6) || strlen(name) < 9) continue;
            if (!strcmp(name, gone_ssid) && ticks - gone_at < 3600) continue;
            int c = name[7] - '0';
            if (g < 0) { g = name[6] - 'A'; people = -1; }
            if (g < 0 || g > game_count || c < 0 || c > 9) continue;
            struct Listed *r = &rooms[near_count++];
            *r = (struct Listed){ .chr = c, .game = g, .people = people, .max = max > 0 ? max : MAXP, .playing = playing };
            strcpy(r->ssid, name);
        }
        fclose(f);
    }
    room_count = join_tab == NEAR ? near_count : 0; // each tab lists its own rooms: Nearby the Miyoos' own Wi-Fi, Home Wi-Fi the rooms on it
    for (int i = 0; i < found_count && join_tab == LAN; i++) if (found[i].game >= 0 && found[i].game <= game_count && found[i].chr >= 0 && found[i].chr < 10)
        rooms[room_count++] = (struct Listed){ "", found[i].chr, found[i].game, found[i].people, found[i].max, found[i].playing, found[i].ip };
    cursor = 0; // stay on the same room
    for (int i = 0; i < room_count; i++) if (same_room(&rooms[i], &keep)) cursor = i;
    for (int i = 0; i < room_count && seek; i++) if (same_room(&rooms[i], &to)) { cursor = i; seek = 0; } // where they just were
    if (room_count && !same_room(&rooms[cursor], &keep)) changed = since; // something else is under the cursor now: A waits a moment
}
static const char *save_path(void) { const char *p = getenv("PARK_SAVE"); return p ? p : "/tmp/park-who"; }

static void save_who(void) { FILE *f = fopen(save_path(), "w"); if (f) { fprintf(f, "%d\n%u\n", me_chr, (unsigned)my_id); fclose(f); } }

// ---- Settings: only this Miyoo's sound, saved next to who.txt. Never part of the room, so every Miyoo still plays the same game
enum { SET_MUSIC, SET_SOUND, SET_MUSIC_VOLUME, SET_SOUND_VOLUME, SET_WHO, SETTING_ROWS };
#define LOUDEST 5 // volume steps 1 to 5. 5 is as loud as before there were settings
static struct { int music, sound, music_volume, sound_volume; } set = { 1, 1, LOUDEST, LOUDEST };
static int set_at, toast; // the Settings screen's cursor; toast: until when the "Music On/Off" note shows (ticks)
static const char *settings_path(void) { static char p[300]; snprintf(p, sizeof p, "%s.settings", save_path()); return p; }
static void settings_load(void) { // lines of "name number"; a missing or broken file keeps the defaults
    char name[24];
    int v;
    FILE *f = fopen(settings_path(), "r");
    while (f && fscanf(f, "%23s %d", name, &v) == 2) {
        if (!strcmp(name, "music")) set.music = v != 0;
        else if (!strcmp(name, "sound")) set.sound = v != 0;
        else if (!strcmp(name, "music_volume")) set.music_volume = clampi(v, 1, LOUDEST);
        else if (!strcmp(name, "sound_volume")) set.sound_volume = clampi(v, 1, LOUDEST);
    }
    if (f) fclose(f);
}
static void settings_save(void) { // a new file, then renamed, so a power cut never leaves half a file
    char part[310];
    snprintf(part, sizeof part, "%s.new", settings_path());
    FILE *f = fopen(part, "w");
    if (!f) return;
    fprintf(f, "music %d\nsound %d\nmusic_volume %d\nsound_volume %d\n", set.music, set.sound, set.music_volume, set.sound_volume);
    int ok = !fflush(f) && !ferror(f);
    if (!fclose(f) && ok) rename(part, settings_path());
}
static void music_key(void) { set.music ^= 1; settings_save(); toast = ticks + 75; } // SELECT, anywhere: like single player's note

// ---- menus
static void go(int to) { where = to; since = 0; cursor = top = 0; }
static void say(const char *t, int then) { go(MESSAGE); message = t; back = then; }
static struct Listed none;
static void close_room(void) {
    if (net.status != NET_OFF) net_leave(&net);
    link_close();
    unlink(run_file("far.pid")); // stops far.sh
    net.status = NET_OFF; leaving = 0; look = ui_browse = -1;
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
    hosting = how != SRV; opener = how == SRV; mode = how; to = none;
    snprintf(name, sizeof name, "XPark-%c%d-%03x", 'A' + (game & (ENDLESS - 1)), me_chr, (unsigned)time(NULL) & 0xFFF);
    unlink(run_file("room"));
    if (mode == NEAR) wifi("host", name); else wifi("lan", "");
    go(LINKING); stage = 0;
}
static void join_room(int how, const char *ssid) {
    hosting = opener = 0; mode = how;
    if (how >= FAR) to = none;
    if (ssid != to.ssid) snprintf(to.ssid, sizeof to.ssid, "%s", ssid); // find_host() needs it
    if (mode == NEAR) wifi("join", ssid); else wifi("lan", "");
    go(LINKING); stage = 0;
}
// Join has four tabs (decisions 0138, 0147): Nearby scans for the Miyoos' own Wi-Fi, off the normal Wi-Fi (the chip won't scan while it is busy on it),
// Home Wi-Fi gets on the normal Wi-Fi and finds the rooms there, Direct and Park server get on it too and ask for the code
// The screen changes at once, the Wi-Fi only after half a second on the tab (tab_wifi): someone pressing L/R quickly through the tabs
// moves the Wi-Fi once, when they stop
static int tab_wifi;
static void open_tab(int t) {
    hosting = opener = 0; join_tab = mode = t; seek = to.ip || *to.ssid; room_count = near_count = found_count = changed = 0;
    srv_on = -1; srv_asking = 0; srv_at = -1;
    if (getenv("PARK_WIFI")) { unlink(run_file("status")); unlink(run_file("ssid")); unlink(run_file("rooms")); } // nothing old shows meanwhile
    wifi_name[0] = 0; tab_wifi = 0;
    link_open(0);
    go(t >= FAR ? CODE : ROOMS);
}
static void tab_settled(void) { // in ROOMS and CODE, every frame
    if (tab_wifi || since < 30) return;
    tab_wifi = 1;
    if (join_tab == NEAR) wifi("scan", "near"); else wifi("lan", "");
}
static void scan_rooms(void) { open_tab(join_tab); } // back to the tab they were on
static void server_status(void) { // the Park server tab: is it on? Asked once on Wi-Fi, and again every 30 s while the tab is open
    char l[4][512];
    if (srv_asking) {
        int s = status("farstatus");
        if (!s && since - srv_at < 1200) return; // far.sh gives up after 12 s at the latest
        read_lines("far", l);
        srv_on = s <= 0 ? -2 : !strcmp(l[0], "on"); srv_asking = 0;
    } else if (wifi_status() == 1 && tab_wifi && (srv_at < 0 || since < srv_at || since - srv_at > 1800)) { far("server-status"); srv_asking = 1; srv_at = since; }
}
static void fail(const char *why) {
    if (!hosting && mode == NEAR && *to.ssid) { snprintf(gone_ssid, sizeof gone_ssid, "%s", to.ssid); gone_at = ticks; }
    close_room(); wifi("off", ""); say(why, hosting || opener ? HOW : mode >= FAR ? CODE : ROOMS); } // back to where they can try again
static void enter(void) {
    if (hosting) net_host(&net, link_send, &me_ctx, me_chr, game, (uint32_t)time(NULL) * 2654435761u), net.patient = mode == FAR;
    else net_join(&net, link_send, &me_ctx, me_chr, my_id);
    go(ROOM);
}
static void open_code(void) {
    char t[200];
    link_relay_address(relay);
    snprintf(t, sizeof t, "open %s %s %s %d", code, secret, relay, (int)getpid());
    far(t);
}
// The Park server (0147). far.sh's answer in farstatus: 1 ok, 0 not yet, -1 no internet, -2 the server is off, -3 no such room
static int far_word(void) {
    char t[16] = "";
    FILE *f = fopen(run_file("farstatus"), "r");
    if (!f) return 0;
    if (!fgets(t, sizeof t, f)) t[0] = 0;
    fclose(f);
    return !strncmp(t, "ok", 2) ? 1 : !strncmp(t, "off", 3) ? -2 : !strncmp(t, "none", 4) ? -3 : !strncmp(t, "fail", 4) ? -1 : 0;
}
static const char *const server_off = "The server is off.\nIt runs over the holidays.\nTry Direct."; // 0147
// The version is a check number, not a count: it can't say which side is newer. A Miyoo copied before the server was deployed is the newer one
static const char *const server_other = "The Park server has a different\nChristmas Park version.\nAsk Adam or Charly.";
static int use_ticket(int opened) { // far.sh's answer: (for whoever opens the room, the code,) the ticket, the server's address. 0: no sense in it
    char l[4][512];
    read_lines("far", l);
    int k = opened;
    if (opened) { if (strlen(l[0]) != 4) return 0; snprintf(code, sizeof code, "%.4s", l[0]); }
    char *colon = strrchr(l[k + 1], ':');
    if (strlen(l[k]) < 20 || !strchr(l[k], '.') || !colon) return 0;
    *colon = 0;
    uint32_t ip = inet_addr(l[k + 1]);
    if (ip == INADDR_NONE) ip = lookup(l[k + 1]); // the service gives an address, but a name works too
    if (!ip || ip == INADDR_NONE) return 0;
    link_server(ip, atoi(colon + 1), l[k], me_chr, opened ? game : -1, my_id); // the ticket goes at once, and every 2 s after that (link.c)
    return 1;
}
static void server_linking(void) { // everyone, also who opened the room, is a guest of the server (net_join)
    uint32_t version;
    if (stage == 1 && since % 10 == 5) {
        int s = far_word();
        if (!s) return;
        if (s == -2) { fail(server_off); return; }
        if (s == -3) { fail("No room has that code.\nAsk for the code again."); return; }
        if (s < 0 || !use_ticket(opener)) { fail("Couldn't reach the Park server.\nCheck the Wi-Fi and try again."); return; }
        stage = 2; srv_wait = since;
    } else if (stage == 2) {
        int w = link_welcome(&version, NULL);
        if (w < 0) { if (since - srv_wait > 600) fail("The Park server doesn't answer.\nTry again, or try Direct."); return; }
        if (version != net_version()) fail(server_other); // before joining: net.c would say it after HELLO
        else if (w == WEL_OK) enter();
        else fail(w == WEL_NO_ROOM ? "No room has that code.\nAsk for the code again." : w == WEL_FULL ? "That room is full." :
                  w == WEL_BUSY ? "The Park server is busy.\nTry again in a minute,\nor try Direct." : "The Park server didn't let\nthis Miyoo in. Try again,\nor try Direct.");
    }
}
static void linking(void) { // runs until we are in the room
    char l[4][512], t[200];
    link_tick();
    link_receive(got, hosting, busy);
    if (since > 60 * 60) { fail(hosting ? "The room couldn't be opened.\nTry again." : "Couldn't join that room.\nTry again."); return; }
    if (stage == 0 && since % 10 == 5) { // the Wi-Fi first
        int s = wifi_status();
        if (s < 0) fail(mode != NEAR ? "This Miyoo isn't on Wi-Fi.\nConnect it in Onion's Settings." : hosting ? "The room couldn't be opened.\nTry again." : "Couldn't join that room. It may\nbe closed, or stand closer.");
        if (s <= 0) return;
        if (!link_open(hosting ? PORT : 0)) { fail("The room couldn't be opened.\nTry again."); return; }
        if (mode == NEAR && !hosting) { const char *h = getenv("PARK_HOST"); link_host_is(inet_addr(h ? h : "10.76.0.1"), PORT); }
        if (mode == LAN && !hosting) link_host_is(host_ip, PORT);
        if (mode < FAR) { enter(); return; }
        if (mode == SRV) { snprintf(t, sizeof t, opener ? "server-host" : "server-join %s", code); far(t); stage = 1; return; }
        uint32_t ip = far_ip = hosting ? 0 : server_ip("stun.cloudflare.com");
        if (hosting) far("host"); else if (ip) link_ask_address(ip, 3478); else { fail("No internet here.\nCheck the Wi-Fi and try again."); return; }
        stage = 1;
    } else if (mode == SRV) server_linking();
    else if (stage == 1 && hosting && since % 10 == 5) { // Direct: a code and a relay
        int s = status("farstatus");
        if (s < 0) fail("Couldn't open the room.\nCheck the Wi-Fi and try again.");
        if (s <= 0) return;
        uint32_t ip = server_ip("turn.cloudflare.com");
        read_lines("far", l);
        snprintf(code, sizeof code, "%.4s", l[0]); snprintf(secret, sizeof secret, "%.60s", l[1]);
        link_relay(ip, 3478, l[2], l[3]);
        stage = 2;
    } else if (stage == 2 && hosting) {
        if (link_relay_state() < 0) fail("Couldn't open the room.\nCheck the Wi-Fi and try again.");
        if (link_relay_state() <= 0) return;
        open_code();
        stage = 3;
    } else if (stage == 3 && hosting && since % 10 == 5) {
        int s = status("farstatus");
        if (s < 0) fail("Couldn't open the room.\nCheck the Wi-Fi and try again.");
        if (s > 0) enter();
    } else if (stage == 1 && !hosting && link_my_address()) {
        struct in_addr a = { link_my_address() };
        snprintf(t, sizeof t, "join %s %s", code, inet_ntoa(a));
        far(t);
        stage = 2;
    } else if (stage == 2 && !hosting && since % 10 == 5) {
        int s = status("farstatus");
        if (s < 0) fail("No room has that code.\nAsk for the code again.");
        if (s <= 0) return;
        read_lines("far", l);
        char *colon = strchr(l[0], ':');
        if (!colon) { fail("No room has that code.\nAsk for the code again."); return; }
        *colon = 0;
        link_host_is(inet_addr(l[0]), atoi(colon + 1));
        enter();
    }
}
static void find_host(void) { // the room is silent (for 2 seconds already): after 10 seconds and every 40 after that, connect the Wi-Fi again. Direct, also use the code again after 2 seconds and every 7 after that: our address or the host's may have changed
    static int at, step;
    char l[4][512], t[200];
    if (!net.lost) { at = step = 0; return; }
    at = at % 2400 + 1;
    if (at == 600) { if (mode == NEAR) wifi("join", to.ssid); else wifi("lan", ""); }
    if (mode == SRV) { // the ticket goes every 2 s by itself (link.c): that is how the server learns our new address. A new ticket every 7 s, in case ours is older than its 4 hours
        if (at % 400 == 120 && step != 2) { snprintf(t, sizeof t, "server-join %s", code); far(t); step = 2; }
        else if (step == 2 && at % 10 == 5 && far_word()) { if (far_word() > 0) use_ticket(0); step = 0; }
        return;
    }
    if (mode != FAR) return;
    // not while far.sh is still busy
    if (at % 400 == 120 && far_ip && (step != 2 || status("farstatus"))) { link_ask_address(far_ip, 3478); step = 1; }
    else if (step == 1 && link_my_address()) { struct in_addr a = { link_my_address() }; snprintf(t, sizeof t, "join %s %s", code, inet_ntoa(a)); far(t); step = 2; }
    else if (step == 2 && at % 10 == 5 && status("farstatus") > 0) {
        read_lines("far", l);
        char *colon = strchr(l[0], ':');
        if (colon) { *colon = 0; link_host_is(inet_addr(l[0]), atoi(colon + 1)); }
        step = 3;
    }
}
static void keep_relay(void) { // a Direct host whose internet address changed gets a new relay address, and the same code then leads there
    static int quiet, retry;
    int guests = 0, talk = 0;
    char now[32];
    if (!hosting || mode != FAR) { quiet = retry = 0; return; }
    for (int p = 1; p < MAXP; p++) if (net.peer[p].used) { guests++; talk |= net.clock - net.peer[p].heard < 60; }
    quiet = talk ? 0 : quiet + 1;
    if (quiet % (guests ? 120 : 900) == 1) link_relay_check(); // alone in the room too: a phone network forgets who is silent for long
    if (guests && quiet % 2400 == 600) wifi("lan", "");
    if (retry) retry--;
    if (link_relay_state() <= 0 || retry) return;
    link_relay_address(now);
    if (strcmp(now, relay) || status("farstatus") < 0) { open_code(); retry = 180; }
}
static void keep_open(void) { // a host answers people who search, and lets people in who used the code
    static char told[12]; // someone who is gone must be able to choose this room again, so their place counts as free
    char now[12];
    if (!hosting || ticks % 30) return;
    int g = net.live.party_at >= 0 ? PARTY : net.live.game, n = humans(&net.live) - __builtin_popcount(net.live.gone), playing = net.live.phase != LOBBY;
    link_answer(me_chr, mode == LAN ? g : -1, n, MAXP, playing); // only 10 is full (0145): a game that is on can always be joined
    snprintf(now, sizeof now, "%02x%02x%02x%02x", n & 255, MAXP, g & 255, playing);
    if (mode == NEAR && getenv("PARK_WIFI") && (strcmp(now, told) || access(run_file("room"), F_OK))) note(run_file("room"), strcpy(told, now)); // wifi.sh shows it to people who search
    FILE *f = mode == FAR ? fopen(run_file("who"), "r") : NULL;
    char line[40];
    while (f && fgets(line, sizeof line, f)) { uint32_t ip = inet_addr(strtok(line, "\r\n") ? line : "0"); if (ip && ip != INADDR_NONE) link_permit(ip); }
    if (f) fclose(f);
}

static int my_place(void) { int i = 0; while (i < 9 && pick_order[i] != me_chr) i++; return i; }
static void cancel(void) { // to where they came from
    close_room(); wifi("off", "");
    if (hosting || opener) { go(HOW); cursor = mode; } else if (mode >= FAR) go(CODE); else scan_rooms();
}
// One button scheme on every screen (decision 0129): A OK, B back, START the menu, SELECT music, L/R tabs, Y records or top 5, X filter, d-pad move.
// Only A, B and the d-pad (63) ever reach the room; in a game L, R, X and Y too (GAME_KEYS, version 14). In menus L and R switch tabs, Y and X keep their own meanings
enum { KEY_L = BTN_L, KEY_R = BTN_R, KEY_X = BTN_X, KEY_Y = BTN_Y, KEY_START = 1024, KEY_SELECT = 2048, ALL_KEYS = 4095 };
static int settings_keys(int press, int who_ok) { // the Settings screen, in a room or not. 1: change who you are, -1: back
    int a = press & BTN_A, step = press & BTN_RIGHT ? 1 : press & BTN_LEFT ? -1 : 0, *v = NULL;
    if (press & BTN_B) { beep = SFX_BACK; return -1; }
    int rows = who_ok ? SETTING_ROWS : SET_WHO; // the grey "Change who you are" (only in the lobby) is skipped
    if (set_at >= rows) set_at = rows - 1;
    if (press & (BTN_UP | BTN_DOWN)) { set_at = (set_at + (press & BTN_UP ? rows - 1 : 1)) % rows; beep = SFX_SELECT; return 0; }
    if (set_at == SET_WHO) { if (a) beep = who_ok ? SFX_CONFIRM : SFX_MISS; return a && who_ok; }
    if (!a && !step) return 0;
    if (set_at == SET_MUSIC) set.music ^= 1;
    else if (set_at == SET_SOUND) set.sound ^= 1;
    else {
        v = set_at == SET_MUSIC_VOLUME ? &set.music_volume : &set.sound_volume;
        int to = a ? *v % LOUDEST + 1 : clampi(*v + step, 1, LOUDEST); // A: louder, and after the loudest the quietest
        if (to == *v) { beep = SFX_MISS; return 0; }
        *v = to;
    }
    settings_save();
    beep = SFX_SELECT; // with the new sound volume
    return 0;
}
static void show_top(int g, int list) { if (!(g & BESTS) && g >= PARTY && !(g & ENDLESS)) return; if (list < 0) { list = 0; scores_best(g, -1, &list); } look = g; look_list = list; beep = SFX_CONFIRM; }
static void top_keys(int press) { // a top 5 is open
    if (press & (KEY_L | KEY_R | BTN_LEFT | BTN_RIGHT)) { look_list = (look_list + (press & (KEY_L | BTN_LEFT) ? SCORE_LISTS - 1 : 1)) % SCORE_LISTS; beep = SFX_SELECT; }
    else if (press & (BTN_B | KEY_Y | KEY_START)) { look = -1; beep = SFX_BACK; }
}
static void menus(int press) {
    int a = press & BTN_A, b = press & BTN_B, up = press & BTN_UP ? 1 : 0, down = press & BTN_DOWN ? 1 : 0, was = cursor;
    if (look >= 0) { top_keys(press); return; }
    switch (where) {
    case TITLE:
        if (up | down) cursor ^= 1;
        if (a && !cursor) { next_program("single"); quit = 1; }
        else if (a) { go(known ? MENU : WHO); who_from = MENU; was = cursor = known ? 0 : my_place(); }
        break;
    case WHO:
        cursor = grid_who(cursor, press);
        if (a) {
            me_chr = pick_order[cursor]; known = 1;
            save_who();
            if (who_from == SETTINGS) { go(SETTINGS); was = cursor; } else go(MENU);
        } else if (b && who_from == SETTINGS) { go(SETTINGS); was = cursor; }
        else if (b) { go(known ? MENU : TITLE); was = cursor = known ? 2 : 1; }
        break;
    case MENU: // host, join, who are you, settings
        cursor = (cursor + down - up + 4) % 4;
        if (a && cursor == 1) open_tab(NEAR); // Nearby shows by itself
        else if (a && !cursor) { go(HOW); game = PARTY; } // the room starter only runs the connection: the game is picked at the cabinet (0145)
        else if (press & KEY_Y) { go(SCORES); was = wins = 0; beep = SFX_CONFIRM; }
        else if (a && cursor == 3) { go(SETTINGS); set_at = 0; }
        else if (a) { go(WHO); who_from = MENU; was = cursor = my_place(); }
        else if (b) { go(TITLE); was = cursor = 1; }
        break;
    case SETTINGS: { // set_at is its cursor: cursor stays 0
        int k = settings_keys(press, 1);
        if (k > 0) { go(WHO); who_from = SETTINGS; cursor = my_place(); }
        else if (k < 0) { go(MENU); cursor = 3; }
        return; // settings_keys() chose the sound
    }
    case SCORES:
    {
        int n;
        if (press & (KEY_L | KEY_R | BTN_LEFT | BTN_RIGHT)) { wins = (wins + (press & (KEY_L | BTN_LEFT) ? REC_TABS - 1 : 1)) % REC_TABS; cursor = 0; beep = SFX_SELECT; return; } // Endless, Wins, Bests (0140)
        n = record_count(wins);
        cursor = n ? (cursor + down - up + n) % n : 0;
        if (b) { go(MENU); was = cursor; }
        else if (press & (BTN_A | KEY_Y)) { if (wins != REC_WINS && n) show_top(record_game(wins, cursor), -1); return; } // Y: the top 5 everywhere else too
    }
        break;
    case HOW:
        if (since < 20) a = 0; // a double tap on the screen before: here and on CODE, A uses the Wi-Fi
        cursor = (cursor + down - up + WAYS) % WAYS;
        if (a) host_room(cursor); else if (b) { go(MENU); was = cursor = 0; }
        break;
    case ROOMS:
        tab_settled();
        link_search(since);
        link_receive(got, false, busy);
        if (since % 30 == 1) { read_rooms(); read_ssid(); }
        if (press & (KEY_L | KEY_R | BTN_LEFT | BTN_RIGHT)) { open_tab((join_tab + (press & (KEY_L | BTN_LEFT) ? WAYS - 1 : 1)) % WAYS); beep = SFX_SELECT; return; }
        was = cursor;
        cursor = room_count ? (cursor + down - up + room_count) % room_count : 0;
        if (up | down) seek = 0;
        if (a && changed && since - changed < 40) return;
        if (a && !room_count) return;
        if (a && full(&rooms[cursor])) { beep = SFX_MISS; top = since; return; } // top: when the hint started to flash
        else if (a) { to = rooms[cursor]; host_ip = to.ip; join_room(to.ip ? LAN : NEAR, to.ssid); }
        else if (b) { link_close(); wifi("off", ""); go(MENU); was = cursor = 1; }
        break;
    case CODE: // the d-pad enters it, A goes to the next number and joins on the last, B goes back
        if (since < 20) a = 0;
        tab_settled();
        if (since % 30 == 1) read_ssid();
        if (join_tab == SRV) server_status();
        if (press & (KEY_L | KEY_R)) { open_tab((join_tab + (press & KEY_L ? WAYS - 1 : 1)) % WAYS); beep = SFX_SELECT; return; }
        if (up | down) { code[cursor] = '0' + (code[cursor] - '0' + (up ? 1 : 9)) % 10; beep = SFX_SELECT; }
        if (press & (BTN_LEFT | BTN_RIGHT)) cursor = (cursor + (press & BTN_RIGHT ? 1 : 3)) % 4;
        if (a && cursor < 3) { cursor++; beep = SFX_SELECT; return; }
        if (a && wifi_status() != 1) { beep = SFX_MISS; return; } // not on Wi-Fi yet: the numbers can be entered, joining waits (0138)
        if (a && join_tab == SRV && (!srv_on || srv_asking)) { beep = SFX_MISS; return; } // the server is off, or far.sh is still asking: it would mix up the answers
        if (a) join_room(join_tab, "");
        else if (b) { link_close(); wifi("off", ""); go(MENU); was = cursor = 1; }
        break;
    case LINKING: if (b) cancel(); else linking(); break;
    case MESSAGE:
        if (!(a || b) || since < 30) return;
        if (back == ROOMS) scan_rooms(); else go(back);
        was = cursor = back == HOW ? mode : back == MENU ? !hosting && !opener : 0;
        break;
    }
    if (a) beep = SFX_CONFIRM;
    else if (b) beep = SFX_BACK;
    else if (cursor != was) beep = SFX_SELECT;
}

static int picker(void) { return net.status == NET_ON && net.seat >= 0 && net.live.phase == LOBBY && net.live.picker == net.seat + 1 && !net.live.starting; } // this Miyoo has the game cabinet open (0145)
static int boss(void) { return net.status == NET_ON && net.seat >= 0 && net.live.boss == net.seat; } // this Miyoo has the host's old powers
static int grid_open(void) { return picker() && !leaving && look < 0 && net.live.picking == 1; } // the picker picks a game
static int browsing(void) { return ui_browse >= 0 && !leaving && look < 0 && !net.lost; } // someone looks through the games, or watches the picker
static int dpad_time(int held) { // frames the d-pad has been held the same way in a menu or a room's game grid: at 24, and every 8 after that, it counts as pressed again
    static int dir, n;
    n = since > 1 && (where == ROOM ? grid_open() || browsing() : where != TITLE) && held & 15 && (held & 15) == dir ? n + 1 : 0;
    dir = held & 15;
    return n;
}
// The START menu. leaving: 1 the first page, 2 whom is it about, 3 what about them, 4 are you sure, 5 Settings (only this Miyoo's: the pause stays as it is), 6 Records.
// In a game it's always under a pause
enum { CLOSE, RESUME, TOP5, PEOPLE, PERSON, SURE, TO_SETTINGS, GAMES, RECORDS, NEW_WHO, TO_TREE, TAKE_BREAK, YES = 64, DO_GO = YES, DO_LOBBY, DO_LEAVE, DO_CPU, DO_WITHOUT, DO_REMOVE }; // from YES on it asks first
static struct { char t[44]; int act, who; } item[MAXP + 2];
static int items, person, asked, asked_who, from_page, from_cursor;
static int still; // until then A does nothing in the games: they just opened, or something else came under the cursor
static void add_item(int act, int who, const char *t) { snprintf(item[items].t, sizeof item[items].t, t, names[pick_order[net.live.seat[who].cursor]]); item[items].act = act; item[items++].who = who; }
static int hold, hold_for; // START and Continue stay down for a moment, so one lost packet doesn't matter
static void give_order(int o) { // what the boss decided: the room starter puts it in the row, anyone else sends it as a command (0145)
    if (hosting) net_order(&net, o); else { hold = BTN_CMD | o; hold_for = 12; }
}
static int map_menu(void) { const Room *r = &net.live; return net.seat >= 0 && on_map(r, net.seat); } // this Miyoo's person is on the park map
static void about(int p) { // what the boss can do about someone. On the park map the picker can only put them on a break (0148)
    const Room *r = &net.live;
    if (map_menu()) { add_item(DO_CPU, p, "Put %s on a break"); return; }
    if (!r->seat[p].stand && r->m.here[p]) add_item(DO_CPU, p, "A CPU plays for %s"); // only for who plays: someone on the map has nothing to play
    if (r->m.here[p] && (r->phase == HOWTO || in_game(r))) add_item(DO_WITHOUT, p, "Play without %s");
    if (p || r->server) add_item(DO_REMOVE, p, "Remove %s"); // never a Miyoo host's room starter: that would close the room. On the Park server seat 0 is anyone (0147)
}
static int listed(const Room *r, int p) { // in "Someone can't play?": about() has something for them. The room starter only while they play. On the park map: who walks there and isn't on a break
    if (map_menu()) return r->seat[p].on && !r->seat[p].cpu && !r->seat[p].stand && on_map(r, p);
    return r->seat[p].on && !r->seat[p].cpu && (p || r->server || (r->m.here[p] && (!r->seat[p].stand || r->phase == HOWTO || in_game(r))));
}
static int can_rest(void) { const Room *r = &net.live; return net.seat >= 0 && !net.lost && r->seat[net.seat].on && r->seat[net.seat].locked && !r->seat[net.seat].stand; } // "Take a break" (0148)
static int who_ok(void) { // "Change character": back to "Who are you?", only on the park map (not in the game that is on)
    const Room *r = &net.live;
    return net.status == NET_ON && !net.lost && net.seat >= 0 && on_map(r, net.seat) && (r->phase != LOBBY || r->timer > 30) && !r->seat[net.seat].stand && (!r->starting || r->seat[net.seat].late); // not in "starts in 3...": that would call it off (0145)
}
static void build_menu(void) {
    const Room *r = &net.live;
    int me = net.seat, others = 0, boss_ = boss(), wait = waits(r) & ~(1 << r->boss), lobby = r->phase == LOBBY, playing = in_game(r), first = wait ? __builtin_ctz(wait) : 0, map = me >= 0 && on_map(r, me);
    items = 0;
    for (int p = 0; p < MAXP; p++) others += p != me && listed(r, p); // the people "Someone can't play?" lists
    if (leaving == 4) { add_item(CLOSE, 0, "No"); add_item(SURE, 0, "Yes"); return; }
    if (leaving == 2) { for (int p = 0; p < MAXP; p++) if (p != me && listed(r, p)) add_item(PERSON, p, "%s"); if (!items) leaving = 1; else return; } // also the room starter: they may walk off too
    if (leaving == 3) { if (listed(r, person)) { about(person); return; } leaving = 1; }
    if (boss_ && playing && r->pause && r->pause != me + 1) add_item(RESUME, 0, "Continue the game"); // someone else paused it
    else add_item(CLOSE, 0, net.lost || (wait && playing && !map) ? "Keep waiting" : playing && r->pause == me + 1 ? "Keep playing" : "Back");
    if (!net.lost) {
        if (map) { int at = r->picker == me + 1; if (!at) add_item(GAMES, 0, "Games"); add_item(RECORDS, 0, "Records"); if (who_ok()) add_item(NEW_WHO, 0, "Change character"); if (!at) add_item(TO_TREE, 0, "Go to the tree"); } // the park map (0145). The picker has the games open already, and stays at the cabinet
        if (map && r->picker == me + 1 && r->phase == LOBBY && others) add_item(PEOPLE, 0, "Someone can't play?"); // the picker can put someone on a break (0148)
        if (playing && r->m.endless && !(boss_ && wait) && !map) add_item(TOP5, 0, "High scores");
        if (boss_ && wait && !playing) add_item(DO_GO, 0, "Don't wait any longer");
        if (boss_ && wait && playing) about(first);
        else if (boss_ && (playing || r->phase == RESULT || r->phase == PODIUM) && others) add_item(PEOPLE, 0, "Someone can't play?"); // only from the 3-2-1 to the podium: on the park map nobody has special powers (0145). Never about yourself
        if (boss_ && !lobby) add_item(DO_LOBBY, 0, "Back to the park");
        if (can_rest()) add_item(TAKE_BREAK, 0, "Take a break"); // 0148: a CPU plays for you until your next button
    }
    add_item(TO_SETTINGS, 0, "Settings");
    add_item(DO_LEAVE, 0, hosting && !r->server ? "Close the room" : "Leave the room"); // nobody closes a Park server room: it closes a minute after the last one left (0147)
}
static const char *question(void) {
    static char t[60];
    const char *q = asked == DO_GO ? "Go on without waiting?" : asked == DO_LOBBY ? "Stop and go to the park?" : asked == DO_LEAVE ? hosting && !net.live.server ? "This ends the room for everyone." : net.lost ? "Stop trying and leave?" : "Leave the room?" :
        asked == DO_CPU ? map_menu() ? "Put %s on a break?" : "Let a CPU play for %s?" : asked == DO_WITHOUT ? "Play without %s?" : "Remove %s from the room?";
    snprintf(t, sizeof t, q, names[pick_order[net.live.seat[asked_who].cursor]]);
    return t;
}
static void close_menu(void) { // a pause this Miyoo made goes on. Not over an order the boss just sent as a command: the room lets the game go on for it (room_step)
    if (in_game(&net.live) && net.live.pause == net.seat + 1 && !(hold_for && IS_CMD(hold) && hold != CMD_ALIVE)) { hold = BTN_GO; hold_for = 12; }
    leaving = 0;
}
static void choose_item(int act, int who) { // the room can be gone afterwards
    const Room *r = &net.live;
    if (act == SURE) {
        act = asked; who = asked_who;
        static const int orders[] = { ORDER_GO, ORDER_LOBBY, 0, ORDER_CPU, ORDER_WITHOUT, ORDER_REMOVE };
        if (act == DO_LEAVE) { close_room(); wifi("off", ""); go(MENU); cursor = !hosting && !opener; return; }
        if (act < DO_CPU || (r->seat[who].on && !r->seat[who].cpu)) give_order(orders[act - YES] | who);
        close_menu();
    } else if (act >= YES) {
        asked = act; asked_who = who;
        if (act == DO_LEAVE && !net.lost && r->phase == LOBBY && (!hosting || humans(r) < 2)) { choose_item(SURE, 0); return; }
        from_page = leaving; from_cursor = cursor; leaving = 4; cursor = 0;
    } else if (act == RESUME) { hold = BTN_GO; hold_for = 12; leaving = 0; }
    else if (act == TOP5) show_top(r->game | ENDLESS, score_list(r->size, r->bots));
    else if (act == TO_SETTINGS) { leaving = 5; set_at = 0; } // cursor stays on "Settings" for B
    else if (act == RECORDS) { leaving = 6; wins = 0; from_cursor = cursor; cursor = 0; }
    else if (act == GAMES) { leaving = 0; ui_browse_tab = TAB_ALL; ui_browse = r->seat[net.seat].wish ? r->seat[net.seat].wish - 1 : choice(r); still = ticks + 20; } // watch the picker, or look on your own
    else if (act == NEW_WHO || act == TO_TREE || act == TAKE_BREAK) { leaving = 0; hold = act == NEW_WHO ? CMD_WHO : act == TO_TREE ? CMD_TREE : CMD_BREAK; hold_for = 12; } // a break also lets a pause of theirs go on (room.c)
    else if (act == PEOPLE || act == PERSON) { leaving = act == PEOPLE ? 2 : 3; person = who; cursor = 0; }
    else if (leaving == 4) { leaving = from_page; cursor = from_cursor; }
    else close_menu();
}
static void browse(int press) { // only here: the others just see the wish
    const Room *r = &net.live;
    int list[48], here = 0, now = grid_move(ui_browse_tab, here, ui_browse, 0), wish = WISH(now);
    if (r->picker && r->picker != net.seat + 1) { // watching the picker (0145): A wishes for what their cursor is on, in the game list
        if (press & BTN_B) { ui_browse = -1; beep = SFX_BACK; }
        else if (can_take(r, net.seat)) return; // the picker pressed nothing for a minute: A is for holding, to go on for them (0148)
        else if (press & BTN_A && ticks >= still && r->picking == 1 && room_fits(r, r->pick)) { wish = r->seat[net.seat].wish == r->pick + 1 ? NO_WISH : WISH(r->pick); hold = wish; hold_for = 12; beep = wish == NO_WISH ? SFX_BACK : SFX_CONFIRM; }
        else if (press & BTN_A && ticks >= still) beep = SFX_MISS;
        return;
    }
    if (press & (KEY_L | KEY_R)) { ui_browse_tab = (ui_browse_tab + (press & KEY_L ? TABS - 1 : 1)) % TABS; ui_browse = grid_move(ui_browse_tab, here, PARTY, 0); beep = SFX_SELECT; return; } // PARTY: the first game of any tab
    if (now != ui_browse) still = ticks + 40; // too small for everyone now
    ui_browse = grid_move(ui_browse_tab, here, now, press);
    if (ui_browse != now) beep = SFX_SELECT;
    else if (press & BTN_B) { ui_browse = -1; beep = SFX_BACK; }
    else if (press & BTN_A && ticks >= still) {
        if (!grid_list(ui_browse_tab, here, list) || !room_fits(r, now)) { beep = SFX_MISS; return; } // too many people for it: no wish
        if (hold_for && hold >= BTN_WISH && !IS_CMD(hold) ? hold == wish : r->seat[net.seat].wish == now + 1) wish = NO_WISH;
        hold = wish; hold_for = 12; beep = wish == NO_WISH ? SFX_BACK : SFX_CONFIRM;
    }
}
static void in_room(int held, int press, int time) { // time: see dpad_time()
    static int opened, seen, calm, wanted = -1000; // wanted: when A was pressed at the game cabinet
    const Room *r = &net.live;
    int start = press & KEY_START, send, on = net.status == NET_ON, menu = leaving || look >= 0 || ui_browse >= 0, plays = in_game(r) && net.seat >= 0 && r->m.here[net.seat]; // plays: not someone who watches until the next game
    link_tick();
    link_receive(got, hosting, busy);
    keep_open();
    keep_relay();
    if (!on && (press & BTN_B || start)) { beep = SFX_BACK; cancel(); return; }
    if (!on) leaving = 0;
    if (seen != r->phase && !(leaving && net.lost)) { // the screen changed under a menu
        if (plays && !r->pause) leaving = 0;
        if (leaving) { leaving = 1; cursor = 0; }
        look = -1; seen = r->phase; opened = ticks;
    }
    if (!on || net.seat < 0 || !on_map(r, net.seat) || picker() || (r->phase == LOBBY && r->starting)) ui_browse = -1; // a game started, or starts in 3: they go along, and see the banner (0145)
    if (on && ui_browse < 0 && !leaving && ticks - wanted < 40 && net.seat >= 0 && r->picker && r->picker != net.seat + 1 && !r->starting && on_map(r, net.seat)) { // someone else was first at the cabinet: watch them (0145)
        ui_browse_tab = TAB_ALL; ui_browse = choice(r); still = ticks + 20; wanted = -1000; beep = SFX_SELECT; // the A did something
    }
    calm = leaving && plays && !r->pause && !net.lost ? calm + 1 : 0;
    if (calm > 20) { leaving = calm = 0; look = -1; } // the game goes on: no menu without a pause
    if (!on) {}
    else if (look >= 0) top_keys(press);
    else if (press & KEY_Y && !leaving && r->phase == LOBBY && !net.lost) {
        int g = grid_open() || (ui_browse >= 0 && r->picker && r->picking == 1) ? r->pick : ui_browse >= 0 ? ui_browse : choice(r), n = people(r);
        if (g != PARTY && g & ENDLESS) show_top(g, score_list(n, n > humans(r)));
    } else if (start && leaving) { close_menu(); beep = SFX_BACK; }
    else if (start || // also on the how-to pages (0130): only the boss's held A skips them
             (press & BTN_B && !leaving && (net.lost || (net.seat >= 0 && r->seat[net.seat].on && !r->seat[net.seat].locked)))) { // "Who are you?": B is one step back here too
        leaving = 1; cursor = 0; opened = ticks; beep = SFX_SELECT;
        if (plays && !net.lost) { hold = BTN_PAUSE; hold_for = 12; }
    } else if (leaving == 5) {
        int k = settings_keys(press, who_ok());
        if (k < 0) leaving = 1; // back on "Settings"
        else if (k > 0) { leaving = 0; hold = CMD_WHO; hold_for = 12; } // "Who are you?" again
    } else if (leaving == 6) { // Records, like on the Multi-player screen
        int n = record_count(wins);
        if (press & (KEY_L | KEY_R | BTN_LEFT | BTN_RIGHT)) { wins = (wins + (press & (KEY_L | BTN_LEFT) ? REC_TABS - 1 : 1)) % REC_TABS; cursor = 0; beep = SFX_SELECT; }
        else if (press & (BTN_UP | BTN_DOWN) && n) { cursor = (cursor + (press & BTN_UP ? n - 1 : 1)) % n; beep = SFX_SELECT; }
        else if (press & BTN_B) { leaving = 1; cursor = from_cursor; beep = SFX_BACK; }
        else if (press & (BTN_A | KEY_Y) && wins != REC_WINS && n) show_top(record_game(wins, cursor), -1);
    } else if (leaving) {
        static int was_act, was_who;
        build_menu();
        if (cursor >= items) cursor = 0;
        if (leaving != 4 && ticks - opened > 1 && (item[cursor].act != was_act || item[cursor].who != was_who)) { // the list changed: stay on the same line, or go to the first. Never choose something else by accident
            cursor = 0;
            for (int i = 0; i < items; i++) if (item[i].act == was_act && item[i].who == was_who) cursor = i;
        } else if (press & (BTN_UP | BTN_DOWN)) { cursor = (cursor + (press & BTN_UP ? items - 1 : 1)) % items; beep = SFX_SELECT; }
        else if (press & BTN_B) { beep = SFX_BACK; if (leaving == 4) { leaving = from_page; cursor = from_cursor; } else if (leaving > 1) { leaving--; cursor = 0; } else close_menu(); }
        else if (press & BTN_A) { beep = SFX_CONFIRM; choose_item(item[cursor].act, item[cursor].who); if (where != ROOM) return; }
        if (leaving && leaving != 5) { build_menu(); if (cursor >= items) cursor = 0; was_act = item[cursor].act; was_who = item[cursor].who; }
    } else if (browsing()) browse(press | (time >= 24 && time % 8 == 0 ? held & 15 : 0));
    else if (press & BTN_A && !net.lost && net.seat >= 0 && r->phase == LOBBY && !r->starting && at_cabinet(r, net.seat)) wanted = ticks; // the room decides who picks: if it isn't us, we watch
    int takes = on && !net.lost && !leaving && look < 0 && can_take(r, net.seat); // 0148: the picker or boss pressed nothing for a long time: hold A to go on for them
    ui_hold = takes ? !(held & BTN_A) ? 0 : press & BTN_A ? 1 : ui_hold + (ui_hold > 0 && ui_hold < HOLD_GO) : // takes first: on the park map the boss of the last game may be the one at the cabinet
              on && boss() && !menu && !leaving ? hold_on(r, net.seat, ui_hold, held, press) : 0;
    if (ui_hold == HOLD_GO && takes) { ui_hold = 0; hold = CMD_TAKE; hold_for = 12; beep = SFX_CONFIRM; } // the room checks it again: the same on every Miyoo
    if (ui_hold == HOLD_GO) { ui_hold = 0; give_order(ORDER_GO); beep = SFX_CONFIRM; } // the filled bar is enough: no "are you sure" (0134). The A stays down, but only a new press counts on the next screen
    static int swallow; // a button that closed this menu doesn't count until it's let go
    if (menu || leaving || look >= 0 || ui_browse >= 0 || start || (hold_for && hold == CMD_TAKE)) swallow = GAME_KEYS; // also the A that went on for someone (0148)
    else if (r->thaw && r->thaw < 68) swallow = 0; // in the 3-2-1 the room must know what is really down: it takes care of surprises itself, see thaw(). Not sooner: "Back to the park" may still be on its way
    swallow &= held;
    send = leaving || look >= 0 || ui_browse >= 0 ? 0 : held & (in_game(r) ? GAME_KEYS : 63) & ~swallow; // L, R, X and Y reach the games, never the menus
    if (time > 20 && time % 8 > 4) send &= ~15; // let go for 3 frames, so the room sees a new press at 24, 32, ...
    if ((grid_open() || (picker() && !leaving && r->picking == 2)) && look < 0 && held & (KEY_L | KEY_R)) send = BTN_TAB | (held & KEY_L ? BTN_LEFT : BTN_RIGHT);
    static int alive_at = -1000; // 0148: a button in a menu, the records or a top 5 never reaches the room, but it is someone busy with their Miyoo: tell the room, at most every
    if (on && net.seat >= 0 && press && !hold_for && (menu || leaving || look >= 0 || ui_browse >= 0) && ticks - alive_at > 300) { alive_at = ticks; hold = CMD_ALIVE; hold_for = 12; } // 5 s, so a boss or picker in Settings is never "pressed nothing" (can_take())
    if (hold_for) { hold_for--; send = hold; }
    if (hosting && on && net.base.kick > 1 && net.base.kick <= MAXP && net.peer[net.base.kick - 1].used) net_order(&net, ORDER_REMOVE | (net.base.kick - 1)); // the boss removed someone: only the room starter can (0145)
    int joined = net.seat >= 0;
    net_tick(&net, send);
    if (!hosting && on) find_host();
    if (net.status == NET_ON && joined && net.base.phase == RESULT && net.base.m.here[net.seat] && scores_add(&net.base, net.seat) >= 0) beep = SFX_RECORD; // base: certain, not a guess. The fanfare: a new top 5 run on this Miyoo
    if (net.status == NET_ON && joined && net.base.phase == PODIUM) scores_party(&net.base, net.seat); // Party Mode's winner (0140)
    const char *why = net.status == NET_CLOSED ? "The room was closed." : net.status == NET_OUT ? "You were taken\nout of the room." : net.status == NET_LOST ? "Couldn't join that room.\nIs it still open?" :
        net.status == NET_FULL ? "That room is full." : net.status == NET_OLD ? "The other Miyoo has a different\nChristmas Park. Both need the\nnewest version." : NULL;
    if (why) { fail(why); if (joined) back = MENU; }
}

static void lines(int cy, const char *t, int ink) {
    char part[80];
    while (*t) { int n = strcspn(t, "\n"); snprintf(part, sizeof part, "%.*s", n, t); text(120, cy, part, ink); cy += 18; t += n + (t[n] == '\n'); }
}
static const char *dots(const char *t) { static char s[60]; snprintf(s, sizeof s, "%.56s%.*s", t, ticks / 30 % 4, "..."); return s; }

static void house(int cx, int cy) { // 32x28
    for (int i = 0; i < 12; i++) rect(cx - 4 - i, cy - 14 + i, 9 + 2 * i, 1, i < 4 ? 0xFFFF : RGB(200, 40, 56));
    rect(cx - 12, cy - 2, 25, 16, RGB(176, 112, 64)); rect(cx - 9, cy + 1, 6, 6, RGB(255, 224, 112)); rect(cx + 4, cy + 1, 6, 6, RGB(255, 224, 112)); rect(cx - 2, cy + 5, 5, 9, RGB(88, 48, 24));
}
static void waves(int cx, int cy) { for (int i = 0; i < 3; i++) { int w = 8 + i * 8 + ticks / 6 % 8; ellipse(cx, cy, w, w / 3, RGB(88, 144, 232)); } }
static void globe(int cx, int cy) {
    disc(cx, cy, 15, 15, RGB(32, 72, 160)); disc(cx, cy, 14, 14, RGB(72, 144, 240));
    disc(cx - 5, cy - 5, 6, 4, RGB(56, 176, 80)); disc(cx - 3, cy + 5, 3, 5, RGB(56, 176, 80)); disc(cx + 8, cy + 1, 4, 6, RGB(56, 176, 80)); rect(cx - 5, cy - 14, 11, 2, 0xFFFF);
}
static void server_box(int cx, int cy) { // the Park server: a small rack with blinking lights, and the code service's cloud above it. 26x28
    rect(cx - 10, cy - 8, 21, 22, RGB(56, 64, 88));
    for (int i = 0; i < 3; i++) {
        rect(cx - 8, cy - 6 + i * 7, 17, 5, RGB(96, 104, 136));
        rect(cx + 4, cy - 5 + i * 7, 2, 2, (ticks / 15 + i) % 3 ? RGB(64, 216, 96) : RGB(248, 200, 32));
    }
    disc(cx - 4, cy - 12, 5, 3, 0xFFFF); disc(cx + 3, cy - 12, 6, 4, 0xFFFF);
}
static void panel(const char *title) { ui_page(title, ticks); box(16, 32, 208, 112); ui_face(me_chr, 104, 44); }
static void connecting(void) {
    panel("Multi-player");
    char t[60];
    snprintf(t, sizeof t, "Joining %s's room", names[to.chr]);
    text(120, 102, dots(hosting || (opener && net.status != NET_ON && !net.later) ? "Opening your room" : net.later ? "Joining after this game" : mode >= FAR ? "Looking for that room" : t), RED); // 0148: a full room with a game on
    text(120, 120, net.later ? "A CPU makes room for you then" : "This takes a few seconds", DARK);
    ui_hint("B: Cancel");
}

static void bad_signal(void) { // during a game: only who has a bad connection, me first. It stays 2 seconds, so it doesn't flicker
    static int who, until;
    const Room *r = &net.live;
    for (int i = 0, me = net.seat; i < MAXP; i++) {
        int p = i ? i - 1 < me ? i - 1 : i : me;
        if ((p > 0 || r->server) && r->seat[p].on && !r->seat[p].cpu && r->m.here[p] && (net.bars >> p * 2 & 3) < 2) { who = p; until = ticks + 120; break; } // a Miyoo host has no bars of its own
    }
    if (ticks >= until || until - ticks > 120 || !r->seat[who].on) return;
    const char *name = who == net.seat ? "You" : names[r->m.who[who]];
    int small = r->phase == COUNT || r->m.tick < 240; // the 3-2-1 and the first seconds: games show their banners ("You are blue: go left!") here, so only the bars
    int w = small ? 16 : text_width(name) + 18, news = news_width(r), y = news && 120 + news / 2 >= 236 - w ? 33 : 17; // under the news line when they would touch
    rect(238 - w, y, w, 13, RGB(16, 24, 72)); if (!small) text_at(240 - w, y + 7, name, WHITE); ui_signal(226, y + 2, net.bars >> who * 2 & 3);
}
static void volume_bars(int x, int cy, int level, int on) { // 5 steps, growing
    for (int i = 0; i < LOUDEST; i++) {
        int h = 4 + i * 2;
        rect(x + i * 9, cy + 6 - h, 7, h, RGB(56, 48, 64));
        rect(x + i * 9 + 1, cy + 7 - h, 5, h - 2, i >= level ? RGB(208, 200, 184) : on ? RGB(24, 144, 64) : RGB(144, 152, 168));
    }
}
static void draw_settings(int who_ok, int chr) { // the same in a room and outside. chr: who you are now
    static const char *const label[SETTING_ROWS] = { "Music", "Sound effects", "Music volume", "Sound volume", "Change who you are" };
    char t[40];
    ui_page("Settings", ticks);
    box(4, 18, 232, 144);
    for (int i = 0; i < SETTING_ROWS; i++) {
        int y = 24 + i * 27, cy = y + 13, on = i == set_at, dim = i == SET_WHO && !who_ok;
        if (on) { rect(8, y, 224, 26, RGB(255, 228, 136)); text(16 + (ticks / 20 & 1), cy, ">", RED); }
        text_at(26, cy, label[i], dim ? GREY : on ? RED : DARK);
        if (i <= SET_SOUND) { int v = i ? set.sound : set.music; ui_tag(196, cy, v ? "On" : "Off", v ? RGB(24, 144, 64) : RGB(112, 120, 136)); }
        else if (i < SET_WHO) {
            int v = i == SET_MUSIC_VOLUME ? set.music_volume : set.sound_volume, ok = i == SET_MUSIC_VOLUME ? set.music : set.sound;
            volume_bars(170, cy, v, ok);
            if (on) { text(161, cy, "<", v > 1 ? RED : GREY); text(222, cy, ">", v < LOUDEST ? RED : GREY); }
        } else if (who_ok) { sprite(&art_mini[chr], MINI_DOWN, 222 - text_width(names[chr]) - 10, cy - 1, 0); text_at(224 - text_width(names[chr]), cy, names[chr], DARK); }
        else text_at(224 - text_width("In the park"), cy, "In the park", GREY);
    }
    snprintf(t, sizeof t, "%s", set_at <= SET_SOUND ? "A: Change  B: Back  SELECT: Music" : set_at < SET_WHO ? "A: Louder  B: Back  Left/Right: Volume" : who_ok ? "A: Choose  B: Back" : "B: Back");
    ui_hint(t);
}
static void music_note(void) { // SELECT: a small tag, like single player's "Music On". In the hint line left of the hints, or else at the top right:
    if (ticks >= toast || toast - ticks > 75) return;          // never over a menu's text (at 150 it hid the end of "Music, sounds, who you are")
    const char *t = set.music ? "} On" : "} Off"; // } is the font's note
    int w = text_width(t) + 10, x = 2, y = 166;
    if (!ui_hint_wide || 120 - ui_hint_wide / 2 - 4 < x + w) x = 238 - w, y = 2;
    rect(x, y, w, 13, RGB(248, 200, 32)); rect(x + 1, y + 1, w - 2, 11, RGB(16, 24, 72));
    text_at(x + 5, y + 7, t, WHITE);
}
static void draw_screen(void);
static void draw(void) { ui_hint_wide = 0; draw_screen(); music_note(); }
static void join_tabs(void) { // Join's four tabs, L and R (0147: "Far away" is "Direct" now, and "Park server" is new)
    static const char *const tabs[WAYS] = { "Nearby", "Home Wi-Fi", "Direct", "Park server" };
    static const uint16_t color[WAYS] = { RGB(48, 144, 88), RGB(48, 88, 200), RGB(96, 72, 160), RGB(184, 48, 64) };
    ui_page("", ticks);
    ui_tabs(tabs, color, WAYS, join_tab);
}
static const char *wifi_line(const char *on, int w) { // "On Wi-Fi: URHome", or how far it got
    static char t[80];
    if (!getenv("PARK_WIFI") && !wifi_name[0]) return "";
    // the name only once it is really on it
    if (wifi_name[0] && wifi_status() == 1) { int k = snprintf(t, sizeof t, "%s", on); snprintf(t + k, sizeof t - k, "%s", fit_width(wifi_name, w - text_width(on))); return t; }
    return wifi_status() < 0 ? "This Miyoo isn't on Wi-Fi" : dots("Getting on Wi-Fi");
}
static void draw_screen(void) {
    char t[80];
    if (look >= 0) { ui_scores(look, look_list, ticks); return; }
    switch (where) {
    case TITLE:
        backdrop(&art_title, 0, 0);
        for (int n = 0; n < 10; n++) { // the family, half on each side of the tree. The ones in front last
            int i = n < 6 ? n / 3 * 5 + n % 3 * 2 : (n - 6) / 2 * 5 + n % 2 * 2 + 1, k = i % 5, x = i < 5 ? 14 + k * 15 : 226 - k * 15;
            sprite(&art_people[pick_order[i]], i == ticks / 90 % 10 ? MAN_CHEER : MAN_DOWN, x, 112 + k % 2 * 10, 0);
        }
        snow(ticks);
        sprite(&art_logo, 0, 120, 26, 0);
        box(64, 134, 112, 40);
        text(124, 147, "Single-player", cursor ? DARK : RED); text(124, 161, "Multi-player", cursor ? RED : DARK);
        text(76 + (ticks / 20 & 1), cursor ? 161 : 147, ">", RED);
        break;
    case WHO: ui_who(cursor, 0, ticks); ui_hint("A: That's me!  B: Back"); break;
    case MENU: {
        static const char *const what[4][2] = { { "Open a room", "The others join you there" }, { "Join a room", "Find a room, or enter a code" }, { NULL, "Not you? Change it here" }, { "Settings", "Music, sounds, who you are" } };
        ui_page("Multi-player", ticks);
        for (int i = 0; i < 4; i++) { // 4 short cards
            int y = 19 + i * 36, hop = i == cursor ? ticks / 16 & 1 : 0;
            ui_card_short(y, i == cursor);
            snprintf(t, sizeof t, "You are %s", names[me_chr]);
            text_at(64, y + 11, i != 2 ? what[i][0] : t, RED); text_at(64, y + 23, what[i][1], DARK);
            if (i == 0) { house(34, y + 17); sprite(&art_mini[me_chr], MINI_CHEER, 34, y + 23 - hop, 0); }
            if (i == 1) for (int n = 0, k = 0; n < 3; n++, k = n == 1 ? 2 : 1) sprite(&art_mini[pick_order[(my_place() + 1 + k) % 10]], MINI_SIDE + (i == cursor ? walk_frame(ticks) : 0), 20 + k * 14, y + 14 + k % 2 * 4, 0);
            if (i == 2) { ellipse(34, y + 24, 9, 3, RGB(176, 184, 200)); sprite(&art_mini[me_chr], MINI_DOWN, 34, y + 16 - hop, 0); } // normal size: double would touch the short card's edges (Adam: never cut off)
            if (i == 3) text_big(34, y + 20 - hop, "}", i == cursor ? RED : DARK, 2); // the font's note
        }
        ui_hint("A: Choose  B: Back  Y: Records"); // SELECT: Music doesn't fit: Settings says it
        break;
    }
    case SETTINGS: draw_settings(1, me_chr); break;
    case SCORES: ui_records(wins, cursor, me_chr, ticks); break;
    case HOW: { // four short cards (0147), the same one-line explanations as Join's tabs, shorter
        static const char *const what[WAYS][2] = { { "Nearby", "Miyoos talk, no internet" }, { "Home Wi-Fi", "Everyone on the same Wi-Fi" }, { "Direct, by code", "You need good internet" }, { "Park server, by code", "For different houses" } };
        ui_page("Where is everyone?", ticks);
        for (int i = 0; i < WAYS; i++) {
            int y = 19 + i * 36;
            ui_card_short(y, i == cursor);
            for (int k = 0; k < 2; k++) text_at(50, y + 11 + k * 12, what[i][k], k ? DARK : RED);
            if (i == 0) { sprite(&art_mini[me_chr], MINI_SIDE, 18, y + 20, 0); sprite(&art_mini[(me_chr + 1) % 10], MINI_SIDE, 33, y + 20, 1); }
            if (i == 1) { house(26, y + 18); ellipse(26, y + 3, 15, 2, RGB(88, 144, 232)); }
            if (i == 2) globe(26, y + 16);
            if (i == 3) server_box(26, y + 16);
        }
        ui_hint("A: Open the room  B: Back");
        break;
    }
    case CODE: { // Direct and Park server: the 4 numbers, and one line on what the tab is (0147)
        int srv = join_tab == SRV, off = srv && !srv_on;
        join_tabs();
        text(120, 27, srv ? "By code, through our server" : "By code, straight to the host's Miyoo", WHITE);
        for (int i = 0; i < 4; i++) {
            char one[2] = { code[i], 0 };
            int x = 24 + i * 50, hop = ticks / 20 & 1;
            box(x, 52, 40, 48);
            if (i == cursor) { rect(x + 4, 56, 32, 40, RGB(255, 236, 168)); ui_arrow(x + 20, 41 - hop, 1, RGB(248, 200, 32)); ui_arrow(x + 20, 110 + hop, 0, RGB(248, 200, 32)); }
            text_big(x + 21, 78, one, i == cursor ? RED : DARK, 2);
        }
        if (off) { text(120, 120, "The server is off. It runs over", YELLOW); text(120, 132, "the holidays. Try Direct.", YELLOW); } // 0147
        else if (srv && srv_asking) { text(120, 120, dots("Checking the Park server"), WHITE); text(120, 132, "Ask them for the 4 numbers", WHITE); }
        else if (srv && srv_on == -2) { text(120, 120, "Couldn't check the Park server.", YELLOW); text(120, 132, "Check the Wi-Fi, or try Direct.", YELLOW); } // far.sh got no answer: A still tries
        else { text(120, 120, srv ? "Best for people in different houses" : "The host needs good internet", WHITE); text(120, 132, "Ask them for the 4 numbers", WHITE); } // "the host": the one who opened it
        text(120, 145, "Up/Down: Change the number", YELLOW);
        text(120, 157, wifi_line("On Wi-Fi: ", 224), wifi_status() < 0 && !wifi_name[0] ? RED : WHITE);
        ui_hint(cursor < 3 ? "A: Next  B: Back  L/R: Tabs" : wifi_status() != 1 ? "Wait for Wi-Fi  B: Back  L/R: Tabs" : off ? "B: Back  L/R: Tabs" :
                srv && (srv_on < 0 || srv_asking) && getenv("PARK_WIFI") ? "Asking the server  B: Back" : "A: Join  B: Back  L/R: Tabs");
        break;
    }
    case ROOMS: { // two rooms at a time, under the tabs and a line that says where it looks
        int from = cursor > 0 ? cursor - 1 : 0;
        if (from > room_count - 2) from = room_count > 2 ? room_count - 2 : 0;
        join_tabs();
        int lan = join_tab == LAN, off = lan && wifi_status() < 0 && !wifi_name[0];
        text(120, 26, lan ? wifi_line("Everyone on the same Wi-Fi: ", 232) : "Miyoos talk to each other, no internet", off ? RED : WHITE); // what the tab is (0147), and Home Wi-Fi's name (0138)
        for (int i = from, y = 35; i < room_count && i < from + 2; i++, y += 49) {
            const struct Listed *r = &rooms[i];
            ui_card(y, i == cursor);
            ui_face(r->chr, 12, y + 4);
            snprintf(t, sizeof t, "%s's room", names[r->chr]); text_at(50, y + 12, t, RED);
            text_at(50, y + 25, "Christmas Park", DARK); // every room is the park (0145): the picture shows the game that is on

            snprintf(t, sizeof t, "%d of %d people", r->people, r->max); if (r->people >= 0) text_at(50, y + 38, t, DARK);
            if (r->playing && r->game >= 0) ui_picture(r->game, 180, y + 5, 1, i == cursor ? ticks : 0); else ui_park_picture(180, y + 5);
            int state = full(r) ? 2 : r->playing ? 1 : 0;
            static const char *const label[3] = { "JOIN!", "PLAYING", "FULL" };
            static const uint16_t color[3] = { RGB(24, 144, 64), RGB(208, 136, 0), RGB(112, 120, 136) };
            rect(179, y + 31, 50, 13, color[state]); text(204, y + 38, label[state], WHITE);
        }
        if (!room_count) {
            box(4, 35, 232, 96);
            waves(120, 61); sprite(&art_people[me_chr], walk_frame(ticks), 120, 71, 0);
            if (off) { text(120, 101, "Connect it to Wi-Fi", RED); text(120, 116, "in Onion's Settings", DARK); }
            else if (lan && wifi_status() != 1) { text(120, 101, dots("Getting on Wi-Fi"), RED); text(120, 116, "Then it looks for rooms", DARK); }
            else { text(120, 101, dots("Looking for rooms"), RED); text(120, 116, "Ask someone to press \"Open a room\"", DARK); }
            if (lan && !off && wifi_name[0] && since > 600) { text(120, 141, "No rooms? Both need this Wi-Fi.", YELLOW); text(120, 155, "Some Wi-Fi blocks it: try Nearby", YELLOW); } // school or hotel Wi-Fi keeps devices apart
        }
        ui_hint(!room_count ? "B: Back  L/R: Tabs" : full(&rooms[cursor]) ? top && since - top < 120 ? "Sorry, that room is full!" : "This room is full  B: Back  L/R: Tabs" :
                rooms[cursor].playing ? "A: Join, play next  B: Back  L/R: Tabs" : "A: Join  B: Back  L/R: Tabs");
        if (from) ui_arrow(232, 31, 1, 0xFFFF);
        if (from + 2 < room_count) ui_arrow(232, 136, 0, 0xFFFF);
        break;
    }
    case LINKING: connecting(); break;
    case MESSAGE: panel("Multi-player"); lines(104 - (strchr(message, '\n') ? 9 : 0), message, DARK); sprite(&art_fx, 2, 136, 46, 0); ui_hint("A: OK"); break;
    case ROOM:
        if (net.status != NET_ON) { connecting(); break; }
        extern const char *ui_code, *ui_wifi;
        ui_code = mode >= FAR ? code : NULL; // the lobby shows it
        if (since % 60 == 1 && mode != NEAR) read_ssid();
        ui_wifi = mode != NEAR && wifi_name[0] ? wifi_name : NULL; // and the Wi-Fi it is on (0138)
        ui_bars = net.bars;
        room_draw(&net.live, net.seat);
        if (net.live.phase == COUNT || net.live.phase == PLAY) if (!(net.live.wait | net.live.pause)) bad_signal();
        if (net.lost) {
            shade(0, 0, GW, GH, RGB(16, 24, 72), 16);
            box(16, 56, 208, 56);
            text(120, 76, dots("Waiting for the room"), RED); text(120, 92, "This Miyoo keeps trying", DARK);
            ui_hint("START: Menu");
        }
        if (leaving == 5) draw_settings(who_ok(), net.seat >= 0 ? pick_order[net.live.seat[net.seat].cursor] : me_chr);
        else if (leaving == 6) ui_records(wins, cursor, net.seat >= 0 ? pick_order[net.live.seat[net.seat].cursor] : me_chr, ticks);
        else if (leaving) {
            build_menu();
            int tall = (items * 16 + 39) / 8 * 8, y = 84 - tall / 2;
            shade(0, 0, GW, GH, RGB(16, 24, 72), 24);
            box(16, y, 208, tall);
            snprintf(t, sizeof t, leaving == 2 ? "Who can't play?" : leaving == 3 ? "%s" : mode >= FAR ? "Room code: %s" : "Menu", leaving == 3 ? names[pick_order[net.live.seat[person].cursor]] : code);
            text(120, y + 14, leaving == 4 ? question() : t, RED);
            y += 34;
            for (int i = 0; i < items; i++, y += 16) {
                if (i == cursor) { rect(24, y - 8, 192, 16, RGB(255, 228, 136)); text(34 + (ticks / 20 & 1), y, ">", RED); }
                text(120, y, item[i].t, i == cursor ? RED : DARK);
            }
            ui_hint("A: Choose  B: Back");
        }
        break;
    }
}

// ---- sound. What is playing is kept outside the room, so a replay never cuts a sound short.
static void play_sound(void) {
    enum { VOICES = 24 }; // more than the Match's 16 sounds: a sound still in the Match must stay known here, or it plays again
    static struct { int id, tick, at, room; } voices[VOICES];
    static int next, song, song_at;
    static int16_t out[PER_FRAME * 2];
    const Room *r = &net.live;
    int on = where == ROOM && net.status == NET_ON, now = r->frame, want = on ? room_song(r) : SONG_MAP;
    for (int i = 0; on && i < 16; i++) {
        const Noise *n = &r->m.noise[i];
        if (n->id <= 0 || n->id >= SFX_COUNT || (n->who != EVERYONE && n->who != net.seat) || now - n->tick > 12 || now < n->tick) continue;
        bool known = false; // a replay can move a sound by a few frames: don't play it twice
        for (int v = 0; v < VOICES; v++) known |= voices[v].room && voices[v].id == n->id && abs(voices[v].tick - n->tick) <= 5;
        if (known) continue;
        voices[next].id = n->id; voices[next].tick = n->tick; voices[next].at = 0; voices[next].room = 1;
        next = (next + 1) % VOICES;
    }
    if (beep) { voices[next].id = beep; voices[next].at = voices[next].room = 0; next = (next + 1) % VOICES; beep = 0; }
    if (want != song) { song = want; song_at = 0; }
    int loud = set.music ? 100 * set.music_volume / LOUDEST : 0, fx = set.sound ? 140 * set.sound_volume / LOUDEST : 0; // Settings: only this Miyoo. The song goes on quietly, so it doesn't start over
    int active = 0; // several loud sounds at once would clip and crunch: together they are turned down a little. One sound alone stays as loud as ever
    for (int k = 0; k < VOICES; k++) active += voices[k].at < sounds[voices[k].id].length;
    for (int i = 0; i < PER_FRAME / 2; i++) {
        int v = song ? songs[song].data[song_at] * loud : 0, e = 0;
        if (song && ++song_at >= songs[song].length) song_at = 0;
        for (int k = 0; k < VOICES; k++) if (voices[k].at < sounds[voices[k].id].length) e += sounds[voices[k].id].data[voices[k].at++] * fx;
        v += active >= 2 ? e * 3 / (2 + active) : e;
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
    int by = how ? *how == 'l' ? LAN : *how == 'f' ? FAR : *how == 's' ? SRV : NEAR : NEAR;
    if (!done && where == TITLE && ticks > 60) {
        if (*a == 'h') { done = 1; game = g ? atoi(g) : 0; host_room(by); }
        else if (by >= FAR) { char l[4][512]; if (ticks % 30 == 0) { read_lines("code", l); if (strlen(l[0]) == 4) { done = 1; strcpy(code, l[0]); join_room(by, ""); } } }
        else { done = 1; open_tab(by); }
    }
    if (where == ROOMS && since > 120) for (int i = 0; i < room_count; i++) if ((by == LAN) == (rooms[i].ip != 0)) { struct Listed r = rooms[i]; host_ip = r.ip; join_room(by, r.ssid); break; }
    if (where != ROOM || net.lost || !getenv("PARK_BOT")) return held; // lost: the bot would leave
    static unsigned dice = 7;
    if (ticks % 12 == 0) dice = dice * 1103515245u + 12345u + me_chr + hosting;
    int mine = net.live.picker == net.seat + 1; // the bot has the cabinet open
    if (mine && getenv("PARK_CPUS") && net.live.phase == LOBBY && humans(&net.live) > 1 && net.live.picking != 1) { // PARK_CPUS: fill the room with CPUs first
        int more = people(&net.live) < lobby_size(net.live.game), at = net.live.pick, used = 0;
        for (int p = 0; p < MAXP; p++) used |= net.live.seat[p].on && net.live.seat[p].locked && net.live.seat[p].cursor == at;
        if (more || net.live.picking) return ticks % 16 > 7 ? 0 : !net.live.picking ? BTN_UP : !more ? BTN_B : !used ? BTN_A : at == 9 ? BTN_UP : BTN_RIGHT;
    }
    if (mine && net.live.phase == LOBBY && net.live.picking) { // PARK_ALL: the next game every time
        return ticks % 16 > 7 ? 0 : getenv("PARK_ALL") && net.live.pick == choice(&net.live) ? BTN_RIGHT : BTN_A;
    }
    int starter = hosting || (net.live.server && net.seat == 0); // on the Park server the first one in (0147)
    return net.live.phase == LOBBY ? (ticks % 64 < 8 && (starter ? people(&net.live) > 1 : !net.live.seat[net.seat < 0 ? 0 : net.seat].locked) ? starter && ticks % 64 < 4 && !mine ? BTN_UP : BTN_A : 0) : net.live.phase == PLAY ? dice >> 16 & GAME_KEYS : ticks % 64 < 8 ? BTN_A : 0; // the room starter faces down at first (0148): Up turns to the cabinet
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

// On-device tests (PARK_TEST, never on a gift card): /tmp/park/press holds key words ("r r a") that are pressed one after another,
// /tmp/park/shot asks for a picture of the screen (shot.ppm), and /tmp/park/state says where the menus and the Wi-Fi are
static int test_keys(void) {
    static char queue[256]; static int at, gap; // each key word is pressed for one frame, 12 frames apart
    if (!getenv("PARK_TEST")) return 0;
    if (ticks % 10 == 0) {
        FILE *f = fopen(run_file("press"), "r");
        if (f) { size_t n = fread(queue, 1, sizeof queue - 1, f); queue[n] = 0; fclose(f); unlink(run_file("press")); at = 0; }
        if ((f = fopen(run_file("shot"), "r"))) {
            fclose(f); unlink(run_file("shot"));
            FILE *o = fopen(run_file("shot.ppm"), "wb");
            if (o) { fprintf(o, "P6 %d %d 255\n", GW, GH); for (int i = 0; i < GW * GH; i++) { int c = small[i]; fputc((c >> 11) << 3, o); fputc((c >> 5 & 63) << 2, o); fputc((c & 31) << 3, o); } fclose(o); }
        }
    }
    static int last_where = -1, last_tab = -1, last_key, shots;
    if (shots < 400 && (where != last_where || join_tab != last_tab || last_key || ticks % 180 == 0)) { // by itself too: in a Nearby room nobody can ask
        char path[80];
        snprintf(path, sizeof path, "%s/%03d.ppm", run_file("shots"), shots++);
        FILE *o = fopen(path, "wb");
        if (o) { fprintf(o, "P6 %d %d 255\n", GW, GH); for (int i = 0; i < GW * GH; i++) { int c = small[i]; fputc((c >> 11) << 3, o); fputc((c >> 5 & 63) << 2, o); fputc((c & 31) << 3, o); } fclose(o); }
        FILE *f = fopen(run_file("shots.txt"), "a");
        if (f) { fprintf(f, "%03d t%d %ld where %d tab %d mode %d host %d wifi %d name %s rooms %d net %d seat %d phase %d\n", shots - 1, ticks, (long)time(NULL), where, join_tab, mode, hosting, wifi_status(), wifi_name, room_count, net.status, net.seat, (int)net.live.phase); fclose(f); }
        last_where = where; last_tab = join_tab; last_key = 0;
    }
    if (ticks % 30 == 0) {
        FILE *f = fopen(run_file("state"), "w");
        if (f) { fprintf(f, "where %d tab %d mode %d hosting %d wifi %d name %s rooms %d net %d seat %d phase %d since %d\n", where, join_tab, mode, hosting, wifi_status(), wifi_name, room_count, net.status, net.seat, (int)net.live.phase, since); fclose(f); }
    }
    static const char *const names_[] = { "left", "right", "up", "down", "a", "b", "start", "l", "r", "select", "y", "x" };
    static const int bits[] = { BTN_LEFT, BTN_RIGHT, BTN_UP, BTN_DOWN, BTN_A, BTN_B, KEY_START, KEY_L, KEY_R, KEY_SELECT, KEY_Y, KEY_X };
    if (gap) { gap--; return 0; }
    while (queue[at] == ' ' || queue[at] == '\n') at++;
    if (!queue[at]) return 0;
    int n = strcspn(queue + at, " \n"), key = 0;
    for (int k = 0; k < 12; k++) if ((int)strlen(names_[k]) == n && !strncmp(queue + at, names_[k], n)) key = bits[k];
    if (queue[at] == 'w' && queue[at + 1] >= '0' && queue[at + 1] <= '9') gap = atoi(queue + at + 1) * 60; // w5: wait 5 seconds
    at += n; gap += 12;
    last_key = key;
    return key;
}
void retro_run(void) {
    static const uint16_t keys[][2] = { { RETRO_DEVICE_ID_JOYPAD_LEFT, BTN_LEFT }, { RETRO_DEVICE_ID_JOYPAD_RIGHT, BTN_RIGHT }, { RETRO_DEVICE_ID_JOYPAD_UP, BTN_UP },
        { RETRO_DEVICE_ID_JOYPAD_DOWN, BTN_DOWN }, { RETRO_DEVICE_ID_JOYPAD_A, BTN_A }, { RETRO_DEVICE_ID_JOYPAD_B, BTN_B }, { RETRO_DEVICE_ID_JOYPAD_START, KEY_START },
        { RETRO_DEVICE_ID_JOYPAD_L, KEY_L }, { RETRO_DEVICE_ID_JOYPAD_R, KEY_R }, { RETRO_DEVICE_ID_JOYPAD_SELECT, KEY_SELECT }, { RETRO_DEVICE_ID_JOYPAD_Y, KEY_Y },
        { RETRO_DEVICE_ID_JOYPAD_X, KEY_X } };
    static int last = ALL_KEYS;
    int held = 0;
    poll_input();
    for (int k = 0; k < (int)(sizeof keys / sizeof *keys); k++) if (input(0, RETRO_DEVICE_JOYPAD, 0, keys[k][0])) held |= keys[k][1];
    held = automatic(held) | test_keys();
    int press = held & ~last;
    last = held;
    ticks++; since++;
    if (press & KEY_SELECT) music_key(); // anywhere, and nothing else
    press &= ~KEY_SELECT;
    int time = dpad_time(held);
    if (time >= 24 && time % 8 == 0 && where != ROOM) press |= held & 15;
    if (where == ROOM) in_room(held & GAME_KEYS, press, time);
    else menus(press & KEY_START && where == TITLE ? BTN_A : press & ~KEY_START);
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
    if (f) { if (fscanf(f, "%d", &me_chr) != 1 || me_chr < 0 || me_chr > 9) me_chr = 0; else known = 1; if (fscanf(f, "%u", &my_id) != 1) my_id = 0; fclose(f); }
    if (!my_id) { // the first time
        if ((f = fopen("/dev/urandom", "rb"))) { if (fread(&my_id, 4, 1, f) != 1) my_id = 0; fclose(f); }
        my_id ^= (uint32_t)time(NULL) | 1;
        if (known) save_who();
    }
    char scores[300];
    snprintf(scores, sizeof scores, "%s.scores", save_path()); // next to who.txt
    scores_load(scores);
    settings_load();
    const char *w = getenv("PARK_WHO");
    if (w) me_chr = atoi(w) % 10;
    mkdir(run_file(""), 0777);
    unlink(run_file("stats"));
    next_program("menu");
    const char *start = getenv("PARK_START"); // "menu": they came from the GBA game's Settings
    if (start && *start) { go(known ? MENU : WHO); if (!known) cursor = my_place(); }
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
