// Christmas Park multiplayer: what every game uses. Read this and games/clock.c (the example) before writing a game.
//
// RULES. All Miyoos run the same game from the same buttons, and replay a few frames whenever a button arrives late:
// - step() may only use the state and the Match. No floats, clocks, rand(), static or global variables, or pointers in
//   the state. Random numbers: rnd(m, n). Fixed point: ONE is 1 pixel; watch for overflow (int64_t when multiplying).
// - The state starts as zeros and must fit in GAME_BYTES. It is copied often, so keep it small.
// - draw() and everything it calls only reads. "me" (your seat, or -1 if you only watch) changes the picture, never the rules.
// - A player can disappear at any moment (m->here[p] becomes 0). The game must go on and end without them.
// - Nothing ends, serves or plays because people do nothing: it waits for them, like on a couch (decision 0127). A real clock, like a round's time limit, is fine.
//   At the end set m->over.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "assets/assets.h"

#define GW 240 // the picture; x 0 is left, y 0 is the top
#define GH 180
#define MAXP 10
#define OWN_NONE (-1000000) // m->own[p] for someone with no number of their own (Reindeer Relay: never ran a leg)
#define ONE 256
#define GAME_BYTES 6144

enum { BTN_LEFT = 1, BTN_RIGHT = 2, BTN_UP = 4, BTN_DOWN = 8, BTN_A = 16, BTN_B = 32, BTN_L = 64, BTN_R = 128, BTN_X = 256, BTN_Y = 512 }; // L and R: the shoulder buttons. X is above A, Y left of it (version 14, 0132)
#define GAME_KEYS 1023 // every button a game can get: the d-pad, A, B, L, R, X and Y. held and pressed are 16 bits: never keep them in a uint8_t
enum { ADAM, CHARLY, BILLY, BO, CHERRY, LILLIAN, CHENG, ELLA, AIDEN, ALYSSA };
#define EVERYONE -1

typedef struct { int32_t id, tick, who; } Noise;
typedef struct {
    // the game reads these
    uint32_t seed;
    int32_t tick;           // frames since GO (0 in the first step), 60 a second
    int32_t players;        // how many started
    uint8_t here[MAXP];     // 1: in this game and still connected. Seats can have gaps: always loop to MAXP
    uint8_t who[MAXP];      // character id, everyone different
    uint16_t held[MAXP];    // buttons down now (0 for someone who left)
    uint16_t pressed[MAXP]; // buttons that went down this frame
    int32_t teams;          // 1: this time it's played in two teams (only if the game's .teams allows it)
    uint8_t team[MAXP];     // 0 red, 1 blue. Random teams are at most one apart, but teams chosen by hand can be uneven (1 against 4, 0132; with .add_up or in a Team Party at most half of who fits on a team, or the host can't start (0143), and CPUs even them out as long as they fit); people can leave.
                            // Team Party (0142): every game of the party is played in the party's teams, also 1 v 1 (2 people) in a TEAMS_CAN game
                            // At least one on each team at the start. The game gives a team's people the same score
    uint8_t lag[MAXP];      // BUTTON DELAY (0134): how many frames late person p's buttons reach the game in this frame. A press in m->pressed[p] now was made
                            // m->lag[p] frames ago on their Miyoo, when they saw the picture of frame m->tick - m->lag[p]. 0 for CPUs and for people a CPU plays for;
                            // 0 to 6 for people (the host raises it on a slow connection, for everyone the same). Part of the synced frame, the same on every Miyoo,
                            // so step() may use it like the buttons. Use it to judge timing fairly ("was A on time?"), see LAG below. Never use it for anything else
    int32_t endless;        // 1: the endless version (only if the game has .endless). Everyone together, no goal and no time limit
    int32_t boss;           // the seat with the host's powers (0145: who picked the game, or the next one by seat when they drop), set by the room
                            // before every step. A game screen that one person moves on (Ping Pong's "Hold A: Pair the rest") listens to this seat.
                            // It may not be in the game (m->here[boss] 0): then nobody has that power. 0 in the how-to's demo
    // the game writes these
    int32_t score[MAXP];    // versus: higher is better, equal is a shared place. Keep it right at all times: if people leave, it counts
    int32_t shown[MAXP];    // the number next to each place on the results page, when the GameDef has .shows = SHOWS_NUMBER, SHOWS_TIME or SHOWS_SECONDS.
                            // Only for showing: the places still come from score. Keep it right at the end (best: at all times)
    int32_t own[MAXP];      // team games: each person's own part (goals, points, pulls, cookies, hits...), when the GameDef has .own. Bigger is better. The results page lists
                            // every team's people under the team's total, best first, each with this number. Only for showing. Keep it right at the end (best: at all times).
                            // OWN_NONE: this person has no number (shown as "-", listed last, not in the team's sum). Together games with .own list it too, best first
    int32_t stars;          // together: 0 to 3, how well everyone did
    int32_t points;         // endless: the score you reached together. It never goes down; keep it right at all times
    int32_t over;           // set to 1 when the game has ended. The shared code then shows "Finish!" over your last picture, and the places
    Noise noise[16];        // the sounds of the last frames: only the newest 16 are kept
    int32_t next_noise, clock;  // for sfx()
    int32_t luck;               // another number every game, and it stays the same during one: good for a CPU's luck
} Match;

// The endless version of a game: harder and harder until the game itself beats you, also very good players and CPUs. It never ends because nobody presses anything
typedef struct {
    const char *goal;       // like GameDef's
    const char *how[3];     // like GameDef's; how[0] NULL: the same lines
    const char *unit;       // what the points are: "rows", "m". Shown behind the number
    int min;                // the fewest people (CPUs count): 1 or 2
    int only;               // 1: outside Party Mode the game is always endless
} Endless;
typedef struct {
    const char *name;       // at most 16 letters
    const char *goal;       // one line of at most 165 pixels (about 28 letters), for the game list, the lobby and the how-to card
    const char *how[3];     // how-to lines, at most 34 letters each. A button first, then a colon: "A: Jump", "+: Move", "L/R: Shield"
    int max, together, song, size;
    void (*start)(void *state, Match *m);
    void (*step)(void *state, Match *m);
    void (*draw)(const void *state, const Match *m, int me);
    int teams;              // TEAMS_CAN: the host may choose teams (3 or more people). TEAMS_ALWAYS: always two teams
    // For the game picker and the how-to pages. Both may be missing
    void (*icon)(int x, int y, int tick); // a 48x32 picture of the game, x, y is the top left: draw ONLY inside it, few and big shapes, something moves a little
    int (*demo)(const void *state, const Match *m, int p, int line); // buttons for person p in a game that plays itself on the how-to page: line 0 to 2
                                          // shows off how[line] every second or so (the game goes on when the line changes, every 3 seconds), line -1 is normal play. Like step(): whole numbers, no statics. 4 people play
    int (*cpu)(const void *state, const Match *m, int p); // buttons for a CPU player, after demo in the list. Runs on every Miyoo and again after a correction: only whole numbers,
                                                          // no statics, nothing but state and m. "Luck" comes from a hash of m->seed, m->tick and p, never from rnd()
    const Endless *endless; // NULL: it has no endless version
    int charge;             // 1: letting go of A or B shoots. Then one that was let go during a pause stays down until it's pressed again
    // The results page (versus and teams): a number next to each place. Missing: nothing
    int shows;              // SHOWS_...: what the number is, see below
    const char *unit;       // behind the number: "points", "goals", "off". "1 point" loses the s by itself. NULL: just the number
    int (*result)(const void *state, const Match *m, int p, char *t, int size); // instead of .shows: write anything short (at most 50 px) for person p. 0: nothing
    int balance;            // 1: when played in random teams, the room adds a CPU to the smaller team so both are the same size (if one fits in .max), and takes it away after.
                            // Not when the host chose the teams by hand: then uneven teams are on purpose (but see .add_up). A game's own help for the smaller team stays
    int unused;             // BTN_A and/or BTN_B if the game never uses that button: the how-to picture of the Miyoo leaves it out. All four directions: no D-pad
    const char *own;        // team games: the unit of m->own[p], "goals", "points", "cookies". NULL: the people have no number of their own (see TEAM RESULTS below)
    int own_time;           // 1: m->own[p] is a time in frames, smaller is better, shown like "12.4 s" (Reindeer Relay's splits, 0134). OWN_NONE still shows "-", last
    int even;               // 1 (with TEAMS_ALWAYS and .balance): the teams are always the same size, so always random teams; nobody chooses by hand (Curling: 1 v 1 or 2 v 2, 0134)
    const char *team_goal;  // played in teams: another goal and how-to lines (Ice Bumpers, 0137). NULL / team_how[0] NULL: the same ones. demo() gets the line of these
    const char *team_how[3];
    // Records and the results page (0140), see RECORDS and FUN LINE below. All may be missing
    int best;               // BEST_...: the number that is a person's result in this game, for their personal bests. 0 (BEST_NONE): the game has no bests
    int best_low;           // 1: smaller is better (Find the Elf: the fewest clicks)
    int best_time;          // 1: the number is a time in frames, smaller is better, shown "42.17 s". Not needed with BEST_SHOWN and SHOWS_TIME, or BEST_OWN and .own_time
    const char *best_unit;  // behind the number: "lanes", "m", "%". NULL: .own for BEST_OWN, otherwise .unit
    int (*best_of)(const void *state, const Match *m, int p); // instead of .best: person p's number, 0 or less: none this time. Only reads, like draw()
    int (*fun)(const void *state, const Match *m, char *t, int size); // one short line about this game for its results page: "Longest rally: 14". 0: none
    int add_up;             // 1: the team version adds everyone's numbers up (0142, see ADDING UP below). The room then always evens the teams with CPUs, also when
                            // the host chose them by hand (at most (.max + 1) / 2 on a team, or the teams screen won't start, 0143), and the team's total on the results page is m->score with the unit .own
    int duel;               // 1 (with TEAMS_ALWAYS): 2 people play plain 1 v 1, everyone for themselves, no teams screen; 3 or more always play in teams (Ping Pong, 0146)
    int (*team_result)(const void *state, const Match *m, int team, char *t, int size, int brief); // the number at the top of a team's column on the results page, instead of
                            // .shows/.result/.own (Ping Pong: "3 wins", 0146). brief: without the unit, it's tight. 0: nothing. Only reads, like draw()
    int cut_names;          // 1: the team results page never drops the words of a person's number (brief): a name too long for the column is cut instead, "Cher." (Ping Pong's "lost 2-5", 0146)
} GameDef;
enum { TEAMS_NO, TEAMS_CAN, TEAMS_ALWAYS };
enum { BEST_NONE, BEST_SCORE, BEST_SHOWN, BEST_OWN }; // GameDef.best: m->score[p], m->shown[p] or m->own[p]
// SHOWS_SCORE: m->score[p], "12 points". SHOWS_NUMBER: m->shown[p] the same way. SHOWS_TIME: m->shown[p] is a time in frames, smaller is better: the best one
// shows "42.17 s", the others the gap "+0.42 s"; 0 or less: "-" (didn't finish). SHOWS_SECONDS: m->shown[p] frames as "0.42 s" + unit, like "0.42 s off"
enum { SHOWS_NOTHING, SHOWS_SCORE, SHOWS_NUMBER, SHOWS_TIME, SHOWS_SECONDS };
// TEAM RESULTS (version 14, 0132). When a game is played in teams, the results page has a column per team (red left, blue right):
// - at the top the team's total: what .shows/.result gives for the team's first person (so in teams make it the TEAM's number, the same for all of
//   them, like the score), or, with SHOWS_NOTHING and no .result, the sum of the team's m->own[] with the unit .own;
// - under it everyone on the team, best m->own[p] first, each with "3 goals". Without .own: each with .shows/.result as before.
// Fits 10 people and uneven teams (9 against 1). Example, Ice Hockey: .shows = SHOWS_SCORE, .unit = "goals", .own = "goals", and in step()
//     g->score[t]++; for (int q = 0; q < MAXP; q++) if (m->team[q] == t) m->score[q] = g->score[t]; // the team's goals
//     if (shooter >= 0) m->own[shooter]++;                                                         // and who scored it
// Versus (not in teams) the page is as before: .own isn't used.
// ADDING UP (0142): team versions of versus games (.teams = TEAMS_CAN, .add_up = 1, .own = "points"). Played alone, nothing changes: keep the old rules, score,
// shown and .shows exactly as they were (.shows/.result are only used for versus then). In teams, every person's own number goes in m->own[p], and after
// every change team_sum(m) gives everyone their team's total as m->score (the places come from it, as always). The teams are always the same size
// (the room adds CPUs), so adding up is fair. The results page shows the total with .own's unit at the top, and everyone's m->own under it. Examples:
//     Points games (Penguin Slide):   if (m->teams) { m->own[p] = g->points[p]; team_sum(m); } else m->score[p] = g->points[p];
//     Races (Sled Race), at the line: if (m->teams) { m->own[p] = place_points(m, ++g->finished); team_sum(m); }  // 1st of 6 gets 6, 2nd 5 ... last 1; never finished: 0
//     Distance (Road Crossing):       if (m->teams) { m->own[p] = g->lanes[p]; team_sum(m); }
//     Survival (Snowball Dodge):      a round ends when team_count(m, t) of those still in is 0 for a team; count it yourself from the state (team_count counts m->here)
// team_sum() and place_points() only read and write the Match, with whole numbers: fine in step(). Both only make sense when m->teams is 1.
// RECORDS (0140). Each Miyoo keeps its own person's bests, a top 5 per crowd size (like the endless games), on the Records page's Bests tab.
// A game with a clear number says which one with .best (or .best_of): after a game that was played to the end, this Miyoo's person's number goes in,
// if it is more than 0 (or not OWN_NONE) and no CPU played for them. A new first place gets a "Best!" tag next to their number on the results page.
// Wins are counted by the room itself: nothing to do. Examples:
//     Ice Hockey (the goals you scored):        .best = BEST_OWN                       ("goals" from .own)
//     Sled Race (SHOWS_TIME, a time in frames): .best = BEST_SHOWN                     (a time, smaller is better, by itself)
//     Find the Elf (fewest clicks):             .best = BEST_SHOWN, .best_low = 1, .best_unit = "clicks"
//     Road Crossing (lanes, kept in the state): .best_of = lanes, .best_unit = "lanes"  with  static int lanes(const void *s, const Match *m, int p) { return ((const Crossing *)s)->lanes[p]; }
// FUN LINE (0140): .fun writes one short line about the game that just ended, shown on its results page in every mode (versus, teams, together, endless):
//     static int fun(const void *state, const Match *m, char *t, int size) { const Pong *g = state; if (g->longest < 3) return 0; snprintf(t, size, "Longest rally: %d", g->longest); return 1; }
// At most 200 pixels (text_width; test.c warns), plain and short. Count what it needs in step() (state only, like everything else), e.g. g->longest = max(g->longest, g->rally).
// fun() only reads, like draw(). It may name people: names[m->who[p]]. When there are more lines than room, the page shows them in turns. Return 0 when there is nothing worth saying.
// OWN NUMBERS in together games: .own and m->own[p] (see TEAM RESULTS) list everyone with their number, best first, also there.
// LAG (0134). Rollback hides the wait for the others' buttons, but a slow connection makes the host add a delay to everyone's buttons (net.c,
// DELAY_MAX): a press counts a few frames after it was made. For a timing judgement, judge it by the frame it was made:
//     if (m->pressed[p] & BTN_A) {
//         int early = m->lag[p];                         // frames between the press and now
//         int dist = g->ball_dist + early * g->ball_speed; // where the ball was when they pressed (keep it simple: go back along its path)
//         if (dist <= SWING_FAR) swing(g, p, dist);        // judged as if it arrived at once
//     }
// Automatic things (a CPU's swing, an automatic swing) need no lag: m->lag is 0 for CPUs. A game that keeps a few frames of history can look it
// up instead: history[(m->tick - m->lag[p]) % N]. m->lag[p] is at most LAG_MAX.
#define LAG_MAX 6
#define GAME(type) sizeof(type) // for size

// ---- for step()
int rnd(Match *m, int n);                       // 0 to n-1
void sfx(Match *m, int id, int who);            // SFX_..., for one seat or EVERYONE
int isin(int angle);                            // angle 0-255 is a full turn; result -256 to 256. Angle 0 is right, 64 is down (y grows down)
int icos(int angle);
int isqrt(int64_t v);
int iatan(int dy, int dx);                      // direction as an angle 0-255
int count_here(const Match *m);
void team_sum(Match *m);                        // in teams: everyone's m->score becomes their team's m->own added up (OWN_NONE counts 0). People who left still count. See ADDING UP
int place_points(const Match *m, int place);    // a finishing place (1 is first) as points: with N players (m->players) 1st gets N, 2nd N-1 ... at least 1. 0 or less: 0 (didn't finish)
static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
// A CPU's form in this game (0144): -2 (an off day) to +2 (good at this game), the same all game long, new every game.
// Mostly -1 to 1 (2 in 9 get -2 or +2), and 0 on average, so the CPUs together are as strong as before but differ from each other.
// Every cpu() uses it to make its own skill (reach, reaction, timing, mistakes) a bit better or worse: about 10 to 15% a step.
static inline int cpu_form(const Match *m, int p) {
    uint32_t h = ((uint32_t)m->luck ^ (uint32_t)(p + 1) * 2654435761u) * 2246822519u;
    h = (h ^ h >> 15) * 3266489917u; h ^= h >> 13;
    return (int)(h % 3) + (int)(h / 3 % 3) - 2;
}

// ---- for draw(). Everything is cut off at the picture's edge. Sprites and centered text: x, y is the MIDDLE.
#define RGB(r, g, b) ((uint16_t)((r) >> 3 << 11 | (g) >> 2 << 5 | (b) >> 3))
enum { WHITE, YELLOW, RED, BLUE, DARK, GREEN, GREY }; // text inks. DARK is for light boxes; on snow use DARK or RED. GREY: something on a light box you can't choose now
extern const uint16_t seat_color[MAXP], seat_shade[MAXP]; // everyone's own color (and a darker one), by seat
int color_of(const Match *m, int p);            // the team's color when playing in teams, otherwise seat_color. mini() uses it too
int shade_of(const Match *m, int p);
int team_count(const Match *m, int team);       // people still here
extern const char *const names[10];             // by character id
void fill(int color);
void rect(int x, int y, int w, int h, int color);            // x, y is the top left
void frame(int x, int y, int w, int h, int color);           // just the 1 pixel edge
void disc(int cx, int cy, int rx, int ry, int color);        // filled ellipse
void ellipse(int cx, int cy, int rx, int ry, int color);     // its edge
void line(int x0, int y0, int x1, int y1, int color);
void shade(int x, int y, int w, int h, int color, int amount); // mixes color in: amount 0 to 32
void backdrop(const Sheet *s, int scroll_x, int scroll_y);   // fills the screen, repeating the picture
void sprite(const Sheet *s, int frame, int cx, int cy, int flip);
void sprite_big(const Sheet *s, int frame, int cx, int cy, int flip, int zoom); // zoom 2, 3, ...
void sprite_flat(const Sheet *s, int frame, int cx, int cy, int flip, int color); // all in one color: ghosts, shadows, flashes
// Pixel art written in the code: rows of letters, all the same length, '.' is clear. Colors (capital = light):
// k black, w white, s snow blue, S pale blue, e grey, E light grey, r dark red, R red, o dark orange, O orange, y gold, Y yellow,
// g dark green, G green, b dark blue, B blue, p purple, P pink, n dark brown, N brown, t tan, T cream, c teal, C cyan
void art(const char *const *rows, int count, int cx, int cy, int flip);
int text_width(const char *t);
void text(int cx, int cy, const char *t, int ink);           // centered. 16 tall
void text_at(int left, int cy, const char *t, int ink);
void text_big(int cx, int cy, const char *t, int ink, int zoom);
void box(int x, int y, int w, int h);                        // Christmas Park's cream box with a border; w and h multiples of 8, at least 24. Text on it: DARK
void mini(const Match *m, int p, int frame, int cx, int cy, int flip, int me); // a 16x16 person with a ring in their color; yours has an arrow too
void person_tag(const Match *m, int p, int cx, int cy, int me);               // small colored dot with "YOU" if it's you

// art_mini frames. SIDE faces right, flip for left
enum { MINI_DOWN, MINI_UP = 3, MINI_SIDE = 6, MINI_WINDUP = 9, MINI_THROW = 12, MINI_HIT = 15, MINI_LYING, MINI_CHEER, MINI_ROLL };
// +1 and +2 are the two steps of walking. WINDUP and THROW: +0 down, +1 up, +2 side. ROLL: 4 frames to the right
// art_people frames: 0 down, 3 up, 6 side (+1, +2 walking), 9 sitting, 10 sitting sideways, 11 cheering
enum { MAN_DOWN, MAN_UP = 3, MAN_SIDE = 6, MAN_SIT = 9, MAN_SIDE_SIT, MAN_CHEER };
int walk_frame(int tick); // 0, 1, 0, 2: add it to a DOWN, UP or SIDE frame while walking
