// Dev ROM event log and automatic checks (christmas_park_dev.gba only).
//
// In the normal build (no SB_DEV) every macro here compiles to nothing and its arguments are NOT evaluated,
// so the gift ROM carries no logging code. In the dev build they print through BN_LOG, which the headless
// harness shows as "LOG: EV ..." / "LOG: CHECK FAIL ..." / "LOG: SHOT ...".
//
// Log grammar (keep to it: audits grep these lines). One space between fields, game ids are sb::game_id numbers:
//   EV scene <title|charselect|map|game:<id>|ornaments|ending|devmenu>
//   EV award <game> <tier>              a new ornament tier was earned (sb_progress)
//   EV unlock <game> <level>            a level became playable
//   EV handover <game> <tier>           a tier was handed over (hung on the tree)
//   EV save <ok|fail>                   the main save was written
//   EV record best <game> <value> <name>    a game's best score was beaten (sb_save.cpp submit_score)
//   EV record extra <slot> <value> <name>   an extra record was beaten (submit_extra; slots: decision 0017)
//   EV reset older_save                 save_init() found an older save version: a new save (no conversion)
//   EV reset story                      save_reset_story(): Settings > Reset story cleared the story slots
//   EV mode <game> <mode> <level>       sb::mode_menu() started a mode (its index; level -1 = a mode without levels)
//   EV play <game> <counter>            the map started a game: its play counter (sb::count_play) is now <counter>
//   EV win <tally> <level> <name> <n>   a win was counted in a win tally (sb::record_win, decision 0013): now <n>
//   EV present <index> <found_count>    a hidden present was found
//   EV snowman <index> <outfit>         a snowman outfit changed
//   EV king bait                        the King of the Pond bait was given (progress::give_king_bait, 0018)
//   EV king caught <n>                  the King of the Pond was caught: n times in all (progress::add_king_caught)
//   EV npc_roles ok <checks>            dev boot: the NPC stand-in table passed its checks (sb_characters.h)
//   EV variant <key>=<option letter>    a prototype variant was chosen (and once per variant at boot)
//   EV scenario <name>                  a dev scenario started
//   EV dev <what>                       anything else from the dev menu (preset, snapshot, checklist)
//   SHOT <name>                         ask the harness (--shot-on-log) to save a screenshot now
//   CHECK FAIL <check> <details>        an automatic check failed (a bug: clean play never prints one)
//   CHECK WARN <check> <details>        close to a limit, or worth a look; may show in clean play
//   CHECK OK <check>                    optional, for checks that run once (keep these rare)
//   STAT <what> ...                     verbose mode only (dev menu > Tools > Debug > verbose log): summaries
//
// Checks (the <check> word) and where they run:
//   save       sb_save.cpp save_write(): both SRAM copies read back after every write (tag, checksum, sequence,
//              the written copy equal to memory). "CHECK FAIL save slot<n> <why>", then "EV save fail". The other
//              copy isn't checked on the first write of a new save (save_init() fell back to defaults, also
//              for an older save version; Presets > New save). save_init() logs
//              "CHECK WARN save slot<n> invalid, using slot<m>" when one copy is spoiled and it uses the other.
//   progress   sb_progress.cpp, after every change: awarded <= earned, tiers 0..3, no stray bits in the two
//              progress records (and the King of the Pond slot 33), ending seen => every game's Gold handed over.
//              "CHECK FAIL progress <what>".
//              Also once at power-on (sb::dev::boot()), so a save that is already inconsistent is flagged.
//   locked     a level that isn't open was started: sb::level_menu() and progress::report_result().
//              "CHECK FAIL locked <game> <level>". (Ping Pong Training may use any level: it never reports a
//              result, so it's not checked.)
//   leak       resources not given back: "CHECK FAIL leak <name> sprites a->b palettes a->b ..." (only the
//              counts that changed). See scene_begin() / leak_guard below.
//   cpu        "CHECK FAIL cpu <scene> sustained <frames> frames >= 0.99" (busy for 60+ frames in a row) and
//              "CHECK FAIL cpu <scene> stutter <n> dropped frames in <m>" (8+ frames with a missed refresh within
//              16 frames of steady play; single hitches are normal, the first 30 frames of a scene are ignored).
//   palettes   "CHECK WARN palettes full <scene>": all 16 sprite palettes in use (once per scene; the map sits
//              at 15-16/16 normally, so this is a warning).
//   sprites    "CHECK WARN sprites <scene> <n>/128" when 120+ sprites are in use (once per scene).
//   draw_order two overlapping people drawn the wrong way round (check_draw_order(), called by the map).
//              Same BG priority: "CHECK FAIL draw_order ..." (at most 4 per scene, then one
//              "CHECK WARN draw_order <scene> more failures not shown"). With different BG priorities (one behind
//              the top layer) it's "CHECK WARN draw_order_gap ...": the gap from #52, not a bug. The map closes it
//              wherever it can (world_map.cpp sort_people(): the person higher up goes behind the top layer too
//              when nothing there overlaps them), so a gap line now means a spot where it couldn't.
//              Each gap pair is logged once per scene (up to 8 pairs, then one
//              "CHECK WARN draw_order_gap <scene> more pairs not shown"); the gaps never use up the FAIL lines.
//   draw_order_map  a person drawn in front of / behind the map's top layer the wrong way for where they stand
//              (check_depth(), checked against the depth audit's table): "CHECK FAIL draw_order_map ..." (at most
//              4 per scene, then "CHECK WARN draw_order_map <scene> more failures not shown").
//   npc_roles  dev boot (sb::dev::boot()): the NPC stand-in table (sb_characters.h) for every player: each role
//              filled by its default or stand-in, nobody twice, the player never, the guides' rule. "CHECK FAIL
//              npc_roles <player> <role> <why>".
//   tour       "CHECK FAIL tour stuck <step> <why>" (world_map.cpp, SCENARIO=tour only).
//
// Extra dev flags (with -DSB_DEV): -DSB_DEVLOG_VERBOSE forces verbose mode on (STAT lines: per-scene peaks when
// a scene changes, each dropped frame, leak checks that passed) without the dev menu; -DSB_DEVLOG_SELFTEST makes
// checks fire once on purpose at the first frame (use a scratch save: it writes the save), to prove they work.
// Each is announced with a "SELFTEST expect ..." line first. It fires: leak (scene and leak_guard), draw_order
// (wrong z, tie), draw_order_gap (one line for a pair repeated 6 times; a FAIL after it still shows),
// draw_order_map (once for a person checked 3 times in the same place), locked,
// progress, save (FAIL, a spoiled copy), save (WARN, save_init() falling back to the other copy), cpu stutter,
// cpu stutter + sustained (the busy step fires both). Not covered: palettes full, sprites, tour stuck,
// scenario unknown.
//
// Thresholds live in sb_devlog.cpp (top of the file). A check that fires in normal clean play is noise:
// tune its threshold rather than ignore it.
#ifndef SB_DEVLOG_H
#define SB_DEVLOG_H

#include "sb_test_flags.h"     // (sb_save.cpp gets the test switches through here)

#ifdef SB_DEV
    #include "bn_log.h"

    #define SB_EV(...) BN_LOG("EV ", __VA_ARGS__)
    #define SB_SHOT(name) BN_LOG("SHOT ", name)
    #define SB_CHECK(cond, ...) \
        do { if(! (cond)) { BN_LOG("CHECK FAIL ", __VA_ARGS__); } } while(false)
    #define SB_WARN(...) BN_LOG("CHECK WARN ", __VA_ARGS__)
    #define SB_DEV_ONLY(...) __VA_ARGS__

    // Shorthands for the functions below (nothing in the normal build).
    #define SB_SCENE(name) sb::devlog::scene(name)
    #define SB_SCENE_BEGIN(name) sb::devlog::scene_begin(name)
    #define SB_SCENE_END() sb::devlog::scene_end()
    #define SB_LEAK_GUARD(name) sb::devlog::leak_guard sb_leak_guard(name)   // one per scope
#else
    #define SB_EV(...) do { } while(false)
    #define SB_SHOT(name) do { } while(false)
    #define SB_CHECK(cond, ...) do { } while(false)
    #define SB_WARN(...) do { } while(false)
    #define SB_DEV_ONLY(...)

    #define SB_SCENE(name) do { } while(false)
    #define SB_SCENE_BEGIN(name) do { } while(false)
    #define SB_SCENE_END() do { } while(false)
    #define SB_LEAK_GUARD(name)
#endif

#ifdef SB_DEV

namespace bn
{
    class sprite_ptr;
}

namespace sb::devlog
{
    // ------------------------------------------------------------------------------------------------ scenes
    // Names the scene now on screen: logs "EV scene <name>" (only when it changes, so two callers may name
    // the same scene) and starts the per-scene limit tracking (peaks, the once-per-scene warnings). The name
    // is copied (up to 23 chars); scene_begin() also keeps the pointer for its leak line, so pass a literal there.
    // Use "game:<id>" for a game: game_scene_name(id) gives it.
    void scene(const char* name);
    const char* current_scene();
    const char* game_scene_name(int game_id);   // "game:0" .. "game:6" (static strings)

    // A scene with a leak check: call scene_begin() right before a scene builds itself and scene_end() right
    // after everything it made is destroyed. scene_begin() names the scene (as scene()) and records the
    // resource counts (sprites, sprite palettes, sprite tiles, BG tiles, BG map cells, affine matrices, BGs). scene_end()
    // gives the name back to the outer scene and, because Butano frees VRAM only at the next frame, compares
    // the counts after the next sb::update(): anything still above the baseline is
    // "CHECK FAIL leak <name> ...". So between scene_end() and the next sb::update() nothing new may be
    // created; if scene_begin()/scene_end() is called again first, the pending check runs right then (after
    // one extra bn::core::update(), dev build only). Nest up to 4 deep.
    //
    // WHERE THE MAP BUILDER MUST CALL THEM (world_map.cpp, run_exit_action()):
    //     case action::PLAY:
    //         SB_SCENE_BEGIN(sb::devlog::game_scene_name(arg));
    //         game(arg).run();
    //         panel_clear();
    //         SB_SCENE_END();
    //         break;
    //     (same for ORNAMENTS -> "ornaments", ENDING -> "ending", CHANGE_CHARACTER -> "charselect")
    // The existing update() after the switch is the frame the check waits for. world_map_scene() itself
    // logs SB_SCENE("map") when it has built itself (and again after each run_exit_action, since the map
    // rebuilds). The title / character select scenes call SB_SCENE("title") / SB_SCENE("charselect").
    void scene_begin(const char* name);
    void scene_end();

    // A cheap leak check for a box or banner inside a scene (a function's locals): records sprites, sprite
    // palettes and affine matrices when made and checks them when destroyed (those are freed at once; tiles
    // are only freed at the next frame, so they aren't checked here). Declare it FIRST in the function, so
    // it's destroyed after every label: SB_LEAK_GUARD("message"); Skipped while the music toast shows.
    class leak_guard
    {

    public:
        explicit leak_guard(const char* name);
        ~leak_guard();

        leak_guard(const leak_guard&) = delete;
        leak_guard& operator=(const leak_guard&) = delete;

    private:
        const char* _name;
        int _sprites;
        int _palettes;
        int _affine;
        bool _toast;
    };

    // ------------------------------------------------------------------------------------------ draw order
    // Two people (any sprites standing on the map: the player, NPCs, the horse, the reindeer) that overlap:
    // the one lower on the screen (bigger y: their feet are lower) must be drawn in front. Draw order in
    // Butano: the smaller bg_priority is in front; with the same bg_priority the smaller z_order is in front;
    // with both equal it depends on creation order, which is reported as "tie" (unless the y is equal too).
    // Logs "CHECK FAIL draw_order <scene> <a_name>(y,prio,z) over <b_name>(y,prio,z)" for the wrong pair.
    // Returns true if the order is right (or they don't need one). At most 4 FAIL lines per scene, then a
    // "CHECK WARN draw_order <scene> more failures not shown" line. A pair on different BG priorities is
    // "CHECK WARN draw_order_gap ..." instead, once per pair per scene, with its own budget (see the top).
    bool check_draw_order(const char* a_name, int a_y, int a_bg_priority, int a_z_order,
                          const char* b_name, int b_y, int b_bg_priority, int b_z_order);

    // The same for two sprites: checks only if both are visible and they overlap by world_map.cpp's
    // sort_people() rule (|dx| < 16 and |dy| < 32), using their y, bg_priority and z_order.
    // Call it from sort_people() (dev only) after setting the z orders, for the player against every NPC (and
    // NPCs against each other if cheap): SB_DEV_ONLY(sb::devlog::check_draw_order("player", player, "npc", n.sprite);)
    // Note the top-layer gap: someone behind a tree/house uses bg_priority 3, everyone else 2, so two
    // overlapping people on different sides of a top-layer edge can come out wrong: that's what it's for.
    bool check_draw_order(const char* a_name, const bn::sprite_ptr& a, const char* b_name, const bn::sprite_ptr& b);

    // A person on the town map drawn in front of / behind the top layer (trees, houses, lamps...) the wrong
    // way for where they stand. world_map.cpp asks the table the depth audit worked out pixel by pixel
    // (tools/art/depth_audit.py, sb_world_layout.h world_depth) and calls this for the player and everyone
    // else every frame. x, feet: the person's centre x and feet line in map pixels (0..511).
    // Logs "CHECK FAIL draw_order_map <scene> <name> at x,feet (cell cx,cy) drawn behind the top layer, want in
    // front" (or the other way round), once while they stay there, at most 4 per scene, then one
    // "CHECK WARN draw_order_map <scene> more failures not shown".
    bool check_depth(const char* name, int x, int feet, bool drawn_behind, bool want_behind);

    // ------------------------------------------------------------------------------- hooks in shared code
    // (Already called from sb_core / sb_save / sb_progress / sb_ui. Not for scenes.)

    // sb::update(), after bn::core::update(): per-frame limits, the pending scene_end() check.
    // toast_visible: the music on/off notice is on screen (its sprites don't count as a leak).
    void frame(bool toast_visible);

    // The progress consistency check (sb_progress.cpp calls it after every change; cheap, safe to call any time).
    // Returns true if consistent.
    bool check_progress();

    // A level is being started: "CHECK FAIL locked <game> <level>" if it isn't open. Returns true if open.
    bool check_level_open(int game, int level);

    // Verbose mode (dev menu > Tools > Debug): sb::dev::verbose_log_enabled(). Extra STAT lines when on.
    bool verbose();
}

#endif

#endif
