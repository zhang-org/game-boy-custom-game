// Prototype variants (sb_variants.h): the registry lookup, and in the dev ROM the choices, their dev SRAM
// block and the dev menu's "Variants" page.
#include "sb_variants.h"

#ifdef SB_DEV
    #include <cstddef>

    #include "bn_keypad.h"
    #include "bn_sram.h"
    #include "bn_string.h"

    #include "bn_sound_items.h"

    #include "sb_audio.h"
    #include "sb_core.h"
    #include "sb_devlog.h"
    #include "sb_text.h"
    #include "sb_ui.h"
#endif

namespace sb
{
    const variant_info& variant_entry(variant_id id)
    {
        return VARIANTS[int(id)];
    }

#ifdef SB_DEV
    namespace
    {
        constexpr int COUNT = int(variant_id::COUNT);

        // ---- Dev SRAM block: bytes 18944-19199 (decision 0007). A tag, a version, then one slot per stored
        // variant, found by a hash of its key (so adding, deleting or reordering entries keeps the others'
        // choices), and a checksum. A fresh cart (all 0xFF), another tag or a bad checksum = all defaults.
        constexpr int SRAM_OFFSET = 18944;
        constexpr int SRAM_SIZE = 256;
        constexpr int SLOTS = 48;
        constexpr char TAG[8] = { 'S', 'B', 'V', 'A', 'R', 'S', '0', '1' };
        constexpr unsigned VERSION = 1;

        struct stored_slot
        {
            unsigned short key_hash;    // 0 = empty
            unsigned char option;
            unsigned char unused;
        };

        struct stored_block
        {
            char tag[8];
            unsigned version;
            stored_slot slots[SLOTS];
            unsigned checksum;
        };

        static_assert(sizeof(stored_block) <= SRAM_SIZE, "sb_variants: the dev SRAM block is 256 bytes");
        static_assert(COUNT <= SLOTS, "sb_variants: more variants than stored slots");

        int g_choice[COUNT];

        // A reserved spare (title nullptr, sb_variants.h): hidden from the menu and the log, always its default.
        bool hidden(int index)
        {
            return VARIANTS[index].title == nullptr;
        }

        unsigned short key_hash(const char* key)
        {
            unsigned hash = 2166136261u;    // FNV-1a

            for(const char* c = key; *c; ++c)
            {
                hash = (hash ^ (unsigned char) *c) * 16777619u;
            }

            unsigned short folded = (unsigned short) (hash ^ (hash >> 16));
            return folded ? folded : 1;
        }

        unsigned checksum(const stored_block& block)
        {
            const unsigned char* bytes = reinterpret_cast<const unsigned char*>(&block);
            int size = int(offsetof(stored_block, checksum));     // everything before the checksum
            unsigned sum = 0x5EED;

            for(int i = 0; i < size; ++i)
            {
                sum = ((sum << 5) | (sum >> 27)) ^ bytes[i];
            }

            return sum;
        }

        void save()
        {
            stored_block block = {};

            for(int i = 0; i < 8; ++i)
            {
                block.tag[i] = TAG[i];
            }

            block.version = VERSION;

            for(int i = 0; i < COUNT; ++i)
            {
                if(hidden(i))
                {
                    continue;       // (its slot stays empty)
                }

                block.slots[i].key_hash = key_hash(VARIANTS[i].key);
                block.slots[i].option = (unsigned char) g_choice[i];
            }

            block.checksum = checksum(block);
            bn::sram::write_offset(block, SRAM_OFFSET);
        }

        void log_choice(int index)
        {
            if(hidden(index))
            {
                return;
            }

            char letter[2] = { char('A' + g_choice[index]), 0 };
            SB_EV("variant ", VARIANTS[index].key, "=", letter);
        }

        // "Jingle Flap gravity: B Snappy"
        bn::string<48> line_text(int index)
        {
            bn::string<48> text(VARIANTS[index].title);
            text.append(": ");
            text.push_back(char('A' + g_choice[index]));
            text.push_back(' ');
            text.append(VARIANTS[index].options[g_choice[index]]);
            return text;
        }
    }

    int variant(variant_id id)
    {
        return g_choice[int(id)];
    }

    void set_variant(variant_id id, int option)
    {
        int index = int(id);
        int count = variant_option_count(id);
        g_choice[index] = ((option % count) + count) % count;
        save();
        log_choice(index);
    }

    void variants_init()
    {
        for(int i = 0; i < COUNT; ++i)
        {
            g_choice[i] = VARIANTS[i].default_option;
        }

        stored_block block;
        bn::sram::read_offset(block, SRAM_OFFSET);
        bool valid = block.version == VERSION && block.checksum == checksum(block);

        for(int i = 0; i < 8 && valid; ++i)
        {
            valid = block.tag[i] == TAG[i];
        }

        if(valid)
        {
            for(int i = 0; i < COUNT; ++i)
            {
                if(hidden(i))
                {
                    continue;
                }

                unsigned short hash = key_hash(VARIANTS[i].key);

                for(const stored_slot& slot : block.slots)
                {
                    if(slot.key_hash == hash && slot.option < variant_option_count(variant_id(i)))
                    {
                        g_choice[i] = slot.option;
                        break;
                    }
                }
            }
        }

        SB_EV("dev variants ", valid ? "loaded" : "defaults");

        for(int i = 0; i < COUNT; ++i)
        {
            log_choice(i);
        }
    }

    void variants_menu()
    {
        // A full-screen box over whatever is behind it (the dev menu). Up/Down picks an entry, Left/Right or A
        // changes its option (saved and logged right away), B goes back and leaves the UI layer empty.
        constexpr int VISIBLE = 5;          // entries shown at once (it scrolls if there are more)
        constexpr int FIRST_ROW = 4;        // tile row of the first entry
        constexpr int LEFT = -120 + 24;     // screen x of the entries (the cursor is 12 px to the left)

        auto row_y = [](int tile_row) { return tile_row * 8 - 80 + 8; };

        // The entries shown: every variant except the reserved spares.
        int shown[COUNT];
        int shown_count = 0;

        for(int i = 0; i < COUNT; ++i)
        {
            if(! hidden(i))
            {
                shown[shown_count++] = i;
            }
        }

        if(shown_count == 0)
        {
            message("Variants", "No variants yet.");
            return;
        }

        panel(0, 0, 30, 20);
        label title, hint1, hint2, more_up, more_down, cursor;
        label rows[VISIBLE];
        title.set(0, row_y(1), "Variants", text_color::BLUE, align::CENTER);
        hint1.set(0, row_y(15), "< > or A: change   B: back", text_color::DARK, align::CENTER);
        hint2.set(0, row_y(17), "Choice is kept in the dev save", text_color::GREEN, align::CENTER);

        int selected = 0;
        int top = 0;
        bool redraw = true;
        update();       // ignore the press that opened the page

        while(true)
        {
            if(redraw)
            {
                for(int r = 0; r < VISIBLE; ++r)
                {
                    int index = top + r;

                    if(index < shown_count)
                    {
                        rows[r].set(LEFT, row_y(FIRST_ROW + r * 2), line_text(shown[index]));
                    }
                    else
                    {
                        rows[r].clear();
                    }
                }

                cursor.set(LEFT - 12, row_y(FIRST_ROW + (selected - top) * 2), ">", text_color::RED);

                if(top > 0)
                {
                    more_up.set(104, row_y(FIRST_ROW), "^", text_color::RED);
                }
                else
                {
                    more_up.clear();
                }

                if(top + VISIBLE < shown_count)
                {
                    more_down.set(104, row_y(FIRST_ROW + (VISIBLE - 1) * 2), "_", text_color::RED);
                }
                else
                {
                    more_down.clear();
                }

                redraw = false;
            }

            update();

            if(bn::keypad::b_pressed())
            {
                sfx(bn::sound_items::sfx_back);
                break;
            }

            if(bn::keypad::up_pressed() || bn::keypad::down_pressed())
            {
                selected = (selected + (bn::keypad::up_pressed() ? shown_count - 1 : 1)) % shown_count;
                top = selected < top ? selected : selected >= top + VISIBLE ? selected - VISIBLE + 1 : top;
                sfx(bn::sound_items::sfx_select);
                redraw = true;
            }
            else if(bn::keypad::left_pressed() || bn::keypad::right_pressed() || bn::keypad::a_pressed())
            {
                int step = bn::keypad::left_pressed() ? -1 : 1;
                set_variant(variant_id(shown[selected]), g_choice[shown[selected]] + step);
                sfx(bn::sound_items::sfx_confirm);
                redraw = true;
            }
        }

        panel_clear();
    }
#endif
}
