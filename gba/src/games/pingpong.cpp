// Ping Pong: table tennis against a CPU opponent (one of the other characters).
//
// Seen from a 3/4 top-down angle: you stand at the bottom (seen from behind), the CPU at the top.
// The ball lives in 3D world coordinates:
//   x  left/right in pixels (0 = middle of the table)
//   z  depth in pixels along the table (0 = the net, negative = CPU side, positive = your side)
//   h  height in pixels above the table top (the floor is at -TABLE_HEIGHT)
// and is drawn at screen (x, z + NET_SCREEN_Y - h), with a shadow on the table or floor below it.
//
// Shots don't use free physics: every shot picks a landing spot and a flight time and solves for
// the velocity (and lengthens the flight until the ball clears the net). Spin bends the ball
// sideways while it flies and kicks it sideways when it bounces.
//
// How you play:
//   * Swings are automatic when the ball is in reach (a plain push back; taps of A/B do nothing).
//   * HOLD A (forehand, reaches further right, aims left) or B (backhand, reaches further left, aims
//     right) to charge a smash: you move slowly while charging, and LET GO when the ball is in front of
//     you. Left/Right aim it wider or closer. A full meter + good timing = PERFECT (hit-stop, flash,
//     shake, big crack).
//   * Serves bounce on your own side first. HOLD A (topspin, fast) or B (backspin, curves): a marker
//     climbs a bar and the ball is tossed; let go in the red box for a perfect serve. Left/Right aim.
//   * The CPU rates every shot you hit (power + how far it must run for the time it has): easy ones
//     get attacked, hard ones often get a slow high floater back (smash it!), very hard ones make it
//     miss. Before it hits, it turns its body to the side it will hit to: watch it.
//
// Training (pick it in the menu before a match) happens in the basement with a ball robot instead of
// an opponent. Serve practice: serve into the robot's net. Follow: the robot shoots every ball at you,
// so you only practise the timing of your swing. Random: it shoots all over the table, and turns its
// head just before, so you can see where the ball will go. It never ends: Start to change or quit.
//
// Ma Long (decisions 0040, 0059): once Ping Pong's Gold is earned (a win on Hard) and Bo has told you about him on the
// map, the table tennis legend MA LONG is the fourth choice on the menu's Level row. You play him in his own arena, a
// TV-broadcast hall with the family in the stands and one of them behind the TV camera (make_pingpong_arena.py). Just for fun, like the King of the Pond: no ornaments, goals or records. He smashes
// most balls, fast and with spin now and then; a hard shot of yours makes him lob, and a smash of his lob usually
// wins the point. Beat him once and he gives you his GOLDEN PADDLE: your paddle in every match from then on.
//
// Art: tools/art/make_pingpong.py and make_pingpong_basement.py -> graphics/pingpong/ (Ma Long and the golden
// paddle: make_pingpong_malong.py; his arena: make_pingpong_arena.py).
// Sounds: tools/music/sfx_pingpong.py.
#include "bn_bg_palettes.h"
#include "bn_blending.h"
#include "bn_color.h"
#include "bn_fixed.h"
#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_optional.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_palettes.h"
#include "bn_sprite_palette_items_font_pal_yellow.h"
#include "bn_sprite_text_generator.h"
#include "bn_sprite_ptr.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_vector.h"

#include "bn_music_items.h"
#include "bn_regular_bg_items_pingpong_arena.h"
#include "bn_regular_bg_items_pingpong_basement.h"
#include "bn_regular_bg_items_pingpong_btable.h"
#include "bn_regular_bg_items_pingpong_hall.h"
#include "bn_regular_bg_items_pingpong_table.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_pingpong_ball.h"
#include "bn_sprite_items_pingpong_bigball.h"
#include "bn_sprite_items_pingpong_dragon_body.h"
#include "bn_sprite_items_pingpong_dragon_head.h"
#include "bn_sprite_items_pingpong_hole.h"
#include "bn_sprite_items_pingpong_burst.h"
#include "bn_sprite_items_pingpong_digits.h"
#include "bn_sprite_affine_mat_ptr.h"
#include "bn_sprite_double_size_mode.h"
#include "bn_sprite_items_pingpong_flake.h"
#include "bn_sprite_items_pingpong_gpaddle.h"
#include "bn_sprite_items_pingpong_gsparkle.h"
#include "bn_sprite_items_pingpong_light.h"
#include "bn_sprite_items_pingpong_malong.h"
#include "bn_sprite_items_pingpong_vmeter.h"
#include "bn_sprite_items_pingpong_oball.h"
#include "bn_sprite_items_pingpong_paddle.h"
#include "bn_sprite_items_pingpong_robot.h"
#include "bn_sprite_items_pingpong_tally.h"
#include "bn_sprite_items_pingpong_tvcam.h"
#include "bn_sprite_items_pingpong_shadow.h"
#include "bn_sprite_items_pingpong_vbar.h"
#include "bn_sprite_items_pingpong_vmark.h"
#include "bn_sprite_items_pingpong_vzone.h"
#include "bn_sprite_items_crowd_adam.h"
#include "bn_sprite_items_crowd_aiden.h"
#include "bn_sprite_items_crowd_alyssa.h"
#include "bn_sprite_items_crowd_billy.h"
#include "bn_sprite_items_crowd_bo.h"
#include "bn_sprite_items_crowd_charly.h"
#include "bn_sprite_items_crowd_cheng.h"
#include "bn_sprite_items_crowd_cherry.h"
#include "bn_sprite_items_crowd_ella.h"
#include "bn_sprite_items_crowd_lillian.h"

#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_controls.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_text.h"
#include "sb_ui.h"

namespace
{
    // =============================================================================================
    // Tuning. Change one thing at a time, then replay.
    // =============================================================================================

    // ---- Match (the difficulty is picked in a menu before each match)
    constexpr int POINTS_TO_WIN = 5;            // first to this many points ...
    constexpr int WIN_BY = 2;                   // ... with a 2-point lead, like real table tennis
    constexpr int SERVE_SWITCH_EVERY = 2;       // the serve changes sides every this many points (every point at deuce)
    // Records: for each difficulty, the person with the most wins there (sb::record_win, win tally PINGPONG,
    // docs/decisions/0017-record-slots.md), e.g. "Hard: Ella 12 wins".

    // ---- The flip scoreboard on its candy-cane table (must match draw_scoreboard() in tools/art/make_pingpong.py):
    // four cards, your tens and units then theirs. The numbers are pingpong_digits sprites (frames 0-9 red for
    // you, 10-19 green for them), 8x16 with the number in the top-left corner, one pixel in from the card's edge.
    constexpr int SCORE_CARD_X[4] = { 4, 14, 27, 37 };     // left edge of each card (screen pixels)
    constexpr int SCORE_DIGIT_Y = 106 + 8 - 80;            // sprite centre y, Butano coordinates
    // The names board at the top ("Charly vs Ma Long"): the hall's plaque and the arena's broadcast bar both leave this
    // much room for the text (pixels; make_pingpong.py draw_plaque(), make_pingpong_arena.py). Wide enough for every
    // player x opponent pair with " vs " (the widest today: "Cherry vs Ma Long" and "Alyssa vs Ma Long", 108 px):
    // the dev ROM checks all of them when Ping Pong starts (`EV pingpong names widest ...`, CHECK FAIL names_board).
    constexpr int NAME_BOARD_WIDTH = 110;

    // ---- Ball physics (pixels and frames)
    constexpr bn::fixed GRAVITY = 0.08;         // pulls the ball down every frame (lower = floatier, slower)
    constexpr bn::fixed TABLE_BOUNCE = 0.8;     // vertical speed kept when bouncing on the table
    constexpr bn::fixed FLOOR_BOUNCE = 0.5;     // vertical speed kept when bouncing on the floor
    constexpr bn::fixed FLOOR_FRICTION = 0.7;   // sideways speed kept when bouncing on the floor
    constexpr bn::fixed NET_HEIGHT = 7;         // the ball must be higher than this to cross the net
    constexpr bn::fixed NET_MARGIN = 4;         // planned shots clear the net by at least this much
    constexpr int SHOT_MIN_FRAMES = 16;         // no shot is ever faster than this
    constexpr int SPIN_KICK = 14;               // a spinning ball jumps sideways this many frames' worth of spin when it bounces

    // ---- You
    constexpr bn::fixed PLAYER_SPEED = 1.6;     // left/right speed (pixels per frame)
    constexpr bn::fixed PLAYER_SPEED_Z = 0.8;   // up/down speed
    constexpr bn::fixed PLAYER_REACH_X = 22;    // auto-swing reaches balls this far to either side
    constexpr bn::fixed PLAYER_REACH_FRONT = 12;// ... this far in front of you (toward the net; a charged swing reaches
                                                //     CHARGE_REACH_FRONT more; the automatic swing waits: AUTO_HIT_FRONT)
    constexpr bn::fixed PLAYER_REACH_BACK = 6;  // ... and this far behind you
    // When you're not charging, the automatic swing waits until the ball is this close in front of you (it used to go at
    // PLAYER_REACH_FRONT, 12): later, so there's more time to start a charged hit (Adam, decision 0040). Same on every
    // level, Ma Long and training. The no-input bot check (SBT_PONG_BOT_NOCHARGE) still returns every ball.
    constexpr bn::fixed AUTO_HIT_FRONT = 4;
    constexpr bn::fixed WHIFF_MARGIN = 14;      // a ball this much beyond reach still makes you swing (and miss)
    constexpr int SHOT_BUFFER_FRAMES = 20;      // A/B tapped up to this many frames before contact still counts

    // Your shots: flight time in frames (lower = faster), landing depth (negative = CPU side),
    // landing x when aiming with Left/Right, and the "power" the CPU feels when returning it.
    constexpr int DRIVE_FRAMES = 40;            // tap A: fast drive
    constexpr int DRIVE_DEPTH = -26;
    constexpr int DRIVE_AIM_X = 30;
    constexpr int DRIVE_POWER = 40;
    constexpr int LOB_FRAMES = 64;              // tap B: soft lob, slow and high, aims wider
    constexpr int LOB_DEPTH = -18;
    constexpr int LOB_AIM_X = 38;
    constexpr int LOB_POWER = 8;
    constexpr int PLAIN_FRAMES = 50;            // no button: a plain push to the middle
    constexpr int PLAIN_DEPTH = -22;
    constexpr int PLAIN_POWER = 12;

    // ---- Charged shots (hold A or B, let go to hit). How fast the meter fills and how exact the timing
    // must be depend on the difficulty: see LEVELS below.
    constexpr int CHARGE_START_FRAMES = 8;      // hold A/B this long to start charging (shorter = a tap)
    constexpr bn::fixed CHARGE_MOVE_FACTOR = 0.4; // you move this much slower while charging
    constexpr bn::fixed CHARGE_REACH_STRONG = 6;// your forehand (A) reaches this much further right, backhand (B) left
    constexpr bn::fixed CHARGE_REACH_WEAK = 8;  // ... and this much less on the other side
    constexpr bn::fixed CHARGE_REACH_FRONT = 4; // charged swings reach a little further toward the net
    constexpr int TIMING_HINT_FRAMES = 45;      // how long "Early" / "Late" shows after a smash that wasn't PERFECT
    constexpr int PERFECT_CHARGE = 75;          // % of the meter needed for a PERFECT shot (the gold part)
    // Where a charged shot goes: forehand (A) to the LEFT side of the table, backhand (B) to the RIGHT.
    // Hold the same direction to go wider, the other direction to go closer to the middle.
    constexpr int SMASH_SIDE_X = 26;
    constexpr int SMASH_WOBBLE_PERFECT = 2;     // a PERFECT smash lands up to this far from where you aimed ...
    // Off balance: every smash the CPU has to deal with in a rally wears down its dive and its reading of your
    // wind-up, a step at a time, until the next point: a smash 1 step, a PERFECT one 2, and 1 more when it only
    // just got there. After TIRED_MAX steps it can't dive or read at all.
    constexpr int TIRED_MAX = 6;
    constexpr bn::fixed TIRED_STRETCH = 0.75;   // "only just got there": it needed this much of its time to run
    constexpr bn::fixed READ_SPEED = 0.4;       // the CPU drifts at this part of its speed while it reads your wind-up
    constexpr int SMASH_WOBBLE = 8;             // ... any other smash up to this far, always towards the middle
    constexpr int SMASH_WIDE_X = 38;
    constexpr int SMASH_NARROW_X = 12;
    constexpr bn::fixed SMASH_MIN_HEIGHT = 16;  // a charged hit on a ball this high is a SMASH, lower is a power drive
    constexpr int SMASH_SLOW_FRAMES = 34;       // smash flight time with an empty meter ...
    constexpr int SMASH_FAST_FRAMES = 20;       // ... and with a full one
    constexpr int POWER_SLOW_FRAMES = 40;       // same for a power drive (low ball)
    constexpr int POWER_FAST_FRAMES = 27;
    constexpr int PERFECT_FRAMES_BONUS = 4;     // a PERFECT shot is this many frames faster still
    constexpr int SMASH_DEPTH = -24;
    constexpr int SMASH_POWER = 50;             // CPU difficulty: base + up to CHARGE_POWER for a full meter
    constexpr int POWER_DRIVE_POWER = 36;
    constexpr int CHARGE_POWER = 20;
    constexpr int PERFECT_POWER = 26;           // extra difficulty for the CPU on a PERFECT shot

    // ---- Serves: HOLD A (fast serve) or B (spin serve). A marker climbs a bar next to you; LET GO in the
    // red box for a perfect serve (green = strong, gold = ok, the rest = weak). The target sits somewhere
    // new every serve. If the marker reaches the top, the serve is cancelled: press again.
    // Speed and zone sizes: see LEVELS.
    constexpr int SERVE_TRACK = 58;             // the marker climbs this many pixels
    constexpr int SERVE_TOSS_HEIGHT = 30;       // the toss goes this high ...
    constexpr int SERVE_PADDLE_HEIGHT = 4;      // ... and falls back to paddle height exactly when the marker is in the red box
    constexpr int SERVE_SWING_FRAMES = 14;      // the serve's own swing animation (low behind, brushing up and forward)
    constexpr int CPU_SERVE_CORNER_X = 34;      // the CPU serves from a corner of the table, like the pros
    constexpr bn::fixed CPU_TOSS_SPEED = 1.7;   // its toss
    constexpr int SERVE_TARGET_MIN = 26;        // the perfect box is somewhere between here ...
    constexpr int SERVE_TARGET_MAX = 50;        // ... and here (pixels up the bar)
    constexpr int SERVE_OWN_BOUNCE_Z = 20;      // the serve first bounces this far from the net on the server's side
    constexpr int SERVE_FIRST_FRAMES = 12;      // flight time from the paddle to that first bounce
    constexpr int SERVE_AIM_X = 30;
    // Fast serve (A): flight frames after the first bounce, and CPU power. [weak, ok, strong, perfect]
    constexpr int SERVE_FAST_FRAMES[4] = { 46, 40, 34, 21 };   // (a PERFECT one: SERVE_PERFECT_FRAMES)
    // A plain ball starting low off your side must arc up to clear the net, so plan_shot stretches any fast
    // serve to about 34 frames. A PERFECT topspin serve instead dips (extra pull down while it flies), so it
    // can be fast and still clear the net. Its first hop onto your side is quick too (not held back by
    // SHOT_MIN_FRAMES), so it keeps one steady speed the whole way: about 2.1 px/frame on Medium and Hard,
    // 1.9 on Easy (a PERFECT smash is about 2.7, a strong serve 1.35). [Easy, Medium, Hard]
    constexpr bn::fixed SERVE_TOPSPIN_DIP = 0.2;
    constexpr int SERVE_PERFECT_FRAMES[3] = { 24, 21, 21 };     // after its bounce on your side
    constexpr int SERVE_PERFECT_HOP_FRAMES[3] = { 12, 11, 11 }; // the hop onto your side
    constexpr int SERVE_FAST_POWER[4] = { 10, 20, 32, 46 };
    constexpr int SERVE_FAST_DEPTH = -26;
    // Spin serve (B): slower, but curves and kicks sideways after it bounces. [weak, ok, strong, perfect]
    constexpr int SERVE_SPIN_FRAMES[4] = { 58, 55, 50, 46 };
    constexpr bn::fixed SERVE_SPIN_AMOUNT[4] = { 0.008, 0.015, 0.022, 0.03 };   // sideways push per frame
    constexpr int SERVE_SPIN_POWER[4] = { 8, 18, 32, 48 };
    constexpr int SERVE_SPIN_DEPTH = -18;

    // ---- CPU: three difficulty levels
    struct cpu_level
    {
        const char* name;
        bn::fixed speed;            // running speed (pixels per frame)
        int reaction;               // frames before it starts running after you hit
        int attack_below;           // your shot easier than this: it attacks
        int weak_from;              // this hard or harder: a slow, high floater you can smash ...
        int weak_chance_range;      // ... and up to this much below that, a growing chance of one
        int miss_from;              // this hard or harder: it hits the net or out
        int tell_frames;            // it turns to show where it will hit this many frames before hitting
        int normal_frames;          // its shots' flight time (lower = faster)
        int attack_frames;
        int serve_frames;
        int spin_serve_percent;     // how often it serves with spin
        // ... and for you:
        int charge_frames;          // frames to fill your smash meter (Hard fills faster ...)
        bn::fixed sweet_front;      // ... but a PERFECT needs the ball between this far in front of you
        bn::fixed sweet_back;       //     and this far behind you when you let go
        bn::fixed serve_speed;      // serve bar: how fast the marker climbs (pixels per frame)
        int serve_perfect;          // serve bar: within this many pixels of the line = PERFECT ...
        int serve_strong;           // ... this many = strong (green) ...
        int serve_ok;               // ... this many = ok (gold); further = weak. (Art: SERVE_ZONES in make_pingpong.py)
        int perfect_serve_floater;  // % chance that a PERFECT serve comes back as a slow floater
        int good_serve_floater;     // ... and a strong serve
        int perfect_return;         // % chance it still blocks back one of your PERFECT smashes ...
        int perfect_return_close;   // ... extra % when the smash goes close to where it already stands
        int perfect_serve_return;   // % chance it gets a PERFECT topspin serve back at all ...
        int perfect_serve_lob;      // ... and then % as a slow, high lob (smash it!) ...
        int perfect_serve_attack;   // ... % as an attacking shot (the rest: a normal shot)
        bn::fixed smash_dash;       // it runs this many times faster for your wide smashes (1 = no dive)
        int smash_save;             // % chance it still gets a (not PERFECT) smash back that it would miss
        int perfect_spin_return;    // % chance it gets a PERFECT backspin serve back (as a slow lob, diving for it)
        int read_delay;             // it reads your smash wind-up after you've charged this long (-1: never) ...
        int read_shift;             // ... and drifts up to this far towards the side the smash will go, slowly
                                    // (READ_SPEED): the later you start charging, the less far it gets
    };

    constexpr cpu_level LEVELS[3] = {
        //  name      speed react attack weak range miss tell normal attack serve spin% | charge front back  bar   perf str ok | float strong | ret close | perfect serve: back lob attack | dash
        //                                                                                     (Easy: the same PERFECT window as the others)
        { "Easy",   0.95, 12,   14,    50,  26,   82,  30,  58,    46,    58,   0,    30,    6,    1,    0.6,  2,   8,  14,  100, 40,    30, 20,    60,  100, 0,   1,   70, 65, -1, 0 },
        { "Medium", 1.1,  10,   20,    62,  26,   92,  22,  52,    40,    52,   20,   24,    6,    1,    0.8,  1,   7,  12,  100, 30,    35, 45,    70,  80,  0,   1.4, 0, 75, 12, 14 },
        { "Hard",   1.3,  8,    28,    72,  24,   102, 16,  46,    34,    44,   45,   24,    6,    1,    1.05, 1,   5,  10,  85,  20,    60, 40,    90,  50,  10,  1.5, 0, 85, 4,  22 },
    };

    // ---- MA LONG, the secret opponent (decision 0040). Decision 0053: he hits the ball exactly the way the Hard CPU
    // does (the same shots, flight times, placement, spin serves and choices, the same way of returning your smashes),
    // but he LOBS LESS: he only has to float a slow, high ball back when your shot is much harder than Hard needs, and
    // a PERFECT or strong serve of yours comes back as a floater less often. Your side is the same as on Hard. (His
    // own smash-heavy shot choice, topspin dip, sidespin and "kill" (decisions 0040, 0050) were too fast and too hard
    // for a person to react to, whatever the numbers.)
    //   Differences from Hard's row: weak_from 88 (72) and range 16 (24): no floater below 72, always one from 88;
    //   perfect / strong serve floater 50 % / 5 % (85 / 20); PERFECT serve returned as a lob 25 % (50).
    //   Your PERFECT smash (decision 0054): he gets a wide one back 80 % of the time (Hard 60), one close to him always
    //   (like Hard), and only MALONG_PERFECT_RETURN_FLOATER % of those as a floater (Hard: always); the rest come back
    //   as his normal shot. The wide ones he can't get back, and smashing his floaters, are how you beat him.
    constexpr cpu_level MALONG_LEVEL =
        //  name      speed react attack weak range miss tell normal attack serve spin% | charge front back  bar   perf str ok | float strong | ret close | perfect serve: back lob attack | dash
        { "Ma Long", 1.3,  8,   28,    88,  16,   102, 16,  46,    34,    44,   45,   24,    6,    1,    1.05, 1,   5,  10,  50,  5,     80, 20,    90,  25,  10,  1.5, 0, 85, 4,  22 };
    constexpr int MALONG_PERFECT_RETURN_FLOATER = 30;   // his return of your PERFECT smash: a floater this often
    // Decision 0055: your weaker power shots (not much charge, not PERFECT: difficulty below MALONG_ATTACK_POWER_BELOW,
    // where everything else uses attack_below 28) come back as his fast attacking shot, like your plain auto hits do,
    // not as his slower normal shot. And his normal and
    // attacking shots aimed near the middle of the table are a little faster (you get to them more easily):
    // up to MALONG_CENTRE_FASTER frames less flight time in the very middle, fading to none MALONG_CENTRE_X out.
    constexpr int MALONG_ATTACK_POWER_BELOW = 60;
    constexpr int MALONG_CENTRE_X = 24;
    constexpr int MALONG_CENTRE_FASTER = 6;
    // Half of his lobs are SPIN LOBS (decisions 0088, 0096): they curve a little through the air and jump sideways off
    // the table. Nothing tells you which one it is (same message, no trail). As slow as his other lobs, and always well
    // inside the rug (MALONG_SPIN_LOB_X), so there's time.
    constexpr int MALONG_SPIN_LOB_PCT = 50;
    constexpr int MALONG_SPIN_LOB_X = 44;       // where it reaches you: at most this far from the middle
    // From its bounce until it reaches you it drifts this far sideways (decision 0097): always enough to notice.
    constexpr int MALONG_SPIN_DRIFT_MIN = 17, MALONG_SPIN_DRIFT_MAX = 32;
    constexpr int MALONG_SPIN_MIN = 36, MALONG_SPIN_MAX = 72;   // its spin, in 1/4096 (0.009-0.018)
    // ... and return MALONG_SUPER_AFTER balls in a row without a timed swing of your own (an automatic return, too early,
    // or held too long: "Weak return") and he plays his DRAGON SMASH (malong_super()): nobody gets that one back. All in
    // one rally: every serve starts the count again, and so does any ball you swing at in time (decisions 0096, 0103).
    constexpr int MALONG_SUPER_AFTER = 3;
    constexpr const char* MALONG_NAME = "Ma Long";

    // ---- Training with the ball robot (same Easy / Medium / Hard choice as a match)
    struct train_level
    {
        const char* name;
        int feed_frames;            // the robot's ball: flight time to its bounce on your side (lower = faster)
        int feed_gap;               // after your ball lands in its net, the robot shoots the next one this much later
        int miss_gap;               // ... and this much later after a miss
        bn::fixed sweet_front;      // a PERFECT smash needs the ball between this far in front of you ...
        bn::fixed sweet_back;       // ... and this far behind you when you let go
        int charge_frames;          // frames to fill the smash meter
    };

    constexpr train_level TRAIN_LEVELS[3] = {
        //  name      feed gap  miss  front back charge
        { "Easy",     64,  30,  60,   12,   4,   30 },
        { "Medium",   52,  22,  50,   8,    2,   24 },
        { "Hard",     34,  6,   34,   5,    1,   20 },
    };

    constexpr int TRAIN_PAUSE_FRAMES = 40;      // serve practice: pause after each serve
    constexpr int ROBOT_FIRST_WAIT = 60;        // the robot's first ball comes this long after you start
    constexpr int FOLLOW_SPREAD = 6;            // Follow: the ball arrives up to this far to either side of you
    constexpr int RANDOM_SPREAD = 48;           // Random: the ball arrives anywhere up to this far from the middle
    constexpr bn::fixed ROBOT_TURN_SPEED = 0.2; // head frames per frame while it turns
    // The robot's catch net, in ball coordinates: a back wall just past the far end of the table, side walls
    // along the far half of the table, up to NET_TOP_H high (see draw_robot() in the art script).
    constexpr int CATCH_BEYOND = 3;             // the back of the net is this far past the far end of the table
    constexpr bn::fixed NET_SIDE_X = 48;        // the side nets ...
    constexpr bn::fixed NET_SIDE_FROM_Z = -21;  // ... run from here to the back
    constexpr bn::fixed NET_TOP_H = 20;         // a ball higher than this stops at the top of the net and drops in
    constexpr bn::fixed NET_REST_H = -3;        // a caught ball ends up in the tray at this height

    enum drill_kind { DRILL_SERVE = 0, DRILL_FOLLOW = 1, DRILL_RANDOM = 2 };

    constexpr int CPU_RUN_WEIGHT = 60;         // difficulty = power + run * this, run = 1 when it only just makes it
    constexpr int CPU_JITTER = 8;               // small random wobble so it isn't robotic
    constexpr int CPU_SERVE_DELAY = 70;         // frames before the CPU serves
    // After returning a hard shot the CPU is off balance: it waits this long before walking back to the
    // middle: (power of your shot - RECOVER_FROM_POWER) x RECOVER_PERCENT / 100 frames. A PERFECT smash
    // out wide leaves the other side open for a while.
    constexpr int RECOVER_FROM_POWER = 30;
    constexpr int RECOVER_PERCENT = 60;
    constexpr int CPU_WEAK_FRAMES = 74;         // its floater is slow and high
    constexpr int RALLY_SPEEDUP_MAX = 8;        // long rallies get up to this many frames faster per shot
    constexpr int RALLY_HITS_PER_SPEEDUP = 2;   // ... one frame faster every this many hits
    constexpr bn::fixed CPU_REACH_X = 14;       // its swing reaches this far to either side
    constexpr bn::fixed CPU_REACH_FRONT = 10;   // ... this far in front (toward the net)
    constexpr bn::fixed CPU_REACH_BACK = 6;     // ... and behind
    constexpr bn::fixed CPU_HAND_OFFSET = 7;    // it runs to have the ball this far to its side

    // ---- Timing and effects
    constexpr int POINT_PAUSE_FRAMES = 80;      // pause after a point
    constexpr int MATCH_END_FRAMES = 110;       // the winner cheers this long before the result box
    constexpr int SWING_FRAMES = 12;            // length of the normal swing animation
    constexpr int SMASH_ANIM_FRAMES = 12;       // length of the jumping smash animation
    constexpr int SMASH_CONTACT_FRAMES = 2;     // the paddle meets the ball this long after you let go
    constexpr int PERFECT_FREEZE_FRAMES = 7;    // hit-stop on a PERFECT shot
    constexpr int PERFECT_SHAKE_FRAMES = 14;    // screen shake after it
    constexpr bn::fixed PERFECT_FLASH = 0.6;    // white flash strength (fades out)
    constexpr int TRAIL_LENGTH = 3;             // ghost balls behind a smash
    constexpr int GOLD_SHINE_EVERY = 110;       // the golden paddle's shine sweeps across it this often (frames) ...
    constexpr int GOLD_TWINKLE_FROM = 6;        // ... and a sparkle twinkles at its tip from here
    constexpr int GOLD_TWINKLE_FRAMES = 15;     // ... for this long

    // ---- SORT LAYERS: Butano can only handle 16 different (BG priority, z order) pairs among the sprites
    // on screen at once ("No more sprite sort layers available"). Reuse the same few z values.

    // ---- Debug
    constexpr bool DEBUG_LOG = false;           // BN_LOG every point (for the test harness)

    // =============================================================================================
    // Geometry (must match tools/art/make_pingpong.py)
    // =============================================================================================
    constexpr int NET_SCREEN_Y = 5;             // screen y of the net (Butano coordinates)
    constexpr bn::fixed TABLE_HALF_W = 44;
    constexpr bn::fixed TABLE_FAR_Z = -37;
    constexpr bn::fixed TABLE_NEAR_Z = 36;
    constexpr bn::fixed TABLE_HEIGHT = 10;      // the floor is this far below the table top
    constexpr int FEET_TO_CENTER = 14;          // character sprite centre is this far above its feet

    constexpr bn::fixed PLAYER_X_LIMIT = 62;    // the edges of the rug (so you can't stand in front of the scoreboard)
    constexpr bn::fixed PLAYER_Z_MIN = 44;
    constexpr bn::fixed PLAYER_Z_MAX = 54;
    constexpr bn::fixed PLAYER_START_Z = 46;
    constexpr bn::fixed CPU_X_LIMIT = 66;
    constexpr bn::fixed CPU_Z_MIN = -54;
    constexpr bn::fixed CPU_Z_MAX = -40;
    constexpr bn::fixed CPU_HOME_Z = -45;
    constexpr bn::fixed HIT_MIN_H = -7;         // balls lower than this (below the table top) can't be hit

    // The ball robot (must match HEAD_X / HEAD_Y in tools/art/make_pingpong_basement.py: its head is drawn
    // centred on screen pixel (119, 28), one pixel above the middle of its 32x32 sprite).
    constexpr int ROBOT_HEAD_X = 119 - 120;     // sprite centre, Butano coordinates
    constexpr int ROBOT_HEAD_Y = 28 + 1 - 80;
    constexpr bn::fixed ROBOT_MOUTH_Z = -39;    // the ball leaves its mouth here (2 px below the head's centre)
    constexpr bn::fixed ROBOT_MOUTH_H = 16;

    enum side { PLAYER = 0, CPU = 1 };

    // ---- The spectators: everyone who isn't playing watches from the sides of the room and cheers after
    // every point. Art: tools/art/make_crowd.py (same order as sb_characters.cpp).
    const bn::sprite_item& crowd_sprite(int character)
    {
        static const bn::sprite_item* items[] = {
            &bn::sprite_items::crowd_adam, &bn::sprite_items::crowd_charly, &bn::sprite_items::crowd_billy,
            &bn::sprite_items::crowd_bo, &bn::sprite_items::crowd_cherry, &bn::sprite_items::crowd_lillian,
            &bn::sprite_items::crowd_cheng, &bn::sprite_items::crowd_ella, &bn::sprite_items::crowd_aiden,
            &bn::sprite_items::crowd_alyssa,
        };
        return *items[character];
    }

    enum crowd_frame { CROWD_FRONT = 0, CROWD_SIDE = 1, CROWD_CHEER = 2 };

    // The three rooms: the rec hall (family matches), the basement (training) and Ma Long's arena (decision 0059).
    enum room_kind { ROOM_HALL = 0, ROOM_BASEMENT = 1, ROOM_ARENA = 2 };

    // Where they stand (sprite centre, Butano coordinates) and which way they face (+1 right, -1 left).
    constexpr int SPECTATOR_SPOTS[8][3] = {
        { -104, -24, 1 }, { -86, -16, 1 }, { -104, 4, 1 }, { -86, 8, 1 },     // left wall (above the scoreboard)
        { 86, 2, -1 }, { 104, 10, -1 }, { 86, 30, -1 }, { 104, 38, -1 },      // right side (below the tree)
    };
    // In Ma Long's arena they stand on the two side stands, two each on an upper and a lower step, the outer one a step
    // higher (feet on a step: STEP_TOPS in tools/art/make_pingpong_arena.py; a 16x32 sprite's feet are 15 px below
    // its centre). The ninth films the match, behind the TV camera in the corner (decision 0108): Alyssa, or Aiden when
    // you're her. The camera is drawn for their height (make_tvcam()).
    constexpr int CAMERA_SPOT = 8;
    constexpr int ARENA_SPOTS[CAMERA_SPOT + 1][3] = {
        { -106, -35, 1 }, { -88, -28, 1 }, { -106, -7, 1 }, { -88, 0, 1 },    // left stand
        { 106, -35, -1 }, { 88, -28, -1 }, { 106, -7, -1 }, { 88, 0, -1 },    // right stand
        { 111, 48, -1 },                                                      // behind the TV camera
    };
    // The arena's moving bits (sprites, screen pixels): camera flashes in the far stands (the golden paddle's
    // twinkle frames, the shared palette) and the LIVE dot, with the TV camera (its tally light is always on).
    // Keep FLASH_AREA, LIVE_POS and CAM_POS in tools/art/make_pingpong_arena.py in sync.
    constexpr int ARENA_FLASHES = 4;
    constexpr int ARENA_FLASH_AREA[4] = { 52, 20, 188, 34 };    // x0, y0, x1, y1 where flashes go off
    constexpr int ARENA_CAMERA_POS[2] = { 215, 134 };   // (centres)
    constexpr int ARENA_LIVE_POS[2] = { 9, 7 };
    // The hole you leave in the stands after a Dragon Smash (decision 0100), this far left or right of the middle:
    // between the LIVE sign, the names board and the family.
    constexpr int HOLE_X = 76, HOLE_Y = -58;
    constexpr int CHEER_FRAMES = 50;            // how long they jump after a point

    enum shot_kind
    {
        SHOT_PLAIN, SHOT_DRIVE, SHOT_SMASH, SHOT_POWER, SHOT_LOB, SHOT_SERVE_FAST, SHOT_SERVE_SPIN,
        SHOT_CPU_NORMAL, SHOT_CPU_ATTACK, SHOT_CPU_WEAK, SHOT_CPU_ERROR, SHOT_CPU_SERVE
    };

    enum cpu_plan { PLAN_ATTACK, PLAN_NORMAL, PLAN_WEAK, PLAN_ERROR };

    enum contact { C_NONE, C_TABLE, C_FLOOR, C_NET };

    enum class state { SERVE, TOSS, RALLY, POINT, DONE };

    enum serve_quality { SERVE_WEAK = 0, SERVE_OK = 1, SERVE_GOOD = 2, SERVE_PERFECT = 3 };

    struct ball_state
    {
        bn::fixed x, z, h, vx, vz, vh;
        bn::fixed spin;     // sideways push added to vx every frame
        bn::fixed dip = 0;  // extra pull down every frame (heavy topspin), gone after the next bounce
    };

    // What was picked last time in the menu: the difficulty (index into LEVELS / TRAIN_LEVELS), match or
    // training, and the drill.
    int g_level_choice = 1;
    bool g_training = false;
    int g_drill_choice = DRILL_FOLLOW;
    bool g_malong = false;      // a match against Ma Long (the Level row's fourth choice, once unlocked)

#if defined(SBT_PONG_BOT) && ! defined(SBT_PONG_BOT_LEVEL)
    #define SBT_PONG_BOT_LEVEL 3    // the test bot's level (see pingpong_run())
#endif
#ifdef SBT_PONG_BOT_NOCHARGE
    int g_nc_hits = 0, g_nc_whiffs = 0, g_nc_close = 0;   // the no-input check's totals (test builds only)
#endif

    // Index into the per-level tables of your side (serve timing, serve bar zones): Ma Long uses Hard's.
    int player_level_index()
    {
        return g_malong && ! g_training ? 2 : g_level_choice;
    }

    // ---- Buttons in a match. A bot can press them instead (SBT_PONG_BOT, test builds only).
#ifdef SBT_PONG_BOT
    struct bot_buttons
    {
        bool a = false, b = false, left = false, right = false, up = false, down = false;
    };

    bot_buttons g_bot_now, g_bot_before;
    int g_flight_n[5] = {}, g_flight_sum[5] = {}, g_flight_min[5] = {};  // CPU shots' time to reach you (bot_log_flight)
#endif

    namespace keys
    {
#ifdef SBT_PONG_BOT
        bool a_held() { return g_bot_now.a; }
        bool b_held() { return g_bot_now.b; }
        bool left_held() { return g_bot_now.left; }
        bool right_held() { return g_bot_now.right; }
        bool up_held() { return g_bot_now.up; }
        bool down_held() { return g_bot_now.down; }
        bool a_pressed() { return g_bot_now.a && ! g_bot_before.a; }
        bool b_pressed() { return g_bot_now.b && ! g_bot_before.b; }
#else
        bool a_held() { return bn::keypad::a_held(); }
        bool b_held() { return bn::keypad::b_held(); }
        bool left_held() { return bn::keypad::left_held(); }
        bool right_held() { return bn::keypad::right_held(); }
        bool up_held() { return bn::keypad::up_held(); }
        bool down_held() { return bn::keypad::down_held(); }
        bool a_pressed() { return bn::keypad::a_pressed(); }
        bool b_pressed() { return bn::keypad::b_pressed(); }
#endif
    }

    bool over_table(bn::fixed x, bn::fixed z)
    {
        return bn::abs(x) <= TABLE_HALF_W && z >= TABLE_FAR_Z && z <= TABLE_NEAR_Z;
    }

    // One frame of ball physics. Returns what the ball touched.
    contact step_ball(ball_state& b)
    {
        bn::fixed old_z = b.z;
        b.vx += b.spin;
        b.x += b.vx;
        b.z += b.vz;
        b.vh -= GRAVITY + b.dip;
        b.h += b.vh;

        // The net: crossing z = 0 too low.
        bool crossed = (old_z < 0 && b.z >= 0) || (old_z > 0 && b.z <= 0);

        if(crossed && b.h < NET_HEIGHT && b.h > -2 && bn::abs(b.x) <= TABLE_HALF_W + 3)
        {
            b.z = old_z < 0 ? bn::fixed(-1) : bn::fixed(1);
            b.vz = -b.vz / 5;
            b.vx /= 2;
            b.spin = 0;

            if(b.vh > 0)
            {
                b.vh = 0;
            }

            return C_NET;
        }

        if(b.vh < 0)
        {
            if(over_table(b.x, b.z) && b.h <= 0 && b.h - b.vh > -3)
            {
                b.h = 0;
                b.dip = 0;
                b.vh = -b.vh * TABLE_BOUNCE;

                // Spin makes the ball jump sideways off the table, then it fades.
                b.vx += b.spin * SPIN_KICK;
                b.spin /= 2;

                if(b.vh < bn::fixed(0.3))
                {
                    b.vh = 0;
                    b.vx = b.vx * FLOOR_FRICTION;
                    b.vz = b.vz * FLOOR_FRICTION;
                }

                return C_TABLE;
            }

            if(b.h <= -TABLE_HEIGHT)
            {
                b.h = -TABLE_HEIGHT;
                b.dip = 0;
                b.vh = -b.vh * FLOOR_BOUNCE;
                b.vx = b.vx * FLOOR_FRICTION;
                b.vz = b.vz * FLOOR_FRICTION;
                b.spin = 0;

                if(b.vh < bn::fixed(0.3))
                {
                    b.vh = 0;
                }

                return C_FLOOR;
            }
        }

        return C_NONE;
    }

    // Height after t frames of flight (matches step_ball exactly while nothing is touched).
    bn::fixed height_after(bn::fixed h0, bn::fixed vh0, int t, bn::fixed gravity)
    {
        return h0 + vh0 * t - gravity * (t * (t + 1) / 2);
    }

    // Aims the ball at (tx, tz) on the table, landing after `frames` frames (allowing for b.spin).
    // Lengthens the flight (a higher, slower arc) until the ball clears the net.
    void plan_shot(ball_state& b, bn::fixed tx, bn::fixed tz, int frames, int min_frames = SHOT_MIN_FRAMES)
    {
        frames = bn::max(frames, min_frames);
        bn::fixed gravity = GRAVITY + b.dip;

        for(int attempt = 0; attempt < 30; ++attempt, frames += 2)
        {
            b.vx = (tx - b.x - b.spin * (frames * (frames + 1) / 2)) / frames;
            b.vz = (tz - b.z) / frames;
            b.vh = (gravity * (frames * (frames + 1) / 2) - b.h) / frames;

            if(b.vz == 0)
            {
                return;
            }

            bn::fixed t_net = -b.z / b.vz;

            if(t_net <= 0 || t_net >= frames)
            {
                return;
            }

            int t = t_net.ceil_integer();

            if(height_after(b.h, b.vh, t, gravity) >= NET_HEIGHT + NET_MARGIN)
            {
                return;
            }
        }
    }

    bn::fixed clamp(bn::fixed v, bn::fixed lo, bn::fixed hi)
    {
        return v < lo ? lo : v > hi ? hi : v;
    }

    bn::fixed approach(bn::fixed v, bn::fixed target, bn::fixed step)
    {
        if(v < target)
        {
            return bn::min(v + step, target);
        }

        return bn::max(v - step, target);
    }

    void set_white_flash(bn::fixed intensity)
    {
        bn::bg_palettes::set_fade(bn::color(31, 31, 31), intensity);
        bn::sprite_palettes::set_fade(bn::color(31, 31, 31), intensity);
    }

    // Start during a match or training: 0 = continue, 1 = change level (back to the menu, on its Level row),
    // 2 = quit to the map. "How to play" shows the controls pages; A on their last page goes back to the game.
    int pingpong_pause()
    {
        sb::sfx(bn::sound_items::sfx_select);

        while(true)
        {
            sb::panel(9, 2, 12, 3);
            sb::label title;
            title.set(0, 2 * 8 - 80 + 8 + 4, "Paused", sb::text_color::BLUE, sb::align::CENTER);
            constexpr bn::string_view items[] = { "Continue", "Change level", "How to play", "Quit to map" };
            int choice = sb::menu(8, 6, items, 0, true, nullptr, true);
            title.clear();
            sb::panel_clear();

            if(choice == 2)
            {
                if(sb::show_controls_pages() != 1)
                {
                    continue;
                }

                choice = 0;
            }

            sb::update();

            if(choice <= 0)
            {
                sb::resume_countdown();
            }

            return choice < 0 ? 0 : choice == 3 ? 2 : choice;
        }
    }

    // A character with a paddle.
    struct actor
    {
        int character;
        bn::sprite_ptr sprite;
        bn::sprite_ptr paddle;
        bn::fixed x, z;
        int walk = 0;
        int swing = 0;          // counts down during a normal swing
        int smash = 0;          // counts down during the jumping smash
        int paddle_side = 1;    // +1: paddle on the screen-right, -1: screen-left
        int charge_side = 0;    // you, charging: +1 forehand (right), -1 backhand (left)
        bool charge_full = false;
        int charge_pct = 0;     // how full the smash meter is (0..100): the paddle winds up further
        int windup_t = 0;       // frames it has been winding up
        bool topspin_jump = true;   // the swing (start_smash) jumps: yes for your smash, no for the CPU's shots
        int windup = 0;         // the CPU about to hit: +1 forehand (ball goes to the right of it on screen),
                                // -1 backhand (ball goes to its left)
        bn::fixed swing_x, swing_y; // screen spot the swing aims at
        bool cheering = false;
        bool serve_stance = false;  // sideways and bent over, getting ready to serve
        int serve_swing = 0;        // counts down during the serve's own swing
        int serve_dir = 1;          // serving: 1 = facing right (from the left half of the table), -1 = facing left
        bool facing_up;
        const bn::sprite_item* body_item;       // the character's sheet, or Ma Long's (decision 0040)
        bool golden = false;                    // the golden paddle (Ma Long's prize): gold, with a shine

        // `body`: another 16x32 sheet in the family's frame order (Ma Long), instead of the character's.
        actor(int chr, bool up, bn::fixed start_x, bn::fixed start_z, const bn::sprite_item* body = nullptr) :
            character(chr),
            sprite((body ? *body : sb::character_sprite(chr)).create_sprite(0, 0, up ? sb::FRAME_UP : sb::FRAME_DOWN)),
            paddle(bn::sprite_items::pingpong_paddle.create_sprite(0, 0, 0)),
            x(start_x), z(start_z), facing_up(up), body_item(body ? body : &sb::character_sprite(chr))
        {
        }

        // Swaps the paddle for the golden one (same palette as the normal paddle: no new sprite palette).
        void set_golden(bool on)
        {
            golden = on;
            paddle.set_item(on ? bn::sprite_items::pingpong_gpaddle : bn::sprite_items::pingpong_paddle, 0);
        }

        // The golden paddle's shine: a white glint sweeps across the blade every GOLD_SHINE_EVERY frames
        // (pingpong_gpaddle frames 5-9, then 10-14).
        int paddle_frame_offset() const
        {
            if(! golden)
            {
                return 0;
            }

            int t = sb::frame_count() % GOLD_SHINE_EVERY;
            return t < 4 ? 5 : t < 8 ? 10 : 0;
        }

        int center_y() const
        {
            return (z + NET_SCREEN_Y + TABLE_HEIGHT).round_integer() - FEET_TO_CENTER;
        }

        void start_swing(bn::fixed ball_x, bn::fixed ball_y_screen)
        {
            swing = SWING_FRAMES;
            smash = 0;
            paddle_side = ball_x >= x ? 1 : -1;
            swing_x = ball_x;
            swing_y = ball_y_screen;
        }

        void start_serve_swing()
        {
            serve_swing = SERVE_SWING_FRAMES;
            serve_stance = false;
            swing = 0;
            smash = 0;
        }

        // The CPU's shots use the same swing as your smash (without the jump), from the side it wound up on.
        void start_topspin(bn::fixed ball_x, bn::fixed ball_y_screen, int side)
        {
            smash = SMASH_ANIM_FRAMES;
            swing = 0;
            topspin_jump = false;
            paddle_side = side;
            swing_x = ball_x;
            swing_y = ball_y_screen;
        }

        void start_smash(bn::fixed ball_x, bn::fixed ball_y_screen)
        {
            smash = SMASH_ANIM_FRAMES;
            swing = 0;
            topspin_jump = true;
            // Swing from the side it was wound up on (forehand right, backhand left).
            paddle_side = charge_side != 0 ? charge_side : ball_x >= x ? 1 : -1;
            swing_x = ball_x;
            swing_y = ball_y_screen;
        }

        void draw(bool moving)
        {
            int cy = center_y();
            int lift = 0;
            int smash_t = SMASH_ANIM_FRAMES - smash;     // 0.. while smashing

            if(smash > 0)
            {
                // A little jump: up for 6 frames, then back down.
                lift = ! topspin_jump ? 0 : smash_t < 4 ? smash_t : bn::max(0, 8 - smash_t);
            }

            int frame;
            bool flip = false;

            if(cheering)
            {
                frame = sb::FRAME_CHEER;
            }
            else if(smash > 0 && smash_t < 4)
            {
                frame = sb::FRAME_SIDE;                 // still turned to the side it wound up on
                flip = paddle_side < 0;
            }
            else if(serve_stance || serve_swing > 0)
            {
                frame = sb::FRAME_SIDE;                 // side-on to the table, like a real serve
                flip = serve_dir < 0;                   // facing into the table from either side
                lift = serve_stance ? -2 : 0;           // bent over a little while waiting
            }
            else if(charge_side != 0 || windup != 0)
            {
                frame = sb::FRAME_SIDE;                 // body turned: forehand or backhand
                // Turned towards the paddle side: your charge side, or for the CPU the side opposite its shot.
                flip = charge_side != 0 ? charge_side < 0 : windup > 0;
            }
            else
            {
                int base = facing_up ? sb::FRAME_UP : sb::FRAME_DOWN;
                frame = base;

                if(moving)
                {
                    ++walk;
                    int step = (walk / 6) % 4;
                    frame = step == 1 ? base + 1 : step == 3 ? base + 2 : base;
                }
                else
                {
                    walk = 0;
                }
            }

            sprite.set_position(x.round_integer(), cy - lift);
            sprite.set_tiles(body_item->tiles_item(), frame);
            sprite.set_horizontal_flip(flip);

            // Paddle: at the hand when resting, pulled back when winding up, reaching for the ball when swinging.
            int pframe = 0;
            int pside = paddle_side;
            bn::fixed px = x + paddle_side * 9;
            bn::fixed py = cy + 3;

            if(cheering)
            {
                py = cy - 10;
            }
            else if(smash > 0)
            {
                // Release, like a table tennis topspin: from the wind-up (low and back on its side), up and
                // forward through the ball, then the arm carries on up across the body to finish high on the
                // other side.
                --smash;
                int side = paddle_side;
                bn::fixed top = cy - lift;
                bn::fixed hit_x = swing_x - side * 3;
                // Keyframes: frame time, paddle x, paddle y, paddle frame, which way the blade points.
                struct key { int t; bn::fixed px, py; int frame, pside; };
                // The CPU faces you, so "forwards" is down the screen: its follow-through stays flat and carries
                // on across and towards you, only tilting up a little at the end.
                const key cpu_keys[] = {
                    { 0,  x + side * 11, top + 8,  3, side },
                    { SMASH_CONTACT_FRAMES, hit_x, swing_y, 1, side },
                    { 4,  x + side * 3,  top + 9,  1, side },
                    { 6,  x - side * 5,  top + 11, 1, -side },
                    { 8,  x - side * 10, top + 8,  4, -side },
                    { SMASH_ANIM_FRAMES, x - side * 10, top + 8, 4, -side },
                };
                const key my_keys[] = {
                    { 0,  x + side * 11, top + 8,  3, side },      // wound up: low and back, blade angled down
                    { SMASH_CONTACT_FRAMES, hit_x, swing_y, 1, side },  // through the ball
                    { 4,  x + side * 5,  top - 7,  4, side },      // rising in front of the body
                    { 6,  x - side * 1,  top - 13, 0, side },      // up past the face
                    { 8,  x - side * 7,  top - 15, 0, -side },     // finish: high, over on the other side
                    { SMASH_ANIM_FRAMES, x - side * 7, top - 15, 0, -side },
                };
                const key* keys = facing_up ? my_keys : cpu_keys;
                int k = 0;

                while(k < 4 && smash_t >= keys[k + 1].t)
                {
                    ++k;
                }

                const key& a = keys[k];
                const key& b = keys[k + 1];
                bn::fixed f = bn::fixed(bn::min(smash_t, b.t) - a.t) / (b.t - a.t);
                px = a.px + (b.px - a.px) * f;
                py = a.py + (b.py - a.py) * f;
                pframe = f < bn::fixed(0.5) ? a.frame : b.frame;
                pside = f < bn::fixed(0.5) ? a.pside : b.pside;
            }
            else if(swing > 0)
            {
                --swing;
                int t = SWING_FRAMES - swing;   // 1..SWING_FRAMES

                if(t <= 3)
                {
                    pframe = 1;
                    // Lerp from the hand to just beside the ball.
                    bn::fixed f = bn::fixed(t) / 3;
                    bn::fixed tx = swing_x - paddle_side * 3;
                    bn::fixed ty = swing_y;
                    px = px + (tx - px) * f;
                    py = py + (ty - py) * f;
                }
                else if(t <= 8)
                {
                    pframe = 2;
                    bn::fixed tx = swing_x - paddle_side * 3;
                    px = (px + tx) / 2;
                    py = (py + swing_y) / 2 + 2;
                }
            }
            else if(serve_swing > 0)
            {
                // The serve: from low behind the body, brushing up under the ball and forward.
                --serve_swing;
                int t = SERVE_SWING_FRAMES - serve_swing;
                int dir = serve_dir;

                if(t <= 3)
                {
                    pframe = 2;
                    pside = -dir;
                    px = x - 9 * dir;
                    py = cy + 6;
                }
                else if(t <= 8)
                {
                    pframe = 1;
                    pside = dir;
                    bn::fixed f = bn::fixed(t - 3) / 5;
                    px = x - 9 * dir + 21 * dir * f;
                    py = cy + 6 - 10 * f;
                }
                else
                {
                    pframe = 0;
                    pside = dir;
                    px = x + 13 * dir;
                    py = cy - 9;
                }
            }
            else if(serve_stance)
            {
                // Paddle low and back behind the body.
                int dir = serve_dir;
                pframe = 2;
                pside = -dir;
                px = x - 9 * dir;
                py = cy + 6;
            }
            else if(charge_side != 0)
            {
                // Winding up: as the meter fills the paddle moves in a short arc back and down, close to the
                // body, ending with the blade angled about 45 degrees down (where the release swing starts).
                // It trembles when the meter is full.
                bn::fixed f = bn::fixed(bn::min(charge_pct, 100)) / 100;
                bn::fixed back = f < bn::fixed(0.5) ? f * 4 : bn::fixed(2);     // out a little first ...
                bn::fixed down = f < bn::fixed(0.5) ? f * 4 : 2 + (f - bn::fixed(0.5)) * 6;   // ... then down
                pframe = f < bn::fixed(0.5) ? 1 : 3;
                pside = charge_side;
                int shake = charge_full && (sb::frame_count() & 2) ? 1 : 0;
                px = x + charge_side * (9 + back) + shake;
                py = cy + 3 + down;
            }
            else if(windup != 0)
            {
                // The CPU about to hit: the same wind-up as your smash, back and down on the side it will hit
                // from (forehand to its right on screen, backhand to its left).
                bn::fixed f = bn::min(bn::fixed(windup_t) / 12, bn::fixed(1));
                bn::fixed back = f < bn::fixed(0.5) ? f * 4 : bn::fixed(2);
                bn::fixed down = f < bn::fixed(0.5) ? f * 4 : 2 + (f - bn::fixed(0.5)) * 6;
                int side = -windup;     // its paddle starts on the other side from where the shot goes
                pframe = f < bn::fixed(0.5) ? 1 : 3;
                pside = side;
                px = x + side * (9 + back);
                py = cy + 3 + down;
            }

            windup_t = windup != 0 ? windup_t + 1 : 0;
            paddle.set_tiles(golden ? bn::sprite_items::pingpong_gpaddle.tiles_item() :
                                      bn::sprite_items::pingpong_paddle.tiles_item(), pframe + paddle_frame_offset());
            paddle.set_horizontal_flip(pside < 0);
            paddle.set_position(px.round_integer(), py.round_integer());
        }
    };

    struct match
    {
        // ---- scene
        bn::regular_bg_ptr hall = bn::regular_bg_items::pingpong_hall.create_bg(8, 48);
        bn::regular_bg_ptr table = bn::regular_bg_items::pingpong_table.create_bg(8, 48);
        bn::sprite_ptr ball_sprite = bn::sprite_items::pingpong_ball.create_sprite(0, 0, 1);
        bn::sprite_ptr shadow_sprite = bn::sprite_items::pingpong_shadow.create_sprite(0, 0, 0);
        bn::sprite_ptr meter = bn::sprite_items::pingpong_vmeter.create_sprite(0, 0, 0);
        bn::sprite_ptr burst = bn::sprite_items::pingpong_burst.create_sprite(0, 0, 0);
        bn::sprite_ptr serve_bar = bn::sprite_items::pingpong_vbar.create_sprite(0, 0, 0);
        bn::sprite_ptr serve_bar_top = bn::sprite_items::pingpong_vbar.create_sprite(0, 0, 1);
        bn::sprite_ptr serve_zone = bn::sprite_items::pingpong_vzone.create_sprite(0, 0, 0);
        bn::sprite_ptr serve_marker = bn::sprite_items::pingpong_vmark.create_sprite(0, 0, 0);
        bn::sprite_ptr robot = bn::sprite_items::pingpong_robot.create_sprite(ROBOT_HEAD_X, ROBOT_HEAD_Y, 2);
        bn::vector<bn::sprite_ptr, 4> score_cards;     // the numbers on the flip scoreboard
        sb::label timing_label;
        int timing_timer = 0;
        struct spectator
        {
            bn::sprite_ptr sprite;
            int spot;
        };
        bn::vector<spectator, CAMERA_SPOT + 1> crowd;
        int cheer_timer = 0;
        bn::vector<bn::sprite_ptr, TRAIL_LENGTH> trail;
        bn::vector<bn::sprite_ptr, 6> flakes;
        bn::vector<bn::sprite_ptr, 8> lights;
        bn::vector<bn::sprite_ptr, ARENA_FLASHES + 2> arena_fx;    // the arena's flashes, the TV camera, the LIVE dot
        bn::vector<bn::sprite_ptr, 2> holes;    // the holes you left in Ma Long's stands this match (one a side)
        bn::optional<actor> me;
        bn::optional<actor> cpu;
        sb::label score_label, message_label, hint_label;
        int message_timer = 0;

        // ---- match
        int opponent = 0;           // a family member (sb::chr); unused while `malong`
        bool malong = false;        // playing Ma Long (decision 0040)
        bool cpu_paddle_given = false;  // Ma Long has just handed you his golden paddle: his hand is empty
        bn::sprite_ptr sparkle = bn::sprite_items::pingpong_gsparkle.create_sprite(0, 0, 0);  // the golden paddle's twinkle
        shot_kind cpu_last_kind = SHOT_CPU_NORMAL;  // its last shot this rally (Ma Long: was it a lob?)
        int shot_in = 0;            // dev ROM: a screenshot this many frames from now (SB_SHOT shot_name)
        const char* shot_name = "";
        bool malong_smash_shot = false;
        int mistimed = 0;           // Ma Long (decision 0088): your returns in a row without a timed swing ...
        bool super_next = false;    // ... his next hit is the Dragon Smash ...
        bool super_now = false;     // ... and now he plays it (play() runs malong_super())
        int malong_lobs = 0;        // this match: his lobs ...
        int malong_lob_points = 0;  // ... and your smashes of one that he couldn't get back (test builds log them)
        int points_to_win = 5;
        const cpu_level* level = &LEVELS[1];
        int my_points = 0, cpu_points = 0;
        state st = state::SERVE;
        int timer = 0;
        int server = PLAYER;
        int last_winner = PLAYER;

        // ---- rally
        ball_state ball = {};
        int hitter = PLAYER;
        int bounces = 0;            // bounces on the receiver's side since the last hit
        bool point_decided = false;
        bool whiffed = false;
#ifdef SBT_PONG_BOT
        int bot_auto_hits = 0;      // test builds: your automatic swings that hit ...
        int bot_whiffs = 0;         // ... and that missed (the ball went past within reach) ...
        int bot_close_whiffs = 0;   // ... of those, right in front of you (within PLAYER_REACH_X): should be ~0
#endif
        int rally_hits = 0;
        shot_kind last_shot = SHOT_PLAIN;
        int toss_kind = SHOT_SERVE_FAST;
        int a_age = 1000, b_age = 1000;   // frames since A / B was last pressed
        int a_hold = 0, b_hold = 0;       // frames A / B have been held

        // ---- serves: the ball first bounces on the server's side, then goes here
        bool serve_bounce_pending = false;
        bn::fixed serve_tx = 0, serve_tz = 0, serve_spin = 0;
        int serve_frames = 40;
        int serve_quality_of_last = 1;
        // the serve timing bar
        bool serve_aiming = false;
        bool serve_wait_release = false;// after a cancelled serve: let go of the buttons first
        int serve_button = 0;           // 1 = A, 2 = B
        bn::fixed serve_mark = 0;       // 0..SERVE_TRACK, from the bottom of the bar
        int serve_zone_pos = 40;        // height of the perfect line, SERVE_TARGET_MIN..MAX

        // ---- charging a smash
        bool charging = false;
        int charge_button = 0;      // 1 = A (forehand), 2 = B (backhand)
        int charge = 0;
        bool last_perfect = false;  // your last hit was a PERFECT smash / shot
        int ball_hold = 0;          // a smash or a CPU shot: frames until the paddle reaches the ball (it waits)
        bool pending_perfect = false;
        bool contact_by_cpu = false, contact_attack = false;
        int incoming_power = 0;     // how hard your last shot was (the CPU recovers slower from hard ones)

        // ---- effects
        int freeze = 0, shake = 0, burst_timer = 0, trail_timer = 0;
        bn::fixed flash = 0;
        bn::fixed history_x[TRAIL_LENGTH * 3] = {}, history_y[TRAIL_LENGTH * 3] = {};

        // ---- CPU brain
        cpu_plan plan = PLAN_NORMAL;
        bn::fixed cpu_target_x = 0, cpu_target_z = CPU_HOME_Z;
        bn::fixed cpu_shot_x = 0;   // where its next shot will go ...
        int cpu_shot_side = 1;      // which way its shot goes on screen: +1 right (a forehand: its paddle starts on
                                    // the screen-left, its own right hand), -1 left (a backhand). Its wind-up shows it.
        int cpu_reaction = 0;
        bool cpu_reading = false;
        int cpu_tired = 0;          // off-balance steps this rally (see TIRED_MAX)
        bn::fixed cpu_boost = 1;    // diving for a PERFECT serve or a wide smash: it runs this much faster until it hits

        // ---- training with the ball robot (no opponent, no crowd, the basement)
        bool training = false;
        bool in_basement = false;   // the basement is on screen (room == ROOM_BASEMENT)
        int room = ROOM_HALL;       // which room is on screen (room_kind)
        int drill = DRILL_FOLLOW;
        cpu_level train_settings = LEVELS[1];  // LEVELS[level] with the training smash timing
        bn::fixed robot_aim = 0;    // where the head points: -2 (far left) .. 2 (far right)
        bn::fixed robot_arrive_x = 0;   // where the next ball will reach you (x)
        int follow_offset = 0;
        bool caught = false;        // the ball is in the robot's net
        bool back_to_menu = false;  // play() ended because "Change level" was picked in the pause menu
        bool target_ready = false;  // the robot has picked where its next ball goes (its head turns there)
        int robot_wait = 1;         // frames in the SERVE state before the robot shoots
        int rally_gap = TRAIN_PAUSE_FRAMES; // how long the POINT state lasts in training
        const bn::sprite_item* ball_item = &bn::sprite_items::pingpong_ball;    // white, or orange (the robot's)

        match()
        {
            robot.set_bg_priority(2);

            for(int i = 0; i < 4; ++i)
            {
                bn::sprite_ptr d = bn::sprite_items::pingpong_digits.create_sprite(score_card_x(i), SCORE_DIGIT_Y,
                                                                                  i < 2 ? 0 : 10);
                d.set_bg_priority(3);
                score_cards.push_back(d);
            }

            robot.set_z_order(0);

            hall.set_priority(3);
            table.set_priority(2);
            ball_sprite.set_bg_priority(1);
            shadow_sprite.set_bg_priority(2);
            meter.set_bg_priority(1);
            meter.set_visible(false);
            burst.set_bg_priority(1);
            burst.set_z_order(-5);
            burst.set_visible(false);
            sparkle.set_bg_priority(1);         // (your paddle's (priority, z) pair: no new sort layer)
            sparkle.set_z_order(-2);
            sparkle.set_visible(false);


            serve_bar.set_bg_priority(1);
            serve_bar_top.set_bg_priority(1);
            serve_zone.set_bg_priority(1);
            serve_marker.set_bg_priority(1);
            serve_bar_top.set_visible(false);
            serve_bar_top.set_z_order(-3);
            serve_bar.set_visible(false);
            serve_zone.set_visible(false);
            serve_marker.set_visible(false);
            serve_bar.set_z_order(-3);
            serve_zone.set_z_order(-4);
            serve_marker.set_z_order(-5);

            for(int i = 0; i < TRAIL_LENGTH; ++i)
            {
                bn::sprite_ptr g = bn::sprite_items::pingpong_ball.create_sprite(0, 0, 0);
                g.set_bg_priority(1);
                g.set_z_order(1);
                g.set_visible(false);
                trail.push_back(g);
            }

            // Snow falling behind the window glass.
            for(int i = 0; i < flakes.max_size(); ++i)
            {
                bn::sprite_ptr f = bn::sprite_items::pingpong_flake.create_sprite(-105 + i * 7, -74 + (i * 11) % 22,
                                                                                    i % 2);
                f.set_bg_priority(3);
                flakes.push_back(f);
            }

            // Twinkling lights on the tree (screen pixel positions from the art).
            constexpr int light_pos[8][2] = { { 214, 15 }, { 221, 23 }, { 208, 30 }, { 226, 36 },
                                              { 213, 41 }, { 202, 50 }, { 229, 49 }, { 219, 53 } };

            for(const auto& p : light_pos)
            {
                bn::sprite_ptr l = bn::sprite_items::pingpong_light.create_sprite(p[0] - 120 + 1, p[1] - 80 + 1, 0);
                l.set_bg_priority(3);
                lights.push_back(l);
            }

            pick_opponent();
            new_match();
        }

        // ------------------------------------------------------------------------------- setup
        // A random opponent for the next match (anyone but you). Picked before the settings menu, so the one
        // standing at the table during the menu is the one you then play; new_match() keeps it.
        void pick_opponent()
        {
            opponent = sb::rand_range(0, sb::character_count - 2);

            if(opponent >= sb::player_character())
            {
                ++opponent;
            }

#if defined(SBT_PONG_OPPONENT) && defined(SB_DEV)
            // Test builds: always this opponent (an sb::chr id), e.g. for the names board's longest pairs.
            if(SBT_PONG_OPPONENT != sb::player_character())
            {
                opponent = SBT_PONG_OPPONENT;
            }
#endif
        }

        void new_match()
        {
            points_to_win = POINTS_TO_WIN;
            training = g_training;
            drill = g_drill_choice;

            if(training)
            {
                // The robot doesn't think, so only your side of the settings matters, with training timing.
                const train_level& t = TRAIN_LEVELS[g_level_choice];
                train_settings = LEVELS[g_level_choice];
                train_settings.sweet_front = t.sweet_front;
                train_settings.sweet_back = t.sweet_back;
                train_settings.charge_frames = t.charge_frames;
                level = &train_settings;
            }
            else
            {
                level = g_malong ? &MALONG_LEVEL : &LEVELS[g_level_choice];
            }

            target_ready = false;
            back_to_menu = false;
            make_people(g_malong && ! training);
            // A smash you were charging when you picked "Change level" doesn't carry over (in Follow / Random it
            // came back as a swing at nothing as soon as the drill started).
            stop_charging();
            a_hold = b_hold = 0;
            a_age = b_age = 1000;
            serve_wait_release = false;
            malong_lobs = 0;
            malong_lob_points = 0;
            malong_smash_shot = false;
            mistimed = 0;
            holes.clear();
            shot_in = 0;
            cheer_timer = 0;
            my_points = 0;
            cpu_points = 0;
            update_score_cards();
            last_winner = PLAYER;
            message_label.clear();
            hint_label.clear();
            score_label.clear();
            message_timer = 0;
            set_room_for(training);
            start_serve();
            // play() shows the serve messages; keep the screen clean for the intro / result boxes.
            message_label.clear();
            hint_label.clear();
            draw();
        }

        // You, your opponent (a family member, or Ma Long) and the spectators: everyone else who fits. Your paddle
        // is the golden one once Ma Long has been beaten (decision 0040).
        void make_people(bool legend)
        {
            malong = legend;
            me.reset();
            cpu.reset();
            crowd.clear();     // (before the new opponent: their palettes go first)
            me.emplace(sb::player_character(), true, bn::fixed(0), PLAYER_START_Z);
            cpu.emplace(opponent, false, bn::fixed(0), CPU_HOME_Z, malong ? &bn::sprite_items::pingpong_malong : nullptr);
            me->sprite.set_bg_priority(1);
            me->paddle.set_bg_priority(1);
            me->sprite.set_z_order(0);
            me->paddle.set_z_order(-2);
            me->set_golden(sb::progress::has_golden_paddle());
            cpu->sprite.set_bg_priority(3);
            cpu->paddle.set_bg_priority(3);
            cpu->sprite.set_z_order(0);
            cpu->paddle.set_z_order(-2);
            cpu->paddle_side = -1;
            cpu->set_golden(malong);            // Ma Long plays with his golden paddle (v0.6.1), shine and all
            cpu_paddle_given = false;
            int spot = 0;

            // (Built for training too, so they're there if the menu shows the hall: set_room hides them.)
            // Against Ma Long there are 9: the last one films (CAMERA_SPOT).
            for(int c = 0; c < sb::character_count && spot <= CAMERA_SPOT; ++c)
            {
                if(! watches(c))
                {
                    continue;
                }

                const int* at = spot_of(spot);
                bn::sprite_ptr sprite = crowd_sprite(c).create_sprite(at[0], at[1], CROWD_SIDE);
                sprite.set_horizontal_flip(at[2] < 0);
                sprite.set_bg_priority(spot == CAMERA_SPOT ? 3 : 2);      // (behind the camera: 3, -2)
                sprite.set_z_order(at[1] > 0 && spot != CAMERA_SPOT ? -1 : 0);    // front row in front (only 2 values: see SORT LAYERS)
                sprite.set_visible(spot != CAMERA_SPOT);  // (set_room() shows whoever films)
                crowd.push_back({ sprite, spot });
                ++spot;
            }
        }

        // Where spectator spot i is: the hall's walls, or the arena's stands for Ma Long. (The camera is only there.)
        const int* spot_of(int i) const
        {
            return room == ROOM_ARENA || i == CAMERA_SPOT ? ARENA_SPOTS[i] : SPECTATOR_SPOTS[i];
        }

        // Does character c stand with the spectators? (Everyone but you and your opponent.)
        bool watches(int c) const
        {
            return c != sb::player_character() && (malong || c != opponent);
        }

        const char* opponent_name() const
        {
            return malong ? MALONG_NAME : sb::character_name(opponent);
        }

        // The menu: Ma Long (or the family opponent again) steps up to the table when his choice is highlighted, and
        // the room changes with him (his arena or the hall).
        void show_opponent(bool legend)
        {
            if(legend != malong)
            {
                make_people(legend);
                set_room_for(in_basement);
                draw();
            }
        }

        // The menu's goal box covers the scoreboard: its number sprites hide while the menu is open (set_room()
        // shows them again).
        void hide_score_digits()
        {
            for(bn::sprite_ptr& d : score_cards)
            {
                d.set_visible(false);
            }
        }

        // The room for training (the basement) or a match: the hall, or the arena against Ma Long.
        void set_room_for(bool training_room)
        {
            set_room(training_room ? ROOM_BASEMENT : malong ? ROOM_ARENA : ROOM_HALL);
        }

        // The rec hall (matches), the basement with the ball robot (training) or Ma Long's arena. The menu calls this
        // too, to show the room of whatever is highlighted.
        void set_room(int new_room)
        {
            if(new_room != room)
            {
                room = new_room;
                in_basement = room == ROOM_BASEMENT;
                hall.set_item(room == ROOM_BASEMENT ? bn::regular_bg_items::pingpong_basement :
                              room == ROOM_ARENA ? bn::regular_bg_items::pingpong_arena :
                                                   bn::regular_bg_items::pingpong_hall);
                table.set_item(room == ROOM_BASEMENT ? bn::regular_bg_items::pingpong_btable :
                                                       bn::regular_bg_items::pingpong_table);
            }

            bool basement = in_basement;
            bool arena = room == ROOM_ARENA;
            robot.set_visible(basement);

            for(bn::sprite_ptr& d : score_cards)
            {
                d.set_visible(! basement);      // (the scoreboard is in the hall; the arena's broadcast score bug)
            }

            // The robot's balls are orange, like the ones in its hopper.
            ball_item = basement ? &bn::sprite_items::pingpong_oball : &bn::sprite_items::pingpong_ball;
            ball_sprite.set_item(*ball_item, 1);

            for(bn::sprite_ptr& g : trail)
            {
                g.set_item(*ball_item, 0);
            }

            for(bn::sprite_ptr& f : flakes)
            {
                f.set_visible(room == ROOM_HALL);   // (behind the hall's window)
            }

            for(bn::sprite_ptr& l : lights)
            {
                l.set_visible(room == ROOM_HALL);   // (on the hall's tree)
            }

            // The arena's flashes, TV camera and LIVE dot exist only while it's on screen (no sprites or tiles otherwise).
            if(arena && arena_fx.empty())
            {
                for(int i = 0; i < ARENA_FLASHES; ++i)
                {
                    bn::sprite_ptr f = bn::sprite_items::pingpong_gsparkle.create_sprite(0, 0, 2);
                    f.set_bg_priority(3);       // (the flakes' (priority, z) pair: no new sort layer)
                    f.set_visible(false);
                    arena_fx.push_back(f);
                }

                bn::sprite_ptr tv = bn::sprite_items::pingpong_tvcam.create_sprite(ARENA_CAMERA_POS[0] - 120,
                                                                                   ARENA_CAMERA_POS[1] - 80);
                tv.set_bg_priority(3);
                tv.set_z_order(-2);             // (in front of whoever films; the opponent's paddle's pair)
                arena_fx.push_back(tv);
                bn::sprite_ptr live = bn::sprite_items::pingpong_tally.create_sprite(ARENA_LIVE_POS[0] - 120,
                                                                                     ARENA_LIVE_POS[1] - 80, 0);
                live.set_bg_priority(3);
                arena_fx.push_back(live);
            }
            else if(! arena)
            {
                arena_fx.clear();
            }

            // (Only hidden: "How to play" shows the hall and then comes back. new_match() takes them away.)
            for(bn::sprite_ptr& h : holes)
            {
                h.set_visible(arena);
            }

            for(spectator& sp : crowd)
            {
                const int* at = spot_of(sp.spot);     // (the hall's walls or the arena's stands)
                sp.sprite.set_position(at[0], at[1]);
                sp.sprite.set_horizontal_flip(at[2] < 0);
                bool films = sp.spot == CAMERA_SPOT;
                sp.sprite.set_z_order(! films && at[1] > (room == ROOM_ARENA ? -20 : 0) ? -1 : 0);  // front row in front
                sp.sprite.set_visible(films ? arena : ! basement);
            }

            if(cpu)
            {
                cpu->sprite.set_visible(! basement);
                cpu->paddle.set_visible(! basement);
            }
        }

        bool deuce() const
        {
            return my_points >= points_to_win - 1 && cpu_points >= points_to_win - 1;
        }

        bool match_over() const
        {
            int lead = bn::abs(my_points - cpu_points);
            return (my_points >= points_to_win || cpu_points >= points_to_win) && lead >= WIN_BY;
        }

        int current_server() const
        {
            if(training)
            {
                return drill == DRILL_SERVE ? PLAYER : CPU;     // CPU = the robot
            }

            int total = my_points + cpu_points;

            if(deuce())
            {
                return total % 2 == 0 ? PLAYER : CPU;
            }

            return (total / SERVE_SWITCH_EVERY) % 2 == 0 ? PLAYER : CPU;
        }

        void start_serve()
        {
            st = state::SERVE;
            timer = 0;
            server = current_server();
            point_decided = false;
            whiffed = false;
            rally_hits = 0;
            bounces = 0;
            serve_bounce_pending = false;
            cpu->serve_stance = false;
            cpu->cheering = false;
            cpu->windup = 0;
            cpu_target_z = CPU_HOME_Z;
            caught = false;
            ball_hold = 0;
            cpu_tired = 0;
            cpu_boost = 1;
            contact_by_cpu = false;
            mistimed = 0;           // (each rally counts its own: decision 0096)
            super_next = false;
            super_now = false;
            cpu_last_kind = SHOT_CPU_NORMAL;

            // Follow / Random flow like a rally: the robot's next ball leaves you where you are, still
            // charging a smash if you are.
            if(rally_drill())
            {
                hint_label.clear();
                robot_wait = 1;

                if(! target_ready)
                {
                    pick_robot_target();
                }

                hold_ball_at_server();
                return;
            }

            hide_serve_bar();
            serve_wait_release = false;
            stop_charging();
            me->cheering = false;
            me->z = PLAYER_START_Z;
            trail_timer = 0;

            if(training)
            {
                message_label.clear();
                message_timer = 0;

                hint_label.set(-116, 70, "Hold A: topspin  B: backspin", sb::text_color::WHITE);

                hold_ball_at_server();
                return;
            }

            if(server == CPU)
            {
                cpu_target_x = sb::rand_range(0, 1) ? CPU_SERVE_CORNER_X : -CPU_SERVE_CORNER_X;
                cpu->serve_dir = cpu_target_x > 0 ? -1 : 1;     // from its corner it faces into the table
                bn::string<32> text(opponent_name());
                text.append(" serves");
                show_message(text, sb::text_color::WHITE, 70);
                hint_label.clear();
            }
            else
            {
                cpu_target_x = 0;
                show_message(deuce() && my_points == cpu_points ? "Deuce! Your serve" : "Your serve!",
                             sb::text_color::WHITE, 70);
                hint_label.set(-116, 70, "Hold A: topspin  B: backspin", sb::text_color::WHITE);
            }

            hold_ball_at_server();
        }

        void hold_ball_at_server()
        {
            if(server == PLAYER)
            {
                ball = { me->x + 9 * me->serve_dir, me->z - 2, 2, 0, 0, 0, 0 };
            }
            else if(training)
            {
                ball = { robot_mouth_x(), ROBOT_MOUTH_Z, ROBOT_MOUTH_H, 0, 0, 0, 0 };
            }
            else
            {
                ball = { cpu->x + 9 * cpu->serve_dir, cpu->z + 2, 2, 0, 0, 0, 0 };
            }
        }

        // ------------------------------------------------------------------------------- the ball robot
        // Follow or Random: the robot keeps shooting and play never stops.
        bool rally_drill() const
        {
            return training && drill != DRILL_SERVE;
        }

        bn::fixed robot_mouth_x() const
        {
            return bn::fixed(ROBOT_HEAD_X) + robot_aim * 2;
        }

        // Head frame 0..4 (far left .. far right) for an aim of -2..2.
        int robot_frame() const
        {
            return bn::max(0, bn::min(4, (robot_aim + 2).round_integer()));
        }

        // Where the next ball will reach you: Follow aims at you, Random at the spot it picked.
        bn::fixed robot_target_x() const
        {
            if(drill == DRILL_FOLLOW)
            {
                return clamp(me->x + follow_offset, -PLAYER_X_LIMIT + 6, PLAYER_X_LIMIT - 6);
            }

            return robot_arrive_x;
        }

        // Where the next ball goes: Follow aims at you when it shoots (give or take a little), Random picks
        // a spot now. Picked as soon as you hit the robot's ball back, so its head has time to turn.
        void pick_robot_target()
        {
            follow_offset = sb::rand_range(-FOLLOW_SPREAD, FOLLOW_SPREAD);
            robot_arrive_x = sb::rand_range(-RANDOM_SPREAD, RANDOM_SPREAD);
            target_ready = true;
        }

        // Every frame of Follow / Random: the head turns towards the next spot once it has one.
        void turn_robot_head()
        {
            if(target_ready)
            {
                robot_aim = approach(robot_aim, clamp(robot_target_x() / 22, -2, 2), ROBOT_TURN_SPEED);
            }
        }

        // Waiting to shoot (the ball is inside the robot).
        void update_robot()
        {
            hold_ball_at_server();

            if(timer >= robot_wait)
            {
                robot_feed();
            }
        }

        void robot_feed()
        {
            const train_level& t = TRAIN_LEVELS[g_level_choice];
            bn::fixed arrive_x = robot_target_x();
            bn::fixed tz = sb::rand_range(16, 28);

            // The ball keeps going the same way after its bounce, so to reach you at arrive_x it must land
            // a bit closer to the middle: by the time it gets from tz to you it has moved on by
            // (land - start) * (your z - tz) / (tz - start z).
            bn::fixed r = (me->z - tz) / (tz - ROBOT_MOUTH_Z);
            bn::fixed tx = (arrive_x + robot_mouth_x() * r) / (1 + r);
            tx = clamp(tx, -(TABLE_HALF_W - 4), TABLE_HALF_W - 4);

            ball = { robot_mouth_x(), ROBOT_MOUTH_Z, ROBOT_MOUTH_H, 0, 0, 0, 0 };
            plan_shot(ball, tx, tz, t.feed_frames);
            target_ready = false;
            after_hit(CPU, SHOT_CPU_NORMAL, 0);
            sb::sfx(bn::sound_items::sfx_paddle);
        }

        // The ball went past the far end of the table: the robot's net catches it and it drops into the tray.
        void catch_ball()
        {
            caught = true;
            ball.z = bn::max(ball.z, TABLE_FAR_Z - CATCH_BEYOND);
            ball.x = clamp(ball.x, -NET_SIDE_X, NET_SIDE_X);
            ball.h = bn::min(ball.h, NET_TOP_H);
            ball.vx = 0;
            ball.vz = 0;
            ball.spin = 0;
            ball.vh = bn::min(ball.vh, bn::fixed(0));
        }

        // One ball of training is over. Serve practice says how the serve went; Follow and Random just keep
        // going at the pace of a rally: the next ball comes soon after yours lands in the net (or after a miss).
        void training_rep(bool good, const bn::string_view& why)
        {
            point_decided = true;
            st = state::POINT;
            timer = 0;
            serve_bounce_pending = false;

            if(drill == DRILL_SERVE)
            {
                stop_charging();
            }

            if(drill == DRILL_SERVE)
            {
                // (How good the serve was already showed when you hit it: only a fault gets a message.)
                rally_gap = TRAIN_PAUSE_FRAMES;
                sb::sfx(good ? bn::sound_items::sfx_point : bn::sound_items::sfx_miss);

                if(! good)
                {
                    show_message(why, sb::text_color::RED, TRAIN_PAUSE_FRAMES);
                }

                return;
            }

            // Follow / Random: no "ping" when your ball lands in the net, only the miss sound.
            if(! good)
            {
                sb::sfx(bn::sound_items::sfx_miss);
            }

            const train_level& t = TRAIN_LEVELS[g_level_choice];
            rally_gap = good ? t.feed_gap : t.miss_gap;

            if(! target_ready)
            {
                pick_robot_target();
            }
        }

        // Names on the board at the top, the points on the flip scoreboard at the bottom left.
        void update_score_label()
        {
            score_label.set(0, -71, names_board_text(sb::character_name(sb::player_character()), opponent_name()),
                            sb::text_color::WHITE, sb::align::CENTER);
            update_score_cards();
        }

        // "<you> vs <them>" for the names board, always within NAME_BOARD_WIDTH (decision 0059). The board is made wide
        // enough for every pair (the dev ROM checks them all: check_names_board()), so the last two steps are only a
        // safety net for a longer name added later: " v " instead of " vs ", then the longer name shortened a
        // letter at a time with a "." until it fits. (Before round 9 the board was 96 px and both names were cut
        // to 5 letters: "Charl v Ma Lo".)
        static bn::string<32> names_board_text(const char* mine, const char* theirs)
        {
            bn::string<32> text(mine);
            text.append(" vs ");
            text.append(theirs);

            if(sb::text_width(text) <= NAME_BOARD_WIDTH)
            {
                return text;
            }

            bn::string<16> a(mine), b(theirs);

            for(int step = 0; step < 24; ++step)
            {
                text = a;
                text.append(" v ");
                text.append(b);

                if(sb::text_width(text) <= NAME_BOARD_WIDTH)
                {
                    break;
                }

                bn::string<16>& longer = sb::text_width(a) >= sb::text_width(b) ? a : b;
                bool dotted = ! longer.empty() && longer.back() == '.';

                if(longer.size() <= 2)
                {
                    break;
                }

                longer.resize(longer.size() - (dotted ? 2 : 1));
                longer.push_back('.');
            }

            return text;
        }

        static int score_card_x(int card)
        {
            return SCORE_CARD_X[card] + 1 + 4 - 120;
        }

        // Flips the scoreboard cards to the score: "03 02" (red for you, green for them).
        void update_score_cards()
        {
            int mine = bn::min(my_points, 99);
            int theirs = bn::min(cpu_points, 99);
            const int digits[4] = { mine / 10, mine % 10, 10 + theirs / 10, 10 + theirs % 10 };

            for(int i = 0; i < 4; ++i)
            {
                score_cards[i].set_tiles(bn::sprite_items::pingpong_digits.tiles_item(), digits[i]);
            }
        }

        void show_message(const bn::string_view& text, sb::text_color color, int frames)
        {
            message_label.set(0, -14, text, color, sb::align::CENTER);
            message_timer = frames;
        }

        void hide_hud()
        {
            hide_serve_bar();
            score_label.clear();
            timing_label.clear();
            timing_timer = 0;
            message_label.clear();
            hint_label.clear();
            message_timer = 0;
            meter.set_visible(false);
        }

        // ------------------------------------------------------------------------------- input
        int aim_input() const
        {
            return keys::left_held() ? -1 : keys::right_held() ? 1 : 0;
        }

        void stop_charging()
        {
            charging = false;
            charge = 0;
            charge_button = 0;

            if(me)
            {
                me->charge_side = 0;
                me->charge_full = false;
            }
        }

        // ------------------------------------------------------------------------------- shots
        bn::fixed default_aim_x() const
        {
            return clamp(ball.x / 2, -16, 16);
        }

        // Automatic swing (taps and no button).
        void player_hit()
        {
            // (Tapping A/B for a drive or a lob was removed: A and B are only for smashes.)
            int aim = aim_input();
            shot_kind kind = SHOT_PLAIN;
            int speedup = bn::min(rally_hits / RALLY_HITS_PER_SPEEDUP, RALLY_SPEEDUP_MAX);
            bn::fixed tx = default_aim_x();
            bn::fixed tz;
            int frames;
            int power;

            switch(kind)
            {
            case SHOT_DRIVE:
                tz = DRIVE_DEPTH;
                frames = DRIVE_FRAMES - speedup;
                tx = aim ? bn::fixed(aim * DRIVE_AIM_X) : tx;
                power = DRIVE_POWER;
                break;
            case SHOT_LOB:
                tz = LOB_DEPTH;
                frames = LOB_FRAMES;
                tx = aim ? bn::fixed(aim * LOB_AIM_X) : tx;
                power = LOB_POWER;
                break;
            default:
                tz = PLAIN_DEPTH;
                frames = PLAIN_FRAMES - speedup;
                power = PLAIN_POWER;
                break;
            }

            me->start_swing(ball.x, ball_screen_y());
            ball.spin = 0;
            plan_shot(ball, tx, tz, frames);
            last_perfect = false;
            count_return(true);
            after_hit(PLAYER, kind, power);
            sb::sfx(bn::sound_items::sfx_paddle);
        }

        // Can a charged swing reach the ball right now? (Forehand reaches further right, backhand left.)
        bool charged_reach(bn::fixed& dx, bn::fixed& dz) const
        {
            dx = ball.x - me->x;
            dz = ball.z - me->z;
            bn::fixed right = charge_button == 1 ? PLAYER_REACH_X + CHARGE_REACH_STRONG : PLAYER_REACH_X - CHARGE_REACH_WEAK;
            bn::fixed left = charge_button == 2 ? PLAYER_REACH_X + CHARGE_REACH_STRONG : PLAYER_REACH_X - CHARGE_REACH_WEAK;
            return ball.h >= HIT_MIN_H && dz >= -(PLAYER_REACH_FRONT + CHARGE_REACH_FRONT) && dz <= PLAYER_REACH_BACK &&
                   dx <= right && dx >= -left;
        }

        // A return of yours against Ma Long: without a timed swing, or with one (MALONG_SUPER_AFTER without one in a
        // row: the Dragon Smash).
        void count_return([[maybe_unused]] bool no_swing)
        {
#ifdef SBT_PONG_SUPER
            no_swing = true;            // test builds: every return counts
#endif
            mistimed = malong && ! training && no_swing ? mistimed + 1 : 0;

            if(mistimed > 0)
            {
                SB_EV("pingpong mistimed ", mistimed);
            }
        }

        // Held the smash too long: a slow, soft block (the CPU will probably attack it).
        void weak_block()
        {
            me->start_swing(ball.x, ball_screen_y());
            stop_charging();
            ball.spin = 0;
            plan_shot(ball, default_aim_x(), LOB_DEPTH, LOB_FRAMES + 6);
            last_perfect = false;
            count_return(true);
            after_hit(PLAYER, SHOT_LOB, 0);
            sb::sfx(bn::sound_items::sfx_paddle);
            show_message("Too late! Weak return", sb::text_color::WHITE, 40);
        }

        // You let go of A/B after charging.
        void release_charge()
        {
            bn::fixed dx, dz;
            bool can_hit = st == state::RALLY && ! point_decided && hitter == CPU && bounces == 1 &&
                           charged_reach(dx, dz);

            if(! can_hit)
            {
                // Swung at nothing (too early or too late).
                if(st == state::RALLY && ! point_decided && hitter == CPU && bounces <= 1 && ball.z < me->z)
                {
                    show_timing_hint("Too early");
                }

                me->start_swing(me->x + me->charge_side * 12, me->center_y() - 4);
                sb::sfx(bn::sound_items::sfx_whoosh);
                stop_charging();
                a_age = b_age = 1000;
                return;
            }

            int pct = bn::min(charge * 100 / level->charge_frames, 100);
            bool sweet = dz >= -level->sweet_front && dz <= level->sweet_back;
            bool perfect = pct >= PERFECT_CHARGE && sweet;
            bool high = ball.h >= SMASH_MIN_HEIGHT;

            // Forehand goes to the left side of the table, backhand to the right side.
            int side = charge_button == 1 ? -1 : 1;
            int aim = aim_input();
            int width = aim == side ? SMASH_WIDE_X : aim == -side ? SMASH_NARROW_X : SMASH_SIDE_X;
            // The wobble only ever pulls the smash in towards the middle, never out, and it always lands well
            // inside the table (a wide smash on Hard could go out).
            int wobble = perfect ? SMASH_WOBBLE_PERFECT : SMASH_WOBBLE;
            int x = side * width;
            x -= (x > 0 ? 1 : x < 0 ? -1 : 0) * sb::rand_range(0, wobble);
            bn::fixed tx = clamp(bn::fixed(x), -(TABLE_HALF_W - 8), TABLE_HALF_W - 8);
            int slow = high ? SMASH_SLOW_FRAMES : POWER_SLOW_FRAMES;
            int fast = high ? SMASH_FAST_FRAMES : POWER_FAST_FRAMES;
            int frames = slow - (slow - fast) * pct / 100 - (perfect ? PERFECT_FRAMES_BONUS : 0);
            int power = (high ? SMASH_POWER : POWER_DRIVE_POWER) + CHARGE_POWER * pct / 100 + (perfect ? PERFECT_POWER : 0);
            bn::fixed hit_x = ball.x, hit_y = ball_screen_y();

            me->start_smash(hit_x, hit_y);
            ball.spin = 0;
            plan_shot(ball, tx, SMASH_DEPTH, frames);
            stop_charging();
            last_perfect = perfect;
            count_return(false);
            after_hit(PLAYER, high ? SHOT_SMASH : SHOT_POWER, power);

            // The ball waits where it is until the paddle gets there (see tick), then the hit happens:
            // trail, sound, and for a PERFECT one the hit-stop, flash, shake and star.
            ball_hold = SMASH_CONTACT_FRAMES;
            pending_perfect = perfect;

            if(perfect)
            {
                show_message(high ? "PERFECT SMASH!" : "PERFECT SHOT!", sb::text_color::YELLOW, 50);
            }
            else
            {
                show_message(high ? "Smash!" : "Power shot!", sb::text_color::YELLOW, 36);

                // Why it wasn't PERFECT: a small hint over your head.
                const char* why = dz < -level->sweet_front ? "Early" : dz > level->sweet_back ? "Late" :
                                  "More power";
                show_timing_hint(why);
            }
        }

        // The paddle reached the ball: off it goes.
        void smash_contact()
        {
            if(contact_by_cpu)
            {
                contact_by_cpu = false;

                if(contact_attack && malong)
                {
                    start_trail(ball.x, ball_screen_y(), 24);     // his smashes are fast: a ghost trail
                }

                sb::sfx(contact_attack ? bn::sound_items::sfx_smash : bn::sound_items::sfx_paddle);
                return;
            }

            start_trail(ball.x, ball_screen_y(), 40);

            if(pending_perfect)
            {
                freeze = PERFECT_FREEZE_FRAMES;
                shake = PERFECT_SHAKE_FRAMES;
                flash = PERFECT_FLASH;
                start_burst(ball.x, ball_screen_y());
                start_whoosh();
                sb::sfx(bn::sound_items::sfx_pp_perfect);
            }
            else
            {
                sb::sfx(bn::sound_items::sfx_smash);
            }
        }

        // A small note over your head after a smash that wasn't PERFECT ("Early", "Late", "More power").
        void show_timing_hint(const char* text)
        {
            timing_label.set(me->x.round_integer(), me->center_y() - 26, text, sb::text_color::WHITE,
                             sb::align::CENTER);
            timing_timer = TIMING_HINT_FRAMES;
        }

        void start_trail(bn::fixed x, bn::fixed y, int frames)
        {
            trail_timer = frames;

            for(int i = 0; i < TRAIL_LENGTH * 3; ++i)
            {
                history_x[i] = x;
                history_y[i] = y;
            }
        }

        void start_burst(bn::fixed x, bn::fixed y)
        {
            burst_timer = 14;
            burst.set_position(x.round_integer(), y.round_integer());
        }

        // The whoosh sound of a PERFECT swing.
        void start_whoosh()
        {
            sb::sfx(bn::sound_items::sfx_whoosh);
        }

        void player_serve(int quality)
        {
            int aim = aim_input();
            bool fast = toss_kind == SHOT_SERVE_FAST;
            bn::fixed tx = aim ? bn::fixed(aim * SERVE_AIM_X) : bn::fixed(sb::rand_range(-18, 18));
            me->start_serve_swing();
            bn::fixed hit_x = ball.x, hit_y = ball_screen_y();
            // A serve is never a PERFECT smash (this used to keep the value from the last point, so after a
            // PERFECT smash winner your next serve could be "Blocked!" back as if it were that smash).
            last_perfect = false;

            // First the ball goes down onto your own side (always onto the table: from the edge of the rug the
            // ball is tossed outside the table, and aiming out wide used to make it miss the table: "Out!") ...
            ball.spin = 0;
            bn::fixed first_x = clamp(ball.x + (tx - ball.x) / 4, -(TABLE_HALF_W - 4), TABLE_HALF_W - 4);

            if(fast && quality == SERVE_PERFECT)
            {
                plan_shot(ball, first_x, SERVE_OWN_BOUNCE_Z, SERVE_PERFECT_HOP_FRAMES[player_level_index()], 1);
            }
            else
            {
                plan_shot(ball, first_x, SERVE_OWN_BOUNCE_Z, SERVE_FIRST_FRAMES);
            }

            // ... then (after that bounce) on to here.
            serve_bounce_pending = true;
            serve_tx = tx;
            serve_tz = fast ? SERVE_FAST_DEPTH : SERVE_SPIN_DEPTH;
            serve_frames = ! fast ? SERVE_SPIN_FRAMES[quality] :
                           quality == SERVE_PERFECT ? SERVE_PERFECT_FRAMES[player_level_index()] : SERVE_FAST_FRAMES[quality];
            int dir = aim ? aim : (sb::rand_range(0, 1) ? 1 : -1);
            serve_spin = fast ? bn::fixed(0) : SERVE_SPIN_AMOUNT[quality] * dir;
            int power = fast ? SERVE_FAST_POWER[quality] : SERVE_SPIN_POWER[quality];
            after_hit(PLAYER, fast ? SHOT_SERVE_FAST : SHOT_SERVE_SPIN, power);

            if(quality == SERVE_PERFECT)
            {
                // Like a PERFECT smash: hit-stop, flash, shake, a ghost trail behind the ball (again after its
                // first bounce, see update_ball), a star and a whoosh.
                freeze = PERFECT_FREEZE_FRAMES;
                flash = PERFECT_FLASH;
                shake = PERFECT_SHAKE_FRAMES;
                start_trail(hit_x, hit_y, 30);
                start_burst(hit_x, hit_y);
                start_whoosh();
                sb::sfx(bn::sound_items::sfx_pp_perfect);
                show_message(fast ? "Perfect serve!" : "Perfect spin!", sb::text_color::YELLOW, 40);
            }
            else if(quality == SERVE_GOOD)
            {
                sb::sfx(bn::sound_items::sfx_paddle);
                show_message("Strong serve!", sb::text_color::WHITE, 30);
            }
            else
            {
                sb::sfx(bn::sound_items::sfx_paddle);

                if(quality == SERVE_WEAK)
                {
                    show_message("Weak serve...", sb::text_color::WHITE, 30);
                }
            }
        }

        void cpu_serve()
        {
            bool spin = sb::rand_range(0, 99) < level->spin_serve_percent;
            // From a corner, usually across the table (and sometimes straight down the line).
            int across = cpu->x > 0 ? -1 : 1;
            bn::fixed tx = sb::rand_range(0, 3) ? bn::fixed(across * sb::rand_range(10, 30)) :
                                                  bn::fixed(-across * sb::rand_range(14, 28));
            cpu->start_serve_swing();
            ball.spin = 0;
            plan_shot(ball, ball.x + (tx - ball.x) / 4, -SERVE_OWN_BOUNCE_Z, SERVE_FIRST_FRAMES);
            serve_bounce_pending = true;
            serve_tx = tx;
            serve_tz = sb::rand_range(16, 28);
            serve_frames = level->serve_frames + (spin ? 6 : 0);
            serve_spin = spin ? SERVE_SPIN_AMOUNT[1] * (sb::rand_range(0, 1) ? 1 : -1) : bn::fixed(0);
            after_hit(CPU, SHOT_CPU_SERVE, 0);
            sb::sfx(bn::sound_items::sfx_paddle);
        }

        // A spot on your side, away from where you stand when `away` is set.
        bn::fixed cpu_aim_x(bool away, int min_off, int max_off) const
        {
            if(away)
            {
                int dir = me->x < 0 ? 1 : -1;
                return dir * sb::rand_range(min_off, max_off);
            }

            return sb::rand_range(-max_off, max_off);
        }

        // Ma Long's shots to the middle of the table fly a little faster (decision 0055); everyone else's: 0.
        int centre_faster(bn::fixed tx) const
        {
            if(! malong)
            {
                return 0;
            }

            int off = bn::abs(tx).round_integer();
            return off >= MALONG_CENTRE_X ? 0 : (MALONG_CENTRE_X - off) * MALONG_CENTRE_FASTER / MALONG_CENTRE_X;
        }

        // Where a ball of the CPU's that isn't hit yet will reach you (x), at your usual depth.
        static bn::fixed arrival_x(ball_state b)
        {
            for(int f = 0; f < 200 && b.z < PLAYER_START_Z; ++f)
            {
                step_ball(b);
            }

            return b.x;
        }

        // Ma Long's spin lob (decisions 0088, 0097): it curves through the air and drifts sideways off the bounce,
        // MALONG_SPIN_DRIFT_MIN..MAX px, not the way a plain lob from there would go on.
        void spin_lob()
        {
            constexpr int TEST_SPIN = 64, TEST_X = 16;
            const int tz = sb::rand_range(8, 18);
            const ball_state start = ball;

            // The drift (in 1/16 px) with this aim and spin. It's linear in both, so three tries give the rest.
            auto drift = [&](int tx, int spin)
            {
                ball = start;
                ball.spin = bn::fixed::from_data(spin);
                plan_shot(ball, tx, tz, CPU_WEAK_FRAMES);
                return ((arrival_x(ball) - tx) * 16).round_integer();
            };

            const int plain = drift(0, 0);
            const int per_x = drift(TEST_X, 0) - plain;
            const int per_spin = bn::max(drift(0, TEST_SPIN) - plain, 1);
            int tx = 0;
            int spin = 0;

            for(int attempt = 0; attempt < 40; ++attempt)
            {
                tx = sb::rand_range(-14, 14);
                int want = sb::rand_range(MALONG_SPIN_DRIFT_MIN, MALONG_SPIN_DRIFT_MAX) * (sb::rand_range(0, 1) ? 1 : -1);
                // (Whole numbers: a bn::fixed product rounds numbers as small as a spin to 0.)
                spin = (want * 16 - plain - per_x * tx / TEST_X) * TEST_SPIN / per_spin;

                if(bn::abs(spin) >= MALONG_SPIN_MIN && bn::abs(spin) <= MALONG_SPIN_MAX &&
                   bn::abs(tx + want) < MALONG_SPIN_LOB_X)
                {
                    break;
                }

                spin = bn::clamp(spin, -MALONG_SPIN_MAX, MALONG_SPIN_MAX);
            }

            [[maybe_unused]] int got = drift(tx, spin);     // (this also sets the ball off)
            SB_EV("pingpong spin lob ", ball.spin, " lands ", tx, " drifts ", got / 16, " from ", start.x);
        }

        void cpu_hit()
        {
            int speedup = bn::min(rally_hits / RALLY_HITS_PER_SPEEDUP, RALLY_SPEEDUP_MAX);
            // (Its paddle is on the other side from where the shot goes, then swings across.)
            cpu->start_topspin(ball.x, ball_screen_y(), cpu->windup != 0 ? -cpu->windup : ball.x >= cpu->x ? 1 : -1);
            cpu->windup = 0;
            ball.spin = 0;
            shot_kind kind = SHOT_CPU_NORMAL;
            // Its shot goes the way it showed (see think_cpu).
            bn::fixed tx = cpu_shot_x;

            switch(plan)
            {
            case PLAN_ATTACK:
                kind = SHOT_CPU_ATTACK;
                plan_shot(ball, tx, sb::rand_range(22, 32), level->attack_frames - speedup - centre_faster(tx));
                break;
            case PLAN_NORMAL:
                plan_shot(ball, tx, sb::rand_range(14, 30), level->normal_frames - speedup - centre_faster(tx));
                break;
            case PLAN_WEAK:
                // A slow, high floater: short, so it bounces up high. Smash it!
                kind = SHOT_CPU_WEAK;
                if(malong && sb::rand_range(0, 99) < MALONG_SPIN_LOB_PCT)
                {
                    spin_lob();
                }
                else
                {
                    plan_shot(ball, tx, sb::rand_range(8, 18), CPU_WEAK_FRAMES);
                }
                break;
            default:
            {
                kind = SHOT_CPU_ERROR;
                int which = sb::rand_range(0, 2);

                if(which == 0)
                {
                    // Into the net: a flat ball that reaches the net low.
                    int t = 22;
                    ball.vx = bn::fixed(sb::rand_range(-10, 10)) / t;
                    ball.vz = -ball.z / t;
                    ball.vh = (GRAVITY * (t * (t + 1) / 2) + NET_HEIGHT / 2 - ball.h) / t;
                }
                else if(which == 1)
                {
                    // Long: sails past the end of the table.
                    plan_shot(ball, tx / 2, TABLE_NEAR_Z + sb::rand_range(12, 20), level->normal_frames);
                }
                else
                {
                    // Wide: lands off the side of the table (the side it turned to).
                    int dir = cpu_shot_side;
                    plan_shot(ball, dir * (TABLE_HALF_W + sb::rand_range(10, 18)), sb::rand_range(10, 26),
                              level->normal_frames);
                }
                break;
            }
            }

            if(kind == SHOT_CPU_WEAK && malong)
            {
                ++malong_lobs;
                show_message("Ma Long lobs! Smash it!", sb::text_color::WHITE, 30);

                if(malong_lobs == 1)
                {
                    shot_in = 12;               // (dev ROM: a screenshot of his first lob, high in the air)
                    shot_name = "pingpong_malong_lob";
                }
            }
            else if(kind == SHOT_CPU_ATTACK && malong && ! malong_smash_shot)
            {
                malong_smash_shot = true;
                shot_in = 7;                    // (his first smash, flying with its trail)
                shot_name = "pingpong_malong_smash";
            }
            else if(kind == SHOT_CPU_WEAK)
            {
                show_message(last_perfect ? "Blocked! Smash again!" : "A floater! Smash it!", sb::text_color::WHITE, 30);
            }

            cpu_last_kind = kind;

            after_hit(CPU, kind, 0);

            // Like yours, the ball waits for its paddle; the sound comes on contact.
            ball_hold = SMASH_CONTACT_FRAMES;
            pending_perfect = false;
            contact_by_cpu = true;
            contact_attack = kind == SHOT_CPU_ATTACK;
        }

        void after_hit(int who, shot_kind kind, int power)
        {
            hitter = who;
            bounces = 0;
            whiffed = false;
            last_shot = kind;
            ++rally_hits;
            a_age = b_age = 1000;
            st = state::RALLY;
            hint_label.clear();

            if(who == PLAYER)
            {
                incoming_power = power;

                if(training && drill != DRILL_SERVE)
                {
                    pick_robot_target();
                }

                think_cpu(kind, power);
            }
            else
            {
                // Walk back toward the middle, but after a hard shot it needs a moment first.
                cpu_boost = 1;
                trail_timer = 0;
                cpu_target_x = cpu->x / 3;
                cpu_target_z = CPU_HOME_Z;
                cpu_reaction = bn::max(0, incoming_power - RECOVER_FROM_POWER) * RECOVER_PERCENT / 100;
                incoming_power = 0;
            }
        }

        // The CPU sees your shot, works out where it can hit it and how hard that will be,
        // and decides what to do with it (and where its own shot will go).
        void think_cpu(shot_kind kind, int power)
        {
            if(training)
            {
                return;     // the robot never hits back: the ball just flies into its net
            }

            ball_state b = ball;
            int bounce_count = 0;
            int home_frame = -1, any_frame = -1, last_frame = 0;
            ball_state home_pos = b, any_pos = b, last_pos = b;
            bool own_bounce_first = serve_bounce_pending;   // a serve bounces on your side first

            for(int f = 1; f < 240; ++f)
            {
                contact c = step_ball(b);

                if(c == C_NET || c == C_FLOOR)
                {
                    break;
                }

                if(c == C_TABLE)
                {
                    if(b.z > 0)
                    {
                        if(own_bounce_first)
                        {
                            break;      // planned again after that bounce: think_cpu runs again then
                        }

                        break;
                    }

                    if(++bounce_count >= 2)
                    {
                        break;
                    }
                }

                if(bounce_count == 1 && b.h >= HIT_MIN_H)
                {
                    last_frame = f;
                    last_pos = b;

                    if(any_frame < 0 && b.z <= CPU_Z_MAX + CPU_REACH_FRONT - 2)
                    {
                        any_frame = f;
                        any_pos = b;
                    }

                    if(b.z <= CPU_HOME_Z + CPU_REACH_FRONT - 2)
                    {
                        home_frame = f;
                        home_pos = b;
                        break;
                    }
                }
            }

            int frame;
            ball_state at;
            bn::fixed stand_z;

            if(home_frame >= 0)
            {
                frame = home_frame;
                at = home_pos;
                stand_z = CPU_HOME_Z;
            }
            else if(any_frame >= 0)
            {
                frame = any_frame;
                at = any_pos;
                stand_z = clamp(at.z - CPU_REACH_FRONT + 3, CPU_Z_MIN, CPU_Z_MAX);
            }
            else
            {
                // Unreachable (or going out, or a serve still on your side): run toward it anyway.
                frame = bn::max(last_frame, 1);
                at = last_pos;
                stand_z = CPU_Z_MAX;
            }

            // Stand with the ball on the closer side.
            bn::fixed off = at.x >= cpu->x ? -CPU_HAND_OFFSET : CPU_HAND_OFFSET;
            cpu_target_x = clamp(at.x + off, -CPU_X_LIMIT, CPU_X_LIMIT);
            cpu_target_z = stand_z;
            cpu_reaction = level->reaction;

            if(own_bounce_first)
            {
                return;     // decide properly once the serve has bounced on your side
            }

            bn::fixed dist = bn::abs(cpu_target_x - cpu->x) + bn::abs(cpu_target_z - cpu->z) / 2;
            dist = bn::max(dist - (CPU_REACH_X - CPU_HAND_OFFSET), bn::fixed(0));
            int avail = bn::max(frame - level->reaction, 1);
            bool smash = kind == SHOT_SMASH || kind == SHOT_POWER;
            bn::fixed run = dist / (level->speed * (smash ? dash_now(level->smash_dash) : bn::fixed(1)) * avail);
            int difficulty = power + (run * CPU_RUN_WEIGHT).round_integer() + sb::rand_range(-CPU_JITTER, CPU_JITTER);

            // Hard shots: the harder they are, the more likely a slow floater comes back.
            int weak_start = level->weak_from - level->weak_chance_range;
            int weak_chance = difficulty <= weak_start ? 0 :
                              bn::min(100, (difficulty - weak_start) * 100 / level->weak_chance_range);

            // A great serve is rewarded: the return is (very likely) a slow floater.
            if(kind == SHOT_SERVE_FAST || kind == SHOT_SERVE_SPIN)
            {
                if(serve_quality_of_last == SERVE_PERFECT)
                {
                    weak_chance = bn::max(weak_chance, level->perfect_serve_floater);
                }
                else if(serve_quality_of_last == SERVE_GOOD)
                {
                    weak_chance = bn::max(weak_chance, level->good_serve_floater);
                }
            }

            // Too hard: it misses (or hits it out). Hard: a slow floater. Otherwise (below) it attacks easy balls
            // and plays a normal shot on the rest. (These used to be overwritten by the attack / normal choice, so
            // the CPU never missed or floated on purpose.)
            bool decided = true;
            plan = PLAN_NORMAL;

            if(home_frame < 0 && any_frame < 0)
            {
                plan = PLAN_ERROR;
            }
            else if(difficulty >= level->miss_from)
            {
                plan = PLAN_ERROR;
            }
            else if(difficulty >= level->weak_from || sb::rand_range(0, 99) < weak_chance)
            {
                plan = PLAN_WEAK;
            }
            else if(difficulty >= level->miss_from - 12 && (kind == SHOT_SERVE_FAST || kind == SHOT_SERVE_SPIN))
            {
                plan = PLAN_WEAK;   // a serve close to an ace: it just gets it back
            }
            else
            {
                decided = false;
            }

            // A PERFECT smash usually wins the point, but it can be blocked back, especially when it goes
            // right at the CPU (it hardly has to move).
            if(last_perfect && plan == PLAN_ERROR && (home_frame >= 0 || any_frame >= 0))
            {
                int chance = level->perfect_return + (dist < 18 ? level->perfect_return_close : 0);

                if(sb::rand_range(0, 99) < chance)
                {
                    // (Ma Long: only some of them as a floater, decision 0054)
                    plan = malong && sb::rand_range(0, 99) >= MALONG_PERFECT_RETURN_FLOATER ? PLAN_NORMAL : PLAN_WEAK;
                    cpu_boost = dash_now(bn::max(level->smash_dash, bn::fixed(1.5)));   // it dives to block it
                }
            }
            else if(! decided && (difficulty < level->attack_below || (kind == SHOT_LOB && at.h >= SMASH_MIN_HEIGHT) ||
                                  (malong && smash && ! last_perfect && difficulty < MALONG_ATTACK_POWER_BELOW)))
            {
                plan = PLAN_ATTACK;
            }
            else if(! decided)
            {
                plan = PLAN_NORMAL;
            }

            // Easy: most smashes that aren't PERFECT still come back (as a floater), it dives for them.
            if(smash && ! last_perfect && plan == PLAN_ERROR && (home_frame >= 0 || any_frame >= 0) &&
               sb::rand_range(0, 99) < level->smash_save)
            {
                plan = PLAN_WEAK;
                cpu_reaction = 0;
                cpu_boost = dash_now(2);
            }

            // A smash out wide: on Medium and Hard it dives for it (runs faster, so it reaches more of them).
            if(smash && plan != PLAN_ERROR && level->smash_dash > 1 && dist > 12)
            {
                cpu_boost = bn::max(cpu_boost, dash_now(level->smash_dash));
            }

            // Each smash puts it a little more off balance for the rest of the rally.
            if(smash)
            {
                int steps = (last_perfect ? 2 : 1) + (run >= TIRED_STRETCH ? 1 : 0);
                cpu_tired = bn::min(cpu_tired + steps, TIRED_MAX);
            }

            // A PERFECT topspin serve is fast: the CPU gets it back 3 times in 5 on Easy, 7 in 10 on Medium and
            // 9 in 10 on Hard. On Easy always as a slow, high lob (smash it!); higher up it mixes in normal shots,
            // and on Hard now and then an attack. When it goes for it, it reads it straight away (no reaction
            // time) and dashes, so it can reach the far corner.
            // A PERFECT backspin serve curves away: it's an ace about 1 time in 3 on Easy, 1 in 4 on Medium and
            // less on Hard; otherwise it dives for it and gets a slow lob back.
            if(kind == SHOT_SERVE_SPIN && serve_quality_of_last == SERVE_PERFECT)
            {
                if(sb::rand_range(0, 99) < level->perfect_spin_return)
                {
                    plan = PLAN_WEAK;
                    cpu_reaction = 0;
                    cpu_boost = 2;
                }
                else
                {
                    plan = PLAN_ERROR;
                }
            }

            if(kind == SHOT_SERVE_FAST && serve_quality_of_last == SERVE_PERFECT)
            {
                if(sb::rand_range(0, 99) < level->perfect_serve_return)
                {
                    int roll = sb::rand_range(0, 99);
                    plan = roll < level->perfect_serve_lob ? PLAN_WEAK :
                           roll < level->perfect_serve_lob + level->perfect_serve_attack ? PLAN_ATTACK : PLAN_NORMAL;
                    cpu_reaction = 0;
                    cpu_boost = 2;          // it dives for it, for this one ball
                }
                else
                {
                    plan = PLAN_ERROR;
                }
            }

            // MALONG_SUPER_AFTER returns in a row without a timed swing: Ma Long gets to this one, whatever it takes (decision 0088).
            super_next = mistimed >= MALONG_SUPER_AFTER && (home_frame >= 0 || any_frame >= 0);

            if(super_next)
            {
                plan = PLAN_ATTACK;
                cpu_reaction = 0;
                cpu_boost = 2;
            }

            // Where its shot will go (it turns that way before hitting, so you can read it).
            switch(plan)
            {
            case PLAN_ATTACK:
                cpu_shot_x = cpu_aim_x(true, 16, 34);
                break;
            case PLAN_NORMAL:
                cpu_shot_x = cpu_aim_x(sb::rand_range(0, 1) == 0, 6, 30);
                break;
            case PLAN_WEAK:
                cpu_shot_x = sb::rand_range(-14, 14);
                break;
            default:
                cpu_shot_x = sb::rand_range(0, 1) ? 20 : -20;
                break;
            }

            // Forehand or backhand? It faces you, so its forehand (its right hand, on the screen-left) swings
            // across and sends the ball to the screen-right, and its backhand the other way, like yours seen in
            // a mirror. The shot goes at least a little to one side of where it meets the ball.
            if(bn::abs(cpu_shot_x - at.x) < 10)
            {
                cpu_shot_x = at.x + (cpu_shot_x >= at.x ? 10 : -10);
            }

            cpu_shot_x = clamp(cpu_shot_x, -(TABLE_HALF_W - 4), TABLE_HALF_W - 4);
            cpu_shot_side = cpu_shot_x >= at.x ? 1 : -1;

            // It stands so the ball comes to its paddle side: right of the ball for a forehand, left of it for a
            // backhand.
            int paddle = -cpu_shot_side;
            cpu_target_x = clamp(at.x - paddle * CPU_HAND_OFFSET, -CPU_X_LIMIT, CPU_X_LIMIT);

            if(DEBUG_LOG)
            {
                BN_LOG("PP shot kind=", int(kind), " frame=", frame, " run=", run, " diff=", difficulty,
                       " plan=", int(plan));
            }

#if defined(SBT_PONG_BOT) && defined(SBT_PONG_BOT_POINTS)
            BN_LOG("PPSHOT kind ", int(kind), " power ", power, " frame ", frame, " run ", run, " diff ", difficulty,
                   " plan ", int(plan), " perfect ", int(last_perfect));
#endif
        }

        // ------------------------------------------------------------------------------- points
        void award(int winner, const bn::string_view& why)
        {
            if(point_decided)
            {
                return;
            }

            if(training)
            {
                training_rep(winner == PLAYER, why);
                return;
            }

            point_decided = true;
            last_winner = winner;
            st = state::POINT;
            timer = 0;
            stop_charging();
            cpu->windup = 0;
            serve_bounce_pending = false;

            if(winner == PLAYER)
            {
                ++my_points;
                sb::sfx(bn::sound_items::sfx_point);
                show_message(why, sb::text_color::YELLOW, POINT_PAUSE_FRAMES);

#ifndef SBT_PONG_BOT
                if(match_over() && ! malong)
                {
                    sb::bank_ornament(sb::GAME_PINGPONG, g_level_choice, 1);     // saved now; its banner comes with the results
                }
#endif
            }
            else
            {
                ++cpu_points;
#ifdef SBT_PONG_BOT_NOCHARGE
                BN_LOG("PPNC lost ", why, " rally ", rally_hits);
#endif
                sb::sfx(bn::sound_items::sfx_miss);
                show_message(why, sb::text_color::RED, POINT_PAUSE_FRAMES);
            }

            update_score_label();
            cheer_timer = CHEER_FRAMES;

            if(DEBUG_LOG)
            {
                BN_LOG("PP point winner=", winner, " score=", my_points, "-", cpu_points, " rally=", rally_hits,
                       " why=", why);
            }

#if defined(SBT_PONG_BOT) && defined(SBT_PONG_BOT_POINTS)
            BN_LOG("PPPOINT ", winner == PLAYER ? "bot" : "cpu", " ", why, " rally ", rally_hits, " last ", int(last_shot),
                   " cpu_last ", int(cpu_last_kind), " server ", server, " serveq ", serve_quality_of_last);
#endif
        }

        void receiver_failed()
        {
            int receiver = 1 - hitter;

            if(receiver == CPU)
            {
                bool ace = last_shot == SHOT_SERVE_FAST || last_shot == SHOT_SERVE_SPIN;
                award(PLAYER, last_shot == SHOT_SMASH ? "Smash winner!" : ace ? "Ace!" : "Nice shot!");
            }
            else
            {
                award(CPU, "Missed it!");
            }
        }

        void hitter_fault(const bn::string_view& why)
        {
            award(1 - hitter, why);
        }

        // ------------------------------------------------------------------------------- frame
        bn::fixed ball_screen_y() const
        {
            return ball.z + NET_SCREEN_Y - ball.h;
        }

        void update_ball()
        {
            if(point_decided && (bn::abs(ball.x) > 160 || ball.z > 110 || ball.z < -110))
            {
                return;
            }

            bool at_back_net = ball.z < TABLE_FAR_Z - CATCH_BEYOND;
            bool at_side_net = ball.z < NET_SIDE_FROM_Z && bn::abs(ball.x) > NET_SIDE_X;

            if(training && ! caught && hitter == PLAYER && ! serve_bounce_pending && (at_back_net || at_side_net))
            {
                // Into the robot's net: in if it bounced on the robot's side first, long if it didn't.
                catch_ball();

                if(! point_decided)
                {
                    if(bounces >= 1)
                    {
                        receiver_failed();
                    }
                    else
                    {
                        hitter_fault("Long!");
                    }
                }
            }

            contact c = step_ball(ball);

            if(caught && ball.h <= NET_REST_H)
            {
                ball.h = NET_REST_H;    // dropped into the tray
                ball.vh = 0;
            }

            if(point_decided)
            {
                if(c == C_FLOOR || c == C_TABLE)
                {
                    if(ball.vh > bn::fixed(0.6))
                    {
                        sb::sfx(bn::sound_items::sfx_bounce);
                    }
                }

                return;
            }

            if(c == C_NET)
            {
                sb::sfx(bn::sound_items::sfx_bump);
                hitter_fault("Net!");
                return;
            }

            if(c == C_TABLE)
            {
                sb::sfx(bn::sound_items::sfx_bounce);
                int side_hit = ball.z > 0 ? PLAYER : CPU;
                trail_timer = 0;

                if(serve_bounce_pending)
                {
                    serve_bounce_pending = false;

                    if(side_hit != hitter)
                    {
                        hitter_fault("Bad serve!");
                        return;
                    }

                    // A good serve: on over the net now.
                    ball_state from = ball;
                    ball.spin = serve_spin;
                    ball.dip = hitter == PLAYER && last_shot == SHOT_SERVE_FAST && serve_quality_of_last == SERVE_PERFECT ?
                               SERVE_TOPSPIN_DIP : bn::fixed(0);
                    plan_shot(ball, serve_tx, serve_tz, serve_frames);

                    // A serve must stay playable: from a corner, aimed across and curving away (a backspin serve),
                    // it used to carry on sideways after its bounce to far past where the receiver can reach.
                    // Then: less curve, and if that isn't enough, aim it a little further in.
                    for(int attempt = 0; attempt < 6 && ! serve_reachable(); ++attempt)
                    {
                        if(attempt < 2 && serve_spin != 0)
                        {
                            serve_spin /= 2;
                        }
                        else
                        {
                            serve_tx = serve_tx * 4 / 5;
                        }

                        bn::fixed dip = ball.dip;
                        ball = from;
                        ball.spin = serve_spin;
                        ball.dip = dip;
                        plan_shot(ball, serve_tx, serve_tz, serve_frames);
                    }

                    if(hitter == PLAYER && serve_quality_of_last == SERVE_PERFECT)
                    {
                        start_trail(ball.x, ball_screen_y(), 40);
                    }

                    if(hitter == PLAYER)
                    {
                        think_cpu(last_shot, last_shot == SHOT_SERVE_SPIN ?
                                  SERVE_SPIN_POWER[serve_quality_of_last] : SERVE_FAST_POWER[serve_quality_of_last]);
                    }

                    return;
                }

                if(side_hit == hitter)
                {
                    hitter_fault("Net!");
                }
                else if(++bounces >= 2)
                {
                    receiver_failed();
                }

                return;
            }

            if(c == C_FLOOR)
            {
                sb::sfx(bn::sound_items::sfx_bounce);

                if(bounces == 0)
                {
                    hitter_fault("Out!");
                }
                else
                {
                    receiver_failed();
                }
            }
        }

        void check_hits()
        {
            if(point_decided || bounces != 1)
            {
                return;
            }

            if(hitter == CPU)
            {
                if(charging)
                {
                    // You hit by letting go of the button. Held too long, and the ball is about to pass you:
                    // you just block it back, weakly.
                    bn::fixed cdx, cdz;

                    if(charged_reach(cdx, cdz) && cdz >= PLAYER_REACH_BACK - 2)
                    {
                        weak_block();
                    }

                    return;
                }

                bn::fixed dx = ball.x - me->x;
                bn::fixed dz = ball.z - me->z;

                if(ball.h >= HIT_MIN_H && dz >= -AUTO_HIT_FRONT && dz <= PLAYER_REACH_BACK &&
                   bn::abs(dx) <= PLAYER_REACH_X)
                {
#ifdef SBT_PONG_BOT
                    ++bot_auto_hits;
    #ifdef SBT_PONG_BOT_NOCHARGE
                    // The no-input check: against Easy-Hard a rally of plain pushes never ends, so it stops after
                    // 3000 automatic swings of yours instead of after a number of matches.
                    if(++g_nc_hits % 500 == 0)
                    {
                        BN_LOG("PPNC hits ", g_nc_hits, " whiffs ", g_nc_whiffs, " close_whiffs ", g_nc_close);
                    }

                    if(g_nc_hits >= 3000)
                    {
                        BN_LOG("PPBOT done nocharge level ", SBT_PONG_BOT_LEVEL, " bot ", SBT_PONG_BOT, " hits ",
                               g_nc_hits, " whiffs ", g_nc_whiffs, " close_whiffs ", g_nc_close);
                    }
    #endif
#endif
                    player_hit();
                }
                else if(! whiffed && dz > PLAYER_REACH_BACK && bn::abs(dx) <= PLAYER_REACH_X + WHIFF_MARGIN)
                {
#ifdef SBT_PONG_BOT
                    ++bot_whiffs;
                    bot_close_whiffs += bn::abs(dx) <= PLAYER_REACH_X;
    #ifdef SBT_PONG_BOT_NOCHARGE
                    ++g_nc_whiffs;
                    g_nc_close += bn::abs(dx) <= PLAYER_REACH_X;
                    BN_LOG("PPNC whiff dx ", dx.right_shift_integer(), " dz ", dz.right_shift_integer(), " h ",
                           ball.h.right_shift_integer());
    #endif
#endif
                    whiffed = true;
                    me->start_swing(ball.x, ball_screen_y());
                    sb::sfx(bn::sound_items::sfx_whoosh);
                }
            }
            else if(! training)
            {
                bn::fixed dx = ball.x - cpu->x;
                bn::fixed dz = ball.z - cpu->z;

                if(ball.h >= HIT_MIN_H && dz <= CPU_REACH_FRONT && dz >= -CPU_REACH_BACK &&
                   bn::abs(dx) <= CPU_REACH_X)
                {
                    if(super_next)
                    {
                        super_next = false;
                        super_now = true;       // (play() runs the scene)
                        return;
                    }

                    cpu_hit();
                }
                else if(! whiffed && dz < -CPU_REACH_BACK && bn::abs(dx) <= CPU_REACH_X + WHIFF_MARGIN)
                {
                    whiffed = true;
                    cpu->windup = 0;
                    cpu->start_swing(ball.x, ball_screen_y());
                    sb::sfx(bn::sound_items::sfx_whoosh);
                }
            }
        }

        // Where a serve that has just bounced on the server's side will be when it reaches the receiver: can they
        // get to it? (After its bounce on the receiver's side, at the receiver's usual depth.)
        bool serve_reachable() const
        {
            ball_state b = ball;
            bool landed = false;
            bn::fixed reach_z = hitter == PLAYER ? CPU_HOME_Z : PLAYER_START_Z;
            bn::fixed limit = hitter == PLAYER ? CPU_X_LIMIT - 6 : PLAYER_X_LIMIT - 4;

            for(int f = 0; f < 200; ++f)
            {
                contact c = step_ball(b);

                if(c == C_NET || (c == C_FLOOR && ! landed))
                {
                    return true;        // a fault anyway: nothing to fix here
                }

                if(c == C_TABLE)
                {
                    landed = true;
                }

                if(landed && (c == C_FLOOR || (hitter == PLAYER ? b.z <= reach_z : b.z >= reach_z)))
                {
                    return bn::abs(b.x) <= limit;
                }
            }

            return true;
        }

        // ---- the serve bar (hold A or B; the marker climbs; let go on the white line)
        void hide_serve_bar()
        {
            serve_aiming = false;

            if(me)
            {
                me->serve_stance = false;
            }

            serve_bar.set_visible(false);
            serve_bar_top.set_visible(false);
            serve_zone.set_visible(false);
            serve_marker.set_visible(false);
        }

        void update_serve_bar()
        {
            if(serve_wait_release)
            {
                if(! keys::a_held() && ! keys::b_held())
                {
                    serve_wait_release = false;
                }

                return;
            }

            if(! serve_aiming)
            {
                // On the right half of the table you face left and serve the other way.
                me->serve_dir = me->x > 0 ? -1 : 1;
                bool a = keys::a_pressed();
                bool b = keys::b_pressed();

                if(! a && ! b)
                {
                    return;
                }

                serve_aiming = true;
                serve_button = a ? 1 : 2;
                toss_kind = a ? SHOT_SERVE_FAST : SHOT_SERVE_SPIN;
                serve_mark = 0;
                serve_zone_pos = sb::rand_range(SERVE_TARGET_MIN, SERVE_TARGET_MAX);
                me->serve_stance = true;
                hint_label.set(-116, 70, "Let go in the red box!", sb::text_color::WHITE);
            }

            // The marker only climbs. At the top the serve is cancelled.
            serve_mark += level->serve_speed;

            if(serve_mark >= SERVE_TRACK)
            {
                hide_serve_bar();
                serve_wait_release = true;
                sb::sfx(bn::sound_items::sfx_bump);
                show_message("Too slow! Try again", sb::text_color::WHITE, 50);
                hint_label.set(-116, 70, "Hold A: topspin  B: backspin", sb::text_color::WHITE);
                return;
            }

            // Next to you, on your left.
            int bx = (me->x - 20 * me->serve_dir).round_integer();    // on the side away from the swing
            int bottom = me->center_y() + 14;          // screen y of the bar's bottom end
            serve_bar.set_position(bx, bottom - 16);
            serve_bar_top.set_position(bx, bottom - 48);
            serve_zone.set_tiles(bn::sprite_items::pingpong_vzone.tiles_item(), player_level_index());
            serve_zone.set_position(bx, bottom - 2 - serve_zone_pos);
            serve_marker.set_position(bx, (bottom - 2 - serve_mark).round_integer());
            serve_bar.set_visible(true);
            serve_bar_top.set_visible(true);
            serve_zone.set_visible(true);
            serve_marker.set_visible(true);

            // The ball is tossed up while the marker climbs, and falls back to paddle height exactly when the
            // marker reaches the middle of the red box (then keeps falling if you wait, down to the height of the
            // table top). It used to fall to 8 below the table top: a late serve was then hit from under the table
            // and flew up through it, and a late PERFECT topspin serve on Easy (its quick first hop) missed its
            // bounce on your side and went into the net.
            bn::fixed f = serve_mark / serve_zone_pos;
            ball.x = me->x + 6 * me->serve_dir;
            ball.z = me->z - 3;
            ball.h = bn::max(bn::fixed(SERVE_PADDLE_HEIGHT) + SERVE_TOSS_HEIGHT * 4 * f * (1 - f), bn::fixed(0));
            ball.vh = 0;
            me->serve_stance = true;

            bool held = serve_button == 1 ? keys::a_held() : keys::b_held();

            if(! held)
            {
                // Let go: how close was the marker to the line?
                int miss = bn::abs((serve_mark - serve_zone_pos).round_integer());
                serve_quality_of_last = miss <= level->serve_perfect ? SERVE_PERFECT :
                                        miss <= level->serve_strong ? SERVE_GOOD :
                                        miss <= level->serve_ok ? SERVE_OK : SERVE_WEAK;

                if(serve_quality_of_last != SERVE_PERFECT)
                {
                    // Let go below the red box = early, above it = late.
                    show_timing_hint(serve_mark < serve_zone_pos ? "Early" : "Late");
                }
                hide_serve_bar();
                hint_label.clear();
                player_serve(serve_quality_of_last);    // hit the ball right where it is in the toss
            }
        }

        void update_charge()
        {
            a_hold = keys::a_held() ? a_hold + 1 : 0;
            b_hold = keys::b_held() ? b_hold + 1 : 0;

            // (In Follow / Random you can wind up any time, even before the robot's next ball is out.)
            bool can_charge = ((st == state::RALLY && ! point_decided) || rally_drill()) && ! me->cheering;

            if(! charging)
            {
                if(can_charge && (a_hold >= CHARGE_START_FRAMES || b_hold >= CHARGE_START_FRAMES))
                {
                    charging = true;
                    charge_button = a_hold >= CHARGE_START_FRAMES ? 1 : 2;
                    charge = a_hold >= CHARGE_START_FRAMES ? a_hold - CHARGE_START_FRAMES : b_hold - CHARGE_START_FRAMES;
                    me->charge_side = charge_button == 1 ? 1 : -1;
                    me->charge_pct = charge * 100 / level->charge_frames;
                    a_age = b_age = 1000;   // not a tap
                }

                return;
            }

            if(! can_charge)
            {
                stop_charging();
                return;
            }

            bool held = charge_button == 1 ? keys::a_held() : keys::b_held();

            if(held)
            {
                if(charge < level->charge_frames && charge + 1 >= level->charge_frames)
                {
                    sb::sfx(bn::sound_items::sfx_pp_charged);
                }

                charge = bn::min(charge + 1, level->charge_frames);
                me->charge_full = charge >= level->charge_frames;
                me->charge_pct = charge * 100 / level->charge_frames;
            }
            else
            {
                release_charge();
            }
        }

        bool move_player()
        {
            bn::fixed old_x = me->x, old_z = me->z;
            bn::fixed factor = charging ? CHARGE_MOVE_FACTOR : bn::fixed(1);

            // While you hold A or B to serve, Left / Right only aim the serve (player_serve reads them when you let
            // go): you keep your serving spot. You can move again once the ball is away.
            bool aiming_serve = server == PLAYER && st == state::SERVE && serve_aiming;

            if(! me->cheering && ! aiming_serve)
            {
                if(keys::left_held())
                {
                    me->x -= PLAYER_SPEED * factor;
                }
                else if(keys::right_held())
                {
                    me->x += PLAYER_SPEED * factor;
                }
            }

            if(! me->cheering)
            {
                // During your own serve you stay at the serving line.
                if(! (server == PLAYER && (st == state::SERVE || st == state::TOSS)))
                {
                    if(keys::up_held())
                    {
                        me->z -= PLAYER_SPEED_Z * factor;
                    }
                    else if(keys::down_held())
                    {
                        me->z += PLAYER_SPEED_Z * factor;
                    }
                }
            }

            me->x = clamp(me->x, -PLAYER_X_LIMIT, PLAYER_X_LIMIT);
            me->z = clamp(me->z, PLAYER_Z_MIN, PLAYER_Z_MAX);

            if(st == state::TOSS && server == PLAYER)
            {
                // Keep the tossed ball with you.
                ball.x += me->x - old_x;
            }

            return me->x != old_x || me->z != old_z;
        }

        // How much of its dive / reading the CPU still has this rally (1 fresh .. 0 fully off balance).
        bn::fixed cpu_fresh() const
        {
            return bn::fixed(TIRED_MAX - cpu_tired) / TIRED_MAX;
        }

        // A dive of `dash` times its speed, worn down by the rally so far.
        bn::fixed dash_now(bn::fixed dash) const
        {
            return 1 + (dash - 1) * cpu_fresh();
        }

        // Medium and Hard read your smash wind-up, like you read theirs: a forehand (A) goes to your left, a
        // backhand (B) to your right. Once you've charged a moment it drifts, slowly, towards that side: start
        // charging late (good timing) and it hardly moves; start too early and it's waiting there.
        void read_wind_up()
        {
            cpu_reading = false;

            if(level->read_delay < 0 || ! charging || charge < level->read_delay || hitter != CPU || point_decided ||
               st != state::RALLY)
            {
                return;
            }

            int side = charge_button == 1 ? -1 : 1;
            cpu_target_x = clamp(side * level->read_shift * cpu_fresh(), -CPU_X_LIMIT, CPU_X_LIMIT);
            cpu_reading = true;     // it only drifts there slowly (see move_cpu)
        }

        bool move_cpu()
        {
            bn::fixed old_x = cpu->x, old_z = cpu->z;

            if(cpu_reaction > 0)
            {
                --cpu_reaction;
            }
            else if(! cpu->cheering)
            {
                bn::fixed speed = level->speed * (cpu_reading ? READ_SPEED : cpu_boost);
                cpu->x = approach(cpu->x, cpu_target_x, speed);
                cpu->z = approach(cpu->z, cpu_target_z, speed);
            }

            cpu->x = clamp(cpu->x, -CPU_X_LIMIT, CPU_X_LIMIT);
            cpu->z = clamp(cpu->z, CPU_Z_MIN, CPU_Z_MAX);
            return cpu->x != old_x || cpu->z != old_z;
        }

        // The CPU turns to the side it will hit to, a moment before it hits.
        void update_cpu_tell()
        {
            cpu->windup = 0;

            if(st != state::RALLY || point_decided || hitter != PLAYER || serve_bounce_pending || ball.vz >= 0)
            {
                return;
            }

            bn::fixed frames_left = (ball.z - cpu->z) / -ball.vz;

            if(ball.z < 0 && frames_left <= level->tell_frames)
            {
                cpu->windup = cpu_shot_side;
            }
        }


#ifdef SBT_PONG_BOT
        // ------------------------------------------------------------------------------- the test bot
        // SBT_PONG_BOT=1|2|3 (weak / average / strong) plays your side with the same buttons you have (test
        // builds only, decision 0040). It sees a ball only `lag` frames after it was hit, works out where it will
        // reach you, walks there (give or take `pos_err` px) and, `smash_pct` % of the time when there's time,
        // charges a smash (always against a lob, except the weak one), aiming away from the CPU and letting go up to
        // `timing_err` frames off. It serves with A (topspin), letting go up to `serve_err` px off the line.
        // SBT_PONG_BOT=4 is a skilled HUMAN (decision 0050): it reacts like a person, 15-20 frames after the CPU's
        // hit (a new delay every ball), and it moves first and only then starts charging (it won't hold A/B until it
        // stands where it wants to be), so it only gets a full meter when there's time to walk and then charge.
        struct bot_skill
        {
            int lag, lag_max, pos_err, smash_pct, timing_err, serve_err;
            bool aims, reads_tell, move_first;
        };

        static constexpr bot_skill BOT_SKILLS[4] = {
            { 14, 14, 8, 20, 5, 7, false, false, false },   // weak
            { 9,  9,  5, 55, 3, 4, true,  false, false },   // average
            { 6,  6,  3, 95, 2, 2, true,  true,  false },   // strong
            { 15, 20, 4, 90, 3, 3, true,  false, true },    // human
        };

        const bot_skill& bot() const
        {
            return BOT_SKILLS[bn::clamp(SBT_PONG_BOT, 1, 4) - 1];
        }

        int bot_lag = 0;            // this ball's reaction delay (lag .. lag_max)
        bool bot_flight_logged = false;

        int bot_seen = 0;           // frames since the CPU's last hit (the bot reacts after `lag`)
        int bot_rally_hits = -1;    // rally_hits when it planned (a new ball: plan again)
        bool bot_planned = false;
        bool bot_charge = false;    // charge a smash for this ball
        int bot_button = 1;         // 1 = A (forehand, to your left), 2 = B (backhand, to your right)
        int bot_aim = 0;
        int bot_err_x = 0;
        int bot_err_t = 0;
        int bot_serve_err = 0;
        bn::fixed bot_hit_x = 0;    // where the ball will reach you ...
        int bot_hit_frame = 0;      // ... this many frames from when it planned
        int bot_plan_frame = 0;
        int bot_frame = 0;

        // Where the CPU's ball will be when you can hit it: the first frame after its bounce on your side that it's
        // in front of you (inside your reach), at a hittable height. Returns false if it won't get there.
        bool bot_predict(bn::fixed& x, int& frames) const
        {
            ball_state b = ball;
            bool bounced = bounces >= 1 && ! serve_bounce_pending;
            bool own_bounce = serve_bounce_pending;     // a CPU serve bounces on its own side first

            for(int f = 1; f < 200; ++f)
            {
                contact c = step_ball(b);

                if(c == C_NET || c == C_FLOOR)
                {
                    return false;
                }

                if(c == C_TABLE)
                {
                    if(own_bounce && b.z < 0)
                    {
                        own_bounce = false;
                        return false;           // re-planned after the serve's own bounce (its path changes)
                    }

                    if(b.z > 0)
                    {
                        if(bounced)
                        {
                            return false;       // a second bounce: too late
                        }

                        bounced = true;
                    }
                }

                if(bounced && b.h >= HIT_MIN_H && b.z >= PLAYER_START_Z - PLAYER_REACH_FRONT + 4)
                {
                    x = b.x;
                    frames = f + ball_hold;
                    return true;
                }
            }

            return false;
        }

        // How long each CPU shot gives you: frames from its hit until the ball can first be hit (test builds,
        // decision 0050). Buckets: serve, normal, attack (smash), kill (Ma Long), lob.
        void bot_log_flight()
        {
            if(bot_flight_logged)
            {
                return;
            }

            bn::fixed x;
            int frames;

            if(! bot_predict(x, frames))
            {
                return;
            }

            bot_flight_logged = true;
            int kind = last_shot == SHOT_CPU_SERVE ? 0 : last_shot == SHOT_CPU_NORMAL ? 1 :
                       last_shot == SHOT_CPU_WEAK ? 4 : last_shot == SHOT_CPU_ATTACK ? 2 : -1;

            if(kind >= 0)
            {
                int t = bot_seen + frames;
                ++g_flight_n[kind];
                g_flight_sum[kind] += t;
                g_flight_min[kind] = g_flight_n[kind] == 1 ? t : bn::min(g_flight_min[kind], t);
            }
        }

        void bot_think()
        {
            g_bot_before = g_bot_now;
            g_bot_now = {};
            ++bot_frame;

            if(training || point_decided || st == state::DONE || st == state::POINT)
            {
                bot_planned = false;
                return;
            }

            const bot_skill& k = bot();
            bot_buttons& out = g_bot_now;

            // ---- serving
            if(st == state::SERVE && server == PLAYER)
            {
                if(serve_wait_release || timer < 20)
                {
                    return;
                }

                if(! serve_aiming)
                {
                    out.a = true;
                    bot_serve_err = sb::rand_range(-k.serve_err, k.serve_err);
                    return;
                }

                out.a = serve_mark + level->serve_speed < serve_zone_pos + bot_serve_err;
                return;
            }

            bn::fixed want_x = 0;

            if(st == state::RALLY && hitter == CPU)
            {
                if(bot_rally_hits != rally_hits)
                {
                    bot_rally_hits = rally_hits;
                    bot_seen = 0;
                    bot_planned = false;
                    bot_lag = k.lag_max > k.lag ? sb::rand_range(k.lag, k.lag_max) : k.lag;   // (no random draw for the old bots)
                    bot_flight_logged = false;
                }

                ++bot_seen;
                bot_log_flight();

                if(bot_seen < bot_lag)
                {
                    want_x = me->x;     // hasn't read it yet
                }
                else
                {
                    if(! bot_planned)
                    {
                        int frames;

                        if(bot_predict(bot_hit_x, frames))
                        {
                            bot_planned = true;
                            bot_plan_frame = bot_frame;
                            bot_hit_frame = frames;
                            bool lob = cpu_last_kind == SHOT_CPU_WEAK;
                            int pct = lob && SBT_PONG_BOT > 1 ? 100 : k.smash_pct;
                            bot_charge = sb::rand_range(0, 99) < pct;
#ifdef SBT_PONG_BOT_NOCHARGE
                            bot_charge = false;     // the no-input check: never presses A/B in a rally
#endif
                            // Away from the CPU: a forehand (A) goes to your left, a backhand (B) to your right.
                            bot_button = cpu->x > 0 ? 1 : 2;

                            // A person reaches a ball wide of the rug with the swing that reaches further that way:
                            // forehand (A) on the right, backhand (B) on the left.
                            if(k.move_first && bn::abs(bot_hit_x) > PLAYER_X_LIMIT - 4)
                            {
                                bot_button = bot_hit_x > 0 ? 1 : 2;
                            }
                            bot_aim = k.aims ? (bot_button == 1 ? -1 : 1) : 0;
                            bot_err_x = sb::rand_range(-k.pos_err, k.pos_err);
                            bot_err_t = sb::rand_range(-k.timing_err, k.timing_err);
                        }
                    }

                    if(bot_planned)
                    {
                        // Stand so the ball comes to the paddle side (forehand: on your right).
                        int side = bot_charge ? (bot_button == 1 ? 9 : -9) : 0;
                        want_x = bot_hit_x - side + bot_err_x;
                        int left = bot_hit_frame - (bot_frame - bot_plan_frame);
                        int need = CHARGE_START_FRAMES + level->charge_frames + 2;

                        // A person moves first, then starts charging (charging slows you down a lot).
                        bool ready = ! k.move_first || charging ||
                                     bn::abs(clamp(want_x, -PLAYER_X_LIMIT, PLAYER_X_LIMIT) - me->x) <= 2;

                        if(bot_charge && ready && (charging || left <= need))
                        {
                            bool hold = true;

                            if(charging && bounces == 1)
                            {
                                // Let go when the ball is in the PERFECT window (give or take timing_err frames).
                                bn::fixed dz = ball.z + ball.vz * bot_err_t - me->z;
                                hold = dz < -(level->sweet_front + level->sweet_back) / 2;
                            }

                            (bot_button == 1 ? out.a : out.b) = hold;

                            if(! hold)
                            {
                                out.left = bot_aim < 0;
                                out.right = bot_aim > 0;
                                return;
                            }
                        }
                    }
                    else
                    {
                        want_x = bn::clamp(ball.x, -PLAYER_X_LIMIT, PLAYER_X_LIMIT);
                    }
                }
            }
            else
            {
                bot_planned = false;
                // The ball is going away: back to the middle, or (strong) towards the side the CPU turned to.
                want_x = k.reads_tell && cpu->windup != 0 ? bn::fixed(cpu->windup * 14) : bn::fixed(0);
            }

            bn::fixed d = want_x - me->x;

            if(d > 1)
            {
                out.right = true;
            }
            else if(d < -1)
            {
                out.left = true;
            }

            // Stay at the usual depth.
            out.up = me->z > PLAYER_START_Z + 1;
            out.down = me->z < PLAYER_START_Z - 1;
        }
#endif

        // One frame of play. Returns false when the match is over.
        bool tick()
        {
#ifdef SBT_PONG_BOT
            bot_think();
#endif
            ++a_age;
            ++b_age;

            if(keys::a_pressed())
            {
                a_age = 0;
            }

            if(keys::b_pressed())
            {
                b_age = 0;
            }

            if(message_timer > 0 && --message_timer == 0)
            {
                message_label.clear();
            }

            if(timing_timer > 0 && --timing_timer == 0)
            {
                timing_label.clear();
            }

            update_charge();
            read_wind_up();
            bool me_moving = move_player();
            bool cpu_moving = move_cpu();
            ++timer;

            switch(st)
            {
            case state::SERVE:
                if(training && server == CPU)
                {
                    update_robot();
                    break;
                }

                hold_ball_at_server();
                // A gentle bounce in the hand.
                ball.h = 2 + ((timer / 8) % 2);

                if(server == PLAYER)
                {
                    update_serve_bar();
                }
                else if(cpu->x == cpu_target_x)
                {
                    // In its corner: it gets into its serving stance, then tosses.
                    cpu->serve_stance = timer >= CPU_SERVE_DELAY - 30;

                    if(timer >= CPU_SERVE_DELAY)
                    {
                        ball.vh = CPU_TOSS_SPEED;
                        st = state::TOSS;
                        timer = 0;
                        sb::sfx(bn::sound_items::sfx_jump);
                    }
                }
                break;

            case state::TOSS:
                // The CPU's toss: up, and hit as it falls back to paddle height.
                ball.vh -= GRAVITY;
                ball.h += ball.vh;

                if(ball.vh < 0 && ball.h <= SERVE_PADDLE_HEIGHT)
                {
                    if(server == PLAYER)
                    {
                        player_serve(serve_quality_of_last);
                    }
                    else
                    {
                        cpu_serve();
                    }
                }
                break;

            case state::RALLY:
                if(ball_hold > 0)
                {
                    if(--ball_hold == 0)
                    {
                        smash_contact();
                    }

                    break;
                }

                update_ball();
                check_hits();
                break;

            case state::POINT:
                update_ball();

                if(training)
                {
                    if(timer >= rally_gap)
                    {
                        start_serve();
                    }

                    break;
                }

                if(timer >= POINT_PAUSE_FRAMES)
                {
                    if(match_over())
                    {
                        st = state::DONE;
                        timer = 0;
                        bool won = my_points > cpu_points;
                        me->cheering = won;
                        cpu->cheering = ! won;
                        bn::string<32> text;

                        if(won)
                        {
                            text = malong ? "You beat Ma Long!" : "You win!";
                            sb::sfx(bn::sound_items::sfx_record);
                        }
                        else
                        {
                            text = opponent_name();
                            text.append(" wins!");
                        }

                        show_message(text, won ? sb::text_color::YELLOW : sb::text_color::WHITE, MATCH_END_FRAMES);
                    }
                    else
                    {
                        start_serve();
                    }
                }
                break;

            case state::DONE:
            default:
                if(timer >= MATCH_END_FRAMES)
                {
                    return false;
                }
                break;
            }

            if(st == state::POINT || st == state::DONE)
            {
                // Walk back toward the middle while the next point gets ready.
                cpu_target_x = approach(cpu_target_x, 0, 1);
                cpu_target_z = CPU_HOME_Z;
            }

            update_cpu_tell();

            if(training && drill != DRILL_SERVE)
            {
                turn_robot_head();
            }

            draw_actors(me_moving, cpu_moving);
            draw_ball();
            animate_scenery();

            if(shot_in > 0 && --shot_in == 0)
            {
                SB_SHOT(shot_name);
            }

            return true;
        }

        void draw_actors(bool me_moving, bool cpu_moving)
        {
            me->draw(me_moving);
            draw_twinkle();
            cpu->draw(cpu_moving);
            cpu->sprite.set_visible(! in_basement);
            cpu->paddle.set_visible(! in_basement && ! cpu_paddle_given);

            if(in_basement)
            {
                robot.set_tiles(bn::sprite_items::pingpong_robot.tiles_item(), robot_frame());
            }

            // The power meter stands beside you while you charge, on the paddle's side (right for a forehand,
            // left for a backhand), so it never hides the ball.
            meter.set_visible(charging);

            if(charging)
            {
                int f = bn::min(charge * 8 / level->charge_frames, 8);
                meter.set_tiles(bn::sprite_items::pingpong_vmeter.tiles_item(), f);
                meter.set_position((me->x + me->charge_side * 21).round_integer(), me->center_y() - 2);
            }
        }

        // The golden paddle twinkles at its tip now and then, right after its shine.
        void draw_twinkle()
        {
            int t = sb::frame_count() % GOLD_SHINE_EVERY - GOLD_TWINKLE_FROM;
            bool on = me->golden && me->paddle.visible() && t >= 0 && t < GOLD_TWINKLE_FRAMES;
            sparkle.set_visible(on);

            if(on)
            {
                sparkle.set_tiles(bn::sprite_items::pingpong_gsparkle.tiles_item(), t * 3 / GOLD_TWINKLE_FRAMES);
                sparkle.set_position(me->paddle.x() + (me->paddle.horizontal_flip() ? -3 : 3), me->paddle.y() - 4);
            }
        }

        void draw()
        {
            draw_actors(false, false);
            draw_ball();
            animate_scenery();
        }

        void draw_ball()
        {
            // (In Follow / Random the ball stays in the net until the robot shoots the next one.)
            bool fades = st == state::POINT && (! training || drill == DRILL_SERVE);
            int pause = training ? TRAIN_PAUSE_FRAMES : POINT_PAUSE_FRAMES;
            bool hidden = st == state::DONE || (fades && timer > pause - 10) ||
                          (training && server == CPU && st == state::SERVE);   // still inside the robot
            ball_sprite.set_visible(! hidden);
            shadow_sprite.set_visible(! hidden && ! caught);

            // Ghost balls behind a smash.
            for(int i = TRAIL_LENGTH * 3 - 1; i > 0; --i)
            {
                history_x[i] = history_x[i - 1];
                history_y[i] = history_y[i - 1];
            }

            history_x[0] = ball.x;
            history_y[0] = ball_screen_y();

            if(trail_timer > 0)
            {
                --trail_timer;
            }

            for(int i = 0; i < TRAIL_LENGTH; ++i)
            {
                bool show = trail_timer > 0 && ! hidden;
                trail[i].set_visible(show);

                if(show)
                {
                    int k = (i + 1) * 3 - 1;    // 2, 5, 8: (i + 1) * 3 read past the end, the sideways ghost
                    trail[i].set_position(history_x[k].round_integer(), history_y[k].round_integer());
                }
            }

            if(hidden)
            {
                return;
            }

            int frame = ball.h > 24 ? 2 : ball.h < -4 ? 0 : 1;
            ball_sprite.set_tiles(ball_item->tiles_item(), frame);
            ball_sprite.set_position(ball.x.round_integer(), ball_screen_y().round_integer());

            // Hidden behind the table's far edge, or behind the CPU?
            bool behind_table = ball.z < TABLE_FAR_Z && ball.h < 0 && ! caught;   // (caught: in front of the net)
            bool behind_cpu = ball.z < cpu->z;

            if(ball_sprite.y() < -57)
            {
                ball_sprite.set_bg_priority(0);     // a high lob: in front of the names board's letters
                ball_sprite.set_z_order(-1);
            }
            else if(behind_table || behind_cpu)
            {
                ball_sprite.set_bg_priority(3);
                ball_sprite.set_z_order(1);
            }
            else
            {
                ball_sprite.set_bg_priority(1);
                ball_sprite.set_z_order(ball.z > me->z ? -1 : 1);
            }

            // Shadow on the table or on the floor.
            bool on_table = over_table(ball.x, ball.z) && ball.h >= 0;
            bn::fixed shadow_y = ball.z + NET_SCREEN_Y + (on_table ? bn::fixed(0) : TABLE_HEIGHT);
            shadow_sprite.set_position(ball.x.round_integer(), shadow_y.round_integer());
            bn::fixed above = ball.h - (on_table ? bn::fixed(0) : -TABLE_HEIGHT);
            // A high ball gets the smaller, lighter shadow, except in the basement: on its dark table that one
            // looks lighter than the table (grey), so it keeps the dark shadow.
            shadow_sprite.set_tiles(bn::sprite_items::pingpong_shadow.tiles_item(), above > 20 && ! in_basement ? 1 : 0);

            if(! on_table && ball.z < TABLE_FAR_Z + 2)
            {
                shadow_sprite.set_bg_priority(3);
                shadow_sprite.set_z_order(2);
            }
            else
            {
                shadow_sprite.set_bg_priority(2);
                shadow_sprite.set_z_order(2);
            }
        }

        // The spectators watch, and jump up and down after every point. Whoever films keeps filming, with a little bounce.
        void animate_crowd()
        {
            if(cheer_timer > 0)
            {
                --cheer_timer;
            }

            for(int i = 0; i < crowd.size(); ++i)
            {
                spectator& sp = crowd[i];
                const int* at = spot_of(sp.spot);
                bool cheering_now = cheer_timer > 0;
                bool films = sp.spot == CAMERA_SPOT;
                int hop = cheering_now && ((cheer_timer / 6 + i) % 2 == 0) ? (films ? 1 : 3) : 0;
                sp.sprite.set_tiles(crowd_sprite_tiles(i), cheering_now && ! films ? CROWD_CHEER : CROWD_SIDE);
                sp.sprite.set_y(at[1] - hop);
            }
        }

        const bn::sprite_tiles_item& crowd_sprite_tiles(int index) const
        {
            int c = 0, n = 0;

            for(; c < sb::character_count; ++c)
            {
                if(! watches(c))
                {
                    continue;
                }

                if(n == index)
                {
                    break;
                }

                ++n;
            }

            return crowd_sprite(c).tiles_item();
        }

        // Screen shake, white flash and the burst star after a PERFECT shot.
        void update_effects()
        {
            animate_crowd();

            int dx = 0, dy = 0;

            if(shake > 0)
            {
                --shake;
                int k = shake > 7 ? 2 : 1;
                dx = (shake % 4 < 2) ? k : -k;
                dy = (shake % 3 == 0) ? k : -k;
            }

            hall.set_position(8 + dx, 48 + dy);
            table.set_position(8 + dx, 48 + dy);
            robot.set_position(ROBOT_HEAD_X + dx, ROBOT_HEAD_Y + dy);

            for(bn::sprite_ptr& h : holes)
            {
                h.set_position((h.x() > 0 ? HOLE_X : -HOLE_X) + dx, HOLE_Y + dy);     // (it's part of the hall)
            }

            for(int i = 0; i < score_cards.size(); ++i)
            {
                score_cards[i].set_position(score_card_x(i) + dx, SCORE_DIGIT_Y + dy);
            }

            if(flash > 0)
            {
                set_white_flash(flash);
                flash -= bn::fixed(0.05);

                if(flash <= 0)
                {
                    flash = 0;
                    set_white_flash(0);
                }
            }

            burst.set_visible(burst_timer > 0);

            if(burst_timer > 0)
            {
                burst.set_tiles(bn::sprite_items::pingpong_burst.tiles_item(), burst_timer > 7 ? 0 : 1);
                --burst_timer;
            }
        }

        void clear_effects()
        {
            shake = 0;
            flash = 0;
            freeze = 0;
            burst_timer = 0;
            trail_timer = 0;
            set_white_flash(0);
            update_effects();
        }

        void animate_scenery()
        {
            int t = sb::frame_count();

            for(int i = 0; i < flakes.size(); ++i)
            {
                bn::sprite_ptr& f = flakes[i];

                if((t + i * 3) % (3 + i % 3) == 0)
                {
                    bn::fixed y = f.y() + 1;
                    bn::fixed x = f.x() + (((t / 20) + i) % 4 == 0 ? 1 : 0);

                    if(y > -54)
                    {
                        y = -76;
                        x = -108 + ((t * 7 + i * 13) % 40);
                    }

                    if(x > -68)
                    {
                        x = -108;
                    }

                    f.set_position(x, y);
                }
            }

            for(int i = 0; i < lights.size(); ++i)
            {
                bool on = ((t / 24) + i * 3) % 5 != 0;
                lights[i].set_tiles(bn::sprite_items::pingpong_light.tiles_item(), on ? 0 : 1);
            }

            animate_arena(t);
        }

        // Ma Long's arena: camera flashes go off in the far stands now and then (a big star, a small one, a dot), the
        // LIVE dot blinks.
        void animate_arena(int t)
        {
            if(arena_fx.empty())
            {
                return;
            }

            for(int i = 0; i < ARENA_FLASHES; ++i)
            {
                bn::sprite_ptr& f = arena_fx[i];
                int period = 41 + i * 13;
                int phase = (t + i * 29) % period;
                int round = (t + i * 29) / period;

                if(phase == 0)
                {
                    // A new spot every time (a fixed pseudo-random walk: no random numbers drawn, so matches replay).
                    int k = round * 7 + i * 31;
                    int x = ARENA_FLASH_AREA[0] + (k * 37) % (ARENA_FLASH_AREA[2] - ARENA_FLASH_AREA[0]);
                    int y = ARENA_FLASH_AREA[1] + (k * 23) % (ARENA_FLASH_AREA[3] - ARENA_FLASH_AREA[1]);
                    f.set_position(x - 120, y - 80);
                }

                f.set_visible(phase < 9);

                if(phase < 9)
                {
                    f.set_tiles(bn::sprite_items::pingpong_gsparkle.tiles_item(), phase / 3);
                }
            }

            arena_fx[ARENA_FLASHES + 1].set_tiles(bn::sprite_items::pingpong_tally.tiles_item(), t % 60 < 40 ? 0 : 1);
        }

        // Everything of the match out of sight while the controls pages are open (they show their own you, ball
        // and bars through the Miyoo's screen), and back again after. (set_room() shows the room's own things.)
        void set_scene_hidden(bool hidden)
        {
            bool show = ! hidden;
            bn::sprite_ptr* singles[] = { &ball_sprite, &shadow_sprite, &meter, &burst, &serve_bar, &serve_bar_top,
                                          &serve_zone, &serve_marker, &robot };

            for(bn::sprite_ptr* sp : singles)
            {
                sp->set_visible(show && sp != &meter && sp != &burst && sp != &serve_bar && sp != &serve_bar_top &&
                                sp != &serve_zone && sp != &serve_marker);
            }

            for(bn::sprite_ptr& g : trail)
            {
                g.set_visible(false);
            }

            for(bn::sprite_ptr& f : flakes)
            {
                f.set_visible(show && room == ROOM_HALL);
            }

            for(bn::sprite_ptr& l : lights)
            {
                l.set_visible(show && room == ROOM_HALL);
            }

            for(bn::sprite_ptr& f : arena_fx)
            {
                f.set_visible(show);    // (animate_arena() hides the flashes between flashes again)
            }

            for(bn::sprite_ptr& h : holes)
            {
                h.set_visible(show && room == ROOM_ARENA);
            }

            for(spectator& sp : crowd)
            {
                sp.sprite.set_visible(show && (sp.spot != CAMERA_SPOT || room == ROOM_ARENA));
            }

            for(bn::sprite_ptr& d : score_cards)
            {
                d.set_visible(show);
            }

            if(me)
            {
                me->sprite.set_visible(show);
                me->paddle.set_visible(show);
            }

            if(cpu)
            {
                cpu->sprite.set_visible(show);
                cpu->paddle.set_visible(show && ! cpu_paddle_given);
            }

            sparkle.set_visible(false);         // (draw_twinkle() brings it back)

            if(hidden)
            {
                set_paused_visibility(false);   // (whoever opened the pages shows the text again: play() does)
            }
        }

        void set_paused_visibility(bool visible)
        {
            message_label.set_visible(visible);
            hint_label.set_visible(visible);
            score_label.set_visible(visible);
            timing_label.set_visible(visible);
        }

        // ------------------------------------------------------------------------------- Ma Long's prize
        // One frame of a scene after a match: the people (still), the crowd and the effects, no ball.
        void scene_frame()
        {
            sb::update();
            update_effects();
            me->draw(false);
            cpu->draw(false);
            draw_twinkle();
            animate_scenery();
        }

        // You beat Ma Long (decision 0040): everyone cheers, and the first time he gives you his GOLDEN PADDLE. It
        // flies over the table, spinning and sparkling, into your hand: your paddle in every match from now on.
        // About 6 s the first time (A after the paddle lands goes on), 2 s after that.
        void malong_celebration(bool first)
        {
            hide_hud();
            me->cheering = true;
            cpu->cheering = true;               // he applauds you
            cheer_timer = 1000;
            sb::play_jingle(bn::music_items::jingle_record);
            show_message("You beat MA LONG!", sb::text_color::YELLOW, 1000);
            SB_SHOT("pingpong_malong_beaten");

            for(int t = 0; t < 80; ++t)
            {
                scene_frame();
            }

            if(! first)
            {
                constexpr const char* says[] = { "Ma Long: What a match!", "Ma Long: ...Best of three?", "Ma Long: I let you win." };
                static int last = -1;
                show_message(says[sb::pick_line(3, last)], sb::text_color::WHITE, 1000);

                for(int t = 0; t < 70; ++t)
                {
                    scene_frame();
                }

                end_celebration();
                return;
            }

            // He holds up his golden paddle ...
            cpu->cheering = false;
            show_message("Ma Long: Take my GOLDEN PADDLE!", sb::text_color::WHITE, 1000);
            bn::fixed from_x = cpu->x, from_y = cpu->center_y() - 14;
            cpu_paddle_given = true;            // (the prize below is his own paddle, leaving his hand)
            cpu->paddle.set_visible(false);
            bn::sprite_ptr prize = bn::sprite_items::pingpong_gpaddle.create_sprite(from_x, from_y, 0);
            prize.set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
            prize.set_bg_priority(1);
            prize.set_z_order(-5);              // (the burst's pair)
            prize.set_scale(bn::fixed(0.5));
            bn::vector<bn::sprite_ptr, 3> twinkles;

            for(int i = 0; i < 3; ++i)
            {
                bn::sprite_ptr tw = bn::sprite_items::pingpong_gsparkle.create_sprite(from_x, from_y, i);
                tw.set_bg_priority(1);
                tw.set_z_order(-2);
                twinkles.push_back(tw);
            }

            start_burst(from_x, from_y);
            sb::sfx(bn::sound_items::sfx_pp_charged);

            for(int t = 0; t < 60; ++t)
            {
                // It grows to twice the size, shining.
                prize.set_scale(bn::min(bn::fixed(2), bn::fixed(0.5) + bn::fixed(t) / 24));
                prize.set_tiles(bn::sprite_items::pingpong_gpaddle.tiles_item(), (t / 6) % 3 * 5);

                for(int i = 0; i < 3; ++i)
                {
                    int a = (t * 8 + i * 120) % 360;
                    twinkles[i].set_position(from_x + bn::degrees_lut_cos(a) * 16, from_y + bn::degrees_lut_sin(a) * 10);
                    twinkles[i].set_tiles(bn::sprite_items::pingpong_gsparkle.tiles_item(), (t / 4 + i) % 3);
                }

                scene_frame();
            }

            // ... and sends it over the table, spinning, into your hand.
            sb::sfx(bn::sound_items::sfx_whoosh);
            constexpr int FLIGHT = 56;
            bn::fixed to_x = me->x + 9, to_y = me->center_y() - 10;

            for(int t = 1; t <= FLIGHT; ++t)
            {
                bn::fixed f = bn::fixed(t) / FLIGHT;
                bn::fixed x = from_x + (to_x - from_x) * f;
                bn::fixed y = from_y + (to_y - from_y) * f - bn::fixed(36) * 4 * f * (1 - f);
                prize.set_position(x, y);
                prize.set_rotation_angle((t * 13) % 360);
                prize.set_scale(bn::fixed(2) - f);

                for(int i = 0; i < 3; ++i)
                {
                    bn::fixed back = bn::max(bn::fixed(0), f - bn::fixed(i + 1) / 14);
                    twinkles[i].set_position(from_x + (to_x - from_x) * back,
                                             from_y + (to_y - from_y) * back - bn::fixed(36) * 4 * back * (1 - back));
                    twinkles[i].set_tiles(bn::sprite_items::pingpong_gsparkle.tiles_item(), (t / 3 + i) % 3);
                }

                scene_frame();
            }

            // It lands: flash, shake, and your paddle is golden.
            prize.set_visible(false);
            me->set_golden(true);
            flash = PERFECT_FLASH;
            shake = PERFECT_SHAKE_FRAMES;
            start_burst(to_x, to_y);
            sb::sfx(bn::sound_items::sfx_pp_perfect);
            sb::sfx(bn::sound_items::sfx_record);
            show_message("{ GOLDEN PADDLE! {", sb::text_color::YELLOW, 1000);
            hint_label.set(0, 8, "Yours now, in every match!", sb::text_color::WHITE, sb::align::CENTER);
            SB_EV("pingpong golden paddle given");

            for(int t = 0; t < 200; ++t)
            {
                // Sparkles circle you while you hold it up.
                for(int i = 0; i < 3; ++i)
                {
                    int a = (t * 6 + i * 120) % 360;
                    twinkles[i].set_position(me->x + bn::degrees_lut_cos(a) * 18,
                                             me->center_y() - 6 + bn::degrees_lut_sin(a) * 12);
                    twinkles[i].set_tiles(bn::sprite_items::pingpong_gsparkle.tiles_item(), (t / 4 + i) % 3);
                }

                if(t == 30)
                {
                    SB_SHOT("pingpong_golden_paddle");
                }

                scene_frame();

                if(t >= 90 && bn::keypad::a_pressed())
                {
                    break;
                }
            }

            end_celebration();
        }

        // ------------------------------------------------------------------------------- Ma Long's Dragon Smash
        // One frame of it: like scene_frame(), but the scene itself places you, him and the ball.
        void super_frame()
        {
            sb::update();
            update_effects();
            animate_scenery();
        }

        // Puts `held` (a paddle) at (lx, ly) from the middle of `body`, turned and scaled with it.
        static void hold(bn::sprite_ptr& held, const bn::sprite_ptr& body, bn::fixed lx, bn::fixed ly, int angle,
                         bn::fixed scale)
        {
            bn::fixed c = bn::degrees_lut_cos(angle), s = bn::degrees_lut_sin(angle);
            held.set_rotation_angle(angle);
            held.set_scale(scale);
            held.set_position(body.x() + (c * lx + s * ly) * scale, body.y() + (c * ly - s * lx) * scale);
        }

        // Is there a hole in the stands on this side (-1 left, 1 right) already?
        bool hole_at(int dir) const
        {
            for(const bn::sprite_ptr& h : holes)
            {
                if((h.x() > 0) == (dir > 0))
                {
                    return true;
                }
            }

            return false;
        }

        // The golden dragon that chases the ball out of his paddle (decision 0100): a head, a wavy body, a tail. All in
        // the small ping pong sprites' palette. If there were no room for it, the scene would simply go without.
        struct dragon
        {
            static constexpr int PARTS = 10;        // the head, 8 pieces of body, the tail
            bn::vector<bn::sprite_ptr, PARTS> parts;

            dragon()
            {
                for(int i = 0; i < PARTS; ++i)
                {
                    bn::optional<bn::sprite_ptr> sp = i == 0 ?
                            bn::sprite_items::pingpong_dragon_head.create_sprite_optional(0, 0, 0) :
                            bn::sprite_items::pingpong_dragon_body.create_sprite_optional(0, 0, i == PARTS - 1 ? 2 : i > 5);

                    if(! sp)
                    {
                        break;
                    }

                    sp->set_bg_priority(1);
                    sp->set_z_order(i == 0 ? -1 : 1);       // (the ball's pair and the ghost balls')
                    sp->set_visible(false);
                    parts.push_back(*sp);
                }
            }

            // Its head is `f` of the way (0 to 1) from (x0, y0) to (x1, y1); the part still before the start is hidden.
            void place(bn::fixed f, bn::fixed x0, bn::fixed y0, bn::fixed x1, bn::fixed y1, int wave, int head_frame)
            {
                for(int i = 0; i < parts.size(); ++i)
                {
                    bn::fixed g = f - (i == 0 ? bn::fixed(0) : bn::fixed(0.06) + bn::fixed(0.055) * i);
                    parts[i].set_visible(g > 0);

                    if(g > 0)
                    {
                        parts[i].set_position(path_x(g, x0, x1, wave), y0 + (y1 - y0) * g);
                    }
                }

                if(! parts.empty())
                {
                    parts[0].set_tiles(bn::sprite_items::pingpong_dragon_head.tiles_item(), head_frame);
                }
            }

            // The way the ball goes too: an S from side to side.
            static bn::fixed path_x(bn::fixed f, bn::fixed x0, bn::fixed x1, int wave)
            {
                int angle = (f * 360).integer();
                return x0 + (x1 - x0) * f + bn::degrees_lut_sin(bn::clamp(angle, 0, 360)) * wave;
            }
        };

        // MALONG_SUPER_AFTER returns in a row without a timed swing (decisions 0088, 0097, 0100): the lights go down, he
        // hops over the table, growing
        // and spinning, hangs there for a moment, winds up and smashes a huge ball with a golden dragon after it. The
        // ball squashes flat on you and sends you spinning off through the stands (a hole in your shape, a twinkle),
        // until you drop back in. His point. Under 6 s; nothing to press.
        void malong_super()
        {
            super_now = false;
            mistimed = 0;
            SB_EV("pingpong dragon smash");
            stop_charging();
            timing_label.clear();
            timing_timer = 0;
            meter.set_visible(false);
            sparkle.set_visible(false);
            shadow_sprite.set_visible(false);
            trail_timer = 0;

            for(bn::sprite_ptr& g : trail)
            {
                g.set_visible(false);
            }

            // His paddle stays on the side he wound up on, and the ball floats up on that side too.
            const int side = cpu->windup != 0 ? -cpu->windup : cpu->paddle_side;
            const int my_side = me->paddle_side;
            me->smash = me->swing = 0;
            me->draw(false);
            cpu->smash = cpu->swing = 0;
            cpu->windup = 0;
            cpu->paddle_side = side;
            cpu->cheering = true;                   // arms up
            cpu->draw(false);
            cpu->cheering = false;

            bn::sprite_ptr& him = cpu->sprite;
            bn::sprite_ptr& his_paddle = cpu->paddle;
            bn::sprite_ptr& you = me->sprite;
            bn::sprite_ptr& your_paddle = me->paddle;
            const bn::fixed him_x = him.x(), him_y = him.y(), ball_x = ball_sprite.x(), ball_y = ball_sprite.y();
            const bn::fixed you_x = you.x(), you_y = you.y();
            constexpr int TOP_Y = -34;              // where he hangs (screen y)
            constexpr int HOP = 14, HOP_Y = 14;     // first (and last) a hop, so his feet clear the table's far edge
            constexpr bn::fixed BIG = 1.9;
            constexpr int RISE = 84, HANG = 26, WIND = 12, SWING = 3, FLY = 50, SQUASH = 12, AWAY = 46, GONE = 42,
                          DROP = 18, SORRY = 50, LAND = 40;
            const int hit_x = side * 31, hit_y = TOP_Y - 10;        // where he hits the ball

            for(bn::sprite_ptr* sp : { &him, &his_paddle, &you, &your_paddle })
            {
                sp->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
            }

            // The ball, drawn at every size (pingpong_bigball: 10, 12 .. 28 px, then squashed).
            constexpr int BALL_HANG = 3, BALL_HUGE = 9, BALL_FLAT = 10;
            ball_sprite.set_visible(false);
            ball_sprite.set_bg_priority(1);
            ball_sprite.set_z_order(-1);
            bn::sprite_ptr big_ball = bn::sprite_items::pingpong_bigball.create_sprite(ball_x, ball_y, 0);
            big_ball.set_bg_priority(1);
            big_ball.set_z_order(-1);
            auto ball_size = [&](int frame)
            {
                big_ball.set_tiles(bn::sprite_items::pingpong_bigball.tiles_item(), frame);
            };
            bn::vector<bn::sprite_ptr, 3> twinkles;

            for(int i = 0; i < 3; ++i)
            {
                bn::sprite_ptr tw = bn::sprite_items::pingpong_gsparkle.create_sprite(him_x, him_y, i);
                tw.set_bg_priority(1);
                tw.set_z_order(-2);
                twinkles.push_back(tw);
            }

            show_message("Ma Long: My turn!", sb::text_color::YELLOW, 1000);
            message_label.set(0, 30, "Ma Long: My turn!", sb::text_color::YELLOW, sb::align::CENTER);
            sb::sfx(bn::sound_items::sfx_rumble);

            // Up he goes: a hop, then spinning and growing to the front.
            for(int t = 1; t <= RISE + HANG; ++t)
            {
                bn::fixed f = bn::fixed(bn::clamp(t - HOP, 0, RISE - HOP)) / (RISE - HOP);
                bn::fixed u = f * f * (3 - f * 2);
                bn::fixed hop = bn::fixed(bn::min(t, HOP)) / HOP;
                bn::fixed scale = 1 + u * (BIG - 1);
                bn::fixed from_y = him_y - HOP_Y * hop * (2 - hop);
                int angle = t < RISE ? (u * 1080).integer() % 360 : 0;
                bg_palettes_dark(bn::fixed(bn::min(t, RISE)) / RISE * bn::fixed(0.6));

                if(t == HOP)
                {
                    him.set_bg_priority(1);         // in front of the table from here on
                    his_paddle.set_bg_priority(1);
                }

                him.set_position(him_x * (1 - u), from_y + (TOP_Y - from_y) * u);
                him.set_scale(scale);
                him.set_rotation_angle(angle);
                hold(his_paddle, him, side * 9, -10, angle, scale);
                big_ball.set_position(ball_x + (hit_x - ball_x) * u, ball_y + (hit_y - ball_y) * u);
                ball_size((u * BALL_HANG).round_integer());

                for(int i = 0; i < 3; ++i)
                {
                    int a = (t * 9 + i * 120) % 360;
                    twinkles[i].set_position(him.x() + bn::degrees_lut_cos(a) * 24 * scale,
                                             him.y() + bn::degrees_lut_sin(a) * 12 * scale);
                    twinkles[i].set_tiles(bn::sprite_items::pingpong_gsparkle.tiles_item(), (t / 4 + i) % 3);
                }

                if(t < RISE && t % 24 == 0)
                {
                    sb::sfx(bn::sound_items::sfx_whoosh);
                    shake = 6;
                }

                if(t == RISE)
                {
                    sb::sfx(bn::sound_items::sfx_pp_charged);
                    message_label.set(0, 30, "Uh-oh...", sb::text_color::WHITE, sb::align::CENTER);
                }

                if(t == RISE + HANG / 2)
                {
                    SB_SHOT("pingpong_dragon_hang");
                }

                super_frame();
            }

            for(bn::sprite_ptr& tw : twinkles)
            {
                tw.set_visible(false);
            }

            // Winding up: he turns to the ball and leans back, the paddle goes up and behind. You tremble.
            him.set_tiles(cpu->body_item->tiles_item(), sb::FRAME_SIDE);
            him.set_horizontal_flip(side < 0);
            auto turned = [](int angle) { return (angle + 360) % 360; };

            // His paddle, `x` px out on the ball's side of him and `y` px down, its blade tilted out by `tilt` degrees.
            auto put_paddle = [&](bn::fixed x, bn::fixed y, int tilt)
            {
                his_paddle.set_position(him.x() + x * side, him.y() + y);
                his_paddle.set_rotation_angle(turned(-side * tilt));
            };

            for(int t = 1; t <= WIND; ++t)
            {
                bn::fixed f = bn::fixed(t) / WIND;
                f = f * (2 - f);
                him.set_position(-side * 5 * f, TOP_Y - 4 * f);
                him.set_rotation_angle(turned((side * 14 * f).round_integer()));
                put_paddle(17 + 3 * f, -19 - 4 * f, (50 * f).round_integer());
                you.set_x(you_x + ((t & 2) ? 1 : -1));
                your_paddle.set_x(you.x() + my_side * 9);
                super_frame();
            }

            you.set_x(you_x);
            your_paddle.set_x(you_x + my_side * 9);
            sb::sfx(bn::sound_items::sfx_whoosh);

            for(int t = 1; t <= SWING; ++t)
            {
                bn::fixed f = bn::fixed(t) / SWING;
                him.set_position(-side * 5 * (1 - f), TOP_Y - 4 + 6 * f);
                him.set_rotation_angle(turned((side * 14 * (1 - f)).round_integer()));
                put_paddle(20 + 7 * f, -23 + 9 * f, 50 + (40 * f).round_integer());
                super_frame();
            }

            // SMASH: from dark straight to white, and the ball comes at you, bigger and bigger, with the dragon after it
            // through the dark: it comes out of his paddle, which he holds out at it.
            constexpr bn::fixed DRAGON_BEHIND = 0.22, DRAGON_DARK = 0.5;
            constexpr int FOLLOW_TILT = 125;
            const int wave = side * 24;
            dragon gold;
            flash = PERFECT_FLASH;
            set_white_flash(flash);
            shake = PERFECT_SHAKE_FRAMES * 2;
            sb::sfx(bn::sound_items::sfx_pp_perfect);
            sb::sfx(bn::sound_items::sfx_smash);
            message_label.clear();
            him.set_tiles(cpu->body_item->tiles_item(), sb::FRAME_DOWN);
            him.set_horizontal_flip(false);

            bn::fixed dark = 0;

            for(int t = 1; t <= FLY; ++t)
            {
                bn::fixed f = bn::fixed(t) / FLY;
                bn::fixed g = bn::fixed(bn::min(t, 5)) / 5;
                him.set_position(side * 3 * g, TOP_Y + 2 + 3 * g);
                him.set_rotation_angle(turned((-side * 10 * g).round_integer()));
                put_paddle(27 - 2 * g, -14 + 12 * g, 90 + (FOLLOW_TILT - 90) * bn::min(t, 5) / 5);
                big_ball.set_position(dragon::path_x(f, hit_x, you_x, wave), hit_y + (you_y - hit_y) * f);
                ball_size(BALL_HANG + (f * (BALL_HUGE - BALL_HANG)).round_integer());
                gold.place(f - DRAGON_BEHIND, his_paddle.x(), his_paddle.y(), you_x, you_y, wave, (t / 6) % 2);    // snap, snap

                if(flash == 0)
                {
                    dark = bn::min(dark + bn::fixed(0.06), DRAGON_DARK);
                    bg_palettes_dark(dark);
                }

                if(t == 12)
                {
                    sb::sfx(bn::sound_items::sfx_rumble);
                }

                if(t == FLY * 3 / 4)
                {
                    SB_SHOT("pingpong_dragon");
                }

                super_frame();
            }

            // Splat: for a moment everything holds still, the ball flat and you wide and short on it.
            // The big words stay at the bottom, out of your way.
            bn::vector<bn::sprite_ptr, 16> words;
            bn::sprite_text_generator& generator = sb::text_generator();
            generator.set_palette_item(bn::sprite_palette_items::font_pal_yellow);
            generator.set_bg_priority(0);
            generator.set_center_alignment();
            generator.generate(0, 0, "DRAGON SMASH!!!", words);
            generator.set_left_alignment();
            bn::sprite_affine_mat_ptr words_mat = bn::sprite_affine_mat_ptr::create();
            bn::vector<bn::fixed, 16> words_x;

            for(bn::sprite_ptr& w : words)
            {
                words_x.push_back(w.x());
                w.set_affine_mat(words_mat);
                w.set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
            }

            auto words_size = [&](bn::fixed size)
            {
                words_mat.set_scale(size);

                for(int i = 0; i < words.size(); ++i)
                {
                    words[i].set_position(words_x[i] * size, 70);
                }
            };

            flash = PERFECT_FLASH / 2;              // the lights are back
            set_white_flash(flash);
            shake = PERFECT_SHAKE_FRAMES;
            ball_size(BALL_FLAT);
            big_ball.set_position(you_x, you_y + 1);
            big_ball.set_z_order(1);                // behind you now, so your face shows (the ghost balls' pair)
            you.set_tiles(me->body_item->tiles_item(), sb::FRAME_CHEER);
            you.set_horizontal_flip(false);
            your_paddle.set_y(you_y - 11);
            you.set_horizontal_scale(1.4);
            you.set_vertical_scale(0.75);
            you.set_y(you_y + 1);
            sb::sfx(bn::sound_items::sfx_crash);

            for(int t = 1; t <= SQUASH; ++t)
            {
                gold.place(1 - DRAGON_BEHIND, his_paddle.x(), his_paddle.y(), you_x, you_y, wave, 2);        // "oh!"
                words_size(bn::fixed(1.2) + bn::fixed(0.8) * bn::min(t, 5) / 5);
                super_frame();
            }

            // Off you go, spinning, smaller and smaller, up into the rafters. The ball bounces off the other way, and he
            // comes back down meanwhile.
            start_burst(you_x, you_y);
            you.set_z_order(-2);                    // (in front of everything on the way; your paddle's pair)
            // Off to the other side, or where there's no hole yet. With a hole on both sides: back through that one.
            int away = you_x > 0 ? -1 : 1;

            if(hole_at(away) && ! hole_at(-away))
            {
                away = -away;
            }

            const bn::fixed star_x = away * HOLE_X, star_y = HOLE_Y;
            constexpr int REEL = 24, TING = 8;
            const bn::fixed from_x = him.x(), from_y = him.y();
            const bn::fixed paddle_x = his_paddle.x() - from_x, paddle_y = his_paddle.y() - from_y;

            for(int t = 1; t <= AWAY + GONE; ++t)
            {
                bn::fixed f = bn::fixed(bn::min(t, AWAY)) / AWAY;
                bn::fixed small = 1 - f / 2;        // (the hole's size, and upright when you get there)
                int angle = bn::min(t, AWAY) * 1080 / AWAY % 360;
                you.set_position(you_x + (star_x - you_x) * f, you_y + (star_y - you_y) * f);
                you.set_rotation_angle(angle);
                you.set_scale(small);
                you.set_visible(t < AWAY);
                hold(your_paddle, you, my_side * 9, -10, angle, small);
                your_paddle.set_visible(t < AWAY);

                if(t <= 30)
                {
                    big_ball.set_position(you_x - away * t * 2, you_y - t * 3 + bn::fixed(t * t) / 6);
                    ball_size(bn::max(BALL_HUGE - t / 3, 0));
                }
                else
                {
                    big_ball.set_visible(false);
                }

                // He hops back over the table's edge the way he came.
                bn::fixed d = bn::fixed(bn::min(t, LAND - HOP)) / (LAND - HOP);
                bn::fixed down = bn::fixed(bn::clamp(t - (LAND - HOP), 0, HOP)) / HOP;
                bn::fixed scale = BIG - d * (BIG - 1);

                if(t == LAND - HOP + 1)
                {
                    him.set_bg_priority(3);
                    his_paddle.set_bg_priority(3);
                }

                him.set_position(from_x + (him_x - from_x) * d,
                                 from_y + (him_y - HOP_Y - from_y) * d + HOP_Y * down * down);
                him.set_scale(scale);
                him.set_rotation_angle(turned((-side * 10 * (1 - d)).round_integer()));
                his_paddle.set_scale(scale);
                his_paddle.set_position(him.x() + paddle_x * (1 - d) + side * 9 * d, him.y() + paddle_y * (1 - d) + 3 * d);
                his_paddle.set_rotation_angle(turned((-side * FOLLOW_TILT * (1 - d)).round_integer()));

                // The dragon is reeled back into his paddle, backwards.
                if(t <= REEL)
                {
                    bn::fixed back = bn::fixed(t) / REEL;
                    gold.place((1 - DRAGON_BEHIND) * (1 - back * back), his_paddle.x(), his_paddle.y(), you_x, you_y, wave, 2);
                }
                else
                {
                    gold.parts.clear();
                }

                if(t == AWAY / 2)
                {
                    SB_SHOT("pingpong_dragon_away");
                }

                if(t == AWAY)
                {
                    // Through the stands: a hole in your shape ...
                    words.clear();
                    start_burst(star_x, star_y);
                    shake = 8;
                    sb::sfx(bn::sound_items::sfx_crash);

                    if(! hole_at(away))
                    {
                        if(bn::optional<bn::sprite_ptr> hole =
                                   bn::sprite_items::pingpong_hole.create_sprite_optional(star_x, star_y))
                        {
                            hole->set_bg_priority(3);       // (the camera flashes' pair)
                            holes.push_back(*hole);
                        }
                    }

                    constexpr const char* says[] = { "Ma Long: Oops. Too much?", "Ma Long: That was my warm-up.",
                                                     "Ma Long: You blinked." };
                    static int last = -1;
                    message_label.set(0, -14, says[sb::pick_line(3, last)], sb::text_color::WHITE, sb::align::CENTER);
                    twinkles[0].set_position(star_x - away * 8, star_y - 7);   // (not on the LIVE sign)
                    twinkles[0].set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
                    twinkles[0].set_scale(2);
                }

                if(t == AWAY + TING)
                {
                    sb::sfx(bn::sound_items::sfx_glint);    // ... and a big twinkle by its head: "ting!"
                }

                if(t >= AWAY + TING)
                {
                    constexpr int twinkle_frames[] = { 2, 1, 0, 0, 1, 2 };
                    int k = (t - AWAY - TING) / 5;
                    twinkles[0].set_visible(k < 6);
                    twinkles[0].set_tiles(bn::sprite_items::pingpong_gsparkle.tiles_item(), twinkle_frames[bn::min(k, 5)]);

                    for(int i = 0; i < ARENA_FLASHES && i < arena_fx.size(); ++i)
                    {
                        arena_fx[i].set_visible(false);     // (no camera flashes next to it)
                    }
                }

                super_frame();
            }

            // He's back behind the table, and you drop in again from above, paddle and all: thud.
            twinkles.clear();

            for(bn::sprite_ptr* sp : { &him, &his_paddle, &you, &your_paddle })
            {
                sp->set_scale(1);
                sp->set_rotation_angle(0);
                sp->set_double_size_mode(bn::sprite_double_size_mode::AUTO);
                sp->set_visible(true);
            }

            cpu->draw(false);
            you.set_tiles(me->body_item->tiles_item(), sb::FRAME_UP);

            for(int t = 1; t <= DROP + SORRY; ++t)
            {
                bn::fixed f = bn::fixed(bn::min(t, DROP)) / DROP;
                int hop = t > DROP && t <= DROP + 10 ? (t - DROP) * (DROP + 10 - t) / 5 : 0;
                you.set_position(you_x, -100 + (you_y + 100) * f * f - hop);
                your_paddle.set_position(you_x + my_side * 9, you.y() + 3);

                if(t == DROP)
                {
                    sb::sfx(bn::sound_items::sfx_land);
                    shake = 8;
                }

                super_frame();
            }

            // Everything back as it was, and the point is his.
            you.set_z_order(0);
            ball = {};
            ball.z = 120;                           // (gone)
            a_age = b_age = 1000;
            a_hold = b_hold = 0;
            hitter = CPU;
            last_shot = SHOT_CPU_ATTACK;
            award(CPU, "Nobody blocks that!");
        }

        // The hall's and the table's lights, down by `amount` (0: up again). The people stay bright.
        static void bg_palettes_dark(bn::fixed amount)
        {
            bn::bg_palettes::set_fade(bn::color(0, 0, 4), amount);
        }

        void end_celebration()
        {
            cheer_timer = 0;
            me->cheering = false;
            cpu->cheering = false;
            clear_effects();
            hide_hud();
            sparkle.set_visible(false);
        }

        // Plays one match. Returns false if the player quit from the pause menu.
        bool play()
        {
            if(! training)
            {
                update_score_label();
            }

            start_serve();
            robot_wait = ROBOT_FIRST_WAIT;

            while(true)
            {
                // Update first, so the button that closed the intro / result box isn't seen as a serve.
                sb::update();

                // (No pausing once the match is decided: quitting then would lose the win.)
                if(bn::keypad::start_pressed() && st != state::DONE && ! (st == state::POINT && ! training && match_over()))
                {
                    clear_effects();
                    set_paused_visibility(false);
                    // (Training never ends: the pause menu is its way out, or to another level or drill.)
                    int choice = pingpong_pause();
                    back_to_menu = choice == 1;
                    bool quit = choice != 0;

                    set_paused_visibility(true);

                    if(quit)
                    {
                        return false;
                    }

                    // Don't let the button that closed the menu count as a shot.
                    a_age = b_age = 1000;
                    a_hold = b_hold = 0;
                    stop_charging();

                    if(serve_aiming)
                    {
                        // Paused while holding A/B to serve: that serve is called off (letting go of the button
                        // in the menu used to serve straight away when it closed). Let go, then hold again.
                        hide_serve_bar();
                        serve_wait_release = true;
                        hint_label.set(-116, 70, "Hold A: topspin  B: backspin", sb::text_color::WHITE);
                    }
                }

                if(freeze > 0)
                {
                    // Hit-stop: everything holds still for a moment on a PERFECT shot.
                    --freeze;
                    burst.set_visible(true);
                    continue;
                }

                bool going = tick();
                update_effects();

                if(super_now)
                {
                    malong_super();
                }

                if(! going)
                {
                    clear_effects();
                    return true;
                }
            }
        }
    };

    // =============================================================================================
    // How to play: the controls pages (sb_controls.h). The Miyoo's screen shows a close-up of the hall with
    // you acting out each page. Keep these in step with the controls above when they change.
    // =============================================================================================
    constexpr sb::controls_label SERVE_LABELS[] = {
        { sb::KEY_A, "A", "Topspin" }, { 0, "", "fast and flat" },
        { sb::KEY_B, "B", "Backspin" }, { 0, "", "slow and curvy" },
        { sb::KEY_DPAD, "", "Aim" },
    };
    constexpr sb::controls_label MOVE_LABELS[] = {
        { sb::KEY_DPAD, "", "Move left" }, { 0, "", "and right." },
    };
    constexpr sb::controls_label SMASH_LABELS[] = {
        { sb::KEY_A, "A", "Forehand" }, { 0, "", "aims left" },
        { sb::KEY_B, "B", "Backhand" }, { 0, "", "aims right" },
        { sb::KEY_DPAD, "", "Aim wider/closer" },
    };
    constexpr sb::controls_label PAUSE_LABELS[] = {
        { sb::KEY_START, "Start", "Pause" }, { 0, "", "Change level" }, { 0, "", "How to play" },
    };
    constexpr sb::controls_page CONTROLS_PAGES[] = {
        { "Serve", SERVE_LABELS, "Hold, then release when the marker is in the red box.",
          sb::KEY_A | sb::KEY_B | sb::KEY_DPAD },
        { "Move", MOVE_LABELS, "Your character automatically returns the ball.", sb::KEY_DPAD },
        { "Smash", SMASH_LABELS, "Hold to charge, release to swing as the ball reaches you. Charging slows you down.",
          sb::KEY_A | sb::KEY_B | sb::KEY_DPAD },
        { "Pause and win", PAUSE_LABELS, "First to 5 points, win by 2. Training: pick it in the menu.",
          sb::KEY_START },
    };
    enum controls_page_index { PAGE_SERVE, PAGE_MOVE, PAGE_SMASH, PAGE_PAUSE };

    // The part of the hall each page shows (screen pixel of the hall at the Miyoo screen's top-left corner).
    constexpr int PAGE_CROP[4][2] = { { 52, 84 }, { 84, 88 }, { 84, 84 }, { 84, 88 } };

    class pingpong_controls : public sb::controls_animation
    {

    public:
        explicit pingpong_controls(match& game) :
            _game(game)
        {
        }

        void open() override
        {
            _was_room = _game.room;
            _game.set_room(ROOM_HALL);          // the pages show the hall
            _game.set_scene_hidden(true);
            _body = sb::character_sprite(sb::player_character()).create_sprite(0, 0, sb::FRAME_UP);
            _paddle = bn::sprite_items::pingpong_paddle.create_sprite(0, 0, 0);
            _ball = bn::sprite_items::pingpong_ball.create_sprite(0, 0, 1);
            _shadow = bn::sprite_items::pingpong_shadow.create_sprite(0, 0, 0);
            _ghost[0] = bn::sprite_items::pingpong_ball.create_sprite(0, 0, 0);
            _ghost[1] = bn::sprite_items::pingpong_ball.create_sprite(0, 0, 0);
            _bar[0] = bn::sprite_items::pingpong_vbar.create_sprite(0, 0, 0);
            _bar[1] = bn::sprite_items::pingpong_vbar.create_sprite(0, 0, 1);
            _zone = bn::sprite_items::pingpong_vzone.create_sprite(0, 0, 1);
            _mark = bn::sprite_items::pingpong_vmark.create_sprite(0, 0, 0);
            _meter = bn::sprite_items::pingpong_vmeter.create_sprite(0, 0, 0);
            _burst = bn::sprite_items::pingpong_burst.create_sprite(0, 0, 0);
            bn::sprite_ptr* all[] = { &*_body, &*_paddle, &*_ball, &*_shadow, &*_ghost[0], &*_ghost[1], &*_bar[0],
                                      &*_bar[1], &*_zone, &*_mark, &*_meter, &*_burst };
            // Under the page (BG priority 2), so only the part in the Miyoo's screen shows. Only the z orders the
            // match itself already uses at priority 2 (0 robot / crowd, -1 crowd front row, 2 shadow): the match's
            // sprites are still there, and Butano only has 16 sort layers in all ("No more sprite sort layers
            // available" happened with new ones). Body and bars 0, the shadow 2, everything else -1 (in front).
            const int z[] = { 0, -1, -1, 2, -1, -1, 0, 0, -1, -1, -1, -1 };

            for(int i = 0; i < 12; ++i)
            {
                all[i]->set_bg_priority(2);
                all[i]->set_z_order(z[i]);
            }
        }

        sb::controls_state frame(int page, int t) override
        {
            // Move the hall so the page's part of it shows through the Miyoo's screen.
            _dx = sb::CONTROLS_SCREEN_X - PAGE_CROP[page][0];
            _dy = sb::CONTROLS_SCREEN_Y - PAGE_CROP[page][1];
            _game.hall.set_position(8 + _dx, 48 + _dy);
            _game.table.set_position(8 + _dx, 48 + _dy);
            bn::sprite_ptr* all[] = { &*_body, &*_paddle, &*_ball, &*_shadow, &*_ghost[0], &*_ghost[1], &*_bar[0],
                                      &*_bar[1], &*_zone, &*_mark, &*_meter, &*_burst };

            for(bn::sprite_ptr* s : all)
            {
                s->set_visible(false);
            }

            if(page != PAGE_PAUSE)
            {
                _paused.clear();
            }

            switch(page)
            {
            case PAGE_SERVE:
                return serve(t);
            case PAGE_MOVE:
                return move(t);
            case PAGE_SMASH:
                return smash(t);
            default:
                return pause(t);
            }
        }

        void close() override
        {
            _body.reset();
            _paddle.reset();
            _ball.reset();
            _shadow.reset();
            _ghost[0].reset();
            _ghost[1].reset();
            _bar[0].reset();
            _bar[1].reset();
            _zone.reset();
            _mark.reset();
            _meter.reset();
            _burst.reset();
            _paused.clear();
            _game.hall.set_position(8, 48);
            _game.table.set_position(8, 48);
            _game.set_scene_hidden(false);
            _game.set_room(_was_room);
            _game.draw();
        }

    private:
        static constexpr int PX = 120;      // you, in the middle (screen pixels; z = 46)
        static constexpr int PCY = 127;

        match& _game;
        int _was_room = ROOM_HALL;
        int _dx = 0, _dy = 0;
        bn::optional<bn::sprite_ptr> _body, _paddle, _ball, _shadow, _ghost[2], _bar[2], _zone, _mark, _meter, _burst;
        sb::label _paused;

        // Shows `sprite` (with tiles `frame` of `item`) centred on hall screen pixel (x, y).
        void put(bn::optional<bn::sprite_ptr>& sprite, const bn::sprite_item& item, int frame, bn::fixed x, bn::fixed y,
                 bool flip = false)
        {
            sprite->set_tiles(item.tiles_item(), frame);
            sprite->set_horizontal_flip(flip);
            sprite->set_position(x + _dx - 120, y + _dy - 80);
            sprite->set_visible(true);
        }

        void body(int frame, bn::fixed x, bn::fixed y, bool flip = false)
        {
            put(_body, sb::character_sprite(sb::player_character()), frame, x, y, flip);
        }

        void paddle(int frame, bn::fixed x, bn::fixed y, bool flip = false)
        {
            put(_paddle, bn::sprite_items::pingpong_paddle, frame, x, y, flip);
        }

        void ball(bn::fixed x, bn::fixed y, bn::fixed shadow_y, int frame = 1)
        {
            put(_ball, bn::sprite_items::pingpong_ball, frame, x, y);
            put(_shadow, bn::sprite_items::pingpong_shadow, 0, x, shadow_y);
        }

        static int walk_frame(int walk)
        {
            int step = (walk / 6) % 4;
            return step == 1 ? sb::FRAME_UP_WALK_A : step == 3 ? sb::FRAME_UP_WALK_B : sb::FRAME_UP;
        }

        // ---- Serve: hold A (then B), the marker climbs while the ball is tossed, release on the red box,
        // the serve swing, and the ball flies off. From the left corner of the table.
        sb::controls_state serve(int t)
        {
            constexpr int X = 88;               // the left corner
            constexpr int STANCE = 18, HOLD = 40, SWING = 24, REST = 16;
            constexpr int HALF = STANCE + HOLD + SWING + REST;
            constexpr int ZONE = 32;
            constexpr int BAR_X = X - 20, BOTTOM = PCY + 14;
            t %= HALF * 2;
            unsigned button = t < HALF ? sb::KEY_A : sb::KEY_B;
            int lt = t % HALF;
            sb::controls_state state;

            if(lt < STANCE + HOLD)
            {
                body(sb::FRAME_SIDE, X, PCY + 2);
                paddle(2, X - 9, PCY + 6, true);

                if(lt >= STANCE)
                {
                    // holding A aims right, holding B aims left (you stay put while you hold the button)
                    state.pressed = button;
                    state.dpad = button == sb::KEY_A ? 1 : -1;
                    bn::fixed mark = bn::fixed(lt - STANCE + 1) * bn::fixed(0.8);
                    bn::fixed f = mark / ZONE;
                    bn::fixed h = 4 + 120 * f * (1 - f);
                    put(_bar[0], bn::sprite_items::pingpong_vbar, 0, BAR_X, BOTTOM - 16);
                    put(_bar[1], bn::sprite_items::pingpong_vbar, 1, BAR_X, BOTTOM - 48);
                    put(_zone, bn::sprite_items::pingpong_vzone, 1, BAR_X, BOTTOM - 2 - ZONE);
                    put(_mark, bn::sprite_items::pingpong_vmark, 0, BAR_X, BOTTOM - 2 - mark);
                    ball(X + 6, 128 - h, 139);
                }
                else
                {
                    ball(X + 9, 127, 139);
                }
            }
            else if(lt < STANCE + HOLD + SWING)
            {
                int tt = lt - STANCE - HOLD + 1;
                body(tt <= 14 ? sb::FRAME_SIDE : sb::FRAME_UP, X, PCY + (tt <= 14 ? 2 : 0));

                if(tt <= 3)
                {
                    paddle(2, X - 9, PCY + 6, true);
                }
                else if(tt <= 8)
                {
                    bn::fixed k = bn::fixed(tt - 3) / 5;
                    paddle(1, X - 9 + 21 * k, PCY + 6 - 10 * k);
                }
                else
                {
                    paddle(0, X + 13, PCY - 9);
                }

                if(tt <= 4)
                {
                    ball(X + 6, 124, 139);

                    if(tt <= 3)
                    {
                        put(_burst, bn::sprite_items::pingpong_burst, 0, X + 6, 124);
                    }
                }
                else
                {
                    int k = tt - 4;
                    bn::fixed bx = X + 6 - bn::fixed(0.4) * k;
                    bn::fixed z = 43 - bn::fixed(2.4) * k;
                    bn::fixed hh = 0;

                    if(k < 6)
                    {
                        hh = bn::max(bn::fixed(0), 3 - bn::fixed(0.6) * k);
                    }
                    else if(k < 20)
                    {
                        bn::fixed u = bn::fixed(k - 13) / 7;
                        hh = 6 * (1 - u * u);
                    }

                    for(int g = 0; g < 2; ++g)
                    {
                        put(_ghost[g], bn::sprite_items::pingpong_ball, 0, bx + bn::fixed(1.2) * (g + 1),
                            85 + z + bn::fixed(7.2) * (g + 1) - hh);
                    }

                    ball(bx, 85 + z - hh, 85 + z);
                }
            }
            else
            {
                body(sb::FRAME_UP, X, PCY);
                paddle(0, X + 9, PCY + 3);
            }

            return state;
        }

        // ---- Move: back and forth between a ball on your left and one on your right, never stopping.
        // You swing by yourself as each one arrives. (Loops: it starts just after the hit on the right.)
        sb::controls_state move(int t)
        {
            constexpr int LEFT_BALL = PX - 30, RIGHT_BALL = PX + 30;
            constexpr int LEFT_STAND = LEFT_BALL + 10, RIGHT_STAND = RIGHT_BALL - 10;
            constexpr int APPROACH = 16, FOLLOW = 10, LEG = APPROACH + FOLLOW;
            t %= LEG * 2;
            int leg = t / LEG;
            int lt = t % LEG;
            int side = leg == 0 ? -1 : 1;
            int ball_x = leg == 0 ? LEFT_BALL : RIGHT_BALL;
            int stand = leg == 0 ? LEFT_STAND : RIGHT_STAND;
            int from = leg == 0 ? RIGHT_STAND - 16 : LEFT_STAND + 16;
            bn::fixed cx = ball_x, cy = PCY - 6;
            sb::controls_state state;

            if(lt < APPROACH)
            {
                bn::fixed x = from + (stand - from) * bn::min(bn::fixed(lt + 1) * bn::fixed(1.6) / bn::abs(stand - from),
                                                              bn::fixed(1));
                state.dpad = stand > from ? 1 : -1;
                body(walk_frame(t), x, PCY);
                int swing_t = lt - APPROACH + 3;

                if(swing_t >= 0)
                {
                    bn::fixed k = bn::fixed(swing_t + 1) / 3;
                    bn::fixed hx = x + side * 9, hy = PCY + 3;
                    paddle(1, hx + (cx - side * 3 - hx) * k, hy + (cy - hy) * k, side < 0);
                }
                else
                {
                    paddle(0, x + 9, PCY + 3);
                }

                bn::fixed k = bn::fixed(lt) / APPROACH;
                bn::fixed sx = PX + side * 6, sy = 64;
                bn::fixed bx = sx + (cx - sx) * k;
                bn::fixed base = sy + (cy + 12 - sy) * k;
                bn::fixed hh;

                if(k < bn::fixed(0.6))
                {
                    bn::fixed u = k / bn::fixed(0.6);
                    hh = 10 * (1 - u * u);
                }
                else
                {
                    bn::fixed u = (k - bn::fixed(0.6)) / bn::fixed(0.4);
                    hh = 12 * u * (bn::fixed(1.5) - u / 2);
                }

                ball(bx, base - hh, base);
            }
            else
            {
                // hit: the follow-through while already walking back the other way, and the ball flies off
                int ft = lt - APPROACH;
                bn::fixed x = stand - side * bn::fixed(1.6) * (ft + 1);
                state.dpad = -side;
                body(walk_frame(t), x, PCY);

                if(ft < 6)
                {
                    paddle(2, (x + side * 9 + cx - side * 3) / 2, (PCY + 3 + cy) / 2 + 2, side < 0);
                }
                else
                {
                    paddle(0, x + side * 9, PCY + 3);
                }

                bn::fixed by = cy - bn::fixed(2.6) * (ft + 1);
                bn::fixed bx = cx - side * bn::fixed(0.6) * (ft + 1);
                ball(bx, by, by + 10);
            }

            return state;
        }

        // ---- Smash: hold A (forehand, on your right) then B (backhand, left): the meter fills and the paddle
        // winds back and down while the ball comes in; release as it reaches you: the swing and a PERFECT star.
        sb::controls_state smash(int t)
        {
            constexpr int APPROACH = 46, AFTER = 34, HALF = APPROACH + AFTER;
            constexpr int HOLD_FROM = 10, CHARGE_FROM = HOLD_FROM + 8, CHARGE = 24;
            t %= HALF * 2;
            int side = t < HALF ? 1 : -1;
            unsigned button = side > 0 ? sb::KEY_A : sb::KEY_B;
            int lt = t % HALF;
            bn::fixed cx = PX + side * 11, cy = PCY - 10;
            sb::controls_state state;

            if(lt < APPROACH)
            {
                if(lt >= HOLD_FROM)
                {
                    state.pressed = button;
                }

                if(lt >= CHARGE_FROM)
                {
                    int pct = bn::min(100, (lt - CHARGE_FROM) * 100 / CHARGE);
                    bn::fixed f = bn::fixed(pct) / 100;
                    bn::fixed back = f < bn::fixed(0.5) ? f * 4 : bn::fixed(2);
                    bn::fixed down = f < bn::fixed(0.5) ? f * 4 : 2 + (f - bn::fixed(0.5)) * 6;
                    body(sb::FRAME_SIDE, PX, PCY, side < 0);
                    paddle(f < bn::fixed(0.5) ? 1 : 3, PX + side * (9 + back), PCY + 3 + down, side < 0);
                    put(_meter, bn::sprite_items::pingpong_vmeter, bn::min(8, pct * 8 / 100), PX + side * 21, PCY - 2);
                }
                else
                {
                    body(sb::FRAME_UP, PX, PCY);
                    paddle(0, PX + 9, PCY + 3);
                }

                bn::fixed k = bn::fixed(lt) / APPROACH;
                bn::fixed sx = PX + side * 4, sy = 70;
                bn::fixed bx = sx + (cx - sx) * k;
                bn::fixed base = sy + (cy + 18 - sy) * k;
                bn::fixed hh;

                if(k < bn::fixed(0.65))
                {
                    bn::fixed u = k / bn::fixed(0.65);
                    hh = 10 * (1 - u * u);
                }
                else
                {
                    bn::fixed u = (k - bn::fixed(0.65)) / bn::fixed(0.35);
                    hh = 18 * u * (bn::fixed(1.4) - u * bn::fixed(0.4));
                }

                ball(bx, base - hh, base, hh < 20 ? 1 : 2);
            }
            else
            {
                // the same swing as in the game (actor::draw): up through the ball, finish high on the other side
                int st = lt - APPROACH;
                int lift = st < 4 ? st : bn::max(0, 8 - st);
                bn::fixed top = PCY - lift;
                struct key { int t; bn::fixed dx, dy; int frame, pside; };
                const key keys[] = {
                    { 0, side * 11, 8, 3, side }, { 2, cx - side * 3 - PX, cy - top, 1, side },
                    { 4, side * 5, -7, 4, side }, { 6, -side, -13, 0, side },
                    { 8, -side * 7, -15, 0, -side }, { 12, -side * 7, -15, 0, -side },
                };
                int k = 0;

                while(k < 4 && st >= keys[k + 1].t)
                {
                    ++k;
                }

                const key& a = keys[k];
                const key& b = keys[k + 1];
                bn::fixed f = bn::fixed(bn::min(st, b.t) - a.t) / (b.t - a.t);
                body(st < 4 ? sb::FRAME_SIDE : sb::FRAME_UP, PX, top, side < 0 && st < 4);
                paddle(f < bn::fixed(0.5) ? a.frame : b.frame, PX + a.dx + (b.dx - a.dx) * f,
                       top + a.dy + (b.dy - a.dy) * f, (f < bn::fixed(0.5) ? a.pside : b.pside) < 0);

                if(st < 2)
                {
                    ball(cx, cy, cy + 18);
                }
                else
                {
                    int k2 = st - 2;
                    bn::fixed bx = cx - side * bn::fixed(2.2) * k2;
                    bn::fixed by = cy - bn::fixed(3.2) * k2;

                    for(int g = 0; g < 2; ++g)
                    {
                        put(_ghost[g], bn::sprite_items::pingpong_ball, 0, bx + side * bn::fixed(6.6) * (g + 1),
                            by + bn::fixed(9.6) * (g + 1));
                    }

                    if(by > 60)
                    {
                        ball(bx, by, by + 18);
                    }
                }

                if(st >= 2 && st < 14)
                {
                    put(_burst, bn::sprite_items::pingpong_burst, st < 8 ? 0 : 1, cx, cy);
                }
            }

            return state;
        }

        // ---- Pause and win: Start, and the game stops.
        sb::controls_state pause(int t)
        {
            sb::controls_state state;
            int lt = t % 90;
            body(sb::FRAME_UP, PX, PCY);
            paddle(0, PX + 9, PCY + 3);

            if(lt >= 30 && lt < 40)
            {
                state.pressed = sb::KEY_START;
            }

            if(lt >= 36)
            {
                if(_paused.empty())
                {
                    _paused.set(sb::CONTROLS_SCREEN_X + sb::CONTROLS_SCREEN_W / 2 - 120,
                                sb::CONTROLS_SCREEN_Y + sb::CONTROLS_SCREEN_H / 2 - 80 - 6, "Paused",
                                sb::text_color::WHITE, sb::align::CENTER);
                }
            }
            else
            {
                _paused.clear();
            }

            return state;
        }
    };

    // The highest match level the ornaments have opened (Medium needs Bronze, Hard needs Silver).
    int highest_open_level()
    {
        int level = 0;

        while(level < 2 && sb::progress::level_unlocked(sb::GAME_PINGPONG, level + 1))
        {
            ++level;
        }

        return level;
    }

    // The menu's layout (decision 0059): one box, always 28 tiles wide, with a section per row: its name (blue,
    // centred) and its choices under it (centred, MENU_GAP px apart). The chosen one is red; on the row you're
    // changing, red arrows hug it (Left/Right). Nothing moves when you change a choice. The box below (the shared
    // goal box, like every other game's menu) shows the next ornament, the drill, or Ma Long.
    constexpr int MENU_BOX_X = 1, MENU_BOX_W = 28, MENU_BOX_Y = 2;
    constexpr int MENU_TOP = 12;        // the first section's name: its middle, px below the box's top
    constexpr int MENU_SECTION = 26;    // px from one section to the next
    constexpr int MENU_CHOICES_DY = 13; // the choices' middle, px below their section's name
    constexpr int MENU_BOTTOM = 9;      // px from the last choices' middle to the box's bottom
    constexpr int MENU_GAP = 16;        // px between two choices (room for an arrow on each side)
    constexpr int MENU_ARROW_GAP = 3;   // px between a chosen choice and its arrows

    // The one-screen menu before playing: Match or Training, the drill (training only) and the level.
    // Up/Down picks a row, Left/Right changes it, A starts, B goes back to the map. The room behind the
    // box follows the choices (the hall for a match, the basement for training, Ma Long's arena for him).
    // Remembers the last choice. Match levels the ornaments haven't opened yet are greyed out and can't be
    // started (training is practice: every level is open there).
    // Once Ma Long is in the menu (sb::progress::malong_in_menu()), he's the Level row's fourth choice for a match: Easy, Medium,
    // Hard, Ma Long (decision 0059; he was the Play row's third choice in 0040). Highlighted, he steps up to the
    // table in his arena.
    bool choose_settings(match& g, bool start_on_level)
    {
        const bool legend_open = sb::progress::malong_in_menu();

        if(! legend_open)
        {
            g_malong = false;
        }

        // A new ornament (or the first visit) moves a match to the highest open level; a locked one never stays.
        static int seen_tier = -1;
        int tier = sb::progress::earned_tier(sb::GAME_PINGPONG);

        if(! g_training && (tier != seen_tier || g_level_choice > highest_open_level()))
        {
            g_level_choice = highest_open_level();
        }

        seen_tier = tier;

        constexpr int LEGEND = 3;       // the Level row's index of Ma Long
        constexpr bn::string_view plays[] = { "Match", "Training" };
        constexpr bn::string_view drills[] = { "Serve", "Follow", "Random" };
        constexpr bn::string_view levels[] = { "Easy", "Medium", "Hard", MALONG_NAME };
        constexpr bn::string_view names[] = { "Play", "Drill", "Level" };
        constexpr const char* drill_hints[] = { "Practice your serve.", "The robot aims at you.", "Watch where it aims!" };
        constexpr const char* drill_titles[] = { "Training: Serve", "Training: Follow", "Training: Random" };

        int values[3] = { g_training ? 1 : 0, g_drill_choice, g_malong && ! g_training ? LEGEND : g_level_choice };
        int row = 0;                    // index into the visible rows
        bool redraw = true;
        sb::label row_names[3], options[3][4], arrows[2];
        sb::faded_label locked_options[4];      // locked match levels (on the Level row)
        sb::goal_box goal;
        bn::fixed old_alpha = bn::blending::transparency_alpha();
        auto level_locked = [&](int level) {
            return values[0] == 0 && level < LEGEND && ! sb::progress::level_unlocked(sb::GAME_PINGPONG, level);
        };
        auto level_count = [&]() {
            return values[0] == 0 && legend_open ? 4 : 3;
        };

        if(start_on_level)
        {
            row = g_training ? 2 : 1;   // "Change level": straight to the Level row
        }

        while(true)
        {
            bool training = values[0] == 1;
            bool legend = ! training && values[2] == LEGEND;
            int kinds[3] = { 0, 1, 2 };     // Play, Drill, Level (no Drill row for a match)
            int rows = 3;

            if(! training)
            {
                kinds[1] = 2;
                rows = 2;
            }

            if(redraw)
            {
                redraw = false;
                g.show_opponent(legend);
                g.set_room_for(training);
                g.hide_score_digits();

                for(sb::label& l : row_names)
                {
                    l.clear();
                }

                for(auto& list : options)
                {
                    for(sb::label& l : list)
                    {
                        l.clear();
                    }
                }

                for(sb::faded_label& l : locked_options)
                {
                    l.clear();
                }

                for(sb::label& l : arrows)
                {
                    l.clear();
                }

                // The top stays put (so the Play row doesn't jump): the box grows down for the Drill row.
                int box_h = (MENU_TOP + (rows - 1) * MENU_SECTION + MENU_CHOICES_DY + MENU_BOTTOM + 7) / 8;
                int top = MENU_BOX_Y * 8 - 80;
                sb::panel_clear();
                sb::panel(MENU_BOX_X, MENU_BOX_Y, MENU_BOX_W, box_h);

                for(int r = 0; r < rows; ++r)
                {
                    int kind = kinds[r];
                    int name_y = top + MENU_TOP + r * MENU_SECTION;
                    int y = name_y + MENU_CHOICES_DY;
                    const bn::string_view* list = kind == 0 ? plays : kind == 1 ? drills : levels;
                    int count = kind == 0 ? 2 : kind == 1 ? 3 : level_count();
                    row_names[r].set(0, name_y, names[kind], sb::text_color::BLUE, sb::align::CENTER);

                    // The choices, centred as a group (their widths are fixed, so nothing moves).
                    int total = (count - 1) * MENU_GAP;

                    for(int i = 0; i < count; ++i)
                    {
                        total += sb::text_width(list[i]);
                    }

                    int x = -total / 2;

                    for(int i = 0; i < count; ++i)
                    {
                        bool chosen = values[kind] == i;
                        int w = sb::text_width(list[i]);

                        if(kind == 2 && level_locked(i))
                        {
                            locked_options[i].set(x, y, list[i]);
                        }
                        else
                        {
                            options[r][i].set(x, y, list[i], chosen ? sb::text_color::RED : sb::text_color::DARK);
                        }

                        if(chosen && r == row)
                        {
                            arrows[0].set(x - MENU_ARROW_GAP, y, "<", sb::text_color::RED, sb::align::RIGHT);
                            arrows[1].set(x + w + MENU_ARROW_GAP, y, ">", sb::text_color::RED);
                        }

                        x += w + MENU_GAP;
                    }
                }

                SB_EV("pingpong menu ", plays[values[0]], " ", training ? drills[values[1]] : "-", " ",
                      levels[values[2]], " row ", row, legend_open ? " malong open" : "");

                if(legend)
                {
                    bn::string<40> text;

                    if(sb::progress::malong_beaten())
                    {
                        text.append("You beat him ");
                        text.append(sb::to_text(sb::progress::malong_wins()));
                        text.append(sb::progress::malong_wins() == 1 ? " time!" : " times!");
                    }
                    else
                    {
                        text.append("Beat him for a prize!");
                    }

                    goal.show_text("{ Ma Long, the legend {", text);
                    SB_SHOT("pingpong_menu_malong");
                }
                else if(training)
                {
                    goal.show_text(drill_titles[values[1]], drill_hints[values[1]]);
                }
                else if(level_locked(values[2]))
                {
                    bn::string<40> text("Get ");
                    text.append(sb::progress::tier_name(values[2]));
                    text.append(" first");
                    goal.show_text("Locked", text);
                }
                else
                {
                    goal.show(sb::GAME_PINGPONG);
                }

                SB_SHOT("pingpong_menu");
            }

            sb::update();
            int kind = kinds[row];

            if(bn::keypad::up_pressed() || bn::keypad::down_pressed())
            {
                if(kind == 2 && level_locked(values[2]))
                {
                    // Leaving the Level row on a locked level: back to the highest open one, so the row
                    // keeps a highlighted choice and A on Play always starts.
                    values[2] = highest_open_level();
                }

                row = (row + (bn::keypad::up_pressed() ? rows - 1 : 1)) % rows;
                sb::sfx(bn::sound_items::sfx_select);
                redraw = true;
            }
            else if(bn::keypad::left_pressed() || bn::keypad::right_pressed())
            {
                int n = kind == 0 ? 2 : kind == 1 ? 3 : level_count();
                values[kind] = (values[kind] + (bn::keypad::left_pressed() ? n - 1 : 1)) % n;

                if(kind == 0 && (values[2] >= level_count() || level_locked(values[2])))
                {
                    values[2] = highest_open_level();   // to training off Ma Long, or back to a match off a level
                }                                       // only training had open

                sb::sfx(bn::sound_items::sfx_select);
                redraw = true;
            }
            else if(bn::keypad::a_pressed() && level_locked(values[2]))
            {
                // A locked match level: say how to open it (Bronze opens Medium, Silver opens Hard).
                sb::sfx(bn::sound_items::sfx_bump);
                goal.hide();
                bn::string<40> line1("Get the ");
                line1.append(sb::progress::tier_name(values[2]));
                line1.append(" ornament");
                bn::string<40> line2("to unlock ");
                line2.append(levels[values[2]]);
                line2.append(":");
                sb::message(line1, line2, sb::progress::goal_text(sb::GAME_PINGPONG, values[2]));
                redraw = true;
            }
            else if(bn::keypad::a_pressed())
            {
                sb::sfx(bn::sound_items::sfx_confirm);
                bn::blending::set_transparency_alpha(old_alpha);
                g_training = training;
                g_malong = legend;
                g_drill_choice = values[1];
                g_level_choice = legend ? 2 : values[2];    // (your side plays Hard's against Ma Long)
                goal.hide();
                g.set_room_for(training);   // (the scoreboard's numbers again)
                sb::panel_clear();
                return true;
            }
            else if(bn::keypad::b_pressed())
            {
                sb::sfx(bn::sound_items::sfx_back);
                bn::blending::set_transparency_alpha(old_alpha);
                goal.hide();
                sb::panel_clear();
                return false;
            }
        }
    }

    // Before the first match against Ma Long on each visit: who he is and the trick (decision 0040).
    void malong_intro()
    {
        SB_SHOT("pingpong_malong_intro");
        sb::message("Ma Long, the table tennis legend!", "He hardly ever lobs. Make him", "lob, then smash it!");
        // (Nothing about the Dragon Smash, here or on the how-to pages: it's a surprise. Decision 0096.)
    }

    // The result box after a match against Ma Long: no ornament, no records, just the wins against him (decision
    // 0040). `first`: this win gave you the golden paddle (the celebration already played its jingle). Returns
    // true to play again.
    // The title after a lost match ("Not really" only when it wasn't close: decision 0112).
    const char* lost_title(const match& g)
    {
        constexpr const char* titles[] = { "Good game!", "Blame the paddle!", "So close! (Not really.)" };
        static int last = -1;
        return titles[sb::pick_line(g.cpu_points - g.my_points >= 3 ? 3 : 2, last)];
    }

    bool show_malong_results(const match& g, bool won, bool first)
    {
        if(! won)
        {
            sb::play_jingle(bn::music_items::jingle_over);
        }

        sb::panel(3, 0, 24, 14);
        sb::label title, result, heading, wins_label, paddle_label;
        title.set(0, -70, won ? "You win!" : lost_title(g), sb::text_color::BLUE, sb::align::CENTER);
        bn::string<40> text(won ? "You beat Ma Long " : "Ma Long won ");
        text.append(sb::to_text(bn::max(g.my_points, g.cpu_points)));
        text.append("-");
        text.append(sb::to_text(bn::min(g.my_points, g.cpu_points)));
        result.set(0, -54, text, sb::text_color::DARK, sb::align::CENTER);
        heading.set(0, -36, "{ The legend {", sb::text_color::RED, sb::align::CENTER);
        int wins = sb::progress::malong_wins();
        bn::string<40> line("Wins against him: ");
        line.append(sb::to_text(wins));
        wins_label.set(0, -20, line, sb::text_color::DARK, sb::align::CENTER);

        if(sb::progress::has_golden_paddle())
        {
            // (Once you've given it to Bo on the map, he lends it: decision 0108. As Bo it's still yours.)
            bool lent = sb::progress::malong_cheered() && sb::player_character() != sb::chr::BO;
            paddle_label.set(0, -4, lent ? "Golden paddle: lent by Bo" : "The golden paddle is yours!",
                             first ? sb::text_color::YELLOW : sb::text_color::DARK, sb::align::CENTER);
        }
        else
        {
            paddle_label.set(0, -4, "Make him lob, then smash!", sb::text_color::DARK, sb::align::CENTER);
        }

        for(int t = 0; t < 30; ++t)
        {
            sb::update();
        }

        SB_SHOT("pingpong_malong_results");
        constexpr bn::string_view items[] = { "Play again", "Back to map" };
        int choice = sb::menu(8, 14, items, 0, true);
        sb::panel_clear();
        return choice == 0;
    }

    // The result box: who won, and who has the most wins on every difficulty. Returns true to play again.
    bool show_results(const match& g)
    {
        bool won = g.my_points > g.cpu_points;
        int value = sb::pingpong_result_value(g.my_points, g.cpu_points);
        // (Only matches get here: training never ends with a result.)
        // The record first, then the ornament: award_ornament() saves the tier and then waits on its banner,
        // so a power-off during the banner must not lose the record. (The banner plays the jingle: the
        // result box then doesn't.)
        // A win counts for the person playing (decision 0017). The difficulty's record is whoever has the most
        // wins there: NEW RECORD! when you take the lead or add to it. A loss changes nothing.
        bool record = won && sb::record_win(sb::win_tally::PINGPONG, g_level_choice, sb::player_character());
        bool banner = sb::award_ornament(sb::GAME_PINGPONG, g_level_choice, sb::pingpong_result_won(value) ? 1 : 0) > 0;

        if(! banner)
        {
            sb::play_jingle(record ? bn::music_items::jingle_record : bn::music_items::jingle_over);
        }

        sb::panel(3, 0, 24, 14);
        sb::label title, result, heading, lines[3], you_label, record_label;
        title.set(0, -70, won ? "You win!" : lost_title(g), sb::text_color::BLUE, sb::align::CENTER);

        bn::string<40> text(won ? "You beat " : "");
        text.append(sb::character_name(g.opponent));

        if(! won)
        {
            text.append(" won");
        }

        text.append(" ");
        text.append(sb::to_text(bn::max(g.my_points, g.cpu_points)));
        text.append("-");
        text.append(sb::to_text(bn::min(g.my_points, g.cpu_points)));
        text.append(" (");
        text.append(LEVELS[g_level_choice].name);
        text.append(")");
        result.set(0, -54, text, sb::text_color::DARK, sb::align::CENTER);
        heading.set(0, -36, "{ Most wins {", sb::text_color::RED, sb::align::CENTER);

        for(int lvl = 0; lvl < 3; ++lvl)
        {
            bn::string<40> line(LEVELS[lvl].name);
            line.append(":  ");
            sb::win_lead lead = sb::win_leader(sb::win_tally::PINGPONG, lvl);

            if(lead.character >= 0)
            {
                line.append(sb::character_name(lead.character));
                line.append(" ");
                line.append(sb::pingpong_result_text(lead.wins));
            }
            else
            {
                line.append("---");
            }

            lines[lvl].set(-72, -22 + lvl * 12, line, lvl == g_level_choice ? sb::text_color::BLUE : sb::text_color::DARK);
        }

        // Your own count on this difficulty.
        int yours = sb::win_count(sb::win_tally::PINGPONG, g_level_choice, sb::player_character());
        bn::string<40> mine(sb::character_name(sb::player_character()));
        mine.append(" on ");
        mine.append(LEVELS[g_level_choice].name);
        mine.append(": ");
        mine.append(yours > 0 ? bn::string_view(sb::pingpong_result_text(yours)) : bn::string_view("no wins yet"));
        you_label.set(0, 13, mine, sb::text_color::DARK, sb::align::CENTER);

        for(int t = 0; t < 50; ++t)
        {
            if(record && t % 20 == 0)
            {
                record_label.set(0, 26, "{ NEW RECORD! {", sb::text_color::YELLOW, sb::align::CENTER);
            }

            sb::update();
        }

        if(record)
        {
            sb::sfx(bn::sound_items::sfx_record);
        }

        constexpr bn::string_view items[] = { "Play again", "Back to map" };
        int choice = sb::menu(8, 14, items, 0, true);
        sb::panel_clear();
        return choice == 0;
    }
}

namespace sb
{
    // A result as one number that sorts correctly: any win beats any loss; a win by more beats a closer
    // one; a loss with more of your points beats a heavier loss.
    int pingpong_result_value(int my_points, int cpu_points)
    {
        my_points = bn::min(my_points, 99);
        cpu_points = bn::min(cpu_points, 99);

        if(my_points > cpu_points)
        {
            return 100000 + (99 - cpu_points) * 100 + my_points;
        }

        return 1 + my_points * 100 + (99 - cpu_points);
    }

    bool pingpong_result_won(int value)
    {
        return value >= 100000;
    }

    // A saved Ping Pong record (slot PINGPONG_FIRST + level: the leader's win count, decision 0017) as text:
    // "12 wins". Clamped, so an odd value (SBT_CORE_LONG_RECORDS, or a save from before "most wins") still fits.
    bn::string<8> pingpong_result_text(int value)
    {
        int wins = bn::clamp(value, 1, 999);
        bn::string<8> text(bn::to_string<4>(wins));
        text.append(wins == 1 ? " win" : " wins");
        return text;
    }

    const char* pingpong_level_name(int level)
    {
        return LEVELS[level].name;
    }
}

void sb::pingpong_run()
{
    bn::bg_palettes::set_transparent_color(bn::color(26, 18, 11));

#ifdef SB_DEV
    // Dev ROM: every player x opponent pair (Ma Long too) must fit the names board with " vs " (decision 0059).
    {
        int widest = 0, widest_a = 0, widest_b = 0;

        for(int a = 0; a < sb::character_count; ++a)
        {
            for(int b = 0; b <= sb::character_count; ++b)
            {
                if(a == b)
                {
                    continue;
                }

                bn::string<32> text(sb::character_name(a));
                text.append(" vs ");
                text.append(b < sb::character_count ? sb::character_name(b) : MALONG_NAME);
                int w = sb::text_width(text);

                if(w > widest)
                {
                    widest = w;
                    widest_a = a;
                    widest_b = b;
                }
            }
        }

        const char* b_name = widest_b < sb::character_count ? sb::character_name(widest_b) : MALONG_NAME;
        SB_EV("pingpong names widest ", sb::character_name(widest_a), " vs ", b_name, " ", widest, " of ",
              NAME_BOARD_WIDTH);

        if(widest > NAME_BOARD_WIDTH)
        {
            BN_LOG("CHECK FAIL names_board ", sb::character_name(widest_a), " vs ", b_name, " ", widest, " > ",
                   NAME_BOARD_WIDTH);
        }
    }
#endif

    {
        match g;
        pingpong_controls controls(g);
        play_music(bn::music_items::pingpong_song);
        fade_in();

        bool first = true;
        bool changing_level = false;
        bool malong_met = false;

#if defined(SBT_PONG_MALONG) && defined(SB_DEV)
        // Test builds: SBT_PONG_MALONG=1 opens Ma Long (Ping Pong Gold earned and handed over, Bo has told you),
        // =2 also beaten (the golden paddle), =3 Gold only: Bo hasn't told you yet, so he isn't in the menu (decision
        // 0059). Add SBT_PONG_MALONG_WIN and a match against him ends at once, won 5-3: the celebration and the
        // result box.
        sb::progress::debug_set_earned(GAME_PINGPONG, sb::progress::TIER_GOLD);
        sb::progress::debug_set_awarded(GAME_PINGPONG, sb::progress::TIER_GOLD);
        sb::progress::dev_set_malong_wins(SBT_PONG_MALONG == 2 ? 1 : 0);
        sb::progress::dev_set_malong_announced(SBT_PONG_MALONG != 3);
#endif

#ifdef SBT_PONG_BOT
        // Test builds: the bot plays SBT_PONG_BOT_MATCHES matches (default 30) at SBT_PONG_BOT_LEVEL (0 Easy ..
        // 2 Hard, 3 Ma Long; default 3) with no pages, menus, results, records or ornaments, and logs each one.
    #ifndef SBT_PONG_BOT_MATCHES
        #define SBT_PONG_BOT_MATCHES 30
    #endif
        {
            g_training = false;
            g_malong = SBT_PONG_BOT_LEVEL == 3;
            g_level_choice = g_malong ? 2 : SBT_PONG_BOT_LEVEL;
            int won = 0, points_for = 0, points_against = 0, lobs = 0, lob_points = 0, auto_hits = 0, whiffs = 0, close_whiffs = 0;

            for(int n = 1; n <= SBT_PONG_BOT_MATCHES; ++n)
            {
                g.pick_opponent();
                g.new_match();
                int start = sb::frame_count();
                g.play();
                bool w = g.my_points > g.cpu_points;
                won += w;
                points_for += g.my_points;
                points_against += g.cpu_points;
                lobs += g.malong_lobs;
                lob_points += g.malong_lob_points;
                auto_hits += g.bot_auto_hits;
                whiffs += g.bot_whiffs;
                close_whiffs += g.bot_close_whiffs;
                g.bot_auto_hits = g.bot_whiffs = g.bot_close_whiffs = 0;
                BN_LOG("PPBOT match ", n, " level ", SBT_PONG_BOT_LEVEL, " bot ", SBT_PONG_BOT, w ? " won " : " lost ",
                       g.my_points, "-", g.cpu_points, " lobs ", g.malong_lobs, " lob_points ", g.malong_lob_points,
                       " frames ", sb::frame_count() - start);
                g.hide_hud();
            }

            BN_LOG("PPBOT done level ", SBT_PONG_BOT_LEVEL, " bot ", SBT_PONG_BOT, " won ", won, " of ",
                   SBT_PONG_BOT_MATCHES, " points ", points_for, "-", points_against, " lobs ", lobs, " lob_points ",
                   lob_points, " auto_hits ", auto_hits, " whiffs ", whiffs, " close_whiffs ", close_whiffs);

            constexpr const char* flight_names[5] = { "serve", "normal", "attack", "kill", "lob" };

            for(int k = 0; k < 5; ++k)
            {
                if(g_flight_n[k])
                {
                    BN_LOG("PPFLIGHT ", flight_names[k], " n ", g_flight_n[k], " avg ", g_flight_sum[k] / g_flight_n[k],
                           " min ", g_flight_min[k]);
                }
            }

            while(true)
            {
                sb::update();
            }
        }
#endif

        while(true)
        {
            if(first)
            {
                // How to play: the controls pages (also under "How to play" in the pause menu).
                if(! game_intro_pages(GAME_PINGPONG, CONTROLS_PAGES, controls))
                {
                    break;
                }

                first = false;
            }

            if(! choose_settings(g, changing_level))
            {
                break;
            }

            g.new_match();
            changing_level = false;

            if(g.malong && ! malong_met)
            {
                malong_intro();             // (once per visit)
                malong_met = true;
            }

#ifdef SBT_PONG_MALONG_WIN
            if(g.malong)
            {
                g.my_points = 5;
                g.cpu_points = 3;
                g.update_score_label();
                g.me->cheering = true;
            }
            else
#endif
            if(! g.play())
            {
                if(g.back_to_menu)
                {
                    changing_level = true;  // "Change level": the menu opens on the Level row
                    g.new_match();  // (same opponent; the scoreboard behind the menu goes back to 00 00)
                    g.hide_hud();   // "Change level" in the pause menu: back to the menu
                    continue;
                }

                break;
            }

            g.hide_hud();

            if(g.malong)
            {
                // Ma Long (decision 0040): a win is saved first (the golden paddle the first time), then celebrated.
                bool won = g.my_points > g.cpu_points;
                bool paddle_now = won && sb::progress::set_malong_beaten();

                if(won)
                {
                    g.malong_celebration(paddle_now);
                }

                if(! show_malong_results(g, won, paddle_now))
                {
                    break;
                }
            }
            else if(! show_results(g))
            {
                break;
            }

            // Play again: the next opponent steps up to the table and the scoreboard is reset before the menu.
            g.pick_opponent();
            g.new_match();
            g.hide_hud();

            play_music(bn::music_items::pingpong_song);
        }

        g.hide_hud();
        fade_out();
        set_controls_pages({}, nullptr);
    }

    panel_clear();
}
