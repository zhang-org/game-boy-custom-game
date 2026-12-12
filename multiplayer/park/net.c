#include "net.h"

#define ROWS_MAX 35 // rows in one Down: 30 bytes each, so a packet stays under link.c's PIECE (1100 bytes) and is never cut up
#define MAGIC 0x31504358u // "XCP1": change the number when the rules or packets change
enum { HELLO = 1, INPUT, BYE, STATE, ROWS, FULL, OLD, OUT, LATER };
typedef struct { uint32_t magic, version; uint8_t type, chr, count, delay; int32_t frame, have; int32_t lead; uint32_t id; uint16_t in[22]; } Up; // in: the last count frames, oldest first (22 is 0.37 s, more than LATE_MAX + DELAY_MAX). HELLO with count 1: they lost us and try again by themselves. Keep its size, or an older version isn't told to update
typedef struct { uint32_t magic, version; uint8_t type, seat, count, delay; int32_t frame, final, first, lead, hash_frame; uint32_t hash, bars; Row rows[64]; } Down;
typedef struct { uint32_t magic, version; uint8_t type, seat, pad[2]; int32_t frame, host_frame; Room room; } State;
_Static_assert(sizeof(Up) == 72, "an older version must still be told to update");
_Static_assert(offsetof(Down, rows) + ROWS_MAX * sizeof(Row) <= 1100, "one piece");

static uint32_t hash_of(const Room *r) {
    const uint32_t *w = (const uint32_t *)r;
    uint32_t h = 2166136261u;
    for (unsigned i = 0; i < sizeof *r / 4; i++) h = (h ^ w[i]) * 16777619u;
    return h;
}
static uint32_t version(void) { // both sides need the same games
    uint32_t v = sizeof(Room) * 31 + game_count;
    for (int g = 0; g < game_count; g++) v = v * 33 + games[g]->size * 7 + games[g]->max;
    return v * 33 + PARK_VERSION;
}
uint32_t net_version(void) { return version(); }
static Row *row(Net *n, int f) { return &n->rows[f & (HISTORY - 1)]; }
static int first(const Net *n) { return !n->server; } // the first seat a guest gets: 1, as a Miyoo host sits in seat 0. On a Park server 0

// Anyone whose buttons for a frame haven't arrived keeps holding what they held before.
static Row guess(Net *n, int f) {
    Row r = *row(n, f);
    if (f > n->newest) { // the host hasn't told us who is here yet
        if (!n->hosting) { r.present = row(n, n->newest)->present; r.away = row(n, n->newest)->away; r.lag = row(n, n->newest)->lag; } // the delay too: it rarely changes
    }
    for (int p = 0; p < MAXP; p++) {
        if (r.known >> p & 1 || !(r.present >> p & 1)) continue;
        r.in[p] = 0;
        // from the newest row the host sent: the ones after it aren't here yet, so they don't say who is here (with present 0 the guess was "lets go of everything")
        for (int k = f - 1 < n->newest ? f - 1 : n->newest; k > f - 60 && k >= 0; k--) {
            const Row *o = row(n, k);
            if (!(o->present >> p & 1)) break;
            if (o->known >> p & 1) { // but never repeat the character id someone joins with
                r.in[p] = k > 0 && row(n, k - 1)->present >> p & 1 ? o->in[p] : 0;
                break;
            }
        }
    }
    r.known = 0; // not part of the game
    for (int p = 0; p < MAXP; p++) if (!(r.present >> p & 1)) r.in[p] = 0;
    return r;
}
static bool same(const Row *a, const Row *b) { return a->present == b->present && a->away == b->away && a->order == b->order && a->lag == b->lag && !memcmp(a->in, b->in, sizeof a->in); }

static void advance(Net *n, int target) { // plays up to (not including) frame target
    while (n->basef <= n->final && n->basef < target) {
        Row r = guess(n, n->basef); // certain by now
        if (n->basef >= n->livef || !same(&r, &n->used[n->basef & (HISTORY - 1)])) n->dirty = 1;
        if (n->basef % 30 == 0) n->hash[n->basef & (HISTORY - 1)] = hash_of(&n->base);
        room_step(&n->base, &r);
        n->basef++;
    }
    for (int f = n->basef; f < n->livef && !n->dirty; f++) { Row r = guess(n, f); if (!same(&r, &n->used[f & (HISTORY - 1)])) n->dirty = 1; }
    if (n->dirty || n->livef < n->basef) {
        int depth = n->livef - n->basef;
        if (depth > 0) { n->rollbacks++; n->replayed += depth; if (depth > n->deepest) n->deepest = depth; }
        n->live = n->base; n->livef = n->basef; n->dirty = 0;
    }
    for (; n->livef < target; n->livef++) {
        Row r = guess(n, n->livef);
        n->used[n->livef & (HISTORY - 1)] = r;
        room_step(&n->live, &r);
    }
}

static void prepare(Net *n, SendTo send, void *ctx, int chr) {
    memset(n, 0, sizeof *n);
    n->send = send; n->ctx = ctx; n->chr = chr; n->final = -1; n->newest = -1; n->filled = -1; n->cut = LATE; n->bars = ~0u;
}
void net_host(Net *n, SendTo send, void *ctx, int chr, int game, uint32_t seed) {
    prepare(n, send, ctx, chr);
    n->hosting = 1; n->status = NET_ON;
    room_start(&n->base, seed, game);
    n->live = n->base;
}
void net_host_server(Net *n, SendTo send, void *ctx, int game, uint32_t seed) {
    net_host(n, send, ctx, 0, game, seed);
    n->server = n->patient = 1; n->seat = -1; n->cut = LATE_MAX;
    n->base.server = 1; n->live = n->base;
}
void net_join(Net *n, SendTo send, void *ctx, int chr, uint32_t id) { prepare(n, send, ctx, chr); n->id = id; n->status = NET_JOINING; n->seat = -1; }

static void fill_up(Net *n, Up *u, int type) { memset(u, 0, sizeof *u); u->magic = MAGIC; u->version = version(); u->type = type; u->chr = n->chr; u->id = n->id; }
static void fill_down(Down *d, int type, int seat) { memset(d, 0, offsetof(Down, rows)); d->magic = MAGIC; d->version = version(); d->type = type; d->seat = seat; }

void net_order(Net *n, int order) {
    n->order = order;
    int p = order & 15;
    if ((order & 0xF0) != ORDER_REMOVE || p < first(n) || p >= MAXP || !n->peer[p].used) return; // never the Miyoo host itself: that would close the room
    struct Peer *q = &n->peer[p];
    q->used = 0;
    n->out[n->outs++ & 15] = q->id;
    Down d; fill_down(&d, OUT, 0); n->send(n->ctx, q->addr, &d, offsetof(Down, rows)); // if it gets lost, they hear it at their next packet
}

void net_leave(Net *n) {
    for (int again = 0; again < 3; again++) {
        if (n->hosting) { for (int p = first(n); p < MAXP; p++) if (n->peer[p].used) { Down d; fill_down(&d, BYE, p); n->send(n->ctx, n->peer[p].addr, &d, offsetof(Down, rows)); } }
        else if (n->status == NET_ON || n->status == NET_JOINING) { Up u; fill_up(n, &u, BYE); n->send(n->ctx, 0, &u, sizeof u); }
    }
    n->status = NET_OFF;
}

// Whose packet is it? By address, or by the device's number when their address changed. NEW: someone new, WAIT: wait
enum { WAIT = -1, NEW = -2 };
static int seat_of(Net *n, int from, const Up *u) {
    for (int p = first(n); p < MAXP; p++) if (n->peer[p].used && n->peer[p].addr == from && n->peer[p].id == u->id) return p;
    for (int p = first(n); p < MAXP && u->id; p++) {
        struct Peer *q = &n->peer[p];
        if (!q->used || q->id != u->id) continue;
        if (n->clock - q->heard < 60) { // both talk: is the old address still on its way out, or are these two copies of one SD card?
            if (!q->doubt) q->doubt = n->clock;
            return n->clock - q->doubt < 240 ? WAIT : NEW;
        }
        q->addr = from; q->doubt = 0; q->want_state = 1; q->last_state = -99;
        return p;
    }
    return NEW;
}
static void host_receive(Net *n, int from, const Up *u) {
    int free = -1; // the seat for someone new, -1: none
    Down d;
    if (u->version != version()) { fill_down(&d, OLD, 0); n->send(n->ctx, from, &d, offsetof(Down, rows)); return; }
    int seat = seat_of(n, from, u), again = u->type == INPUT || (u->type == HELLO && u->count);
    const Room *lr = &n->live; // a CPU that plays the game that is on (or starts now: "starts in 3...", the teams screen) keeps its seat: they wait until the results or the park (0145, 0148)
    int busy = 0;
    for (int p = MAXP - 1; p >= first(n); p--) if (!n->peer[p].used) {
        int cpu = lr->seat[p].on && lr->seat[p].cpu, plays = cpu && !lr->seat[p].late && ((lr->phase == LOBBY && lr->starting) || lr->phase == TEAMS || ((lr->phase == HOWTO || in_game(lr)) && lr->m.here[p]));
        if (plays) busy = 1; else if (!cpu || free < 0 || lr->seat[free].on) free = p; // rather a seat without a CPU in it, then a CPU that isn't playing
    }
    if (seat == WAIT) return;
    if (u->type == BYE) { if (seat >= 0) n->peer[seat].used = 0; return; }
    for (int i = 0; i < 16 && seat == NEW && u->id; i++) if (n->out[i] == u->id) {
        if (again) { fill_down(&d, OUT, 0); n->send(n->ctx, from, &d, offsetof(Down, rows)); return; }
        n->out[i] = 0; // they chose to come back
    }
    if (seat == NEW) {
        if (u->type != HELLO) return;
        if (free < 0 && busy) { fill_down(&d, LATER, 0); n->send(n->ctx, from, &d, offsetof(Down, rows)); return; } // "Joining after this game...": they knock again every 12 frames
        // a seat someone just left stays empty until everyone has seen them go
        if (free >= 0 && row(n, n->livef - 1)->present >> free & 1) return;
        if (free < 0) { fill_down(&d, FULL, 0); n->send(n->ctx, from, &d, offsetof(Down, rows)); return; } // only 10 is full: never because of the game (0145)
        n->peer[free] = (struct Peer){ .used = 1, .addr = from, .id = u->id, .chr = u->chr, .heard = n->clock, .frame = -1, .have = -1, .want_state = 1, .last_state = -99, .joined = n->livef };
        return;
    }
    struct Peer *p = &n->peer[seat];
    if (u->type == HELLO) {
        p->want_state = 1; p->knock = n->clock;
        if (again && !p->away) { p->away = 1; n->mine |= !n->server; p->steady = 0; } // they didn't hear us, but we heard them: our Wi-Fi. A Park server's line is fine: theirs
        return;
    }
    if (u->type != INPUT || u->count > sizeof u->in / sizeof u->in[0]) return;
    p->heard = n->clock;
    if (u->delay > DELAY_MAX) return;
    if (u->frame - u->delay > p->frame) { p->frame = u->frame - u->delay; p->lead = u->lead; }
    if (u->have == -2) { n->differ += !p->want_state; p->want_state = 1; } // their game differs from ours
    else if (u->have > p->have || p->want_state) { p->have = u->have; p->want_state = 0; }
    for (int i = 0; i < u->count; i++) {
        int f = u->frame - u->count + 1 + i;
        if (f <= n->final) { if (i == u->count - 1) n->late++; continue; }
        if (f >= n->livef + 100 || f <= p->joined) continue;
        Row *r = row(n, f);
        if (r->known >> seat & 1) continue;
        r->in[seat] = u->in[i]; r->known |= 1 << seat;
    }
}

static void joiner_receive(Net *n, const void *data, int size) {
    const Down *d = data;
    n->heard = n->clock;
    if (d->type == BYE || d->type == OUT) { n->status = d->type == OUT ? NET_OUT : NET_CLOSED; return; }
    if (n->status == NET_JOINING && d->type == FULL) { n->status = NET_FULL; return; }
    if (n->status == NET_JOINING && d->type == LATER) { n->later = 1; return; } // the room is there: keep knocking, without "Couldn't join"
    if (d->type == STATE && size == sizeof(State)) {
        const State *s = data;
        if (n->status == NET_ON && n->final >= s->frame && !n->stalled && !n->lost && n->resyncs >= 0) return; // an old copy
        n->base = s->room; n->basef = s->frame; n->final = s->frame - 1; n->dirty = 1;
        n->seat = s->seat; n->newest = s->frame - 1; n->host_frame = s->host_frame; n->drift = s->frame - s->host_frame; memset(n->hash, 0, sizeof n->hash); n->next_fix = n->clock + 30;
        for (int f = s->frame; f < s->frame + HISTORY; f++) memset(row(n, f), 0, sizeof(Row));
        n->livef = n->basef;
        n->live = n->base;
        n->filled = n->basef - 1;
        Row *before = row(n, s->frame - 1);
        memset(before, 0, sizeof *before);
        for (int p = 0; p < MAXP; p++) before->present |= (s->room.seat[p].on && !s->room.seat[p].cpu) << p;
        before->away = s->room.gone;
        if (n->resyncs < 0) n->resyncs = -n->resyncs;
        n->stalled = 0;
        n->status = NET_ON;
        return;
    }
    if (d->type != ROWS || n->status != NET_ON || size < (int)offsetof(Down, rows) + d->count * (int)sizeof(Row) || d->count > 64) return;
    if (d->first > n->final + 1) return; // a hole: the host sends it again
    for (int i = 0; i < d->count; i++) {
        int f = d->first + i;
        if (f <= n->final || f >= n->basef + HISTORY - 60) continue;
        Row *r = row(n, f), in = d->rows[i];
        if (f > d->final) { // not certain yet: keep our own buttons, and what we knew already
            for (int p = 0; p < MAXP; p++) if ((r->known & ~in.known) >> p & 1) { in.in[p] = r->in[p]; in.known |= 1 << p; }
            if (n->seat >= 0 && r->known >> n->seat & 1) in.in[n->seat] = r->in[n->seat];
        }
        *r = in;
        if (f > n->newest) n->newest = f;
    }
    int sure = d->final < d->first + d->count - 1 ? d->final : d->first + d->count - 1;
    if (sure > n->final) n->final = sure;
    if (d->frame >= n->host_frame) { n->delay = d->delay > DELAY_MAX ? DELAY_MAX : d->delay; n->bars = d->bars; n->host_frame = d->frame; n->host_lead = d->lead; n->drift += ((n->livef + 2 - d->frame - d->lead) / 2.0f - n->drift) / 16; } // + 2: in step with the host. Without it we were a frame ahead, and saw the host's buttons a frame later than the host saw ours
    // Is our game still the same as the host's? If not, ask for a copy.
    if (d->hash_frame > 0 && d->hash_frame < n->basef && d->hash_frame > n->basef - HISTORY / 2 && n->hash[d->hash_frame & (HISTORY - 1)] &&
        n->hash[d->hash_frame & (HISTORY - 1)] != d->hash && n->resyncs >= 0) { n->resyncs = -(n->resyncs + 1); }
}

void net_receive(Net *n, int from, const void *data, int size) {
    uint32_t magic;
    if (size < 9) return;
    memcpy(&magic, data, 4);
    if (magic != MAGIC) return;
    if (n->hosting) { if (size == sizeof(Up)) host_receive(n, from, data); return; }
    if (size < (int)offsetof(Down, rows)) return;
    if (((const Down *)data)->type == OLD) { n->status = NET_OLD; return; }
    if (((const Down *)data)->version == version()) joiner_receive(n, data, size);
}

static int send_every(const Net *n) { return humans(&n->live) > 4 ? 2 : 1; } // less often with many people, to keep the Wi-Fi free

static void own_buttons(Net *n, int f, int buttons) { // the frames up to f + delay that don't have them yet. A longer delay fills two at once, a shorter one skips a turn
    for (int k = n->filled + 1 > f ? n->filled + 1 : f; k <= f + n->delay; k++) {
        Row *r = row(n, k);
        if (k > n->final) { r->in[n->seat] = buttons; r->known |= 1 << n->seat; }
        n->filled = k;
    }
}
static void measure(Net *n, int f) { // how old are people's newest buttons, 85% of the time? Then everyone's delay
    int worst = 0, guests = 0;
    for (int p = first(n); p < MAXP; p++) {
        struct Peer *q = &n->peer[p];
        guests += q->used;
        if (!q->used || q->frame < 0) { n->bars |= 3u << p * 2; continue; }
        if (n->clock - q->heard > 30 || q->want_state) { if (n->clock - q->heard > 30) n->bars &= ~(3u << p * 2); continue; } // says nothing about the others' delay
        q->age[clampi(f - q->frame, 0, 31)]++;
        if (n->clock % 30 == 0) {
            int all = 0, sum = 0, v = 0;
            for (int i = 0; i < 32; i++) all += q->age[i];
            for (; v < 31 && (sum += q->age[v]) * 100 < all * 85; v++) {}
            for (int i = 0; i < 32; i++) q->age[i] = q->age[i] * 3 / 4; // the last 2 seconds count most
            q->slow = v;
            n->bars = (n->bars & ~(3u << p * 2)) | (uint32_t)(v < 6 ? 3 : v < 11 ? 2 : 1) << p * 2;
        }
        if (q->slow > worst) worst = q->slow;
    }
    if (n->clock % 30) return;
    int want = clampi(worst - (in_game(&n->live) ? 1 : 3), 0, DELAY_MAX); // correcting 3 frames is hardly visible in a menu, but in a ball game the ball and the others jump
    if (want > n->delay) n->delay++;
    else if (want < n->delay - 1 || (!want && worst < 3)) n->delay -= n->delay > 0 && n->clock % 120 == 0;
    n->cut = clampi(worst - n->delay + 4, n->server || (n->patient && guests == 1) ? LATE_MAX : LATE, LATE_MAX);
}

static void host_tick(Net *n, int buttons) {
    int f = n->livef, here = !n->server, away = 0, guests = 0, quiet = 0; // a Park server isn't in a seat
    Row *r = row(n, f), *far = row(n, f + 120);
    memset(far, 0, sizeof *far); // rows are reused: clear the one that comes up next
    if (n->server) { int k = n->base.kick - 1; if (k >= 0 && k < MAXP && n->peer[k].used) net_order(n, ORDER_REMOVE | k); } // the boss removed someone: a Miyoo host's core.c does this, on a Park server we do
    measure(n, f);
    if (n->server) n->filled = f; else own_buttons(n, f, f ? buttons : n->chr); // the server presses nothing
    for (int p = first(n); p < MAXP; p++) {
        struct Peer *q = &n->peer[p];
        if (!q->used) { r->known &= ~(1 << p); r->in[p] = 0; continue; }
        here |= 1 << p;
        int silent = n->clock - q->heard;
        q->steady = silent < 15 ? q->steady + (silent < 4) : 0;
        if (silent > DROP) q->away = 1;
        else if (q->steady > STEADY && !q->want_state && q->have > f - 60) q->away = 0;
        away |= q->away << p; guests++; quiet += silent > DROP * 3 / 4;
        if (!f || !(row(n, f - 1)->present >> p & 1)) { r->in[p] = q->chr; r->known |= 1 << p; q->joined = f; }
    }
    for (int p = first(n); p < MAXP; p++) { // 0148: a Miyoo that never comes back: a place on the park map silent for GHOST frames is freed (a puff of snow), they can join again.
        struct Peer *q = &n->peer[p];      // Not while it knocks to come back, and not when everyone is silent at once: that's our own Wi-Fi. On a break: after GHOST_BREAK
        if (q->used && n->clock - q->heard > (n->live.seat[p].brk ? GHOST_BREAK : GHOST) && n->clock - q->knock > DROP && parked(&n->live, p) && !(guests > 1 && quiet == guests)) { q->used = 0; here &= ~(1 << p); away &= ~(1 << p); r->known &= ~(1 << p); r->in[p] = 0; }
    }
    r->present = here; r->away = away; r->lag = n->delay; // Match.lag: the buttons in this row were pressed this many frames ago
    r->order = n->order | (n->mine || (guests > 1 && quiet == guests) ? ORDER_MINE : 0); // everyone silent at once: it's us
    n->order = n->mine = 0;
    n->newest = f;
    while (n->final < f) { // which frames are certain?
        Row *o = row(n, n->final + 1);
        int missing = 0;
        for (int p = first(n); p < MAXP; p++) if ((o->present & ~o->known) >> p & 1 && n->peer[p].used && n->clock - n->peer[p].heard < 30) missing = 1;
        if (missing && f - (n->final + 1) < n->cut) break;
        Row g = guess(n, n->final + 1);
        for (int p = first(n); p < MAXP; p++) if ((o->present & ~o->known) >> p & 1 && (!n->peer[p].used || n->clock - n->peer[p].heard >= 30)) g.in[p] = 0;
        memcpy(o->in, g.in, sizeof o->in);
        o->known = o->present;
        n->final++;
    }
    for (int k = f + 1; k <= n->filled; k++) { row(n, k)->present = here; row(n, k)->away = away; row(n, k)->lag = n->delay; } // our buttons for later go along; who is here and the delay may still change
    advance(n, f + 1);
    int every = send_every(n);
    for (int p = first(n); p < MAXP; p++) {
        struct Peer *q = &n->peer[p];
        if (!q->used) continue;
        if (q->have >= 0 && q->have < f - 110) q->want_state = 1; // too far behind to catch up with buttons alone
        if (q->want_state) {
            if (n->clock - q->last_state < (q->away && !q->steady && n->clock - q->knock > 30 ? 120 : 30)) continue;
            static State s;
            memset(&s, 0, offsetof(State, room));
            s.magic = MAGIC; s.version = version(); s.type = STATE; s.seat = p; s.frame = n->basef; s.host_frame = f; s.room = n->base;
            q->last_state = n->clock; q->have = n->basef - 1; n->copies++;
            n->send(n->ctx, q->addr, &s, sizeof s);
            continue;
        }
        if ((n->clock + p) % every) continue;
        Down d;
        fill_down(&d, ROWS, p);
        d.frame = f + 1; d.final = n->final; d.first = q->have + 1; d.lead = f + 1 - (q->frame + 1);
        d.delay = n->delay; d.bars = n->bars;
        int count = n->filled - q->have;
        if (count > ROWS_MAX) count = ROWS_MAX;
        if (count < 0) count = 0;
        d.count = count;
        for (int i = 0; i < count; i++) d.rows[i] = *row(n, d.first + i);
        int h = (n->basef - 1) / 30 * 30;
        d.hash_frame = h; d.hash = n->hash[h & (HISTORY - 1)];
        n->send(n->ctx, q->addr, &d, offsetof(Down, rows) + count * sizeof(Row));
    }
}

static void joiner_tick(Net *n, int buttons) {
    Up u;
    if (n->status == NET_JOINING) {
        if (n->clock % 12 == 0) { fill_up(n, &u, HELLO); n->send(n->ctx, 0, &u, sizeof u); }
        if (n->clock - n->heard > 600) n->status = NET_LOST;
        return;
    }
    int silent = n->clock - n->heard;
    n->steady = silent < 15 ? n->steady + (silent < 4) : 0;
    if (silent > DROP) n->lost = 1; else if (n->steady > STEADY) n->lost = 0;
    if (n->lost && !n->steady) { // keep knocking, for as long as it takes
        if (n->clock % 12 == 0) { fill_up(n, &u, HELLO); u.count = 1; n->send(n->ctx, 0, &u, sizeof u); }
        return;
    }
    int steps = 1;
    if (n->drift > 10 || n->drift < -10) { steps = n->drift > 0 ? 0 : 6; n->drift += steps ? 5 : -1; n->next_fix = n->clock + 30; }
    else if (n->clock > n->next_fix && (n->drift > 0.8f || n->drift < -0.8f)) { steps = n->drift > 0 ? 0 : 2; n->drift += steps - 1; n->next_fix = n->clock + 12; }
    n->stalled = n->livef + steps > n->final + AHEAD;
    if (n->stalled) steps = 0;
    for (int i = 0; i < steps; i++) {
        own_buttons(n, n->livef + i, buttons);
        memset(row(n, n->livef + i + 120), 0, sizeof(Row));
    }
    advance(n, n->livef + steps);
    if (n->clock % send_every(n)) return;
    fill_up(n, &u, INPUT);
    u.frame = n->filled; u.delay = clampi(n->filled - (n->livef - 1), 0, DELAY_MAX); u.have = n->resyncs < 0 ? -2 : n->final; u.lead = n->livef - n->host_frame;
    int count = u.frame - n->final;
    u.count = clampi(count, 0, sizeof u.in / sizeof u.in[0]);
    for (int i = 0; i < u.count; i++) u.in[i] = row(n, u.frame - u.count + 1 + i)->in[n->seat];
    n->send(n->ctx, 0, &u, sizeof u);
}

void net_tick(Net *n, int buttons) {
    n->clock++;
    if (n->hosting) host_tick(n, buttons);
    else if (n->status == NET_JOINING || n->status == NET_ON) joiner_tick(n, buttons);
}
