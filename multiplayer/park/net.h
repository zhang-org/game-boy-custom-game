// The connection. Everyone sends their buttons to the host, the host sends everyone's buttons to all. Each Miyoo plays on
// without waiting, guesses that others keep holding the same buttons, and replays the last frames when a guess was wrong.
// The host decides what counts: buttons more than LATE frames late are dropped, so nobody can hold up the others.
#pragma once
#include "room.h"

#define HISTORY 256
#define LATE 18       // frames the host waits for someone's buttons (0.3 s)
#define AHEAD 45      // frames a joiner plays on without hearing from the host
#define LOST 300      // frames without a word before someone is gone
enum { NET_OFF, NET_JOINING, NET_ON, NET_CLOSED, NET_LOST, NET_FULL, NET_OLD };
typedef void (*SendTo)(void *ctx, int to, const void *data, int n); // to: an address number; joiners only use 0, the host

typedef struct {
    int hosting, status, seat, chr;
    SendTo send;
    void *ctx;
    Room base, live;                    // base: every button is certain. live: the newest frame, partly guessed
    int basef, livef, final, dirty;     // the next frame of each; rows up to final are certain
    Row rows[HISTORY], used[HISTORY];
    int clock, heard;                   // ticks since the start, and when the host last spoke
    int host_frame, newest;             // joiner: the host's frame
    float drift;                        // how many frames too early we are
    int host_lead, next_fix, stalled, resyncs, rollbacks, replayed, deepest, late;
    struct Peer { int used, addr, chr, heard, frame, have, lead, want_state, last_state, joined; uint8_t last; } peer[MAXP]; // host only, by seat
    uint32_t hash[HISTORY];             // host: the state before each frame, to notice if someone's game differs
} Net;

void net_host(Net *n, SendTo send, void *ctx, int chr, int game, uint32_t seed);
void net_join(Net *n, SendTo send, void *ctx, int chr);
void net_receive(Net *n, int from, const void *data, int size);
void net_tick(Net *n, int buttons);     // once per frame of the screen
void net_leave(Net *n);
