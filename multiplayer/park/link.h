// Sends packets between Miyoos: directly (nearby or the same Wi-Fi), or through a TURN relay on the internet (Direct, called far away before 0147).
// Only the host uses the relay; joiners send to the address the relay gives the host. Or to the Park server (0147), straight to its address.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#define PORT 55445
typedef struct { uint32_t ip; int chr, game, people, max, playing, seen; } FoundRoom; // ip in network order

bool link_open(int port);                       // port 0: any
void link_close(void);
void link_host_is(uint32_t ip, int port);       // joiners: where the host is
void link_send(void *ctx, int to, const void *data, int size);
void link_receive(void (*got)(int from, const void *data, int size), bool hosting, bool (*busy)(int from));

// rooms on the same Wi-Fi: joiners ask every address, hosts answer
void link_search(int tick);
void link_answer(int chr, int game, int people, int max, int playing); // hosts: what to answer; game -1: don't
extern FoundRoom found[12];
extern int found_count;

// the Park server (0147): everyone is a joiner there. It only listens to an address that showed a ticket from the room code service
enum { WEL_OK, WEL_BAD, WEL_NO_ROOM, WEL_FULL, WEL_BUSY }; // its answer, the WELCOME
void link_server(uint32_t ip, int port, const char *ticket, int chr, int game, uint32_t id); // also link_host_is(). Sends the ticket at once, then every 2 s
int link_welcome(uint32_t *version, int *rooms);  // -1: no answer yet, else WEL_. version: the server's net_version()

// the relay
void link_relay(uint32_t server, int port, const char *user, const char *password);
int link_relay_state(void);                     // 0 busy, 1 ready, -1 failed. Once ready it never fails: it keeps trying
void link_relay_check(void);                    // does the relay still know us? If our internet address changed it doesn't, and we get a new relay address
void link_relay_address(char out[32]);          // "1.2.3.4:5678"
void link_permit(uint32_t ip);                  // the relay only lets in addresses we name
void link_ask_address(uint32_t server, int port); // joiners: what is our address on the internet?
uint32_t link_my_address(void);                 // 0: not known yet
void link_tick(void);                           // every frame
