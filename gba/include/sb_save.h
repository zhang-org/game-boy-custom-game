// Save data in SRAM: the best score for every game (plus who set it) and settings.
// Two copies are kept so a power-off in the middle of saving can't wipe the scores.
#ifndef SB_SAVE_H
#define SB_SAVE_H

#include "bn_string.h"

namespace sb
{
    // Reads SRAM. Call once at boot (main.cpp does this).
    void save_init();

    // Best score for a game (0 if nobody has played yet) and the name of who set it ("" if none).
    int best_score(int game);
    const char* best_name(int game);

    // Records a finished game's score. Returns true (and saves) if it beat the old record.
    bool submit_score(int game, int score, int character);

    // Extra records, for games that keep more than one (e.g. one per difficulty). Which game uses which
    // slot is listed in docs/decisions/0002-record-slots.md. The last slot is used internally
    // (instructions-read flags).
    constexpr int extra_record_count = 24;
    int extra_score(int slot);
    const char* extra_name(int slot);
    bool submit_extra(int slot, int score, int character);
    // Sets a slot's score even if it is lower (and saves), keeping its name. For slots used as bit fields
    // (sb_progress, docs/decisions/0005-ornament-progress.md), not for records.
    void set_extra_score(int slot, int score);

    // The best record of a game as text for the map, intro and high score screens, e.g. "1234 by Adam"
    // (Ping Pong: "Hard 5-2 by Adam"). Empty if nobody has a record yet. `compact` drops the "by" and
    // shortens words, for the high score list.
    bn::string<40> best_record_text(int game, bool compact = false);

    // Helpers for a game's best_text function (sb_games.h):
    // the plain best score, e.g. "1234 by Adam" ...
    bn::string<40> score_record_text(int game, bool compact);
    // ... or the hardest level that has a record, from `levels` extra slots starting at `first_slot`,
    // e.g. "Hard 41.3s by Adam". `value_text` turns a saved value into text ("41.3s").
    bn::string<40> level_record_text(int first_slot, int levels, const char* const* level_names,
                                     bn::string<16> (*value_text)(int value), bool compact);

    // Has the player read (scrolled to the end of) a game's instructions at least once?
    bool howto_seen(int game);
    void set_howto_seen(int game);           // saved

    bool music_enabled();
    void set_music_enabled(bool enabled);   // saved

    int last_character();
    void set_last_character(int character); // saved

    // Writes the current data to SRAM (the setters above already call it).
    void save_write();
}

#endif
