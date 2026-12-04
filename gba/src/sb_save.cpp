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
        // The last letter is the save version. Older saves are converted in save_init():
        //   '1'/'2' (no extra records): everything is kept except the Ping Pong record (its scoring changed).
        //   '3' (8 extra records): everything is kept; the instructions-read flags move from extra slot 7 to
        //       the new last slot. Which game uses which slot: docs/decisions/0002-record-slots.md.
        constexpr char save_tag[8] = { 'S', 'N', 'O', 'W', 'B', 'R', 'Y', '4' };
        constexpr int v3_extra_count = 8;
        constexpr int slot_offsets[2] = { 0, 1024 };
        constexpr int max_games = 8;

#ifdef SB_DEV
        // Dev ROM save check (save_write()): true until the first write after save_init() fell back to defaults
        // or converted an old save. That write's other copy is empty (or the old format), so only the copy just
        // written is checked. Set again by every save_init() that starts a new save (also Presets > New save).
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
            unsigned checksum;
        };

        // The layout of version 3, only read to convert old saves.
        struct save_data_v3
        {
            char tag[8];
            int sequence;
            high_score best[max_games];
            int music_on;
            int last_character;
            high_score extra[v3_extra_count];
            unsigned checksum;
        };

        // The layout of versions 1 and 2, only read to convert old saves.
        struct save_data_old
        {
            char tag[8];
            int sequence;
            high_score best[max_games];
            int music_on;
            int last_character;
            unsigned checksum;
        };

        static_assert(GAME_COUNT <= max_games);
        static_assert(sizeof(save_data) < 1024);

        save_data g_data;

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

        template<typename Data>
        bool valid(const Data& data, char min_version, char max_version)
        {
            for(int i = 0; i < 7; ++i)
            {
                if(data.tag[i] != save_tag[i])
                {
                    return false;
                }
            }

            if(data.tag[7] < min_version || data.tag[7] > max_version)
            {
                return false;
            }

            if(data.checksum != checksum_of(&data, int(sizeof(Data) - sizeof(unsigned))))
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
        save_data slots[2];
        bn::sram::read_offset(slots[0], slot_offsets[0]);
        bn::sram::read_offset(slots[1], slot_offsets[1]);

        bool valid0 = valid(slots[0], save_tag[7], save_tag[7]);
        bool valid1 = valid(slots[1], save_tag[7], save_tag[7]);

        if(valid0 && (! valid1 || slots[0].sequence >= slots[1].sequence))
        {
            g_data = slots[0];
#ifdef SB_DEV
            if(! valid1)
            {
                BN_LOG("CHECK WARN save slot1 invalid, using slot0");
            }
#endif
            return;
        }

        if(valid1)
        {
            g_data = slots[1];
#ifdef SB_DEV
            if(! valid0)
            {
                BN_LOG("CHECK WARN save slot0 invalid, using slot1");
            }
#endif
            return;
        }

#ifdef SB_DEV
        g_dev_first_write = true;       // a new or converted save: the next write has no other copy to check
#endif

        // An older save? Convert it.
        save_data_v3 v3_slots[2];
        bn::sram::read_offset(v3_slots[0], slot_offsets[0]);
        bn::sram::read_offset(v3_slots[1], slot_offsets[1]);
        bool v3_0 = valid(v3_slots[0], '3', '3');
        bool v3_1 = valid(v3_slots[1], '3', '3');

        if(v3_0 || v3_1)
        {
            const save_data_v3& old = v3_0 && (! v3_1 || v3_slots[0].sequence >= v3_slots[1].sequence) ?
                                      v3_slots[0] : v3_slots[1];
            set_defaults();

            for(int i = 0; i < max_games; ++i)
            {
                g_data.best[i] = old.best[i];
            }

            for(int i = 0; i < v3_extra_count - 1; ++i)
            {
                g_data.extra[i] = old.extra[i];
            }

            g_data.extra[extra_record_count - 1] = old.extra[v3_extra_count - 1];   // instructions-read flags
            g_data.music_on = old.music_on;
            g_data.last_character = old.last_character;
            g_data.sequence = old.sequence;
            save_write();
            save_write();
            return;
        }

        save_data_old old_slots[2];
        bn::sram::read_offset(old_slots[0], slot_offsets[0]);
        bn::sram::read_offset(old_slots[1], slot_offsets[1]);
        bool old0 = valid(old_slots[0], '1', '2');
        bool old1 = valid(old_slots[1], '1', '2');
        set_defaults();

        if(old0 || old1)
        {
            const save_data_old& old = old0 && (! old1 || old_slots[0].sequence >= old_slots[1].sequence) ?
                                       old_slots[0] : old_slots[1];

            for(int i = 0; i < max_games; ++i)
            {
                g_data.best[i] = old.best[i];
            }

            clear_entry(g_data.best[GAME_PINGPONG]);
            g_data.music_on = old.music_on;
            g_data.last_character = old.last_character;
            g_data.sequence = old.sequence;
        }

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
        save_data back;

        for(int copy = 0; copy < 2; ++copy)
        {
            bool written = copy == (g_data.sequence & 1);
            bn::sram::read_offset(back, slot_offsets[copy]);
            const char* why = nullptr;

            if(! valid(back, save_tag[7], save_tag[7]))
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

    bn::string<40> level_record_text(int first_slot, int levels, const char* const* level_names,
                                     bn::string<16> (*value_text)(int value), bool compact)
    {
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

            for(int slot = 0; slot < 3; ++slot)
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
                text.append(compact && best_slot == 1 ? "Med" : pingpong_level_name(best_slot));
                text.append(" ");
                text.append(pingpong_result_text(extra_score(best_slot)));
                text.append(by);
                text.append(extra_name(best_slot));
            }

            return text;
        }

        if(game == GAME_SLED)
        {
            // The hardest course with a time.
            for(int course = 2; course >= 0; --course)
            {
                int slot = sled_record_slot() + course;

                if(extra_score(slot) > 0)
                {
                    text.append(compact && course == 1 ? "Med" : sled_course_name(course));
                    text.append(" ");
                    text.append(sled_record_text(extra_score(slot)));
                    text.append(by);
                    text.append(extra_name(slot));
                    break;
                }
            }

            return text;
        }

        return score_record_text(game, compact);
    }

    // The flags live in the last extra record (its score is a bit mask, one bit per game), so the
    // save layout stays the same.
    bool howto_seen(int game)
    {
        return (g_data.extra[extra_record_count - 1].score >> game) & 1;
    }

    void set_howto_seen(int game)
    {
        if(! howto_seen(game))
        {
            g_data.extra[extra_record_count - 1].score |= 1 << game;
            save_write();
        }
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
