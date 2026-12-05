// Prototype variants: alternative versions of a game or setting that the dev ROM can switch between, so Adam
// and Charly can play them side by side and tell Claude which one to keep.
//
// Game code asks sb::variant(sb::variant_id::X) and gets the chosen option (0 = A, 1 = B, ...).
// - Normal build: a constexpr lookup of the default option. The gift ROM keeps one fixed version and carries
//   no switching code or menu.
// - Dev build (SB_DEV): the current choice, picked on the dev menu's "Variants" page and kept in the dev SRAM
//   area (decision 0007, bytes 18944-19199). Every choice is logged as "EV variant <key>=<letter>", once per
//   variant at boot and again whenever it's changed.
//
// Workflow: add an entry with 2-3 options here, make the game read it, let Adam and Charly play them, then
// make the winner the code's only version and delete the entry (and the losing code).
//
// How to add a variant:
//   1. Add an id to variant_id (anywhere before COUNT) and a row at the same position in VARIANTS below:
//      a short unique key for the log, a menu title, 2-4 short option names, and the default (what the gift
//      ROM plays: normally 0 = the current behaviour).
//   2. In the game, read sb::variant(id) once when a round starts (not every frame) and pick the values from a
//      small constexpr table indexed by the option, so the normal build folds it to the default's values.
//   3. That's all: the Variants page lists it, the dev save keeps it (stored by key, so adding or deleting
//      entries never mixes up the others), and the log stamps it.
//
// Big run teams (docs/decisions/0008-game-redesigns.md): each team has a SPARE_<team> id and row below, hidden
// from the menu (title nullptr). To use it, edit only your own id's line and your own row: rename the id and the
// key (e.g. SPARE_SLED -> SLED_ENDLESS_SPEED, "sled_endless_speed"), give it a title and options. Need a second
// one? Add it right after your own row, never at the end, so two teams never touch the same lines.
#ifndef SB_VARIANTS_H
#define SB_VARIANTS_H

namespace sb
{
    // One id per switchable setting, in the same order as VARIANTS.
    enum class variant_id
    {
        FLAPPY_GRAVITY,     // Jingle Flap: how heavy the reindeer feels (gravity, flap and fall speed)
        FLAPPY_SPEEDUP,     // Jingle Flap: how much faster it gets at every "Faster!"
        HORSE_FORMAT,       // retired (decision 0020: the Accumulator is gone): hidden, always A = Course
        SNOWBALL_ARENA,     // Snowball Fight: Random (each round, as the gift plays) or always arena 1 / 2 / 3. Team S.
        SPARE_FISHING,      // reserved for team F (Ice Fishing), hidden until used
        CLIMB_FEEL,         // Star Climb: how the bounce feels, Normal (A) / Snappy (B) / Floaty (C). Decision 0021.
        SPARE_HORSE,        // reserved for team H (Show Jumping), hidden until used
        SLED_ENDLESS_PACE,  // Sled Dash Endless: how fast it starts and speeds up (Normal / Gentle / Steep). Team D.
        SPARE_POSTGAME,     // reserved for team P (after the ending, menus), hidden until used
        COUNT
    };

    // HORSE_FORMAT's options. Retired by decision 0020: the entry is hidden (title nullptr), so variant() always
    // gives HORSE_FORMAT_COURSE and the goal table (sb_progress.cpp) always uses GOALS. Show Jumping no longer reads
    // it; delete it with HORSE_ACCUMULATOR_GOAL in sb_progress.cpp in the next goal-table change.
    constexpr int HORSE_FORMAT_COURSE = 0;
    constexpr int HORSE_FORMAT_ACCUMULATOR = 1;

    struct variant_info
    {
        const char* key;            // short, for the log: "flappy_gravity"
        const char* title;          // for the menu: "Jingle Flap gravity" (nullptr = a reserved spare: hidden from
                                    // the menu and the log, always its default)
        const char* options[4];     // option names, nullptr after the last: "Soft", "Snappy", "Floaty"
        int default_option;         // what the normal build plays
    };

    // The registry: one row per variant_id, in the same order.
    inline constexpr variant_info VARIANTS[] = {
        { "flappy_gravity", "Jingle Flap gravity", { "Normal", "Snappy", "Floaty", nullptr }, 0 },
        { "flappy_speedup", "Jingle Flap speed-ups", { "Normal", "Gentle", "Steep", nullptr }, 0 },
        { "horse_format", nullptr, { "Course", "Accumulator", nullptr, nullptr }, 0 },
        { "snowball_arena", "Snowball arena", { "Random", "Fort", "Lanes", "Yard" }, 0 },
        { "spare_fishing", nullptr, { "A", "B", nullptr, nullptr }, 0 },
        { "climb_feel", "Star Climb bounce", { "Normal", "Snappy", "Floaty", nullptr }, 0 },
        { "spare_horse", nullptr, { "A", "B", nullptr, nullptr }, 0 },
        { "sled_endless_pace", "Sled Endless pace", { "Normal", "Gentle", "Steep", nullptr }, 0 },
        { "spare_postgame", nullptr, { "A", "B", nullptr, nullptr }, 0 },
    };

    static_assert(sizeof(VARIANTS) / sizeof(VARIANTS[0]) == int(variant_id::COUNT),
                  "sb_variants.h: one VARIANTS row per variant_id");

    const variant_info& variant_entry(variant_id id);

    // How many options an entry has (2..4).
    constexpr int variant_option_count(variant_id id)
    {
        int count = 0;

        while(count < 4 && VARIANTS[int(id)].options[count])
        {
            ++count;
        }

        return count;
    }

#ifdef SB_DEV
    int variant(variant_id id);
    void set_variant(variant_id id, int option);    // saved in dev SRAM, logged
    void variants_init();                           // load the choices from dev SRAM (called at boot)
    void variants_menu();                           // the dev menu's "Variants" page (returns on B)
#else
    // Normal build: always the default, known at compile time.
    constexpr int variant(variant_id id)
    {
        return VARIANTS[int(id)].default_option;
    }
#endif
}

#endif
