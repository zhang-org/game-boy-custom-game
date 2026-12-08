// Snowball Fight: snowball battles in a walled snowy yard (docs/decisions/0008-game-redesigns.md and
// 0014-snowball-fight-stage2.md, team S).
//
//   * One screen with snow-brick walls, in one of 6 arenas picked at random each round (ARENAS: Fort,
//     Lanes, Yard, Keep, Slope, Rooms).
//     Walls break after 2 hits (any snowball that touches one on screen, quick or charged, near or far: see
//     hit_wall() and decision 0024); you hide by moving behind them.
//   * Everyone walks pixel by pixel in 4 directions. Snowballs fly the way you face.
//   * A is both throws (decision 0110; 0024 had them on A and B). Tap: a quick, short throw that never slows you
//     down. Hold: charge a long, fast one, let go to throw. Once the press is longer than a tap you walk slowly, and
//     you still turn the way you walk: charge, step round a corner, turn, let go. A cooldown follows
//     every throw. The wind-up (arm back, snowball in the hand) is the only warning: there's no "!".
//   * B: a roll the way you walk (standing still: the way you face). A quick burst, then a cooldown. Walls and people
//     stop it, a snowball still hits you, and it drops a charge (start_roll(), roll_on()). Only you roll.
//   * After a hit you sit in the snow for a moment, then blink: you can't be hit while blinking, and you can't
//     throw either (a press then, still held, starts the wind-up once the blink is over).
//   * You're marked with a ring under your feet and an arrow over your head (team A's 16x16 minis).
//   * CPUs play by the same rules as you: they press the same (virtual) buttons through the same code, but they
//     never roll and their quick throw is slower than yours (a longer wind-up, slowed down by it, and a slower
//     snowball: CPU_WINDUP, CPU_QUICK_SPEED), so you can see it coming and dodge. They only know where someone is if
//     they can see them (no wall in between) or saw them a moment ago. They walk round walls and round each other (a
//     path on an 8 px grid, pulled into a few straight legs: they walk like you, never zigzag), line up, lead a
//     steady walker's shots (and aim at where a zigzagger hangs about), sidestep throws they see coming, hide behind
//     walls and come at you from the side. Only a few go after you at once (max_on_you). In Battle Royale, if you
//     stop throwing for a while they go and look where they last saw you, so hiding all round doesn't win. LEVELS
//     has the numbers per level.
//
// Modes (sb::mode_menu):
//   * Battle Royale (ornaments): you + 5 of the family, 3 lives each, last one standing wins. A win on Easy /
//     Medium / Hard = Bronze / Silver / Gold.
//   * Endless: you have 3 lives; everyone else is after you, 1 hit knocks them out and someone new walks in.
//     Score = your hits. It starts with 2 of them and more join (up to 5) as your score goes up, and they get
//     better bit by bit (ENDLESS_RAMP, not LEVELS). They hardly dodge. Broken walls are rebuilt after a while.
//     Hidden until the Gold (decision 0104).
//     Everyone has their own way to move, always the same, like Pac-Man's ghosts (decision 0114, move_type): CHASER
//     (Cheng, Alyssa), AMBUSHER (Lillian, Charly, Bo), FLANKER (Adam, Ella), SHY (Billy, Cherry, Aiden). Who walks
//     in is a mix (newcomer()), and every so often they all back off to their corners (update_breather()). See
//     decide_endless(), plan_approach() and act_endless(); Battle Royale uses decide().
//     The heart (decision 0110): your hits while you're missing a heart count, and at HEART_HITS one appears far
//     from you, with a big countdown (HEART_FRAMES). Walk over it to get one heart back. See update_heart().
// (Team 3v3 is gone since decision 0104.)
//
// Records (decisions 0013 and 0017-record-slots.md): Battle Royale counts each person's wins per level (sb::record_win,
// win tally SNOWBALL_ROYALE), and slot SNOWBALL_FIRST + level holds the most wins there and who has them;
// Endless best score in SNOWBALL_ENDLESS. Art: tools/art/make_snowball.py -> graphics/snowball/ (arena, walls, snowballs, HUD).
//
// Dev ROM: the variant "Snowball arena" (sb_variants.h) pins one arena instead of a random one.
// Test builds (dev ROM): ./build.sh dev -u "-DSBT_CORE_GAME=6 -DSBT_SNOW_BOT=<1..3 a level, 4 all three>"
// plays rounds with a bot as you, forever, and logs every round ("Snowball autopilot ...") with running totals and
// how often the CPUs turned. -DSBT_SNOW_BOT_MODE=<0 Battle Royale, 1 Endless> and
// -DSBT_SNOW_BOT_STYLE=<0 decent player, 1 camper (stands still, never throws), 2 button masher, 3 strong player,
// 4 expert, 5 walker (never throws, can't be hurt: to watch the others), 6 the same but stays in one place> pick
// the mode and the bot (on a new save, press A through the how-to pages first). -DSBT_SNOW_HITLOG logs every
// hit on you (who, how far, what you were doing). -DSBT_SNOW_HEART=<hits> brings Endless's heart early (you start
// with 2 hearts; 0: at once; -1: no heart ever, and you start with 3). The decent and strong bots go and get it.
// -DSBT_SNOW_HITS=<n>: Endless starts as tough as after n hits. Endless rounds also log "Snowball stats" (people,
// your aimed throws and how many were dodged: "free" = at someone not winding up, hearts), and every 20 s of play
// "Snowball cpu" (the frame's CPU time).
// -DSBT_SNOW_TRACK logs every CPU (and you: "YOU") every frame
// ("TRK frame index x*4 y*4 facing walking charge stun source plan out type who"; source: see _src, type: move_type) for measuring jitter and overlaps.
// Dev checks: "CHECK WARN snowball jitter ..." when a CPU turns 5 times within 1 second, stops included (Adam
// saw them flip left / up / left / up; they must walk like you), "CHECK WARN snowball long round ..." every 10 s
// once a round passes 2 minutes (with what everyone left is doing), "CHECK FAIL snowball arena ..." for a
// blocked start or a part of an arena nobody can reach.
// Roll test (dev ROM): ./build.sh dev -u "-DSBT_CORE_GAME=6 -DSBT_SNOW_ROLL_AUDIT", harness --shot-on-log "waitlog
// snowball roll audit done 90000": rolls from all over every arena (roll_audit(): CHECK FAIL if one ever goes into or
// through a wall or a person), then acts out your moves one by one with a "MOVE" line a frame and SHOT snow_<move>_<nn>.
// Wall test (dev ROM): ./build.sh dev -u "-DSBT_CORE_GAME=6 -DSBT_SNOW_WALL_AUDIT", harness "waitlog snowball wall
// audit done 40000": throws ~58 000 snowballs (your quick throw, the CPUs' and a fully charged one) at a wall block
// before the game starts (wall_audit()) and logs a "WALLAUDIT" line per throw type x direction x distance; "CHECK FAIL snowball wall_audit" if one touched the
// block on screen and left it whole.
#include "bn_bg_palettes.h"
#include "bn_color.h"
#include "bn_core.h"
#include "bn_fixed.h"
#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_optional.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_item.h"
#include "bn_sprite_palette_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_sprite_tiles_ptr.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_vector.h"

#include "bn_music_items.h"
#include "bn_regular_bg_items_snowball_arena.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_snowball_ball.h"
#include "bn_sprite_items_snowball_charge.h"
#include "bn_sprite_items_snowball_count.h"
#include "bn_sprite_items_snowball_heart.h"
#include "bn_sprite_items_snowball_icons.h"
#include "bn_sprite_items_snowball_splat.h"
#include "bn_sprite_items_snowball_wall.h"

#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_characters_mini.h"
#include "sb_controls.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_scores.h"
#include "sb_text.h"
#include "sb_ui.h"
#include "sb_variants.h"

namespace
{
    // ============================================================================ tuning
    constexpr int LIVES = 3;
    constexpr int MAX_FIGHTERS = 6;             // Battle Royale: you + 5. Team: 3 + 3. Endless: you + up to 5.
    constexpr bn::fixed WALK_SPEED = 1.25;      // px per frame
    constexpr bn::fixed CHARGE_WALK_SPEED = 0.6;    // while charging (you still turn the way you walk)

    // Throwing: tap A for the quick throw, hold it to charge (decision 0110). A CPU's quick throw is slower than
    // yours, so you can see it and dodge; charged throws are the same for everyone.
    constexpr int QUICK_WINDUP = 4;             // your tap: at least this many frames from pressing A to the throw
    constexpr int TAP_MAX = 12;                 // A held up to this long = the quick throw (and you don't slow down)
    constexpr bn::fixed QUICK_SPEED = 2.7;      // px per frame
    constexpr int CPU_WINDUP = 16;              // a CPU's quick throw: the tell (it walks slowly all through it)
    constexpr int CPU_TAP_MAX = 19;             // a CPU's wind-up up to this long = its quick throw
    constexpr bn::fixed CPU_QUICK_SPEED = 1.9;
    constexpr int CHARGE_FULL = 42;             // A held this long = the longest, fastest throw
    constexpr int COOLDOWN = 26;                // frames after a throw before the next wind-up can start
    constexpr bn::fixed SHORT_SPEED = 2.2;      // a charged throw: from this (hardly charged) to LONG_SPEED
    constexpr bn::fixed LONG_SPEED = 3.4;
    constexpr int SHORT_RANGE = 64;             // px a snowball flies before it lands
    constexpr int LONG_RANGE = 180;
    constexpr int THROW_POSE = 8;               // frames of the follow-through pose

    // Your roll (B, decision 0110): px per frame, fast first. It goes 1 px at a time, so it can't skip over anything.
    constexpr int ROLL_STEPS[] = { 4, 4, 4, 4, 4, 3, 3, 3, 3, 3, 3, 2, 2, 2 };     // 44 px in 14 frames
    constexpr int ROLL_FRAMES = int(sizeof(ROLL_STEPS) / sizeof(int));
    constexpr int ROLL_PX = [] { int px = 0; for(int s : ROLL_STEPS) { px += s; } return px; }();
    static_assert(ROLL_PX == 44);
    constexpr int ROLL_COOLDOWN = 45;           // frames after a roll before the next one
    constexpr int ROLL_BUFFER = 8;              // B pressed this many frames too early still rolls
    constexpr int APART_X = 10, APART_Y = 8;    // two people whose feet are nearer than this (both ways) overlap

    // Getting hit.
    constexpr int HIT_INVULN = 120;             // frames of blinking (can't be hit again)
    constexpr int HIT_STUN = 18;                // frames with a face full of snow (can't move or throw)
    constexpr int HIT_FLASH = 6;                // frames the sprite flashes white
    constexpr int KNOCKBACK = 6;                // px pushed the way the snowball flew
    constexpr int OUT_SHOW = 70;                // frames someone who's out lies in the snow (blinking) before leaving

    constexpr int WALL_HP = 2;                  // hits a wall block takes before it crumbles (Adam, 2026-12-05: 2)
    constexpr int SUDDEN_DEATH = 2 * 60 * 60;   // Battle Royale / Team: after 2 minutes every wall falls

    // Endless.
    constexpr int ENDLESS_ENTRY_SAFE = 50;      // frames someone walking in blinks (can't be hit)
    constexpr int ENDLESS_RESPAWN = 80;         // frames between two people walking in
    constexpr int WALL_REGROW = 20 * 60;        // frames before a broken wall is built again
    constexpr int ENDLESS_THREE = 8, ENDLESS_FOUR = 18, ENDLESS_FIVE = 30;     // hits: 3, 4, 5 of them after you

#ifdef SBT_SNOW_HITS
    constexpr int ENDLESS_START = SBT_SNOW_HITS;    // (test) Endless starts as tough as after this many hits
#else
    constexpr int ENDLESS_START = 0;
#endif

    // Endless's heart (decision 0110).
#ifdef SBT_SNOW_HEART
    constexpr int HEART_HITS = SBT_SNOW_HEART < 0 ? 1 << 20 : SBT_SNOW_HEART;
#else
    constexpr int HEART_HITS = 15;              // hits you land while missing a heart before one appears
#endif
    constexpr int HEART_FRAMES = 10 * 60;       // how long it stays
    constexpr int HEART_HURRY = 3 * 60;         // the end: the number is red, the heart blinks, a tick a second
    constexpr int HEART_CHOICES = 32;           // it goes to one of this many open cells, the farthest walk from you
    constexpr int HEART_FAR = 100;              // ... and at least this far (px) with no walls too: no breaking through
    constexpr int HEART_W = 11, HEART_H = 9;    // your feet this near (px) take it
    constexpr int HEART_TOP = -32, HEART_BOTTOM = 66;   // its feet stay between these (room for the number on top)
    constexpr int HEART_SIDE = 100;             // ... and this near the middle (not squeezed against the side)

    constexpr int READY_FRAMES = 70;            // "Ready..." before the fight
    constexpr int OVER_FRAMES = 100;            // the last moment plays out before the result box (Start skips it)

    // How the CPUs play, per level. No cheating: they only see who isn't behind a wall (and remember where they
    // last saw someone for `memory` frames), and they throw with the same button as you (same charge and cooldown;
    // their quick throw is slower than yours: CPU_WINDUP, CPU_QUICK_SPEED).
    struct cpu_def
    {
        const char* name;
        int reaction;           // frames before acting on something new (a new target, being lined up)
        int slop;               // px off the line they accept before throwing (bigger = sooner; over BODY_H misses)
        int dodge_percent;      // chance to sidestep a snowball flying at them
        int sidestep_percent;   // chance to step out of the line of someone winding up at them
        int throw_gap;          // extra frames between their throws, on top of the cooldown
        int lead_percent;       // how much of a walking target's movement they aim ahead for (0..100)
        int cover_percent;      // chance to go behind a wall after a throw (else they find a new spot)
        int charge_percent;     // chance to charge a long, fast throw (harder to dodge) when the distance allows
        bool flank;             // pick a spot the target isn't facing (it can't throw back at once)
        int player_bias;        // px closer you count as when they pick someone (how much they pick on you)
        int memory;             // frames a sighting counts as fresh (they chase it before anyone else)
        int max_on_you;         // CPUs that go after you at the same time, at most (the others pick someone else)
        int patience;           // Battle Royale: frames you can go without throwing before they come looking for you
    };

    // Tuned against the autopilot so each level is as tough as in v0.7, before you could roll (the numbers are in
    // decision 0110). Throwing from up to 5 px off the line still hits (BODY_H), and sooner than lining up exactly.
    constexpr cpu_def LEVELS[3] = {
        //  name      react slop dodge side gap  lead cover charge flank  bias memory on_you patience
        { "Easy",     22,   5,   55,   40,  95,  60,  40,   15,    false, 30,  240,   2,     480 },
        { "Medium",   15,   5,   65,   55,  75,  90,  55,   20,    true,  40,  360,   2,     300 },
        { "Hard",     7,    5,   75,   65,  40,  100, 80,   10,    true,  50,  420,   2,     240 },
    };
    constexpr int LEVEL_COUNT = 3;

    // Endless (decision 0114): how they play at a number of hits, blended in between, so it gets tougher bit by bit.
    // They hardly dodge: they're all after you, that's the difficulty. It goes on rising to the last row.
    struct endless_def
    {
        int hits;               // your score
        int reaction, dodge_percent, sidestep_percent, throw_gap, lead_percent, charge_percent;    // see cpu_def
        int aim;                // frames it stands in line with you, facing you, before it winds up
        int volley;             // frames after one of them starts a throw before another one may
        int breather_every;     // frames between two breathers (everybody backs off to their corner)
        int breather;           // how long one lasts, the walk to the corner included
    };

    constexpr endless_def ENDLESS_RAMP[] = {
        // hits react dodge side gap  lead charge aim  volley every     breather
        { 0,   26,   14,   6,   130, 40,  10,    30,  70,     20 * 60,  4 * 60 },
        { 20,  18,   22,   10,  90,  70,  15,    16,  45,     22 * 60,  4 * 60 },
        { 40,  9,    30,   14,  50,  100, 15,    5,   18,     26 * 60,  3 * 60 },
        { 80,  4,    36,   18,  20,  100, 25,    0,   0,      45 * 60,  2 * 60 },
    };
    constexpr int ENDLESS_ROWS = int(sizeof(ENDLESS_RAMP) / sizeof(ENDLESS_RAMP[0]));

    // How each person moves in Endless, always the same, like Pac-Man's ghosts (decision 0114).
    enum class move_type
    {
        CHASER,         // comes straight at you
        AMBUSHER,       // goes where you're heading and waits there, in line
        FLANKER,        // comes round to the far side of you, opposite the others
        SHY,            // comes near, throws or gets scared, runs to its corner, tries again
    };
    constexpr int MOVE_TYPES = 4;

    constexpr move_type move_type_of(int who)
    {
        return who == sb::chr::CHENG || who == sb::chr::ALYSSA ? move_type::CHASER :
               who == sb::chr::LILLIAN || who == sb::chr::CHARLY || who == sb::chr::BO ? move_type::AMBUSHER :
               who == sb::chr::ADAM || who == sb::chr::ELLA ? move_type::FLANKER : move_type::SHY;
    }

    constexpr int TYPE_RANGE[MOVE_TYPES] = { 36, 48, 44, 68 };      // px from you (or your way) they like to throw from
    constexpr int CHASE_GAP = 32;               // frames they keep to a plan while you walk about (no stop and go)
    constexpr int SIGHTING = 180;               // frames a sighting is good for (older: they go and look there)
    constexpr int CHASE_NEAR = 44;              // px: a chaser walks straight at you until it's this near
    constexpr int AMBUSH_AHEAD = 56;            // px ahead of you an ambusher counts on you going
    constexpr int AMBUSH_WAIT = 100;            // frames it waits there before it thinks again
    constexpr int FLANK_X = 76, FLANK_Y = 48;   // how wide of you a flanker walks round
    constexpr int SHY_NEAR = 48;                // px: too close for the shy ones
    constexpr int SHY_REST = 50;                // frames they get their breath back in their corner
    constexpr int SHY_RUN = 5 * 60;             // frames running off and resting take at most
    constexpr int PATIENCE = 8 * 60;            // frames without a throw before anyone just comes straight at you
    constexpr int CLOSE = 20;                   // px: right next to you anyone throws
    constexpr int CORNER_FIGHT = 56;            // px: come this near someone who backed off and they throw back

#ifdef SBT_SNOW_BOT
    #ifndef SBT_SNOW_BOT_STYLE
        #define SBT_SNOW_BOT_STYLE 0
    #endif
    #ifndef SBT_SNOW_BOT_MODE
        #define SBT_SNOW_BOT_MODE 0
    #endif
    // The bot that plays you in autopilot test builds. 0: a decent player (quick, accurate, dodges about half);
    // 3: a strong one. 4: an expert (it sees every snowball; 0 and 3 miss many of them, as they always did).
    // 1, 2 and 5: see bot_pad().
    constexpr cpu_def AUTOPILOT_SKILL = { "Bot", 14, 3, 55, 50, 40, 80, 40, 30, true, 0, 300, 9, 0 };
    constexpr cpu_def STRONG_SKILL = { "Strong", 10, 2, 75, 75, 25, 100, 45, 40, true, 0, 420, 9, 0 };
    constexpr cpu_def EXPERT_SKILL = { "Expert", 8, 2, 90, 80, 10, 100, 45, 40, true, 0, 420, 9, 0 };
#endif

#ifdef SB_DEV
    #define SNOWBALL_SRC(n) (_src = (n))
#else
    #define SNOWBALL_SRC(n) ((void) 0)
#endif

#ifdef SB_DEV
    // Dev ROM: a CPU that turns (changes the way it faces) JITTER_TURNS times within one second is jittering (Adam
    // saw them flip left / up / left / up; he wants no flips faster than a few a second). Standing still between
    // the turns doesn't hide it: the second counts from the first of the turns. Logs a CHECK WARN.
    constexpr int JITTER_TURNS = 5;
    constexpr int JITTER_WINDOW = 60;
#endif

    constexpr int DODGE_SEE = 72;               // px: how near a snowball must be before a CPU reacts to it
    constexpr int DODGE_FRAMES = 14;            // frames of sidestep (1.25 px each: out of a snowball's way)
    constexpr int DODGE_SETTLE = 9;             // frames it stands after one (not turning straight back: no jitter)

    // ============================================================================ arenas
    // Butano coordinates: (0, 0) is the middle of the screen. People and walls are placed by their feet / base.
    constexpr int FIELD_LEFT = -112, FIELD_RIGHT = 112, FIELD_TOP = -52, FIELD_BOTTOM = 72;
    constexpr int FOOT_W = 5, FOOT_H = 3;       // half size of a person's footprint (what bumps into walls)
    constexpr int WALL_W = 8, WALL_H = 5;       // half size of a wall block's footprint (16x10)
    constexpr int BODY_W = 6, BODY_H = 5;       // a snowball this near someone's feet (on the ground plane) hits
    // A snowball whose shadow is this near a wall block's middle row (above or below it) is level with the block:
    // nobody can stand there in line with it (blocked() keeps feet FOOT_H + WALL_H away). Drawn touching the block
    // there, it hits it; further out it flies past in front of it or behind it, where people stand.
    constexpr int WALL_LEVEL = FOOT_H + WALL_H - 1;
    constexpr int BALL_HALF_W = 3;              // a snowball drawn this far past a block's side still touches it
    constexpr int BALL_HEIGHT = 10;             // px a snowball flies above its shadow
    constexpr int BALL_DROP = 30;               // px before it lands where it sinks to the snow

    struct point
    {
        int x, y;
    };

    // Each arena: wall blocks (16x10 footprints, centres; blocks that touch make longer walls and corners) and
    // starting spots. spawns[0] is yours (Battle Royale and Endless), 1..7 the others' (Battle Royale picks 5 at
    // random; Endless walks people in at the one farthest from you). Nobody starts in line with you with nothing in between.
    // Every gap is at least 16 px, so everyone fits through, and every open spot can be reached (checked in
    // the dev ROM at the start of a round: "CHECK FAIL snowball arena ...").
    constexpr point FORT_WALLS[] = {
        // the middle: a plus
        { -16, 10 }, { 0, 10 }, { 16, 10 }, { 0, 0 }, { 0, 20 },
        // four corner L's
        { -72, -28 }, { -56, -28 }, { -72, -18 },
        { 72, -28 }, { 56, -28 }, { 72, -18 },
        { -72, 48 }, { -56, 48 }, { -72, 38 },
        { 72, 48 }, { 56, 48 }, { 72, 38 },
        // the sides, and cover in front of the top and bottom starting spots
        { -104, 10 }, { 104, 10 }, { 0, -36 }, { 0, 56 },
    };
    // Two long walls across with two gaps each: fights across the lanes, and through the gaps.
    constexpr point LANES_WALLS[] = {
        { -96, -16 }, { -80, -16 }, { -64, -16 }, { -16, -16 }, { 0, -16 }, { 16, -16 }, { 64, -16 }, { 80, -16 },
        { 96, -16 },
        { -48, 30 }, { -32, 30 }, { 32, 30 }, { 48, 30 },
        { -96, 50 }, { 96, 50 }, { 0, 52 }, { -40, -40 }, { 40, -40 }, { 0, 8 },
    };
    // A walled yard in the middle with a gap in each side and a block inside, and pillars round it.
    constexpr point YARD_WALLS[] = {
        { -40, -12 }, { -24, -12 }, { 24, -12 }, { 40, -12 },
        { -40, 34 }, { -24, 34 }, { 24, 34 }, { 40, 34 },
        { -40, -2 }, { -40, 24 }, { 40, -2 }, { 40, 24 },
        { 0, 11 },
        { -88, -30 }, { 88, -30 }, { -88, 52 }, { 88, 52 }, { 0, -38 }, { 0, 58 }, { -104, 11 }, { 104, 11 },
    };

    // A keep in your corner (2 doors, a block inside) against open snow with a little cover: hold it or leave it.
    constexpr point KEEP_WALLS[] = {
        { -104, 12 }, { -88, 12 }, { -48, 12 }, { -32, 12 }, { -32, 22 }, { -32, 57 }, { -32, 67 }, { -64, 42 },
        { -72, -24 }, { -56, -24 }, { -8, -20 }, { 16, 36 }, { 16, 46 }, { 40, -8 }, { 56, -8 }, { 64, 51 },
        { 104, 16 }, { 88, -31 }, { 8, -47 },
    };
    // Two staircases of blocks downhill with an alley between them, a gap in each (not opposite each other):
    // you never see far, fights start round corners. The steps sit at x = 4 + a multiple of 8, so that the walking
    // grid has an open cell next to every spot in their corners (else the CPUs can't find a way to someone there).
    constexpr point SLOPE_WALLS[] = {
        { -20, -30 }, { -4, -20 }, { 12, -10 }, { 60, 20 }, { 76, 30 },
        { -100, -30 }, { -84, -20 }, { -68, -10 }, { -20, 20 }, { -4, 30 }, { 12, 40 }, { 28, 50 },
        { 48, -31 }, { 64, -31 }, { 104, -4 }, { -104, 30 }, { -88, 30 }, { -40, 67 }, { -60, -47 }, { 104, 51 },
    };
    // A big room and a small one (yours) with two doors between them.
    constexpr point ROOMS_WALLS[] = {
        { 40, -47 }, { 40, -37 }, { 40, -27 }, { 40, 3 }, { 40, 13 }, { 40, 23 }, { 40, 57 }, { 40, 67 },
        { 80, -18 }, { 88, 38 }, { 104, 38 },
        { -72, -16 }, { -56, -16 }, { -72, -6 }, { -16, -31 }, { 0, 16 }, { 0, 26 }, { -40, 48 }, { -56, 48 },
        { -104, 30 },
    };

    struct arena_def
    {
        const char* name;
        const point* walls;
        int wall_count;
        point spawns[8];
    };

    constexpr arena_def ARENAS[] = {
        { "Fort", FORT_WALLS, int(sizeof(FORT_WALLS) / sizeof(point)),
          { { 0, 68 }, { -104, -46 }, { 0, -46 }, { 104, -46 }, { -104, -8 }, { 104, -8 }, { -104, 50 }, { 104, 50 } } },
        { "Lanes", LANES_WALLS, int(sizeof(LANES_WALLS) / sizeof(point)),
          { { 0, 68 }, { -104, -46 }, { 0, -46 }, { 104, -46 }, { -104, 12 }, { 104, 12 }, { -104, 68 }, { 104, 68 } } },
        { "Yard", YARD_WALLS, int(sizeof(YARD_WALLS) / sizeof(point)),
          { { 0, 68 }, { -104, -46 }, { 0, -46 }, { 104, -46 }, { -72, 11 }, { 72, 11 }, { -104, 68 }, { 104, 68 } } },
        { "Keep", KEEP_WALLS, int(sizeof(KEEP_WALLS) / sizeof(point)),
          { { -92, 60 }, { -104, -46 }, { -24, -46 }, { 52, -46 }, { 104, -46 }, { 104, -8 }, { 104, 44 }, { 36, 68 } } },
        { "Slope", SLOPE_WALLS, int(sizeof(SLOPE_WALLS) / sizeof(point)),
          { { -104, 64 }, { -40, -46 }, { 32, -46 }, { 104, -46 }, { 104, 20 }, { 64, 64 }, { -104, 4 }, { 20, 16 } } },
        { "Rooms", ROOMS_WALLS, int(sizeof(ROOMS_WALLS) / sizeof(point)),
          { { 76, 66 }, { -104, -46 }, { -40, -46 }, { 16, -46 }, { 104, -46 }, { 104, 8 }, { -104, 64 }, { 16, 66 } } },
    };
    constexpr int ARENA_COUNT = int(sizeof(ARENAS) / sizeof(ARENAS[0]));
    constexpr int MAX_WALLS = 21;
    static_assert(ARENAS[0].wall_count <= MAX_WALLS && ARENAS[1].wall_count <= MAX_WALLS &&
                  ARENAS[2].wall_count <= MAX_WALLS && ARENAS[3].wall_count <= MAX_WALLS &&
                  ARENAS[4].wall_count <= MAX_WALLS && ARENAS[5].wall_count <= MAX_WALLS);
    static_assert(ARENA_COUNT == 6 && sb::variant_option_count(sb::variant_id::SNOWBALL_ARENA) == ARENA_COUNT + 1);

    // The walking grid the CPUs plan their paths on: 8x8 px cells over the field. A cell is open if a person
    // can stand with their feet in its middle.
    constexpr int CELL = 8;
    constexpr int NAV_W = (FIELD_RIGHT - FIELD_LEFT) / CELL;        // 28
    constexpr int NAV_H = (FIELD_BOTTOM - FIELD_TOP + CELL - 1) / CELL;   // 16
    constexpr int NAV_CELLS = NAV_W * NAV_H;
    constexpr int CORNERS = 10;                 // corners a CPU keeps of its path (it plans again after them)
    constexpr int PULL_AHEAD = 28;              // cells looked ahead for a straighter leg (the CPU budget)
    constexpr int ENDLESS_PULL = 12;            // ... in Endless (everybody comes at once)
    constexpr int PATHS_PER_FRAME = 1;          // path searches per frame at most (the CPU budget)
    constexpr int LEG_SLACK = 4;                // px off a corner across the leg that's close enough (no tiny legs)

    // CPUs walk like you: in straight legs, not zigzags. A step they start goes on for at least MIN_STEP frames
    // (unless they stop: there, or blocked), and they don't turn again within TURN_HOLD frames of a turn
    // (REVERSE_HOLD to turn right round); asked to, they stand still a moment instead. That caps a CPU at about
    // 3 turns a second even when its plans change every frame (Adam: no flipping left / up / left / up). The
    // brain itself keeps to its plans (slides, legs) so these limits rarely bite. Dodges turn at once.
    constexpr int MIN_STEP = 6;
    constexpr int PRECISE_STEP = 8;             // px: a step this short onto a spot or a line is exact (no MIN_STEP)
    constexpr int TURN_HOLD = 18;
    constexpr int REVERSE_HOLD = 24;
    constexpr int SLIDE_REST = 40;              // frames before a CPU steps back the other way across a line
    constexpr int REPLAN_MOVE = 24;             // px the target must move before a CPU picks a new throwing spot
    constexpr int REPLAN_GAP = 40;              // ... or this many frames and half that

    // Column and row of each grid cell (the path search runs every frame: no divisions, the GBA has no divider).
    struct cell_table
    {
        unsigned char column[NAV_CELLS];
        unsigned char row[NAV_CELLS];

        constexpr cell_table() :
            column(),
            row()
        {
            for(int c = 0; c < NAV_CELLS; ++c)
            {
                column[c] = (unsigned char) (c % NAV_W);
                row[c] = (unsigned char) (c / NAV_W);
            }
        }
    };

    constexpr cell_table CELLS;

    // In EWRAM: IWRAM is shared with the stack of every game, and these 3.5 KB there left Jingle Flap without
    // enough stack (it hung on its first screen in the dev tour).
    BN_DATA_EWRAM_BSS unsigned short g_bfs_mark[NAV_CELLS];
    BN_DATA_EWRAM_BSS unsigned char g_bfs_from[NAV_CELLS];
    BN_DATA_EWRAM_BSS unsigned short g_bfs_queue[NAV_CELLS];
    BN_DATA_EWRAM_BSS unsigned char g_people_cells[NAV_CELLS];
    unsigned short g_bfs_generation = 0;

    // The middle of a cell, kept inside the field at the edges (else the edge rows and columns, where people
    // start and stand, would count as walls and nobody could plan a way to someone standing there).
    constexpr int cell_center_x(int column)
    {
        return bn::clamp(FIELD_LEFT + CELL / 2 + column * CELL, FIELD_LEFT + FOOT_W, FIELD_RIGHT - FOOT_W);
    }

    constexpr int cell_center_y(int row)
    {
        return bn::clamp(FIELD_TOP + CELL / 2 + row * CELL, FIELD_TOP + FOOT_H, FIELD_BOTTOM - FOOT_H);
    }

    int cell_at(int x, int y)
    {
        int column = bn::clamp((x - FIELD_LEFT) / CELL, 0, NAV_W - 1);
        int row = bn::clamp((y - FIELD_TOP) / CELL, 0, NAV_H - 1);
        return row * NAV_W + column;
    }

    constexpr int BALLS = 12;
    constexpr int SPLATS = 6;

    // Sprites: BG priority 2 (the arena is 3, HUD sprites 1, text and boxes 0). Few z values (Butano has 16 sort
    // layers): the ground (rings, shadows, rubble), the depth layer (people, walls and snowballs, sorted by their
    // feet every frame with put_above()), things in the air, and the arrow.
    constexpr int Z_GROUND = 3;
    constexpr int Z_DEPTH = 2;
    constexpr int Z_AIR = 1;
    constexpr int Z_MARK = 0;

    enum facing_dir { F_DOWN, F_UP, F_LEFT, F_RIGHT };
    constexpr int DIR_X[4] = { 0, 0, -1, 1 };
    constexpr int DIR_Y[4] = { 1, -1, 0, 0 };

    enum game_mode_id { MODE_ROYALE, MODE_ENDLESS };

    constexpr int SNOWBALL_RECORD_SLOT = sb::record_slot::SNOWBALL_FIRST;

    int sign(int v)
    {
        return v > 0 ? 1 : v < 0 ? -1 : 0;
    }

    // ============================================================================ data
    // The buttons someone presses this frame: you (the keypad) or a CPU (its brain). Same code moves both.
    struct pad
    {
        int dx = 0, dy = 0;     // -1, 0, 1: only one of them is set (4-way movement)
        bool a = false;         // A held: winding up (let go to throw: the longer, the farther and faster)
        bool b = false;         // B held: pressing it rolls (only you: a CPU's brain never sets it)
    };

    enum class plan
    {
        NONE,       // think again
        ATTACK,     // walk to a spot in line with the target, then throw
        COVER,      // stay behind a wall for a while (after a throw)
        HUNT,       // walk to where an enemy was last seen
        PATROL,     // nobody known: walk somewhere to look
        RETREAT,    // Endless: off to its own corner (a breather, or a shy one that got scared)
    };

    // A CPU's plan.
    struct brain
    {
        plan state = plan::NONE;
        int target = -1;        // who it's after (fighter index), -1 = nobody
        int think = 0;          // frames until it looks around again
        int react = 0;          // frames before it may start a throw
        bool lined_up = false;
        int hold = 0;           // the current wind-up: release A after this many frames
        int gap = 0;            // frames before it may start another throw
        int plan_timer = 0;     // frames left in the current plan (cover: how long to stay)
        bool threw = false;     // just threw: cover or a new spot next
        int goal_x = 0, goal_y = 0;
        int planned_x = 0, planned_y = 0;       // where the target was when the spot was picked
        short corner_x[CORNERS] = {}, corner_y[CORNERS] = {};    // the path: straight legs from corner to corner
        int path_len = 0, path_pos = 0;
        bool path_whole = false;    // the last corner is the goal (else it plans the rest of the way there)
        bool need_path = false;
        bool through = false;       // (Endless) no way round the others: the next search goes through them
        int plan_frame = -999;      // when it last picked a spot to throw from
        int aim_axis = -1;          // the line it's lining up on: -1 none, 0 left / right, 1 up / down
        int slide = 0;              // frames left of a step sideways into the throwing line (committed)
        int slide_to = 0;           // the x (aim_axis 1) or y (aim_axis 0) it steps to
        int slide_dir = 0;          // the way its last slide went (-1 / 1 along aim_axis) and when it started:
        int slide_frame = -999;     // it doesn't step straight back across the line (the target zigzags)
        int face_frame = -999;      // when it last turned (it doesn't turn again at once: no jitter)
        bool precise = false;       // this frame's move is a last little step (onto a spot or a line): exact
        bool step_precise = false;  // ... and the step it's taking started as one (it isn't stretched to MIN_STEP)
        bool arrived = false;       // got to its spot and still has no shot: pick another
        int settle = 0;         // frames left standing after a sidestep (DODGE_SETTLE)
        int dodge_wait = 0, dodge = 0, dodge_dx = 0, dodge_dy = 0;
        int seen_ball = -1;     // the last snowball it decided about (one dodge roll per snowball)
        int seen_windup = -1;   // the last wind-up it decided about (one sidestep roll per throw)
        int seen_frame[MAX_FIGHTERS] = {};      // when it last saw each person (0 = never)
        int seen_x[MAX_FIGHTERS] = {};
        int seen_y[MAX_FIGHTERS] = {};
        int still = 0;          // frames it wanted to move but didn't
        int detour = 0, detour_dx = 0, detour_dy = 0;
        // Endless (decision 0114):
        move_type type = move_type::CHASER;
        int corner = 0;         // its own corner: bit 0 right, bit 1 bottom
        int patience = PATIENCE;    // frames left before it comes straight at you, whatever its type
        int waited = 0;         // (ambusher) frames it has been waiting in its spot
        bool round = false;     // (flanker) on its way round you, not there yet
        int away_x = 0, away_y = 0;     // (flanker) the way from you to its side
        int side = -1;          // the side of you its throwing spot is on (a facing), -1 = none
        int seen_dir = F_UP;    // the way you faced when it last saw you
        bool trailed = false;   // it has looked further along that way too
#ifdef SBT_SNOW_BOT
        int dodged = -1;        // (test) when it last sidestepped
#endif
    };

    struct fighter
    {
        bn::optional<bn::sprite_ptr> body;
        bn::optional<bn::sprite_ptr> held;      // the snowball over the head while charging a long throw
        bool active = false;    // in the arena (Endless: an empty place waits for someone to walk in)
        int who = 0;
        bool cpu = true;
        int team = 0;           // Battle Royale: everyone on their own; Endless: you 0, them 1
        bn::fixed x = 0, y = 0; // feet
        bn::fixed vx = 0, vy = 0;       // smoothed speed, for CPUs that lead their shots
        bn::fixed mx = 0, my = 0;       // where they've been hanging about (a slow average of the feet)
        int facing = F_UP;
        int lives = LIVES;
        int invuln = 0, stun = 0, cooldown = 0, pose = 0, flash = 0;
        int charge = -1;        // frames into this wind-up, -1 = not winding up
        bool a_was = false;     // A was held last frame
        bool a_fresh = false;   // A was pressed and is still held, not used for a throw yet
        bool b_was = false;     // B was held last frame
        int roll = 0;           // (you) frames left of this roll; it goes the way you face
        int roll_wait = 0;      // frames before you can roll again
        int roll_press = 0;     // frames a press of B still counts for
        bool horizontal_last = false;   // (you) the last direction pressed was Left/Right
        bool out = false;
        bool out_now = false;   // went out this frame (places are given at the end of the frame)
        bool cheer = false;     // won: cheers when the round is over
        int out_timer = 0;
        int place = 0;          // 1 = won, 6 = out first
        int walk = 0;
        int steady = 0;         // frames walking the same way without stopping (CPUs only lead a steady walker)
        int look = -1;          // the frame on show (set_tiles only when it changes)
        bool look_flip = false;
        int hits = 0, throws = 0;
        brain b;
#ifdef SB_DEV
        int move_dir = -1;      // (dev) the way it last walked, and the frames of its last turns (jitter check)
        int turn_at[JITTER_TURNS] = {};
        int turn_count = 0;
#endif
    };

    // Snowballs, splats and the snowball held over the head only have sprites while they're on show (the how-to
    // pages need the room: 128 sprites in all).
    struct ball
    {
        bn::optional<bn::sprite_ptr> sprite;
        bn::optional<bn::sprite_ptr> shadow;
        bool active = false;
        int owner = -1;
        int team = -1;          // the thrower's team: snowballs fly through teammates
        bn::fixed x = 0, y = 0; // the shadow's place (the ground)
        int dir = 0;
        bn::fixed speed = 0;
        bn::fixed travelled = 0;
        int range = 0;
        int height = 0;
#ifdef SBT_SNOW_BOT
        bool hit = false;       // (test) it hit somebody
        bool aimed_free = false;    // (test) ... and that one wasn't winding up, so it could sidestep
        int aimed = 0;          // (test) your throw had this CPU (index) in line, 0 = nobody
#endif
    };

    struct wall
    {
        bn::sprite_ptr sprite;
        int x = 0, y = 0;
        int hp = WALL_HP;
        int down_frames = 0;    // Endless: frames since it crumbled
    };

    struct splat
    {
        bn::optional<bn::sprite_ptr> sprite;
        int timer = 0;
    };

    // A thing in the depth layer, sorted by its feet every frame.
    struct depth_item
    {
        bn::sprite_ptr* sprite;
        int key;
    };

    // Throw strength 0..256 for a wind-up of `charge` frames.
    int throw_power(int charge)
    {
        return bn::clamp((charge - TAP_MAX) * 256 / (CHARGE_FULL - TAP_MAX), 0, 256);
    }

    int throw_range(int power)
    {
        return SHORT_RANGE + (LONG_RANGE - SHORT_RANGE) * power / 256;
    }

    // The wind-up a CPU needs to reach `distance` px (plus a little). (cpu false: the autopilot's bot, which taps A
    // like a person does.)
    int hold_for(int distance, bool cpu)
    {
        int needed = distance + 14;

        if(needed <= SHORT_RANGE)
        {
            return cpu ? CPU_WINDUP : QUICK_WINDUP + 2;
        }

        int power = bn::min(256, (needed - SHORT_RANGE) * 256 / (LONG_RANGE - SHORT_RANGE) + 1);
        int hold = TAP_MAX + (CHARGE_FULL - TAP_MAX) * power / 256 + 1;
        return cpu ? bn::max(hold, CPU_TAP_MAX + 1) : hold;
    }

    // Does a snowball drawn with its centre at screen (bx, by) share a pixel with a wall block whose base is at
    // (wx, wy)? The real sprite shapes: the 8x8 snowball (snowball_ball frame 0, a round ball) and the 16x16 block
    // (snowball_wall frame 0, drawn at (wx, wy - 2) with its corners cut), as make_snowball.py draws them.
    bool ball_overlaps_wall(int bx, int by, int wx, int wy)
    {
        constexpr int BALL_SPAN[8] = { 3, 2, 1, 0, 0, 1, 2, 3 };    // row r: pixels BALL_SPAN[r] .. 7 - BALL_SPAN[r]
        int ball_left = bx - 4, ball_top = by - 4;
        int wall_left = wx - 8, wall_top = wy - 2 - 8;

        if(ball_left > wall_left + 15 || ball_left + 7 < wall_left || ball_top > wall_top + 15 ||
           ball_top + 7 < wall_top)
        {
            return false;
        }

        for(int r = 0; r < 8; ++r)
        {
            int row = ball_top + r - wall_top;

            if(row < 0 || row > 15)
            {
                continue;
            }

            int cut = row == 0 || row == 15 ? 1 : 0;
            int left = bn::max(ball_left + BALL_SPAN[r], wall_left + cut);
            int right = bn::min(ball_left + 7 - BALL_SPAN[r], wall_left + 15 - cut);

            if(left <= right)
            {
                return true;
            }
        }

        return false;
    }

    // "1st", "2nd" ... "6th"
    bn::string<8> place_text(int place)
    {
        bn::string<8> text = sb::to_text(place);
        text.append(place == 1 ? "st" : place == 2 ? "nd" : place == 3 ? "rd" : "th");
        return text;
    }

    // Mini frames: the standing frame for a facing, and the offset of its wind-up / throw frames.
    int mini_axis(int facing)
    {
        return facing == F_DOWN ? 0 : facing == F_UP ? 1 : 2;
    }

    constexpr int MINI_STAND[3] = { sb::MINI_DOWN, sb::MINI_UP, sb::MINI_SIDE };

    // Frame `stage` (0..3) of a roll that way: one whole turn.
    int roll_look(int facing, int stage)
    {
        constexpr int DOWN[4] = { sb::MINI_TUCK_DOWN, sb::MINI_TUCK_OVER, sb::MINI_TUCK_SEAT, sb::MINI_TUCK_DOWN };
        constexpr int UP[4] = { sb::MINI_TUCK_UP, sb::MINI_TUCK_SEAT, sb::MINI_TUCK_OVER, sb::MINI_TUCK_UP };
        return facing == F_DOWN ? DOWN[stage] : facing == F_UP ? UP[stage] : sb::MINI_ROLL + stage;
    }

    class snowball_game
    {
    public:
        snowball_game() :
            _arena(bn::regular_bg_items::snowball_arena.create_bg(0, 0)),
            _ring(sb::mini_ring_sprite().create_sprite(0, 0, sb::MINI_RING)),
            _arrow(sb::mini_arrow_sprite().create_sprite(0, 0, sb::MINI_ARROW)),
            _charge_bar(bn::sprite_items::snowball_charge.create_sprite(0, 0, 0)),
            _people_icon(bn::sprite_items::snowball_icons.create_sprite(96, -73, 2))
        {
            _arena.set_priority(3);
            setup_sprite(_ring, Z_GROUND);
            setup_sprite(_arrow, Z_MARK);
            setup_sprite(_charge_bar, Z_AIR);
            _charge_bar.set_visible(false);

            for(int i = 0; i < MAX_WALLS; ++i)
            {
                wall w { bn::sprite_items::snowball_wall.create_sprite(0, 0, 0) };
                setup_sprite(w.sprite, Z_DEPTH);
                _walls.push_back(bn::move(w));
            }

            for(int i = 0; i < BALLS; ++i)
            {
                _balls.push_back(ball());
            }

            for(int i = 0; i < SPLATS; ++i)
            {
                _splats.push_back(splat());
            }

            for(int i = 0; i < LIVES; ++i)
            {
                _hearts.push_back(bn::sprite_items::snowball_icons.create_sprite(-110 + i * 9, -73, 0));
                _hearts.back().set_bg_priority(1);
            }

            _people_icon.set_bg_priority(1);
            setup_round(MODE_ROYALE, 0);        // everyone in place for the picture behind the intro
            set_hud_visible(false);
            render();
        }

        ~snowball_game()
        {
        }

        // A new round of `mode` at `level` (0..2; Endless has its own ramp): a new cast and arena.
        void reset(int mode, int level)
        {
            setup_round(mode, level);
            _phase = phase::READY;
            _timer = READY_FRAMES;
            show_banner("Ready...", sb::text_color::WHITE, READY_FRAMES);
            render();
        }

        // One frame. Returns false once the round is over and its last moment has played out.
        bool step()
        {
            ++_frame;
            _paths_this_frame = 0;

            if(_phase == phase::READY)
            {
                if(--_timer <= 0)
                {
                    _phase = phase::PLAY;
                    show_banner("Go!", sb::text_color::YELLOW, 40);
                    sb::sfx(bn::sound_items::sfx_go);
                }
            }
            else
            {
                if(_phase == phase::PLAY)
                {
                    ++_play_frames;

                    if(_play_frames == SUDDEN_DEATH && _mode != MODE_ENDLESS)
                    {
                        sudden_death();
                    }

                    if(_mode == MODE_ENDLESS)
                    {
                        endless_update();
                    }

#ifdef SB_DEV
                    for(const fighter& f : _fighters)
                    {
                        _cpu_frames += f.active && f.cpu && ! f.out;
                    }

                    // A round that drags on (everyone left can't get at anyone?): say who's doing what.
                    if(_play_frames > SUDDEN_DEATH && _play_frames % 600 == 0)
                    {
                        SB_WARN("snowball long round ", _play_frames / 60, "s");

                        for(int i = 0; i < _fighters.size(); ++i)
                        {
                            const fighter& f = _fighters[i];

                            if(f.active && ! f.out)
                            {
                                BN_LOG("  fighter ", i, " at ", f.x.round_integer(), " ", f.y.round_integer(), " face ",
                                       f.facing, " plan ", int(f.b.state), " target ", f.b.target, " goal ", f.b.goal_x,
                                       " ", f.b.goal_y, " path ", f.b.path_pos, "/", f.b.path_len, " whole ",
                                       f.b.path_whole, " need ", f.b.need_path, " charge ", f.charge, " gap ", f.b.gap,
                                       " react ", f.b.react, " slide ", f.b.slide);
                            }
                        }
                    }
#endif
                }

                for(int i = 0; i < _fighters.size(); ++i)
                {
                    fighter& f = _fighters[i];

                    if(! f.active)
                    {
                        continue;
                    }

                    pad p;

                    if(_phase == phase::PLAY)
                    {
#ifdef SBT_SNOW_BOT
                        p = f.cpu ? cpu_pad(i) : bot_pad(i);
#else
                        p = f.cpu ? cpu_pad(i) : keypad_pad(f);
#endif
                    }

                    control(i, p);
#ifdef SBT_SNOW_TRACK
                    if(f.cpu && _phase == phase::PLAY)
                    {
                        BN_LOG("TRK ", _frame, " ", i, " ", (f.x * 4).round_integer(), " ", (f.y * 4).round_integer(), " ",
                               f.facing, " ", p.dx != 0 || p.dy != 0, " ", f.charge, " ", f.stun, " ", _src, " ",
                               int(f.b.state), " ", f.out, " ", int(f.b.type), " ", f.who);
                    }
                    else if(i == 0 && _phase == phase::PLAY)
                    {
                        BN_LOG("YOU ", _frame, " ", (f.x * 4).round_integer(), " ", (f.y * 4).round_integer(), " ",
                               f.facing, " charge ", f.charge, " roll ", f.roll, " wait ", f.roll_wait, " stun ", f.stun, " breather ", _breather, " hits ", f.hits);
                    }
#endif
                }

                separate_people();
                update_balls();
                resolve_outs();
                check_round_end();

                if(_phase == phase::OVER && --_timer <= 0)
                {
                    return false;
                }
            }

            update_splats();
            update_banner();
            render();
            return true;
        }

        // "Get ready": nobody can throw yet
        bool ready() const
        {
            return _phase == phase::READY;
        }

        // Start during the last moment of a round goes straight to the result (instead of pausing: quitting
        // there used to lose a win).
        bool over() const
        {
            return _phase == phase::OVER;
        }

        void skip_to_result()
        {
            _timer = bn::min(_timer, 1);
        }

        // Back from the pause menu: the A that picked "Continue" (or the B that closed it) is still held. It
        // mustn't start a throw, and a wind-up from before the pause is dropped.
        void after_pause()
        {
            fighter& you = _fighters[0];
            you.a_was = true;
            you.a_fresh = false;
            you.b_was = true;
            you.roll_press = 0;     // (a roll goes on where it was)
            you.charge = -1;
        }

        void set_hud_visible(bool visible)
        {
            _hud_visible = visible;

            for(bn::sprite_ptr& heart : _hearts)
            {
                heart.set_visible(visible);
            }

            _people_icon.set_visible(visible && _mode == MODE_ROYALE);
            _hud_lives = -1;
            _hud_left = -1;

            if(! visible)
            {
                _left_label.clear();
                _new_best.clear();
                _level_label.clear();
                _banner.clear();
            }
            else
            {
                _level_label.set(0, -73, mode_title(), sb::text_color::WHITE, sb::align::CENTER);
                update_hud();

                if(_banner_timer > 0)
                {
                    _banner.set(0, -30, _banner_text, _banner_color, sb::align::CENTER);
                }
            }
        }

        void clear_hud()
        {
            set_hud_visible(false);
            _banner_timer = 0;
            clear_heart();
        }

        // Hides (or shows again) everything in the arena, for the how-to pages, which draw their own close-up.
        void set_scene_visible(bool visible)
        {
            _scene_hidden = ! visible;

            for(fighter& f : _fighters)
            {
                for(bn::optional<bn::sprite_ptr>* s : { &f.body, &f.held })
                {
                    if(*s)
                    {
                        (*s)->set_visible(false);
                    }
                }

                // The how-to's close-up borrows these palettes: no white hit flash there (render() puts it back).
                if(! visible && f.body)
                {
                    bn::sprite_palette_ptr palette = f.body->palette();
                    palette.set_fade_intensity(0);
                }
            }

            for(wall& w : _walls)
            {
                w.sprite.set_visible(visible && w.x != NO_WALL);
            }

            for(ball& b : _balls)
            {
                if(b.sprite)
                {
                    b.sprite->set_visible(visible);
                    b.shadow->set_visible(visible);
                }
            }

            for(splat& s : _splats)
            {
                if(s.sprite)
                {
                    s.sprite->set_visible(visible);
                }
            }

            for(bn::optional<bn::sprite_ptr>* s : { &_heart, &_heart_shadow, &_heart_number })
            {
                if(*s)
                {
                    (*s)->set_visible(visible);
                }
            }

            _ring.set_visible(false);
            _arrow.set_visible(false);
            _charge_bar.set_visible(false);
            _arena.set_position(0, 0);

            if(visible)
            {
                for(fighter& f : _fighters)
                {
                    f.look = -1;
                }

                render();
            }
        }

        bn::regular_bg_ptr& arena_bg() { return _arena; }
        int mode() const { return _mode; }
        int level() const { return _level; }
        int start_level() const { return _start_level; }
        bool won() const { return _won; }
        int place() const { return _player_place; }
        int hits() const { return _fighters[0].hits; }
        int throws() const { return _fighters[0].throws; }
        int seconds() const { return _play_frames / 60; }
#ifdef SBT_SNOW_BOT
        void log_endless() const
        {
            BN_LOG("Snowball stats: hits ", hits(), " time ", seconds(), " people x10 ",
                   _cpu_frames * 10 / bn::max(1, _play_frames), " aimed ", _aimed, " hit ", _aimed_hits, " dodged ",
                   _aimed_dodged, " hearts ", _hearts_shown, " taken ", _hearts_taken, " jitter ", _jitter_warnings,
                   " free ", _aimed_free, " dodged ", _free_dodged,
                   " ", arena_name());
        }
#endif
        int people() const { return _mode == MODE_ENDLESS ? 0 : _fighters.size(); }
        const char* arena_name() const { return ARENAS[_arena_index].name; }

#ifdef SBT_SNOW_WALL_AUDIT
        // Dev test (-DSBT_SNOW_WALL_AUDIT, see the top of the file): throws every kind of snowball at one wall
        // block from every distance and from every row / column beside it, in all 4 directions, using the game's
        // own release() and update_balls(), and checks that every snowball that visually touches the wall (its
        // drawn sprite shares a pixel with the drawn block, on any frame or where it lands) damages it. Logs one
        // "WALLAUDIT" line per throw type x direction x distance (in 8 px tiles from the thrower's feet to the
        // block), a "WALLMISS" line for the first misses, a CHECK FAIL if any, then "EV snowball wall audit done".
        // Call it right after reset(); call reset() again afterwards (it moves walls and people about).
        void wall_audit()
        {
            static constexpr const char* DIR_NAMES[4] = { "down", "up", "left", "right" };
            static constexpr const char* TYPE_NAMES[3] = { "tap ", "cpu_tap ", "charged " };
            constexpr int TILES = 26;
            int total_touched = 0, total_missed = 0, total_throws = 0, logged_misses = 0;

            for(int i = 1; i < _fighters.size(); ++i)
            {
                _fighters[i].active = false;    // nobody else gets in the way
            }

            for(int i = 1; i < _walls.size(); ++i)
            {
                _walls[i].hp = 0;
            }

            fighter& f = _fighters[0];
            f.cpu = true;           // no sound per throw
            wall& w = _walls[0];

            for(int type = 0; type < 3; ++type)
            {
                int charge = type == 2 ? CHARGE_FULL : CPU_WINDUP;
                int range = throw_range(throw_power(charge));

                for(int dir = 0; dir < 4; ++dir)
                {
                    bool vertical = dir == F_DOWN || dir == F_UP;
                    // The block at the far side of the field from the thrower, so every distance fits.
                    w.x = dir == F_RIGHT ? 96 : dir == F_LEFT ? -96 : 0;
                    w.y = dir == F_DOWN ? 60 : dir == F_UP ? -40 : 10;
                    w.sprite.set_position(w.x, w.y - 2);
                    int touched[TILES] = {}, damaged[TILES] = {}, missed[TILES] = {}, early[TILES] = {};
                    int throws[TILES] = {}, front[TILES] = {}, behind[TILES] = {};

                    for(int d = 0; d <= range + 24; ++d)
                    {
                        int tile = bn::min(TILES - 1, (d + 7) / 8);

                        for(int off = -20; off <= 20; ++off)
                        {
                            // Feet d px from the block's near edge, off px beside its middle.
                            int fx = vertical ? w.x + off : w.x - DIR_X[dir] * (WALL_W + d);
                            int fy = vertical ? w.y - DIR_Y[dir] * (WALL_H + d) : w.y + off;

                            if(blocked(fx, fy))
                            {
                                continue;
                            }

                            f.x = fx;
                            f.y = fy;
                            f.facing = dir;
                            f.charge = charge;
                            w.hp = WALL_HP;
                            release(0);
                            ball* thrown = nullptr;

                            for(ball& b : _balls)
                            {
                                if(b.active && b.owner == 0)
                                {
                                    thrown = &b;
                                }
                            }

                            if(! thrown)
                            {
                                continue;
                            }

                            ball& b = *thrown;
                            b.speed = type == 0 ? QUICK_SPEED : b.speed;    // (f counts as a CPU here)
                            // touch: drawn on the block while level with it (shadow within WALL_LEVEL of its
                            // middle row: nobody can stand there in line with it) or where it comes down.
                            // pass: drawn over the block while its shadow is where a person could stand in front
                            // of it (drawn in front of the block) or behind it (drawn behind): it flies past.
                            bool touch = false;
                            int pass = 0;
                            int touch_dx = 0, touch_dy = 0, touch_h = 0;

                            for(int frame = 0; frame < 200 && b.active; ++frame)
                            {
                                // Where render() draws it after this frame (on the frame it lands: where it
                                // bursts, b.x / b.y stay there).
                                update_balls();
                                int x = b.x.round_integer(), y = b.y.round_integer();

                                if(touch || ! ball_overlaps_wall(x, y - b.height - 1, w.x, w.y))
                                {
                                    continue;
                                }

                                if(! b.active || bn::abs(y - w.y) <= WALL_LEVEL)
                                {
                                    touch = true;
                                    touch_dx = x - w.x;
                                    touch_dy = y - w.y;
                                    touch_h = b.height;
                                }
                                else if(pass == 0)
                                {
                                    pass = y > w.y ? 1 : -1;
                                }
                            }

                            bool hit = w.hp < WALL_HP;
                            ++throws[tile];
                            ++total_throws;

                            if(touch)
                            {
                                ++touched[tile];
                                ++total_touched;
                                hit ? ++damaged[tile] : ++missed[tile];
                            }
                            else if(hit)
                            {
                                ++early[tile];
                            }
                            else if(pass)
                            {
                                ++(pass > 0 ? front : behind)[tile];
                            }

                            if(touch && ! hit)
                            {
                                ++total_missed;

                                if(logged_misses < 40)
                                {
                                    ++logged_misses;
                                    BN_LOG("WALLMISS ", TYPE_NAMES[type], DIR_NAMES[dir], " d ", d,
                                           " off ", off, " touched at dx ", touch_dx, " dy ", touch_dy, " height ",
                                           touch_h);
                                }
                            }
                        }
                    }

                    for(int t = 0; t < TILES; ++t)
                    {
                        if(throws[t])
                        {
                            BN_LOG("WALLAUDIT ", TYPE_NAMES[type], DIR_NAMES[dir], " tile ", t,
                                   t == TILES - 1 ? "+" : "", " throws ", throws[t], " touched ", touched[t],
                                   " damaged ", damaged[t], " missed ", missed[t], " passed_front ", front[t],
                                   " passed_behind ", behind[t], " hit_untouched ", early[t]);
                        }
                    }
                }
            }

            SB_CHECK(total_missed == 0, "snowball wall_audit ", total_missed, " of ", total_touched,
                     " touching throws left the wall whole");
            BN_LOG("WALLAUDIT total throws ", total_throws, " touched ", total_touched, " missed ", total_missed);
            SB_EV("snowball wall audit done");
        }
#endif

        // Characters on show (for the how-to's close-up): the n-th CPU in the arena, or -1.
#ifdef SBT_SNOW_ROLL_AUDIT
        // Dev test (-DSBT_SNOW_ROLL_AUDIT, see the top of the file). Call reset() afterwards.
        void roll_audit()
        {
            int rolls = 0, whole = 0, by_person = 0, bad = 0;
            unsigned seen = 0;

            // Every arena, from all over it, in all 4 directions, half the time with someone put in your way.
            for(int tries = 0; tries < 300 && seen != (1u << ARENA_COUNT) - 1; ++tries)
            {
                reset(MODE_ROYALE, 0);
                sb::update();

                if(seen & (1u << _arena_index))
                {
                    continue;
                }

                seen |= 1u << _arena_index;
                fighter& f = _fighters[0];
                fighter& o = _fighters[1];
                bn::fixed home_x = o.x, home_y = o.y;

                for(int n = 0; n < 32 * 48 * 4; ++n)
                {
                    int dir = n % 4;
                    int sx = FIELD_LEFT + FOOT_W + (n / 4 % 48) * 9 / 2, sy = FIELD_TOP + FOOT_H + (n / 192) * 4;

                    if(blocked(sx, sy))
                    {
                        continue;
                    }

                    f.x = sx + bn::fixed(sb::rand_range(0, 3)) / 8;
                    f.y = sy + bn::fixed(sb::rand_range(0, 3)) / 8;
                    f.facing = dir;
                    int along = sb::rand_range(8, 60), across = sb::rand_range(-9, 9);
                    int ox = sx + (DIR_X[dir] != 0 ? DIR_X[dir] * along : across);
                    int oy = sy + (DIR_Y[dir] != 0 ? DIR_Y[dir] * along : across);

                    o.x = home_x;
                    o.y = home_y;

                    if(sb::rand_range(0, 1) && ! blocked(ox, oy))
                    {
                        o.x = ox;
                        o.y = oy;
                    }

                    bool start_ok = ! blocked(f.x.round_integer(), f.y.round_integer());

                    for(const fighter& c : _fighters)
                    {
                        start_ok = start_ok && (&c == &f || ! overlap(f, c));
                    }

                    if(! start_ok || ! roll_free(f, dir))
                    {
                        continue;
                    }

                    bn::fixed x = f.x, y = f.y;
                    bn::fixed ahead_px = (o.x - x) * DIR_X[dir] + (o.y - y) * DIR_Y[dir];
                    bool ahead = ahead_px > 0 && (DIR_X[dir] != 0 ? bn::abs(o.y - y) < APART_Y : bn::abs(o.x - x) < APART_X);
                    f.roll = ROLL_FRAMES;
                    bool ok = true;

                    while(f.roll > 0)
                    {
                        roll_on(f);
                        ok = ok && ! blocked(f.x.round_integer(), f.y.round_integer());

                        for(const fighter& c : _fighters)
                        {
                            ok = ok && (&c == &f || ! overlap(f, c));
                        }
                    }

                    int px = (bn::abs(f.x - x) + bn::abs(f.y - y)).round_integer();
                    bool passed = ahead && px > ahead_px;
                    bool full = px == ROLL_PX;
                    ++rolls;
                    whole += full;
                    by_person += ! full && ahead && ahead_px - px < APART_X + 2;

                    if(! ok || passed || px > ROLL_PX || (! full && roll_free(f, dir)))
                    {
                        ++bad;

                        if(bad <= 10)
                        {
                            BN_LOG("ROLLBAD ", arena_name(), " ", sx, " ", sy, " dir ", dir, " px ", px, " passed ", passed);
                        }
                    }
                }
            }

            SB_CHECK(seen == (1u << ARENA_COUNT) - 1, "snowball roll_audit arenas ", seen);
            SB_CHECK(bad == 0, "snowball roll_audit ", bad, " of ", rolls, " rolls went wrong");
            BN_LOG("ROLLAUDIT rolls ", rolls, " whole ", whole, " stopped by a person ", by_person, " bad ", bad);
            act_out_moves();
            SB_EV("snowball roll audit done");
        }

        static bool overlap(const fighter& a, const fighter& c)
        {
            return bn::abs(a.x - c.x) < APART_X && bn::abs(a.y - c.y) < APART_Y;
        }

        // Your moves one by one on an empty field with a wall block and someone standing there, through control().
        void act_out_moves()
        {
            struct act
            {
                const char* name;
                int x, y, dir;          // where you start, and the way you face
                bool walk;              // the D-pad is held that way
                int a_from, a_to;       // A held in these frames
                int b_from, b_to;       // B held in these frames
                int frames;
                int px_x4;              // how far you must get (px x 4), -1 = not checked
                int throws;             // snowballs you must throw
                bool ball;              // someone's snowball meets you halfway
            };

            // The wall block is at (40, 10), the person at (-40, 10).
            static constexpr act ACTS[] = {
                { "tap_walk", -20, 50, F_RIGHT, true, 4, 10, -1, -1, 30, 150, 1, false },
                { "tap_short", -20, 50, F_RIGHT, true, 4, 5, -1, -1, 30, 150, 1, false },
                { "tap_longest", -20, 50, F_RIGHT, true, 4, 16, -1, -1, 30, 150, 1, false },
                { "charge_walk", -20, 50, F_RIGHT, true, 4, 60, -1, -1, 70, -1, 1, false },
                { "roll_right", -20, 50, F_RIGHT, false, -1, -1, 3, 30, 80, ROLL_PX * 4, 0, false },
                { "roll_left", 20, 50, F_LEFT, false, -1, -1, 3, 6, 24, ROLL_PX * 4, 0, false },
                { "roll_down", 0, -10, F_DOWN, false, -1, -1, 3, 6, 24, ROLL_PX * 4, 0, false },
                { "roll_up", 0, 50, F_UP, false, -1, -1, 3, 6, 24, ROLL_PX * 4, 0, false },
                { "roll_wall", 0, 10, F_RIGHT, false, -1, -1, 3, 6, 24, 27 * 4, 0, false },
                { "roll_at_wall", 27, 10, F_RIGHT, false, -1, -1, 3, 6, 24, 0, 0, false },
                { "roll_person", 0, 10, F_LEFT, false, -1, -1, 3, 6, 24, 30 * 4, 0, false },
                { "roll_edge", 90, 50, F_RIGHT, false, -1, -1, 3, 6, 24, 17 * 4, 0, false },
                { "roll_drops_charge", -20, 50, F_RIGHT, false, 3, 40, 34, 37, 70, ROLL_PX * 4, 0, false },
                { "roll_then_a", -20, 50, F_RIGHT, false, 10, 30, 3, 6, 50, ROLL_PX * 4, 1, false },
                { "roll_hit", -20, 50, F_RIGHT, false, -1, -1, 3, 6, 40, -1, 0, true },
                { "a_through_hit", -20, 50, F_RIGHT, false, 3, 200, -1, -1, 210, -1, 0, true },
                { "a_after_hit", -20, 50, F_RIGHT, false, 60, 200, -1, -1, 210, -1, 1, true },
            };

            reset(MODE_ROYALE, 0);

            for(int i = 1; i < _walls.size(); ++i)
            {
                _walls[i].hp = 0;
                _walls[i].sprite.set_visible(false);
            }

            wall& w = _walls[0];
            w.x = 40;
            w.y = 10;
            w.hp = WALL_HP;
            w.sprite.set_position(w.x, w.y - 2);
            w.sprite.set_visible(true);

            for(int i = 2; i < _fighters.size(); ++i)
            {
                _fighters[i].active = false;
                _fighters[i].body->set_visible(false);
            }

            for(const act& a : ACTS)
            {
                fighter& f = _fighters[0];
                fighter& o = _fighters[1];
                enter(0, f.who, { a.x, a.y }, 0);
                f.facing = a.dir;
                o.x = -40;
                o.y = 10;

                for(int t = 0; t < a.frames; ++t)
                {
                    ++_frame;
                    pad p;
                    p.dx = a.walk ? DIR_X[a.dir] : 0;
                    p.dy = a.walk ? DIR_Y[a.dir] : 0;
                    p.a = t >= a.a_from && t < a.a_to;
                    p.b = t >= a.b_from && t < a.b_to;

                    if(a.ball && t == 0)
                    {
                        // Their quick throw, from the right.
                        o.x = 42;
                        o.y = 50;
                        o.facing = F_LEFT;
                        o.charge = CPU_WINDUP;
                        release(1);
                        o.x = -40;
                        o.y = 10;
                    }

                    control(0, p);
                    update_balls();
                    update_splats();
                    render();
                    sb::update();
                    BN_LOG("MOVE ", a.name, " ", t, " x4 ", (f.x * 4).round_integer(), " ", (f.y * 4).round_integer(),
                           " charge ", f.charge, " roll ", f.roll, " wait ", f.roll_wait, " stun ", f.stun, " blink ",
                           f.invuln, " lives ", f.lives, " throws ", f.throws);

                    if(t < 80 && t % 3 == 0)
                    {
                        BN_LOG("SHOT snow_", a.name, "_", t / 10, t % 10);
                        sb::update();
                    }
                }

                int px_x4 = ((bn::abs(f.x - a.x) + bn::abs(f.y - a.y)) * 4).round_integer();
                SB_CHECK(a.px_x4 < 0 || px_x4 == a.px_x4, "snowball move ", a.name, " went x4 ", px_x4);
                SB_CHECK(f.throws == a.throws, "snowball move ", a.name, " throws ", f.throws);
                SB_CHECK(f.lives == LIVES - (a.ball ? 1 : 0), "snowball move ", a.name, " lives ", f.lives);

                for(int t = 0; t < 70; ++t)
                {
                    update_balls();     // (the last snowball comes down)
                    update_splats();
                }
            }
        }
#endif

        int cpu_character(int n) const
        {
            for(const fighter& f : _fighters)
            {
                if(f.active && f.cpu && f.body && n-- == 0)
                {
                    return f.who;
                }
            }

            return -1;
        }

        // Is `who` in the arena?
        bool in_arena(int who) const
        {
            for(const fighter& f : _fighters)
            {
                if(f.active && f.body && f.who == who)
                {
                    return true;
                }
            }

            return false;
        }

        // The palette `who`'s sprite in the arena uses, if they're there. The close-up shares it, so it never needs
        // a second copy (sprite palettes are nearly all in use here).
        bn::optional<bn::sprite_palette_ptr> person_palette(int who) const
        {
            for(const fighter& f : _fighters)
            {
                if(f.active && f.body && f.who == who)
                {
                    return f.body->palette();
                }
            }

            return bn::nullopt;
        }

    private:
        enum class phase { READY, PLAY, OVER };
        static constexpr int NO_WALL = 9999;    // an unused wall block (arenas have different counts)

        bn::regular_bg_ptr _arena;
        bn::sprite_ptr _ring;
        bn::sprite_ptr _arrow;
        bn::sprite_ptr _charge_bar;
        bn::sprite_ptr _people_icon;
        bn::vector<bn::sprite_ptr, LIVES> _hearts;
        bn::vector<fighter, MAX_FIGHTERS> _fighters;
        bn::vector<wall, MAX_WALLS> _walls;
        bn::vector<ball, BALLS> _balls;
        bn::vector<splat, SPLATS> _splats;
        bn::vector<depth_item, MAX_FIGHTERS + MAX_WALLS + BALLS + 1> _order;
        bool _order_dirty = true;
        unsigned char _nav[NAV_CELLS] = {};     // 1 = a person can't stand in the middle of that cell (wall, edge)

        sb::new_best_banner _new_best;      // Endless: "New high score!" (decision 0090)
        sb::label _left_label, _level_label, _banner;
        bn::string<24> _banner_text;
        sb::text_color _banner_color = sb::text_color::WHITE;
        int _banner_timer = 0;
        bool _hud_visible = false;
        bool _scene_hidden = false;
        int _hud_lives = -1, _hud_left = -1;

        bn::optional<bn::sprite_ptr> _heart, _heart_shadow, _heart_number;     // Endless: only while it's there
        int _heart_x = 0, _heart_y = 0;     // its place on the snow
        int _heart_timer = 0;               // frames left to get it, 0 = not there
        int _heart_count = 0;               // your hits toward the next one

        phase _phase = phase::READY;
        int _mode = MODE_ROYALE;
        int _level = 0;
        int _start_level = 0;
        int _arena_index = 0;
        int _timer = 0;
        int _frame = 1;
        int _play_frames = 0;
        int _paths_this_frame = 0;
        int _respawn_timer = 0;
        cpu_def _endless = LEVELS[0];       // Endless: how they play at the score now (ENDLESS_RAMP)
        int _endless_score = -1;            // ... worked out for this score
        int _aim = 0;                       // frames they aim before a throw
        int _volley = 0, _volley_wait = 0;  // frames between their throws; left until the next one
        int _breather_every = 0, _breather_length = 0;
        int _breather = 0, _breather_wait = 0;      // frames left of this breather; until the next one
        int _last_out[2] = { -1, -1 };      // who went out last (somebody else walks in)
        bool _won = false;
        int _player_place = 0;
        int _you_threw = 0;         // (play frame) your last throw: hiding without throwing gets you found
#ifdef SB_DEV
        int _turns = 0, _busy_seconds = 0, _cpu_frames = 0, _jitter_warnings = 0;
        int _src = 0;               // what made the CPU's move this frame (1 dodge 2 detour 3 turn-to-throw 4 slide 5 path 6 charge)
#ifdef SBT_SNOW_BOT
        int _press_target = 0;      // the CPU in line when you started this wind-up
        int _press_frame = 0;
        int _aimed = 0, _aimed_hits = 0, _aimed_dodged = 0, _aimed_free = 0, _free_dodged = 0, _hearts_shown = 0, _hearts_taken = 0;
#endif
        int _busy_by[8] = {};       // what made the turn that ended each busy second (see _src)
#endif

        static void setup_sprite(bn::sprite_ptr& sprite, int z)
        {
            sprite.set_bg_priority(2);
            sprite.set_z_order(z);
        }

        const char* mode_title() const
        {
            return _mode == MODE_ENDLESS ? "Endless" : LEVELS[_level].name;
        }

        bool enemies(int a, int b) const
        {
            return _fighters[a].team != _fighters[b].team;
        }

        // ---------------------------------------------------------------- setting up
        void setup_round(int mode, int level)
        {
            _mode = mode;
            _level = mode == MODE_ENDLESS ? 0 : level;
            _start_level = _level;
            _won = false;
            _player_place = 0;
            _play_frames = 0;
            _you_threw = 0;
#ifdef SB_DEV
            _turns = _busy_seconds = _cpu_frames = _jitter_warnings = 0;
#ifdef SBT_SNOW_BOT
            _aimed = _aimed_hits = _aimed_dodged = _aimed_free = _free_dodged = _hearts_shown = _hearts_taken = 0;
#endif

            for(int& q : _busy_by)
            {
                q = 0;
            }
#endif
            _respawn_timer = ENDLESS_RESPAWN;
            _endless_score = -1;
            _volley_wait = 0;
            _breather = 0;
            _last_out[0] = _last_out[1] = -1;

            if(mode == MODE_ENDLESS)
            {
                endless_ramp(ENDLESS_START);
                _breather_wait = _breather_every;
            }

            clear_heart();
            _heart_count = 0;
            _fighters.clear();
            _order.clear();
            _order_dirty = true;

            // The arena: random each round (the dev ROM's "Snowball arena" variant can pin one).
            int pinned = sb::variant(sb::variant_id::SNOWBALL_ARENA);
            _arena_index = pinned > 0 ? pinned - 1 : sb::rand_range(0, ARENA_COUNT - 1);
            const arena_def& arena = ARENAS[_arena_index];

            for(int i = 0; i < _walls.size(); ++i)
            {
                wall& w = _walls[i];
                bool used = i < arena.wall_count;
                w.x = used ? arena.walls[i].x : NO_WALL;
                w.y = used ? arena.walls[i].y : NO_WALL;
                w.hp = used ? WALL_HP : 0;
                w.down_frames = 0;
                w.sprite.set_tiles(bn::sprite_items::snowball_wall.tiles_item(), 0);
                w.sprite.set_z_order(Z_DEPTH);
                w.sprite.set_position(used ? w.x : 0, used ? w.y - 2 : 0);
                w.sprite.set_visible(used && ! _scene_hidden);
            }

            build_nav();

            for(ball& b : _balls)
            {
                b.active = false;
                b.sprite.reset();
                b.shadow.reset();
            }

            for(splat& s : _splats)
            {
                s.timer = 0;
                s.sprite.reset();
            }

            // The others in a random order.
            int cast[sb::character_count];
            int count = 0;

            for(int c = 0; c < sb::character_count; ++c)
            {
                if(c != sb::player_character())
                {
                    cast[count++] = c;
                }
            }

            shuffle(cast, count);

            int spots[7] = { 1, 2, 3, 4, 5, 6, 7 };
            shuffle(spots, 7);

            int people = mode == MODE_ENDLESS ? 3 : MAX_FIGHTERS;

            for(int i = 0; i < MAX_FIGHTERS; ++i)
            {
                _fighters.push_back(fighter());

                if(i >= people)
                {
                    continue;       // Endless: an empty place for someone to walk into later
                }

                int who = i == 0 ? sb::player_character() : mode == MODE_ENDLESS ? newcomer() : cast[i - 1];
                int team = mode == MODE_ENDLESS ? bn::min(i, 1) : i;
                enter(i, who, arena.spawns[i == 0 ? 0 : spots[i - 1]], team);
            }

#ifdef SBT_SNOW_HEART
            _fighters[0].lives -= mode == MODE_ENDLESS && SBT_SNOW_HEART >= 0;
#endif

            _frame = bn::max(_frame, 1000);

            for(int i = 1; i < _fighters.size(); ++i)
            {
                know_places(i);
            }

#ifdef SB_DEV
            check_arena(arena);
            BN_LOG("Snowball round: ", mode == MODE_ROYALE ? "Battle Royale" : "Endless",
                   " ", LEVELS[_level].name, " arena ", arena.name);
#endif
        }

        // Everyone saw where everyone stood at "Ready..." (or, walking in, where they are now): an old sighting,
        // where a CPU goes and looks when it has nothing better to do.
        void know_places(int index)
        {
            fighter& f = _fighters[index];

            if(! f.active || ! f.cpu)
            {
                return;
            }

            for(int j = 0; j < _fighters.size(); ++j)
            {
                const fighter& o = _fighters[j];

                if(j != index && o.active && ! o.out)
                {
                    f.b.seen_frame[j] = bn::max(1, _frame - 999);     // (never 0: that means never seen)
                    f.b.seen_x[j] = o.x.round_integer();
                    f.b.seen_y[j] = o.y.round_integer();
                }
            }
        }

        static void shuffle(int* items, int count)
        {
            for(int i = count - 1; i > 0; --i)
            {
                int j = sb::rand_range(0, i);
                bn::swap(items[i], items[j]);
            }
        }

        // Puts character `who` in place `index` at `spawn`, fresh.
        void enter(int index, int who, const point& spawn, int team)
        {
            fighter& f = _fighters[index];
            f = fighter();
            f.active = true;
            f.who = who;
            f.cpu = index != 0;
            f.team = team;
            f.x = spawn.x;
            f.y = spawn.y;
            f.mx = spawn.x;
            f.my = spawn.y;
            f.facing = spawn.y > 30 ? F_UP : spawn.y < -30 ? F_DOWN : spawn.x < 0 ? F_RIGHT : F_LEFT;
            f.lives = _mode == MODE_ENDLESS && f.cpu ? 1 : LIVES;
            f.b.think = sb::rand_range(1, 20);

            if(_mode == MODE_ENDLESS && f.cpu)
            {
                f.b.type = move_type_of(who);
                f.b.corner = free_corner(index, int(f.b.type));
            }

            f.body = sb::character_mini_sprite(who).create_sprite(spawn.x, spawn.y - 7, MINI_STAND[mini_axis(f.facing)]);
            setup_sprite(*f.body, Z_DEPTH);

            if(_scene_hidden)
            {
                f.body->set_visible(false);
            }

            _order_dirty = true;
        }

#ifdef SB_DEV
        // Dev ROM: every starting spot is open and every open cell can be reached from every other.
        void check_arena(const arena_def& arena)
        {
            for(const point& p : arena.spawns)
            {
                SB_CHECK(! blocked(p.x, p.y), "snowball arena ", arena.name, " spawn blocked ", p.x, " ", p.y);
            }

            int open = 0, first = -1;

            for(int c = 0; c < NAV_CELLS; ++c)
            {
                if(! _nav[c])
                {
                    ++open;
                    first = first < 0 ? c : first;
                }
            }

            int reached = bfs(first, -1, false);
            SB_CHECK(reached == open, "snowball arena ", arena.name, " not connected ", reached, "/", open);
        }
#endif

        // ---------------------------------------------------------------- the field
        // Would a person with their feet at (x, y) bump into the edge or a wall?
        bool blocked(int x, int y) const
        {
            if(x - FOOT_W < FIELD_LEFT || x + FOOT_W > FIELD_RIGHT || y - FOOT_H < FIELD_TOP ||
               y + FOOT_H > FIELD_BOTTOM)
            {
                return true;
            }

            for(const wall& w : _walls)
            {
                if(w.hp > 0 && bn::abs(x - w.x) < FOOT_W + WALL_W && bn::abs(y - w.y) < FOOT_H + WALL_H)
                {
                    return true;
                }
            }

            return false;
        }

        void build_nav()
        {
            for(int row = 0; row < NAV_H; ++row)
            {
                for(int column = 0; column < NAV_W; ++column)
                {
                    _nav[row * NAV_W + column] = blocked(cell_center_x(column), cell_center_y(row));
                }
            }
        }

        // A wall crumbled or was rebuilt: the cells round it change.
        void refresh_nav(const wall& w)
        {
            for(int row = 0; row < NAV_H; ++row)
            {
                int y = cell_center_y(row);

                if(bn::abs(y - w.y) >= FOOT_H + WALL_H + CELL)
                {
                    continue;
                }

                for(int column = 0; column < NAV_W; ++column)
                {
                    int x = cell_center_x(column);

                    if(bn::abs(x - w.x) < FOOT_W + WALL_W + CELL)
                    {
                        _nav[row * NAV_W + column] = blocked(x, y);
                    }
                }
            }
        }

        // Is the straight line between two points free of walls? (What a CPU can see.) The walls are boxes; a
        // segment-box test per wall near the line. pad_x / pad_y widen every box.
        bool line_clear(int x0, int y0, int x1, int y1, int pad_x = 0, int pad_y = 0) const
        {
            int min_x = bn::min(x0, x1), max_x = bn::max(x0, x1);
            int min_y = bn::min(y0, y1), max_y = bn::max(y0, y1);

            for(const wall& w : _walls)
            {
                if(w.hp <= 0)
                {
                    continue;
                }

                int left = w.x - WALL_W - pad_x, right = w.x + WALL_W + pad_x, top = w.y - WALL_H - pad_y;
                int bottom = w.y + WALL_H + pad_y;

                if(max_x < left || min_x > right || max_y < top || min_y > bottom)
                {
                    continue;
                }

                if(segment_hits_box(x0, y0, x1, y1, left, top, right, bottom))
                {
                    return false;
                }
            }

            return true;
        }

        // Would a snowball get from one point to the other (shadows)? Wider than line_clear(): a snowball also
        // hits a block it's drawn touching beside it or just in front of it (hit_wall()).
        bool throw_clear(int x0, int y0, int x1, int y1) const
        {
            return line_clear(x0, y0, x1, y1, BALL_HALF_W, WALL_LEVEL - WALL_H);
        }

        static bool segment_hits_box(int x0, int y0, int x1, int y1, int left, int top, int right, int bottom)
        {
            // Liang-Barsky clipping with t in 0..4096.
            int t0 = 0, t1 = 4096;
            int dx = x1 - x0, dy = y1 - y0;
            const int p[4] = { -dx, dx, -dy, dy };
            const int q[4] = { x0 - left, right - x0, y0 - top, bottom - y0 };

            for(int i = 0; i < 4; ++i)
            {
                if(p[i] == 0)
                {
                    if(q[i] < 0)
                    {
                        return false;
                    }
                }
                else
                {
                    int t = q[i] * 4096 / p[i];

                    if(p[i] < 0)
                    {
                        if(t > t1)
                        {
                            return false;
                        }

                        t0 = bn::max(t0, t);
                    }
                    else
                    {
                        if(t < t0)
                        {
                            return false;
                        }

                        t1 = bn::min(t1, t);
                    }
                }
            }

            return t0 <= t1;
        }

        // Moves someone, sliding round corners: blocked one way, a free spot a few px to the side nudges them there.
        // People don't stand on each other: two whose feet overlap drift apart a little each frame (a CPU makes way
        // for you; two CPUs both give a little). Never into a wall.
        void separate_people()
        {
            constexpr bn::fixed PUSH = 0.5;

            for(int i = 0; i < _fighters.size(); ++i)
            {
                fighter& a = _fighters[i];

                if(! a.active || a.out)
                {
                    continue;
                }

                for(int j = i + 1; j < _fighters.size(); ++j)
                {
                    fighter& c = _fighters[j];

                    if(! c.active || c.out)
                    {
                        continue;
                    }

                    bn::fixed dx = c.x - a.x, dy = c.y - a.y;

                    if(bn::abs(dx) >= APART_X || bn::abs(dy) >= APART_Y)
                    {
                        continue;
                    }

                    // Apart along the way that's quicker to clear.
                    bool along_x = (APART_X - bn::abs(dx)) * APART_Y <= (APART_Y - bn::abs(dy)) * APART_X;
                    int s = along_x ? (dx > 0 ? 1 : dx < 0 ? -1 : (i & 1 ? 1 : -1)) :
                                      (dy > 0 ? 1 : dy < 0 ? -1 : (i & 1 ? 1 : -1));

                    for(int tries = 0; tries < 2; ++tries)
                    {
                        bool moved = a.cpu && push(a, along_x ? -s * PUSH : 0, along_x ? 0 : -s * PUSH);
                        moved = push(c, along_x ? s * PUSH : 0, along_x ? 0 : s * PUSH) || moved;

                        if(moved)
                        {
                            break;
                        }

                        // Both against walls that way (in a corner, in a gap): apart the other way.
                        along_x = ! along_x;
                        s = along_x ? (dx >= 0 ? 1 : -1) : (dy >= 0 ? 1 : -1);
                    }
                }
            }
        }

        bool push(fighter& f, bn::fixed dx, bn::fixed dy)
        {
            bn::fixed nx = f.x + dx, ny = f.y + dy;

            if(blocked(nx.round_integer(), ny.round_integer()))
            {
                return false;
            }

            f.x = nx;
            f.y = ny;
            return true;
        }

        void move(fighter& f, bn::fixed dx, bn::fixed dy)
        {
            int y = f.y.round_integer();

            if(dx != 0)
            {
                bn::fixed nx = f.x + dx;

                if(! blocked(nx.round_integer(), y))
                {
                    f.x = nx;
                }
                else
                {
                    nudge(f, nx.round_integer(), y, false);
                }
            }

            int x = f.x.round_integer();

            if(dy != 0)
            {
                bn::fixed ny = f.y + dy;

                if(! blocked(x, ny.round_integer()))
                {
                    f.y = ny;
                }
                else
                {
                    nudge(f, x, ny.round_integer(), true);
                }
            }
        }

        // Blocked moving to (x, y): if a spot up to 5 px to the side is free, step that way.
        void nudge(fighter& f, int x, int y, bool moving_vertically)
        {
            for(int k = 1; k <= 5; ++k)
            {
                for(int s = -1; s <= 1; s += 2)
                {
                    int tx = moving_vertically ? x + s * k : x;
                    int ty = moving_vertically ? y : y + s * k;

                    if(! blocked(tx, ty))
                    {
                        if(moving_vertically)
                        {
                            bn::fixed nx = f.x + bn::fixed(0.75) * s;

                            if(! blocked(nx.round_integer(), f.y.round_integer()))
                            {
                                f.x = nx;
                            }
                        }
                        else
                        {
                            bn::fixed ny = f.y + bn::fixed(0.75) * s;

                            if(! blocked(f.x.round_integer(), ny.round_integer()))
                            {
                                f.y = ny;
                            }
                        }

                        return;
                    }
                }
            }
        }

        // ---------------------------------------------------------------- your roll
        // Can `f` roll 1 px on that way? Not into the edge, a wall, or someone ahead of them.
        bool roll_free(const fighter& f, int dir) const
        {
            bn::fixed nx = f.x + DIR_X[dir], ny = f.y + DIR_Y[dir];

            if(blocked(nx.round_integer(), ny.round_integer()))
            {
                return false;
            }

            for(const fighter& o : _fighters)
            {
                if(&o != &f && o.active && ! o.out && bn::abs(o.x - nx) < APART_X && bn::abs(o.y - ny) < APART_Y &&
                   (o.x - f.x) * DIR_X[dir] + (o.y - f.y) * DIR_Y[dir] > 0)
                {
                    return false;
                }
            }

            return true;
        }

        // B was just pressed: starts a roll the way you walk (else the way you face) and drops a charge. Up against
        // something that way, nothing happens (no cooldown lost, the charge goes on).
        bool start_roll(int index, const pad& p)
        {
            fighter& f = _fighters[index];

            if(f.cpu || f.roll_press == 0 || f.roll_wait > 0)
            {
                return false;
            }

            int dir = p.dx < 0 ? F_LEFT : p.dx > 0 ? F_RIGHT : p.dy < 0 ? F_UP : p.dy > 0 ? F_DOWN : f.facing;

            if(! roll_free(f, dir))
            {
                return false;
            }

            SB_EV("snowball roll ", dir, " from ", f.x.round_integer(), " ", f.y.round_integer(), " charge ", f.charge);
            f.facing = dir;
            f.roll = ROLL_FRAMES;
            f.roll_press = 0;
            f.charge = -1;
            f.pose = 0;
            sb::sfx(bn::sound_items::sfx_snow_roll, 0.6);
            return true;
        }

        // One frame of a roll, 1 px at a time; the first thing in the way ends it.
        void roll_on(fighter& f)
        {
            int t = ROLL_FRAMES - f.roll;
            bool stopped = false;

            if(t == 0 || t == ROLL_FRAMES / 2)
            {
                show_splat(f.x.round_integer(), f.y.round_integer() - 2, false);      // a puff of snow behind
            }

            for(int k = 0; k < ROLL_STEPS[t] && ! stopped; ++k)
            {
                if(roll_free(f, f.facing))
                {
                    f.x += DIR_X[f.facing];
                    f.y += DIR_Y[f.facing];
                }
                else
                {
                    stopped = true;
                }
            }

            f.roll = stopped ? 0 : f.roll - 1;

            if(f.roll == 0)
            {
                f.roll_wait = ROLL_COOLDOWN;
            }
        }

        // ---------------------------------------------------------------- you
        static pad keypad_pad(fighter& f)
        {
            pad p;
            int h = (bn::keypad::right_held() ? 1 : 0) - (bn::keypad::left_held() ? 1 : 0);
            int v = (bn::keypad::down_held() ? 1 : 0) - (bn::keypad::up_held() ? 1 : 0);

            if(bn::keypad::left_pressed() || bn::keypad::right_pressed())
            {
                f.horizontal_last = true;
            }
            else if(bn::keypad::up_pressed() || bn::keypad::down_pressed())
            {
                f.horizontal_last = false;
            }

            // 4-way: with two directions held, the one pressed last wins.
            if(h != 0 && v != 0)
            {
                (f.horizontal_last ? v : h) = 0;
            }

            p.dx = h;
            p.dy = v;
            p.a = bn::keypad::a_held();
            p.b = bn::keypad::b_held();
            return p;
        }

        // The same for everyone: moves, winds up and throws from the buttons in `p`.
        void control(int index, const pad& p)
        {
            fighter& f = _fighters[index];
            bn::fixed old_x = f.x, old_y = f.y;

            if(f.flash > 0) { --f.flash; }

            if(f.out)
            {
                if(f.out_timer > 0)
                {
                    --f.out_timer;
                }

                return;
            }

            if(f.invuln > 0) { --f.invuln; }
            if(f.cooldown > 0) { --f.cooldown; }
            if(f.pose > 0) { --f.pose; }
            if(f.roll_wait > 0) { --f.roll_wait; }
            if(f.roll_press > 0) { --f.roll_press; }

            if(p.a && ! f.a_was)
            {
                f.a_fresh = true;
            }
            else if(! p.a)
            {
                f.a_fresh = false;
            }

            f.a_was = p.a;

            if(p.b && ! f.b_was)
            {
                f.roll_press = ROLL_BUFFER;
            }

            f.b_was = p.b;

            if(f.stun > 0)
            {
                --f.stun;
                f.walk = 0;
                f.steady = 0;
            }
            else if(f.roll > 0 || start_roll(index, p))
            {
                // Rolling: no throwing, walking or turning (A pressed now and still held winds up after it).
                roll_on(f);
                f.walk = 0;
                f.steady = 0;

                if(f.roll == 0)
                {
                    SB_EV("snowball roll end ", f.x.round_integer(), " ", f.y.round_integer());
                }
            }
            else
            {
                // Throwing: a press starts the wind-up once the cooldown is over and you've stopped blinking (a
                // press before that, still held, starts it then: you can't throw while you can't be hit). Letting
                // go throws, but never before QUICK_WINDUP (a CPU: CPU_WINDUP) frames.
                if(f.charge >= 0)
                {
                    ++f.charge;

                    if(f.charge >= (f.cpu ? CPU_WINDUP : QUICK_WINDUP) && ! p.a)
                    {
                        release(index);
                    }
                }
                else if(f.a_fresh && f.cooldown == 0 && f.invuln == 0)
                {
                    f.a_fresh = false;
                    f.charge = 0;
#ifdef SBT_SNOW_BOT
                    if(! f.cpu)
                    {
                        _press_target = in_your_line(LONG_RANGE);
                        _press_frame = _frame;
                    }
#endif
                }

                // Walking: slower while charging (not during your tap; a CPU also in its quick throw). You
                // always face the way you walk, also while winding up, so
                // you can charge, step round a corner, turn and let go.
                if(p.dx != 0 || p.dy != 0)
                {
                    int was_facing = f.facing;
                    f.facing = p.dx < 0 ? F_LEFT : p.dx > 0 ? F_RIGHT : p.dy < 0 ? F_UP : F_DOWN;
#ifdef SB_DEV
                    track_turns(index, f.facing);
#endif
                    bn::fixed speed = f.charge > (f.cpu ? -1 : TAP_MAX) ? CHARGE_WALK_SPEED : WALK_SPEED;
                    move(f, speed * p.dx, speed * p.dy);
                    ++f.walk;
                    f.steady = was_facing == f.facing ? f.steady + 1 : 0;
                }
                else
                {
                    f.walk = 0;
                    f.steady = 0;
                }
            }

            f.vx = (f.vx * 3 + (f.x - old_x)) / 4;
            f.vy = (f.vy * 3 + (f.y - old_y)) / 4;
            f.mx += (f.x - f.mx) / 16;
            f.my += (f.y - f.my) / 16;
        }

#ifdef SB_DEV
        // Dev ROM: counts how often a CPU changes the way it faces (see JITTER_TURNS).
        void track_turns(int index, int dir)
        {
            fighter& f = _fighters[index];

            if(dir == f.move_dir)
            {
                return;
            }

            bool first = f.move_dir < 0;
            f.move_dir = dir;

            if(first || ! f.cpu || _phase != phase::PLAY)
            {
                return;
            }

            ++_turns;
            f.turn_at[f.turn_count % JITTER_TURNS] = _frame;
            ++f.turn_count;
            int oldest = f.turn_at[f.turn_count % JITTER_TURNS];      // the first of the last JITTER_TURNS turns

            if(f.turn_count >= JITTER_TURNS && _frame - oldest < JITTER_WINDOW)
            {
                ++_busy_seconds;
                ++_busy_by[_src & 7];
                f.turn_count = 0;       // the next busy second starts afresh

                if(_jitter_warnings < 4)
                {
                    ++_jitter_warnings;
                    SB_WARN("snowball jitter cpu ", index, " ", JITTER_TURNS, " turns in ", _frame - oldest,
                            " frames at ", f.x.round_integer(), " ", f.y.round_integer(), " plan ", int(f.b.state));
                }
            }
        }

    public:
        int turns() const { return _turns; }
        // CPU turns a minute, per CPU (x10), and seconds with JITTER_TURNS turns or more.
        // (No 64-bit division: it would pull 3 KB of library code into IWRAM, which the stack needs.)
        int turns_per_minute_x10() const { return _turns * 3600 / bn::max(1, _cpu_frames / 10); }
        int busy_seconds() const { return _busy_seconds; }
        int busy_by(int src) const { return _busy_by[src]; }

    private:
#endif

#ifdef SBT_SNOW_BOT
        // Test builds: the CPU a snowball you throw now would hit if everybody stood still, 0 = none.
        int in_your_line(int range) const
        {
            const fighter& f = _fighters[0];
            int fx = f.x.round_integer(), fy = f.y.round_integer(), best = 0, best_along = range;

            for(int j = 1; j < _fighters.size(); ++j)
            {
                const fighter& o = _fighters[j];
                int dx = o.x.round_integer() - fx, dy = o.y.round_integer() - fy;
                bool flat = DIR_X[f.facing] != 0;
                int along = flat ? dx * DIR_X[f.facing] : dy * DIR_Y[f.facing];

                if(o.active && ! o.out && o.invuln == 0 && along > 0 && along < best_along &&
                   bn::abs(flat ? dy : dx) <= (flat ? BODY_H : BODY_W) && throw_clear(fx, fy, fx + dx, fy + dy))
                {
                    best = j;
                    best_along = along;
                }
            }

            return best;
        }
#endif

        void release(int index)
        {
            fighter& f = _fighters[index];
            bool quick = f.charge <= (f.cpu ? CPU_TAP_MAX : TAP_MAX);
            int power = quick ? 0 : throw_power(f.charge);

            if(! f.cpu)
            {
                SB_EV("snowball throw ", quick ? "quick" : "charged", " windup ", f.charge, " power ", power);
            }

            f.charge = -1;
            f.b.aim_axis = -1;
            f.b.slide = 0;
            f.cooldown = COOLDOWN;
            f.pose = THROW_POSE;
            ++f.throws;

            for(ball& b : _balls)
            {
                if(! b.active)
                {
                    b.active = true;
                    b.owner = index;
                    b.team = f.team;
                    b.dir = f.facing;
                    b.x = f.x + DIR_X[f.facing] * 7;
                    b.y = f.y + DIR_Y[f.facing] * 4;
                    b.speed = ! quick ? SHORT_SPEED + (LONG_SPEED - SHORT_SPEED) * power / 256 :
                              f.cpu ? CPU_QUICK_SPEED : QUICK_SPEED;

                    if(! f.cpu)
                    {
                        b.speed = bn::max(b.speed, QUICK_SPEED);    // (a short charge is never slower than your tap)
                    }

                    b.range = throw_range(power);
                    b.travelled = 0;
                    b.height = BALL_HEIGHT;
#ifdef SBT_SNOW_BOT
                    b.aimed = 0;
                    b.hit = false;

                    if(! f.cpu)
                    {
                        // In line now, or it was when you started and it sidestepped since.
                        b.aimed = in_your_line(b.range);

                        if(b.aimed == 0 && _press_target > 0 && _fighters[_press_target].b.dodged >= _press_frame)
                        {
                            b.aimed = _press_target;
                        }

                        _aimed += b.aimed > 0;
                        b.aimed_free = b.aimed > 0 && _fighters[b.aimed].charge < 0;
                        _aimed_free += b.aimed_free;
                    }
#endif
                    b.sprite = bn::sprite_items::snowball_ball.create_sprite(0, 0, 0);
                    b.shadow = bn::sprite_items::snowball_ball.create_sprite(0, 0, 1);
                    setup_sprite(*b.sprite, Z_DEPTH);
                    setup_sprite(*b.shadow, Z_GROUND);
                    b.sprite->set_visible(! _scene_hidden);
                    b.shadow->set_visible(! _scene_hidden);
                    _order_dirty = true;
                    break;
                }
            }

            if(! f.cpu)
            {
                _you_threw = _play_frames;
                sb::sfx(power >= 256 ? bn::sound_items::sfx_pp_charged : bn::sound_items::sfx_whoosh);
            }
        }

        // ---------------------------------------------------------------- CPUs: what they know
        const cpu_def& skill_of(const fighter& f) const
        {
#ifdef SBT_SNOW_BOT
            if(! f.cpu)
            {
                return SBT_SNOW_BOT_STYLE == 4 ? EXPERT_SKILL : SBT_SNOW_BOT_STYLE == 3 ? STRONG_SKILL : AUTOPILOT_SKILL;
            }
#else
            (void) f;
#endif
            return _mode == MODE_ENDLESS ? _endless : LEVELS[_level];
        }

        bool can_see(const fighter& a, const fighter& b) const
        {
            return line_clear(a.x.round_integer(), a.y.round_integer() - 4, b.x.round_integer(),
                              b.y.round_integer() - 4);
        }

        // Someone `index` can go after: in the arena, not out, on another team.
        bool live_enemy(int index, int other) const
        {
            const fighter& o = _fighters[other];
            return other != index && o.active && ! o.out && enemies(index, other);
        }

        // Looks round: who can it see now? Remembers where (and when).
        void look_around(int index)
        {
            fighter& f = _fighters[index];

            for(int j = 0; j < _fighters.size(); ++j)
            {
                if(live_enemy(index, j) && can_see(f, _fighters[j]))
                {
                    f.b.seen_frame[j] = _frame;
                    f.b.seen_x[j] = _fighters[j].x.round_integer();
                    f.b.seen_y[j] = _fighters[j].y.round_integer();
                }
            }
        }

        bool sees_now(int index, int other) const
        {
            return _fighters[index].b.seen_frame[other] == _frame;
        }

        // The snowball (index) coming straight at fighter `index`, or -1.
        int incoming_ball(int index) const
        {
            const fighter& f = _fighters[index];
            int fx = f.x.round_integer(), fy = f.y.round_integer();
            int best = -1, best_distance = DODGE_SEE;

            for(int i = 0; i < _balls.size(); ++i)
            {
                const ball& b = _balls[i];

                if(! b.active || b.team == f.team)
                {
                    continue;
                }

                int bx = b.x.round_integer(), by = b.y.round_integer();
                int distance;

                if(DIR_X[b.dir] != 0)
                {
                    distance = (fx - bx) * DIR_X[b.dir];

                    if(bn::abs(fy - by) > BODY_H + 3)
                    {
                        continue;
                    }
                }
                else
                {
                    distance = (fy - by) * DIR_Y[b.dir];

                    if(bn::abs(fx - bx) > BODY_W + 3)
                    {
                        continue;
                    }
                }

                if(distance > 0 && distance < best_distance && distance < b.range - b.travelled.integer() + 8 &&
                   throw_clear(bx, by, fx, fy))
                {
                    best = i;
                    best_distance = distance;
                }
            }

            return best;
        }

        // Someone it can see winding up a throw in line with it, facing it: -1 or their index.
        int aimed_windup(int index) const
        {
            const fighter& f = _fighters[index];
            int fx = f.x.round_integer(), fy = f.y.round_integer();

            for(int j = 0; j < _fighters.size(); ++j)
            {
                const fighter& o = _fighters[j];

                if(! live_enemy(index, j) || o.charge < 4)
                {
                    continue;
                }

                int ox = o.x.round_integer(), oy = o.y.round_integer();
                int along = DIR_X[o.facing] != 0 ? (fx - ox) * DIR_X[o.facing] : (fy - oy) * DIR_Y[o.facing];
                int across = DIR_X[o.facing] != 0 ? fy - oy : fx - ox;

                if(along > 0 && along < LONG_RANGE && bn::abs(across) <= 9 && throw_clear(ox, oy, fx, fy))
                {
                    return j;
                }
            }

            return -1;
        }

        // ---------------------------------------------------------------- CPUs: paths
        // Breadth-first search over the walking grid from `start`. With `goal` >= 0 it stops there and returns
        // 1 (0 if it can't get there); with goal -1 it returns how many cells it reached. `avoid_people` treats
        // cells with someone standing in them as walls (except the goal), so CPUs walk round each other.
        int bfs(int start, int goal, bool avoid_people)
        {
            if(++g_bfs_generation == 0)
            {
                for(unsigned short& mark : g_bfs_mark)
                {
                    mark = 0;
                }

                g_bfs_generation = 1;
            }

            int head = 0, tail = 0;
            g_bfs_mark[start] = g_bfs_generation;
            g_bfs_from[start] = 4;
            g_bfs_queue[tail++] = start;

            while(head < tail)
            {
                int c = g_bfs_queue[head++];

                if(c == goal)
                {
                    return 1;
                }

                int column = CELLS.column[c], row = CELLS.row[c];

                for(int d = 0; d < 4; ++d)
                {
                    int nc = column + DIR_X[d], nr = row + DIR_Y[d];

                    if(nc < 0 || nc >= NAV_W || nr < 0 || nr >= NAV_H)
                    {
                        continue;
                    }

                    int n = nr * NAV_W + nc;

                    if(g_bfs_mark[n] == g_bfs_generation || (n != goal && (_nav[n] || (avoid_people && g_people_cells[n]))))
                    {
                        continue;
                    }

                    g_bfs_mark[n] = g_bfs_generation;
                    g_bfs_from[n] = d;
                    g_bfs_queue[tail++] = n;
                }
            }

            return goal < 0 ? tail : 0;
        }

        // Can someone walk straight from cell a to cell b along a row or a column (nothing in the way)?
        bool straight_clear(int a, int b, bool avoid_people) const
        {
            int ac = CELLS.column[a], ar = CELLS.row[a], bc = CELLS.column[b], br = CELLS.row[b];
            int step = ac != bc ? sign(bc - ac) : sign(br - ar) * NAV_W;

            for(int c = a; c != b; )
            {
                c += step;

                if(_nav[c] || (avoid_people && g_people_cells[c]))
                {
                    return false;
                }
            }

            return true;
        }

        // An L from cell a to cell b (across first, or down first) with nothing in the way: 0 = no, 1 = across
        // first, 2 = up / down first. `prefer_vertical` is tried first (the way it's walking now: no extra turn).
        int l_clear(int a, int b, bool prefer_vertical, bool avoid_people) const
        {
            int ac = CELLS.column[a], ar = CELLS.row[a], bc = CELLS.column[b], br = CELLS.row[b];

            if(ac == bc || ar == br)
            {
                return straight_clear(a, b, avoid_people) ? (ac == bc ? 2 : 1) : 0;
            }

            for(int k = 0; k < 2; ++k)
            {
                bool vertical_first = (k == 0) == prefer_vertical;
                int corner = vertical_first ? br * NAV_W + ac : ar * NAV_W + bc;

                if(! _nav[corner] && ! (avoid_people && g_people_cells[corner]) &&
                   straight_clear(a, corner, avoid_people) && straight_clear(corner, b, avoid_people))
                {
                    return vertical_first ? 2 : 1;
                }
            }

            return 0;
        }

        // Plans fighter `index`'s walk to its goal, round walls and (if it can) round other people: a shortest
        // way on the grid, pulled straight into as few legs as it can (like you'd walk it: along, then down).
        void find_path(int index)
        {
            fighter& f = _fighters[index];
            brain& b = f.b;
            b.need_path = false;
            b.path_len = 0;
            b.path_pos = 0;
            b.path_whole = false;
            int fx = f.x.round_integer(), fy = f.y.round_integer();
            int start = cell_at(fx, fy);
            int goal = cell_at(b.goal_x, b.goal_y);

            if(start == goal)
            {
                b.corner_x[0] = short(b.goal_x);
                b.corner_y[0] = short(b.goal_y);
                b.path_len = 1;
                b.path_whole = true;
                return;
            }

            ++_paths_this_frame;
            mark_people(index, true);
            bool through = b.through;       // (Endless) the last search found no way round the others
            b.through = false;
            bool avoid = ! through && bfs(start, goal, true);

            if(_mode == MODE_ENDLESS && f.cpu && ! avoid && ! through)
            {
                // The second search comes next frame (the CPU budget).
                b.through = true;
                b.need_path = true;
                mark_people(index, false);
                return;
            }

            bool found = avoid || bfs(start, goal, false);
            int pull = _mode == MODE_ENDLESS && f.cpu ? ENDLESS_PULL : PULL_AHEAD;

            if(found)
            {
                // The cells from the goal back to the start, then turned round: g_bfs_queue[0..length) = the way.
                int length = 0;

                for(int c = goal; c != start; c -= DIR_X[g_bfs_from[c]] + DIR_Y[g_bfs_from[c]] * NAV_W)
                {
                    g_bfs_queue[length++] = c;
                }

                for(int k = 0; k < length / 2; ++k)
                {
                    bn::swap(g_bfs_queue[k], g_bfs_queue[length - 1 - k]);
                }

                // Pull it straight: from each corner, the farthest cell of the way an L reaches.
                int here = start;
                bool vertical = f.facing == F_UP || f.facing == F_DOWN;
                int i = 0;

                while(i < length && b.path_len < CORNERS - 1)
                {
                    int reach = i, how = DIR_X[g_bfs_from[g_bfs_queue[i]]] != 0 ? 1 : 2;

                    for(int k = bn::min(length - 1, i + pull); k > i; --k)
                    {
                        int l = l_clear(here, g_bfs_queue[k], vertical, avoid);

                        if(l)
                        {
                            reach = k;
                            how = l;
                            break;
                        }
                    }

                    int to = g_bfs_queue[reach];
                    int hc = CELLS.column[here], hr = CELLS.row[here], tc = CELLS.column[to], tr = CELLS.row[to];

                    if(hc != tc && hr != tr)
                    {
                        add_corner(b, how == 2 ? hc : tc, how == 2 ? tr : hr);
                        vertical = how == 1;
                    }
                    else
                    {
                        vertical = hc == tc;
                    }

                    add_corner(b, tc, tr);
                    here = to;
                    i = reach + 1;
                }

                b.path_whole = i >= length;

                // The last corner is the goal itself (not its cell's middle). The leg into it stays straight: the
                // corner before it moves the same few px.
                if(b.path_whole && b.path_len > 0)
                {
                    int last = b.path_len - 1;

                    if(last > 0)
                    {
                        if(b.corner_x[last - 1] == b.corner_x[last])
                        {
                            b.corner_x[last - 1] = short(b.goal_x);
                        }
                        else
                        {
                            b.corner_y[last - 1] = short(b.goal_y);
                        }
                    }

                    b.corner_x[last] = short(b.goal_x);
                    b.corner_y[last] = short(b.goal_y);
                }
            }

            mark_people(index, false);
        }

        void add_corner(brain& b, int column, int row)
        {
            int x = cell_center_x(column), y = cell_center_y(row);
            int n = b.path_len;

            // Two legs the same way in a row are one leg.
            if(n >= 2 && ((b.corner_x[n - 2] == b.corner_x[n - 1] && b.corner_x[n - 1] == x) ||
                          (b.corner_y[n - 2] == b.corner_y[n - 1] && b.corner_y[n - 1] == y)))
            {
                --n;
            }

            b.corner_x[n] = short(x);
            b.corner_y[n] = short(y);
            b.path_len = n + 1;
        }

        // The cells someone else stands in (walked round when planning a way).
        void mark_people(int index, bool on)
        {
            for(int j = 0; j < _fighters.size(); ++j)
            {
                const fighter& o = _fighters[j];

                if(j != index && o.active && (! o.out || ! on))
                {
                    g_people_cells[cell_at(o.x.round_integer(), o.y.round_integer())] = on;
                }
            }
        }

        void set_goal(brain& b, int x, int y)
        {
            b.goal_x = x;
            b.goal_y = y;
            b.need_path = true;
            b.through = false;
            b.path_len = 0;
            b.path_pos = 0;
            b.slide = 0;
        }

        bool at_goal(const fighter& f) const
        {
            return bn::abs(f.x.round_integer() - f.b.goal_x) <= 2 && bn::abs(f.y.round_integer() - f.b.goal_y) <= 2;
        }

        // Nearly there, but someone else stands on the spot: near enough (else the two would push and shove).
        bool near_taken_goal(int index) const
        {
            const fighter& f = _fighters[index];
            int gx = f.b.goal_x, gy = f.b.goal_y;

            if(bn::abs(f.x.round_integer() - gx) > 14 || bn::abs(f.y.round_integer() - gy) > 10)
            {
                return false;
            }

            for(int j = 0; j < _fighters.size(); ++j)
            {
                const fighter& o = _fighters[j];

                if(j != index && o.active && ! o.out && bn::abs(o.x.round_integer() - gx) < 10 &&
                   bn::abs(o.y.round_integer() - gy) < 8)
                {
                    return true;
                }
            }

            return false;
        }

        // Walks along the path to the goal, one straight leg at a time: it finishes a leg before it turns.
        // Returns false once there (nothing pressed).
        bool follow(int index, pad& p)
        {
            fighter& f = _fighters[index];
            brain& b = f.b;

            if(at_goal(f) || near_taken_goal(index))
            {
                return false;
            }

            if(b.need_path)
            {
                if(_paths_this_frame >= PATHS_PER_FRAME)
                {
                    return true;        // plans next frame (stands still a moment)
                }

                find_path(index);

                if(b.through)
                {
                    return true;        // (Endless) searches again next frame
                }
            }

            int fx = f.x.round_integer(), fy = f.y.round_integer();

            while(b.path_pos < b.path_len)
            {
                bool last = b.path_pos == b.path_len - 1 && b.path_whole;
                int dx = b.corner_x[b.path_pos] - fx, dy = b.corner_y[b.path_pos] - fy;
                int slack = last ? 2 : LEG_SLACK;
                bool along_x = bn::abs(dx) > slack, along_y = bn::abs(dy) > slack;

                if(! along_x && ! along_y)
                {
                    if(last)
                    {
                        // A few px off the goal: the last little step (or there).
                        along_x = bn::abs(dx) > 2;
                        along_y = ! along_x && bn::abs(dy) > 2;

                        if(! along_x && ! along_y)
                        {
                            return false;
                        }
                    }
                    else
                    {
                        ++b.path_pos;
                        continue;
                    }
                }

                // Keep walking the way it faces while that still has a real way to go; else the other way (a few
                // px left to put right go last, so it doesn't step aside, overshoot and step back).
                bool facing_x = f.facing == F_LEFT || f.facing == F_RIGHT;
                bool go_x = along_x && along_y ? (facing_x ? bn::abs(dx) > PRECISE_STEP : bn::abs(dy) <= PRECISE_STEP) :
                                                 along_x;

                // (Both only a few px: the way it faces, or it would turn back and forth between the two. Battle
                // Royale keeps its old steps: its levels are tuned with them.)
                if(_mode == MODE_ENDLESS && f.cpu && along_x && along_y && bn::abs(dx) <= PRECISE_STEP &&
                   bn::abs(dy) <= PRECISE_STEP)
                {
                    go_x = facing_x;
                }

                if(go_x)
                {
                    p.dx = sign(dx);
                }
                else
                {
                    p.dy = sign(dy);
                }

                b.precise = bn::abs(go_x ? dx : dy) <= PRECISE_STEP;
                return true;
            }

            if(b.path_len == 0 || b.path_whole)
            {
                // No way there (the search failed; decide() picks another spot): straight at it, keeping the way
                // it faces while that still gets it nearer.
                int dx = b.goal_x - fx, dy = b.goal_y - fy;
                bool facing_x = f.facing == F_LEFT || f.facing == F_RIGHT;
                bool go_x = bn::abs(dx) > 2 && (bn::abs(dy) <= 2 || facing_x);
                (go_x ? p.dx : p.dy) = go_x ? sign(dx) : sign(dy);
                b.precise = bn::abs(go_x ? dx : dy) <= PRECISE_STEP;
                return true;
            }

            b.need_path = true;     // the rest of a long way
            return true;
        }

        // ---------------------------------------------------------------- CPUs: picking spots
        // Someone it can see to go after (-1 if nobody): near ones first, you more (player_bias), not someone
        // blinking, and it sticks with its target a little.
        int pick_target(int index, const cpu_def& skill) const
        {
            const fighter& f = _fighters[index];
            int best = -1, best_score = 1 << 20;

            for(int j = 0; j < _fighters.size(); ++j)
            {
                if(! live_enemy(index, j) || ! sees_now(index, j))
                {
                    continue;
                }

                const fighter& o = _fighters[j];
                int score = (bn::abs(o.x - f.x) + bn::abs(o.y - f.y)).integer() + sb::rand_range(0, 24);

                if(! o.cpu)
                {
                    score -= skill.player_bias;

                    // Not everyone at once: enough of them on you already? Someone else, if there's anyone.
                    if(f.b.target != j && after_you(index) >= skill.max_on_you)
                    {
                        score += 400;
                    }
                }

                if(j == f.b.target)
                {
                    score -= 20;
                }

                if(o.invuln > 40)
                {
                    score += 70;
                }

                if(o.lives == 1)
                {
                    score -= 8;
                }

                if(score < best_score)
                {
                    best = j;
                    best_score = score;
                }
            }

            return best;
        }

        // How many other CPUs are after you (fighter 0) right now.
        int after_you(int index) const
        {
            int count = 0;

            for(int j = 1; j < _fighters.size(); ++j)
            {
                const fighter& o = _fighters[j];
                count += j != index && o.active && ! o.out && o.cpu && o.b.target == 0 && o.b.state == plan::ATTACK;
            }

            return count;
        }

        // How many other CPUs are on their way to where they last saw you (fighter 0).
        int hunting_you(int index) const
        {
            int count = 0;

            for(int j = 1; j < _fighters.size(); ++j)
            {
                const fighter& o = _fighters[j];
                count += j != index && o.active && ! o.out && o.cpu && o.b.target == 0 && o.b.state == plan::HUNT;
            }

            return count;
        }

        // Nobody in sight: the enemy it saw last (within its memory), -1 if none.
        int remembered_target(int index, const cpu_def& skill) const
        {
            const brain& b = _fighters[index].b;
            int best = -1, best_score = 1 << 20;

            for(int j = 0; j < _fighters.size(); ++j)
            {
                if(! live_enemy(index, j) || b.seen_frame[j] == 0)
                {
                    continue;
                }

                int age = _frame - b.seen_frame[j];

                if(age > skill.memory)
                {
                    continue;
                }

                int score = age - (_fighters[j].cpu ? 0 : skill.player_bias * 2);

                if(score < best_score)
                {
                    best = j;
                    best_score = score;
                }
            }

            if(best >= 0)
            {
                return best;
            }

            // Nothing fresh: the nearest place it last saw anyone (everyone was seen at the start). Someone who
            // hides in one place all round gets found; someone on the move doesn't. (No seeing through walls:
            // it only goes and looks.)
            const fighter& f = _fighters[index];

            for(int j = 0; j < _fighters.size(); ++j)
            {
                if(! live_enemy(index, j) || b.seen_frame[j] == 0)
                {
                    continue;
                }

                int score = bn::abs(b.seen_x[j] - f.x.round_integer()) + bn::abs(b.seen_y[j] - f.y.round_integer()) -
                            (_fighters[j].cpu ? 0 : skill.player_bias);

                if(score < best_score)
                {
                    best = j;
                    best_score = score;
                }
            }

            return best;
        }

        // How crowded a spot is: someone else standing near it.
        int crowd_cost(int index, int x, int y) const
        {
            int cost = 0;

            for(int j = 0; j < _fighters.size(); ++j)
            {
                const fighter& o = _fighters[j];

                if(j != index && o.active && ! o.out &&
                   bn::abs(o.x.round_integer() - x) + bn::abs(o.y.round_integer() - y) < 18)
                {
                    cost += 40;
                }
            }

            return cost;
        }

        // A spot in line with the target (same row or column), with nothing in between, within throwing range:
        // near is good, close but not too close is good, and with `flank` not right in front of the target.
        bool firing_spot(int index, int target, const cpu_def& skill, bool new_spot, point& spot) const
        {
            const fighter& f = _fighters[index];
            const fighter& t = _fighters[target];
            int fx = f.x.round_integer(), fy = f.y.round_integer();
            int tx = t.x.round_integer(), ty = t.y.round_integer();
            int best_cost = 1 << 20;

            for(int dir = 0; dir < 4; ++dir)
            {
                for(int d = 16; d <= 112; d += 8)
                {
                    int sx = tx + DIR_X[dir] * d, sy = ty + DIR_Y[dir] * d;

                    if(blocked(sx, sy))
                    {
                        break;      // a wall or the edge: nothing behind it is in line any more
                    }

                    int cost = bn::abs(sx - fx) + bn::abs(sy - fy) + bn::abs(d - 44) / 2;

                    if(d > SHORT_RANGE - 12)
                    {
                        cost += 12;     // needs a charged throw
                    }

                    if(d < 24)
                    {
                        cost += 400;    // too close: only when walls leave nothing else (a narrow gap)
                    }

                    if(skill.flank && t.facing == dir)
                    {
                        cost += 48;     // right in front of them: they can throw back at once
                    }

                    if(new_spot && bn::abs(sx - fx) + bn::abs(sy - fy) < 12)
                    {
                        cost += 40;     // just threw from here: move
                    }

                    cost += crowd_cost(index, sx, sy);

                    if(cost < best_cost)
                    {
                        best_cost = cost;
                        spot = { sx, sy };
                    }
                }
            }

            return best_cost < (1 << 20);
        }

        // A spot behind a wall, out of the threat's sight, near by.
        bool cover_spot(int index, int threat, point& spot) const
        {
            const fighter& f = _fighters[index];
            int fx = f.x.round_integer(), fy = f.y.round_integer();
            int tx = _fighters[threat].x.round_integer(), ty = _fighters[threat].y.round_integer();
            int best_cost = 1 << 20;

            for(const wall& w : _walls)
            {
                if(w.hp <= 0 || bn::abs(w.x - fx) + bn::abs(w.y - fy) > 100)
                {
                    continue;
                }

                int dx = w.x - tx, dy = w.y - ty;
                point candidates[2] = { { w.x + sign(dx) * (FOOT_W + WALL_W + 1), w.y },
                                        { w.x, w.y + sign(dy) * (FOOT_H + WALL_H + 1) } };

                for(int k = 0; k < 2; ++k)
                {
                    const point& c = candidates[k];

                    if((k == 0 && dx == 0) || (k == 1 && dy == 0) || blocked(c.x, c.y) ||
                       throw_clear(tx, ty - 4, c.x, c.y - 4))
                    {
                        continue;
                    }

                    int cost = bn::abs(c.x - fx) + bn::abs(c.y - fy) + crowd_cost(index, c.x, c.y);

                    if(cost < best_cost)
                    {
                        best_cost = cost;
                        spot = c;
                    }
                }
            }

            return best_cost < (1 << 20);
        }

        // A random open spot to walk to while looking for someone.
        point patrol_spot() const
        {
            for(int tries = 0; tries < 12; ++tries)
            {
                int c = sb::rand_range(0, NAV_CELLS - 1);

                if(! _nav[c])
                {
                    return { cell_center_x(c % NAV_W), cell_center_y(c / NAV_W) };
                }
            }

            return { 0, 30 };
        }

        // ---------------------------------------------------------------- CPUs: deciding
        void decide(int index, const cpu_def& skill)
        {
            fighter& f = _fighters[index];
            brain& b = f.b;
            look_around(index);
            int old_target = b.target;
            int target = pick_target(index, skill);
            bool new_spot = false;

            if(b.threw)
            {
                // After a throw: behind a wall for a while, or on to a new spot (a moving target is harder to hit).
                b.threw = false;
                int threat = target >= 0 ? target : b.target;
                point spot = {};

                if(threat >= 0 && live_enemy(index, threat) &&
                   sb::rand_range(0, 99) < skill.cover_percent + (f.lives == 1 ? 20 : 0) &&
                   cover_spot(index, threat, spot))
                {
                    b.state = plan::COVER;
                    b.plan_timer = COOLDOWN + skill.throw_gap / 2 + sb::rand_range(0, 30);
                    set_goal(b, spot.x, spot.y);
                    return;
                }

                new_spot = true;
            }

            // Battle Royale: you've been hiding without throwing? Any CPU (fighting someone far off, resting behind
            // a wall or looking round) stops and goes to where it last saw you (only where it saw you: it doesn't
            // know where you are now). A few at most, counting the ones already on you, so camping gets you found
            // but an active player isn't swarmed by everyone.
            if(_mode == MODE_ROYALE && target != 0 && live_enemy(index, 0) && b.seen_frame[0] > 0 &&
               _play_frames - _you_threw > skill.patience && after_you(index) + hunting_you(index) <= skill.max_on_you)
            {
                const fighter& t = _fighters[target >= 0 ? target : 0];
                int near = target >= 0 ? (bn::abs(t.x - f.x) + bn::abs(t.y - f.y)).integer() : 999;

                // (Hiding twice as long: it leaves even a near fight to come and look.)
                if(near > 56 || _play_frames - _you_threw > skill.patience * 2)
                {
                    if(b.state != plan::HUNT || b.target != 0 || b.goal_x != b.seen_x[0] || b.goal_y != b.seen_y[0])
                    {
                        set_goal(b, b.seen_x[0], b.seen_y[0]);
                    }

                    b.target = 0;
                    b.state = plan::HUNT;
                    return;
                }
            }

            if(b.state == plan::COVER && b.plan_timer > 0)
            {
                if(target >= 0)
                {
                    b.target = target;
                }

                return;
            }

            if(target >= 0)
            {
                const fighter& t = _fighters[target];
                int tx = t.x.round_integer(), ty = t.y.round_integer();

                if(target != old_target)
                {
                    b.react = bn::max(b.react, skill.reaction);
                    b.lined_up = false;
                    b.aim_axis = -1;
                    b.slide = 0;
                }

                b.target = target;

                bool no_way = ! b.need_path && b.path_len == 0 && ! b.path_whole;     // the last path search failed
                int moved = bn::abs(tx - b.planned_x) + bn::abs(ty - b.planned_y);
                int since = _frame - b.plan_frame;

                // A new spot only when the target has really moved (else it would turn back and forth).
                if(b.state != plan::ATTACK || target != old_target || new_spot || (no_way && since > 20) || b.arrived ||
                   moved > REPLAN_MOVE || (moved > REPLAN_MOVE / 2 && since > REPLAN_GAP))
                {
                    b.plan_frame = _frame;
                    b.arrived = false;
                    point spot = {};

                    if(firing_spot(index, target, skill, new_spot, spot))
                    {
                        set_goal(b, spot.x, spot.y);
                    }
                    else
                    {
                        set_goal(b, tx, ty);    // nowhere in line: walk towards them
                    }

                    b.planned_x = tx;
                    b.planned_y = ty;
                }

                b.state = plan::ATTACK;
                return;
            }

            int hunted = remembered_target(index, skill);

            if(hunted >= 0)
            {
                if(b.state != plan::HUNT || b.target != hunted || b.goal_x != b.seen_x[hunted] ||
                   b.goal_y != b.seen_y[hunted])
                {
                    set_goal(b, b.seen_x[hunted], b.seen_y[hunted]);
                }

                b.target = hunted;
                b.state = plan::HUNT;
                return;
            }

            b.target = -1;

            if(b.state != plan::PATROL || b.plan_timer == 0 || at_goal(f))
            {
                point spot = patrol_spot();
                set_goal(b, spot.x, spot.y);
                b.state = plan::PATROL;
                b.plan_timer = 240;
            }
        }

        // Where the target will be when a snowball thrown now gets there (lead), and the throw line to it.
        struct aim
        {
            bool vertical;      // throw up / down (line up x) or left / right (line up y)
            int along;          // px to the target along the throw
            int across;         // px off the line (what to walk to fix)
            int want;           // the facing for the throw
        };

        aim aim_at(const fighter& f, const fighter& t, const cpu_def& skill) const
        {
            int fx = f.x.round_integer(), fy = f.y.round_integer();
            int tx = t.x.round_integer(), ty = t.y.round_integer();
            int dx = tx - fx, dy = ty - fy;
            aim a;
            a.vertical = bn::abs(dx) <= bn::abs(dy);

            // Lining up on one line already: it keeps to it unless the other is clearly better (no flip-flopping
            // between throwing across and throwing down when the target is about as far both ways).
            if(f.b.aim_axis >= 0 && (f.b.aim_axis == 1) != a.vertical)
            {
                int keep_across = f.b.aim_axis == 1 ? bn::abs(dx) : bn::abs(dy);
                int keep_along = f.b.aim_axis == 1 ? bn::abs(dy) : bn::abs(dx);

                if(keep_along >= 16 && keep_across <= 24)
                {
                    a.vertical = f.b.aim_axis == 1;
                }
            }

            a.along = a.vertical ? bn::abs(dy) : bn::abs(dx);

            // Leading: only someone who has walked the same way for a while (where a zigzagger will be is a
            // guess, so it aims at where they are).
            if(skill.lead_percent > 0 && t.stun == 0 && t.steady < 12 && t.walk > 0)
            {
                // Zigzagging about: halfway to where they've been hanging about is the best guess.
                tx = (tx + t.mx.round_integer()) / 2;
                ty = (ty + t.my.round_integer()) / 2;
                dx = tx - fx;
                dy = ty - fy;
            }
            else if(skill.lead_percent > 0 && t.stun == 0 && t.steady >= 12)
            {
                // The flight (a CPU's quick throw: CPU_QUICK_SPEED, others about 2.5 px per frame), plus the rest
                // of the wind-up.
                bool cpu_quick = f.cpu && a.along + 14 <= SHORT_RANGE;
                int frames = (cpu_quick ? a.along * 10 / 19 : a.along * 2 / 5) +
                             bn::max(0, (f.cpu ? CPU_WINDUP : QUICK_WINDUP) - bn::max(0, f.charge));
                tx += bn::clamp((t.vx * frames).round_integer() * skill.lead_percent / 100, -28, 28);
                ty += bn::clamp((t.vy * frames).round_integer() * skill.lead_percent / 100, -28, 28);
                dx = tx - fx;
                dy = ty - fy;
            }

            a.across = a.vertical ? dx : dy;
            a.want = a.vertical ? (dy > 0 ? F_DOWN : F_UP) : (dx > 0 ? F_RIGHT : F_LEFT);
            return a;
        }

        // Nothing in the way of a throw from (x, y), straight ahead until it's level with the target.
        bool clear_shot(int x, int y, const aim& a, const fighter& t) const
        {
            return throw_clear(x + DIR_X[a.want] * 7, y + DIR_Y[a.want] * 4,
                               a.vertical ? x : t.x.round_integer(), a.vertical ? t.y.round_integer() : y);
        }

        // In line with the target with nothing in between and ready: turn to face them, or start the wind-up.
        bool try_throw(int index, const cpu_def& skill, pad& p)
        {
            fighter& f = _fighters[index];
            brain& b = f.b;

            if(b.target < 0 || ! live_enemy(index, b.target) || f.cooldown > 0 || b.gap > 0 || f.invuln > 0)
            {
                return false;       // (blinking: nobody can throw then, CPUs neither)
            }

            const fighter& t = _fighters[b.target];
            aim a = aim_at(f, t, skill);

            // Turning to face them takes a step their way, so it needs a little more room when it still has to
            // turn (else the step leaves it too close, it backs off, turns again... and never throws).
            int min_along = f.facing == a.want ? 4 : 12;

            if(bn::abs(a.across) > skill.slop || a.along < min_along || a.along > LONG_RANGE - 10)
            {
                b.lined_up = false;
                return false;
            }

            if(! clear_shot(f.x.round_integer(), f.y.round_integer(), a, t))
            {
                return false;
            }

            if(! b.lined_up)
            {
                b.lined_up = true;
                b.react = bn::max(b.react, skill.reaction / 2);
            }

            b.aim_axis = a.vertical ? 1 : 0;

            if(t.invuln > a.along / 2 + (f.cpu ? CPU_WINDUP : QUICK_WINDUP) + 6)
            {
                return false;       // still blinking when the snowball would get there
            }

            if(f.facing != a.want)
            {
                p.dx = DIR_X[a.want];       // one step their way turns to face them
                p.dy = DIR_Y[a.want];
                b.precise = true;
                return true;
            }

            if(b.react > 0)
            {
                return true;                // (stands still, facing them)
            }

            p.a = true;
            b.hold = hold_for(a.along, f.cpu);

            if(a.along > 36 && sb::rand_range(0, 99) < skill.charge_percent)
            {
                b.hold = bn::max(b.hold, CHARGE_FULL);     // a long, fast one
            }

            b.gap = skill.throw_gap + sb::rand_range(0, skill.throw_gap / 2);
            b.threw = true;
            b.think = bn::min(b.think, COOLDOWN / 2);
            return true;
        }

        // Near the line already: step sideways into it rather than walking to the planned spot.
        bool slide_into_line(int index, const cpu_def& skill, pad& p)
        {
            fighter& f = _fighters[index];
            brain& b = f.b;

            if(b.target < 0 || ! live_enemy(index, b.target) || ! can_see(f, _fighters[b.target]))
            {
                return false;
            }

            const fighter& t = _fighters[b.target];
            aim a = aim_at(f, t, skill);

            if(bn::abs(a.across) > 24 || a.along < 16 || a.along > 104)
            {
                return false;
            }

            int fx = f.x.round_integer(), fy = f.y.round_integer();
            int lx = a.vertical ? fx + a.across : fx, ly = a.vertical ? fy : fy + a.across;

            if(blocked(lx, ly) || ! throw_clear(lx, ly - 4, t.x.round_integer(), t.y.round_integer() - 4))
            {
                return false;
            }

            if(a.across != 0 && bn::abs(a.across) <= skill.slop && ! clear_shot(fx, fy, a, t) &&
               clear_shot(lx, ly, a, t))
            {
                // Near enough, but a wall's corner is in the way (a narrow gap): exactly into line, or it would
                // stand there for good. (A slide stops 1 px short.)
                return start_slide(f, a.vertical ? 1 : 0, (a.vertical ? lx : ly) + sign(a.across), 10) ?
                            keep_sliding(index, p) : true;
            }

            if(bn::abs(a.across) <= skill.slop)
            {
                // In line already: waiting to throw, it stays put; anything else, on to its spot.
                return f.cooldown > 0 || b.gap > 0;
            }

            if(! start_slide(f, a.vertical ? 1 : 0, a.vertical ? lx : ly, bn::abs(a.across) * 2 + 6))
            {
                return true;        // it just came the other way: it waits for them to come into line
            }

            return keep_sliding(index, p);
        }

        // Starts a step sideways to `to` along aim_axis `axis` (1: x, 0: y), unless that's straight back the way
        // its last slide went (the target zigzagging, or a lead that swings about): false, it waits instead.
        bool start_slide(fighter& f, int axis, int to, int frames)
        {
            brain& b = f.b;
            int dir = sign(to - (axis == 1 ? f.x.round_integer() : f.y.round_integer()));

            if(dir != 0 && dir == -b.slide_dir && axis == b.aim_axis && _frame - b.slide_frame < SLIDE_REST)
            {
                return false;
            }

            b.aim_axis = axis;
            b.slide_to = to;
            b.slide = frames;

            if(dir != b.slide_dir || _frame - b.slide_frame >= SLIDE_REST)
            {
                b.slide_frame = _frame;
            }

            b.slide_dir = dir;
            return true;
        }

        // A step sideways into the throwing line, kept up until it's there (or can't get further).
        bool keep_sliding(int index, pad& p)
        {
            fighter& f = _fighters[index];
            brain& b = f.b;

            if(b.slide <= 0 || b.aim_axis < 0)
            {
                b.slide = 0;
                return false;
            }

            --b.slide;
            int off = b.slide_to - (b.aim_axis == 1 ? f.x.round_integer() : f.y.round_integer());

            if(bn::abs(off) <= 1)
            {
                b.slide = 0;
                return false;
            }

            (b.aim_axis == 1 ? p.dx : p.dy) = sign(off);
            b.precise = bn::abs(off) <= PRECISE_STEP;
            return true;
        }

        // While winding up: keep lining up (each sideways step turns them, one step towards the target turns them
        // back), and let go once the throw is strong enough and they face the target.
        pad charging_pad(int index, const cpu_def& skill)
        {
            fighter& f = _fighters[index];
            brain& b = f.b;
            pad p;
            p.a = true;

            if(b.target < 0 || ! live_enemy(index, b.target))
            {
                p.a = f.charge < (f.cpu ? CPU_WINDUP : QUICK_WINDUP);
                return p;
            }

            const fighter& t = _fighters[b.target];
            aim a = aim_at(f, t, skill);
            bool on_line = bn::abs(a.across) <= skill.slop;

            if(f.charge >= b.hold && f.facing == a.want && (on_line || f.charge > b.hold + 40))
            {
                p.a = false;        // let go (and stand still this frame: the throw goes the way they face)
                return p;
            }

            if(keep_sliding(index, p))
            {
                return p;
            }

            if(bn::abs(a.across) > skill.slop && f.charge + 4 < b.hold + 40)
            {
                int s = sign(a.across);
                int fx = f.x.round_integer(), fy = f.y.round_integer();

                if(! blocked(a.vertical ? fx + s * 3 : fx, a.vertical ? fy : fy + s * 3) &&
                   start_slide(f, a.vertical ? 1 : 0, a.vertical ? fx + a.across : fy + a.across,
                               bn::abs(a.across) * 2 + 4))
                {
                    // Steps across into the line (committed, so it doesn't twitch), then turns back to throw.
                    if(keep_sliding(index, p))
                    {
                        return p;
                    }
                }
            }

            if(f.facing != a.want)
            {
                p.dx = DIR_X[a.want];
                p.dy = DIR_Y[a.want];
                b.precise = true;
            }

            return p;
        }

        // Starts a sidestep across the line of a throw (horizontal = the throw flies left/right), which comes from
        // (from_x, from_y).
        void plan_sidestep(fighter& f, bool horizontal, int delay, int from_x, int from_y)
        {
            brain& b = f.b;
            int fx = f.x.round_integer(), fy = f.y.round_integer();
            int s = sb::rand_range(0, 1) ? 1 : -1;

            if(f.cpu)
            {
                // Away from the line the snowball flies along. Right in the middle of it: on the way it's walking,
                // if that's across (fewer turns).
                int off = horizontal ? fy - from_y : fx - from_x;
                int on = horizontal ? DIR_Y[f.facing] : DIR_X[f.facing];
                s = bn::abs(off) > 1 ? sign(off) : on != 0 ? on : s;
            }

            int ax = horizontal ? 0 : s, ay = horizontal ? s : 0;

            if(blocked(fx + ax * 14, fy + ay * 14))
            {
                ax = -ax;
                ay = -ay;

                if(blocked(fx + ax * 14, fy + ay * 14))
                {
                    return;
                }
            }

            b.dodge_dx = ax;
            b.dodge_dy = ay;
            b.dodge_wait = bn::max(1, delay);
        }

        // A CPU's buttons for this frame: what it wants, then the rule that it moves like you (no jitter).
        pad cpu_pad(int index)
        {
            fighter& f = _fighters[index];
            brain& b = f.b;
            pad p = cpu_wants(index);

            // It never flips its way every few frames (see MIN_STEP). Dodges go at once. (The autopilot's bot
            // plays you, and you turn whenever you like: not it.)
            if((p.dx != 0 || p.dy != 0) && b.dodge == 0 && f.stun == 0 && f.cpu)
            {
                int dir = p.dx < 0 ? F_LEFT : p.dx > 0 ? F_RIGHT : p.dy < 0 ? F_UP : F_DOWN;

                if(dir != f.facing)
                {
                    int fx = f.x.round_integer(), fy = f.y.round_integer();

                    if(f.walk > 0 && f.steady + 1 < MIN_STEP && ! b.step_precise &&
                       ! blocked(fx + DIR_X[f.facing] * 2, fy + DIR_Y[f.facing] * 2))
                    {
                        // A step just started: it finishes it rather than turning off at once.
                        p.dx = DIR_X[f.facing];
                        p.dy = DIR_Y[f.facing];
                    }
                    else
                    {
                        // Just turned (or turned right round)? It stands still a moment rather than turning again.
                        bool reverse = DIR_X[dir] == -DIR_X[f.facing] && DIR_Y[dir] == -DIR_Y[f.facing];

                        if(_frame - b.face_frame < (reverse ? REVERSE_HOLD : TURN_HOLD))
                        {
                            p.dx = 0;
                            p.dy = 0;
                        }
                    }
                }
            }

            if(p.dx != 0 || p.dy != 0)
            {
                int dir = p.dx < 0 ? F_LEFT : p.dx > 0 ? F_RIGHT : p.dy < 0 ? F_UP : F_DOWN;

                if(dir != f.facing && f.stun == 0)
                {
                    b.face_frame = _frame;
                }

                if(dir != f.facing || f.walk == 0)
                {
                    b.step_precise = b.precise;     // a new step: a last little one isn't stretched
                }
            }

            // Stuck against something: walk round it for a moment, then plan the way again.
            if(p.dx != 0 || p.dy != 0)
            {
                bool moved = bn::abs(f.vx) + bn::abs(f.vy) > bn::fixed(0.2);
                b.still = moved ? 0 : b.still + 1;

                if(b.still > 12)
                {
                    b.still = 0;
                    int s = sb::rand_range(0, 1) ? 1 : -1;
                    b.detour = 10;
                    b.detour_dx = p.dy != 0 ? s : 0;
                    b.detour_dy = p.dy != 0 ? 0 : s;
                    b.need_path = true;
                }
            }
            else
            {
                b.still = 0;
            }

            return p;
        }

        // ---------------------------------------------------------------- Endless: the four ways to move
        // (decision 0114). Everyone walks, throws and looks round as in Battle Royale; only where they go is
        // different per type. They know where you are when they see you, and for a moment after (SIGHTING).

        // The corner a newcomer calls its own: its type's, or the next one nobody has.
        int free_corner(int index, int wanted) const
        {
            for(int k = 0; k < 4; ++k)
            {
                int corner = (wanted + k) % 4;
                bool taken = false;

                for(int j = 1; j < _fighters.size(); ++j)
                {
                    taken |= j != index && _fighters[j].active && ! _fighters[j].out && _fighters[j].b.corner == corner;
                }

                if(! taken)
                {
                    return corner;
                }
            }

            return wanted;
        }

        // Off to its corner (you're there: the one across). It picks an open cell there with nobody in it.
        void retreat(int index)
        {
            brain& b = _fighters[index].b;
            int corner = b.corner;
            const fighter& you = _fighters[0];

            if(bn::abs(corner_x(corner) - you.x.round_integer()) + bn::abs(corner_y(corner) - you.y.round_integer()) < 72)
            {
                corner ^= 1;
            }

            int x = corner_x(corner), y = corner_y(corner);
            int side = corner & 1 ? -1 : 1, down = corner & 2 ? -1 : 1;
            point best = { x, y };
            int best_cost = 1 << 20;

            for(int r = 0; r < 6; ++r)
            {
                for(int c = 0; c < 6; ++c)
                {
                    int cell = cell_at(x + side * c * CELL, y + down * r * CELL);
                    int cost = (r + c) * CELL;

                    if(cost >= best_cost || _nav[cell])
                    {
                        continue;
                    }

                    int cx = cell_center_x(CELLS.column[cell]), cy = cell_center_y(CELLS.row[cell]);
                    cost += crowd_cost(index, cx, cy);

                    for(int j = 1; j < _fighters.size(); ++j)
                    {
                        const fighter& o = _fighters[j];

                        if(j != index && o.active && o.b.state == plan::RETREAT &&
                           bn::abs(o.b.goal_x - cx) + bn::abs(o.b.goal_y - cy) < 20)
                        {
                            cost += 40;     // somebody else is going there
                        }
                    }

                    if(cost < best_cost)
                    {
                        best_cost = cost;
                        best = { cx, cy };
                    }
                }
            }

            b.state = plan::RETREAT;
            b.plan_timer = b.type == move_type::SHY ? SHY_RUN : 0;
            b.round = false;
            b.waited = 0;
            set_goal(b, best.x, best.y);
        }

        static int corner_x(int corner)
        {
            return corner & 1 ? FIELD_RIGHT - 12 : FIELD_LEFT + 12;
        }

        static int corner_y(int corner)
        {
            return corner & 2 ? FIELD_BOTTOM - 8 : FIELD_TOP + 8;
        }

        void decide_endless(int index, const cpu_def& skill)
        {
            fighter& f = _fighters[index];
            brain& b = f.b;

            if(! live_enemy(index, 0))
            {
                return;
            }

            // One plan or one path search a frame, for all of them (the CPU budget).
            if(_paths_this_frame >= PATHS_PER_FRAME)
            {
                b.think = 1;
                return;
            }

            look_around(index);
            bool sees = sees_now(index, 0);

            if(sees)
            {
                b.seen_dir = _fighters[0].facing;
                b.trailed = false;
            }

            if(b.target != 0)
            {
                b.target = 0;
                b.react = bn::max(b.react, skill.reaction);
            }

            if(b.state == plan::RETREAT)
            {
                return;         // (act_endless() ends it)
            }

            int kx = b.seen_x[0], ky = b.seen_y[0];
            int near = bn::abs(kx - f.x.round_integer()) + bn::abs(ky - f.y.round_integer());
            bool new_spot = b.threw;
            b.threw = false;

            if(_breather > 0 || (b.type == move_type::SHY && (new_spot || (sees && near < SHY_NEAR))))
            {
                ++_paths_this_frame;
                retreat(index);
                return;
            }

            if(b.arrived && ! sees && b.state == plan::ATTACK)
            {
                b.seen_frame[0] = bn::min(b.seen_frame[0], bn::max(1, _frame - SIGHTING - 1));     // not there: go and look
            }

            if(b.seen_frame[0] > 0 && _frame - b.seen_frame[0] <= SIGHTING)
            {
                bool no_way = ! b.need_path && b.path_len == 0 && ! b.path_whole;
                int moved = bn::abs(kx - b.planned_x) + bn::abs(ky - b.planned_y);
                int since = _frame - b.plan_frame;
                bool waiting = b.waited > 0 && b.waited < AMBUSH_WAIT && still_ahead(f);

                if(b.state != plan::ATTACK || new_spot || (no_way && since > 20) || b.arrived ||
                   (! waiting && ((since > CHASE_GAP && moved > REPLAN_MOVE) ||
                                   (since > CHASE_GAP * 2 && moved > REPLAN_MOVE / 2))))
                {
                    b.plan_frame = _frame;
                    b.planned_x = kx;
                    b.planned_y = ky;
                    ++_paths_this_frame;
                    plan_approach(index, new_spot || b.arrived);
                    b.arrived = false;
                    b.waited = 0;
                }

                b.state = plan::ATTACK;
                return;
            }

            b.waited = 0;
            b.round = false;
            b.arrived = false;

            if(b.seen_frame[0] > 0)
            {
                if(b.state != plan::HUNT || b.goal_x != kx || b.goal_y != ky)
                {
                    set_goal(b, kx, ky);
                }

                b.state = plan::HUNT;
                return;
            }

            if(b.state != plan::PATROL || b.plan_timer == 0 || at_goal(f))
            {
                ++_paths_this_frame;

                // Somewhere none of them can see: that's where you are (hiding in a nook gets you found).
                point spot = patrol_spot();

                for(int tries = 0; tries < 6 && they_see(spot); ++tries)
                {
                    spot = patrol_spot();
                }

                set_goal(b, spot.x, spot.y);
                b.state = plan::PATROL;
                b.plan_timer = 240;
            }
        }

        // Can any of them see this spot?
        bool they_see(const point& spot) const
        {
            for(int j = 1; j < _fighters.size(); ++j)
            {
                const fighter& o = _fighters[j];

                if(o.active && ! o.out &&
                   line_clear(o.x.round_integer(), o.y.round_integer() - 4, spot.x, spot.y - 4))
                {
                    return true;
                }
            }

            return false;
        }

        // It looked round a moment ago and saw you.
        bool sees_lately(const brain& b) const
        {
            return _frame - b.seen_frame[0] <= 30;
        }

        // An ambusher's spot is still in front of where you're going.
        bool still_ahead(const fighter& f) const
        {
            const brain& b = f.b;
            int dx = f.x.round_integer() - b.seen_x[0], dy = f.y.round_integer() - b.seen_y[0];
            return dx * DIR_X[b.seen_dir] + dy * DIR_Y[b.seen_dir] > 8;
        }

        // Picks where to go for a throw at you, by type, from where it last saw you: a spot in line with you (an
        // ambusher: with where you're heading), nothing in between.
        void plan_approach(int index, bool new_spot)
        {
            fighter& f = _fighters[index];
            brain& b = f.b;
            move_type type = b.patience == 0 ? move_type::CHASER : b.type;
            int fx = f.x.round_integer(), fy = f.y.round_integer();
            int kx = b.seen_x[0], ky = b.seen_y[0];
            int px = kx, py = ky;

            if(type == move_type::CHASER && ! new_spot && bn::abs(fx - kx) + bn::abs(fy - ky) > CHASE_NEAR)
            {
                b.side = -1;
                b.round = false;
                set_goal(b, kx, ky);        // straight at you (it throws once it's near and in line)
                return;
            }

            int away_x = 0, away_y = 0, away = 1;

            if(type == move_type::AMBUSHER)
            {
                for(int d = 0; d < AMBUSH_AHEAD && ! blocked(px + DIR_X[b.seen_dir] * 8, py + DIR_Y[b.seen_dir] * 8); d += 8)
                {
                    px += DIR_X[b.seen_dir] * 8;
                    py += DIR_Y[b.seen_dir] * 8;
                }
            }
            else if(type == move_type::FLANKER)
            {
                // Opposite the others; alone: behind your back.
                for(int j = 1; j < _fighters.size(); ++j)
                {
                    const fighter& o = _fighters[j];

                    if(j != index && o.active && ! o.out)
                    {
                        away_x -= o.x.round_integer() - kx;
                        away_y -= o.y.round_integer() - ky;
                    }
                }

                if(bn::abs(away_x) + bn::abs(away_y) < 16)
                {
                    away_x = -DIR_X[b.seen_dir] * 16;
                    away_y = -DIR_Y[b.seen_dir] * 16;
                }

                away = bn::abs(away_x) + bn::abs(away_y);
                b.away_x = away_x;
                b.away_y = away_y;
            }

            int want = TYPE_RANGE[int(type)];
            int best_cost = 1 << 20;
            int side = -1;
            point spot = { kx, ky };            // nowhere in line: walk towards you

            for(int dir = 0; dir < 4; ++dir)
            {
                int dir_cost = 0;

                if(type == move_type::AMBUSHER)
                {
                    dir_cost = dir == b.seen_dir ? 0 : DIR_X[dir] == -DIR_X[b.seen_dir] &&
                                                       DIR_Y[dir] == -DIR_Y[b.seen_dir] ? 200 : 40;
                }
                else if(type == move_type::FLANKER)
                {
                    dir_cost = 120 - 120 * (DIR_X[dir] * away_x + DIR_Y[dir] * away_y) / away;
                }

                // It keeps to the side it's going to. Been there (it threw, or got no throw)? Another one: round you,
                // not back and forth.
                if(new_spot ? dir == b.side : b.side >= 0 && dir != b.side)
                {
                    dir_cost += new_spot ? 70 : 24;
                }

                for(int d = 16; d <= 96; d += 8)
                {
                    int sx = px + DIR_X[dir] * d, sy = py + DIR_Y[dir] * d;

                    if(blocked(sx, sy))
                    {
                        break;
                    }

                    // How near is up to it: no little step back or forth for that.
                    (DIR_X[dir] != 0 ? sx : sy) += near_enough(DIR_X[dir] != 0 ? fx - sx : fy - sy);

                    if(blocked(sx, sy))
                    {
                        continue;
                    }

                    int walk = bn::abs(sx - fx) + bn::abs(sy - fy);
                    int cost = dir_cost + bn::abs(d - want) + (type == move_type::FLANKER ? walk / 4 :
                                                               type == move_type::AMBUSHER ? walk / 2 : walk);

                    if(d < 24)
                    {
                        cost += 400;    // too close: only when walls leave nothing else (a narrow gap)
                    }

                    if(new_spot && walk < 12)
                    {
                        cost += 70;
                    }

                    if(cost >= best_cost)
                    {
                        continue;
                    }

                    cost += crowd_cost(index, sx, sy);

                    if(cost < best_cost)
                    {
                        best_cost = cost;
                        spot = { sx, sy };
                        side = dir;
                    }
                }
            }

            b.side = side;

            // A flanker on the wrong side of you goes wide round you first, not past you.
            b.round = false;

            if(type == move_type::FLANKER)
            {
                int rx = fx - kx, ry = fy - ky, gx = spot.x - kx, gy = spot.y - ky;

                if((rx * gx + ry * gy) * 4 < -(bn::abs(rx) + bn::abs(ry)) * (bn::abs(gx) + bn::abs(gy)))
                {
                    b.round = way_round(f, gx != 0 && bn::abs(gx) >= bn::abs(gy), spot);
                }
            }

            set_goal(b, spot.x, spot.y);
        }

        static int near_enough(int off)
        {
            return bn::abs(off) <= PRECISE_STEP ? off : 0;
        }

        // The place wide of you (above / below you for `across`, else left / right) a flanker goes round by: on its
        // own side if there's room. False if there's none.
        bool way_round(const fighter& f, bool across, point& spot) const
        {
            int kx = f.b.seen_x[0], ky = f.b.seen_y[0];
            int own = across ? (f.y.round_integer() < ky ? -1 : 1) : (f.x.round_integer() < kx ? -1 : 1);

            for(int side : { own, -own })
            {
                for(int d = across ? FLANK_Y : FLANK_X; d >= 28; d -= 8)
                {
                    int x = across ? kx : kx + side * d, y = across ? ky + side * d : ky;

                    if(! blocked(x, y))
                    {
                        spot = { x, y };
                        return true;
                    }
                }
            }

            return false;
        }

        // May it throw from where it is now? (Its type's way of coming at you; out of patience, or you're right
        // next to it: yes.)
        bool ready_to_throw(const fighter& f, int near) const
        {
            const brain& b = f.b;

            if(b.patience == 0 || near <= CLOSE)
            {
                return near <= 112;
            }

            switch(b.type)
            {
            case move_type::CHASER:     return near <= 80;
            case move_type::AMBUSHER:   return (b.waited > 0 || near <= 64) && still_ahead(f);
            case move_type::FLANKER:    return ! b.round && near <= 88 && on_far_side(f);
            default:                    return near <= 104;
            }
        }

        // A flanker has you between itself and the side the others are on.
        bool on_far_side(const fighter& f) const
        {
            return (f.x.round_integer() - f.b.seen_x[0]) * f.b.away_x +
                   (f.y.round_integer() - f.b.seen_y[0]) * f.b.away_y > 0;
        }

        // try_throw(), but not all of them at the same moment (ENDLESS_RAMP: volley).
        bool try_throw_endless(int index, const cpu_def& skill, pad& p)
        {
            brain& b = _fighters[index].b;
            bool lined_up = b.lined_up;

            if(_volley_wait > 0 || ! try_throw(index, skill, p))
            {
                return false;
            }

            if(b.lined_up && ! lined_up)
            {
                b.react = bn::max(b.react, _aim);
            }

            if(p.a)
            {
                _volley_wait = _volley;
                b.patience = PATIENCE;
            }

            return true;
        }

        void act_endless(int index, const cpu_def& skill, pad& p)
        {
            fighter& f = _fighters[index];
            brain& b = f.b;
            const fighter& you = _fighters[0];
            int near = bn::abs(you.x.round_integer() - f.x.round_integer()) +
                       bn::abs(you.y.round_integer() - f.y.round_integer());

            if(b.patience > 0 && b.state != plan::RETREAT)
            {
                --b.patience;
            }

            switch(b.state)
            {
            case plan::ATTACK:
            {
                SNOWBALL_SRC(3);
                bool ready = ready_to_throw(f, near);

                if(ready && try_throw_endless(index, skill, p))
                {
                    break;
                }

                SNOWBALL_SRC(4);

                if(keep_sliding(index, p))
                {
                    break;
                }

                // (Not while it can't throw yet: it keeps moving then. An ambusher lets you come to it first.)
                if(ready && b.gap == 0 && f.cooldown == 0 && _volley_wait == 0 &&
                   (b.type != move_type::AMBUSHER || b.patience == 0 || b.waited > 30) && slide_into_line(index, skill, p))
                {
                    break;
                }

                SNOWBALL_SRC(5);

                // (Coming straight at you, it stops short of you.)
                if((b.side < 0 && near <= TYPE_RANGE[0] && sees_lately(b)) || ! follow(index, p))
                {
                    if(b.type == move_type::AMBUSHER && b.patience > 0 && ++b.waited < AMBUSH_WAIT)
                    {
                        break;          // in its spot: it waits for you
                    }

                    b.arrived = true;
                    b.think = bn::min(b.think, 4);
                }
                break;
            }

            case plan::HUNT:
                SNOWBALL_SRC(5);

                if(! follow(index, p))
                {
                    // Not here any more: on the way you were going, then anywhere.
                    if(b.trailed)
                    {
                        b.seen_frame[0] = 0;
                    }

                    b.trailed = true;

                    for(int d = 0; d < 56 && ! blocked(b.seen_x[0] + DIR_X[b.seen_dir] * 8,
                                                       b.seen_y[0] + DIR_Y[b.seen_dir] * 8); d += 8)
                    {
                        b.seen_x[0] += DIR_X[b.seen_dir] * 8;
                        b.seen_y[0] += DIR_Y[b.seen_dir] * 8;
                    }

                    b.state = plan::NONE;
                    b.think = 0;
                }
                break;

            case plan::RETREAT:
                SNOWBALL_SRC(7);

                // You come after it: it throws back (a shy one only once it can't run any further).
                if(near <= CORNER_FIGHT && (b.type != move_type::SHY || at_goal(f)) &&
                   try_throw_endless(index, skill, p))
                {
                    break;
                }

                if(! follow(index, p))
                {
                    b.plan_timer = bn::min(b.plan_timer, SHY_REST);
                }

                if(_breather == 0 && b.plan_timer == 0)
                {
                    b.state = plan::NONE;
                    b.threw = false;
                    b.think = 0;
                }
                break;

            case plan::PATROL:
                SNOWBALL_SRC(5);

                if(! follow(index, p))
                {
                    b.plan_timer = 0;
                    b.think = 0;
                }
                break;

            default:
                break;
            }
        }

        pad cpu_wants(int index)
        {
            fighter& f = _fighters[index];
            brain& b = f.b;
            const cpu_def& skill = skill_of(f);
            pad p;
            b.precise = false;
            SNOWBALL_SRC(0);

            if(f.out || f.stun > 0)
            {
                return p;
            }

            if(b.gap > 0) { --b.gap; }
            if(b.react > 0) { --b.react; }
            if(b.plan_timer > 0) { --b.plan_timer; }

            if(f.charge >= 0)
            {
                SNOWBALL_SRC(6);
                return charging_pad(index, skill);
            }

            // Dodging: a snowball coming its way, or someone it can see winding up at it. Each is noticed once;
            // it may sidestep after a short reaction.
            if(b.dodge == 0 && b.dodge_wait == 0)
            {
                int threat = incoming_ball(index);

                if(threat >= 0 && threat != b.seen_ball)
                {
                    b.seen_ball = threat;

                    if(sb::rand_range(0, 99) < skill.dodge_percent)
                    {
                        plan_sidestep(f, DIR_X[_balls[threat].dir] != 0, 1 + skill.reaction / 4,
                                      _balls[threat].x.round_integer(), _balls[threat].y.round_integer());
                    }
                }
                else if(skill.sidestep_percent > 0)
                {
                    int thrower = aimed_windup(index);

                    if(thrower >= 0)
                    {
                        int key = thrower * 256 + (_fighters[thrower].throws & 255);

                        if(key != b.seen_windup)
                        {
                            b.seen_windup = key;

                            if(sb::rand_range(0, 99) < skill.sidestep_percent)
                            {
                                plan_sidestep(f, DIR_X[_fighters[thrower].facing] != 0, skill.reaction / 3,
                                              _fighters[thrower].x.round_integer(),
                                              _fighters[thrower].y.round_integer());
                            }
                        }
                    }
                }
            }

            if(b.dodge_wait > 0 && --b.dodge_wait == 0)
            {
                b.dodge = DODGE_FRAMES;
#ifdef SBT_SNOW_BOT
                b.dodged = _frame;
#endif
            }

            if(b.dodge > 0)
            {
                --b.dodge;
                b.settle = f.cpu ? DODGE_SETTLE : 0;
                SNOWBALL_SRC(1);
                p.dx = b.dodge_dx;
                p.dy = b.dodge_dy;
                return p;
            }

            if(b.settle > 0)
            {
                --b.settle;
                return p;
            }

            // Looking around now and then (each CPU on its own beat).
            if(--b.think <= 0)
            {
                b.think = skill.reaction / 2 + sb::rand_range(0, skill.reaction / 2) + 4;

                if(_mode == MODE_ENDLESS && f.cpu)
                {
                    decide_endless(index, skill);
                }
                else
                {
                    decide(index, skill);
                }
            }

            if(b.detour > 0)
            {
                --b.detour;
                SNOWBALL_SRC(2);
                p.dx = b.detour_dx;
                p.dy = b.detour_dy;
            }
            else if(_mode == MODE_ENDLESS && f.cpu)
            {
                act_endless(index, skill, p);
            }
            else
            {
                switch(b.state)
                {
                case plan::ATTACK:
                    SNOWBALL_SRC(3);

                    if(! try_throw(index, skill, p) && (SNOWBALL_SRC(4), ! keep_sliding(index, p)) &&
                       ! slide_into_line(index, skill, p) && (SNOWBALL_SRC(5), ! follow(index, p)))
                    {
                        b.arrived = true;
                        b.think = bn::min(b.think, 4);
                    }
                    break;

                case plan::COVER:
                    SNOWBALL_SRC(7);
                    // Behind the wall: a quick shot if the target walks into line, else wait there.
                    if(! try_throw(index, skill, p))
                    {
                        follow(index, p);
                    }

                    if(b.plan_timer == 0)
                    {
                        b.state = plan::NONE;
                        b.think = 0;
                    }
                    break;

                case plan::HUNT:
                    SNOWBALL_SRC(5);
                    if(! follow(index, p))
                    {
                        // Nobody here any more: forget them.
                        if(b.target >= 0)
                        {
                            b.seen_frame[b.target] = 0;
                        }

                        b.state = plan::NONE;
                        b.think = 0;
                    }
                    break;

                case plan::PATROL:
                    SNOWBALL_SRC(5);
                    if(! follow(index, p))
                    {
                        b.plan_timer = 0;
                        b.think = 0;
                    }
                    break;

                default:
                    break;
                }
            }

            return p;
        }

#ifdef SBT_SNOW_BOT
        // Autopilot test builds: the bot that plays you (SBT_SNOW_BOT_STYLE, see the top of the file).
        pad bot_pad(int index)
        {
            if(SBT_SNOW_BOT_STYLE == 1)
            {
                return pad();       // the camper: stands still, never throws
            }

            if(SBT_SNOW_BOT_STYLE == 5 || SBT_SNOW_BOT_STYLE == 6)
            {
                // The walker (to watch how the others move): strolls from place to place, stops a moment, never throws,
                // can't be hurt. 6: goes to the middle of the snow and stays there.
                fighter& w = _fighters[index];
                w.lives = LIVES;
                pad p;

                if(w.stun > 0 || w.b.plan_timer > 0)
                {
                    --w.b.plan_timer;
                }
                else if(w.b.goal_x == 0 || ! follow(index, p) || ++w.b.waited > 400)
                {
                    w.b.waited = 0;
                    point spot = patrol_spot();

                    for(int tries = 0; tries < 8 && (bn::abs(spot.x - w.x) + bn::abs(spot.y - w.y)).integer() > 72; ++tries)
                    {
                        spot = patrol_spot();
                    }

                    if(SBT_SNOW_BOT_STYLE == 6)
                    {
                        spot = { 40, 22 };
                    }

                    set_goal(w.b, spot.x, spot.y);
                    w.b.plan_timer = sb::rand_range(20, 100);
                }

                return p;
            }

            if(SBT_SNOW_BOT_STYLE == 2)
            {
                // The masher: a random direction, A and B every few frames.
                static pad mash;

                if(_frame % 8 == 0)
                {
                    int d = sb::rand_range(0, 4);
                    mash = pad();
                    mash.dx = d == 2 ? -1 : d == 3 ? 1 : 0;
                    mash.dy = d == 0 ? 1 : d == 1 ? -1 : 0;
                    mash.a = sb::rand_range(0, 1);
                    mash.b = sb::rand_range(0, 1);
                }

                return mash;
            }

            fighter& f = _fighters[index];
            brain& b = f.b;

            if(f.roll > 0)
            {
                return pad();
            }

            if(SBT_SNOW_BOT_STYLE == 4 && b.seen_ball >= 0 && ! _balls[b.seen_ball].active)
            {
                b.seen_ball = -1;
            }

            // It rolls out of the way where the CPUs sidestep, and out of a charge too.
            if(f.charge >= 0 && f.stun == 0 && f.roll_wait == 0)
            {
                int threat = incoming_ball(index);

                if(b.dodge_wait > 0)
                {
                    if(--b.dodge_wait == 0)
                    {
                        return roll_pad(f);
                    }
                }
                else if(threat >= 0 && threat != b.seen_ball)
                {
                    b.seen_ball = threat;

                    if(sb::rand_range(0, 99) < skill_of(f).dodge_percent)
                    {
                        plan_sidestep(f, DIR_X[_balls[threat].dir] != 0, 1 + skill_of(f).reaction / 4,
                                      _balls[threat].x.round_integer(), _balls[threat].y.round_integer());
                    }
                }
            }

            pad p = cpu_pad(index);

            if(b.dodge > 0 && f.charge < 0 && f.stun == 0 && f.roll_wait == 0)
            {
                return roll_pad(f);
            }

            // Endless's heart is there: go and get it (still dodging, and finishing a throw).
            if(_heart_timer > 0 && ! f.out && f.stun == 0 && f.charge < 0 && f.b.dodge == 0 && f.b.detour == 0)
            {
                if(f.b.goal_x != _heart_x || f.b.goal_y != _heart_y)
                {
                    set_goal(f.b, _heart_x, _heart_y);
                }

                pad way;

                if(follow(index, way))
                {
                    p = way;
                }
            }

            return p;
        }

        // The bot's dodge, as a roll.
        static pad roll_pad(fighter& f)
        {
            pad p;
            p.dx = f.b.dodge_dx;
            p.dy = f.b.dodge_dy;
            p.b = true;
            f.b.dodge = 0;
            return p;
        }
#endif

        // ---------------------------------------------------------------- snowballs
        void update_balls()
        {
            for(ball& b : _balls)
            {
                // Two half steps, so a fast snowball never skips over someone.
                for(int half = 0; half < 2 && b.active; ++half)
                {
                    bn::fixed d = b.speed / 2;
                    b.x += d * DIR_X[b.dir];
                    b.y += d * DIR_Y[b.dir];
                    b.travelled += d;
                    int left = b.range - b.travelled.integer();
                    b.height = left >= BALL_DROP ? BALL_HEIGHT : bn::max(0, BALL_HEIGHT * left / BALL_DROP);
                    int bx = b.x.round_integer(), by = b.y.round_integer();

                    bool landing = left <= 0 || bx < FIELD_LEFT - 4 || bx > FIELD_RIGHT + 4 ||
                                   by < FIELD_TOP - 4 || by > FIELD_BOTTOM + 4;

                    // Every snowball that touches a wall knocks it, a tap or a charged one, near or far (even one
                    // that comes down on it), so the wall goes first (see hit_wall()).
                    if(hit_wall(b, bx, by, landing))
                    {
                        continue;
                    }

                    if(landing)
                    {
                        land(b, bx, by, false);
                    }
                    else
                    {
                        hit_fighter(b, bx, by);
                    }
                }
            }
        }

        void land(ball& b, int x, int y, bool in_air)
        {
#ifdef SBT_SNOW_BOT
            if(b.aimed > 0 && ! b.hit)
            {
                bool dodged = _fighters[b.aimed].b.dodged >= _press_frame;
                _aimed_dodged += dodged;
                _free_dodged += dodged && b.aimed_free;
            }
#endif
            b.active = false;
            b.sprite.reset();
            b.shadow.reset();
            _order_dirty = true;
            show_splat(x, in_air ? y - b.height : y - 1, in_air);
        }

        // A snowball with its shadow at (bx, by) hits a wall block when (Adam saw walls that didn't break: the
        // dev test -DSBT_SNOW_WALL_AUDIT throws at a block from every distance, row and direction):
        //   * its shadow is on the block's footprint, or
        //   * it's drawn touching the block (ball_overlaps_wall()) while level with it (shadow within WALL_LEVEL
        //     of its middle row: past its sides, or just in front of it where nobody can stand), or
        //   * it's drawn touching the block where it comes down (`landing`: also just in front or behind).
        // One drawn over the block while its shadow is where people stand flies past in front of it (drawn in
        // front) or behind it (drawn behind, out of sight), as people walk past it.
        bool hit_wall(ball& b, int bx, int by, bool landing)
        {
            int drawn_y = by - b.height - 1;    // where render() draws the snowball

            for(wall& w : _walls)
            {
                if(w.hp <= 0)
                {
                    continue;
                }

                bool on_footprint = bn::abs(bx - w.x) <= WALL_W && bn::abs(by - w.y) <= WALL_H;

                if(on_footprint || ((landing || bn::abs(by - w.y) <= WALL_LEVEL) &&
                                    ball_overlaps_wall(bx, drawn_y, w.x, w.y)))
                {
                    land(b, bx, by, true);
                    --w.hp;
                    int look = w.hp >= WALL_HP ? 0 : w.hp == 1 ? 2 : 3;     // whole, badly cracked, rubble
                    w.sprite.set_tiles(bn::sprite_items::snowball_wall.tiles_item(), look);

                    if(w.hp == 0)
                    {
                        w.down_frames = 0;
                        w.sprite.set_z_order(Z_GROUND);     // rubble: you walk over it
                        _order_dirty = true;
                        refresh_nav(w);
                        sb::sfx(bn::sound_items::sfx_crash);
                    }

                    return true;
                }
            }

            return false;
        }

        bool hit_fighter(ball& b, int bx, int by)
        {
            for(int i = 0; i < _fighters.size(); ++i)
            {
                fighter& f = _fighters[i];

                if(! f.active || f.team == b.team || f.out || f.invuln > 0 ||
                   bn::abs(bx - f.x.round_integer()) > BODY_W || bn::abs(by - f.y.round_integer()) > BODY_H)
                {
                    continue;
                }

                int owner = b.owner;
#ifdef SBT_SNOW_HITLOG
                if(i == 0)
                {
                    const fighter& o = _fighters[owner];
                    BN_LOG("HIT you by ", owner, " t ", _play_frames, " dist ", b.travelled.integer(), " speed x10 ",
                           (b.speed * 10).integer(), " you charge ", f.charge, " walk ", f.walk, " steady ", f.steady,
                           " roll ", f.roll, " plan ", int(f.b.state), " their plan ", int(o.b.state), " on you ", after_you(-1));
                }
#endif
#ifdef SBT_SNOW_BOT
                b.hit = true;
                _aimed_hits += b.aimed > 0;
#endif
                land(b, bx, by, true);
                hurt(i, b.dir);

                if(owner >= 0 && _fighters[owner].active && _fighters[owner].team == b.team)
                {
                    ++_fighters[owner].hits;

                    if(! _fighters[owner].cpu)
                    {
                        sb::sfx(bn::sound_items::sfx_pp_perfect);
                        _heart_count += _fighters[owner].lives < LIVES && _heart_timer == 0;
                    }
                }

                return true;
            }

            return false;
        }

        void hurt(int index, int dir)
        {
            fighter& f = _fighters[index];
            --f.lives;
            f.invuln = HIT_INVULN;
            f.stun = HIT_STUN;
            f.flash = HIT_FLASH;
            f.charge = -1;
            f.pose = 0;
            f.cooldown = bn::max(f.cooldown, 10);

            if(f.roll > 0)
            {
                f.roll = 0;         // hit in mid-roll: it ends there
                f.roll_wait = ROLL_COOLDOWN;
            }

            f.b.dodge = 0;
            f.b.dodge_wait = 0;
            f.b.detour = 0;
            f.b.slide = 0;
            f.b.aim_axis = -1;

            for(int k = 0; k < KNOCKBACK; ++k)
            {
                move(f, DIR_X[dir], DIR_Y[dir]);
            }

            if(! f.cpu)
            {
                sb::sfx(bn::sound_items::sfx_hurt);
            }

            if(f.lives <= 0)
            {
                f.out = true;
                f.out_now = true;       // its place is given at the end of the frame (resolve_outs())
                f.out_timer = OUT_SHOW;
                f.invuln = 0;
                f.stun = 0;
            }
        }

        int alive_count() const
        {
            int count = 0;

            for(const fighter& f : _fighters)
            {
                count += f.active && ! f.out;
            }

            return count;
        }

        // Everyone knocked out in the same frame shares a place: the best one left for them. If that would be 1st
        // (the last two knocked each other out), it's 2nd: nobody won.
        void resolve_outs()
        {
            int place = alive_count() + 1;

            for(fighter& f : _fighters)
            {
                if(f.out_now)
                {
                    f.out_now = false;
                    f.place = bn::max(2, place);
                }
            }
        }

        void show_splat(int x, int y, bool in_air)
        {
            splat* pick = &_splats[0];

            for(splat& s : _splats)
            {
                if(s.timer < pick->timer)
                {
                    pick = &s;
                }
            }

            pick->timer = 18;

            if(! pick->sprite)
            {
                pick->sprite = bn::sprite_items::snowball_splat.create_sprite(0, 0, 0);
                pick->sprite->set_bg_priority(2);
            }

            pick->sprite->set_position(x, y);
            pick->sprite->set_z_order(in_air ? Z_AIR : Z_GROUND);
            pick->sprite->set_tiles(bn::sprite_items::snowball_splat.tiles_item(), 0);
            pick->sprite->set_visible(! _scene_hidden);
        }

        void update_splats()
        {
            for(splat& s : _splats)
            {
                if(s.timer > 0)
                {
                    --s.timer;

                    if(s.timer == 0)
                    {
                        s.sprite.reset();
                    }
                    else if(s.timer == 12 || s.timer == 6)
                    {
                        s.sprite->set_tiles(bn::sprite_items::snowball_splat.tiles_item(), s.timer == 12 ? 1 : 2);
                    }
                }
            }
        }

        void sudden_death()
        {
            for(wall& w : _walls)
            {
                if(w.hp > 0)
                {
                    w.hp = 0;
                    w.sprite.set_tiles(bn::sprite_items::snowball_wall.tiles_item(), 3);
                    w.sprite.set_z_order(Z_GROUND);
                }
            }

            build_nav();
            _order_dirty = true;
            sb::sfx(bn::sound_items::sfx_crash);
            show_banner("The walls fall!", sb::text_color::YELLOW, 90);
        }

        // ---------------------------------------------------------------- Endless
        // How many are after you at a score: 2, then up to 5.
        static int endless_people(int score)
        {
            return score >= ENDLESS_FIVE ? 5 : score >= ENDLESS_FOUR ? 4 : score >= ENDLESS_THREE ? 3 : 2;
        }

        // How they play at a score: ENDLESS_RAMP, blended.
        void endless_ramp(int score)
        {
            if(score == _endless_score)
            {
                return;
            }

            _endless_score = score;
            int row = 0;

            while(row < ENDLESS_ROWS - 2 && score >= ENDLESS_RAMP[row + 1].hits)
            {
                ++row;
            }

            const endless_def& a = ENDLESS_RAMP[row];
            const endless_def& b = ENDLESS_RAMP[row + 1];
            int span = b.hits - a.hits, at = bn::min(score - a.hits, span);
            auto blend = [span, at](int from, int to) { return from + (to - from) * at / span; };
            _endless.reaction = blend(a.reaction, b.reaction);
            _endless.dodge_percent = blend(a.dodge_percent, b.dodge_percent);
            _endless.sidestep_percent = blend(a.sidestep_percent, b.sidestep_percent);
            _endless.throw_gap = blend(a.throw_gap, b.throw_gap);
            _endless.lead_percent = blend(a.lead_percent, b.lead_percent);
            _endless.charge_percent = blend(a.charge_percent, b.charge_percent);
            _aim = blend(a.aim, b.aim);
            _volley = blend(a.volley, b.volley);
            _breather_every = blend(a.breather_every, b.breather_every);
            _breather_length = blend(a.breather, b.breather);
        }

        // Every so often everybody backs off to their own corner for a moment, then comes again.
        void update_breather()
        {
            if(_breather > 0)
            {
                --_breather;
                return;
            }

            if(--_breather_wait > 0)
            {
                return;
            }

            _breather = _breather_length;
            _breather_wait = _breather_every;

            for(int i = 1; i < _fighters.size(); ++i)
            {
                _fighters[i].b.think = bn::min(_fighters[i].b.think, i * 2);    // now (not all in one frame: CPU time)
            }
        }

        void endless_update()
        {
            int score = _fighters[0].hits + ENDLESS_START;
            endless_ramp(score);
            update_breather();

            if(_volley_wait > 0)
            {
                --_volley_wait;
            }

            // Knocked-out people leave once they've lain in the snow for a moment.
            int in_arena = 0;

            for(int i = 1; i < _fighters.size(); ++i)
            {
                fighter& f = _fighters[i];

                if(f.active && f.out && f.out_timer == 0)
                {
                    f.body.reset();
                    f.held.reset();
                    f.active = false;
                    _last_out[1] = _last_out[0];
                    _last_out[0] = f.who;
                    _order_dirty = true;
                }

                in_arena += f.active;
            }

            if(_respawn_timer > 0)
            {
                --_respawn_timer;
            }

            update_heart();

            if(in_arena < endless_people(score) && _respawn_timer == 0)
            {
                walk_in();
                _respawn_timer = ENDLESS_RESPAWN;
            }

            // Broken walls are built again after a while (if nobody stands there).
            for(wall& w : _walls)
            {
                if(w.hp > 0 || w.x == NO_WALL || ++w.down_frames < WALL_REGROW)
                {
                    continue;
                }

                bool clear = true;

                for(const fighter& f : _fighters)
                {
                    if(f.active && bn::abs(f.x.round_integer() - w.x) < FOOT_W + WALL_W + 2 &&
                       bn::abs(f.y.round_integer() - w.y) < FOOT_H + WALL_H + 2)
                    {
                        clear = false;
                    }
                }

                if(clear)
                {
                    w.hp = WALL_HP;
                    w.sprite.set_tiles(bn::sprite_items::snowball_wall.tiles_item(), 0);
                    w.sprite.set_z_order(Z_DEPTH);
                    _order_dirty = true;
                    refresh_nav(w);
                }
            }
        }

        // The heart: your hits while you're missing one count (hit_fighter()), at HEART_HITS it appears far from you
        // for HEART_FRAMES, then the count starts again. Only runs while you play, so pausing stops its clock.
        void update_heart()
        {
            fighter& you = _fighters[0];

            if(_heart_timer == 0)
            {
                if(you.lives > 0 && you.lives < LIVES && _heart_count >= HEART_HITS && place_heart())
                {
                    _heart_count = 0;
                    _heart_timer = HEART_FRAMES;
#ifdef SBT_SNOW_BOT
                    ++_hearts_shown;
#endif
                    sb::sfx(bn::sound_items::sfx_doormat);
                    show_banner("A heart! Get it!", sb::text_color::YELLOW, 75);
                }

                return;
            }

            if(! you.out && bn::abs(you.x.round_integer() - _heart_x) <= HEART_W &&
               bn::abs(you.y.round_integer() - _heart_y) <= HEART_H)
            {
                SB_EV("snowball heart taken, seconds left ", _heart_timer / 60, " lives ", you.lives + 1);
                you.lives = bn::min(you.lives + 1, LIVES);
#ifdef SBT_SNOW_BOT
                ++_hearts_taken;
#endif
                clear_heart();
                sb::sfx(bn::sound_items::sfx_point);
                show_banner("+1 heart", sb::text_color::YELLOW, 60);
                return;
            }

            --_heart_timer;

            if(_heart_timer == 0)
            {
                SB_EV("snowball heart gone, lives ", you.lives);
                clear_heart();
                sb::sfx(bn::sound_items::sfx_miss);
            }
            else if(_heart_timer <= HEART_HURRY && _heart_timer % 60 == 0)
            {
                sb::sfx(bn::sound_items::sfx_countdown);
            }
        }

        // Finds the heart's place: one of the HEART_CHOICES farthest cells from you, counted in steps round the
        // walls (the search reaches the cells in that order), clear of every wall block, also the broken ones
        // (they may be built again while it's there). False if there's none.
        bool place_heart()
        {
            const fighter& you = _fighters[0];
            int yx = you.x.round_integer(), yy = you.y.round_integer();
            int start = cell_at(yx, yy);

            // Squeezed into a corner between blocks, your cell can be closed: start from the open one next to you.
            for(int c = 0, best = 1 << 20; _nav[cell_at(yx, yy)] && c < NAV_CELLS; ++c)
            {
                int d = bn::abs(cell_center_x(CELLS.column[c]) - yx) + bn::abs(cell_center_y(CELLS.row[c]) - yy);

                if(! _nav[c] && d < best)
                {
                    start = c;
                    best = d;
                }
            }

            int reached = bfs(start, -1, false);
            ++_paths_this_frame;        // a whole search: the CPUs plan theirs next frame
            int choices[HEART_CHOICES];
            int count = 0;

            for(int i = reached - 1; i >= 0 && count < HEART_CHOICES; --i)
            {
                int c = g_bfs_queue[i];
                int x = cell_center_x(CELLS.column[c]), y = cell_center_y(CELLS.row[c]);
                bool clear = y >= HEART_TOP && y <= HEART_BOTTOM && bn::abs(x) <= HEART_SIDE &&
                             bn::abs(x - yx) + bn::abs(y - yy) >= HEART_FAR;

                for(int k = 0; clear && k < _walls.size(); ++k)
                {
                    const wall& w = _walls[k];
                    clear = bn::abs(x - w.x) >= WALL_W + 8 || bn::abs(y - w.y) >= WALL_H + 7;
                }

                if(clear)
                {
                    choices[count++] = c;
                }
            }

            if(count == 0)
            {
                return false;
            }

            int c = choices[sb::rand_range(0, count - 1)];
            _heart_x = cell_center_x(CELLS.column[c]);
            _heart_y = cell_center_y(CELLS.row[c]);
            _heart_shadow = bn::sprite_items::snowball_heart.create_sprite(_heart_x, _heart_y - 7, 2);
            setup_sprite(*_heart_shadow, Z_GROUND);
            _heart = bn::sprite_items::snowball_heart.create_sprite(_heart_x, _heart_y - 9, 0);
            setup_sprite(*_heart, Z_DEPTH);
            _heart_number = bn::sprite_items::snowball_count.create_sprite(_heart_x, _heart_y - 26, 9);
            setup_sprite(*_heart_number, Z_AIR);
            _order_dirty = true;
#ifdef SB_DEV
            int steps = 0;

            for(int s = c; g_bfs_from[s] < 4; ++steps)
            {
                int d = g_bfs_from[s];
                s -= DIR_X[d] + DIR_Y[d] * NAV_W;
            }

            SB_EV("snowball heart at ", _heart_x, " ", _heart_y, " you ", yx, " ", yy, " walk px ", steps * CELL);
            SB_CHECK(steps * CELL >= 96, "snowball heart too near ", steps * CELL);
#endif
            return true;
        }

        void clear_heart()
        {
            _heart.reset();
            _heart_shadow.reset();
            _heart_number.reset();
            _heart_timer = 0;
            _order_dirty = true;
        }

        // Who walks in next: a type there's fewest of (a mix), not somebody who just went out, and never only
        // shy ones (somebody is always coming at you).
        int newcomer() const
        {
            int types[MOVE_TYPES] = {};
            int best = 0, best_cost = 1 << 20;

            for(int i = 1; i < _fighters.size(); ++i)
            {
                const fighter& f = _fighters[i];
                types[int(f.b.type)] += f.active && ! f.out;
            }

            bool only_shy = types[0] + types[1] + types[2] == 0;

            for(int c = 0; c < sb::character_count; ++c)
            {
                bool here = c == sb::player_character();

                for(const fighter& f : _fighters)
                {
                    here |= f.active && f.who == c;
                }

                if(here)
                {
                    continue;
                }

                move_type type = move_type_of(c);
                int cost = types[int(type)] * 40 + sb::rand_range(0, 30);
                cost += c == _last_out[0] || c == _last_out[1] ? 35 : 0;
                cost += only_shy && type == move_type::SHY ? 1000 : 0;

                if(cost < best_cost)
                {
                    best = c;
                    best_cost = cost;
                }
            }

            return best;
        }

        // Someone new walks in, at the starting spot farthest from you, blinking for a moment.
        void walk_in()
        {
            int slot = -1;

            for(int i = 1; i < _fighters.size() && slot < 0; ++i)
            {
                if(! _fighters[i].active)
                {
                    slot = i;
                }
            }

            if(slot < 0)
            {
                return;
            }

            const arena_def& arena = ARENAS[_arena_index];
            const fighter& you = _fighters[0];
            int best = 1, best_distance = -1;

            for(int s = 1; s < 8; ++s)
            {
                const point& p = arena.spawns[s];
                int distance = bn::abs(p.x - you.x.round_integer()) + bn::abs(p.y - you.y.round_integer()) +
                               sb::rand_range(0, 40);

                for(const fighter& f : _fighters)
                {
                    if(f.active && bn::abs(f.x.round_integer() - p.x) + bn::abs(f.y.round_integer() - p.y) < 16)
                    {
                        distance -= 200;    // someone's standing there
                    }
                }

                if(distance > best_distance)
                {
                    best = s;
                    best_distance = distance;
                }
            }

            enter(slot, newcomer(), arena.spawns[best], 1);
            _fighters[slot].invuln = ENDLESS_ENTRY_SAFE;
            know_places(slot);
            _fighters[slot].b.seen_frame[0] = _frame;       // it sees you as it walks in
            _fighters[slot].b.seen_dir = you.facing;
        }

        // ---------------------------------------------------------------- the round
        void check_round_end()
        {
            if(_phase != phase::PLAY)
            {
                return;
            }

            const fighter& you = _fighters[0];

            if(_mode == MODE_ROYALE)
            {
                if(you.out)
                {
                    _won = false;
                    _player_place = you.place;
                    bn::string<24> text("Out! ");
                    text.append(place_text(you.place));
                    text.append(" place");
                    show_banner(text, sb::text_color::RED, OVER_FRAMES);
                }
                else if(alive_count() == 1)
                {
                    _won = true;
                    _player_place = 1;
                    _fighters[0].cheer = true;
#ifndef SBT_SNOW_BOT
                    sb::bank_ornament(sb::GAME_SNOWBALL, _level, 1);     // saved now; its banner comes with the results
#endif
                    show_banner("You win!", sb::text_color::YELLOW, OVER_FRAMES);
                }
                else
                {
                    return;
                }
            }
            else
            {
                if(! you.out)
                {
                    return;
                }

                bn::string<24> text("Out! ");
                text.append(sb::to_text(you.hits));
                text.append(you.hits == 1 ? " hit" : " hits");
                show_banner(text, sb::text_color::RED, OVER_FRAMES);
            }

            clear_heart();
            _phase = phase::OVER;
            _timer = OVER_FRAMES;
        }

        // ---------------------------------------------------------------- drawing
        void render()
        {
            if(_scene_hidden)
            {
                return;
            }

            for(fighter& f : _fighters)
            {
                render_fighter(f);
            }

            for(ball& b : _balls)
            {
                if(b.active)
                {
                    int x = b.x.round_integer(), y = b.y.round_integer();
                    b.shadow->set_position(x, y);
                    b.sprite->set_position(x, y - b.height - 1);
                }
            }

            render_heart();
            sort_depth();
            render_marker();
            update_hud();
        }

        // The heart bobs and beats once a second; in the last 3 seconds it blinks, faster and faster. The number
        // over it never blinks: it hops on every second.
        void render_heart()
        {
            if(_heart_timer == 0)
            {
                return;
            }

            int into = (HEART_FRAMES - _heart_timer) % 60;      // frames into this second
            int bob = (_heart_timer / 10) % 4;
            int blink = _heart_timer > 120 ? 8 : _heart_timer > 60 ? 5 : 3;
            _heart->set_position(_heart_x, _heart_y - 9 - (bob == 3 ? 1 : bob));
            _heart->set_tiles(bn::sprite_items::snowball_heart.tiles_item(), into < 12 ? 1 : 0);
            _heart->set_visible(_heart_timer > HEART_HURRY || (_heart_timer / blink) % 2 == 0);
            _heart_number->set_position(_heart_x, _heart_y - 26 - (into < 4 ? 3 : into < 8 ? 1 : 0));
            _heart_number->set_tiles(bn::sprite_items::snowball_count.tiles_item(), (_heart_timer + 59) / 60 - 1);
        }

        void render_fighter(fighter& f)
        {
            if(! f.active || ! f.body)
            {
                return;
            }

            bn::sprite_ptr& body = *f.body;

            if(f.out && f.out_timer == 0)
            {
                body.set_visible(false);
                f.held.reset();
                return;
            }

            int x = f.x.round_integer(), y = f.y.round_integer();
            body.set_position(x, y - 7);

            int axis = mini_axis(f.facing);
            int base = MINI_STAND[axis];
            int frame = base;
            bool turns = true;      // a frame that faces somewhere (flipped for left)

            if(f.out)
            {
                frame = sb::MINI_KNOCKED_DOWN;
                turns = false;
            }
            else if(f.cheer && _phase == phase::OVER)
            {
                frame = (_frame / 12) % 2 ? sb::MINI_CHEER : sb::MINI_DOWN;
                turns = false;
            }
            else if(f.stun > 0)
            {
                frame = sb::MINI_HIT;
                turns = false;
            }
            else if(f.roll > 0)
            {
                frame = roll_look(f.facing, (ROLL_FRAMES - f.roll) * 4 / ROLL_FRAMES);
            }
            else if(f.charge >= 0)
            {
                frame = sb::MINI_DOWN_WINDUP + axis;    // arm back, snowball in the hand
            }
            else if(f.pose > 0)
            {
                frame = sb::MINI_DOWN_THROW + axis;
            }
            else if(f.walk > 0)
            {
                int s = (f.walk / 8) % 4;
                frame = base + (s == 1 ? 1 : s == 3 ? 2 : 0);
            }

            bool flip = turns && f.facing == F_LEFT;

            if(frame != f.look || flip != f.look_flip)
            {
                body.set_tiles(sb::character_mini_sprite(f.who).tiles_item(), frame);
                body.set_horizontal_flip(flip);
                f.look = frame;
                f.look_flip = flip;
            }

            bool visible = f.out ? (f.out_timer / 4) % 2 == 0 : f.invuln == 0 || (f.invuln / 3) % 2 == 0 || f.stun > 0;
            body.set_visible(visible);

            // A long throw coming: the snowball goes up over the head as it charges (not in a CPU's quick throw).
            if(f.charge > (f.cpu && f.b.hold <= CPU_TAP_MAX ? CPU_TAP_MAX : TAP_MAX) && ! f.out)
            {
                int lift = bn::min(3, (f.charge - TAP_MAX) / 8);
                if(! f.held)
                {
                    f.held = bn::sprite_items::snowball_ball.create_sprite(0, 0, 2);
                    setup_sprite(*f.held, Z_AIR);
                }

                f.held->set_position(x - DIR_X[f.facing] * 3, y - 19 - lift);
            }
            else
            {
                f.held.reset();
            }

            // The white flash of a hit (the person's own palette: nobody else uses it here). Also put back when
            // someone goes out mid-flash (out people used to stay white).
            if(f.flash == HIT_FLASH || f.flash <= 1)
            {
                bn::sprite_palette_ptr palette = body.palette();
                bn::fixed fade = f.flash == HIT_FLASH ? bn::fixed(0.75) : bn::fixed(0);

                if(palette.fade_intensity() != fade)
                {
                    palette.set_fade(bn::color(31, 31, 31), fade);
                }
            }
        }

        // Depth: everyone and everything standing on the field is drawn in order of their feet (nearer = on top).
        void sort_depth()
        {
            bn::vector<depth_item, MAX_FIGHTERS + MAX_WALLS + BALLS + 1> items;

            for(wall& w : _walls)
            {
                if(w.hp > 0)
                {
                    items.push_back({ &w.sprite, w.y * 4 });
                }
            }

            for(fighter& f : _fighters)
            {
                if(f.active && f.body && (! f.out || f.out_timer > 0))
                {
                    items.push_back({ &*f.body, f.y.round_integer() * 4 + 1 });
                }
            }

            if(_heart)
            {
                items.push_back({ &*_heart, _heart_y * 4 });
            }

            for(ball& b : _balls)
            {
                if(b.active)
                {
                    items.push_back({ &*b.sprite, b.y.round_integer() * 4 + 2 });
                }
            }

            for(int i = 1; i < items.size(); ++i)
            {
                depth_item item = items[i];
                int j = i - 1;

                while(j >= 0 && items[j].key > item.key)
                {
                    items[j + 1] = items[j];
                    --j;
                }

                items[j + 1] = item;
            }

            bool same = ! _order_dirty && items.size() == _order.size();

            for(int i = 0; same && i < items.size(); ++i)
            {
                same = items[i].sprite == _order[i].sprite;
            }

            if(! same)
            {
                for(depth_item& item : items)
                {
                    item.sprite->put_above();
                }

                _order = items;
                _order_dirty = false;
            }
        }

        void render_marker()
        {
            const fighter& you = _fighters[0];
            bool show = ! you.out;
            _ring.set_visible(show);
            bool charging = you.charge > TAP_MAX;       // no bar for a tap: it just throws
            _arrow.set_visible(show && ! charging);
            _charge_bar.set_visible(show && charging);

            if(! show)
            {
                return;
            }

            int x = you.x.round_integer(), y = you.y.round_integer();
            int ring = sb::MINI_RING;

            if(you.invuln > 0 && (you.invuln / 4) % 2)
            {
                ring = sb::MINI_RING_FLASH;     // blinking: can't be hit
            }

            _ring.set_tiles(sb::mini_ring_sprite().tiles_item(), ring);
            _ring.set_position(x, y - 5);
            _arrow.set_position(x, y - 21);
            _arrow.set_tiles(sb::mini_arrow_sprite().tiles_item(), (_frame / 16) % 2 ? sb::MINI_ARROW_BOB : sb::MINI_ARROW);

            if(charging)
            {
                int level = throw_power(you.charge) * 4 / 256;
                _charge_bar.set_position(x, y - 23);
                _charge_bar.set_tiles(bn::sprite_items::snowball_charge.tiles_item(), level);
            }
        }

        void update_hud()
        {
            if(! _hud_visible)
            {
                return;
            }

            if(_mode == MODE_ENDLESS)
            {
                if(_fighters[0].hits == 0)
                {
                    _new_best.start(sb::extra_score(sb::record_slot::SNOWBALL_ENDLESS));
                }

                _new_best.update(_fighters[0].hits, 0, -48);
            }

            int lives = bn::max(0, _fighters[0].lives);

            if(lives != _hud_lives)
            {
                _hud_lives = lives;

                for(int i = 0; i < _hearts.size(); ++i)
                {
                    _hearts[i].set_tiles(bn::sprite_items::snowball_icons.tiles_item(), i < lives ? 0 : 1);
                }
            }

            // Right: how many are left (Battle Royale), or your hits.
            int left = _mode == MODE_ROYALE ? alive_count() : _fighters[0].hits;

            if(left != _hud_left)
            {
                _hud_left = left;

                if(_mode == MODE_ROYALE)
                {
                    _left_label.set(104, -73, sb::to_text(left), sb::text_color::WHITE, sb::align::LEFT);
                }
                else
                {
                    bn::string<16> text("Hits ");
                    text.append(sb::to_text(left));
                    _left_label.set(114, -73, text, sb::text_color::WHITE, sb::align::RIGHT);
                }
            }
        }

        void show_banner(const bn::string_view& text, sb::text_color color, int frames)
        {
            _banner_text = text;
            _banner_color = color;
            _banner_timer = frames;

            if(_hud_visible)
            {
                _banner.set(0, -30, text, color, sb::align::CENTER);
            }
        }

        void update_banner()
        {
            if(_banner_timer > 0 && --_banner_timer == 0)
            {
                _banner.clear();
            }
        }
    };

    // ============================================================================ how to play
    // The controls pages (sb_controls.h): the Miyoo's screen shows a close-up of the arena with the minis acting
    // each page out. The last page is about the mode being played (Battle Royale, Endless). Keep these
    // in step with the game when it changes.
    // Wording: decision 0018 (Jingle Flap and Ping Pong are the model: few words, every control clear).
    constexpr sb::controls_label WALK_LABELS[] = {
        { sb::KEY_DPAD, "", "Walk" }, { 0, "", "hide behind walls" },
    };
    constexpr sb::controls_label THROW_LABELS[] = {
        { sb::KEY_A, "Tap A", "Quick throw" }, { sb::KEY_A, "Hold A", "Charge" }, { 0, "", "let go: throw" },
    };
    constexpr sb::controls_label ROLL_LABELS[] = {
        { sb::KEY_B, "B", "Roll" }, { 0, "", "the way you walk" },
    };
    constexpr sb::controls_label DODGE_LABELS[] = {
        { sb::KEY_DPAD, "", "Dodge" }, { 0, "", "arm back? Move!" },
    };
    constexpr sb::controls_label PAUSE_LABELS[] = {
        { sb::KEY_START, "Start", "Pause" }, { 0, "", "Change level" }, { 0, "", "How to play" },
    };
    constexpr const char* WALK_TIP = "2 hits break a wall.";
    constexpr const char* THROW_TIP = "Snowballs fly the way you face.";
    constexpr const char* ROLL_TIP = "Walls and people stop you. Snowballs still hit you!";
    constexpr const char* DODGE_TIP = "Blinking: safe, but you can't throw.";

    constexpr sb::controls_page ROYALE_PAGES[] = {
        { "Walk", WALK_LABELS, WALK_TIP, sb::KEY_DPAD },
        { "Throw", THROW_LABELS, THROW_TIP, sb::KEY_A },
        { "Roll", ROLL_LABELS, ROLL_TIP, sb::KEY_B },
        { "Dodge", DODGE_LABELS, DODGE_TIP, sb::KEY_DPAD },
        { "Royale", PAUSE_LABELS, "3 lives each. Last one standing wins!", sb::KEY_START },
    };
    constexpr sb::controls_page ENDLESS_PAGES[] = {
        { "Walk", WALK_LABELS, WALK_TIP, sb::KEY_DPAD },
        { "Throw", THROW_LABELS, THROW_TIP, sb::KEY_A },
        { "Roll", ROLL_LABELS, ROLL_TIP, sb::KEY_B },
        { "Dodge", DODGE_LABELS, DODGE_TIP, sb::KEY_DPAD },
        { "Endless", PAUSE_LABELS, "You have 3 lives, they have 1. Hurt? A heart will show up!", sb::KEY_START },
    };
    enum controls_page_index { PAGE_WALK, PAGE_THROW, PAGE_ROLL, PAGE_DODGE, PAGE_MODE };

    bn::span<const sb::controls_page> pages_for(int mode)
    {
        return mode == MODE_ENDLESS ? bn::span<const sb::controls_page>(ENDLESS_PAGES) :
                                      bn::span<const sb::controls_page>(ROYALE_PAGES);
    }

    // The part of the arena the Miyoo's screen shows (screen pixel at its top-left corner): plain snow in the
    // middle of the field. The walls and people are the animation's own sprites.
    constexpr int CROP_X = 70, CROP_Y = 70;

    class snowball_controls : public sb::controls_animation
    {

    public:
        explicit snowball_controls(snowball_game& game) :
            _game(game)
        {
        }

        void set_mode(int mode)
        {
            _mode = mode;
        }

        void open() override
        {
            _game.set_scene_visible(false);
            _game.arena_bg().set_position(sb::CONTROLS_SCREEN_X - CROP_X, sb::CONTROLS_SCREEN_Y - CROP_Y);

            // Two of the people in the arena (their palettes are loaded already), or anyone else.
            _who[0] = sb::player_character();
            _who[1] = _game.cpu_character(0);
            _who[2] = _game.cpu_character(1);

            for(int i = 1; i < 3; ++i)
            {
                for(int c = 0; _who[i] < 0 && c < sb::character_count; ++c)
                {
                    if(c != _who[0] && c != _who[1] && ! _game.in_arena(c))
                    {
                        _who[i] = c;
                    }
                }
            }

            for(int i = 0; i < 3; ++i)
            {
                // Share the arena's palette when they're there (see person_palette()).
                const bn::sprite_item& item = sb::character_mini_sprite(_who[i]);
                bn::optional<bn::sprite_palette_ptr> palette = _game.person_palette(_who[i]);

                if(palette)
                {
                    _people[i] = bn::sprite_ptr::create(item.shape_size(), item.tiles_item().create_tiles(sb::MINI_DOWN),
                                                        *palette);
                }
                else
                {
                    _people[i] = item.create_sprite(0, 0, sb::MINI_DOWN);
                }

                setup(*_people[i], Z_DEPTH);
            }

            _ring = sb::mini_ring_sprite().create_sprite(0, 0, sb::MINI_RING);
            _arrow = sb::mini_arrow_sprite().create_sprite(0, 0, sb::MINI_ARROW);
            _bar = bn::sprite_items::snowball_charge.create_sprite(0, 0, 0);
            _wall = bn::sprite_items::snowball_wall.create_sprite(0, 0, 0);
            _ball = bn::sprite_items::snowball_ball.create_sprite(0, 0, 0);
            _shadow = bn::sprite_items::snowball_ball.create_sprite(0, 0, 1);
            _held = bn::sprite_items::snowball_ball.create_sprite(0, 0, 2);
            _splat = bn::sprite_items::snowball_splat.create_sprite(0, 0, 0);
            setup(*_ring, Z_GROUND);
            setup(*_arrow, Z_MARK);
            setup(*_bar, Z_AIR);
            setup(*_wall, Z_DEPTH);
            setup(*_ball, Z_AIR);
            setup(*_shadow, Z_GROUND);
            setup(*_held, Z_AIR);
            setup(*_splat, Z_AIR);

            hide_all();
        }

        sb::controls_state frame(int page, int t) override
        {
            hide_all();

            if(page != PAGE_MODE)
            {
                _label.clear();
            }

            switch(page)
            {
            case PAGE_WALK:
                return walk(t);
            case PAGE_THROW:
                return throw_page(t);
            case PAGE_ROLL:
                return roll_page(t);
            case PAGE_DODGE:
                return dodge(t);
            default:
                return mode_page(t);
            }
        }

        void close() override
        {
            for(bn::optional<bn::sprite_ptr>& s : _people)
            {
                s.reset();
            }

            _ring.reset();
            _arrow.reset();
            _bar.reset();
            _wall.reset();
            _ball.reset();
            _shadow.reset();
            _held.reset();
            _splat.reset();
            _label.clear();
            _game.set_scene_visible(true);
        }

    private:
        snowball_game& _game;
        int _mode = MODE_ROYALE;
        int _who[3] = {};
        bn::optional<bn::sprite_ptr> _people[3];
        bn::optional<bn::sprite_ptr> _ring, _arrow, _bar, _wall, _ball, _shadow, _held, _splat;
        sb::label _label;

        static void setup(bn::sprite_ptr& s, int z)
        {
            s.set_bg_priority(2);
            s.set_z_order(z);
        }

        void hide_all()
        {
            for(bn::optional<bn::sprite_ptr>* s : { &_people[0], &_people[1], &_people[2], &_ring, &_arrow, &_bar, &_wall, &_ball,
                                                    &_shadow, &_held, &_splat })
            {
                if(*s)
                {
                    (*s)->set_visible(false);
                }
            }
        }

        // Butano position of point (lx, ly) of the Miyoo's screen.
        static int bx(int lx)
        {
            return sb::CONTROLS_SCREEN_X + lx - 120;
        }

        static int by(int ly)
        {
            return sb::CONTROLS_SCREEN_Y + ly - 80;
        }

        // Person `i` with their feet at (lx, ly), showing a mini frame (side frames flipped for left).
        void person(int i, int lx, int ly, int frame, bool left = false)
        {
            bn::sprite_ptr& s = *_people[i];
            s.set_tiles(sb::character_mini_sprite(_who[i]).tiles_item(), frame);
            s.set_horizontal_flip(left);
            s.set_position(bx(lx), by(ly) - 7);
            s.set_visible(true);
            s.put_above();

            if(i == 0)
            {
                _ring->set_position(bx(lx), by(ly) - 5);
                _ring->set_tiles(sb::mini_ring_sprite().tiles_item(), sb::MINI_RING);
                _ring->set_visible(true);
                _arrow->set_position(bx(lx), by(ly) - 21);
                _arrow->set_visible(true);
            }
        }

        static int walk_frame(int base, int t)
        {
            int s = (t / 8) % 4;
            return base + (s == 1 ? 1 : s == 3 ? 2 : 0);
        }

        void show(bn::optional<bn::sprite_ptr>& s, int lx, int ly)
        {
            s->set_position(bx(lx), by(ly));
            s->set_visible(true);
        }

        void flying_ball(int lx, int ly)
        {
            show(_shadow, lx, ly);
            show(_ball, lx, ly - BALL_HEIGHT - 1);
        }

        void wall_at(int lx, int ly, int look)
        {
            _wall->set_tiles(bn::sprite_items::snowball_wall.tiles_item(), look);
            show(_wall, lx, ly - 2);
            _wall->put_above();
        }

        // ---- Walk: you walk over and hide behind a wall; a snowball thrown at you splats on it.
        sb::controls_state walk(int t)
        {
            sb::controls_state state;
            t %= 200;
            int lx = 10, ly = 48;
            int frame = sb::MINI_SIDE;
            bool left = false;

            if(t < 48)
            {
                lx = 10 + t * 26 / 48;      // right, to below the wall
                frame = walk_frame(sb::MINI_SIDE, t);
                state.pressed = sb::KEY_DPAD;
                state.dpad = 1;
            }
            else if(t < 60)
            {
                lx = 36;
                ly = 48 - (t - 48) * 6 / 12;    // up to it
                frame = walk_frame(sb::MINI_UP, t);
                state.pressed = sb::KEY_DPAD;
            }
            else
            {
                lx = 36;
                ly = 42;
                frame = sb::MINI_UP;
            }

            // The other one, above the wall, throws down at you.
            int throw_t = 96;
            int cpu_frame = t >= throw_t - 12 && t < throw_t ? sb::MINI_DOWN_WINDUP :
                            t >= throw_t && t < throw_t + 8 ? sb::MINI_DOWN_THROW : sb::MINI_DOWN;
            person(1, 36, 12, cpu_frame);
            int look = t >= throw_t + 8 && t < 190 ? 2 : 0;     // one hit of WALL_HP 2: badly cracked
            wall_at(36, 28, look);
            person(0, lx, ly, frame, left);

            if(t >= throw_t && t < throw_t + 8)
            {
                flying_ball(36, 16 + (t - throw_t) * 2);
            }
            else if(t >= throw_t + 8 && t < throw_t + 20)
            {
                _splat->set_tiles(bn::sprite_items::snowball_splat.tiles_item(), (t - throw_t - 8) / 4);
                show(_splat, 36, 18);
            }

            return state;
        }

        // ---- Throw: tap A, a quick short throw at someone close by. Then hold A to charge, walk up beside the wall,
        // turn the corner, let go: a long, fast snowball hits.
        sb::controls_state throw_page(int t)
        {
            t %= 300;
            constexpr int QUICK = 90;       // frames of the quick throw part

            return t < QUICK ? quick_throw(t) : charged_throw(t - QUICK);
        }

        sb::controls_state quick_throw(int t)
        {
            sb::controls_state state;
            constexpr int PRESS = 20, RELEASE = PRESS + 8;     // a tap: the snowball goes when A comes up
            int lx = 16, ly = 30;
            int frame = t >= PRESS && t < RELEASE ? sb::MINI_SIDE_WINDUP :
                        t >= RELEASE && t < RELEASE + THROW_POSE ? sb::MINI_SIDE_THROW : sb::MINI_SIDE;

            if(t >= PRESS && t < RELEASE)
            {
                state.pressed = sb::KEY_A;
            }

            // Someone close on the right: a short throw is enough.
            int hit_t = RELEASE + 12;
            int target_frame = t >= hit_t && t < hit_t + HIT_STUN ? sb::MINI_HIT : sb::MINI_SIDE;
            bool blink = t >= hit_t + HIT_STUN && (t / 3) % 2;

            if(! blink)
            {
                person(1, 52, ly, target_frame, true);
            }

            person(0, lx, ly, frame, false);

            if(t >= RELEASE && t < hit_t)
            {
                flying_ball(23 + (t - RELEASE) * 24 / 12, ly);
            }
            else if(t >= hit_t && t < hit_t + 12)
            {
                _splat->set_tiles(bn::sprite_items::snowball_splat.tiles_item(), (t - hit_t) / 4);
                show(_splat, 52, ly - 10);
            }

            return state;
        }

        sb::controls_state charged_throw(int t)
        {
            sb::controls_state state;
            constexpr int CHARGE_START = 16, TURN = 76, RELEASE = 92;
            int lx = 14, ly = 48;
            int frame = sb::MINI_UP;
            bool left = false;
            int charge = t - CHARGE_START;

            if(t >= CHARGE_START && t < RELEASE)
            {
                state.pressed = sb::KEY_A;
                frame = sb::MINI_UP_WINDUP;

                if(t < TURN)
                {
                    ly = 48 - (t - CHARGE_START) * 36 / (TURN - CHARGE_START);     // slowly up beside the wall
                    state.pressed |= sb::KEY_DPAD;
                }
                else
                {
                    ly = 12;
                    frame = sb::MINI_SIDE_WINDUP;       // turned right, round the corner

                    if(t < TURN + 6)
                    {
                        state.pressed |= sb::KEY_DPAD;
                        state.dpad = 1;
                    }
                }
            }
            else if(t >= RELEASE)
            {
                ly = 12;
                frame = t < RELEASE + THROW_POSE ? sb::MINI_SIDE_THROW : sb::MINI_SIDE;
            }

            wall_at(28, 34, 0);

            // Target on the right: hit when the snowball gets there.
            int hit_t = RELEASE + 12;
            int target_frame = t >= hit_t && t < hit_t + HIT_STUN ? sb::MINI_HIT : sb::MINI_SIDE;
            bool blink = t >= hit_t + HIT_STUN && t < hit_t + 70 && (t / 3) % 2;

            if(! blink)
            {
                person(1, 62, 12, target_frame, true);
            }

            person(0, lx, ly, frame, left);

            if(charge > TAP_MAX && t < RELEASE)
            {
                _arrow->set_visible(false);
                int power = throw_power(charge);
                _bar->set_tiles(bn::sprite_items::snowball_charge.tiles_item(), power * 4 / 256);
                show(_bar, lx, ly - 23);
                show(_held, lx, ly - 19 - bn::min(3, (charge - TAP_MAX) / 8));
            }

            if(t >= RELEASE && t < hit_t)
            {
                flying_ball(21 + (t - RELEASE) * 34 / 10, 12);
            }
            else if(t >= hit_t && t < hit_t + 12)
            {
                _splat->set_tiles(bn::sprite_items::snowball_splat.tiles_item(), (t - hit_t) / 4);
                show(_splat, 62, 2);
            }

            return state;
        }

        // ---- Roll: you walk along, someone throws down at where you're going; B, and you've rolled past.
        sb::controls_state roll_page(int t)
        {
            sb::controls_state state;
            t %= 150;
            constexpr int WALK = 20, ROLL = 44, RELEASE = 40, STOP = ROLL + ROLL_FRAMES;
            int lx = 6, ly = 48;
            int frame = sb::MINI_SIDE;

            if(t >= WALK && t < STOP)
            {
                state.pressed = sb::KEY_DPAD;
                state.dpad = 1;
                lx = 6 + (bn::min(t, ROLL) - WALK) / 2;
                frame = walk_frame(sb::MINI_SIDE, t);
            }

            if(t >= ROLL)
            {
                lx = 6 + (ROLL - WALK) / 2;

                for(int k = 0; k < ROLL_FRAMES && k <= t - ROLL; ++k)
                {
                    lx += ROLL_STEPS[k];
                }

                frame = t < STOP ? roll_look(F_RIGHT, (t - ROLL) * 4 / ROLL_FRAMES) : sb::MINI_SIDE;
            }

            if(t >= ROLL && t < ROLL + 8)
            {
                state.pressed |= sb::KEY_B;
            }

            int cpu_frame = t >= RELEASE - CPU_WINDUP && t < RELEASE ? sb::MINI_DOWN_WINDUP :
                            t >= RELEASE && t < RELEASE + THROW_POSE ? sb::MINI_DOWN_THROW : sb::MINI_DOWN;
            person(1, 30, 18, cpu_frame);

            if(t >= ROLL && t < ROLL + 18)
            {
                _splat->set_tiles(bn::sprite_items::snowball_splat.tiles_item(), (t - ROLL) / 6);
                show(_splat, 6 + (ROLL - WALK) / 2, ly - 2);      // the puff of snow behind you
            }

            person(0, lx, ly, frame);

            if(t >= RELEASE && t < RELEASE + 22)
            {
                flying_ball(30, 22 + (t - RELEASE) * 19 / 10);
            }

            return state;
        }

        // ---- Dodge: someone winds up at you; you step aside and the snowball flies past.
        sb::controls_state dodge(int t)
        {
            sb::controls_state state;
            t %= 170;
            constexpr int WINDUP = 24, STEP = 36, RELEASE = 48;
            int lx = 30, ly = 50;
            int frame = sb::MINI_UP;

            if(t >= STEP && t < STEP + 14)
            {
                lx = 30 + (t - STEP) * 18 / 14;
                frame = walk_frame(sb::MINI_SIDE, t);
                state.pressed = sb::KEY_DPAD;
                state.dpad = 1;
            }
            else if(t >= STEP + 14)
            {
                lx = 48;
                frame = sb::MINI_UP;
            }

            int cpu_frame = t >= WINDUP && t < RELEASE ? sb::MINI_DOWN_WINDUP :
                            t >= RELEASE && t < RELEASE + THROW_POSE ? sb::MINI_DOWN_THROW : sb::MINI_DOWN;
            person(1, 30, 10, cpu_frame);

            if(t >= WINDUP + TAP_MAX && t < RELEASE)
            {
                show(_held, 30, 10 - 19 - bn::min(3, (t - WINDUP - TAP_MAX) / 8));
            }

            person(0, lx, ly, frame, false);

            if(t >= RELEASE && t < RELEASE + 18)
            {
                flying_ball(30, 14 + (t - RELEASE) * 3);
            }

            return state;
        }

        // ---- The mode: a snowball knocks someone out; Start pauses.
        sb::controls_state mode_page(int t)
        {
            sb::controls_state state;
            t %= 150;
            constexpr int THROW = 20, HIT = 32, PAUSE = 100, TAP = 8;
            int you_frame = t >= THROW - TAP && t < THROW ? sb::MINI_SIDE_WINDUP :
                            t >= THROW && t < THROW + THROW_POSE ? sb::MINI_SIDE_THROW : sb::MINI_SIDE;
            person(0, 14, 34, you_frame);

            if(t >= THROW - TAP && t < THROW)
            {
                state.pressed = sb::KEY_A;
                _arrow->set_visible(true);
            }

            person(2, 52, 14, sb::MINI_DOWN);
            person(1, 56, 34, t < HIT ? sb::MINI_SIDE : t < HIT + 10 ? sb::MINI_HIT : sb::MINI_KNOCKED_DOWN, true);

            if(t >= THROW && t < HIT)
            {
                flying_ball(21 + (t - THROW) * 3, 34);
            }

            if(t >= PAUSE - 6 && t < PAUSE + 4)
            {
                state.pressed = sb::KEY_START;
            }

            if(t >= PAUSE)
            {
                if(_label.empty())
                {
                    _label.set(sb::CONTROLS_SCREEN_X + sb::CONTROLS_SCREEN_W / 2 - 120, sb::CONTROLS_SCREEN_Y + 48 - 80,
                               "Paused", sb::text_color::WHITE, sb::align::CENTER);
                }
            }
            else
            {
                _label.clear();
            }

            return state;
        }
    };

    // ============================================================================ menus and results
    constexpr sb::game_mode MODES[] = {
        { "Battle Royale", sb::mode_levels::LOCKED },
        { "Endless", sb::mode_levels::NONE, "High score only" },
    };
    static_assert(MODE_ROYALE == 0 && MODE_ENDLESS == 1);

    int g_mode_choice = 0;
    int g_level_choice = 0;

    // Battle Royale's record per level: the most wins one person has there (decisions 0013, 0017), e.g. "7 wins".
    // Clamped, so an odd value (SBT_CORE_LONG_RECORDS writes 99999) still fits.
    bn::string<16> record_value_text(int value)
    {
        int wins = bn::clamp(value, 1, 999);
        bn::string<16> text(sb::to_text(wins));
        text.append(wins == 1 ? " win" : " wins");
        return text;
    }

    bn::string<40> endless_record_text(bool compact)
    {
        bn::string<40> text;
        int best = sb::extra_score(sb::record_slot::SNOWBALL_ENDLESS);

        if(best > 0)
        {
            text.append(sb::to_text(best));
            text.append(best == 1 ? " hit" : " hits");
            text.append(compact ? "  " : " by ");
            text.append(sb::extra_name(sb::record_slot::SNOWBALL_ENDLESS));
        }

        return text;
    }

    // The result box. Returns true to play again.
    bool show_results(const snowball_game& game)
    {
        // The record first, then the ornament: award_ornament() saves the tier and then waits on its banner,
        // so a power-off during the banner must not lose the record. (The banner plays the jingle: the
        // result box then doesn't.)
        int mode = game.mode();
        bool record = false;
        bool banner = false;

        if(mode == MODE_ROYALE)
        {
            // A win counts for the person playing; the level's record is whoever has the most wins there.
            if(game.won())
            {
                record = sb::record_win(sb::win_tally::SNOWBALL_ROYALE, game.level(), sb::player_character());
            }

            banner = sb::award_ornament(sb::GAME_SNOWBALL, game.level(), game.won() ? 1 : 0) > 0;
        }
        else if(game.hits() > 0)
        {
            record = sb::submit_extra(sb::record_slot::SNOWBALL_ENDLESS, game.hits(), sb::player_character());
        }

        sb::show_top5_place();

        if(! banner)
        {
            sb::play_jingle(record || game.won() ? bn::music_items::jingle_record : bn::music_items::jingle_over);
        }

        // Everything fits in the box (rows 0..13) so the menu below (rows 14..19) doesn't cover it.
        sb::panel(3, 0, 24, 14);
        sb::label title, result, detail, heading, lines[LEVEL_COUNT], you_label, record_label;
        bn::string<40> d("Hits ");
        d.append(sb::to_text(game.hits()));
        d.append("/");
        d.append(sb::to_text(game.throws()));
        d.append("  Time ");
        d.append(sb::to_text(game.seconds()));
        d.append("s");

        if(mode == MODE_ROYALE)
        {
            constexpr const char* lost[] = { "Snowed under!", "You got cooked!", "Snow in your ears!" };
            static int last = -1;
            title.set(0, -71, game.won() ? "You win the fight!" : lost[sb::pick_line(3, last)],
                      game.won() ? sb::text_color::BLUE : sb::text_color::RED, sb::align::CENTER);
            bn::string<40> text(LEVELS[game.level()].name);
            text.append(": ");
            text.append(place_text(game.won() ? 1 : game.place()));
            text.append(" of ");
            text.append(sb::to_text(game.people()));
            result.set(0, -59, text, sb::text_color::DARK, sb::align::CENTER);
            detail.set(0, -48, d, sb::text_color::DARK, sb::align::CENTER);
            heading.set(0, -32, "{ Most wins {", sb::text_color::RED, sb::align::CENTER);

            for(int l = 0; l < LEVEL_COUNT; ++l)
            {
                bn::string<40> best(LEVELS[l].name);
                best.append(":  ");
                int saved = sb::extra_score(SNOWBALL_RECORD_SLOT + l);

                if(saved > 0)
                {
                    best.append(record_value_text(saved));
                    best.append("  ");
                    best.append(sb::extra_name(SNOWBALL_RECORD_SLOT + l));
                }
                else
                {
                    best.append("---");
                }

                lines[l].set(-72, -20 + l * 11, best, l == game.level() ? sb::text_color::BLUE : sb::text_color::DARK);
            }

            int yours = sb::win_count(sb::win_tally::SNOWBALL_ROYALE, game.level(), sb::player_character());
            bn::string<40> mine(sb::character_name(sb::player_character()));
            mine.append(" on ");
            mine.append(LEVELS[game.level()].name);
            mine.append(": ");
            mine.append(yours > 0 ? record_value_text(yours) : bn::string<16>("no wins yet"));
            you_label.set(0, 12, mine, sb::text_color::DARK, sb::align::CENTER);
        }
        else
        {
            title.set(0, -71, "Endless", sb::text_color::BLUE, sb::align::CENTER);
            bn::string<40> text("You hit ");
            text.append(sb::to_text(game.hits()));
            text.append(game.hits() == 1 ? " person" : " people");
            result.set(0, -59, text, sb::text_color::DARK, sb::align::CENTER);
            detail.set(0, -48, d, sb::text_color::DARK, sb::align::CENTER);
            heading.set(0, -32, "{ Best {", sb::text_color::RED, sb::align::CENTER);
            bn::string<40> best = endless_record_text(false);
            lines[0].set(0, -20, best.empty() ? bn::string<40>("---") : best, sb::text_color::BLUE,
                         sb::align::CENTER);
            lines[1].set(0, -4, "High score only", sb::text_color::DARK, sb::align::CENTER);
        }

        for(int t = 0; t < 50; ++t)
        {
            if(record && t % 20 == 0)
            {
                record_label.set(0, 22, "{ NEW RECORD! {", sb::text_color::YELLOW, sb::align::CENTER);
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

#ifdef SBT_SNOW_BOT
    // Test builds: a bot plays you, round after round, and every round is logged with running totals (for tuning
    // the CPUs: decision 0014 aims at about 45% / 25% / 12% Battle Royale wins for a decent player).
    [[noreturn]] void autopilot_rounds(snowball_game& game)
    {
        // SBT_SNOW_BOT=1..3: that level; 4: Easy, Medium, Hard in turn.
        int rounds[LEVEL_COUNT] = {}, wins[LEVEL_COUNT] = {}, place_sum[LEVEL_COUNT] = {}, time_sum[LEVEL_COUNT] = {};
        int hit_sum[LEVEL_COUNT] = {};
        const int mode = SBT_SNOW_BOT_MODE;

        for(int n = 0; ; ++n)
        {
            int level = SBT_SNOW_BOT >= 4 ? n % LEVEL_COUNT : bn::clamp(SBT_SNOW_BOT - 1, 0, 2);
            game.reset(mode, level);
            game.set_hud_visible(true);

            bn::fixed cpu_peak, cpu_sum;
            int frames = 0, slow = 0;

            while(game.step())
            {
                sb::update();

                if(++frames > 60 && game.seconds() > 0)
                {
                    cpu_peak = bn::max(cpu_peak, bn::core::last_cpu_usage());
                    cpu_sum += bn::core::last_cpu_usage() / 64;
                    slow += bn::core::last_cpu_usage() > 1;
                }

                if(frames == 1200)
                {
                    BN_LOG("Snowball cpu: peak % ", (cpu_peak * 100).integer(), " average % ",
                           (cpu_sum * 6400 / frames).integer(), " frames over 100%: ", slow);
                    slow = 0;
                    cpu_peak = 0;
                    cpu_sum = 0;
                    frames = 0;
                }
            }

            int r = ++rounds[level];
            wins[level] += game.won();
            place_sum[level] += game.place();
            time_sum[level] += game.seconds();
            hit_sum[level] += game.hits();
            BN_LOG("Snowball autopilot ", mode == MODE_ROYALE ? "royale " : "endless ",
                   "bot", SBT_SNOW_BOT_STYLE, " ", LEVELS[level].name, " ", game.arena_name(), " round ", r, ": place ",
                   game.place(), " hits ", game.hits(), "/", game.throws(), " time ", game.seconds(), "s | wins ",
                   wins[level], "/", r, " (", wins[level] * 100 / r, "%) avg place x10 ", place_sum[level] * 10 / r,
                   " avg hits x10 ", hit_sum[level] * 10 / r, " avg time ", time_sum[level] / r, "s");
            // (Two lines: a log line has room for 255 letters, and more stops the game.)
            BN_LOG("Snowball turns: cpu turns ", game.turns(), " per min x10 ", game.turns_per_minute_x10(),
                   " jittery seconds ", game.busy_seconds(),
                   " by dodge ", game.busy_by(1), " detour ", game.busy_by(2), " turn ", game.busy_by(3), " slide ",
                   game.busy_by(4), " path ", game.busy_by(5), " charge ", game.busy_by(6), " cover ", game.busy_by(7));

            if(mode == MODE_ENDLESS)
            {
                game.log_endless();
            }

            game.clear_hud();
        }
    }
#endif
}

// The best record shown on the map, the intro and the high score list (sb_games.h: game_info::best_text):
// the hardest level with a Battle Royale winner: the most wins there, e.g. "Hard 7 wins by Bo".
bn::string<40> sb::snowball_best_text(bool compact)
{
    static constexpr const char* names[] = { "Easy", "Medium", "Hard" };
    return level_record_text(SNOWBALL_RECORD_SLOT, LEVEL_COUNT, names, record_value_text, compact);
}

// Records of the other modes for the High scores screen and the how-to's card (sb_games.h:
// game_info::mode_record). The names are the modes' names in MODES.
bool sb::snowball_mode_record(int index, const char*& name, bn::string<40>& text)
{
    if(index == 0 && progress::endless_unlocked(GAME_SNOWBALL))
    {
        name = MODES[MODE_ENDLESS].name;
        text = endless_record_text(true);
        return true;
    }

    return false;
}

void sb::snowball_run()
{
    bn::bg_palettes::set_transparent_color(bn::color(4, 6, 12));

    {
        snowball_game game;
        snowball_controls controls(game);
        play_music(bn::music_items::catch_song);
        fade_in();

#ifdef SBT_SNOW_WALL_AUDIT
        game.reset(MODE_ROYALE, 0);
        game.wall_audit();
        game.reset(MODE_ROYALE, 0);
#endif
#ifdef SBT_SNOW_ROLL_AUDIT
        game.roll_audit();
        game.reset(MODE_ROYALE, 0);
#endif

        if(game_intro_pages(GAME_SNOWBALL, ROYALE_PAGES, controls))
        {
#ifdef SBT_SNOW_BOT
            autopilot_rounds(game);
#else
            while(true)
            {
                // Endless is hidden until the Gold (decision 0104).
                bn::span<const game_mode> modes(MODES);

                if(! progress::endless_unlocked(GAME_SNOWBALL))
                {
                    modes = modes.first(1);
                    g_mode_choice = MODE_ROYALE;
                }

                bool chosen = mode_menu(GAME_SNOWBALL, modes, g_mode_choice, g_level_choice);
                panel_clear();

                if(! chosen)
                {
                    break;
                }

                // How to play in the pause menu: the pages of the mode being played.
                controls.set_mode(g_mode_choice);
                set_controls_pages(pages_for(g_mode_choice), &controls, GAME_SNOWBALL);
                game.reset(g_mode_choice, g_level_choice);
                game.set_hud_visible(true);
                bool quit = false;

                while(true)
                {
                    bool playing = game.step();
                    update();

                    if(bn::keypad::start_pressed() && playing)
                    {
                        if(game.over())
                        {
                            game.skip_to_result();      // the result is decided: show it (never lose a win)
                        }
                        else
                        {
                            game.set_hud_visible(false);
                            bool leave = game_pause(! game.ready());
                            game.set_hud_visible(true);
                            game.after_pause();

                            if(leave)
                            {
                                quit = true;
                                break;
                            }
                        }
                    }

                    if(! playing)
                    {
                        break;
                    }
                }

                if(quit)
                {
                    // Endless keeps its score when you quit (the hits are yours); a Battle Royale round
                    // given up counts for nothing.
                    if(game.mode() == MODE_ENDLESS && game.hits() > 0)
                    {
                        submit_extra(record_slot::SNOWBALL_ENDLESS, game.hits(), player_character());
                        game.clear_hud();
                        show_top5_place();
                    }

                    if(change_level_chosen())
                    {
                        game.clear_hud();       // Start > Change level (sb_ui.h): back to the mode menu
                        continue;
                    }

                    break;
                }

#ifdef SB_DEV
                BN_LOG("Snowball ", MODES[game.mode()].name, " ", LEVELS[game.level()].name, " ", game.arena_name(),
                       ": place ", game.place(), " won ", game.won() ? 1 : 0, " hits ", game.hits(), "/",
                       game.throws(), " time ", game.seconds(), "s cpu turns ", game.turns(), " per min x10 ",
                       game.turns_per_minute_x10(), " jittery seconds ", game.busy_seconds());
#endif
                game.clear_hud();

                if(! show_results(game))
                {
                    break;
                }

                play_music(bn::music_items::catch_song);
            }
#endif
        }

        game.clear_hud();
        set_controls_pages({}, nullptr);
        fade_out();
    }

    panel_clear();
}
