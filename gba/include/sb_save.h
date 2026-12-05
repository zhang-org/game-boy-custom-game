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

    // Extra records, for games that keep more than one (e.g. one per difficulty or mode). Which game uses
    // which slot is listed in docs/decisions/0009-record-slots.md: use the names in sb::record_slot below,
    // never bare numbers. Higher = better, 0 = no record.
    constexpr int extra_record_count = 32;

    namespace record_slot
    {
        constexpr int PINGPONG_FIRST = 0;       // 0-2   Ping Pong Pals: best match result per level
        constexpr int SLED_FIRST = 3;           // 3-5   Sled Dash: best time per course (main mode)
        //                                         6-8   retired (Pony Gallop): never reuse
        constexpr int FISHING_BEST = 9;         // 9     Ice Fishing: best score (one record, no levels)
        //                                         10-11 retired (the old Ice Fishing kept one per level: until
        //                                               its rewrite lands it still writes them): never reuse
        constexpr int CATCH_FIRST = 12;         // 12-14 Gift Tower: best score per level
        constexpr int SNOWBALL_FIRST = 15;      // 15-17 Snowball Fight: Battle Royale most wins per level (0013)
        constexpr int HORSE_FIRST = 18;         // 18-20 Show Jumping: main mode, best round per level
        constexpr int PROGRESS_EARNED = 21;     // 21    ornament progress: earned tiers (bit field, sb_progress)
        constexpr int PROGRESS_STATE = 22;      // 22    ornament progress: awarded tiers and flags (bit field)
        constexpr int HOWTO_FLAGS = 23;         // 23    instructions-read flags, one bit per game (internal)
        constexpr int SLED_ENDLESS = 24;        // 24    Sled Dash Endless: best score
        constexpr int SNOWBALL_ENDLESS = 25;    // 25    Snowball Fight Endless: best score (hits)
        constexpr int SNOWBALL_TEAM_WINS = 26;  // 26    Snowball Fight Team 3v3: number of wins (a counter)
        constexpr int HORSE_ENDLESS = 27;       // 27    Show Jumping Endless: best score
        constexpr int PLAY_COUNTS = 28;         // 28    play counters for "most played" (packed, see below)
        constexpr int FIRST_FREE = 29;          // 29-31 free: claim one in a new decision file
    }

    static_assert(record_slot::FIRST_FREE < extra_record_count);
    int extra_score(int slot);
    const char* extra_name(int slot);
    bool submit_extra(int slot, int score, int character);
    // Sets a slot's score even if it is lower (and saves), keeping its name. For slots used as bit fields
    // (sb_progress, docs/decisions/0005-ornament-progress.md) or counters, not for records.
    void set_extra_score(int slot, int score);

    // Win tallies (docs/decisions/0013-win-tallies.md): how many times each person won each level of a game, for
    // records like "Hard: Bo 7 wins" (the person with the most wins). Counts stop at 255. The game shows the
    // leader through an extra record slot: add_win() returns the new count, and the game passes it to
    // submit_extra(its slot for that level, count, character), so the slot holds the most wins and who has them
    // (on a tie, whoever got there first keeps it).
    namespace win_tally
    {
        constexpr int SNOWBALL_ROYALE = 0;      // Snowball Fight Battle Royale (shown in SNOWBALL_FIRST + level)
        constexpr int PINGPONG = 1;             // Ping Pong Pals (free for its change to "most wins")
    }

    constexpr int win_tally_count = 2;
    constexpr int win_tally_levels = 3;
    constexpr int win_tally_people = 10;
    int add_win(int tally, int level, int character);     // saved; returns the new count (0 if out of range)
    int win_count(int tally, int level, int character);

    // Play counters for "most played" (record_slot::PLAY_COUNTS): 4 bits per game, packed. The map counts one
    // play each time a game is started from its door (world_map.cpp). When a counter would pass 15, every
    // counter is halved (rounded up, so a played game never drops back to 0): the order stays about right.
    void count_play(int game);                  // saved
    int play_count(int game);                   // 0..15, relative to the other games
    int most_played_game();                     // the game with the highest counter (lowest id on a tie), or -1

    // Erases everything the cartridge keeps for the player: the main save (records, ornaments, story flags,
    // presents, outfits, settings, play counters) and the Sled Dash ghosts, then starts a new save as on a
    // fresh cartridge (save_init()). For Settings > Reset progress. The caller then goes back to the intro.
    // The dev ROM's own areas (dev settings, variants, snapshots) are left alone.
    void save_reset_all();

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

    // Every level's record of a game, for the High scores details page (one row per level). A game describes its
    // levels to level_record_text() from its best_text; game_level_records() calls that best_text and keeps what it
    // passed, so no game file needs a new hook. Ping Pong (no best_text) is built in. levels = 0: the game keeps
    // one record (Jingle Flap, the new Ice Fishing), shown by best_record_text(). The names and value_text a game
    // passes must outlive the call (static arrays and functions, as every game's are).
    struct level_records
    {
        int first_slot = 0;
        int levels = 0;
        const char* const* names = nullptr;                 // "Easy", "Medium", "Hard"
        bn::string<16> (*value_text)(int value) = nullptr;  // the game's own formatting ("41.3s", "5-2")
    };

    level_records game_level_records(int game);

    // One level's record from game_level_records(), without the level name: "41.3s  Adam" (compact) or
    // "41.3s by Adam". Empty if that level has no record yet.
    bn::string<40> level_record_value_text(const level_records& records, int level, bool compact);

    // Has the player read (scrolled to the end of) a game's instructions at least once?
    bool howto_seen(int game);
    void set_howto_seen(int game);           // saved

    bool music_enabled();
    void set_music_enabled(bool enabled);   // saved

    int last_character();
    void set_last_character(int character); // saved

    // Writes the current data to SRAM (the setters above already call it).
    void save_write();

    // The Sled Dash ghost area of the cartridge SRAM (docs/decisions/0007-dev-sram-area.md). games/sled.cpp
    // checks that its ghosts fit; save_reset_all() erases it.
    constexpr int sram_sled_ghosts_offset = 4096;
    constexpr int sram_sled_ghosts_size = 18688 - 4096;
}

#ifdef SB_DEV
namespace sb
{
    // ---- Dev ROM only (sb_dev.cpp, docs/decisions/0007-dev-sram-area.md) ----
    // Save snapshots copy the main save area (both copies of save_data) as raw bytes, so a snapshot restores
    // exactly what the cartridge held, whatever the save version.
    constexpr int dev_main_save_size = 2048;

    // Copies the main save area to `sram_offset` and returns the checksum of the copied bytes.
    unsigned dev_copy_main_save_to(int sram_offset);

    // The checksum of dev_main_save_size bytes at `sram_offset` (to check a snapshot before restoring it).
    unsigned dev_sram_checksum(int sram_offset);

    // Copies dev_main_save_size bytes from `sram_offset` over the main save area and reloads it into RAM
    // (save_init()). The caller sets the player character again (set_player_character(last_character())).
    void dev_restore_main_save_from(int sram_offset);

    // Erases the main save area and reloads it: a brand new save (defaults, written back to SRAM).
    void dev_new_save();
}
#endif

#endif
