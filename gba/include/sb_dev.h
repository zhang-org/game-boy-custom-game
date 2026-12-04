// Dev ROM (snowberry_dev.gba, built with -DSB_DEV): dev menu, progress presets, save snapshots, the test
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
        LAST_GOLD,          // "lastgold": the last Gold handover, then the ending
        ICE,                // "ice": the ice present puzzle, starting at the shore
        PRESENT_FIVE,       // "present5": 4/5 presents found, standing next to the 5th
        MEDIUM_OPENED,      // "medium": Bronze just handed over in a game, so its Medium has just opened
        POST_ENDING,        // "postending": the town after the ending (star on the tree)
        POST_ENDING_GOLD,   // "postgold": after the ending with all 5 presents (golden star)
        AS_ADAM,            // "adam": play as Adam
        AS_CHARLY,          // "charly": play as Charly
        TOUR,               // "tour": the auto tour smoke test (world_map.cpp drives it)
        COUNT
    };

    const char* scenario_name(scenario s);
    scenario scenario_from_name(const char* name);      // NONE if unknown

    // Boot: called by main() right after save_init() / ui_init(). Loads the dev save area, variants and the
    // checklist. Returns true if a boot scenario was compiled in (SB_DEV_SCENARIO), in which case its state is
    // already set, it is pending, and main() skips the title and character select and opens the map.
    bool boot();

    // Starts a scenario: sets its state and makes it pending for the map. Used by the dev menu and boot().
    void start_scenario(scenario s);

    // The map calls this once when it opens. Returns the pending scenario and clears it.
    scenario take_pending_scenario();
    // Which game a handover/medium scenario is about (sb::game_id), or -1.
    int scenario_game(scenario s);

    // The dev menu. `on_map` is true when opened from the map's Start menu. Returns true if the caller must
    // restart its scene (a preset, snapshot restore or scenario changed the state: the map reopens itself).
    bool open_menu(bool on_map);

    // Debug toggles (dev menu > Debug), saved in the dev SRAM area.
    bool map_overlay_enabled();
    bool verbose_log_enabled();

    // Checklist: ticks a checklist item from code (e.g. the tour), by its index.
    void checklist_tick(int index);
}

#endif

#endif
