// Save data in SRAM: the best score for every game (plus who set it) and settings.
// Two copies are kept so a power-off in the middle of saving can't wipe the scores. Every change is written at once;
// story progress and high scores also show the save icon (save_icon_show() in sb_ui.h).
#ifndef SB_SAVE_H
#define SB_SAVE_H

#include "bn_string.h"

namespace sb
{
    // Reads SRAM. Call once at boot (main.cpp does this).
    void save_init();

    // ---- Save files (decision 0089): three, each with its own story, high scores and settings. Everything below reads
    // and writes the file being played. The one played last is loaded at boot; file 0 is where the only save used to be,
    // so an older save simply is file 1.
    constexpr int save_file_count = 3;
    int save_file();                        // the file being played (0..2)
    void select_save_file(int file);        // loads it (a new one starts fresh) and remembers it for the next boot
    void erase_save_file(int file);         // back to a new cartridge (both copies)
    // For the file screen: file `file`'s data behind every getter (sb_progress too) until save_peek_end(). Writes
    // nothing. Returns false if the file is empty (then the getters read a fresh save). Call nothing that saves between.
    bool save_peek_begin(int file);
    void save_peek_end();

    // ---- Top 5 (decision 0089): the five best runs of every mode with a score (the same person can be in it more
    // than once). submit_score() and submit_extra() keep them, so a game only submits each finished run once. (Ping Pong's
    // and Battle Royale's wins are ranked from the win tallies instead.)
    enum class score_board : signed char
    {
        NONE = -1, FLAPPY, CLIMB, FISHING, SLED, CROSS_COUNTRY, SNOWBALL, COUNT
        // (6-8 in the save are retired: Winter Derby's levels, decision 0104. A new board starts at 9.)
    };
    constexpr int top_places = 5;

    struct top_entry
    {
        int score = 0;          // as saved: higher = better, 0 = nobody
        int character = -1;
    };

    top_entry top_score(score_board board, int place);      // place 0..4
    // The place (0..4) the last submitted run took on its board, or -1 for none; and that board.
    int last_top_place();
    score_board last_top_board();
    void clear_last_top_place();            // (shown: show_top5_place() in sb_scores.h)

    // Best score for a game (0 if nobody has played yet) and the name of who set it ("" if none).
    int best_score(int game);
    const char* best_name(int game);

    // Records a finished game's score (and its place in the top 5, see above). Returns true (and saves) if it beat the old record.
    bool submit_score(int game, int score, int character);

    // Extra records, for games that keep more than one (e.g. one per difficulty or mode). Which game uses
    // which slot is listed in docs/decisions/0017-record-slots.md: use the names in sb::record_slot below,
    // never bare numbers. Higher = better, 0 = no record. 50 since save version 8 (decision 0066: 40 before; 50 is
    // the most that keeps save_data under 1024 bytes).
    constexpr int extra_record_count = 50;

    namespace record_slot
    {
        constexpr int PINGPONG_FIRST = 0;       // 0-2   Ping Pong: the most wins per level (win tally leader)
        constexpr int SLED_FIRST = 3;           // 3-5   unused since stage 4 (Snow Dash levels keep no score: 0030).
        //                                               Old saves may still hold level scores there: a new user
        //                                               clears them first (see 0030)
        //                                         6-8   retired (Pony Gallop): never reuse
        constexpr int FISHING_BEST = 9;         // 9     Ice Fishing: best score (one record, no levels)
        //                                         10-11 retired (the old Ice Fishing kept one per level: until
        //                                               its rewrite lands it still writes them): never reuse
        constexpr int CATCH_FIRST = 12;         // 12-14 retired (Gift Tower, replaced by Gingerbread Jump, whose best height is
        //                                               the game's best score: decision 0021): never reuse
        constexpr int SNOWBALL_FIRST = 15;      // 15-17 Snowball Fight: Battle Royale most wins per level (tally leader)
        constexpr int HORSE_FIRST = 18;         // 18-20 retired (Winter Derby's levels keep no score since decision 0104): never
        //                                               reuse. Nothing reads or writes them; the name stays as a marker
        constexpr int PROGRESS_EARNED = 21;     // 21    ornament progress: earned tiers (bit field, sb_progress)
        constexpr int PROGRESS_STATE = 22;      // 22    ornament progress: awarded tiers and flags (bit field)
        constexpr int HOWTO_FLAGS = 23;         // 23    instructions-read flags, one bit per game (internal)
        //                                         24    retired (Snow Dash Endless's old best score, from before a friend's
        //                                               visits replaced the golden gates: decision 0069): never reuse.
        //                                               Nothing reads or writes it any more
        constexpr int SLED_ENDLESS = 40;        // 40    Snow Dash Endless: best score. Moved from 24 to a fresh slot so
        //                                               every old save starts with no record (decision 0069). Listed
        //                                               here, next to its old slot
        constexpr int SNOWBALL_ENDLESS = 25;    // 25    Snowball Fight Endless: best score (hits)
        constexpr int SNOWBALL_TEAM_WINS = 26;  // 26    retired (Team 3v3's wins, gone in decision 0104): never reuse
        //                                         27    retired (Winter Derby's old Cross-country best, scored with the
        //                                               streak bonus up to x5, so inflated): never reuse. Nothing
        //                                               reads or writes it any more
        constexpr int HORSE_ENDLESS = 38;       // 38    Winter Derby Cross-country (Endless): best score, without the
        //                                               streak bonus. Moved from 27 to a fresh slot so every old save
        //                                               starts with no record (decision 0060). Listed here, next to
        //                                               its old slot, so the FIRST_FREE line below is the only change
        //                                               near the end of the list
        constexpr int PLAY_COUNTS = 28;         // 28    play counters for "most played" (packed, see below)
        constexpr int HORSE_ACCUM_FIRST = 29;   // 29-31 retired (Winter Derby's Accumulator, gone in decision
        //                                               0020): never reuse. Nothing reads or writes it; the
        //                                               name stays as a marker
        constexpr int FISHING_BIGGEST = 32;     // 32    retired (Ice Fishing's biggest fish, dropped in decision 0029):
        //                                               never reuse. Nothing reads or writes it; the name stays
        //                                               as a marker
        constexpr int FISHING_KING = 33;        // 33    King of the Pond: bait flag (bit 0), times caught (bits 1-8).
        //                                               A bit field: use sb::progress (has_king_bait() ...), never
        //                                               submit_extra (decision 0018)
        constexpr int PRESENTS_MORE = 34;       // 34    hidden presents 5-9 found (bits 0-4; 0-4 are in slot 22). A bit
        //                                               field: use sb::progress (present_found() ...), decision 0026
        constexpr int PINGPONG_MALONG = 35;     // 35    Ma Long, Ping Pong's secret opponent: beaten (bit 0, = the golden
        //                                               paddle), announced on the map (bit 1), wins (bits 2-9). A bit
        //                                               field: use sb::progress (malong_beaten() ...), decision 0040
        constexpr int AIDEN_SNOWMAN = 36;       // 36    Aiden's snowman on the map: hat (bits 0-1), scarf (bits 2-3), nose
        //                                               (bits 4-5). A bit field: use sb::progress (aiden_snowman()
        //                                               ...), decision 0048
        constexpr int SANTA_HAT = 37;           // 37    the Santa hat Cherry knits for the player, per character:
        //                                               character c given (bit 2c), worn (bit 2c+1). A bit field: use
        //                                               sb::progress (santa_hat_given() ...), decision 0058
        constexpr int SKIS = 39;                // 39    the skis Cherry gives you after the Snow Dash Gold: unlocked (bit 0,
        //                                               Endless shows), Cherry's walk-up done (bit 1). A bit field: use
        //                                               sb::progress (skis_unlocked() ...), decision 0065
        constexpr int EASTON = 41;              // 41    Easton the cat: character c has met him (bit c), he's had Billy's
        //                                               fish (bit 10). A bit field: use sb::progress (easton_met()
        //                                               ...), decision 0073
        constexpr int CLIMB_BABY = 42;          // 42    Gingerbread Jump's gingerbread man, who joins you the first time anyone reaches
        //                                               1000 m (bit 0). A bit field: use sb::progress
        //                                               (climb_baby_joined() ...), decision 0082
        constexpr int MALONG_WINS_FIRST = 43;   // 43-45 each person's wins against Ma Long, 7 bits each, 4 people a slot. Use
        //                                               sb::progress (malong_wins_of()), decision 0104. Reset story keeps them
        constexpr int JINGLE_BELLS = 46;        // 46    the pony's jingle bells Ella gives you after the Winter Derby Gold:
        //                                               unlocked (bit 0, Cross-country shows), her walk-up done (bit
        //                                               1). A bit field: use sb::progress (bells_unlocked() ...),
        //                                               decision 0113
        constexpr int FIRST_FREE = 47;          // 47-49 free (save version 8, decision 0066): claim the lowest in a
        //                                               decision file. An old save reads them as empty (0). More slots
        //                                               than 50 need a new save version AND a converter step in
        //                                               sb_save.cpp (decision 0066), and save_data must stay under 1024 bytes
    }

    static_assert(record_slot::FIRST_FREE <= extra_record_count);
    int extra_score(int slot);
    const char* extra_name(int slot);
    bool submit_extra(int slot, int score, int character);
    // Sets a slot's score even if it is lower (and saves), keeping its name. For slots used as bit fields
    // (sb_progress, docs/decisions/0005-ornament-progress.md) or counters, not for records.
    void set_extra_score(int slot, int score);

    // Win tallies (docs/decisions/0013-win-tallies.md, record_win() and win_leader() from 0017): how many times each
    // person won each level of a game, for records like "Hard: Bo 7 wins" (the person with the most wins). Counts
    // stop at 255. The leader (the most wins, and who has them) is kept in the game's level slot (SNOWBALL_FIRST /
    // PINGPONG_FIRST + level), so the map, the High scores screen and the ornament card show it through the game's
    // best_text like any other record ("Hard 7 wins by Bo").
    namespace win_tally
    {
        constexpr int SNOWBALL_ROYALE = 0;      // Snowball Fight Battle Royale (leader in SNOWBALL_FIRST + level)
        constexpr int PINGPONG = 1;             // Ping Pong (leader in PINGPONG_FIRST + level)
    }

    constexpr int win_tally_count = 2;
    constexpr int win_tally_levels = 3;
    constexpr int win_tally_people = 10;        // every character (sb_characters.h), checked in sb_save.cpp
    constexpr int win_tally_max = 255;          // a count stops here

    // `character` won `level`: adds one to their count and updates the level's leader (saved). Returns true when
    // that person holds the record now (took the lead or added to it): show "NEW RECORD!". On a tie, whoever got
    // there first keeps the lead. Out-of-range arguments do nothing and return false. Never write the leader slot
    // directly.
    bool record_win(int tally, int level, int character);

    // Only counts the win (saved) and returns the new count (0 if out of range): the leader slot is the caller's
    // job. Use record_win() instead.
    int add_win(int tally, int level, int character);

    // One person's wins on a level (0..win_tally_max).
    int win_count(int tally, int level, int character);

    // Who has the most wins on a level, and how many (character -1 and 0 wins if nobody has won it yet).
    struct win_lead
    {
        int character = -1;
        int wins = 0;
    };

    win_lead win_leader(int tally, int level);

    // Play counters for "most played" (record_slot::PLAY_COUNTS): 4 bits per game, packed. The map counts one
    // play each time a game is started from its door (world_map.cpp). When a counter would pass 15, every
    // counter is halved (rounded up, so a played game never drops back to 0): the order stays about right.
    void count_play(int game);                  // saved
    int play_count(int game);                   // 0..15, relative to the other games
    int most_played_game();                     // the game with the highest counter (lowest id on a tie), or -1

    // Settings > Reset story (decision 0064): puts the STORY back to a new cartridge's, and keeps every record. In one
    // save write it clears these extra record slots: PROGRESS_EARNED and PROGRESS_STATE (every ornament earned and
    // handed over, the intro and ending flags, presents 1-5 and the snowman outfits), HOWTO_FLAGS (each game's
    // first-time controls pages show again), FISHING_KING (King of the Pond bait, catches, trophy), PRESENTS_MORE
    // (presents 6-10), PINGPONG_MALONG (Ma Long announced / beaten / wins, the golden paddle), AIDEN_SNOWMAN,
    // SANTA_HAT (every character's Santa hat: decision 0058), SKIS (the skis and Cherry's walk-up: decision 0065),
    // EASTON (decision 0073), CLIMB_BABY (Gingerbread Jump's gingerbread man: decision 0082) and JINGLE_BELLS (the
    // pony's bells and Ella's walk-up: decision 0113).
    // It keeps the best scores, every record slot, the win tallies, the play counters, music on/off, the last
    // character and the Snow Dash ghost area. Earned tiers are only ever set by report_result() (never worked out
    // from the kept records), so after a reset every ornament has to be won again by playing.
    // The caller forgets the map's own memory and goes back to the title (world_map.cpp run_exit_action()).
    // Story slots claimed later must be added to its list (sb_save.cpp) and to the self-test's "reset:" checks.
    void save_reset_story();

    // The best record of a game as text for the map, intro and high score screens, e.g. "1234 by Adam"
    // (Ping Pong: "Hard 12 wins by Adam"). Empty if nobody has a record yet. `compact` drops the "by" and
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
        bn::string<16> (*value_text)(int value) = nullptr;  // the game's own formatting ("41.3s", "12 wins")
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

    // Writes the current data to SRAM (the setters above already call it). The write is done when it returns: nothing
    // is buffered in the ROM (bn::sram copies straight into cartridge SRAM). Settings > Save & Exit calls it once more
    // anyway (then the save files' screen, decision 0089); an emulator then writes SRAM to its .sav / .srm file itself (decision 0064).
    void save_write();

    // Settings > Multi-player (decision 0125): writes a note in SRAM that asks the Miyoo to close the game and open
    // Multi-player. multiplayer/park/park.sh sees it once the emulator has written the save file. Every call changes it.
    void save_ask_multiplayer();

    // ---- Old save states (decision 0113). An emulator's save state brings back the game's memory but not SRAM, so after
    // loading one (Onion does that by itself at every start) SRAM can hold a newer save, an erased file or another
    // one's progress. The game remembers what it last read or wrote in every block of the save (the three files, the
    // top 5s, the last file played). If SRAM holds anything else, nothing is written: the game starts again from SRAM
    // (sb_restart.h). Checked before every write, and here a few times a second (sb::update()). Off while SRAM doesn't
    // work at all, or if it made the game restart 3 times in 5 minutes: the game must stay playable.
    void save_guard_frame();

    // SRAM (docs/decisions/0007-dev-sram-area.md, 0089): 0-2047 file 0, 4096-8191 files 1 and 2, 8192-11263 the top 5 of
    // each file, 11264-11519 which file was played last. The files from 4096 on took over part of the old Snow Dash
    // ghost area (4096-18687, unused since decision 0023); the rest of it is still free:
    constexpr int sram_sled_ghosts_offset = 11520;
    constexpr int sram_sled_ghosts_size = 18688 - 11520;
}

#ifdef SB_DEV
namespace sb
{
    // ---- Dev ROM only (sb_dev.cpp, docs/decisions/0007-dev-sram-area.md) ----
    // Save snapshots copy the played file's main save area (both copies of save_data) as raw bytes, so a snapshot restores
    // exactly what the cartridge held, whatever the save version.
    constexpr int dev_main_save_size = 2048;

    // Copies the main save area to `sram_offset` and returns the checksum of the copied bytes.
    unsigned dev_copy_main_save_to(int sram_offset);

    // The checksum of dev_main_save_size bytes at `sram_offset` (to check a snapshot before restoring it).
    unsigned dev_sram_checksum(int sram_offset);

    // Copies dev_main_save_size bytes from `sram_offset` over the played file's save area (its top 5 starts again from
    // the records in it) and reloads it into RAM
    // (save_init()). The caller sets the player character again (set_player_character(last_character())).
    void dev_restore_main_save_from(int sram_offset);

    // Erases the main save area and reloads it: a brand new save (defaults, written back to SRAM).
    void dev_new_save();

#ifdef SB_SAVE_SELFTEST
    // make DEV=1 USERFLAGS="-DSB_SAVE_SELFTEST" (main.cpp runs it at boot): builds older save images in SRAM and
    // checks the converter (decision 0066), the fallback to the other copy, a fresh cartridge and a too-old save.
    // Logs SAVE PASS / SAVE FAIL lines. Overwrites the save (ends with a new one): use a scratch .sav.
    void save_selftest();
#endif
}
#endif

#endif
