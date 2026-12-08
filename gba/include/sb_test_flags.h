// Every compile-time test switch, in one place (decision 0068). All are off in the gift ROM: nothing here makes
// code, so including this header changes no ROM byte. The same table, with how to use each one, is in
// DEVELOPMENT_NOTES.md §11 "Test switches".
//
// Pattern: SBT_<AREA>_<WHAT>. AREA: CORE (boot / progress / any scene), MAP, FLAP (Jingle Flap), PONG (Ping
// Pong), SLED (Snow Dash, Cascade Mountain), CLIMB (Gingerbread Jump), FISH (Ice Fishing), HORSE (Winter Derby), SNOW (Snowball
// Fight). WHAT ends in _BOT for a bot that plays by itself; _BOT_<X> switches tune that bot.
//
// Pass them for one build: ./build.sh dev -u "-DSBT_CORE_GAME=6 -DSBT_SNOW_BOT=1" (Windows: .\build.ps1 -Dev
// -UserFlags "..."), or make DEV=1 USERFLAGS="...". Most need the dev ROM (its logs); the ones marked (any) also
// work in a normal build, which then prints a "not the gift ROM" warning.
//
// Not listed here (dev ROM plumbing, set by the Makefile / build scripts or documented on their own in §11):
// SB_DEV, SB_DEV_SCENARIO (-s), SB_DEV_PLAYER (-p), SB_BUILD_COMMIT / SB_BUILD_DATE (the build stamp), and the
// self-tests SB_PROGRESS_SELFTEST, SB_DEVLOG_SELFTEST, SB_DEVLOG_VERBOSE.
//
// ---- the switches (name = value: what it does)
// CORE
//   SBT_CORE_GAME=<id>            boot straight into one game, again after it exits (sb::game_id: 0 Flap, 1 Pong,
//                                 2 Sled, 3 Climb, 4 Fish, 5 Horse, 6 Snow). For bots and audits; people use the
//                                 dev menu's Games page (or -s flappy .. -s snowball) instead.
//   SBT_CORE_EARNED=<7 digits>    earned ornament tier (0-3) of each game at boot, in sb::game_id order (any)
//   SBT_CORE_AWARDED=<7 digits>   handed-over tier of each game at boot (any)
//   SBT_CORE_LONG_RECORDS[=0|1|2] the widest realistic records (text-fit checks); 0 Easy, bare = Medium, 2 all (any)
//   SBT_CORE_BEST=<score>         "New high score!" comes when a run passes this, whatever the record is (decision 0090)
//   SBT_CORE_ENDING               all presents found (saved), play the ending at boot, then the title (any)
//   SBT_CORE_ENDING_SEEN          mark the ending as seen at boot (saved; a new save undoes it) (any)
//   SBT_CORE_ORNAMENT_SCREEN      open the ornament screen at boot, again each time it closes (leak check) (any)
//   SBT_CORE_MODE_MENU            show the mode picker at boot, again after each choice, and log it (any)
//   SBT_CORE_CRASH=1|<frame>      the crash restart (decision 0113; gift ROM settings, so without dev): L+R+A an error,
//                                 L+R+B stuck in a loop, L+R+Up the stack runs out. A number from 10 up: an error that
//                                 many frames after every start (any)
//   SBT_CORE_SAVE_ICON            the save icon is always on (decision 0113): does it keep off every HUD and text? (any)
//   SBT_CORE_RESOURCE_LOG         log peak sprites / palettes / tiles / CPU, one SCENE line per scene (any)
// MAP
//   SBT_MAP_PRESENTS=<0-10>       that many hidden presents found at boot (any)
//   SBT_MAP_SANTA_HAT             everyone always wears Cherry's Santa hat (decision 0058)
//   SBT_MAP_START_X=<cell>, SBT_MAP_START_Y=<cell> [, SBT_MAP_START_DIR=0..3]
//                                 a boot scenario (-s) starts on this cell (0 down, 1 up, 2 left, 3 right)
//   SBT_MAP_LOOKS_TREE            -s looks: the camera tour goes round the tree instead (with SBT_MAP_PRESENTS)
//   SBT_MAP_REACT_SWEEP           the reactions' check (decision 0072): every free cell and facing, A really pressed
//   SBT_MAP_SPLAT_SWEEP           with -s depth: a snowball from every free cell each way, logged, a shot of every place
//                                 a splat can be (decision 0109)
//   SBT_MAP_EASTON_POSE=<frame>   Easton does only this when he's at home or with you (6: on his back, for his bite)
//   SBT_MAP_EASTON_SWEEP          Easton on every cell of his home, you on each side: Billy's fish and the bite, with shots
//   SBT_MAP_SCENE_AUDIT=1|2       logs two of the people, cats and pony on one cell, or a cat under someone's feet
//                                 (decision 0075); 2: also plays every walk scene as every character by itself
// FLAP (Jingle Flap)
//   SBT_FLAP_BOT                  hold R and the game flies itself (harness: hold R 900)
//   SBT_FLAP_CITY=<0-6>           every round starts in this city: 0 St. Louis, 1 Gainesville, 2 Seattle,
//                                 3 Bay Area, 4 Moorestown, 5 Madison, 6 West Lafayette (then the tour goes on)
// PONG (Ping Pong)
//   SBT_PONG_BOT=1|2|3            a bot plays your side (weak / average / strong), match after match, and logs
//   SBT_PONG_BOT_LEVEL=<0-3>      ... at this level (0 Easy .. 2 Hard, 3 Ma Long; default 3)
//   SBT_PONG_BOT_MATCHES=<n>      ... this many matches (default 30)
//   SBT_PONG_BOT_NOCHARGE         with SBT_PONG_BOT: never press A/B in a rally, log each whiff / lost point (PPNC)
//   SBT_PONG_BOT_POINTS           with SBT_PONG_BOT: log every shot (PPSHOT) and point (PPPOINT)
//   SBT_PONG_MALONG=1|2|3         Ma Long open (2: also beaten once, 3: Gold only, Bo hasn't told you yet)
//   SBT_PONG_MALONG_WIN           with SBT_PONG_MALONG: a match against Ma Long ends at once, won 5-3
//   SBT_PONG_SUPER                against Ma Long every return counts as mistimed: his Dragon Smash (decision 0088)
//   SBT_PONG_OPPONENT=<id>        the CPU opponent is this character (sb::chr)
// SLED (Snow Dash, Cascade Mountain; most with SBT_CORE_GAME=2)
//   SBT_SLED_BOT=1|2|3            a bot steers (weak / average / strong)
//   SBT_SLED_BOT_LAG=<frames>     the bot's reaction lag, for any skill
//   SBT_SLED_BOT_LOOP=0|1|2|3     the bot rides Easy / Medium / Hard / Endless again and again, logs each run
//   SBT_SLED_BOT_RUNS=<n>         ... this many runs (default 30)
//   SBT_SLED_FINISH=0|1|2         start that level a few seconds above its finish line
//   SBT_SLED_FINISH_LOSE=<digits> with SBT_SLED_FINISH: a boulder / far gate ... on the run-in (decision 0034)
//   SBT_SLED_MISS=0..3            three gates far off the way down (decision 0034)
//   SBT_SLED_PLAYER=<id>          ride as this character (sb::chr)
//   SBT_SLED_TRICK=0..3|9         a ramp in every section, that trick on every jump (9: each in turn)
//   SBT_SLED_WIPEOUT=0..3         one heart left and a boulder straight ahead: the wipeout scene
//   SBT_SLED_OBSTACLES            every obstacle look in rows beside the way down
//   SBT_SLED_NO_LAUNCH            the old jumps that landed on the log
//   SBT_SLED_REBASE=<px>          Endless moves distances back this often (default 16320), to test the rebase
//   SBT_SLED_SKIS                 the skis are always unlocked (decision 0067)
//   SBT_SLED_CALM                 ski Endless with no teacher, one friend's visit after another (decision 0069)
//   SBT_SLED_TOGETHER=0..3        every Together! trick: match, high five, switch sides, mirror (decision 0069)
//   SBT_SLED_SETUP=0..3           every visit's ramps: side by side, one big, follow, three small (decision 0069)
//   SBT_SLED_SEED=<n>             every run is hill n
//   SBT_SLED_WIPE_SEED=<runs>     that many ski wipeouts in a row, checks the helper's way (decision 0069)
// CLIMB (Gingerbread Jump)
//   SBT_CLIMB_BOT=1|2|3           a bot climbs (weak / average / strong), climb after climb, and logs each
//                                 (4: the sweep, every bot and a clumsy one from every place, 200 m each)
//   SBT_CLIMB_START=<metres>      start the climb that high
//   SBT_CLIMB_BABY=0|1            every climb without / with the gingerbread man, whatever the save says (decision 0082)
//   SBT_CLIMB_FALLS=<n>           with the bot: n forced falls over every place, checks each catch (decision 0082)
// FISH (Ice Fishing; most with SBT_CORE_GAME=4)
//   SBT_FISH_BOT[=1|2|3]          a bot fishes (weak / average / strong), run after run, and logs each
//   SBT_FISH_METER_SWEEP=<j>      the meter test: cast again and again, log how many were perfect (0 random, j aim)
//   SBT_FISH_NO_SHARK             no Ice Shark (to compare bot scores)
//   SBT_FISH_SHARK                the shark's shadow soon after the first fish, then every 4 s
//   SBT_FISH_PERFECT              every cast is perfect
//   SBT_FISH_PLAYER=<id>          play as this character (sb::chr; 2 = Billy)
//   SBT_FISH_STRIP=<n>            every reel starts with n fish on the line (the catch strip, decision 0042)
//   SBT_FISH_SEABED               the camera stays at the bottom and both scuba divers start on the screen
//   SBT_FISH_KING_SCENE           give the King bait; the first cast goes straight to the King's cutscene
//   SBT_FISH_KING_SCENE_NO_BAIT   the same without giving the bait
//   SBT_FISH_KING_BAIT            give the King of the Pond bait at boot (saved) (any)
// HORSE (Winter Derby; most with SBT_CORE_GAME=5)
//   SBT_HORSE_BOT=1|2|3           a bot rides (strong / average / weak) and logs each round
//   SBT_HORSE_BOT_DASH=<frames>   ... holds B (the duck dash) except this many frames before each takeoff
//   SBT_HORSE_BOT_HOLD=<frames>   ... holds A this long at every fence
//   SBT_HORSE_BOT_LOOP            ... rides round after round with no menus
//   SBT_HORSE_XC_ONLY=<kind>      every cross-country obstacle is this kind (horse_jumps.h obstacle_kind)
//   SBT_HORSE_BELLS               the pony's jingle bells are always unlocked (decision 0113)
//   SBT_HORSE_DUCK_SHEET          the duck audit before the game (SHOT horse_duck_*, decision 0060)
//   SBT_HORSE_FENCE_SHEET         the draw order audit past every obstacle before the game
// SNOW (Snowball Fight; with SBT_CORE_GAME=6)
//   SBT_SNOW_BOT=1..3|4           a bot plays you at that level (4: all three), round after round, and logs
//   SBT_SNOW_BOT_MODE=0|1         ... in Battle Royale / Endless
//   SBT_SNOW_BOT_STYLE=0..6       ... as a decent player / camper / button masher / strong player / expert / walker that
//                                 can't be hurt and never throws / the same, staying in one place
//   SBT_SNOW_HITS=<n>             Endless starts as tough as after n hits (decision 0114)
//   SBT_SNOW_HEART=<hits>         Endless: start with 2 hearts; the heart comes after that many hits, not 15 (0: at once; -1: 3 hearts, no heart)
//   SBT_SNOW_HITLOG               log every hit on you
//   SBT_SNOW_TRACK                log every CPU (TRK lines: jitter and overlaps) and you (YOU lines) every frame
//   SBT_SNOW_WALL_AUDIT           throw ~58 000 snowballs at a wall block first and check each knock (decision 0024)
//   SBT_SNOW_ROLL_AUDIT           roll all over every arena first, then act out your moves with screenshots (0110)
//
// Removed in decision 0068: SB_DEV_OVERLAY (dev menu > Tools > Debug > Map overlay does the same).
#ifndef SB_TEST_FLAGS_H
#define SB_TEST_FLAGS_H

// ---- old names (before decision 0068): still accepted, so older decisions' test steps keep working.
// Old name -> new name. (Each is #if-only: nothing here reaches the ROM.)
#if defined(SB_TEST_GAME) && ! defined(SBT_CORE_GAME)
    #define SBT_CORE_GAME SB_TEST_GAME
#endif
#if defined(SB_TEST_ORNAMENTS) && ! defined(SBT_CORE_EARNED)
    #define SBT_CORE_EARNED SB_TEST_ORNAMENTS
#endif
#if defined(SB_TEST_AWARDED) && ! defined(SBT_CORE_AWARDED)
    #define SBT_CORE_AWARDED SB_TEST_AWARDED
#endif
#if defined(SB_TEST_LONG_RECORDS) && ! defined(SBT_CORE_LONG_RECORDS)
    #define SBT_CORE_LONG_RECORDS SB_TEST_LONG_RECORDS
#endif
// (Both ways for this one: sb_save.cpp still reads the old name.)
#if defined(SBT_CORE_LONG_RECORDS) && ! defined(SB_TEST_LONG_RECORDS)
    #define SB_TEST_LONG_RECORDS SBT_CORE_LONG_RECORDS
#endif
#if defined(SB_TEST_ENDING) && ! defined(SBT_CORE_ENDING)
    #define SBT_CORE_ENDING SB_TEST_ENDING
#endif
#if defined(SB_TEST_ENDING_SEEN) && ! defined(SBT_CORE_ENDING_SEEN)
    #define SBT_CORE_ENDING_SEEN SB_TEST_ENDING_SEEN
#endif
#if defined(SB_TEST_ORNAMENT_SCREEN) && ! defined(SBT_CORE_ORNAMENT_SCREEN)
    #define SBT_CORE_ORNAMENT_SCREEN SB_TEST_ORNAMENT_SCREEN
#endif
#if defined(SB_TEST_MODE_MENU) && ! defined(SBT_CORE_MODE_MENU)
    #define SBT_CORE_MODE_MENU SB_TEST_MODE_MENU
#endif
#if defined(SB_RESOURCE_LOG) && ! defined(SBT_CORE_RESOURCE_LOG)
    #define SBT_CORE_RESOURCE_LOG SB_RESOURCE_LOG
#endif
#if defined(SB_TEST_PRESENTS) && ! defined(SBT_MAP_PRESENTS)
    #define SBT_MAP_PRESENTS SB_TEST_PRESENTS
#endif
#if defined(SB_TEST_SANTA_HAT) && ! defined(SBT_MAP_SANTA_HAT)
    #define SBT_MAP_SANTA_HAT SB_TEST_SANTA_HAT
#endif
#if defined(SB_TEST_START_X) && ! defined(SBT_MAP_START_X)
    #define SBT_MAP_START_X SB_TEST_START_X
#endif
#if defined(SB_TEST_START_Y) && ! defined(SBT_MAP_START_Y)
    #define SBT_MAP_START_Y SB_TEST_START_Y
#endif
#if defined(SB_TEST_START_DIR) && ! defined(SBT_MAP_START_DIR)
    #define SBT_MAP_START_DIR SB_TEST_START_DIR
#endif
#if defined(SB_LOOKS_TREE) && ! defined(SBT_MAP_LOOKS_TREE)
    #define SBT_MAP_LOOKS_TREE SB_LOOKS_TREE
#endif
#if defined(FLAPPY_AUTOPILOT) && ! defined(SBT_FLAP_BOT)
    #define SBT_FLAP_BOT FLAPPY_AUTOPILOT
#endif
#if defined(PINGPONG_AUTOPILOT) && ! defined(SBT_PONG_BOT)
    #define SBT_PONG_BOT PINGPONG_AUTOPILOT
#endif
#if defined(PINGPONG_BOT_LEVEL) && ! defined(SBT_PONG_BOT_LEVEL)
    #define SBT_PONG_BOT_LEVEL PINGPONG_BOT_LEVEL
#endif
#if defined(PINGPONG_BOT_MATCHES) && ! defined(SBT_PONG_BOT_MATCHES)
    #define SBT_PONG_BOT_MATCHES PINGPONG_BOT_MATCHES
#endif
#if defined(PINGPONG_BOT_NOCHARGE) && ! defined(SBT_PONG_BOT_NOCHARGE)
    #define SBT_PONG_BOT_NOCHARGE PINGPONG_BOT_NOCHARGE
#endif
#if defined(PINGPONG_BOT_POINTS) && ! defined(SBT_PONG_BOT_POINTS)
    #define SBT_PONG_BOT_POINTS PINGPONG_BOT_POINTS
#endif
#if defined(PINGPONG_TEST_MALONG) && ! defined(SBT_PONG_MALONG)
    #define SBT_PONG_MALONG PINGPONG_TEST_MALONG
#endif
#if defined(PINGPONG_TEST_MALONG_WIN) && ! defined(SBT_PONG_MALONG_WIN)
    #define SBT_PONG_MALONG_WIN PINGPONG_TEST_MALONG_WIN
#endif
#if defined(PINGPONG_TEST_OPPONENT) && ! defined(SBT_PONG_OPPONENT)
    #define SBT_PONG_OPPONENT PINGPONG_TEST_OPPONENT
#endif
#if defined(SLED_AUTOPILOT) && ! defined(SBT_SLED_BOT)
    #define SBT_SLED_BOT SLED_AUTOPILOT
#endif
#if defined(SLED_BOT_LAG) && ! defined(SBT_SLED_BOT_LAG)
    #define SBT_SLED_BOT_LAG SLED_BOT_LAG
#endif
#if defined(SLED_BOT_LOOP) && ! defined(SBT_SLED_BOT_LOOP)
    #define SBT_SLED_BOT_LOOP SLED_BOT_LOOP
#endif
#if defined(SLED_BOT_RUNS) && ! defined(SBT_SLED_BOT_RUNS)
    #define SBT_SLED_BOT_RUNS SLED_BOT_RUNS
#endif
#if defined(SLED_TEST_CALM) && ! defined(SBT_SLED_CALM)
    #define SBT_SLED_CALM SLED_TEST_CALM
#endif
#if defined(SLED_TEST_FINISH) && ! defined(SBT_SLED_FINISH)
    #define SBT_SLED_FINISH SLED_TEST_FINISH
#endif
#if defined(SLED_TEST_FINISH_LOSE) && ! defined(SBT_SLED_FINISH_LOSE)
    #define SBT_SLED_FINISH_LOSE SLED_TEST_FINISH_LOSE
#endif
#if defined(SLED_TEST_MISS) && ! defined(SBT_SLED_MISS)
    #define SBT_SLED_MISS SLED_TEST_MISS
#endif
#if defined(SLED_TEST_NO_LAUNCH) && ! defined(SBT_SLED_NO_LAUNCH)
    #define SBT_SLED_NO_LAUNCH SLED_TEST_NO_LAUNCH
#endif
#if defined(SLED_TEST_OBSTACLES) && ! defined(SBT_SLED_OBSTACLES)
    #define SBT_SLED_OBSTACLES SLED_TEST_OBSTACLES
#endif
#if defined(SLED_TEST_PLAYER) && ! defined(SBT_SLED_PLAYER)
    #define SBT_SLED_PLAYER SLED_TEST_PLAYER
#endif
#if defined(SLED_TEST_REBASE) && ! defined(SBT_SLED_REBASE)
    #define SBT_SLED_REBASE SLED_TEST_REBASE
#endif
#if defined(SLED_TEST_TRICK) && ! defined(SBT_SLED_TRICK)
    #define SBT_SLED_TRICK SLED_TEST_TRICK
#endif
#if defined(SLED_TEST_WIPEOUT) && ! defined(SBT_SLED_WIPEOUT)
    #define SBT_SLED_WIPEOUT SLED_TEST_WIPEOUT
#endif
#if defined(SB_TEST_SKIS) && ! defined(SBT_SLED_SKIS)
    #define SBT_SLED_SKIS SB_TEST_SKIS
#endif
#if defined(CLIMB_AUTOPILOT) && ! defined(SBT_CLIMB_BOT)
    #define SBT_CLIMB_BOT CLIMB_AUTOPILOT
#endif
#if defined(CLIMB_TEST_START) && ! defined(SBT_CLIMB_START)
    #define SBT_CLIMB_START CLIMB_TEST_START
#endif
#if defined(FISHING_AUTOPILOT) && ! defined(SBT_FISH_BOT)
    #define SBT_FISH_BOT FISHING_AUTOPILOT
#endif
#if defined(FISHING_METER_SWEEP) && ! defined(SBT_FISH_METER_SWEEP)
    #define SBT_FISH_METER_SWEEP FISHING_METER_SWEEP
#endif
#if defined(FISHING_NO_SHARK) && ! defined(SBT_FISH_NO_SHARK)
    #define SBT_FISH_NO_SHARK FISHING_NO_SHARK
#endif
#if defined(FISHING_TEST_KING_SCENE) && ! defined(SBT_FISH_KING_SCENE)
    #define SBT_FISH_KING_SCENE FISHING_TEST_KING_SCENE
#endif
#if defined(FISHING_TEST_KING_SCENE_NO_BAIT) && ! defined(SBT_FISH_KING_SCENE_NO_BAIT)
    #define SBT_FISH_KING_SCENE_NO_BAIT FISHING_TEST_KING_SCENE_NO_BAIT
#endif
#if defined(FISHING_TEST_PERFECT) && ! defined(SBT_FISH_PERFECT)
    #define SBT_FISH_PERFECT FISHING_TEST_PERFECT
#endif
#if defined(FISHING_TEST_PLAYER) && ! defined(SBT_FISH_PLAYER)
    #define SBT_FISH_PLAYER FISHING_TEST_PLAYER
#endif
#if defined(FISHING_TEST_SEABED) && ! defined(SBT_FISH_SEABED)
    #define SBT_FISH_SEABED FISHING_TEST_SEABED
#endif
#if defined(FISHING_TEST_SHARK) && ! defined(SBT_FISH_SHARK)
    #define SBT_FISH_SHARK FISHING_TEST_SHARK
#endif
#if defined(FISHING_TEST_STRIP) && ! defined(SBT_FISH_STRIP)
    #define SBT_FISH_STRIP FISHING_TEST_STRIP
#endif
#if defined(SB_TEST_KING_BAIT) && ! defined(SBT_FISH_KING_BAIT)
    #define SBT_FISH_KING_BAIT SB_TEST_KING_BAIT
#endif
#if defined(HORSE_AUTOPILOT) && ! defined(SBT_HORSE_BOT)
    #define SBT_HORSE_BOT HORSE_AUTOPILOT
#endif
#if defined(HORSE_AUTOPILOT_DASH) && ! defined(SBT_HORSE_BOT_DASH)
    #define SBT_HORSE_BOT_DASH HORSE_AUTOPILOT_DASH
#endif
#if defined(HORSE_AUTOPILOT_HOLD) && ! defined(SBT_HORSE_BOT_HOLD)
    #define SBT_HORSE_BOT_HOLD HORSE_AUTOPILOT_HOLD
#endif
#if defined(HORSE_AUTOPILOT_LOOP) && ! defined(SBT_HORSE_BOT_LOOP)
    #define SBT_HORSE_BOT_LOOP HORSE_AUTOPILOT_LOOP
#endif
#if defined(HORSE_XC_ONLY) && ! defined(SBT_HORSE_XC_ONLY)
    #define SBT_HORSE_XC_ONLY HORSE_XC_ONLY
#endif
#if defined(HORSE_TEST_DUCK_SHEET) && ! defined(SBT_HORSE_DUCK_SHEET)
    #define SBT_HORSE_DUCK_SHEET HORSE_TEST_DUCK_SHEET
#endif
#if defined(HORSE_TEST_FENCE_SHEET) && ! defined(SBT_HORSE_FENCE_SHEET)
    #define SBT_HORSE_FENCE_SHEET HORSE_TEST_FENCE_SHEET
#endif
#if defined(SNOWBALL_AUTOPILOT) && ! defined(SBT_SNOW_BOT)
    #define SBT_SNOW_BOT SNOWBALL_AUTOPILOT
#endif
#if defined(SNOWBALL_AUTOPILOT_MODE) && ! defined(SBT_SNOW_BOT_MODE)
    #define SBT_SNOW_BOT_MODE SNOWBALL_AUTOPILOT_MODE
#endif
#if defined(SNOWBALL_BOT) && ! defined(SBT_SNOW_BOT_STYLE)
    #define SBT_SNOW_BOT_STYLE SNOWBALL_BOT
#endif
#if defined(SNOWBALL_HITLOG) && ! defined(SBT_SNOW_HITLOG)
    #define SBT_SNOW_HITLOG SNOWBALL_HITLOG
#endif
#if defined(SNOWBALL_TRACK) && ! defined(SBT_SNOW_TRACK)
    #define SBT_SNOW_TRACK SNOWBALL_TRACK
#endif
#if defined(SNOWBALL_WALL_AUDIT) && ! defined(SBT_SNOW_WALL_AUDIT)
    #define SBT_SNOW_WALL_AUDIT SNOWBALL_WALL_AUDIT
#endif

#endif
