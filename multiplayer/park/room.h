// The room everyone is in: the lobby, the running game, results and Party Mode. This whole struct is what rollback copies.
#pragma once
#include <stddef.h>
#include "park.h"
#define PARK_VERSION 3 // add 1 when the rules of any game or the packets change: only equal versions play together
#define SW 640
#define SH 480
#define BTN_END 64 // only the host (seat 0) can send it: stop the game, back to the lobby
#define PARTY game_count // the last entry of the game list

typedef struct { uint16_t present, known; uint8_t in[MAXP]; } Row; // one frame: who is connected, and their buttons.
// On the frame someone appears, in[] holds the character they'd like to be instead.
enum { LOBBY, HOWTO, COUNT, PLAY, FINISH, RESULT, PODIUM, TEAMS };
typedef struct { uint8_t on, locked, cursor, ready, place, gain, side; int16_t points; } Seat; // cursor: a place in pick_order
typedef struct {
    int32_t frame, phase, timer, game, party, party_at, used, team_mode, split; // team_mode: 0 everyone for themselves, 1 random teams, 2 choose. split: who was blue last time
    Seat seat[MAXP];
    uint8_t last[MAXP];
    Match m;
    _Alignas(8) uint8_t state[GAME_BYTES];
} Room;

extern const GameDef *const games[];
extern const int game_count;
extern const int8_t pick_order[10];
extern uint16_t small[GW * GH], screen[SW * SH];
void scale(void);
void room_start(Room *r, uint32_t seed, int game);
void room_step(Room *r, const Row *row);
void room_draw(const Room *r, int me);
int room_song(const Room *r);
int lobby_size(int game);
const char *game_name(int game);
const char *game_goal(int game);
int people(const Room *r);
void snow(int tick);
