// The room everyone is in: the lobby, the running game, results and Party Mode. This whole struct is what rollback copies.
#pragma once
#include <stddef.h>
#include "park.h"
#define PARK_VERSION 25 // add 1 when the rules of any game or the packets change: only equal versions play together
#define SW 640
#define SH 480
// What a Miyoo sends the room (Row.in) is 16 bits: the game's buttons (GAME_KEYS), or one of these, which are never a game's button
#define BTN_PAUSE 1024 // START in a game: anyone who plays stops it for everyone ...
#define BTN_GO 2048    // ... and they or whoever has the host's powers (Room.boss) let it go on
#define PARTY_MAX 10 // Adam, 2026-12-08. Only games that fit everyone in the room are picked
#define PARTY game_count // the last entry of the game list
#define ENDLESS 64 // a "choice" in the game picker is a game or PARTY, plus this for the endless version. Most functions here take a choice
#define BTN_TAB 2048 // only the picker at the cabinet sends it, with LEFT or RIGHT: the L and R buttons in the game picker and among the CPUs
#define BTN_WISH 3072 // anyone on the park map sends it with a game: "I want to play this". It says the whole wish, so hearing it twice changes nothing
#define WISH(c) (BTN_WISH | ((c) & 31) | ((c) & ENDLESS ? 32 : 0))
#define NO_WISH (BTN_WISH | 62) // takes it back
#define HOLD_GO 90 // frames whoever has the host's powers holds A to go on without the others
// A Miyoo's command to the room instead of its buttons (0145), for a few frames; only the first frame counts. Never a button, and 0xFFFF isn't one either.
// BTN_CMD | an ORDER_ below: what whoever has the host's powers (Room.boss) decided, when that isn't the room starter (who sends Row.order)
#define BTN_CMD 0x4000
#define IS_CMD(b) (((b) & 0xC000) == BTN_CMD)
#define CMD_WHO (BTN_CMD | 0x100)  // START > Change character: back to "Who are you?"
#define CMD_TREE (BTN_CMD | 0x200) // START > Go to the tree: next to the game cabinet
#define CMD_BREAK (BTN_CMD | 0x300) // START > Take a break (0148): a CPU plays for them in this game and every next one, on the map they sit on a bench. Any button brings them back
#define CMD_TAKE (BTN_CMD | 0x400)  // held A for HOLD_GO frames: goes on for a picker or boss who pressed nothing for a long time (0148, see can_take())
#define CMD_ALIVE (BTN_CMD | 0x500) // a button in a menu, the records or a top 5, which the room never sees: only counts as "pressed something" for IDLE_ (core.c, at most every 5 s)
#define IDLE_CABINET 3600 // 0148: frames without a button from the picker before someone else at the cabinet may hold A to go on for them (60 s)
#define IDLE_BOSS 1800    // ... and from the boss on a screen that waits for them (30 s)
#define IDLE_READY 3600   // ... the how-to and the teams screen when the boss is ready and waits for someone slow like everyone else (60 s)
#define GHOST 3600        // frames a place on the park map stays after its Miyoo went silent (net.c frees it, 0148)
#define GHOST_BREAK 36000 // ... and a place on a break (Seat.brk): 10 minutes, a Miyoo put down on a break may sleep and wake again
enum { TAB_ALL, TAB_VERSUS, TAB_TEAMS, TAB_TOGETHER, TAB_ENDLESS, TABS };

typedef struct { uint16_t present, known, away, order, lag; uint16_t in[MAXP]; } Row; // one frame: who has a seat, who of them is silent, what the room starter decided or relays, the button delay (Match.lag), and everyone's buttons.
// What whoever has the host's powers can decide about a seat (+ its number): a CPU plays for them, out of the room, out of this game. And: back to the park, don't wait on this screen.
// ORDER_MINE (only the room starter): all the silence is its own fault
enum { ORDER_CPU = 0x10, ORDER_REMOVE = 0x20, ORDER_WITHOUT = 0x30, ORDER_LOBBY = 0x40, ORDER_GO = 0x50, ORDER_MINE = 0x100 };
// On the frame someone appears, in[] holds the character they'd like to be instead.
enum { LOBBY, HOWTO, COUNT, PLAY, FINISH, RESULT, PODIUM, TEAMS }; // LOBBY: the park map (0145)
enum { EXTRA_GAME = 1, EXTRA_PARTY }; // Seat.extra
#define DECIDERS 3 // a Team Party that is still tied after this many Deciders ends in a tie
// cursor: a place in pick_order. page: of the how-to. wait: frames they spent choosing a character
// cpu: nobody sits here, the game's demo() presses the buttons, the same on every Miyoo. Only the picker at the cabinet adds them
// stand: a CPU plays for this person until they are back. helped: one did in this game. drops: how often they were gone in this game
// keep, mute: after a pause, see thaw()
// wish: the choice they want to play + 1, 0: none. extra: a CPU the room added to even out the teams: 1 for one game (GameDef.balance, .add_up), gone again in the lobby;
// 2 for a whole Team Party (EXTRA_PARTY), gone in the lobby after it. shown: 0 never on the park map yet ("NAME joined!" when they appear), 1 on it, 2 choosing a character again.
// late: joined during "GAME starts in 3..." or the teams screen (0145): not in that game, they walk the map and play the next one. played: played a game of this Party Mode
// (a Team Party's win only counts for them). rest: a CPU plays for them (stand) and the map sat them on a bench (sit_down()), so back() stands them up.
// brk: on a break they took or were put on (0148, take_break()): only their button brings them back, never a reconnection (a CPU that stands in for a lost
// connection goes when it is back). pad: always 0
typedef struct { uint8_t on, locked, cursor, ready, page, place, gain, side, cpu, stand, helped, drops, keep, extra, shown, late, played, rest, brk, pad; uint16_t mute; int16_t points, wait, wish; } Seat; // no gaps between the fields, or the copies differ
// Someone on the park map (0145): cell by cell, like single player. cx, cy: the cell they stand on or walk to (32x32 cells of 16 px); left: tenths of a pixel to go
// to get there. face: FACE_... run: B was held this frame. step: frames walked, for the picture. puff: frames left of the snow puff they appeared in (less than 0: the puff
// they left in, where they stood). rest: a CPU's wait. sit: the bench they sit on + 1. Their snowball: ball, frames it flies (less than 0: frames its splat still lies on
// the snow at bx, by); bx, by: where it left the hand, in map pixels; bface: which way; blen: how far, in pixels; hit: who it hits + 1. splat: frames a snowball's splat stays on them
typedef struct { int16_t cx, cy, left, face, run, step, puff, rest, sit, ball, bx, by, bface, blen, hit, splat; } Walker;
enum { FACE_DOWN, FACE_UP, FACE_LEFT, FACE_RIGHT };
#define CAB_X 15 // the game cabinet's cell, in front of the Christmas tree. A wall
#define CAB_Y 17
typedef struct {
    int32_t frame, phase, timer, game, party, party_at, used, team_mode, split; // team_mode: 0 everyone for themselves, 1 random teams, 2 choose. split: who was blue last time
    int32_t focus, picking, pick; // the picker's button at the cabinet; 1: the game grid is open, 2: the CPUs, 3: Party Mode's settings (0142), and its cursor (a choice, a place in pick_order, or the settings' row). On the teams screen pick is the seat the boss moves
    int32_t endless, tab, run, crew, bots, size; // the endless version is chosen; the picker's tab; this run's number, its characters and which of them are CPUs (bits), how many
    int32_t again, sure; // a single game's results: the boss's choice, 1 "Play again" (the same game, teams, CPUs and settings), 0 "Back to the park" (0134; 1 first, 0145). sure: the second question is open
    int32_t deer, glow; // the reindeer someone petted (1 or 2), 0: none; frames its nose still glows
    int32_t picker, boss, starting, kick; // 0145. picker: who has the game cabinet open (seat + 1), 0: nobody. boss: the seat with the host's old powers (who picked the game, or the next
                                          // one by seat when they drop). starting: frames left of "GAME starts in 3...". kick: the boss removes this seat + 1: the room starter's Miyoo does it
    int32_t server;                       // 0147: a Park server runs the room. Nobody has its seat: seat 0 is a person like any other (or empty), and the boss may remove them too
    int32_t poof, poof_x, poof_y;         // a CPU that gave its seat to someone who joined: frames left of its puff of snow, and where (map pixels, the feet's middle)
    int32_t party_teams, tally[2], decider; // Team Party (0142): Party Mode's Teams setting, 0 everyone for themselves, 1 random teams, 2 choose; each team's party points; Deciders played so far
    int32_t gone, wait, pause, thaw, excuse; // who is silent (bits), for whom the game waits, who paused it (seat + 1), frames left of the 3-2-1 after it, frames in which being gone doesn't count
    int32_t news, news_who, news_at, news_by; // the last thing to tell everyone, about which character, and when. news_by: a second character ("Adam goes on for Charly")
    int32_t idle, idle_of;                   // 0148: frames without a button from whoever moves things on now (the picker at the cabinet, else the boss), and who that is (seat + 1)
    Walker walk[MAXP];
    Seat seat[MAXP];
    uint16_t last[MAXP];
    Match m;
    _Alignas(8) uint8_t state[GAME_BYTES];
} Room;

extern const GameDef *games[]; // screens.c may put a copy of a game here, to show what a game's new fields look like
extern const int game_count;
extern const int8_t pick_order[10];
extern uint16_t small[GW * GH], screen[SW * SH];
void scale(void);
void room_start(Room *r, uint32_t seed, int game);
void room_step(Room *r, const Row *row);
void room_draw(const Room *r, int me);
int news_width(const Room *r); // the news line's width in pixels, 0: none
int room_song(const Room *r);
int lobby_size(int game);
const char *game_name(int game);
const char *game_goal(int game);
int people(const Room *r);
int humans(const Room *r); // people without the CPUs
int in_game(const Room *r);                    // 3-2-1, the game or Finish!: START and lost connections pause it
int waits(const Room *r);                      // whom everyone waits for now (bits)
const char *who_are(const Room *r, int mask);  // "Adam", "Adam and Ella", "3 people"
int hold_on(const Room *r, int me, int time, int held, int press); // the boss holds A on a screen that waits: how long now, at most HOLD_GO
int on_map(const Room *r, int p);              // p walks on the park map now: in the lobby, or not in the game that is on (0145)
int can_take(const Room *r, int p);            // 0148: p may hold A to go on for the picker or boss, who pressed nothing for a long time (CMD_TAKE)
int parked(const Room *r, int p);              // p is a person who isn't in the game that is on, if any (net.c frees such a place after GHOST silent frames, 0148)
int at_cabinet(const Room *r, int p);          // p stands in front of the game cabinet, facing it
int room_fits(const Room *r, int choice);         // the room isn't too big for it: games that don't fit are gray in the list
int again_fits(const Room *r);                 // a single game's results: "Play again" can be chosen, the room still fits the game
int fit(const Room *r);                        // "here" for grid_list() in a room
int top_wish(const Room *r);                   // the choice most guests want, -1: none
int choice(const Room *r);                     // what the room plays, Party Mode also in the middle of it
int least(int choice);                         // the fewest people
int grid_list(int tab, int here, int *out);    // the choices on a tab that fit this many people (0: any). Party Mode comes first. At most 48
int grid_move(int tab, int here, int at, int press); // at and the answer are choices
int grid_who(int at, int press);               // the same for the 10 characters
void ui_pick(const Room *r, int me, int at, int tab, int here, int filter, int list, int tick); // r: whose wishes to show, or NULL. here: hide games for fewer people. filter: this is before the room, X changes it. list: whose high score, see score_list()
// Records, kept on every Miyoo that played: high scores of the endless games, and everyone's wins in the others. Not part of the room: only for drawing and core.c
void scores_load(const char *path);
int scores_add(const Room *r, int me);         // after a game, once. me: this Miyoo's seat. Returns an endless run's new place in this Miyoo's top 5, or -1
int score_list(int size, int cpus);            // the top 5 for this many people; size 0: the best of all (-1)
int scores_best(int game, int list, int *where); // 0: none yet. where: the list it is in, or NULL. game | BESTS: the personal bests (the best of the lists' first places)
void ui_scores(int game, int list, int tick);  // a top 5. list: 0 to SCORE_LISTS - 1
#define SCORE_LISTS 9
int scores_party(const Room *r, int me);        // on Party Mode's podium, once: counts the winner's Party win (Team Party: everyone on the winning team, not CPUs). Returns how many they have now
                                               // (Team Party: this Miyoo's person, if on the winning team, else the team's first person), 0: none counted
int team_party(const Room *r);                 // 1: a Team Party is on (0142)
#define BESTS 128 // with a game for ui_scores() and scores_best(): its personal bests (GameDef.best), not the endless top 5
enum { REC_ENDLESS, REC_WINS, REC_BESTS, REC_TABS }; // the records page's tabs
int record_count(int tab);                     // the records page: every endless game, every game you can win (and Party Mode first), or every game with bests
int record_game(int tab, int at);              // a choice: | ENDLESS, | BESTS, or PARTY
void ui_records(int tab, int at, int me_chr, int tick);
void ui_tabs(const char *const *tabs, const uint16_t *color, int n, int at); // a tab bar on top, L and R
void ui_who(int at, int taken, int tick); // taken: a bit for every place in pick_order
void ui_picture(int game, int x, int y, int zoom, int tick); // 48x32, or twice that
void ui_park_picture(int x, int y);                         // 48x32: the park round the tree, for the room cards
void snow(int tick);
extern uint32_t ui_bars;
extern int ui_browse, ui_browse_tab, ui_hold; // someone looks through the games without picking (or watches the picker): the choice under their cursor (-1: closed) and the tab, only on this Miyoo. ui_hold: see hold_on()
void ui_signal(int x, int y, int level);

// the look of the menus (gfx.c)
void ui_page(const char *title, int tick);
void ui_card(int y, int on);
void ui_card_short(int y, int on);
int ui_tag(int left, int cy, const char *t, int color);
void ui_arrow(int cx, int cy, int up, int color);
void ui_face(int chr, int x, int y);
int ui_wrap(int left, int cy, int w, const char *t, int ink);
void ui_hint(const char *t);
void ui_key(int cx, int cy, char key);        // a button's picture, 11 pixels: 'A', 'B' or '+'
extern int ui_hint_wide;
void marks(int who);
