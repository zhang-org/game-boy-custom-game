// The room everyone is in: the lobby, the running game, results and Party Mode. This whole struct is what rollback copies.
#pragma once
#include <stddef.h>
#include "park.h"
#define PARK_VERSION 9 // add 1 when the rules of any game or the packets change: only equal versions play together
#define SW 640
#define SH 480
#define BTN_END 64 // only the host (seat 0) can send it: stop the game, back to the lobby
#define BTN_SKIP (BTN_LEFT | BTN_RIGHT) // START on the how-to pages: no d-pad can press both at once
#define PARTY_MAX 10 // Adam, 2026-12-08. Only games that fit everyone in the room are picked
#define PARTY game_count // the last entry of the game list
#define ENDLESS 64 // a "choice" in the game picker is a game or PARTY, plus this for the endless version. Most functions here take a choice
#define BTN_TAB 128 // only the host sends it, with LEFT or RIGHT: the L and R buttons in the game picker
enum { TAB_ALL, TAB_VERSUS, TAB_TEAMS, TAB_TOGETHER, TAB_ENDLESS, TABS };

typedef struct { uint16_t present, known; uint8_t in[MAXP]; } Row; // one frame: who is connected, and their buttons.
// On the frame someone appears, in[] holds the character they'd like to be instead.
enum { LOBBY, HOWTO, COUNT, PLAY, FINISH, RESULT, PODIUM, TEAMS };
// cursor: a place in pick_order. page: of the how-to. wait: frames they spent choosing a character
// cpu: nobody sits here, the game's demo() presses the buttons, the same on every Miyoo. Only the host adds them
typedef struct { uint8_t on, locked, cursor, ready, page, place, gain, side, cpu, pad; int16_t points, wait; } Seat;
typedef struct {
    int32_t frame, phase, timer, game, party, party_at, used, team_mode, split; // team_mode: 0 everyone for themselves, 1 random teams, 2 choose. split: who was blue last time
    int32_t focus, picking, pick, until; // the host's button in the lobby; 1: the game grid is open, 2: the CPUs, and its cursor (a choice, or a place in pick_order); when the how-to ends by itself
    int32_t endless, tab, run, crew, bots, size; // the endless version is chosen; the picker's tab; this run's number, its characters and which of them are CPUs (bits), how many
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
int choice(const Room *r);                     // what the room plays, Party Mode also in the middle of it
int least(int choice);                         // the fewest people
int grid_list(int tab, int here, int *out);    // the choices on a tab that fit this many people (0: any). Party Mode comes first. At most 48
int grid_move(int tab, int here, int at, int press); // at and the answer are choices
int grid_who(int at, int press);               // the same for the 10 characters
void ui_pick(int at, int tab, int here, int filter, int tick); // here: hide games for fewer people. filter: this is before the room, SELECT changes it
// High scores of the endless games, kept on every Miyoo that played. Not part of the room: only for drawing and core.c
void scores_load(const char *path);
void scores_add(const Room *r);                // after a run; the same run counts once
int scores_best(int game, int size, int cpus); // 0: none yet
void ui_scores(int game, int list, int tick);  // list: 0 to 8, see room.c
#define SCORE_LISTS 9
void ui_who(int at, int taken, int tick); // taken: a bit for every place in pick_order
void ui_picture(int game, int x, int y, int zoom, int tick); // 48x32, or twice that
void snow(int tick);
extern uint32_t ui_bars;
void ui_signal(int x, int y, int level);

// the look of the menus (gfx.c)
void ui_page(const char *title, int tick);
void ui_card(int y, int on);
int ui_tag(int left, int cy, const char *t, int color);
void ui_arrow(int cx, int cy, int up, int color);
void ui_face(int chr, int x, int y);
int ui_wrap(int left, int cy, int w, const char *t, int ink);
void ui_hint(const char *t);
