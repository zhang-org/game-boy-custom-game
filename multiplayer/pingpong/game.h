// Ping Pong rules, from Christmas Park's Ping Pong (Medium). No drawing, sound, clocks or floats in here:
// the same buttons must always give the same Game on both Miyoos, because rollback copies and replays it.
#pragma once
#include <stdint.h>
#include "assets/assets.h"

#define ONE 65536 // fixed point: 1 pixel
#define PX(v) ((int32_t)((v) * ONE))
#define TABLE_W PX(44) // half width; x 0 is the middle
#define TABLE_L PX(36.5) // half length; z 0 is the net, player 0 stands at +z, player 1 at -z
#define FLOOR PX(-10)
#define CHARGE_FULL 24
#define SWING 12
#define SMASH 12
#define SMASH_CONTACT 2
#define SERVE_SWING 14
#define SERVE_TRACK 58
#define POINT_PAUSE 80
#define CHEER 50
#define TRAIL 9
#define QUIT_FRAMES 60

// Directions are as that player sees them: each is at the bottom of their own screen.
enum { BTN_LEFT = 1, BTN_RIGHT = 2, BTN_UP = 4, BTN_DOWN = 8, BTN_A = 16, BTN_B = 32, BTN_QUIT = 64 };
enum { PICK, SERVE, RALLY, POINT, DONE };
enum { SHOT_PLAIN, SHOT_POWER, SHOT_SMASH, SHOT_SERVE };
enum { MSG_NONE, MSG_YOUR_SERVE, MSG_DEUCE, MSG_THEY_SERVE, MSG_TOO_SLOW, MSG_PERFECT_SERVE, MSG_PERFECT_SPIN, MSG_STRONG, MSG_WEAK,
       MSG_PERFECT_SMASH, MSG_PERFECT_SHOT, MSG_SMASH, MSG_POWER, MSG_BLOCK, MSG_SMASH_WIN, MSG_ACE, MSG_NICE, MSG_MISSED, MSG_NET, MSG_OUT,
       MSG_BAD_SERVE, MSG_YOU_WIN, MSG_THEY_WIN };
enum { HINT_NONE, HINT_EARLY, HINT_LATE, HINT_POWER, HINT_TOO_EARLY };

typedef struct { int32_t x, z, h, vx, vz, vh, spin, dip; } Ball; // h 0 is the table top
typedef struct { int32_t x, z, h; } Spot;
typedef struct {
    int32_t cursor, ready;            // choosing a character (a place in pick_order)
    int32_t x, z;                     // as this player sees it: z is how far from the net
    int32_t moving, walk, swing, smash, serve_swing, paddle_side;
    Spot aim;                         // where the swing meets the ball (on the table, not as they see it)
    int32_t a_hold, b_hold, charging, charge; // charging: 1 forehand (A), -1 backhand (B)
    int32_t serve_dir;
    int32_t msg, msg_timer, msg_red, hint, hint_timer;
} Player;
typedef struct { int32_t id, tick, who; } Noise; // who: 1 player 0 hears it, 2 player 1, 3 both
typedef struct {
    uint32_t seed;
    int32_t tick, phase, timer, server, first, winner;
    int32_t score[2];
    Player p[2];
    Ball ball;
    int32_t hitter, bounces, hits, whiffed, shot, perfect, hold;
    int32_t aiming, wait_release, mark, target; // the serve bar; aiming: 1 A, 2 B
    int32_t serve_pending, serve_tx, serve_tz, serve_frames, serve_spin, serve_dip;
    int32_t freeze, shake, flash, burst, cheer, trail;
    Spot burst_at, history[TRAIL];
    Noise noise[4]; // the last sounds; in the state, so they survive a rollback
    int32_t next_noise;
    int32_t held[2], quit;
} Game;

extern const int8_t pick_order[10]; // character ids, left to right, two rows of five
void game_start(Game *g);
void game_step(Game *g, const int buttons[2]);
