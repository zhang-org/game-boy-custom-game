#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "link.h"

#define PEERS 64
#define PIECE 1100 // bigger packets are cut up: the internet drops them otherwise
#define PIECE_MAGIC 0x50504358u
#define ASK_MAGIC 0x51504358u
#define ROOM_MAGIC 0x52504358u
#define TICKET_MAGIC 0x54504358u  // the Park server's, see ../server/server.c
#define WELCOME_MAGIC 0x57504358u
typedef struct sockaddr_in Addr;
typedef struct { uint32_t magic; uint16_t id; uint8_t at, count; uint16_t size, pad; } Piece;
typedef struct { uint32_t magic; int8_t chr, game, people, max, playing, pad[3]; } RoomInfo;
typedef struct { uint32_t magic; uint8_t kind, chr; int8_t game; uint8_t pad; uint32_t id; char ticket[80]; } Ticket;
typedef struct { uint32_t magic; uint8_t status, pad[3]; uint32_t rooms, version; } Welcome;
_Static_assert(sizeof(Ticket) == 92 && sizeof(Welcome) == 16, "the Park server's sizes");
static struct { Ticket t; int on, wait, status, rooms; uint32_t version; } park; // the ticket we show the Park server, and its last answer

static int sock = -1, peer_count;
static Addr peers[PEERS];
static RoomInfo info;
FoundRoom found[12];
int found_count;

// ---- MD5, SHA-1 and HMAC, which TURN needs to log in
static uint32_t rol(uint32_t v, int n) { return v << n | v >> (32 - n); }
static void blocks(const uint8_t *d, int n, int sha, void (*each)(uint32_t *, const uint8_t *), uint32_t *h) {
    uint8_t last[128] = { 0 };
    int left = n % 64, size = left < 56 ? 64 : 128;
    for (int i = 0; i + 64 <= n; i += 64) each(h, d + i);
    memcpy(last, d + n - left, left);
    last[left] = 0x80;
    for (int i = 0; i < 4; i++) last[sha ? size - 1 - i : size - 8 + i] = (uint32_t)n * 8 >> 8 * i;
    for (int i = 0; i < size; i += 64) each(h, last + i);
}
static void md5_block(uint32_t *h, const uint8_t *b) {
    static const uint32_t k[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
        0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8, 0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
        0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391 };
    static const uint8_t s[16] = { 7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21 };
    uint32_t w[16], a = h[0], c = h[2], d = h[3], x = h[1];
    for (int i = 0; i < 16; i++) w[i] = b[i * 4] | b[i * 4 + 1] << 8 | b[i * 4 + 2] << 16 | (uint32_t)b[i * 4 + 3] << 24;
    for (int i = 0; i < 64; i++) {
        uint32_t f = i < 16 ? (x & c) | (~x & d) : i < 32 ? (d & x) | (~d & c) : i < 48 ? x ^ c ^ d : c ^ (x | ~d);
        int g = i < 16 ? i : i < 32 ? (5 * i + 1) % 16 : i < 48 ? (3 * i + 5) % 16 : 7 * i % 16;
        uint32_t t = d;
        d = c; c = x; x += rol(a + f + k[i] + w[g], s[i / 16 * 4 + i % 4]); a = t;
    }
    h[0] += a; h[1] += x; h[2] += c; h[3] += d;
}
static void sha_block(uint32_t *h, const uint8_t *p) {
    uint32_t w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] << 24 | p[i * 4 + 1] << 16 | p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (int i = 16; i < 80; i++) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    for (int i = 0; i < 80; i++) {
        uint32_t f = i < 20 ? ((b & c) | (~b & d)) + 0x5A827999 : i < 40 ? (b ^ c ^ d) + 0x6ED9EBA1 : i < 60 ? ((b & c) | (b & d) | (c & d)) + 0x8F1BBCDC : (b ^ c ^ d) + 0xCA62C1D6;
        uint32_t t = rol(a, 5) + f + e + w[i];
        e = d; d = c; c = rol(b, 30); b = a; a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}
static void md5(const void *d, int n, uint8_t out[16]) {
    uint32_t h[4] = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476 };
    blocks(d, n, 0, md5_block, h);
    for (int i = 0; i < 16; i++) out[i] = h[i / 4] >> 8 * (i % 4);
}
static void sha1(const void *d, int n, uint8_t out[20]) {
    uint32_t h[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
    blocks(d, n, 1, sha_block, h);
    for (int i = 0; i < 20; i++) out[i] = h[i / 4] >> (24 - 8 * (i % 4));
}
static void hmac(const uint8_t key[16], const uint8_t *d, int n, uint8_t out[20]) {
    uint8_t in[64 + 1600], ou[84];
    memset(in, 0x36, 64); memset(ou, 0x5c, 64);
    for (int i = 0; i < 16; i++) { in[i] ^= key[i]; ou[i] ^= key[i]; }
    memcpy(in + 64, d, n);
    sha1(in, 64 + n, ou + 64);
    sha1(ou, 84, out);
}

static bool new_socket(int port) {
    Addr a = { .sin_family = AF_INET, .sin_port = htons(port) };
    int tos = 0xB8, big = 256 * 1024, yes = 1; // "voice": the Wi-Fi sends it first
    if (sock >= 0) close(sock);
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) return false;
    fcntl(sock, F_SETFL, O_NONBLOCK); fcntl(sock, F_SETFD, FD_CLOEXEC);
    setsockopt(sock, IPPROTO_IP, IP_TOS, &tos, sizeof tos); setsockopt(sock, SOL_SOCKET, SO_RCVBUF, &big, sizeof big);
    setsockopt(sock, SOL_SOCKET, SO_SNDBUF, &big, sizeof big); setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &yes, sizeof yes);
    return bind(sock, (struct sockaddr *)&a, sizeof a) == 0;
}

// ---- STUN and TURN (RFC 8489 and 8656), only what we need
enum { BINDING = 0x001, ALLOCATE = 0x003, REFRESH = 0x004, PERMIT = 0x008, SEND = 0x016, DATA = 0x017, OKAY = 0x100, ERROR = 0x110 };
static uint32_t message_id;
static struct {
    int state, tries, wait, age, again; // again: it worked before, so never give up
    int missed, my_port;                // checks without an answer; our address when the relay said yes, with my_ip
    uint32_t my_ip;
    uint32_t since;                     // the last message before the relay said yes: answers to older ones don't count
    Addr server, ask;
    char user[512], password[256], realm[128], nonce[256];
    uint8_t key[16];
    uint32_t relay_ip, mine;
    int relay_port, asking;
    struct { uint32_t ip; int wait, ok; } permits[24];
    int permit_count;
} turn;
typedef struct { uint8_t b[1600]; int n; } Msg;
static void put16(uint8_t *p, int v) { p[0] = v >> 8; p[1] = v; }
static int get16(const uint8_t *p) { return p[0] << 8 | p[1]; }
static const uint8_t cookie[4] = { 0x21, 0x12, 0xA4, 0x42 };
static void begin(Msg *m, int type) {
    memset(m, 0, 20);
    put16(m->b, type); memcpy(m->b + 4, cookie, 4);
    message_id++;
    memcpy(m->b + 8, "XPRK", 4); memcpy(m->b + 12, &message_id, 4); m->b[19] = type;
    m->n = 20;
}
static void attr(Msg *m, int type, const void *d, int n) {
    if (m->n + n + 8 > (int)sizeof m->b) return;
    put16(m->b + m->n, type); put16(m->b + m->n + 2, n);
    memcpy(m->b + m->n + 4, d, n);
    memset(m->b + m->n + 4 + n, 0, (4 - n % 4) % 4);
    m->n += 4 + (n + 3) / 4 * 4;
    put16(m->b + 2, m->n - 20);
}
static void attr_peer(Msg *m, uint32_t ip, int port) {
    uint8_t a[8] = { 0, 1 };
    put16(a + 2, port ^ 0x2112);
    memcpy(a + 4, &ip, 4);
    for (int i = 0; i < 4; i++) a[4 + i] ^= cookie[i];
    attr(m, 0x0012, a, 8);
}
static void finish(Msg *m, const Addr *to) { // signs it if we know how, and sends it
    if (turn.realm[0]) {
        uint8_t sum[20];
        attr(m, 0x0006, turn.user, strlen(turn.user)); attr(m, 0x0014, turn.realm, strlen(turn.realm)); attr(m, 0x0015, turn.nonce, strlen(turn.nonce));
        put16(m->b + 2, m->n - 20 + 24); // the signature counts in the length, but isn't signed itself
        hmac(turn.key, m->b, m->n, sum);
        attr(m, 0x0008, sum, 20);
    }
    sendto(sock, m->b, m->n, 0, (const struct sockaddr *)to, sizeof *to);
}
static void allocate(void) { Msg m; uint8_t udp[4] = { 17 }; begin(&m, ALLOCATE); attr(&m, 0x0019, udp, 4); finish(&m, &turn.server); }
static void refresh(void) { Msg m; begin(&m, REFRESH); finish(&m, &turn.server); }
static void give_back(void) { Msg m; uint8_t zero[4] = { 0 }; begin(&m, REFRESH); attr(&m, 0x000D, zero, 4); finish(&m, &turn.server); }
static void permit(uint32_t ip) { Msg m; begin(&m, PERMIT); attr_peer(&m, ip, 0); finish(&m, &turn.server); }

static void renew(void) { turn.state = turn.wait = turn.age = turn.tries = 0; } // link_tick() asks for a new relay address

// Returns the size of a packet from someone else inside the message, or 0.
static int stun(uint8_t *b, int n, Addr *from, uint8_t **inner) {
    int type = get16(b), code = 0, size = 0;
    uint32_t id;
    char realm[128] = "", nonce[256] = "";
    memcpy(&id, b + 12, 4);
    Addr peer = { .sin_family = AF_INET }, relay = peer, mapped = peer;
    for (int at = 20; at + 4 <= n;) {
        int t = get16(b + at), len = get16(b + at + 2);
        uint8_t *v = b + at + 4;
        if (at + 4 + len > n) break;
        if ((t == 0x0012 || t == 0x0016 || t == 0x0020) && len >= 8 && v[1] == 1) {
            Addr *a = t == 0x0012 ? &peer : t == 0x0016 ? &relay : &mapped;
            uint8_t ip[4];
            for (int i = 0; i < 4; i++) ip[i] = v[4 + i] ^ cookie[i];
            memcpy(&a->sin_addr, ip, 4); a->sin_port = htons(get16(v + 2) ^ 0x2112);
        }
        if (t == 0x0013) { *inner = v; size = len; }
        if (t == 0x0009 && len >= 4) code = v[2] * 100 + v[3];
        if (t == 0x0014 && len < (int)sizeof realm) { memcpy(realm, v, len); realm[len] = 0; }
        if (t == 0x0015 && len < (int)sizeof nonce) { memcpy(nonce, v, len); nonce[len] = 0; }
        at += 4 + (len + 3) / 4 * 4;
    }
    if (type == DATA && size) { *from = peer; return size; }
    if (type == (BINDING | OKAY)) {
        turn.mine = mapped.sin_addr.s_addr;
        // Cloudflare doesn't answer a refresh from an address it doesn't know, so we compare
        if (turn.state > 0 && (int32_t)(id - turn.since) > 0 && (mapped.sin_addr.s_addr != turn.my_ip || mapped.sin_port != turn.my_port)) renew();
    }
    if (type == (REFRESH | OKAY)) turn.tries = turn.missed = 0;
    if (type == (ALLOCATE | OKAY) && relay.sin_port && !turn.state) {
        turn.relay_ip = relay.sin_addr.s_addr; turn.relay_port = ntohs(relay.sin_port);
        turn.state = turn.again = 1; turn.age = turn.tries = 0; turn.since = message_id;
        turn.my_ip = mapped.sin_addr.s_addr; turn.my_port = mapped.sin_port; turn.missed = 0;
        for (int i = 0; i < turn.permit_count; i++) turn.permits[i].wait = turn.permits[i].ok = 0; // a new relay address lets nobody in yet
    }
    if ((type & 0x110) == ERROR && (code == 401 || code == 438) && nonce[0]) { // log in, or use the new nonce
        char t[1000];
        if (code == 401 && turn.realm[0] && turn.tries++ > 4) { // wrong password
            if (turn.again) { turn.tries = 0; turn.wait = 600; } else turn.state = -1;
            return 0;
        }
        if (realm[0]) strcpy(turn.realm, realm);
        strcpy(turn.nonce, nonce);
        md5(t, snprintf(t, sizeof t, "%s:%s:%s", turn.user, turn.realm, turn.password), turn.key);
        turn.wait = 0;
        for (int i = 0; i < turn.permit_count; i++) turn.permits[i].wait = 0;
        if ((type & 0xF) == REFRESH && turn.state > 0) refresh();
    } else if (type == (REFRESH | ERROR) && code == 437) { // it doesn't know us any more: our address changed
        if (turn.state > 0 && (int32_t)(id - turn.since) > 0) renew();
    } else if (type == (ALLOCATE | ERROR) && !turn.state) {
        if (code == 437) { give_back(); turn.wait = 40; } // the answer with our relay address got lost: start again
        else if (!turn.again) turn.state = -1;
    }
    return 0;
}
void link_relay(uint32_t server, int port, const char *user, const char *password) {
    memset(&turn, 0, sizeof turn);
    turn.server = (Addr){ .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = server };
    snprintf(turn.user, sizeof turn.user, "%s", user); snprintf(turn.password, sizeof turn.password, "%s", password);
}
int link_relay_state(void) { return turn.state; }
void link_relay_check(void) {
    Msg m;
    if (sock < 0 || turn.state <= 0) return;
    if (++turn.missed > 3) { renew(); new_socket(0); return; } // Cloudflare sometimes stays silent to a changed address, whatever we send. A new socket gets an answer
    refresh();
    begin(&m, BINDING); // without our name
    sendto(sock, m.b, m.n, 0, (struct sockaddr *)&turn.server, sizeof turn.server);
}
void link_relay_address(char out[32]) { struct in_addr a = { turn.relay_ip }; snprintf(out, 32, "%s:%d", inet_ntoa(a), turn.relay_port); }
void link_permit(uint32_t ip) {
    for (int i = 0; i < turn.permit_count; i++) if (turn.permits[i].ip == ip) return;
    if (turn.permit_count == 24) { memmove(turn.permits, turn.permits + 1, sizeof turn.permits[0] * 23); turn.permit_count--; }
    turn.permits[turn.permit_count].wait = 0;
    turn.permits[turn.permit_count++].ip = ip;
}
void link_ask_address(uint32_t server, int port) { memset(&turn, 0, sizeof turn); turn.ask = (Addr){ .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = server }; turn.asking = 1; }
uint32_t link_my_address(void) { return turn.mine; }
// The Park server (0147): the ticket before the first HELLO, and every 2 s after that, so it learns our new address when a phone network changes it.
// Until it answers, every half second: a lost ticket shouldn't make anyone wait long
void link_server(uint32_t ip, int port, const char *ticket, int chr, int game, uint32_t id) {
    link_host_is(ip, port);
    memset(&park, 0, sizeof park);
    park.t = (Ticket){ .magic = TICKET_MAGIC, .kind = 1, .chr = chr, .game = game, .id = id };
    strncpy(park.t.ticket, ticket, sizeof park.t.ticket - 1); // NUL-padded
    park.on = 1; park.status = -1;
}
int link_welcome(uint32_t *version, int *rooms) { if (version) *version = park.version; if (rooms) *rooms = park.rooms; return park.status; }
void link_tick(void) {
    if (sock < 0) return;
    if (park.on && park.wait-- <= 0 && peer_count) { sendto(sock, &park.t, sizeof park.t, 0, (const struct sockaddr *)&peers[0], sizeof peers[0]); park.wait = park.status < 0 ? 30 : 120; }
    if (turn.asking && !turn.mine && turn.age++ % 30 == 0) { Msg m; begin(&m, BINDING); finish(&m, &turn.ask); }
    if (!turn.server.sin_port || turn.state < 0) return;
    if (!turn.state) {
        if (turn.wait-- > 0) return;
        turn.wait = 40;
        if (turn.age > 15 && !turn.again) { turn.state = -1; return; } // ten seconds
        if (turn.age++ % 5 == 4) new_socket(0); // no answer for 3 seconds
        allocate();
        return;
    }
    if (++turn.age % (60 * 120) == 0) refresh(); // lasts 10 minutes; permissions 5
    for (int i = 0, sent = 0; i < turn.permit_count && !sent; i++) if (turn.permits[i].wait-- <= 0) {
        turn.permits[i].wait = turn.permits[i].ok++ < 5 ? 45 : 60 * 100;
        permit(turn.permits[i].ip);
        sent = 1;
    }
}

// ---- packets
bool link_open(int port) {
    link_close();
    peer_count = 0; info.game = -1;
    memset(&turn, 0, sizeof turn); memset(&park, 0, sizeof park);
    return new_socket(port);
}
void link_close(void) {
    if (sock >= 0 && turn.state > 0) give_back();
    if (sock >= 0) close(sock);
    sock = -1;
}
void link_host_is(uint32_t ip, int port) { peers[0] = (Addr){ .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = ip }; peer_count = 1; }
static void send_one(const Addr *to, const void *d, int n) {
    if (turn.server.sin_port && turn.state <= 0) return; // nothing before the relay knows us: it can stay silent after that
    if (turn.server.sin_port) { Msg m; begin(&m, SEND); attr_peer(&m, to->sin_addr.s_addr, ntohs(to->sin_port)); attr(&m, 0x0013, d, n); sendto(sock, m.b, m.n, 0, (struct sockaddr *)&turn.server, sizeof turn.server); }
    else sendto(sock, d, n, 0, (const struct sockaddr *)to, sizeof *to);
}
void link_send(void *ctx, int to, const void *data, int size) {
    static uint16_t id;
    (void)ctx;
    if (sock < 0 || to < 0 || to >= peer_count) return;
    if (size <= PIECE) { send_one(&peers[to], data, size); return; }
    uint8_t b[sizeof(Piece) + PIECE];
    int count = (size + PIECE - 1) / PIECE;
    id++;
    for (int i = 0; i < count; i++) {
        int n = i == count - 1 ? size - i * PIECE : PIECE;
        Piece p = { PIECE_MAGIC, id, i, count, size, 0 };
        memcpy(b, &p, sizeof p); memcpy(b + sizeof p, (const uint8_t *)data + i * PIECE, n);
        send_one(&peers[to], b, sizeof p + n);
    }
}
static void room_found(const Addr *from, const RoomInfo *r) {
    int k = 0;
    while (k < found_count && found[k].ip != from->sin_addr.s_addr) k++;
    if (k == 12) return;
    if (k == found_count) found_count++;
    found[k] = (FoundRoom){ from->sin_addr.s_addr, r->chr, r->game, r->people, r->max, r->playing, 0 };
}
void link_receive(void (*got)(int, const void *, int), bool hosting, bool (*busy)(int)) {
    static _Alignas(8) uint8_t raw[4096], whole[16 * PIECE];
    static _Alignas(8) uint8_t flat[4096];
    static uint32_t have;
    static uint16_t whole_id;
    Addr from;
    for (int i = 0; i < 400 && sock >= 0; i++) {
        socklen_t len = sizeof from;
        int size = recvfrom(sock, raw, sizeof raw, 0, (struct sockaddr *)&from, &len), k = 0;
        uint8_t *d = raw;
        uint32_t magic;
        if (size < 0) { if (errno == EAGAIN || errno == EWOULDBLOCK) return; continue; } // others: an answer that nobody was listening
        if (size >= 20 && !memcmp(raw + 4, cookie, 4) && ((turn.server.sin_port && from.sin_addr.s_addr == turn.server.sin_addr.s_addr) || (turn.asking && from.sin_addr.s_addr == turn.ask.sin_addr.s_addr))) {
            size = stun(raw, size, &from, &d);
            if (!size) continue;
        } else if (turn.server.sin_port) continue; // far away: only through the relay
        if (size < 4) continue;
        memcpy(flat, d, size); d = flat; // lined up, for the structs
        memcpy(&magic, d, 4);
        if (magic == ASK_MAGIC) { if (hosting && info.game >= 0 && !turn.server.sin_port) sendto(sock, &info, sizeof info, 0, (struct sockaddr *)&from, sizeof from); continue; }
        if (magic == ROOM_MAGIC) { if (size == sizeof(RoomInfo)) room_found(&from, (RoomInfo *)d); continue; }
        if (magic == WELCOME_MAGIC) { // only from the Park server we showed our ticket
            Welcome w;
            if (park.on && size == sizeof w && peer_count && from.sin_addr.s_addr == peers[0].sin_addr.s_addr && from.sin_port == peers[0].sin_port) {
                memcpy(&w, d, sizeof w);
                if (park.status != WEL_OK || w.status == WEL_OK) park.status = w.status; // in a room, a later "bad ticket" (one older than 4 hours) changes nothing: core.c gets a new one
                park.version = w.version; park.rooms = w.rooms;
            }
            continue;
        }
        while (k < peer_count && (peers[k].sin_addr.s_addr != from.sin_addr.s_addr || peers[k].sin_port != from.sin_port)) k++;
        if (k == peer_count) {
            if (!hosting) continue;
            if (k == PEERS) { for (k = 0; k < PEERS - 1 && busy(k); k++) {} } // forget someone who isn't in the room
            else peer_count++;
            peers[k] = from;
        }
        if (magic == PIECE_MAGIC) { // only the host sends these
            Piece p;
            memcpy(&p, d, sizeof p);
            if (hosting || size < (int)sizeof p || p.count > 16 || p.at >= p.count || p.size > p.count * PIECE || size - (int)sizeof p > PIECE) continue;
            if (p.id != whole_id) { whole_id = p.id; have = 0; }
            memcpy(whole + p.at * PIECE, d + sizeof p, size - sizeof p);
            have |= 1u << p.at;
            if (have == (1u << p.count) - 1) { have = 0; got(k, whole, p.size); }
            continue;
        }
        got(k, d, size);
    }
}

// ---- rooms on the same Wi-Fi
void link_answer(int chr, int game, int people, int max, int playing) { info = (RoomInfo){ ROOM_MAGIC, chr, game, people, max, playing, { 0 } }; }
void link_search(int tick) {
    static struct { uint32_t ip, mask; } nets[4];
    static int count;
    static const uint32_t ask[2] = { ASK_MAGIC, 0 };
    if (sock < 0) return;
    for (int i = 0; i < found_count; i++) if (++found[i].seen > 60 * 6) { found[i--] = found[--found_count]; }
    if (tick % 120 == 1) { // which networks are we on?
        struct ifaddrs *all, *a;
        count = 0;
        if (getifaddrs(&all)) return;
        for (a = all; a; a = a->ifa_next) {
            if (!a->ifa_addr || !a->ifa_netmask || a->ifa_addr->sa_family != AF_INET || a->ifa_flags & IFF_LOOPBACK || !(a->ifa_flags & IFF_UP) || count == 4) continue;
            nets[count].ip = ntohl(((Addr *)a->ifa_addr)->sin_addr.s_addr);
            nets[count++].mask = ntohl(((Addr *)a->ifa_netmask)->sin_addr.s_addr);
        }
        freeifaddrs(all);
        Addr to = { .sin_family = AF_INET, .sin_port = htons(PORT), .sin_addr.s_addr = INADDR_BROADCAST };
        sendto(sock, ask, sizeof ask, 0, (struct sockaddr *)&to, sizeof to);
    }
    // Some Wi-Fi networks don't pass on broadcasts, so ask everyone one by one as well: at most 254 addresses in 2 seconds.
    for (int n = 0; n < count; n++) for (int k = 0; k < 3; k++) {
        uint32_t mask = nets[n].mask | 0xFFFFFF00, host = (tick % 120) * 3 + k;
        if (!host || host >= ~mask || ((nets[n].ip & mask) | host) == nets[n].ip) continue;
        Addr to = { .sin_family = AF_INET, .sin_port = htons(PORT), .sin_addr.s_addr = htonl((nets[n].ip & mask) | host) };
        sendto(sock, ask, sizeof ask, 0, (struct sockaddr *)&to, sizeof to);
    }
}
