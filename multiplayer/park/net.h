// The connection. Everyone sends their buttons to the host, the host sends everyone's buttons to all. Each Miyoo plays on
// without waiting, guesses that others keep holding the same buttons, and replays the last frames when a guess was wrong.
// The host measures how old everyone's buttons are, and picks the delay. It decides what counts: buttons more than LATE frames late are dropped, so a hiccup never holds up the others.
// Silent for DROP frames: the host marks them "away" in the rows and the room pauses. Their seat stays theirs until they leave or the host removes them.
#pragma once
#include "room.h"

#define HISTORY 256
#define LATE 9        // frames the host waits for someone's buttons (0.15 s); up to LATE_MAX if a connection is always that slow
#define LATE_MAX 18
// Far away with two people (patient) it's always LATE_MAX: a phone's hotspot often stops for a moment, and a lost press is worse than a jump.
// On a Park server (net_host_server) always, however many people: the server hears everyone sooner, so it can wait longer (0147)
#define DELAY_MAX LAG_MAX // 6: a slow connection: buttons count up to this many frames later, for everyone the same, and are sent at once. So they arrive in time
#define AHEAD 45      // frames a joiner plays on without hearing from the host
#define DROP 120      // frames without a word before everyone waits for them (decision 0127)
#define STEADY 30     // frames of packets before someone is back
enum { NET_OFF, NET_JOINING, NET_ON, NET_CLOSED, NET_LOST, NET_FULL, NET_OLD, NET_OUT };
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
    int delay, cut, filled;             // now; the host's LATE; the last frame that has our own buttons
    uint32_t bars;                      // everyone's connection, 2 bits a seat: 3 good, 2 fair, 1 bad, 0 silent
    uint32_t id;                        // this device's own number: with it they get their seat back from any address
    int lost, steady;                   // joiner: the host is silent, we keep trying; frames of packets in a row
    int later;                          // joiner: the room is full of people and CPUs that play the game that is on: "Joining after this game..." (0148)
    int patient;                        // host: see LATE_MAX. Set it after net_host()
    int server;                         // host: a Park server (0147). It has no seat of its own (seat -1): seat 0 is a person like any other, or empty
    int copies, differ;                 // host: copies of the whole game sent (STATE: when someone arrives, comes back, or every 2 s to someone silent),
                                        // and how often someone's game differed from ours (should be 0: more means a Miyoo computes something differently)
    int order, mine;                    // host: what net_order() wants; the silence was our own connection's fault
    uint32_t out[16]; int outs;         // host: who was removed. They may come back, but not by themselves
    int host_lead, next_fix, stalled, resyncs, rollbacks, replayed, deepest, late;
    struct Peer { int used, addr, chr, heard, frame, have, lead, want_state, last_state, joined, slow, away, steady, doubt, knock; uint32_t id; uint16_t age[32]; } peer[MAXP]; // host only, by seat
    uint32_t hash[HISTORY];             // host: the state before each frame, to notice if someone's game differs
} Net;

void net_host(Net *n, SendTo send, void *ctx, int chr, int game, uint32_t seed);
// The Park server (0147): a host that is nobody. Its seat is -1, it presses nothing, all 10 seats are for people and CPUs.
// It removes whom the boss removes by itself (Room.kick), and always waits LATE_MAX for late buttons. The rooms it makes have Room.server set
void net_host_server(Net *n, SendTo send, void *ctx, int game, uint32_t seed);
uint32_t net_version(void);             // the number both sides must have: the Park server's WELCOME carries it, so a Miyoo can say "update" before it joins
void net_join(Net *n, SendTo send, void *ctx, int chr, uint32_t id); // id: any number, always the same on one device
void net_receive(Net *n, int from, const void *data, int size);
void net_tick(Net *n, int buttons);     // once per frame of the screen
void net_leave(Net *n);
void net_order(Net *n, int order);     // the host decides something, see ORDER_ in room.h
