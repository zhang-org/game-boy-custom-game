// Prototype variants: alternative versions of a game or setting that the dev ROM can switch between, so Adam
// and Charly can play them side by side and tell Claude which one to keep.
//
// Game code asks sb::variant(sb::variant_id::X) and gets the chosen option (0 = A, 1 = B, ...).
// - Normal build: a constexpr lookup of the default option. The gift ROM keeps one fixed version and carries
//   no switching code or menu.
// - Dev build (SB_DEV): the current choice, picked on the dev menu's "Variants" page and kept in the dev SRAM
//   area (decision 0007). Every choice is logged as "EV variant <key>=<letter>".
//
// Workflow: add an entry with 2-3 options here, make the game read it, let Adam and Charly play them, then
// make the winner the code's only version and delete the entry (and the losing code).
#ifndef SB_VARIANTS_H
#define SB_VARIANTS_H

namespace sb
{
    // One id per switchable setting. Owned by sb_variants (dev ROM builder D5); add entries at the end.
    enum class variant_id
    {
        COUNT
    };

    struct variant_info
    {
        const char* key;            // short, for the log: "flappy_gravity"
        const char* title;          // for the menu: "Jingle Flap gravity"
        const char* options[4];     // option names, nullptr after the last: "Soft", "Snappy", "Floaty"
        int default_option;         // what the normal build plays
    };

    const variant_info& variant_entry(variant_id id);

#ifdef SB_DEV
    int variant(variant_id id);
    void set_variant(variant_id id, int option);    // saved in dev SRAM, logged
    void variants_init();                           // load the choices from dev SRAM (called at boot)
    void variants_menu();                           // the dev menu's "Variants" page (returns on B)
#endif
}

#endif
