// The Park server (decision 0147): hosts Christmas Park rooms in a data centre, so nobody's home Wi-Fi sits in the middle.
// Each room is the same net.c host a Miyoo runs, with room.c and the games, but without a screen, sound or a person of its own
// (net_host_server: it has no seat, all 10 seats are for people). Whoever comes first gets seat 0. Nobody can close a room: everyone
// just leaves, and the server closes it EMPTY_SECONDS after the last packet.
// One UDP port, many rooms at once, one room per 4-digit code from the room code service (../relay/worker.js).
//
// Packets (all little-endian, like the Miyoos):
//   TICKET  client -> server, 92 bytes: magic "XCPT" (0x54504358), kind 1, chr, game (a choice: a game, maybe | ENDLESS, or PARTY; a Miyoo sends PARTY like a Miyoo host), pad, id (u32, the device's number),
//           ticket[80] (text, NUL-padded): "CODE.EXP.ROLE.RID.SIG" from the room code service.
//           CODE 4 digits; EXP Unix seconds; ROLE h (opened the room) or j (joins); RID 8 hex digits, the room's own number;
//           SIG the first 16 bytes, in hex, of HMAC-SHA256(FAMILY_KEY, "park-server-1:CODE.EXP.ROLE.RID").
//           Send it before the first net.c HELLO and again every 2 seconds: that is how the server learns a new address.
//   WELCOME server -> client, 16 bytes: magic "XCPW" (0x57504358), status (WEL_OK, ...), pad[3], rooms open now (u32),
//           net_version() (u32): when it isn't the Miyoo's own net_version(), that Miyoo needs an update (it would hear OLD after HELLO anyway).
//           Always smaller than the TICKET, so the server can't be used to make someone else's traffic bigger.
//   Everything else is net.c's packets, exactly as between Miyoos. The server cuts its big ones (STATE) into
//   link.c's pieces ("XCPP"). Packets from an address that hasn't shown a good ticket are dropped without an answer.
// It never forwards anything anywhere: it only answers people in its rooms, with its own packets (not an open relay).
//
// Environment: FAMILY_KEY (required), PARK_SERVER_PORT (55446), PARK_MAX_ROOMS (6), PARK_STATUS_FILE (for run.sh).
// On Fly.io (FLY_APP_NAME is set) it binds to fly-global-services, which UDP there needs.
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include "net.h"
#include "ticket.h"

#define TICKET_MAGIC 0x54504358u
#define WELCOME_MAGIC 0x57504358u
#define PIECE_MAGIC 0x50504358u // link.c's
#define PIECE 1100              // link.c's
#define CLIENTS 16              // addresses in one room: 10 seats, and room for people whose address changed
#define EMPTY_SECONDS 60        // a room nobody has talked to for this long closes
#define FORGET_SECONDS 60       // an address that went quiet this long is forgotten
#define ROOM_HOURS 6            // no room lives longer than this

enum { WEL_OK, WEL_BAD, WEL_NO_ROOM, WEL_FULL, WEL_BUSY };
typedef struct { uint32_t magic; uint8_t kind, chr; int8_t game; uint8_t pad; uint32_t id; char ticket[TICKET_TEXT]; } Ticket;
typedef struct { uint32_t magic; uint8_t status, pad[3]; uint32_t rooms, version; } Welcome;
typedef struct { uint32_t magic; uint16_t id; uint8_t at, count; uint16_t size, pad; } Piece;
_Static_assert(sizeof(Ticket) == 92, "the Miyoo's side must match");
_Static_assert(sizeof(Welcome) == 16 && sizeof(Welcome) < sizeof(Ticket), "never answer with more than was sent");

typedef struct { int used, num; struct sockaddr_in addr; double heard; uint32_t id; } Client;
typedef struct {
    int used;
    char code[5];
    uint32_t rid;
    double opened, heard;
    int next_num, arrivals; // arrivals: addresses that showed a ticket (people, or someone back from a new address)
    uint16_t piece_id;
    Client c[CLIENTS];
    Net net;
} ParkRoom;

static int sock = -1, max_rooms = 6, quit;
static ParkRoom *rooms;
static const char *family_key, *status_file;
static long sent_bytes, got_bytes;

static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static int open_rooms(void) { int n = 0; for (int i = 0; i < max_rooms; i++) n += rooms[i].used; return n; }
static int same_addr(const struct sockaddr_in *a, const struct sockaddr_in *b) { return a->sin_addr.s_addr == b->sin_addr.s_addr && a->sin_port == b->sin_port; }
static void say(const char *code, const char *what) { printf("[%s] %s (rooms open: %d)\n", code, what, open_rooms()); fflush(stdout); }

static void send_raw(const struct sockaddr_in *to, const void *d, int n) {
    if (sendto(sock, d, n, 0, (const struct sockaddr *)to, sizeof *to) == n) sent_bytes += n;
}
// net.c's SendTo: "to" is the number the server gave that address. Big packets are cut up exactly like link.c does
static void room_send(void *ctx, int to, const void *data, int size) {
    ParkRoom *r = ctx;
    const Client *c = NULL;
    for (int i = 0; i < CLIENTS; i++) if (r->c[i].used && r->c[i].num == to) c = &r->c[i];
    if (!c) return;
    if (size <= PIECE) { send_raw(&c->addr, data, size); return; }
    uint8_t b[sizeof(Piece) + PIECE];
    int count = (size + PIECE - 1) / PIECE;
    if (count > 16) return; // link.c can't put it together
    r->piece_id++;
    for (int i = 0; i < count; i++) {
        int n = i == count - 1 ? size - i * PIECE : PIECE;
        Piece p = { PIECE_MAGIC, r->piece_id, i, count, size, 0 };
        memcpy(b, &p, sizeof p); memcpy(b + sizeof p, (const uint8_t *)data + i * PIECE, n);
        send_raw(&c->addr, b, sizeof p + n);
    }
}

static void welcome(const struct sockaddr_in *to, int status) { Welcome w = { WELCOME_MAGIC, status, { 0 }, open_rooms(), net_version() }; send_raw(to, &w, sizeof w); }

static void close_room(ParkRoom *r, const char *why) {
    if (r->used) {
        net_leave(&r->net); // everyone hears BYE
        char code[5], t[200]; memcpy(code, r->code, 5);
        r->used = 0;
        // How it went, to spot rooms where the server and a Miyoo compute something differently (0147): "differed" should be 0,
        // and copies about one per arrival plus a few for people who were gone for a while. Never addresses
        snprintf(t, sizeof t, "%s after %d minutes: %d arrivals, %d copies of the whole game sent, games that differed: %d", why, (int)((now_s() - r->opened) / 60), r->arrivals, r->net.copies, r->net.differ);
        say(code, t);
    }
}

static ParkRoom *find_room(const char *code) { for (int i = 0; i < max_rooms; i++) if (rooms[i].used && !strcmp(rooms[i].code, code)) return &rooms[i]; return NULL; }
static ParkRoom *room_of(const struct sockaddr_in *a, Client **out) {
    for (int i = 0; i < max_rooms; i++) if (rooms[i].used)
        for (int k = 0; k < CLIENTS; k++) if (rooms[i].c[k].used && same_addr(&rooms[i].c[k].addr, a)) { *out = &rooms[i].c[k]; return &rooms[i]; }
    return NULL;
}

// TODO, known and low risk (only people with the family key can do any of it):
// - a ticket is good for its 4 hours and can be shown many times, so the opener's ticket can open its room again after it
//   closed (same RID). Fix: remember closed RIDs until their tickets run out.
// - coming back from a new address finds the seat by the device's id, a number the Miyoo picks. Fix: an id the server hands out.
// - a ticket sent from a faked address makes the server send room traffic there. Fix: stop sending to an address that's quiet.
static void got_ticket(const struct sockaddr_in *from, const Ticket *t, double now) {
    TicketInfo info;
    char text[TICKET_TEXT + 1];
    memcpy(text, t->ticket, TICKET_TEXT); text[TICKET_TEXT] = 0;
    if (t->kind != 1 || !ticket_check(family_key, text, (long)time(NULL), &info)) { welcome(from, WEL_BAD); return; }
    ParkRoom *r = find_room(info.code);
    if (r && r->rid != info.rid) { // an old room under the same code: the service never gives a code out twice within its 4 hours
        if (now - r->heard > 10) close_room(r, "replaced by a new room with the same code"), r = NULL;
        else { welcome(from, WEL_BUSY); return; }
    }
    if (!r) {
        if (!info.opener) { welcome(from, WEL_NO_ROOM); return; } // only the one who opened it starts it
        for (int i = 0; i < max_rooms && !r; i++) if (!rooms[i].used) r = &rooms[i];
        if (!r) { welcome(from, WEL_BUSY); say(info.code, "refused: too many rooms"); return; }
        memset(r, 0, sizeof *r);
        r->used = 1; memcpy(r->code, info.code, 5); r->rid = info.rid; r->opened = r->heard = now; r->next_num = 1;
        uint32_t seed = (uint32_t)time(NULL) * 2654435761u ^ info.rid;
        net_host_server(&r->net, room_send, r, t->game >= 0 && ((t->game & ~ENDLESS) < PARTY || t->game == PARTY) ? t->game : PARTY, seed); // no seat of its own; waits LATE_MAX for late buttons (0147).
            // Not "<= PARTY": PARTY | ENDLESS would make room.c's choose() read games[PARTY], past the list. No picker offers an endless Party Mode; it becomes plain PARTY
        say(r->code, "opened");
    }
    Client *c = NULL;
    for (int k = 0; k < CLIENTS && !c; k++) if (r->c[k].used && same_addr(&r->c[k].addr, from)) c = &r->c[k];
    for (int k = 0; k < CLIENTS && !c; k++) if (r->c[k].used && r->c[k].id == t->id && t->id && now - r->c[k].heard > 5) c = &r->c[k]; // came back from a new address: net.c finds their seat by id
    for (int k = 0; k < CLIENTS && !c; k++) if (!r->c[k].used) { c = &r->c[k]; c->num = r->next_num++; }
    if (!c) { welcome(from, WEL_FULL); return; }
    if (!c->used || !same_addr(&c->addr, from)) {
        // an address that is in another room moves here
        Client *old; ParkRoom *other = room_of(from, &old);
        if (other && other != r) old->used = 0;
        if (c->used) c->num = r->next_num++; // a new address gets a new number, so nothing for the old one reaches it
        r->arrivals++;
        say(r->code, info.opener ? "the opener is here" : "someone joins"); // never people's addresses in the log
    }
    c->used = 1; c->addr = *from; c->heard = now; c->id = t->id;
    r->heard = now;
    welcome(from, WEL_OK);
}

static void receive(double now) {
    static _Alignas(8) uint8_t buf[2048];
    for (int i = 0; i < 2000; i++) {
        struct sockaddr_in from; socklen_t len = sizeof from;
        int n = recvfrom(sock, buf, sizeof buf, 0, (struct sockaddr *)&from, &len);
        if (n < 0) return;
        got_bytes += n;
        if (n < 4) continue;
        uint32_t magic; memcpy(&magic, buf, 4);
        if (magic == TICKET_MAGIC) { if (n == sizeof(Ticket)) got_ticket(&from, (const Ticket *)buf, now); continue; }
        Client *c; ParkRoom *r = room_of(&from, &c);
        if (!r) continue; // no ticket, no answer
        c->heard = r->heard = now;
        net_receive(&r->net, c->num, buf, n);
    }
}

static void tick_rooms(double now) {
    for (int i = 0; i < max_rooms; i++) {
        ParkRoom *r = &rooms[i];
        if (!r->used) continue;
        for (int k = 0; k < CLIENTS; k++) if (r->c[k].used && now - r->c[k].heard > FORGET_SECONDS) r->c[k].used = 0;
        if (now - r->heard > EMPTY_SECONDS) { close_room(r, "closed: empty"); continue; }
        if (now - r->opened > ROOM_HOURS * 3600) { close_room(r, "closed: too old"); continue; }
        net_tick(&r->net, 0); // the server presses nothing; the boss's removals it carries out by itself (net.c)
    }
}

static void write_status(void) {
    if (!status_file) return;
    int people = 0;
    for (int i = 0; i < max_rooms; i++) if (rooms[i].used) for (int k = 0; k < CLIENTS; k++) people += rooms[i].c[k].used;
    char tmp[512]; snprintf(tmp, sizeof tmp, "%s.new", status_file);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "rooms=%d people=%d\n", open_rooms(), people);
    fclose(f);
    rename(tmp, status_file);
}

static void stop(int s) { (void)s; quit = 1; }

int main(void) {
    family_key = getenv("FAMILY_KEY");
    status_file = getenv("PARK_STATUS_FILE");
    if (!family_key || strlen(family_key) < 16) { fprintf(stderr, "FAMILY_KEY is missing (at least 16 characters)\n"); return 1; }
    const char *p = getenv("PARK_SERVER_PORT"), *m = getenv("PARK_MAX_ROOMS");
    int port = p ? atoi(p) : 55446;
    max_rooms = m ? clampi(atoi(m), 1, 64) : 6;
    rooms = calloc(max_rooms, sizeof *rooms);
    if (!rooms) return 1;

    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_ANY) };
    if (getenv("FLY_APP_NAME")) { // Fly.io only routes UDP to this address, and only answers from it reach people
        struct addrinfo hint = { .ai_family = AF_INET, .ai_socktype = SOCK_DGRAM }, *res = NULL;
        if (getaddrinfo("fly-global-services", NULL, &hint, &res) || !res) { fprintf(stderr, "can't find fly-global-services\n"); return 1; }
        a.sin_addr = ((struct sockaddr_in *)res->ai_addr)->sin_addr;
        freeaddrinfo(res);
    }
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    int big = 1 << 20;
    if (sock >= 0) { fcntl(sock, F_SETFL, O_NONBLOCK); setsockopt(sock, SOL_SOCKET, SO_RCVBUF, &big, sizeof big); setsockopt(sock, SOL_SOCKET, SO_SNDBUF, &big, sizeof big); }
    if (sock < 0 || bind(sock, (struct sockaddr *)&a, sizeof a)) { perror("bind"); return 1; }
    signal(SIGTERM, stop); signal(SIGINT, stop);
    printf("Park server: UDP port %d, at most %d rooms, version %d\n", port, max_rooms, PARK_VERSION); fflush(stdout); // never an address in the log (public repo)

    const double frame = 1.0 / 60;
    double next = now_s(), last_status = 0, last_report = now_s();
    while (!quit) {
        double now = now_s();
        int wait_ms = next > now ? (int)((next - now) * 1000) : 0;
        struct pollfd pf = { sock, POLLIN, 0 };
        poll(&pf, 1, wait_ms);
        now = now_s();
        receive(now);
        if (now < next) continue;
        int behind = 0;
        while (now >= next && behind++ < 5) { tick_rooms(now); next += frame; }
        if (now >= next) next = now + frame; // fell far behind (the machine paused): don't race to catch up
        if (now - last_status > 10) { write_status(); last_status = now; }
        if (now - last_report > 300) { printf("rooms %d, sent %ld kB, got %ld kB in 5 minutes\n", open_rooms(), sent_bytes / 1000, got_bytes / 1000); fflush(stdout); sent_bytes = got_bytes = 0; last_report = now; }
    }
    for (int i = 0; i < max_rooms; i++) close_room(&rooms[i], "closed: the server stops");
    return 0;
}
