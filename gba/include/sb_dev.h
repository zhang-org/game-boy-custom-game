// Dev ROM (christmas_park_dev.gba, built with -DSB_DEV): dev menu, progress presets, save snapshots, the test
// checklist and scenarios. Nothing here exists in the normal build: include it and call it only inside
// #ifdef SB_DEV.
//
// Who does what:
// - sb_dev.cpp (dev menu core) sets up the *state* of a scenario (progress, presents, flags, player character)
//   and remembers which scenario is pending.
// - world_map.cpp takes the pending scenario when the map opens (take_pending_scenario()) and puts the player
//   in place and starts its trigger (handover, ending, ice, tour...).
#ifndef SB_DEV_H
#define SB_DEV_H

#ifdef SB_DEV

namespace sb::dev
{
    // Scenario list. Names (scenario_name()) are what `make dev SCENARIO=<name>` / `./build.sh dev -s <name>`
    // take, and what "EV scenario <name>" logs.
    enum class scenario
    {
        NONE,
        INTRO,              // "intro": fresh save, the story intro on the map
        HANDOVER_FLAPPY,    // "handover0" .. "handover6": a tier earned but not handed over, standing on that
        HANDOVER_PINGPONG,  //   game's doormat; the handover plays
        HANDOVER_SLED,
        HANDOVER_CATCH,
        HANDOVER_FISHING,
        HANDOVER_HORSE,
        HANDOVER_SNOWBALL,
        HANDOVER_MULTI,     // "multi": several tiers earned at once in one game: only the best is handed over
        LAST_GOLD,          // "lastgold": the last Gold handover with every present found, then the ending
        ICE,                // "ice": the ice present puzzle, starting at the shore
        PRESENT_LAST,       // "present10": 9/10 presents found and no Gold, standing next to the 10th
        MEDIUM_OPENED,      // "medium": Bronze earned (and handed over) in one game, so its Medium is open
                            //   (progress::level_unlocked() uses the earned tier). Any game from the dev menu;
                            //   Snow Dash with SCENARIO=medium.
        POST_ENDING,        // "postending": the park after the ending (star on the tree)
        OLD_ENDING,         // "oldending": a save from before v0.7 that saw the ending with 7 of the 10 presents: it
                            //   stays finished (decision 0105)
        GOLDS_FIRST,        // "goldsfirst": the last Gold handover with 3 presents still lost: no ending yet
        PRESENT_ENDING,     // "lastpresent": every Gold handed over, next to the last present: finding it starts
                            //   the ending
        AS_ADAM,            // "adam": play as Adam
        AS_CHARLY,          // "charly": play as Charly
        TOUR,               // "tour": the auto tour smoke test (world_map.cpp drives it)
        DEPTH,              // "depth": the draw order sweep: the player visits every spot next to a tree, roof,
                            //   lamp or snowman with a screenshot each (world_map.cpp, tools/art/depth_audit.py)
        IGLOO,              // "igloo": standing right above the igloo's fisher by the pond, facing them (A talks)
        LOOKS,              // "looks": a camera tour of the town for screenshots: every house, the tree and the
                            //   guides, the igloo, every path ("SHOT look_<name>", make_world.py LOOK_SPOTS)
        PRESENTS_ALL,       // "presents": all 10 hidden presents found (mid-game, no star yet), a step in front
                            //   of the tree: the pile under it ("SHOT scenario_presents")
        MALONG,             // "malong": Ping Pong Gold just earned (Silver handed over), on its doormat: the guides
                            //   hand it over; Ma Long is then in Ping Pong's menu (decision 0040)
        MALONG_BEAT,        // "malongbeat": the same, with Ma Long beaten once: you give Bo the golden paddle (decision 0108)
        KING_BAIT,          // "kingbait": back from Ice Fishing with its Gold (not handed over yet), on its doormat:
                            //   the guides hand over the ornament, then Billy walks up and gives the King bait
                            //   (decision 0037; as Billy: plays as Ella, so Billy is there)
        AS_BILLY,           // "asbilly": the same, played as Billy: his stand-in walks up and gives Billy his bait
        KING_CAUGHT,        // "kingcaught": the King bait, the King caught once and his trophy hung over the igloo,
                            //   right above the igloo: A, and the fisher brags (any player; as Billy, the stand-in)
        KING_FRESH,         // "kingfresh": back from Ice Fishing with the King just caught (trophy not hung yet), on
                            //   its doormat: the igloo's fisher walks up, thanks you and hangs the trophy (0037)
        KING_HUNT,          // "kinghunt": the King bait given, the King not caught yet, right above the igloo: A, and
                            //   the fisher's short lines about the King and the bait (they rotate)
        DOORS,              // "doors": right below the Wang family's front door, facing it: A says whose house it is
                            //   (decision 0047; every family house's door does the same)
        SKIS,               // "skis": back from Snow Dash with its Gold (Silver handed over), on its doormat: the
                            //   guides hand it over, then Cherry walks up and gives you the skis (decision 0065;
                            //   PLAYER=cherry: she gets her own out). Endless then shows in Snow Dash's menu
        BELLS,              // "bells": back from Winter Derby with its Gold (Silver handed over), on its doormat: the
                            //   guides hand it over, then Ella walks up with the pony's jingle bells (decision 0113;
                            //   PLAYER=ella: Alyssa does). Cross-country then shows in Winter Derby's menu
        EASTON,             // "easton": mid-game, on the left of Easton's patch of snow by the Wang house, facing him
                            //   (decision 0073; PLAYER=<name>: everyone gets on with him differently). Keeps who
                            //   he's met and Billy's fish (dev menu > Saves > Progress > Easton changes that)
        PLAY_FLAPPY,        // "flappy" .. "snowball" (decision 0068): play that game straight away, progress as it
        PLAY_PINGPONG,      //   is (dev menu > Games, or -s <game>); afterwards the map opens on its doormat.
        PLAY_SLED,          //   "sled" is Snow Dash (Cascade Mountain). Names: flappy, pingpong, sled, climb, fishing,
        PLAY_CLIMB,         //   horse, snowball.
        PLAY_FISHING,
        PLAY_HORSE,
        PLAY_SNOWBALL,
        COUNT
    };

    const char* scenario_name(scenario s);
    scenario scenario_from_name(const char* name);      // NONE if unknown

    // Boot: called by main() right after save_init() / ui_init() (also in SBT_CORE_GAME builds). Loads the dev
    // save area, variants and the checklist, and runs the progress check once. Returns true if a boot scenario
    // was compiled in (SB_DEV_SCENARIO), in which case its state is already set, it is pending, and main() skips
    // the title, the save files and character select and opens the map. A boot scenario plays as PLAYER=<name> (SB_DEV_PLAYER),
    // else Billy (not a guide, so both guides talk), except adam / charly. In an SBT_CORE_GAME build a boot
    // scenario is ignored ("CHECK WARN scenario <name> ignored ...") and this returns false.
    bool boot();

    // Starts a scenario: sets its state and makes it pending for the map. Used by the dev menu (after a
    // "Replace the progress?" question) and boot(). Keeps the current player (except adam / charly).
    void start_scenario(scenario s);

    // The map calls this once when it opens. Returns the pending scenario and clears it.
    scenario take_pending_scenario();
    // Which game a handover/medium/play scenario is about (sb::game_id), or -1.
    int scenario_game(scenario s);

    // The game a PLAY_<game> scenario still has to start (sb::game_id), or -1; clears it. world_map_scene() runs
    // it before the map builds itself; the pending scenario stays, so the map then opens on that game's doormat.
    int take_play_game();

    // The dev menu. `on_map` is true when opened from the map's Start menu. Returns true if the caller must
    // restart its scene (a preset, snapshot restore or scenario changed the state: the map reopens itself).
    bool open_menu(bool on_map);

    // Debug toggles (dev menu > Tools > Debug), saved in the dev SRAM area.
    bool map_overlay_enabled();
    bool verbose_log_enabled();

    // Checklist: ticks a checklist item from code, by its index. (The auto tour doesn't: the checklist is
    // for what a person tested.)
    void checklist_tick(int index);

    // ---- added by the dev menu core (D2) ----

    // Checklist indices (the menu shows "n/30 done"). Per-game items are FIRST + sb::game_id.
    enum checklist_item
    {
        CHECK_INTRO = 0,
        CHECK_HANDOVER_FIRST = 1,       // 1..7: a handover at each game's door
        CHECK_UNLOCK_FIRST = 8,         // 8..14: each game's Medium and Hard open after Bronze / Silver
        CHECK_ENDING = 15,
        CHECK_STAR = 16,                // the star on the tree after the ending
        CHECK_LAST_PRESENT = 17,        // the ending started by the last present (15: by the last Gold)
        CHECK_PRESENT_FIRST = 18,       // 18..22: each hidden present (present index 0..4; 1 is on the ice)
        CHECK_ICE = 23,                 // the ice puzzle (sliding to the present)
        CHECK_SNOWMEN = 24,
        CHECK_HIGH_SCORES = 25,         // Start > High scores
        CHECK_ORNAMENT_SCREEN = 26,
        CHECK_HOWTO = 27,               // every game's How to play
        CHECK_MUSIC = 28,               // Select toggles the music
        CHECK_CHARACTER = 29,           // changing the character from the map
        CHECKLIST_COUNT = 30
    };

    // Like start_scenario(s), with the game for MEDIUM_OPENED (ignored by the others; the default is Snow Dash).
    void start_scenario(scenario s, int game);

    // True while a scenario is pending (started but not yet taken by the map). main() uses it to skip the
    // character select after a scenario was picked on the title screen.
    bool scenario_pending();

    // The hidden present a scenario is about (ICE: 1, the one on the ice; PRESENT_LAST: the one still to find),
    // or -1. The map stands the player next to it (ICE: at the shore).
    int scenario_present(scenario s);

    // "abc1234 2026-12-04": SB_BUILD_COMMIT and SB_BUILD_DATE (fallbacks "dev" and "?").
    const char* build_stamp();
    const char* build_commit();     // just SB_BUILD_COMMIT (short enough for a corner of the title screen)
}

#endif

#endif
