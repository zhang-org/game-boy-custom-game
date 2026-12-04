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
#ifndef SB_VARIANTS_H
#define SB_VARIANTS_H

namespace sb
{
    // One id per switchable setting. Owned by sb_variants (dev ROM builder D5); add entries at the end.
    enum class variant_id
    {
        FLAPPY_GRAVITY,     // Jingle Flap: how heavy the reindeer feels (gravity, flap and fall speed)
        FLAPPY_SPEEDUP,     // Jingle Flap: how much faster it gets at every "Faster!"
        FISHING_GOALS,      // Ice Fishing: the ornament goals (sb_progress.cpp; the gift ROM keeps 150/200/250)
        COUNT
    };

    struct variant_info
    {
        const char* key;            // short, for the log: "flappy_gravity"
        const char* title;          // for the menu: "Jingle Flap gravity"
        const char* options[4];     // option names, nullptr after the last: "Soft", "Snappy", "Floaty"
        int default_option;         // what the normal build plays
    };

    // The registry: one row per variant_id, in the same order.
    inline constexpr variant_info VARIANTS[] = {
        { "flappy_gravity", "Jingle Flap gravity", { "Normal", "Snappy", "Floaty", nullptr }, 0 },
        { "flappy_speedup", "Jingle Flap speed-ups", { "Normal", "Gentle", "Steep", nullptr }, 0 },
        { "fishing_goals", "Ice Fishing goals", { "Normal", "Harder", "Hardest", nullptr }, 0 },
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
