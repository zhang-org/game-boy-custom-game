#include "sb_save.h"

#include "bn_sram.h"

#include "sb_characters.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_text.h"

#ifdef SB_DEV
    #include "bn_log.h"
#endif

namespace sb
{
    namespace
    {
        // The last letter is the save version ('7': 40 extra records, docs/decisions/0017-record-slots.md, plus
        // the win tallies, docs/decisions/0013-win-tallies.md).
        // An older save is not converted: it starts fresh, and its Sled Dash ghosts are erased with it (decided
        // 2026-12-04, before anyone had the gift). Bump the letter whenever save_data's layout changes.
        constexpr char save_tag[8] = { 'S', 'N', 'O', 'W', 'B', 'R', 'Y', '7' };
        constexpr int slot_offsets[2] = { 0, 1024 };
        constexpr int main_save_area_size = 2048;   // both copies (docs/decisions/0007-dev-sram-area.md)
        constexpr int max_games = 8;

#ifdef SB_DEV
        // Dev ROM save check (save_write()): true until the first write after save_init() fell back to defaults
        // (a new save, or an older version that started fresh). That write's other copy is empty (or an older
        // version), so only the copy just written is checked. Set again by every save_init() that starts a new save
        // (also Presets > New save and save_reset_all()).
        bool g_dev_first_write = true;
#endif

        struct high_score
        {
            int score;
            int character;
            char name[8];
        };

        struct save_data
        {
            char tag[8];
            int sequence;
            high_score best[max_games];
            int music_on;
            int last_character;
            high_score extra[extra_record_count];
            unsigned char wins[win_tally_count][win_tally_levels][win_tally_people];   // see record_win()
            unsigned checksum;
        };

        static_assert(GAME_COUNT <= max_games);
        static_assert(win_tally_people == character_count, "a win tally counts every character");
        static_assert(sizeof(save_data) < 1024, "save_data must stay under 1024 bytes (two copies in 0-2047)");
        static_assert(sizeof(save_data) <= slot_offsets[1], "the first copy would overlap the second");

        // In EWRAM, like the copy save_init() reads: the save is about 1 KB, and IWRAM is the stack's
        // (DEVELOPMENT_NOTES section 10: a game hangs on its first screen when the stack runs out).
        BN_DATA_EWRAM_BSS save_data g_data;
        BN_DATA_EWRAM_BSS save_data g_scratch;     // save_init() and the dev ROM's read-back in save_write()

        unsigned checksum_of(const void* data, int size)
        {
            const unsigned char* bytes = static_cast<const unsigned char*>(data);
            unsigned sum = 0x1234567;

            for(int i = 0; i < size; ++i)
            {
                sum = (sum << 5) + sum + bytes[i];
            }

            return sum;
        }

        // The tag's first 7 letters ("SNOWBRY"), whatever the version.
        bool snowberry_tag(const char* tag)
        {
            for(int i = 0; i < 7; ++i)
            {
                if(tag[i] != save_tag[i])
                {
                    return false;
                }
            }

            return true;
        }

        bool valid(const save_data& data)
        {
            if(! snowberry_tag(data.tag) || data.tag[7] != save_tag[7])
            {
                return false;
            }

            if(data.checksum != checksum_of(&data, int(sizeof(save_data) - sizeof(unsigned))))
            {
                return false;
            }

            for(const high_score& entry : data.best)
            {
                if(entry.score < 0 || entry.name[7] != 0)
                {
                    return false;
                }
            }

            return data.last_character >= 0 && data.last_character < character_count;
        }

        void clear_entry(high_score& entry)
        {
            entry.score = 0;
            entry.character = -1;

            for(char& c : entry.name)
            {
                c = 0;
            }
        }

        void set_defaults()
        {
            g_data = save_data();

            for(int i = 0; i < 8; ++i)
            {
                g_data.tag[i] = save_tag[i];
            }

            for(high_score& entry : g_data.best)
            {
                clear_entry(entry);
            }

            for(high_score& entry : g_data.extra)
            {
                clear_entry(entry);
            }

            g_data.music_on = 1;
            g_data.last_character = 0;
            g_data.sequence = 0;
        }

        bool submit(high_score& entry, int score, int character)
        {
            if(score <= entry.score)
            {
                return false;
            }

            entry.score = score;
            entry.character = character;

            const char* name = character_name(character);
            int i = 0;

            for(; i < 7 && name[i]; ++i)
            {
                entry.name[i] = name[i];
            }

            for(; i < 8; ++i)
            {
                entry.name[i] = 0;
            }

            save_write();
            return true;
        }
    }

    void save_init()
    {
        // One copy at a time through g_scratch (no 2 KB of copies on the stack): the valid copy with the higher
        // sequence wins.
        bool valid_copy[2] = { false, false };
        bool older_version = false;
        int loaded = -1;

        for(int copy = 0; copy < 2; ++copy)
        {
            bn::sram::read_offset(g_scratch, slot_offsets[copy]);
            valid_copy[copy] = valid(g_scratch);
            older_version = older_version || (snowberry_tag(g_scratch.tag) && g_scratch.tag[7] < save_tag[7]);

            if(valid_copy[copy] && (loaded < 0 || g_scratch.sequence > g_data.sequence))
            {
                g_data = g_scratch;
                loaded = copy;
            }
        }

        if(loaded >= 0)
        {
#ifdef SB_DEV
            int other = 1 - loaded;

            if(! valid_copy[other])
            {
                BN_LOG("CHECK WARN save slot", other, " invalid, using slot", loaded);
            }
#endif
            return;
        }

#ifdef SB_DEV
        g_dev_first_write = true;       // a new save: the next write has no other copy to check
#endif

        // An older version of the save (an earlier build of the game)? It isn't converted: it starts fresh, and so
        // do its Sled Dash ghosts. (A fresh cartridge reads all 0xFF and keeps its ghost area as it is: empty.)
        if(older_version)
        {
            bn::sram::set_bytes(0xFF, sram_sled_ghosts_size, sram_sled_ghosts_offset);
            SB_EV("reset older_save");
        }

        set_defaults();
        save_write();
        save_write();
    }

    void save_write()
    {
        ++g_data.sequence;
        g_data.checksum = checksum_of(&g_data, int(sizeof(save_data) - sizeof(unsigned)));
        bn::sram::write_offset(g_data, slot_offsets[g_data.sequence & 1]);

#ifdef SB_DEV
        // Dev ROM: read both copies back. The one just written must be valid and equal to memory; the other one
        // valid with the sequence before (except on the first write of a new save: it has no other copy).
        bool ok = true;
        save_data& back = g_scratch;

        for(int copy = 0; copy < 2; ++copy)
        {
            bool written = copy == (g_data.sequence & 1);
            bn::sram::read_offset(back, slot_offsets[copy]);
            const char* why = nullptr;

            if(! valid(back))
            {
                why = "tag/checksum/fields invalid";
            }
            else if(written)
            {
                const unsigned char* a = reinterpret_cast<const unsigned char*>(&back);
                const unsigned char* b = reinterpret_cast<const unsigned char*>(&g_data);

                for(int i = 0; i < int(sizeof(save_data)) && ! why; ++i)
                {
                    if(a[i] != b[i])
                    {
                        why = "differs from memory";
                    }
                }
            }
            else if(! written && back.sequence != g_data.sequence - 1)
            {
                why = "sequence not the one before";
            }

            if(why && (written || ! g_dev_first_write))
            {
                BN_LOG("CHECK FAIL save slot", copy, " ", why, " (sequence ", back.sequence, ", expected ",
                       written ? g_data.sequence : g_data.sequence - 1, ")");
                ok = false;
            }
        }

        g_dev_first_write = false;
        SB_EV("save ", ok ? "ok" : "fail");
#endif
    }

    int best_score(int game)
    {
        return g_data.best[game].score;
    }

    const char* best_name(int game)
    {
        return g_data.best[game].name;
    }

    bool submit_score(int game, int score, int character)
    {
        bool beaten = submit(g_data.best[game], score, character);
        SB_DEV_ONLY(if(beaten) { SB_EV("record best ", game, " ", score, " ", character_name(character)); })
        return beaten;
    }

    int extra_score(int slot)
    {
        return g_data.extra[slot].score;
    }

    const char* extra_name(int slot)
    {
        return g_data.extra[slot].name;
    }

    bool submit_extra(int slot, int score, int character)
    {
        bool beaten = submit(g_data.extra[slot], score, character);
        SB_DEV_ONLY(if(beaten) { SB_EV("record extra ", slot, " ", score, " ", character_name(character)); })
        return beaten;
    }

    void set_extra_score(int slot, int score)
    {
        if(slot >= 0 && slot < extra_record_count && g_data.extra[slot].score != score)
        {
            g_data.extra[slot].score = score;
            save_write();
        }
    }

    // ---- Win tallies (decisions 0013 and 0017): g_data.wins[tally][level][character] counts that person's wins
    // (stops at win_tally_max). The level's leader is the record in leader_first[tally] + level: its score is the
    // leader's count.
    namespace
    {
        constexpr int leader_first[win_tally_count] = { record_slot::SNOWBALL_FIRST, record_slot::PINGPONG_FIRST };

        bool win_args_ok(int tally, int level, int character)
        {
            return tally >= 0 && tally < win_tally_count && level >= 0 && level < win_tally_levels &&
                   character >= 0 && character < win_tally_people;
        }

        // Adds one win (not saved) and returns the new count.
        int count_win(int tally, int level, int character)
        {
            unsigned char& count = g_data.wins[tally][level][character];

            if(count < win_tally_max)
            {
                ++count;
            }

            SB_EV("win ", tally, " ", level, " ", character_name(character), " ", int(count));
            return count;
        }

        // The level's leader record, if it really is one: a holder whose count is the record's score. Anything
        // else (SB_TEST_LONG_RECORDS' 99999, or a hand-edited save) counts as no leader, and the next win
        // replaces it.
        bool leader_valid(int tally, int level)
        {
            const high_score& entry = g_data.extra[leader_first[tally] + level];
            return entry.score > 0 && entry.character >= 0 && entry.character < win_tally_people &&
                   entry.score == g_data.wins[tally][level][entry.character];
        }
    }

    bool record_win(int tally, int level, int character)
    {
        if(! win_args_ok(tally, level, character))
        {
            return false;
        }

        int slot = leader_first[tally] + level;

        if(! leader_valid(tally, level))
        {
            clear_entry(g_data.extra[slot]);
        }

        int count = count_win(tally, level, character);

        // submit_extra() saves when the lead changes or grows; a win that doesn't lead still has to be saved.
        if(submit_extra(slot, count, character))
        {
            return true;
        }

        save_write();
        return false;
    }

    win_lead win_leader(int tally, int level)
    {
        win_lead lead;

        if(tally >= 0 && tally < win_tally_count && level >= 0 && level < win_tally_levels && leader_valid(tally, level))
        {
            const high_score& entry = g_data.extra[leader_first[tally] + level];
            lead.character = entry.character;
            lead.wins = entry.score;
        }

        return lead;
    }

    bn::string<40> score_record_text(int game, bool compact)
    {
        bn::string<40> text;

        if(best_score(game) > 0)
        {
            text.append(to_text(best_score(game)));
            text.append(compact ? "  " : " by ");
            text.append(best_name(game));
        }

        return text;
    }

    namespace
    {
        // Set by game_level_records() while it calls a game's best_text: level_record_text() fills it in.
        level_records* g_level_capture = nullptr;
        const char* g_pingpong_names[3] = {};      // Ping Pong's level names, for game_level_records()

        bn::string<16> pingpong_value_text(int value)
        {
            return bn::string<16>(pingpong_result_text(value));
        }
    }

    bn::string<40> level_record_text(int first_slot, int levels, const char* const* level_names,
                                     bn::string<16> (*value_text)(int value), bool compact)
    {
        if(g_level_capture)
        {
            *g_level_capture = { first_slot, levels, level_names, value_text };
        }

        bn::string<40> text;

        for(int level = levels - 1; level >= 0; --level)
        {
            int value = extra_score(first_slot + level);

            if(value > 0)
            {
                bn::string_view name = level_names[level];
                text.append(compact && name == "Medium" ? "Med" : name);
                text.append(" ");
                text.append(value_text(value));
                text.append(compact ? "  " : " by ");
                text.append(extra_name(first_slot + level));
                break;
            }
        }

        return text;
    }

    bn::string<40> best_record_text(int game, bool compact)
    {
        if(sb::game(game).best_text)
        {
            return sb::game(game).best_text(compact);
        }

        const char* by = compact ? "  " : " by ";

        bn::string<40> text;

        if(game == GAME_PINGPONG)
        {
            // The hardest difficulty with a record (a win beats any loss).
            int best_slot = -1;

            for(int slot = record_slot::PINGPONG_FIRST; slot < record_slot::PINGPONG_FIRST + 3; ++slot)
            {
                int value = extra_score(slot);

                if(value > 0 && (best_slot < 0 || pingpong_result_won(value) ||
                                 ! pingpong_result_won(extra_score(best_slot))))
                {
                    best_slot = slot;
                }
            }

            if(best_slot >= 0)
            {
                int level = best_slot - record_slot::PINGPONG_FIRST;
                text.append(compact && level == 1 ? "Med" : pingpong_level_name(level));
                text.append(" ");
                text.append(pingpong_result_text(extra_score(best_slot)));
                text.append(by);
                text.append(extra_name(best_slot));
            }

            return text;
        }

        return score_record_text(game, compact);
    }

    level_records game_level_records(int game)
    {
        level_records result;

        if(game == GAME_PINGPONG)
        {
            for(int level = 0; level < 3; ++level)
            {
                g_pingpong_names[level] = pingpong_level_name(level);
            }

            result = { record_slot::PINGPONG_FIRST, 3, g_pingpong_names, pingpong_value_text };
        }
        else if(sb::game(game).best_text)
        {
            // The game's best_text describes its levels to level_record_text() (if it has any): keep that.
            g_level_capture = &result;
            sb::game(game).best_text(true);
            g_level_capture = nullptr;
        }

        return result;
    }

    bn::string<40> level_record_value_text(const level_records& records, int level, bool compact)
    {
        bn::string<40> text;
        int slot = records.first_slot + level;
        int value = level >= 0 && level < records.levels ? extra_score(slot) : 0;

        if(value > 0)
        {
            text.append(records.value_text(value));
            text.append(compact ? "  " : " by ");
            text.append(extra_name(slot));
        }

        return text;
    }

    // The flags live in extra record 23 (record_slot::HOWTO_FLAGS: its score is a bit mask, one bit per game).
    bool howto_seen(int game)
    {
        return (g_data.extra[record_slot::HOWTO_FLAGS].score >> game) & 1;
    }

    void set_howto_seen(int game)
    {
        if(! howto_seen(game))
        {
            g_data.extra[record_slot::HOWTO_FLAGS].score |= 1 << game;
            save_write();
        }
    }

    // ---- Play counters (record_slot::PLAY_COUNTS): game g's counter in bits 4g..4g+3 (bits 28-31 stay 0, so the
    // number stays positive). Changing this packing means a new decision file (0017 describes it).
    namespace
    {
        constexpr int play_count_bits = 4;
        constexpr int play_count_max = (1 << play_count_bits) - 1;

        static_assert(GAME_COUNT * play_count_bits <= 31, "the play counters must fit in a positive int");

        int packed_play_count(int packed, int game)
        {
            return (packed >> (game * play_count_bits)) & play_count_max;
        }
    }

    void count_play(int game)
    {
        if(game < 0 || game >= GAME_COUNT)
        {
            return;
        }

        int packed = extra_score(record_slot::PLAY_COUNTS);

        if(packed_play_count(packed, game) == play_count_max)
        {
            // Full: halve every counter (rounded up, so a played game stays above 0) and keep counting.
            int halved = 0;

            for(int g = 0; g < GAME_COUNT; ++g)
            {
                halved |= ((packed_play_count(packed, g) + 1) / 2) << (g * play_count_bits);
            }

            packed = halved;
        }

        packed += 1 << (game * play_count_bits);
        set_extra_score(record_slot::PLAY_COUNTS, packed);
        SB_EV("play ", game, " ", packed_play_count(packed, game));
    }

    int add_win(int tally, int level, int character)
    {
        if(! win_args_ok(tally, level, character))
        {
            return 0;
        }

        int count = count_win(tally, level, character);
        save_write();
        return count;
    }

    int win_count(int tally, int level, int character)
    {
        if(! win_args_ok(tally, level, character))
        {
            return 0;
        }

        return g_data.wins[tally][level][character];
    }

    int play_count(int game)
    {
        if(game < 0 || game >= GAME_COUNT)
        {
            return 0;
        }

        return packed_play_count(extra_score(record_slot::PLAY_COUNTS), game);
    }

    int most_played_game()
    {
        int best = -1;

        for(int game = 0; game < GAME_COUNT; ++game)
        {
            if(play_count(game) > 0 && (best < 0 || play_count(game) > play_count(best)))
            {
                best = game;
            }
        }

        return best;
    }

    void save_reset_all()
    {
        SB_EV("reset all");
        bn::sram::set_bytes(0xFF, main_save_area_size, 0);
        bn::sram::set_bytes(0xFF, sram_sled_ghosts_size, sram_sled_ghosts_offset);
        save_init();
    }

    bool music_enabled()
    {
        return g_data.music_on;
    }

    void set_music_enabled(bool enabled)
    {
        g_data.music_on = enabled;
        save_write();
    }

    int last_character()
    {
        return g_data.last_character;
    }

    void set_last_character(int character)
    {
        if(g_data.last_character != character)
        {
            g_data.last_character = character;
            save_write();
        }
    }
}

#ifdef SB_DEV
namespace sb
{
    // Dev ROM snapshots (sb_save.h). SRAM is copied through a small buffer, so no 2 KB block sits on the stack.
    namespace
    {
        struct dev_chunk
        {
            unsigned char bytes[64];
        };

        static_assert(dev_main_save_size % sizeof(dev_chunk) == 0);

        unsigned dev_hash(unsigned sum, const dev_chunk& chunk)
        {
            for(unsigned char byte : chunk.bytes)
            {
                sum = (sum << 5) + sum + byte;
            }

            return sum;
        }
    }

    unsigned dev_copy_main_save_to(int sram_offset)
    {
        unsigned sum = 0x1234567;

        for(int at = 0; at < dev_main_save_size; at += int(sizeof(dev_chunk)))
        {
            dev_chunk chunk;
            bn::sram::read_offset(chunk, at);
            bn::sram::write_offset(chunk, sram_offset + at);
            sum = dev_hash(sum, chunk);
        }

        return sum;
    }

    unsigned dev_sram_checksum(int sram_offset)
    {
        unsigned sum = 0x1234567;

        for(int at = 0; at < dev_main_save_size; at += int(sizeof(dev_chunk)))
        {
            dev_chunk chunk;
            bn::sram::read_offset(chunk, sram_offset + at);
            sum = dev_hash(sum, chunk);
        }

        return sum;
    }

    void dev_restore_main_save_from(int sram_offset)
    {
        for(int at = 0; at < dev_main_save_size; at += int(sizeof(dev_chunk)))
        {
            dev_chunk chunk;
            bn::sram::read_offset(chunk, sram_offset + at);
            bn::sram::write_offset(chunk, at);
        }

        save_init();
    }

    void dev_new_save()
    {
        bn::sram::set_bytes(0xFF, dev_main_save_size, 0);
        save_init();
    }
}
#endif
