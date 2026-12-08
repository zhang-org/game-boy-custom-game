// The room everyone is in: the lobby, the running game, results and Party Mode. This whole struct is what rollback copies.
#pragma once
#include <stddef.h>
#include "park.h"
#define PARK_VERSION 7 // add 1 when the rules of any game or the packets change: only equal versions play together
#define SW 640
#define SH 480
#define BTN_END 64 // only the host (seat 0) can send it: stop the game, back to the lobby
#define BTN_SKIP (BTN_LEFT | BTN_RIGHT) // START on the how-to pages: no d-pad can press both at once
#define PARTY_MAX 10 // Adam, 2026-12-08. Only games that fit everyone in the room are picked
#define PARTY game_count // the last entry of the game list

typedef struct { uint16_t present, known; uint8_t in[MAXP]; } Row; // one frame: who is connected, and their buttons.
// On the frame someone appears, in[] holds the character they'd like to be instead.
enum { LOBBY, HOWTO, COUNT, PLAY, FINISH, RESULT, PODIUM, TEAMS };
// cursor: a place in pick_order. page: of the how-to. wait: frames they spent choosing a character
// cpu: nobody sits here, the game's demo() presses the buttons, the same on every Miyoo. Only the host adds them
typedef struct { uint8_t on, locked, cursor, ready, page, place, gain, side, cpu, pad; int16_t points, wait; } Seat;
typedef struct {
    int32_t frame, phase, timer, game, party, party_at, used, team_mode, split; // team_mode: 0 everyone for themselves, 1 random teams, 2 choose. split: who was blue last time
    int32_t focus, picking, pick, until; // the host's button in the lobby; 1: the game grid is open, 2: the CPUs, and its cursor; when the how-to ends by itself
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
int humans(const Room *r); // people without the CPUs
int grid_game(int at);                      // the game grid: Party Mode comes first
int grid_at(int game);
int grid_move(int at, int press);
int grid_who(int at, int press);               // the same for the 10 characters
void ui_pick(int at, int here, int tick); // here: people in the room. Games for fewer are grey
void ui_who(int at, int taken, int tick); // taken: a bit for every place in pick_order
void ui_picture(int game, int x, int y, int zoom, int tick); // 48x32, or twice that
void snow(int tick);

// the look of the menus (gfx.c)
void ui_page(const char *title, int tick);
void ui_card(int y, int on);
int ui_tag(int left, int cy, const char *t, int color);
void ui_arrow(int cx, int cy, int up, int color);
void ui_face(int chr, int x, int y);
int ui_wrap(int left, int cy, int w, const char *t, int ink);
void ui_hint(const char *t);
