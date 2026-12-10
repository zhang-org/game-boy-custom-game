#include "sb_save.h"

#include <cstddef>

#include "bn_log.h"
#include "bn_sram.h"

#include "sb_characters.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_restart.h"
#include "sb_text.h"
#include "sb_ui.h"

namespace sb
{
    namespace
    {
        // ---- Save versions (docs/decisions/0066-save-converter.md) ----
        // The tag's last letter is the save version. '8': 50 extra records (docs/decisions/0017-record-slots.md and
        // 0066), plus the win tallies (docs/decisions/0013-win-tallies.md). Bump it whenever save_data's layout
        // changes, and ALWAYS add a converter step with it (see "Converter steps" below): the family's saves must
        // never start fresh. Versions older than oldest_convertible_version were never released: they start fresh,
        // and their Snow Dash ghosts are erased with them (decided 2026-12-04).
        constexpr char save_version = '8';
        constexpr char oldest_convertible_version = '7';
        constexpr char save_tag[8] = { 'S', 'N', 'O', 'W', 'B', 'R', 'Y', save_version };
        constexpr int slot_offsets[2] = { 0, 1024 };
        constexpr int main_save_area_size = 2048;   // both copies (docs/decisions/0007-dev-sram-area.md)
        constexpr int max_games = 8;

        // Save files (decision 0089): where file f's two copies start, its top 5 (two copies too) and the note of which
        // file was played last.
        constexpr int file_bases[save_file_count] = { 0, 4096, 6144 };
        constexpr int top_offset = 8192, top_copy_size = 512;
        constexpr int last_file_offset = 11264;
        static_assert(last_file_offset >= top_offset + save_file_count * top_copy_size * 2);
        static_assert(last_file_offset + 256 <= sram_sled_ghosts_offset);
        int g_file = 0;
        bool g_file_known = false;      // (read from SRAM by the first save_init())

        int copy_offset(int copy)
        {
            return file_bases[g_file] + slot_offsets[copy];
        }

#ifdef SB_DEV
        // Dev ROM save check (save_write()): true until the first write after save_init() fell back to defaults
        // (a new save, or an older version that started fresh) or converted an older version. That write's other
        // copy is empty (or an older version), so only the copy just written is checked. Set again by every
        // save_init() that starts a new save (also Presets > New save) or converts one.
        bool g_dev_first_write = true;
        int g_dev_conversions = 0;      // how many times save_init() converted an older save (the self-test checks it)
#endif

        struct high_score
        {
            int score;
            int character;
            char name[8];
        };

        // The current layout (version 8). Only ever ADD to it in a new version, keeping the fields before in the
        // same order, so a converter step stays a field-by-field copy.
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

        // Version 7 (v0.1 to v0.6.1, and the skiing PR): FROZEN. It is what old cartridges hold, so it must never
        // change, even when save_data does. Only the v7 -> v8 converter step reads it.
        constexpr int v7_extra_record_count = 40;

        struct save_data_v7
        {
            char tag[8];
            int sequence;
            high_score best[max_games];
            int music_on;
            int last_character;
            high_score extra[v7_extra_record_count];
            unsigned char wins[2][3][10];
            unsigned checksum;
        };

        static_assert(GAME_COUNT <= max_games);
        static_assert(win_tally_people == character_count, "a win tally counts every character");
        static_assert(sizeof(save_data) < 1024, "save_data must stay under 1024 bytes (two copies in 0-2047)");
        static_assert(sizeof(save_data) <= slot_offsets[1], "the first copy would overlap the second");
        static_assert(slot_offsets[1] + int(sizeof(save_data)) <= main_save_area_size,
                      "the second copy would spill out of the main save area");
        static_assert(main_save_area_size <= sram_sled_ghosts_offset, "the main save would overwrite the ghost area");
        static_assert(sizeof(save_data_v7) == 852, "the v7 layout is frozen: it is what old cartridges hold");
        static_assert(extra_record_count >= v7_extra_record_count, "v8 only adds record slots");
        static_assert(sizeof(save_data_v7::wins) == sizeof(save_data::wins), "v8 keeps v7's win tallies as they are");

        // In EWRAM, like the copy save_init() reads: the save is about 1 KB, and IWRAM is the stack's
        // (DEVELOPMENT_NOTES section 10: a game hangs on its first screen when the stack runs out).
        BN_DATA_EWRAM_BSS save_data g_data;
        BN_DATA_EWRAM_BSS save_data g_scratch;     // save_init() and the dev ROM's read-back in save_write()
        BN_DATA_EWRAM_BSS save_data_v7 g_old_v7;   // the v7 copy being converted (save_init())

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

        // Tag (with the version letter), checksum and a few fields, for any layout version (save_data, save_data_v7).
        template<typename Data>
        bool valid_as(const Data& data, char version)
        {
            if(! snowberry_tag(data.tag) || data.tag[7] != version)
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

        bool valid(const save_data& data)
        {
            return valid_as(data, save_version);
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

        // ---- Converter steps (docs/decisions/0066-save-converter.md) ----
        // One function per version step, "convert vN -> vN+1", each a field-by-field copy into the next layout with
        // the new fields set to what a fresh save holds. The sequence number is kept: save_init() then writes the
        // result once, to the copy the normal write logic picks (sequence + 1, so the OTHER copy), and the old copy
        // survives until the second write. A power cut in the middle leaves the old copy loadable, and the next boot
        // converts it again.
        //
        // To add version 9 later: freeze today's save_data as save_data_v8 (like save_data_v7), add
        // convert_v8_to_v9(), make load_older_save() also accept a v8 copy and chain the steps (v7 -> v8 -> v9),
        // and add the step to the self-test (save_selftest()).

        // v7 -> v8: extra_record_count 40 -> 50. Records 0-39 and everything else are copied as they are; the new
        // slots 40-49 start empty, like a fresh save's.
        void convert_v7_to_v8(const save_data_v7& old, save_data& out)
        {
            out = save_data();

            for(int i = 0; i < 8; ++i)
            {
                out.tag[i] = save_tag[i];
            }

            out.sequence = old.sequence;

            for(int game = 0; game < max_games; ++game)
            {
                out.best[game] = old.best[game];
            }

            out.music_on = old.music_on;
            out.last_character = old.last_character;

            for(int slot = 0; slot < extra_record_count; ++slot)
            {
                if(slot < v7_extra_record_count)
                {
                    out.extra[slot] = old.extra[slot];
                }
                else
                {
                    clear_entry(out.extra[slot]);
                }
            }

            for(int tally = 0; tally < win_tally_count; ++tally)
            {
                for(int level = 0; level < win_tally_levels; ++level)
                {
                    for(int person = 0; person < win_tally_people; ++person)
                    {
                        out.wins[tally][level][person] = old.wins[tally][level][person];
                    }
                }
            }

            out.checksum = 0;       // save_write() works it out
        }

#ifdef SB_DEV
        // Dev ROM: checks that a conversion kept everything.
        bool same_entry(const high_score& a, const high_score& b)
        {
            const unsigned char* x = reinterpret_cast<const unsigned char*>(&a);
            const unsigned char* y = reinterpret_cast<const unsigned char*>(&b);

            for(int i = 0; i < int(sizeof(high_score)); ++i)
            {
                if(x[i] != y[i])
                {
                    return false;
                }
            }

            return true;
        }

        bool empty_entry(const high_score& entry)
        {
            high_score empty;
            clear_entry(empty);
            return same_entry(entry, empty);
        }

        // True if `now` holds every field of the v7 save `old` (records 0-39, best scores, settings, last character,
        // win tallies) and empty slots 40-49. Logs the first difference (dev ROM). Used after a conversion and by the
        // self-test.
        bool same_as_v7(const save_data& now, const save_data_v7& old)
        {
            const char* what = nullptr;
            int at = -1;

            for(int game = 0; game < max_games && ! what; ++game)
            {
                if(! same_entry(now.best[game], old.best[game]))
                {
                    what = "best";
                    at = game;
                }
            }

            for(int slot = 0; slot < extra_record_count && ! what; ++slot)
            {
                bool ok = slot < v7_extra_record_count ? same_entry(now.extra[slot], old.extra[slot]) :
                                                         empty_entry(now.extra[slot]);

                if(! ok)
                {
                    what = "extra";
                    at = slot;
                }
            }

            const unsigned char* a = &now.wins[0][0][0];
            const unsigned char* b = &old.wins[0][0][0];

            for(int i = 0; i < int(sizeof(old.wins)) && ! what; ++i)
            {
                if(a[i] != b[i])
                {
                    what = "wins";
                    at = i;
                }
            }

            if(! what && now.music_on != old.music_on)
            {
                what = "music_on";
            }

            if(! what && now.last_character != old.last_character)
            {
                what = "last_character";
            }

            if(what)
            {
                BN_LOG("CHECK FAIL save convert ", what, " ", at, " differs from the v7 save");
            }

            return ! what;
        }
#endif

        // An older save that a converter step can bring up to date? Loads the newest valid such copy into g_data
        // (converted) and returns true. Doesn't write anything: save_init() does.
        bool load_older_save()
        {
            int newest = -1;
            int newest_sequence = 0;

            for(int copy = 0; copy < 2; ++copy)
            {
                bn::sram::read_offset(g_old_v7, copy_offset(copy));

                if(valid_as(g_old_v7, '7') && (newest < 0 || g_old_v7.sequence > newest_sequence))
                {
                    newest = copy;
                    newest_sequence = g_old_v7.sequence;
                }
            }

            if(newest < 0)
            {
                return false;
            }

            bn::sram::read_offset(g_old_v7, copy_offset(newest));
            convert_v7_to_v8(g_old_v7, g_data);

            // save_write() writes sequence + 1 to slot (sequence + 1) & 1. The game always wrote sequence S to slot
            // S & 1, so that is the other slot; if a copy ever sits in the "wrong" slot, step the sequence once more so
            // the converted copy still never overwrites the copy it came from.
            if((g_data.sequence & 1) != newest)
            {
                ++g_data.sequence;
            }

#ifdef SB_DEV
            ++g_dev_conversions;
            bool same = same_as_v7(g_data, g_old_v7);
            SB_EV("save converted 7 -> 8 from slot", newest, " sequence ", newest_sequence,
                  same ? " every field kept" : " FIELDS DIFFER");
#endif
            return true;
        }

        // ---- Top 5 (decision 0089)
        struct top_data
        {
            char tag[8];
            int sequence;
            top_entry boards[12][top_places];       // score_board; room for a few more
            unsigned checksum;
        };

        constexpr char top_tag[8] = { 'S', 'B', 'T', 'O', 'P', '5', '0', '1' };
        constexpr int board_count = int(score_board::COUNT);
        static_assert(sizeof(top_data) <= top_copy_size);
        static_assert(board_count <= 12);
        BN_DATA_EWRAM_BSS top_data g_top;
        BN_DATA_EWRAM_BSS top_data g_top_scratch;
        int g_last_place = -1;
        score_board g_last_board = score_board::NONE;

        struct board_source
        {
            int game;       // the game's best score ...
            int slot;       // ... or this extra record slot
        };

        constexpr board_source board_sources[board_count] = {
            { GAME_FLAPPY, -1 }, { GAME_CLIMB, -1 }, { -1, record_slot::FISHING_BEST }, { -1, record_slot::SLED_ENDLESS },
            { -1, record_slot::HORSE_ENDLESS }, { -1, record_slot::SNOWBALL_ENDLESS },
        };

        int top_copy_offset(int copy)
        {
            return top_offset + (g_file * 2 + copy) * top_copy_size;
        }

        void top_clear()
        {
            g_top = top_data();

            for(auto& board : g_top.boards)
            {
                for(top_entry& entry : board)
                {
                    entry = top_entry();
                }
            }

            for(int i = 0; i < 8; ++i)
            {
                g_top.tag[i] = top_tag[i];
            }
        }

        // ---- Is SRAM still what this session last read or wrote? (save_guard_frame() in sb_save.h, decision 0113)
        // The save's blocks: each file's two copies (0-5), each top 5's two copies (6-11) and the last file's note (12).
        // A copy's mark is its sequence number and checksum, read as raw bytes whatever is there (an older version, 0xFF).
        struct block_mark
        {
            unsigned first;
            unsigned last;

            bool operator==(const block_mark&) const = default;
        };

        constexpr int block_count = 13, note_block = 12;
        constexpr int guard_wait_frames = 8;        // how long a difference must last (see save_guard_frame())
        constexpr int guard_max_restarts = 3;

        BN_DATA_EWRAM_BSS block_mark g_marks[block_count];
        bool g_guard_on = false;                    // (from the first save_init() on)
        bool g_sram_dead = false;                   // what's written doesn't stay: no guard
        int g_guard_block = 0, g_guard_wait = 0;

        int main_block(int copy)
        {
            return g_file * 2 + copy;
        }

        int top_block(int copy)
        {
            return 6 + g_file * 2 + copy;
        }

        block_mark read_mark(int block)
        {
            int first, last;

            if(block < 6)
            {
                int base = file_bases[block / 2] + slot_offsets[block & 1];
                first = base + int(offsetof(save_data, sequence));
                last = base + int(offsetof(save_data, checksum));
            }
            else if(block < note_block)
            {
                int base = top_offset + (block - 6) * top_copy_size;
                first = base + int(offsetof(top_data, sequence));
                last = base + int(offsetof(top_data, checksum));
            }
            else
            {
                first = last_file_offset + 8;       // (last_file_note: file, check)
                last = last_file_offset + 12;
            }

            block_mark mark;
            bn::sram::read_offset(mark.first, first);
            bn::sram::read_offset(mark.last, last);
            return mark;
        }

        // SRAM as it is now is what this session goes on from.
        void adopt_sram()
        {
            for(int block = 0; block < block_count; ++block)
            {
                g_marks[block] = read_mark(block);
            }

            g_guard_wait = 0;
            g_guard_on = restart_count(restart_reason::SRAM) < guard_max_restarts;
        }

        bool rescue_save();         // (below)

        // Before anything is written: starts the game again if SRAM isn't this session's.
        void check_sram()
        {
            for(int block = 0; block < block_count && g_guard_on && ! g_sram_dead; ++block)
            {
                if(read_mark(block) != g_marks[block])
                {
                    BN_LOG("SRAM changed: block ", block);

                    if(rescue_save())
                    {
                        return;
                    }

                    restart(restart_reason::SRAM);
                }
            }
        }

        // Writes one block. `mark` is what its mark will be.
        template<typename Data>
        void write_block(int block, const Data& data, int offset, const block_mark& mark)
        {
            // (The very same data there already: an emulator's run-ahead ran this frame before, then went back.)
            if(read_mark(block) != mark)
            {
                check_sram();
            }

            bn::sram::write_offset(data, offset);
            g_marks[block] = mark;
            block_mark back = read_mark(block);

            if(back.last != mark.last)
            {
                g_sram_dead = true;         // no working SRAM: play on without saving
            }
            else if(back != mark && g_guard_on && ! g_sram_dead)
            {
                // Only the block's end is ours: a save state made in the middle of this write was loaded.
                restart(restart_reason::SRAM);
            }
        }

        void top_write()
        {
            ++g_top.sequence;
            g_top.checksum = checksum_of(&g_top, int(sizeof(top_data) - sizeof(unsigned)));
            int copy = g_top.sequence & 1;
            write_block(top_block(copy), g_top, top_copy_offset(copy), { unsigned(g_top.sequence), g_top.checksum });
        }

        bool top_valid(const top_data& data)
        {
            for(int i = 0; i < 8; ++i)
            {
                if(data.tag[i] != top_tag[i])
                {
                    return false;
                }
            }

            return data.checksum == checksum_of(&data, int(sizeof(top_data) - sizeof(unsigned)));
        }

        // Puts a run on a board: its place (after an equal score that was there first), or -1. Not saved.
        int top_insert(int board, int score, int character)
        {
            top_entry (&places)[top_places] = g_top.boards[board];
            int place = 0;

            while(place < top_places && places[place].score >= score)
            {
                ++place;
            }

            if(score <= 0 || place == top_places)
            {
                return -1;
            }

            for(int p = top_places - 1; p > place; --p)
            {
                places[p] = places[p - 1];
            }

            places[place].score = score;
            places[place].character = character;
            return place;
        }

        // The file's top 5 (`fresh`: start it again), then any record that isn't on its board yet: the ones set before
        // the top 5 existed.
        void top_load(bool fresh, bool write)
        {
            top_clear();
            g_last_place = -1;

            for(int copy = 0; copy < 2 && ! fresh; ++copy)
            {
                bn::sram::read_offset(g_top_scratch, top_copy_offset(copy));

                if(top_valid(g_top_scratch) && g_top_scratch.sequence > g_top.sequence)
                {
                    g_top = g_top_scratch;
                }
            }

            bool changed = fresh;

            for(int board = 0; board < board_count; ++board)
            {
                const board_source& from = board_sources[board];
                const high_score& best = from.game >= 0 ? g_data.best[from.game] : g_data.extra[from.slot];

                if(best.score > g_top.boards[board][0].score && best.character >= 0 && best.character < character_count)
                {
                    top_insert(board, best.score, best.character);
                    changed = true;
                }
            }

            if(changed && write)
            {
                top_write();
                top_write();        // (both copies)
            }
        }

        void top_submit(int game, int slot, int score, int character)
        {
            g_last_place = -1;
            g_last_board = score_board::NONE;

            for(int board = 0; board < board_count; ++board)
            {
                if(game >= 0 ? board_sources[board].game == game : board_sources[board].slot == slot)
                {
                    g_last_board = score_board(board);
                    g_last_place = top_insert(board, score, character);

                    if(g_last_place >= 0)
                    {
                        SB_EV("top5 board ", board, " place ", g_last_place + 1, " score ", score, " ", character_name(character));
                        top_write();
                        save_icon_show();
                    }
                }
            }
        }

        // Which file was played last.
        struct last_file_note
        {
            char tag[8];
            int file;
            int check;      // ~file
        };

        constexpr char last_file_tag[8] = { 'S', 'B', 'F', 'I', 'L', 'E', '0', '1' };

        int read_last_file()
        {
            last_file_note note;
            bn::sram::read_offset(note, last_file_offset);
            bool ok = note.check == ~note.file && note.file >= 0 && note.file < save_file_count;

            for(int i = 0; i < 8; ++i)
            {
                ok = ok && note.tag[i] == last_file_tag[i];
            }

            return ok ? note.file : 0;
        }

        void write_last_file()
        {
            last_file_note note;

            for(int i = 0; i < 8; ++i)
            {
                note.tag[i] = last_file_tag[i];
            }

            note.file = g_file;
            note.check = ~g_file;
            write_block(note_block, note, last_file_offset, { unsigned(note.file), unsigned(note.check) });
        }

        // SRAM isn't this session's. If it holds no progress at all (the card's save file was lost or emptied, and the
        // emulator went on from a save state), the file in memory is the only one left: it's written back, and the game
        // plays on. Returns false if SRAM holds anything worth keeping: then SRAM wins.
        // The emulator may load the state a few frames after the start, so a new cartridge's first save (file 1, sequence
        // 2, no note of the last file) counts as empty too. A file erased by the player doesn't: the note is there.
        bool rescue_save()
        {
            constexpr int new_save_sequence = 2;        // (save_init() writes a new save twice)
            last_file_note note;
            bn::sram::read_offset(note, last_file_offset);
            bool note_there = note.check == ~note.file;

            for(int i = 0; i < 8; ++i)
            {
                note_there = note_there && note.tag[i] == last_file_tag[i];
            }

            if(note_there || g_data.sequence <= new_save_sequence)
            {
                return false;
            }

            for(int block = 0; block < 6; ++block)
            {
                int offset = file_bases[block / 2] + slot_offsets[block & 1];
                bn::sram::read_offset(g_scratch, offset);

                if(valid(g_scratch) && g_scratch.sequence > new_save_sequence)
                {
                    return false;
                }

                bn::sram::read_offset(g_old_v7, offset);

                if(valid_as(g_old_v7, '7'))
                {
                    return false;
                }
            }

            g_data.checksum = checksum_of(&g_data, int(sizeof(save_data) - sizeof(unsigned)));
            g_top.checksum = checksum_of(&g_top, int(sizeof(top_data) - sizeof(unsigned)));

            for(int i = 0; i < 8; ++i)
            {
                note.tag[i] = last_file_tag[i];
            }

            note.file = g_file;
            note.check = ~g_file;

            for(int copy = 0; copy < 2; ++copy)
            {
                bn::sram::write_offset(g_data, copy_offset(copy));
                bn::sram::write_offset(g_top, top_copy_offset(copy));
            }

            bn::sram::write_offset(note, last_file_offset);
            adopt_sram();
            g_sram_dead = g_marks[main_block(0)].last != g_data.checksum;     // nothing stays: play on without saving
            BN_LOG("SRAM was empty: file ", g_file + 1, " written back from memory");
            return true;
        }

        // The newest valid copy of the played file into g_data. Returns which copy, or -1.
        int load_newest(bool (&valid_copy)[2], bool& unconvertible_version)
        {
            int loaded = -1;

            for(int copy = 0; copy < 2; ++copy)
            {
                bn::sram::read_offset(g_scratch, copy_offset(copy));
                valid_copy[copy] = valid(g_scratch);
                unconvertible_version = unconvertible_version ||
                        (snowberry_tag(g_scratch.tag) && g_scratch.tag[7] < oldest_convertible_version);

                if(valid_copy[copy] && (loaded < 0 || g_scratch.sequence > g_data.sequence))
                {
                    g_data = g_scratch;
                    loaded = copy;
                }
            }

            return loaded;
        }

        int g_peek_from = -1;       // save_peek_begin(): the file really being played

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
            save_icon_show();
            return true;
        }
    }

    void save_guard_frame()
    {
        if(! g_guard_on || g_sram_dead)
        {
            return;
        }

        // One block a frame. A difference must last a few frames: with an emulator's run-ahead SRAM is a frame or two
        // ahead of the game, until the game gets to the same write.
        if(read_mark(g_guard_block) == g_marks[g_guard_block])
        {
            g_guard_block = (g_guard_block + 1) % block_count;
            g_guard_wait = 0;
        }
        else if(++g_guard_wait > guard_wait_frames)
        {
            BN_LOG("SRAM changed: block ", g_guard_block);

            if(! rescue_save())
            {
                restart(restart_reason::SRAM);
            }
        }
    }

    void save_init()
    {
        adopt_sram();

        // One copy at a time through g_scratch (no 2 KB of copies on the stack): the valid copy with the higher
        // sequence wins.
        bool valid_copy[2] = { false, false };
        bool unconvertible_version = false;

        if(! g_file_known)
        {
            g_file = read_last_file();
            g_file_known = true;
        }

        int loaded = load_newest(valid_copy, unconvertible_version);

        if(loaded >= 0)
        {
#ifdef SB_DEV
            int other = 1 - loaded;

            if(! valid_copy[other])
            {
                // Right after a conversion the other copy is still the old version until the second write: fine.
                bn::sram::read_offset(g_old_v7, copy_offset(other));

                if(valid_as(g_old_v7, '7'))
                {
                    SB_EV("save slot", other, " still version 7 (converted copy in slot", loaded, ")");
                }
                else
                {
                    BN_LOG("CHECK WARN save slot", other, " invalid, using slot", loaded);
                }
            }
#endif
            top_load(false, true);
            return;
        }

#ifdef SB_DEV
        g_dev_first_write = true;       // a new or converted save: the next write has no other copy to check
#endif

        // An older version that a converter step brings up to date (decision 0066): everything is kept, Snow Dash
        // ghosts included. Written once, so the old copy stays until the next write (a power cut can't lose both).
        if(load_older_save())
        {
            save_write();
            top_load(false, true);
            return;
        }

        // A version too old to convert (never released)? It starts fresh, and so do its Snow Dash ghosts. (A fresh
        // cartridge reads all 0xFF and keeps its ghost area as it is: empty.)
        if(unconvertible_version)
        {
            bn::sram::set_bytes(0xFF, sram_sled_ghosts_size, sram_sled_ghosts_offset);
            SB_EV("reset older_save");
        }

        set_defaults();
        save_write();
        save_write();
        top_load(true, true);
    }

    // ---- Save files (decision 0089)
    int save_file()
    {
        return g_file;
    }

    void select_save_file(int file)
    {
        check_sram();
        g_file = bn::clamp(file, 0, save_file_count - 1);
        g_file_known = true;
        save_init();
        write_last_file();
        SB_EV("save file ", g_file + 1);
    }

    void erase_save_file(int file)
    {
        check_sram();
        bn::sram::set_bytes(0xFF, main_save_area_size, file_bases[file]);
        bn::sram::set_bytes(0xFF, top_copy_size * 2, top_offset + file * top_copy_size * 2);
        adopt_sram();
        SB_EV("save file ", file + 1, " erased");

        if(file == g_file)
        {
            save_init();        // (something valid behind the getters: a fresh save)
        }
    }

    bool save_peek_begin(int file)
    {
        g_peek_from = g_file;
        g_file = file;
        bool valid_copy[2] = { false, false };
        bool old_version = false;

        if(load_newest(valid_copy, old_version) < 0)
        {
            set_defaults();
            return false;
        }

        return true;
    }

    void save_peek_end()
    {
        bool valid_copy[2] = { false, false };
        bool old_version = false;
        g_file = g_peek_from;
        load_newest(valid_copy, old_version);       // (every change is saved at once, so SRAM has it all)
    }

    top_entry top_score(score_board board, int place)
    {
        return g_top.boards[int(board)][place];
    }

    int last_top_place()
    {
        return g_last_place;
    }

    score_board last_top_board()
    {
        return g_last_board;
    }

    void clear_last_top_place()
    {
        g_last_place = -1;
    }

    void save_ask_multiplayer()
    {
        // 8 letters, so a shell script can read them: "SB" and 6 random letters, new for every request (decision 0133).
        // park.sh opens Multi-player only for a note it has never seen. It used to be "SBMULTI" and the next letter
        // after the one in SRAM: after a save state the emulator's SRAM can be older than the save file on the card,
        // so the "next" letter could be the one already there, and nothing happened.
        constexpr int offset = 27648;       // (free until decision 0125; not part of any save file)
        struct multiplayer_note { char text[8]; } note;
        note.text[0] = 'S';
        note.text[1] = 'B';

        for(int i = 2; i < 8; ++i)
        {
            note.text[i] = char('A' + rng().get_int(26));   // the generator moves every frame: never the same twice
        }

        bn::sram::write_offset(note, offset);
    }

    void save_write()
    {
        ++g_data.sequence;
        g_data.checksum = checksum_of(&g_data, int(sizeof(save_data) - sizeof(unsigned)));
        int at = g_data.sequence & 1;
        write_block(main_block(at), g_data, copy_offset(at), { unsigned(g_data.sequence), g_data.checksum });

#ifdef SB_DEV
        // Dev ROM: read both copies back. The one just written must be valid and equal to memory; the other one
        // valid with the sequence before (except on the first write of a new save: it has no other copy).
        bool ok = true;
        save_data& back = g_scratch;

        for(int copy = 0; copy < 2; ++copy)
        {
            bool written = copy == (g_data.sequence & 1);
            bn::sram::read_offset(back, copy_offset(copy));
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
        top_submit(game, -1, score, character);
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
        top_submit(-1, slot, score, character);
        SB_DEV_ONLY(if(beaten) { SB_EV("record extra ", slot, " ", score, " ", character_name(character)); })
        return beaten;
    }

    void set_extra_score(int slot, int score)
    {
        if(slot >= 0 && slot < extra_record_count && g_data.extra[slot].score != score)
        {
            int old = g_data.extra[slot].score;
            g_data.extra[slot].score = score;
            save_write();

            // The save icon is for progress: not for what comes back by itself or is only dressing up.
            bool quiet = slot == record_slot::PLAY_COUNTS || slot == record_slot::AIDEN_SNOWMAN;

            if(slot == record_slot::SANTA_HAT)
            {
                quiet = ! (score & ~old & 0x55555);     // (a hat given, not put on or taken off)
            }
            else if(slot == record_slot::PROGRESS_STATE)
            {
                quiet = ! ((score ^ old) & 0x1FFFFF);   // (only a snowman's outfit)
            }

            if(! quiet)
            {
                save_icon_show();
            }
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
        save_icon_show();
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

        if(game == GAME_PINGPONG)
        {
            // The hardest difficulty with a record: the most wins there, and who (decision 0017), "Hard 12 wins by
            // Ella".
            for(int level = 0; level < 3; ++level)
            {
                g_pingpong_names[level] = pingpong_level_name(level);
            }

            // Ma Long comes before Hard, once he's in the menu (decision 0104): "Ma Long 2 wins by Adam".
            int leader = 0;

            for(int c = 1; c < character_count; ++c)
            {
                leader = progress::malong_wins_of(c) > progress::malong_wins_of(leader) ? c : leader;
            }

            if(int wins = progress::malong_wins_of(leader); wins > 0 && progress::malong_in_menu())
            {
                bn::string<40> text("Ma Long ");
                text.append(to_text(wins));
                text.append(wins == 1 ? " win" : " wins");
                text.append(compact ? "  " : " by ");
                text.append(character_name(leader));
                return text;
            }

            return level_record_text(record_slot::PINGPONG_FIRST, 3, g_pingpong_names, pingpong_value_text, compact);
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
        save_icon_show();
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

    void save_reset_story()
    {
        constexpr int story_slots[] = {
            record_slot::PROGRESS_EARNED, record_slot::PROGRESS_STATE, record_slot::HOWTO_FLAGS,
            record_slot::FISHING_KING, record_slot::PRESENTS_MORE, record_slot::PINGPONG_MALONG,
            record_slot::AIDEN_SNOWMAN, record_slot::SANTA_HAT, record_slot::SKIS,
            record_slot::EASTON, record_slot::CLIMB_BABY, record_slot::JINGLE_BELLS,
        };

        for(int slot : story_slots)
        {
            clear_entry(g_data.extra[slot]);
        }

        SB_EV("reset story");
        // Twice, so both copies hold the story-less save (a power-off right after can't bring the old one back).
        save_write();
        save_write();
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
            bn::sram::read_offset(chunk, file_bases[g_file] + at);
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
            bn::sram::write_offset(chunk, file_bases[g_file] + at);
        }

        bn::sram::set_bytes(0xFF, top_copy_size * 2, top_copy_offset(0));
        save_init();
    }

    void dev_new_save()
    {
        erase_save_file(g_file);
    }

#ifdef SB_SAVE_SELFTEST
    // ---- Save converter self-test (sb_save.h, decision 0066) ----
    namespace
    {
        int g_save_failures = 0;
        BN_DATA_EWRAM_BSS save_data_v7 g_test_v7;      // the v7 image written to SRAM

        void save_check(bool ok, const char* what)
        {
            if(ok)
            {
                BN_LOG("SAVE PASS ", what);
            }
            else
            {
                ++g_save_failures;
                BN_LOG("SAVE FAIL ", what);
            }
        }

        void fill_entry(high_score& entry, int score, int character)
        {
            entry.score = score;
            entry.character = character;

            for(char& c : entry.name)
            {
                c = 0;
            }

            const char* name = character_name(character);

            for(int i = 0; i < 7 && name[i]; ++i)
            {
                entry.name[i] = name[i];
            }
        }

        // A v7 save with a known, different value in every field and slot. `variant` changes every value.
        void make_v7(save_data_v7& data, int sequence, int variant, char version = '7')
        {
            data = save_data_v7();

            for(int i = 0; i < 7; ++i)
            {
                data.tag[i] = save_tag[i];
            }

            data.tag[7] = version;
            data.sequence = sequence;

            for(int game = 0; game < max_games; ++game)
            {
                fill_entry(data.best[game], 1000 + game * 11 + variant, (game + variant) % character_count);
            }

            data.music_on = variant & 1;
            data.last_character = (3 + variant) % character_count;

            for(int slot = 0; slot < v7_extra_record_count; ++slot)
            {
                // Bit-field slots hold big patterns, like the real ones (ornament bits, play counts, hats, skis).
                fill_entry(data.extra[slot], 0x01000000 * (slot % 3) + 5000 + slot * 37 + variant,
                           (slot + variant) % character_count);
            }

            for(int tally = 0; tally < 2; ++tally)
            {
                for(int level = 0; level < 3; ++level)
                {
                    for(int person = 0; person < 10; ++person)
                    {
                        data.wins[tally][level][person] = (unsigned char)(tally * 30 + level * 10 + person + 1 + variant);
                    }
                }
            }

            data.checksum = checksum_of(&data, int(sizeof(save_data_v7) - sizeof(unsigned)));
        }

        char tag_version_at(int copy)
        {
            char tag[8];
            bn::sram::read_offset(tag, slot_offsets[copy]);
            return snowberry_tag(tag) ? tag[7] : '?';
        }

        bool copy_valid_v8(int copy)
        {
            bn::sram::read_offset(g_scratch, slot_offsets[copy]);
            return valid(g_scratch);
        }

        bool copy_valid_v7(int copy)
        {
            bn::sram::read_offset(g_old_v7, slot_offsets[copy]);
            return valid_as(g_old_v7, '7');
        }

        unsigned char ghost_byte()
        {
            unsigned char byte;
            bn::sram::read_offset(byte, sram_sled_ghosts_offset + 1000);
            return byte;
        }

        void set_ghost_byte(unsigned char byte)
        {
            bn::sram::write_offset(byte, sram_sled_ghosts_offset + 1000);     // a stand-in for a Sled ghost
        }

        // Every public getter agrees with the v7 image (records 0-39, best scores, settings, tallies) and 40-49 are
        // empty: the same thing through the API the games use.
        bool api_matches(const save_data_v7& old)
        {
            bool ok = music_enabled() == bool(old.music_on) && last_character() == old.last_character;

            for(int game = 0; game < GAME_COUNT; ++game)
            {
                ok = ok && best_score(game) == old.best[game].score &&
                     bn::string_view(best_name(game)) == bn::string_view(old.best[game].name);
            }

            for(int slot = 0; slot < extra_record_count; ++slot)
            {
                if(slot < v7_extra_record_count)
                {
                    ok = ok && extra_score(slot) == old.extra[slot].score &&
                         bn::string_view(extra_name(slot)) == bn::string_view(old.extra[slot].name);
                }
                else
                {
                    ok = ok && extra_score(slot) == 0 && extra_name(slot)[0] == 0;
                }
            }

            for(int tally = 0; tally < win_tally_count; ++tally)
            {
                for(int level = 0; level < win_tally_levels; ++level)
                {
                    for(int person = 0; person < win_tally_people; ++person)
                    {
                        ok = ok && win_count(tally, level, person) == old.wins[tally][level][person];
                    }
                }
            }

            return ok;
        }
    }

    void save_selftest()
    {
        g_save_failures = 0;
        g_file = 0;
        BN_LOG("SAVE selftest start: sizeof v8 ", int(sizeof(save_data)), " v7 ", int(sizeof(save_data_v7)));

        // 1. A v7 save (copy 0: sequence 40, copy 1: sequence 41, the newer one, with other values) converts.
        make_v7(g_test_v7, 40, 2);
        bn::sram::write_offset(g_test_v7, slot_offsets[0]);
        make_v7(g_test_v7, 41, 5);
        bn::sram::write_offset(g_test_v7, slot_offsets[1]);
        set_ghost_byte(0x5A);
        int conversions = g_dev_conversions;
        save_init();
        save_check(g_dev_conversions == conversions + 1, "convert: a v7 save is converted once");
        save_check(same_as_v7(g_data, g_test_v7), "convert: every field of the newer v7 copy kept, slots 40-49 empty");
        save_check(api_matches(g_test_v7), "convert: the getters read the same values (best, extra 0-49, tallies, settings)");
        save_check(g_data.sequence == 42, "convert: written once, as sequence 42");
        save_check(tag_version_at(0) == '8' && copy_valid_v8(0), "convert: the v8 copy went to slot 0 (sequence 42)");
        save_check(tag_version_at(1) == '7' && copy_valid_v7(1), "convert: the newer v7 copy (slot 1) survives");
        save_check(ghost_byte() == 0x5A, "convert: Sled ghost area kept");

        // 2. Reload: loads the v8 copy, no second conversion.
        conversions = g_dev_conversions;
        save_init();
        save_check(g_dev_conversions == conversions && same_as_v7(g_data, g_test_v7) && g_data.sequence == 42,
                   "reload: loads as v8 without converting again");

        // 3. The new slots work and are saved; the second write replaces the v7 copy.
        set_extra_score(record_slot::FIRST_FREE, 777);
        submit_extra(extra_record_count - 1, 99, 4);
        save_init();
        save_check(extra_score(record_slot::FIRST_FREE) == 777 && extra_score(extra_record_count - 1) == 99 &&
                   tag_version_at(0) == '8' && tag_version_at(1) == '8' && copy_valid_v8(0) && copy_valid_v8(1),
                   "new slots: the first free one and 49 saved, both copies v8 after the second write");

        // 4. A power cut while writing the converted copy: the v8 copy is spoiled, the v7 copy converts again.
        make_v7(g_test_v7, 40, 2);
        bn::sram::write_offset(g_test_v7, slot_offsets[0]);
        make_v7(g_test_v7, 41, 5);
        bn::sram::write_offset(g_test_v7, slot_offsets[1]);
        save_init();                                                        // converts into slot 0
        unsigned char spoiled = 0;
        bn::sram::write_offset(spoiled, slot_offsets[0] + 100);             // half-written copy
        save_check(! copy_valid_v8(0), "power cut: the converted copy is spoiled");
        conversions = g_dev_conversions;
        save_init();
        save_check(g_dev_conversions == conversions + 1 && same_as_v7(g_data, g_test_v7),
                   "power cut: the surviving v7 copy converts again, nothing lost");

        // 5. Two v8 copies, the newer one corrupt: the older valid one loads.
        set_extra_score(record_slot::FIRST_FREE, 11);                       // sequence 43, slot 1
        set_extra_score(record_slot::FIRST_FREE, 22);                       // sequence 44, slot 0
        bn::sram::write_offset(spoiled, slot_offsets[0] + 200);
        save_init();
        save_check(extra_score(record_slot::FIRST_FREE) == 11 && g_data.sequence == 43,
                   "corrupt newer copy: falls back to the valid older one");

        // 6. A corrupt v7 copy next to a valid v7 copy: the valid one converts.
        make_v7(g_test_v7, 50, 1);
        bn::sram::write_offset(g_test_v7, slot_offsets[1]);
        make_v7(g_test_v7, 51, 3);
        g_test_v7.checksum ^= 1;                                            // the newer v7 copy is spoiled
        bn::sram::write_offset(g_test_v7, slot_offsets[0]);
        make_v7(g_test_v7, 50, 1);
        save_init();
        save_check(same_as_v7(g_data, g_test_v7) && g_data.sequence == 52 && tag_version_at(1) == '7' &&
                   copy_valid_v7(1) && copy_valid_v8(0),
                   "corrupt newer v7 copy: the valid v7 copy converts, and is not overwritten (sequence 50 in slot 1)");

        // 7. A fresh cartridge (all 0xFF): a new v8 save, ghost area left as it is.
        bn::sram::set_bytes(0xFF, main_save_area_size, 0);
        set_ghost_byte(0x5A);
        conversions = g_dev_conversions;
        save_init();
        bool all_empty = true;

        for(int slot = 0; slot < extra_record_count; ++slot)
        {
            all_empty = all_empty && empty_entry(g_data.extra[slot]);
        }

        save_check(g_dev_conversions == conversions && all_empty && music_enabled() && last_character() == 0 &&
                   tag_version_at(0) == '8' && tag_version_at(1) == '8' && copy_valid_v8(0) && copy_valid_v8(1) &&
                   ghost_byte() == 0x5A, "fresh cartridge: a new v8 save in both copies, nothing converted");

        // 8. A v6 save (never released): starts fresh, its ghosts erased (today's behaviour).
        make_v7(g_test_v7, 30, 4, '6');
        bn::sram::write_offset(g_test_v7, slot_offsets[0]);
        bn::sram::write_offset(g_test_v7, slot_offsets[1]);
        set_ghost_byte(0x5A);
        conversions = g_dev_conversions;
        save_init();
        save_check(g_dev_conversions == conversions && extra_score(record_slot::SLED_ENDLESS) == 0 &&
                   best_score(0) == 0 && tag_version_at(0) == '8' && ghost_byte() == 0xFF,
                   "v6 save: starts fresh, ghosts erased, not converted");

        // 9. Save files and the top 5 (decision 0089): each file on its own, a record from before the top 5 gets its
        // place, equal scores keep their order, a peek changes nothing.
        for(int file = save_file_count - 1; file >= 0; --file)
        {
            erase_save_file(file);
        }

        select_save_file(0);
        submit_score(GAME_CLIMB, 300, 1);
        submit_score(GAME_CLIMB, 500, 2);
        submit_score(GAME_CLIMB, 300, 3);
        save_check(last_top_place() == 2 && top_score(score_board::CLIMB, 0).character == 2 &&
                   top_score(score_board::CLIMB, 1).character == 1 && top_score(score_board::CLIMB, 2).character == 3,
                   "top 5: sorted, an equal score goes after the one before");
        select_save_file(1);
        save_check(best_score(GAME_CLIMB) == 0 && top_score(score_board::CLIMB, 0).score == 0, "file 2 starts empty");
        submit_extra(record_slot::FISHING_BEST, 77, 4);

        for(int run = 1; run <= 6; ++run)
        {
            submit_extra(record_slot::FISHING_BEST, run * 10, 5);
        }

        save_check(top_score(score_board::FISHING, 0).score == 77 && top_score(score_board::FISHING, 4).score == 30 &&
                   extra_score(record_slot::FISHING_BEST) == 77, "top 5: the sixth best falls off");
        submit_extra(record_slot::FISHING_BEST, 5, 5);
        save_check(last_top_place() == -1, "top 5: a low run has no place");
        save_check(save_peek_begin(0) && best_score(GAME_CLIMB) == 500, "peek: reads file 1");
        save_peek_end();
        save_check(extra_score(record_slot::FISHING_BEST) == 77 && save_file() == 1, "peek: back to file 2");
        save_check(! save_peek_begin(2), "peek: file 3 is empty");
        save_peek_end();
        g_file_known = false;
        save_init();
        save_check(save_file() == 1 && extra_score(record_slot::FISHING_BEST) == 77 &&
                   top_score(score_board::FISHING, 0).score == 77, "power on: the file played last");
        select_save_file(0);
        bn::sram::set_bytes(0xFF, top_copy_size * 2, top_copy_offset(0));
        save_init();
        save_check(top_score(score_board::CLIMB, 0).score == 500 && top_score(score_board::CLIMB, 1).score == 0,
                   "a record from before the top 5 gets its place");
        erase_save_file(1);
        save_check(best_score(GAME_CLIMB) == 500 && ! save_peek_begin(1), "erase file 2: file 1 stays");
        save_peek_end();

        // Leave a new save (as Presets > New save).
        dev_new_save();
        BN_LOG("SAVE selftest done:", g_save_failures ? " FAILURES " : " ALL PASS ", g_save_failures);
    }
#endif
}
#endif
