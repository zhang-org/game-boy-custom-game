// Dev ROM (christmas_park_dev.gba only): the dev menu, progress presets, save snapshots, the test checklist and the
// state side of the scenarios. See sb_dev.h for who does what, and docs/decisions/0007-dev-sram-area.md for the
// SRAM it uses (dev settings at 18688, snapshots at 19200; the normal ROM never touches either).
//
// The menu is its own screen: a full-screen text box with up to 7 rows, drawn with the sb_ui box layer and
// sb::label text in only the two colours sb_ui's menus use (dark text, red cursor). It never creates
// backgrounds or other sprites, so it fits anywhere sb_ui's menus fit. It's still meant to run after the
// calling scene has closed (the title returns first; the map should close itself like it does for the
// ornament screen): the map is at 15-16 of 16 sprite palettes with its own text showing.
#ifdef SB_DEV

#include "sb_dev.h"

#include "bn_bg_palettes.h"
#include "bn_color.h"
#include "bn_keypad.h"
#include "bn_optional.h"
#include "bn_sram.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_vector.h"

#include "bn_sound_items.h"

#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_characters_mini.h"
#include "sb_controls.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_text.h"
#include "sb_ui.h"
#include "sb_variants.h"

#ifndef SB_BUILD_COMMIT
    #define SB_BUILD_COMMIT "dev"
#endif
#ifndef SB_BUILD_DATE
    #define SB_BUILD_DATE "?"
#endif

// Fallback for builds without sb_variants.cpp: a Variants page that says there's nothing yet.
// Its real (strong) definitions replace these.
namespace sb
{
    __attribute__((weak)) void variants_menu()
    {
        message("Variants", "No variants yet.");
    }

    __attribute__((weak)) void variants_init()
    {
    }
}

namespace sb::dev
{
    namespace
    {
        // ------------------------------------------------------------------------- SRAM (decision 0007)
        constexpr int SETTINGS_OFFSET = 18688;      // 256 bytes
        constexpr int SNAPSHOT_OFFSET = 19200;      // 4 slots of SNAPSHOT_STRIDE bytes, up to 27647
        constexpr int SNAPSHOT_HEADER = 64;
        constexpr int SNAPSHOT_STRIDE = SNAPSHOT_HEADER + dev_main_save_size;
        constexpr int SNAPSHOT_COUNT = 4;
        static_assert(SNAPSHOT_STRIDE == 2112);
        static_assert(SNAPSHOT_OFFSET + SNAPSHOT_COUNT * SNAPSHOT_STRIDE <= 27648);

        constexpr char SETTINGS_TAG[8] = { 'S', 'B', 'D', 'E', 'V', 'S', 'T', '1' };
        constexpr char SNAPSHOT_TAG[8] = { 'S', 'B', 'S', 'N', 'A', 'P', '0', '1' };

        struct dev_settings
        {
            char tag[8];
            unsigned ticks;             // checklist: bit i = item i done
            unsigned char overlay;      // map debug overlay
            unsigned char verbose;      // verbose event log
            unsigned char unused[2];
            unsigned checksum;
        };

        static_assert(sizeof(dev_settings) <= 256);

        struct snapshot_header
        {
            char tag[8];
            char info[48];              // "4 gold, 3 presents", 0-terminated
            unsigned data_checksum;     // of the 2048 bytes that follow (sb::dev_sram_checksum())
            unsigned checksum;          // of this header up to here
        };

        static_assert(sizeof(snapshot_header) == SNAPSHOT_HEADER);

        unsigned checksum_of(const void* data, int size)
        {
            const unsigned char* bytes = static_cast<const unsigned char*>(data);
            unsigned sum = 0x7654321;

            for(int i = 0; i < size; ++i)
            {
                sum = (sum << 5) + sum + bytes[i];
            }

            return sum;
        }

        template<typename Data>
        bool tag_is(const Data& data, const char (&tag)[8])
        {
            for(int i = 0; i < 8; ++i)
            {
                if(data.tag[i] != tag[i])
                {
                    return false;
                }
            }

            return data.checksum == checksum_of(&data, int(sizeof(Data) - sizeof(unsigned)));
        }

        template<typename Data>
        void seal(Data& data, const char (&tag)[8])
        {
            for(int i = 0; i < 8; ++i)
            {
                data.tag[i] = tag[i];
            }

            data.checksum = checksum_of(&data, int(sizeof(Data) - sizeof(unsigned)));
        }

        dev_settings g_settings = {};

        void save_settings()
        {
            seal(g_settings, SETTINGS_TAG);
            bn::sram::write_offset(g_settings, SETTINGS_OFFSET);
        }

        void load_settings()
        {
            dev_settings read;
            bn::sram::read_offset(read, SETTINGS_OFFSET);

            if(tag_is(read, SETTINGS_TAG))
            {
                g_settings = read;
            }
            else
            {
                // A fresh cartridge (0xFF) or garbage: start empty. Written at the first change.
                g_settings = dev_settings();
            }
        }

        int snapshot_offset(int slot)
        {
            return SNAPSHOT_OFFSET + slot * SNAPSHOT_STRIDE;
        }

        // The slot's header if it holds a good snapshot (tag, header and data checksums), else false.
        bool read_snapshot(int slot, snapshot_header& header)
        {
            bn::sram::read_offset(header, snapshot_offset(slot));

            return tag_is(header, SNAPSHOT_TAG) &&
                   header.data_checksum == dev_sram_checksum(snapshot_offset(slot) + SNAPSHOT_HEADER);
        }

        // "B2 S1 G4 2 wait 3|" (+ " end" once the ending was seen): how many games have earned Bronze / Silver /
        // Gold as their best tier, how many handovers are waiting (earned above handed over), and the presents
        // found ('|' is the present in our font). What's in the save right now, short enough for a header.
        bn::string<40> progress_summary()
        {
            int tiers[4] = {};
            int waiting = 0;

            for(int game = 0; game < GAME_COUNT; ++game)
            {
                ++tiers[progress::earned_tier(game)];
                waiting += progress::earned_tier(game) > progress::awarded_tier(game);
            }

            bn::string<40> text("B");
            text.append(to_text(tiers[progress::TIER_BRONZE]));
            text.append(" S");
            text.append(to_text(tiers[progress::TIER_SILVER]));
            text.append(" G");
            text.append(to_text(tiers[progress::TIER_GOLD]));
            text.append(" ");
            text.append(to_text(waiting));
            text.append(" wait ");
            text.append(to_text(progress::presents_found_count()));
            text.append("|");

            if(progress::ending_seen())
            {
                text.append(" end");
            }

            return text;
        }

        // ----------------------------------------------------------------------------- state helpers

        // Sets the whole ornament state exactly: one digit (0..3) per game in sb::game_id order for the earned
        // and the handed-over tiers, a bit per found present, and the story flags. Snowmen go back to bare.
        void set_state(const char* earned, const char* awarded, int presents, bool intro, bool ending)
        {
            progress::dev_clear();

            for(int game = 0; game < GAME_COUNT; ++game)
            {
                progress::debug_set_earned(game, earned[game] - '0');
            }

            for(int game = 0; game < GAME_COUNT; ++game)
            {
                progress::debug_set_awarded(game, awarded[game] - '0');
            }

            for(int present = 0; present < progress::PRESENT_COUNT; ++present)
            {
                if(presents & (1 << present))
                {
                    progress::dev_set_present_found(present, true);
                }
            }

            progress::dev_set_intro_seen(intro);
            progress::dev_set_ending_seen(ending);
        }

        // "0000000" with game `game` set to `digit`.
        struct digits
        {
            char text[GAME_COUNT + 1];

            digits(int game = -1, char digit = '0')
            {
                for(int g = 0; g < GAME_COUNT; ++g)
                {
                    text[g] = g == game ? digit : '0';
                }

                text[GAME_COUNT] = 0;
            }
        };

        constexpr int ALL_PRESENTS = (1 << progress::PRESENT_COUNT) - 1;
        constexpr int ICE_PRESENT = 1;          // world_present_spots[1] = (2, 24), on the pond (Charly's)
        constexpr int LAST_PRESENT = progress::PRESENT_COUNT - 1;   // PRESENT_LAST: (5, 27), Alyssa's, not on the ice
        constexpr int SEVEN_PRESENTS = ALL_PRESENTS >> 3;           // the last three still hidden
        constexpr int DEFAULT_MEDIUM_GAME = GAME_SLED;

        // ------------------------------------------------------------------------------- scenarios
        struct scenario_entry
        {
            const char* name;       // for -s / SB_DEV_SCENARIO and "EV scenario <name>"
            const char* label;      // what the dev menu calls it (its name shows on the right)
        };

        constexpr scenario_entry SCENARIOS[int(scenario::COUNT)] = {
            { "none", "" },
            { "intro", "New game (intro)" },
            { "handover0", "Bronze: Flap" },
            { "handover1", "Bronze: Ping Pong" },
            { "handover2", "Bronze: Snow Dash" },
            { "handover3", "Bronze: Ginger" },
            { "handover4", "Bronze: Fishing" },
            { "handover5", "Bronze: Derby" },
            { "handover6", "Bronze: Snowball" },
            { "multi", "Three in one go" },
            { "lastgold", "Last Gold, ending" },
            { "ice", "Ice present" },
            { "present10", "9 of 10, no Gold" },
            { "medium", "Medium open" },
            { "postending", "After ending" },
            { "oldending", "Old ending, 7 of 10" },
            { "goldsfirst", "Last Gold, 3 lost" },
            { "lastpresent", "Last present, end" },
            { "adam", "Play as Adam" },
            { "charly", "Play as Charly" },
            { "tour", "Tour (17 checks)" },
            { "depth", "Depth sweep" },
            { "igloo", "Igloo fisher" },
            { "looks", "Park photo tour" },
            { "presents", "All 10 found" },
            { "malong", "Ma Long's news" },
            { "malongbeat", "Paddle for Bo" },
            { "kingbait", "Billy's bait" },
            { "asbilly", "Bait, as Billy" },
            { "kingcaught", "King caught" },
            { "kingfresh", "King just caught" },
            { "kinghunt", "Hunting the King" },
            { "doors", "Family doors" },
            { "skis", "Cherry's skis" },
            { "bells", "Ella's bells" },
            { "easton", "Easton the cat" },
            { "flappy", "Play now" },
            { "pingpong", "Play now" },
            { "sled", "Play now" },
            { "climb", "Play now" },
            { "fishing", "Play now" },
            { "horse", "Play now" },
            { "snowball", "Play now" },
        };

        bool is_play(scenario s)
        {
            return s >= scenario::PLAY_FLAPPY && s <= scenario::PLAY_SNOWBALL;
        }

        scenario g_pending = scenario::NONE;
        int g_play_game = -1;               // a PLAY_<game> scenario's game, until world_map_scene() starts it
        int g_medium_game = DEFAULT_MEDIUM_GAME;

        bool same_text(const char* a, const char* b)
        {
            return bn::string_view(a) == bn::string_view(b);
        }

        // Who a scenario plays as, given the player it would keep: the igloo scenarios (decision 0022) need Billy
        // (asbilly: his stand-in runs the igloo) or anyone but Billy (kingbait: Billy himself walks up with the bait).
        int scenario_player(scenario s, int player)
        {
            if(s == scenario::AS_BILLY)
            {
                return chr::BILLY;
            }

            if(s == scenario::KING_BAIT && player == chr::BILLY)
            {
                return chr::ELLA;
            }

            return player;
        }

        // ------------------------------------------------------------------------------ the screen
        // Tile rows: header at 1, list rows at 3, 5, ... 15, footer at 17 (each text line is 16 px tall).
        constexpr int ROWS = 7;
        constexpr int LEFT_X = -104;            // text starts at tile 2
        constexpr int RIGHT_X = 108;            // values end before the right border
        constexpr int CURSOR_X = -113;

        constexpr int line_y(int tile_row)
        {
            return tile_row * 8 - 72;
        }

        constexpr int row_y(int row)
        {
            return line_y(3 + row * 2);
        }

        // Every label of one page. Only one page shows at a time: opening a page (or a message) hides the
        // one below it, which draws itself again afterwards.
        struct page_view
        {
            label header, header_right, footer, footer_right, cursor, more_up, more_down;
            label names[ROWS], values[ROWS];

            void clear()
            {
                header.clear();
                header_right.clear();
                footer.clear();
                footer_right.clear();
                cursor.clear();
                more_up.clear();
                more_down.clear();

                for(int i = 0; i < ROWS; ++i)
                {
                    names[i].clear();
                    values[i].clear();
                }
            }
        };

        page_view* g_view = nullptr;    // the page on screen
        bool g_view_hidden = false;     // ... was hidden by a message or another page: draw it again
        bool g_changed = false;         // open_menu() returns it: the save was changed

        void hide_view()
        {
            if(g_view)
            {
                g_view->clear();
            }

            panel_clear();
            g_view_hidden = true;
        }

        void show_message(const bn::string_view& line1, const bn::string_view& line2 = "",
                          const bn::string_view& line3 = "")
        {
            hide_view();
            message(line1, line2, line3);
        }

        // A No / Yes question. True for Yes.
        bool confirm(const bn::string_view& question)
        {
            hide_view();
            label text;
            text.set(0, line_y(5), question, text_color::DARK, align::CENTER);
            panel(1, 3, 28, 5);
            bn::string_view choices[] = { "No", "Yes" };
            int choice = menu(11, 9, choices, 0);
            text.clear();
            panel_clear();
            return choice == 1;
        }

        enum class key
        {
            A, LEFT, RIGHT
        };

        enum class reaction
        {
            NONE,       // nothing changed
            REDRAW,     // the row texts changed
            CLOSE       // close the page: run_list() returns this row
        };

        using name_text = bn::string<40>;
        using value_text = bn::string<40>;

        // A scrolling list page. row(i, name, value) fills a row's texts, act(i, key) reacts to A / Left /
        // Right on row i, info() is the text at the top right. Up/Down move (held: repeat), L/R jump a page.
        // Returns the row whose act() returned CLOSE, or -1 when the player pressed B.
        template<typename Row, typename Act, typename Info>
        int run_list(const char* title, int count, int start, Row row, Act act, Info info)
        {
            hide_view();

            page_view* below = g_view;
            page_view view;
            g_view = &view;

            int selected = bn::max(0, bn::min(start, count - 1));
            int top = bn::max(0, bn::min(selected - ROWS / 2, count - ROWS));
            int held_frames = 0;
            int result = -1;
            bool draw_all = true;
            bool draw_rows = true;

            while(true)
            {
                if(g_view_hidden)
                {
                    g_view_hidden = false;
                    draw_all = true;
                }

                if(draw_all)
                {
                    draw_all = false;
                    draw_rows = true;
                    panel(0, 0, 30, 20);
                    view.header.set(LEFT_X, line_y(1), title);
                    view.footer.set(LEFT_X, line_y(17), build_stamp());
                    view.footer_right.set(RIGHT_X, line_y(17), "B: Back", text_color::DARK, align::RIGHT);
                }

                if(draw_rows)
                {
                    draw_rows = false;
                    view.header_right.set(RIGHT_X, line_y(1), info(), text_color::DARK, align::RIGHT);

                    for(int i = 0; i < ROWS; ++i)
                    {
                        int index = top + i;

                        if(index < count)
                        {
                            name_text name;
                            value_text value;
                            row(index, name, value);
                            view.names[i].set(LEFT_X, row_y(i), name);

                            if(value.empty())
                            {
                                view.values[i].clear();
                            }
                            else
                            {
                                view.values[i].set(RIGHT_X, row_y(i), value, text_color::DARK, align::RIGHT);
                            }
                        }
                        else
                        {
                            view.names[i].clear();
                            view.values[i].clear();
                        }
                    }

                    // '^' / '_' (arrows in our font) in the right border when there's more above / below.
                    if(top > 0)
                    {
                        view.more_up.set(RIGHT_X + 4, row_y(0) - 8, "^", text_color::RED);
                    }
                    else
                    {
                        view.more_up.clear();
                    }

                    if(top + ROWS < count)
                    {
                        view.more_down.set(RIGHT_X + 4, row_y(ROWS - 1) + 8, "_", text_color::RED);
                    }
                    else
                    {
                        view.more_down.clear();
                    }
                }

                view.cursor.set(CURSOR_X, row_y(selected - top), ">", text_color::RED);
                update();

                int move = 0;
                bool up = bn::keypad::up_held(), down = bn::keypad::down_held();
                held_frames = (up || down) ? held_frames + 1 : 0;
                bool repeat = held_frames > 18 && held_frames % 4 == 0;

                if(bn::keypad::up_pressed() || (up && repeat))
                {
                    move = -1;
                }
                else if(bn::keypad::down_pressed() || (down && repeat))
                {
                    move = 1;
                }
                else if(bn::keypad::l_pressed())
                {
                    move = -ROWS;
                }
                else if(bn::keypad::r_pressed())
                {
                    move = ROWS;
                }

                if(move != 0 && count > 1)
                {
                    if(move == 1 || move == -1)
                    {
                        selected = (selected + move + count) % count;      // wraps around like sb::menu
                    }
                    else
                    {
                        selected = bn::max(0, bn::min(selected + move, count - 1));
                    }

                    if(selected < top)
                    {
                        top = selected;
                        draw_rows = true;
                    }
                    else if(selected >= top + ROWS)
                    {
                        top = selected - ROWS + 1;
                        draw_rows = true;
                    }

                    sfx(bn::sound_items::sfx_select);
                    continue;
                }

                if(bn::keypad::b_pressed())
                {
                    sfx(bn::sound_items::sfx_back);
                    break;
                }

                bool a = bn::keypad::a_pressed(), left = bn::keypad::left_pressed();
                bool right = bn::keypad::right_pressed();

                if(a || left || right)
                {
                    reaction r = act(selected, a ? key::A : left ? key::LEFT : key::RIGHT);

                    if(r == reaction::CLOSE)
                    {
                        result = selected;
                        break;
                    }

                    if(r == reaction::REDRAW)
                    {
                        sfx(bn::sound_items::sfx_select);
                        draw_rows = true;
                    }
                }
            }

            view.clear();
            panel_clear();
            g_view = below;
            g_view_hidden = true;
            return result;
        }

        // ------------------------------------------------------------------------------------ pages

        // Left / Right / A on a value from 0 to `options - 1`: the new value (A and Right go up, wrapping).
        int step(int value, int options, key k)
        {
            return k == key::LEFT ? (value + options - 1) % options : (value + 1) % options;
        }

        const char* tier_text(int tier)
        {
            return tier == progress::TIER_NONE ? "None" : progress::tier_name(tier);
        }

        bool all_gold_handed_over()
        {
            for(int game_index = 0; game_index < GAME_COUNT; ++game_index)
            {
                if(progress::awarded_tier(game_index) != progress::TIER_GOLD)
                {
                    return false;
                }
            }

            return true;
        }

        void progress_page()
        {
            // Rows: 7 games x (earned, handed over), 10 presents, 4 snowmen, intro, ending, King bait, King caught,
            // Ma Long's wins, the skis, the bells, Easton, the gingerbread man, character.
            constexpr int TIER_ROWS = GAME_COUNT * 2;
            constexpr int PRESENT_ROW = TIER_ROWS;
            constexpr int SNOWMAN_ROW = PRESENT_ROW + progress::PRESENT_COUNT;
            constexpr int INTRO_ROW = SNOWMAN_ROW + progress::SNOWMAN_COUNT;
            constexpr int ENDING_ROW = INTRO_ROW + 1;
            constexpr int KING_BAIT_ROW = ENDING_ROW + 1;       // King of the Pond (decision 0018, slot 33)
            constexpr int KING_CAUGHT_ROW = KING_BAIT_ROW + 1;
            constexpr int MALONG_ROW = KING_CAUGHT_ROW + 1;     // Ma Long (decision 0040, slot 35)
            constexpr int SKIS_ROW = MALONG_ROW + 1;            // the skis (decision 0065, slot 39)
            constexpr int BELLS_ROW = SKIS_ROW + 1;             // the jingle bells (decision 0113, slot 46)
            constexpr int EASTON_ROW = BELLS_ROW + 1;           // Easton the cat (decision 0073, slot 41)
            constexpr int CLIMB_BABY_ROW = EASTON_ROW + 1;      // Gingerbread Jump's gingerbread man (decision 0082, slot 42)
            constexpr int CHARACTER_ROW = CLIMB_BABY_ROW + 1;
            constexpr int COUNT = CHARACTER_ROW + 1;

            auto row = [](int i, name_text& name, value_text& value) {
                if(i < TIER_ROWS)
                {
                    int game_index = i / 2;
                    name = game(game_index).title;
                    name.append(i % 2 ? " given" : " earned");
                    value = tier_text(i % 2 ? progress::awarded_tier(game_index) : progress::earned_tier(game_index));
                }
                else if(i < SNOWMAN_ROW)
                {
                    int present = i - PRESENT_ROW;
                    name = "Present ";
                    name.append(to_text(present + 1));
                    name.append(" ");
                    name.append(character_name(present));     // (present i is for character i, decision 0026)

                    if(present == ICE_PRESENT)
                    {
                        name.append(" (ice)");
                    }

                    value = progress::present_found(present) ? "Found" : "-";
                }
                else if(i < INTRO_ROW)
                {
                    name = "Snowman ";
                    name.append(to_text(i - SNOWMAN_ROW + 1));
                    name.append(" outfit");
                    value = to_text(progress::snowman_outfit(i - SNOWMAN_ROW));
                }
                else if(i == INTRO_ROW)
                {
                    name = "Intro seen";
                    value = progress::intro_seen() ? "Yes" : "No";
                }
                else if(i == ENDING_ROW)
                {
                    name = "Ending seen";
                    value = progress::ending_seen() ? "Yes" : "No";
                }
                else if(i == KING_BAIT_ROW)
                {
                    name = "King bait";
                    value = progress::has_king_bait() ? "Yes" : "No";
                }
                else if(i == KING_CAUGHT_ROW)
                {
                    name = "King caught";
                    value = to_text(progress::king_caught_count());
                }
                else if(i == MALONG_ROW)
                {
                    name = "Ma Long beaten";
                    value = to_text(progress::malong_wins());
                }
                else if(i == SKIS_ROW)
                {
                    name = "Skis (Endless)";
                    value = progress::skis_unlocked() ? "Yes" : "No";
                }
                else if(i == BELLS_ROW)
                {
                    name = "Bells (Cross-c.)";
                    value = progress::bells_unlocked() ? "Yes" : "No";
                }
                else if(i == EASTON_ROW)
                {
                    name = "Easton knows";
                    int known = extra_score(record_slot::EASTON);
                    value = known == 0 ? "Nobody" : known == progress::DEV_EASTON_ALL ? "Everyone" : "Some";
                }
                else if(i == CLIMB_BABY_ROW)
                {
                    name = "Crumb";
                    value = progress::climb_baby_joined() ? "Yes" : "No";
                }
                else
                {
                    name = "Player";
                    value = character_name(player_character());
                }
            };

            auto act = [](int i, key k) {
                if(i < TIER_ROWS)
                {
                    int game_index = i / 2;
                    // Never above earned: the handed-over value wraps within 0..earned (lowering earned lowers it).
                    int earned = progress::earned_tier(game_index);
                    int tier = i % 2 ? step(progress::awarded_tier(game_index), earned + 1, k) :
                                       step(earned, 4, k);

                    // "Ending seen" needs every Gold handed over (the progress check): taking a Gold away clears
                    // it, after asking, so no edit here leaves a state that check flags.
                    if(progress::ending_seen() && tier < progress::TIER_GOLD)
                    {
                        if(! confirm("Clear Ending seen too?"))
                        {
                            return reaction::REDRAW;
                        }

                        progress::dev_set_ending_seen(false);
                        SB_EV("dev progress ending 0");
                    }

                    if(i % 2)
                    {
                        progress::debug_set_awarded(game_index, tier);
                        SB_EV("dev progress given ", game_index, " ", tier);
                    }
                    else
                    {
                        progress::debug_set_earned(game_index, tier);
                        SB_EV("dev progress earned ", game_index, " ", tier);
                    }
                }
                else if(i < SNOWMAN_ROW)
                {
                    int present = i - PRESENT_ROW;
                    bool found = ! progress::present_found(present);
                    progress::dev_set_present_found(present, found);
                    SB_EV("dev progress present ", present, " ", int(found));
                }
                else if(i < INTRO_ROW)
                {
                    int snowman = i - SNOWMAN_ROW;
                    int outfit = step(progress::snowman_outfit(snowman), progress::SNOWMAN_OUTFITS, k);
                    progress::set_snowman_outfit(snowman, outfit);
                    SB_EV("dev progress snowman ", snowman, " ", outfit);
                }
                else if(i == INTRO_ROW)
                {
                    progress::dev_set_intro_seen(! progress::intro_seen());
                    SB_EV("dev progress intro ", int(progress::intro_seen()));
                }
                else if(i == ENDING_ROW)
                {
                    if(! progress::ending_seen() && ! all_gold_handed_over())
                    {
                        // The ending only plays after the last Gold handover: set that too, after asking.
                        if(! confirm("Hand over all Gold too?"))
                        {
                            return reaction::REDRAW;
                        }

                        for(int game_index = 0; game_index < GAME_COUNT; ++game_index)
                        {
                            progress::debug_set_earned(game_index, progress::TIER_GOLD);
                            progress::debug_set_awarded(game_index, progress::TIER_GOLD);
                        }

                        SB_EV("dev progress all_gold");
                    }

                    progress::dev_set_ending_seen(! progress::ending_seen());
                    SB_EV("dev progress ending ", int(progress::ending_seen()));
                }
                else if(i == KING_BAIT_ROW)
                {
                    progress::dev_set_king_bait(! progress::has_king_bait());
                    SB_EV("dev progress king_bait ", int(progress::has_king_bait()));
                }
                else if(i == KING_CAUGHT_ROW)
                {
                    // 0..3 is plenty to see "caught before" lines; Left from 0 wraps to 3.
                    progress::dev_set_king_caught(step(progress::king_caught_count() < 3 ? progress::king_caught_count() : 3, 4, k));
                    SB_EV("dev progress king_caught ", progress::king_caught_count());
                }
                else if(i == MALONG_ROW)
                {
                    // Wins 0..3 (> 0 = beaten: the golden paddle); Left from 0 wraps to 3.
                    progress::dev_set_malong_wins(step(progress::malong_wins() < 3 ? progress::malong_wins() : 3, 4, k));
                    SB_EV("dev progress malong_wins ", progress::malong_wins());
                }
                else if(i == SKIS_ROW)
                {
                    progress::dev_set_skis(! progress::skis_unlocked());
                    SB_EV("dev progress skis ", int(progress::skis_unlocked()));
                }
                else if(i == BELLS_ROW)
                {
                    progress::dev_set_bells(! progress::bells_unlocked());
                    SB_EV("dev progress bells ", int(progress::bells_unlocked()));
                }
                else if(i == EASTON_ROW)
                {
                    // Everyone (and Billy's fish given), or nobody.
                    bool nobody = extra_score(record_slot::EASTON) == 0;
                    set_extra_score(record_slot::EASTON, nobody ? progress::DEV_EASTON_ALL : 0);
                    SB_EV("dev progress easton ", extra_score(record_slot::EASTON));
                }
                else if(i == CLIMB_BABY_ROW)
                {
                    progress::dev_set_climb_baby(! progress::climb_baby_joined());
                    SB_EV("dev progress climb_baby ", int(progress::climb_baby_joined()));
                }
                else
                {
                    set_player_character(step(player_character(), character_count, k));
                    SB_EV("dev progress character ", player_character());
                }

                g_changed = true;
                return reaction::REDRAW;
            };

            run_list("Progress", COUNT, 0, row, act, []() { return progress_summary(); });
        }

        // ---- presets
        struct preset
        {
            const char* name;       // menu
            const char* key;        // log: "EV dev preset <key>"
            const char* earned;
            const char* awarded;
            int presents;
            bool ending;
        };

        // "All Gold" stops just before the handovers: the Silvers are on the tree, the Golds still to hand over
        // (the way a real playthrough gets there). "One Gold left" leaves Snowball Fight's Gold to earn.
        constexpr preset PRESETS[] = {
            { "New save", "new", nullptr, nullptr, 0, false },
            { "All Bronze", "bronze", "1111111", "1111111", 0, false },
            { "All Silver", "silver", "2222222", "2222222", 0, false },
            { "One Gold left", "onegoldleft", "3333332", "3333332", 0, false },
            { "All Gold", "allgold", "3333333", "2222222", 0, false },
            { "All Gold + presents", "allgold5", "3333333", "2222222", ALL_PRESENTS, false },
            { "After the ending", "postending", "3333333", "3333333", ALL_PRESENTS, true },
        };

        constexpr int PRESET_COUNT = int(sizeof(PRESETS) / sizeof(PRESETS[0]));

        void apply_preset(int index)
        {
            const preset& p = PRESETS[index];

            if(! p.earned)
            {
                // A brand new save: scores, settings and progress all wiped (the dev area stays).
                dev_new_save();
                set_player_character(last_character());
            }
            else
            {
                set_state(p.earned, p.awarded, p.presents, true, p.ending);
            }

            SB_EV("dev preset ", p.key);
            g_changed = true;
        }

        void presets_page()
        {
            auto row = [](int i, name_text& name, value_text&) {
                name = PRESETS[i].name;
            };

            auto act = [](int i, key k) {
                if(k != key::A)
                {
                    return reaction::NONE;
                }

                if(confirm(i == 0 ? "Wipe the whole save?" : "Replace the progress?"))
                {
                    apply_preset(i);
                    show_message("Preset applied:", PRESETS[i].name, progress_summary());
                }

                return reaction::REDRAW;
            };

            run_list("Presets", PRESET_COUNT, 0, row, act, []() { return progress_summary(); });
        }

        // ---- snapshots
        void store_snapshot(int slot)
        {
            snapshot_header header = {};
            bn::string<40> info = progress_summary();

            for(int i = 0; i < info.size() && i < int(sizeof(header.info)) - 1; ++i)
            {
                header.info[i] = info[i];
            }

            header.data_checksum = dev_copy_main_save_to(snapshot_offset(slot) + SNAPSHOT_HEADER);
            seal(header, SNAPSHOT_TAG);
            bn::sram::write_offset(header, snapshot_offset(slot));
            SB_EV("dev snapshot store ", slot, " ", info);
        }

        void wipe_snapshot(int slot)
        {
            bn::sram::set_bytes(0xFF, SNAPSHOT_HEADER, snapshot_offset(slot));
            SB_EV("dev snapshot wipe ", slot);
        }

        void restore_snapshot(int slot)
        {
            dev_restore_main_save_from(snapshot_offset(slot) + SNAPSHOT_HEADER);
            set_player_character(last_character());
            SB_EV("dev snapshot restore ", slot, " ", progress_summary());
            g_changed = true;
        }

        // True if a snapshot was restored (the menu closes so the caller rebuilds its scene).
        bool snapshot_slot_page(int slot)
        {
            bool restored = false;

            auto row = [](int i, name_text& name, value_text&) {
                constexpr const char* NAMES[] = { "Store the save here", "Restore this one", "Wipe this slot" };
                name = NAMES[i];
            };

            auto act = [slot, &restored](int i, key k) {
                if(k != key::A)
                {
                    return reaction::NONE;
                }

                snapshot_header header;
                bool full = read_snapshot(slot, header);

                if(i == 0)
                {
                    if(! full || confirm("Overwrite this slot?"))
                    {
                        store_snapshot(slot);
                        show_message("Stored:", progress_summary());
                    }
                }
                else if(! full)
                {
                    show_message("This slot is empty.");
                }
                else if(i == 1)
                {
                    if(confirm("Replace the save with it?"))
                    {
                        restore_snapshot(slot);
                        restored = true;
                        return reaction::CLOSE;
                    }
                }
                else if(confirm("Wipe this slot?"))
                {
                    wipe_snapshot(slot);
                }

                return reaction::REDRAW;
            };

            bn::string<16> title("Slot ");
            title.append(to_text(slot + 1));

            run_list(title.c_str(), 3, 0, row, act, [slot]() {
                snapshot_header header;
                return read_snapshot(slot, header) ? value_text(header.info) : value_text("empty");
            });

            return restored;
        }

        bool snapshots_page()
        {
            bool restored = false;

            auto row = [](int i, name_text& name, value_text& value) {
                name = "Slot ";
                name.append(to_text(i + 1));
                snapshot_header header;
                value = read_snapshot(i, header) ? value_text(header.info) : value_text("empty");
            };

            auto act = [&restored](int i, key k) {
                if(k != key::A)
                {
                    return reaction::NONE;
                }

                if(snapshot_slot_page(i))
                {
                    restored = true;
                    return reaction::CLOSE;
                }

                return reaction::REDRAW;
            };

            run_list("Snapshots", SNAPSHOT_COUNT, 0, row, act, []() {
                value_text text("Now: ");
                text.append(progress_summary());
                return text;
            });

            if(restored)
            {
                show_message("Snapshot restored:", progress_summary());
            }

            return restored;
        }

        // ---- checklist
        constexpr const char* CHECKLIST[CHECKLIST_COUNT] = {
            "Intro on a new save",
            "Handover: Jingle Flap", "Handover: Ping Pong", "Handover: Snow Dash", "Handover: Gingerbread Jump",
            "Handover: Ice Fishing", "Handover: Winter Derby", "Handover: Snowball",
            "Med/Hard open: Flap", "Med/Hard open: Ping Pong", "Med/Hard open: Sled", "Med/Hard open: Climb",
            "Med/Hard open: Fishing", "Med/Hard open: Horse", "Med/Hard open: Snowball",
            "Ending after last Gold", "Star on the tree", "Ending after last present",
            "Presents 1 and 6", "Presents 2 (ice) and 7", "Presents 3 and 8", "Presents 4 and 9", "Presents 5 and 10",
            "Ice puzzle slide", "Snowman outfits", "High scores screen", "Ornament screen",
            "How to play, every game", "Music on/off (Select)", "Change character",
        };

        bool ticked(int index)
        {
            return g_settings.ticks & (1u << index);
        }

        int ticked_count()
        {
            int count = 0;

            for(int i = 0; i < CHECKLIST_COUNT; ++i)
            {
                count += ticked(i);
            }

            return count;
        }

        value_text checklist_info()
        {
            value_text text = to_text(ticked_count());
            text.append("/");
            text.append(to_text(CHECKLIST_COUNT));
            text.append(" done");
            return text;
        }

        void checklist_page()
        {
            auto row = [](int i, name_text& name, value_text& value) {
                name = CHECKLIST[i];
                value = ticked(i) ? "{" : "-";      // '{' is the star in our font
            };

            auto act = [](int i, key k) {
                if(k != key::A)
                {
                    return reaction::NONE;
                }

                g_settings.ticks ^= 1u << i;
                save_settings();
                SB_EV("dev checklist ", i, ticked(i) ? " on" : " off");
                return reaction::REDRAW;
            };

            run_list("Checklist", CHECKLIST_COUNT, 0, row, act, checklist_info);
        }

        // ---- debug
        // The next-ornament card (sb_controls.h) of any game, in any mode, without playing up to it: the card a
        // game's How to play ends on. The mode names are the ones the games use for their modes.
        constexpr const char* CARD_MODES[] = { "Main mode", "Endless" };
        int g_card_game = 0;
        int g_card_mode = 0;

        // The card alone (no game pages, nothing behind the Miyoo's screen).
        class no_animation : public controls_animation
        {

        public:
            void open() override {}
            controls_state frame(int, int) override { return controls_state(); }
            void close() override {}
        };

        void preview_card()
        {
            hide_view();
            no_animation none;

            if(g_card_mode == 0)
            {
                reset_card_mode();
            }
            else
            {
                set_card_mode(g_card_game, CARD_MODES[g_card_mode], false);
            }

            SB_EV("dev card ", g_card_game, " ", CARD_MODES[g_card_mode]);
            controls_pages(g_card_game, {}, none, false);
            reset_card_mode();
        }

        void debug_page()
        {
            auto row = [](int i, name_text& name, value_text& value) {
                if(i < 2)
                {
                    bool on = i == 0 ? g_settings.overlay : g_settings.verbose;
                    name = i == 0 ? "Map overlay" : "Verbose event log";
                    value = on ? "On" : "Off";
                }
                else if(i == 2)
                {
                    name = "Ornament card";
                    value = game(g_card_game).title;
                }
                else
                {
                    name = "  Card mode";
                    value = CARD_MODES[g_card_mode];
                }
            };

            auto act = [](int i, key k) {
                if(i >= 2)
                {
                    // Left / Right: the game (or the mode); A: show the card.
                    if(k == key::A)
                    {
                        preview_card();
                        return reaction::REDRAW;
                    }

                    int step = k == key::RIGHT ? 1 : -1;

                    if(i == 2)
                    {
                        g_card_game = (g_card_game + step + GAME_COUNT) % GAME_COUNT;
                    }
                    else
                    {
                        g_card_mode = (g_card_mode + step + 3) % 3;
                    }

                    return reaction::REDRAW;
                }

                unsigned char& toggle = i == 0 ? g_settings.overlay : g_settings.verbose;
                toggle = ! toggle;
                save_settings();
                SB_EV("dev debug ", i == 0 ? "overlay " : "verbose ", toggle ? "on" : "off");
                return reaction::REDRAW;
            };

            run_list("Debug", 4, 0, row, act, []() { return value_text(); });
        }

        // ---- the scenario pages (decision 0068): every scenario sits on one page, grouped by area. Left: what it
        // is; right: its name for -s. True if a scenario was started (the menu closes).
        bool scenario_list_page(const char* title, const scenario* list, int count, int game_index)
        {
            bool started = false;

            auto row = [list](int i, name_text& name, value_text& value) {
                name = SCENARIOS[int(list[i])].label;
                value = SCENARIOS[int(list[i])].name;
            };

            auto act = [list, game_index, &started](int i, key k) {
                if(k != key::A)
                {
                    return reaction::NONE;
                }

                scenario s = list[i];

                // Like Presets: a scenario sets the whole ornament state, so ask first (adam / charly only skip
                // the intro and change the player, and Play now keeps the progress, so they don't ask).
                if(s != scenario::AS_ADAM && s != scenario::AS_CHARLY && ! is_play(s) &&
                   ! confirm("Replace the progress?"))
                {
                    return reaction::REDRAW;
                }

                start_scenario(s, game_index);
                started = true;
                return reaction::CLOSE;
            };

            run_list(title, count, 0, row, act, []() { return value_text("A: Start"); });
            return started;
        }

        constexpr scenario STORY_LIST[] = {
            scenario::INTRO, scenario::HANDOVER_FLAPPY, scenario::HANDOVER_PINGPONG, scenario::HANDOVER_SLED,
            scenario::HANDOVER_CATCH, scenario::HANDOVER_FISHING, scenario::HANDOVER_HORSE,
            scenario::HANDOVER_SNOWBALL, scenario::HANDOVER_MULTI, scenario::LAST_GOLD, scenario::GOLDS_FIRST,
            scenario::PRESENT_ENDING, scenario::POST_ENDING, scenario::OLD_ENDING, scenario::AS_ADAM, scenario::AS_CHARLY,
        };

        constexpr scenario MAP_LIST[] = {
            scenario::ICE, scenario::PRESENT_LAST, scenario::PRESENTS_ALL, scenario::IGLOO, scenario::DOORS,
            scenario::EASTON, scenario::LOOKS, scenario::DEPTH,
        };

        // A game's own page: play it now, its Medium opened, and the scenarios that belong to it.
        bool game_page(int game_index)
        {
            bn::vector<scenario, 8> list;
            list.push_back(scenario(int(scenario::PLAY_FLAPPY) + game_index));
            list.push_back(scenario::MEDIUM_OPENED);

            switch(game_index)
            {
            case GAME_PINGPONG:
                list.push_back(scenario::MALONG);
                list.push_back(scenario::MALONG_BEAT);
                break;

            case GAME_SLED:
                list.push_back(scenario::SKIS);
                break;

            case GAME_HORSE:
                list.push_back(scenario::BELLS);
                break;

            case GAME_FISHING:
                list.push_back(scenario::KING_BAIT);
                list.push_back(scenario::AS_BILLY);
                list.push_back(scenario::KING_HUNT);
                list.push_back(scenario::KING_FRESH);
                list.push_back(scenario::KING_CAUGHT);
                break;

            default:
                break;
            }

            return scenario_list_page(game(game_index).title, list.data(), list.size(), game_index);
        }

        bool games_page()
        {
            bool started = false;

            auto row = [](int i, name_text& name, value_text& value) {
                name = game(i).title;
                value = tier_text(progress::earned_tier(i));
            };

            auto act = [&started](int i, key k) {
                if(k != key::A)
                {
                    return reaction::NONE;
                }

                started = game_page(i);
                return started ? reaction::CLOSE : reaction::REDRAW;
            };

            run_list("Games", GAME_COUNT, 0, row, act, []() { return value_text("A: Open"); });
            return started;
        }

        // Saves & presets: the save itself. True if a snapshot was restored (the menu closes).
        bool saves_page()
        {
            bool leave = false;

            auto row = [](int i, name_text& name, value_text& value) {
                constexpr const char* NAMES[] = { "Progress", "Presets", "Snapshots", "Checklist" };
                name = NAMES[i];
                value = i == 0 ? progress_summary() : i == 3 ? checklist_info() : value_text();
            };

            auto act = [&leave](int i, key k) {
                if(k != key::A)
                {
                    return reaction::NONE;
                }

                switch(i)
                {
                case 0:
                    progress_page();
                    break;

                case 1:
                    presets_page();
                    break;

                case 2:
                    leave = snapshots_page();
                    break;

                default:
                    checklist_page();
                    break;
                }

                return leave ? reaction::CLOSE : reaction::REDRAW;
            };

            run_list("Saves & presets", 4, 0, row, act, []() { return value_text(); });
            return leave;
        }

        // Tools: the auto tour, debug toggles, art variants and the mini art. True if the tour was started.
        bool tools_page()
        {
            bool started = false;

            auto row = [](int i, name_text& name, value_text& value) {
                constexpr const char* NAMES[] = { SCENARIOS[int(scenario::TOUR)].label, "Debug", "Variants",
                                                  "Mini art" };
                name = NAMES[i];
                if(i == 0)
                {
                    value = SCENARIOS[int(scenario::TOUR)].name;
                }
                else if(i == 1 && g_settings.overlay)
                {
                    value = "Overlay on";
                }
            };

            auto act = [&started](int i, key k) {
                if(k != key::A)
                {
                    return reaction::NONE;
                }

                switch(i)
                {
                case 0:
                    if(confirm("Replace the progress?"))
                    {
                        start_scenario(scenario::TOUR);
                        started = true;
                    }
                    break;

                case 1:
                    debug_page();
                    break;

                case 2:
                    hide_view();
                    variants_menu();
                    panel_clear();
                    break;

                default:
                    hide_view();
                    mini_art_gallery();
                    panel_clear();
                    break;
                }

                return started ? reaction::CLOSE : reaction::REDRAW;
            };

            run_list("Tools", 4, 0, row, act, []() { return value_text(); });
            return started;
        }
    }

    // ---------------------------------------------------------------------------------- public API

    const char* build_stamp()
    {
        return SB_BUILD_COMMIT " " SB_BUILD_DATE;
    }

    const char* build_commit()
    {
        return SB_BUILD_COMMIT;
    }

    const char* scenario_name(scenario s)
    {
        int index = int(s);
        return index >= 0 && index < int(scenario::COUNT) ? SCENARIOS[index].name : "none";
    }

    scenario scenario_from_name(const char* name)
    {
        for(int i = 1; i < int(scenario::COUNT); ++i)
        {
            if(same_text(name, SCENARIOS[i].name))
            {
                return scenario(i);
            }
        }

        return scenario::NONE;
    }

    int scenario_game(scenario s)
    {
        if(s >= scenario::HANDOVER_FLAPPY && s <= scenario::HANDOVER_SNOWBALL)
        {
            return int(s) - int(scenario::HANDOVER_FLAPPY);
        }

        switch(s)
        {
        case scenario::HANDOVER_MULTI:
            return GAME_FLAPPY;

        case scenario::LAST_GOLD:
        case scenario::GOLDS_FIRST:
            return GAME_SNOWBALL;

        case scenario::MALONG:          // (back from Ping Pong with its Gold: on its doormat)
        case scenario::MALONG_BEAT:
            return GAME_PINGPONG;

        case scenario::MEDIUM_OPENED:
            return g_medium_game;

        case scenario::SKIS:            // (back from Snow Dash with its Gold: on its doormat)
            return GAME_SLED;

        case scenario::BELLS:           // (back from Winter Derby with its Gold: on its doormat)
            return GAME_HORSE;

        case scenario::PLAY_FLAPPY:
        case scenario::PLAY_PINGPONG:
        case scenario::PLAY_SLED:
        case scenario::PLAY_CLIMB:
        case scenario::PLAY_FISHING:
        case scenario::PLAY_HORSE:
        case scenario::PLAY_SNOWBALL:   // (back from that game: on its doormat)
            return int(s) - int(scenario::PLAY_FLAPPY);

        case scenario::KING_BAIT:       // (back from Ice Fishing: on its doormat)
        case scenario::AS_BILLY:
        case scenario::KING_FRESH:
            return GAME_FISHING;

        default:
            return -1;
        }
    }

    int scenario_present(scenario s)
    {
        return s == scenario::ICE ? ICE_PRESENT : s == scenario::PRESENT_LAST || s == scenario::PRESENT_ENDING ? LAST_PRESENT : -1;
    }

    void start_scenario(scenario s)
    {
        start_scenario(s, -1);
    }

    void start_scenario(scenario s, int game_index)
    {
        if(s <= scenario::NONE || s >= scenario::COUNT)
        {
            return;
        }

        // Each scenario sets the whole ornament state exactly (scores, settings and the character stay, except
        // for AS_ADAM / AS_CHARLY), so the map always finds the same thing.
        if(s >= scenario::HANDOVER_FLAPPY && s <= scenario::HANDOVER_SNOWBALL)
        {
            set_state(digits(scenario_game(s), '1').text, digits().text, 0, true, false);
        }
        else if(is_play(s))
        {
            // Play now (decision 0068): the progress stays as it is; world_map_scene() starts the game.
            g_play_game = scenario_game(s);
        }
        else
        {
            switch(s)
            {
            case scenario::INTRO:
                set_state(digits().text, digits().text, 0, false, false);
                break;

            case scenario::HANDOVER_MULTI:
                // Bronze, Silver and Gold earned in one go (one long Jingle Flap run): only Gold is handed over.
                set_state(digits(GAME_FLAPPY, '3').text, digits().text, 0, true, false);
                break;

            case scenario::LAST_GOLD:
            case scenario::GOLDS_FIRST:
                set_state("3333333", "3333332", s == scenario::LAST_GOLD ? ALL_PRESENTS : SEVEN_PRESENTS, true, false);
                progress::dev_set_king_bait(true);      // (Billy gave it with the fishing Gold: he doesn't walk up)
                progress::dev_set_skis(true);           // (and Cherry the skis with the Sled Gold, decision 0065)
                progress::dev_set_bells(true);          // (and Ella the bells with the Winter Derby Gold, decision 0113)
                progress::dev_set_malong_announced(true);       // (and Bo told you about Ma Long)
                break;

            case scenario::ICE:
                set_state(digits().text, digits().text, ALL_PRESENTS & ~(1 << ICE_PRESENT), true, false);
                break;

            case scenario::PRESENT_LAST:
                set_state(digits().text, digits().text, ALL_PRESENTS & ~(1 << LAST_PRESENT), true, false);
                break;

            case scenario::MEDIUM_OPENED:
                g_medium_game = game_index >= 0 && game_index < GAME_COUNT ? game_index : DEFAULT_MEDIUM_GAME;
                set_state(digits(g_medium_game, '1').text, digits(g_medium_game, '1').text, 0, true, false);
                break;

            case scenario::PRESENT_ENDING:
            case scenario::POST_ENDING:
            case scenario::OLD_ENDING:
                set_state("3333333", "3333333", s == scenario::POST_ENDING ? ALL_PRESENTS :
                                                s == scenario::OLD_ENDING ? SEVEN_PRESENTS :
                                                ALL_PRESENTS & ~(1 << LAST_PRESENT), true, s != scenario::PRESENT_ENDING);
                progress::dev_set_king_bait(true);      // (as in lastgold)
                progress::dev_set_skis(true);
                progress::dev_set_bells(true);
                progress::dev_set_malong_announced(true);
                break;

            case scenario::AS_ADAM:
            case scenario::AS_CHARLY:
                // Progress stays as it is; only the intro is skipped so the map opens straight away.
                progress::dev_set_intro_seen(true);
                set_player_character(s == scenario::AS_ADAM ? 0 : 1);     // sb_characters.cpp: 0 Adam, 1 Charly
                break;

            case scenario::TOUR:
                // Mid-game: some ornaments on the tree, one handover waiting, two presents found.
                set_state("3211000", "3210000", (1 << 0) | (1 << 3), true, false);
                break;

            case scenario::DEPTH:
                // Nothing to hand over (so no one walks up to you), every present still hidden (to see them too).
                set_state("0000000", "0000000", 0, true, false);
                break;

            case scenario::IGLOO:
                // Fishing not started yet (Part B: Billy's lines depend on the fishing tier and the King bait).
                set_state("0000000", "0000000", 0, true, false);
                break;

            case scenario::DOORS:
                // Mid-game, nothing to hand over (no one walks up to you).
                set_state("3211000", "3211000", (1 << 0) | (1 << 3), true, false);
                break;

            case scenario::EASTON:
            {
                // Mid-game, nothing to hand over. Easton remembers what he did (set_state() wipes it).
                int easton = extra_score(record_slot::EASTON);
                set_state("3211000", "3211000", (1 << 0) | (1 << 3), true, false);
                set_extra_score(record_slot::EASTON, easton);
                break;
            }

            case scenario::LOOKS:
                // Mid-game, like the tour: ornaments on the tree, nothing to hand over (no one walks up to you).
                set_state("3211000", "3211000", (1 << 0) | (1 << 3), true, false);
                break;

            case scenario::PRESENTS_ALL:
                // Mid-game with every present found: the whole pile under the tree (the star comes with the ending).
                set_state("3211000", "3211000", ALL_PRESENTS, true, false);
                break;

            case scenario::MALONG:
            case scenario::MALONG_BEAT:
                // Ping Pong Gold just earned (won on Hard), Silver handed over before: the guides hand it over at the
                // doormat, and Ma Long is in Ping Pong's menu (malongbeat: already beaten:
                // Bo walks up and you give him the golden paddle, decision 0108).
                set_state(digits(GAME_PINGPONG, '3').text, digits(GAME_PINGPONG, '2').text, 0, true, false);
                progress::dev_set_malong_beaten(s == scenario::MALONG_BEAT);
                progress::dev_set_malong_announced(false);  // (malong: Bo walks up with the news, decision 0048)
                break;

            case scenario::KING_BAIT:
            case scenario::AS_BILLY:
                // Ice Fishing Gold just earned (Silver handed over before): the guides hand it over at the doormat,
                // then the igloo's fisher walks up with the King bait (decision 0037).
                set_state(digits(GAME_FISHING, '3').text, digits(GAME_FISHING, '2').text, 0, true, false);
                set_player_character(scenario_player(s, player_character()));
                break;

            case scenario::KING_CAUGHT:
            case scenario::KING_FRESH:
            case scenario::KING_HUNT:
                // Ice Fishing Gold, handed over (nothing for the guides to do), the King bait, and the King as named.
                set_state(digits(GAME_FISHING, '3').text, digits(GAME_FISHING, '3').text, 0, true, false);
                progress::dev_set_king_bait(true);

                if(s != scenario::KING_HUNT)
                {
                    progress::dev_set_king_caught(1);
                    progress::dev_set_king_trophy(s == scenario::KING_CAUGHT ? scenario_player(s, player_character())
                                                                             : -1);
                }

                set_player_character(scenario_player(s, player_character()));
                break;

            case scenario::SKIS:
                // Snow Dash Gold just earned (Hard cleared), Silver handed over before: the guides hand it over at
                // the doormat, then Cherry walks up with the skis (decision 0065; dev_clear() cleared slot 39).
                set_state(digits(GAME_SLED, '3').text, digits(GAME_SLED, '2').text, 0, true, false);
                break;

            case scenario::BELLS:
                // Winter Derby Gold just earned (Hard cleared), Silver handed over before: the guides hand it over at the
                // doormat, then Ella (or Alyssa) walks up with the bells (decision 0113; dev_clear() cleared slot 46).
                set_state(digits(GAME_HORSE, '3').text, digits(GAME_HORSE, '2').text, 0, true, false);
                break;

            default:
                break;
            }
        }

        g_pending = s;
        g_changed = true;
        SB_EV("scenario ", scenario_name(s));
    }

    int take_play_game()
    {
        int game_index = g_play_game;
        g_play_game = -1;
        return game_index;
    }

    bool scenario_pending()
    {
        return g_pending != scenario::NONE;
    }

    scenario take_pending_scenario()
    {
        scenario s = g_pending;
        g_pending = scenario::NONE;
        return s;
    }

#if defined(SB_DEV_SCENARIO) && ! defined(SBT_CORE_GAME)
    namespace
    {
        // The player of a boot scenario: PLAYER=<name> (SB_DEV_PLAYER, any case), else Billy. Not Adam or Charly:
        // they're the guides, so a guide player only ever tests the "one guide explains alone" path (a new save
        // plays as Adam). Scenarios picked in the dev menu keep the current character.
        constexpr int DEFAULT_BOOT_PLAYER = 2;      // sb_characters.cpp: 2 = Billy

        int boot_player()
        {
    #ifdef SB_DEV_PLAYER
            bn::string_view wanted(SB_DEV_PLAYER);

            for(int c = 0; c < character_count; ++c)
            {
                bn::string_view name(character_name(c));
                bool same = name.size() == wanted.size();

                for(int i = 0; same && i < name.size(); ++i)
                {
                    char a = name[i], b = wanted[i];
                    same = (a | 0x20) == (b | 0x20);
                }

                if(same)
                {
                    return c;
                }
            }

            SB_CHECK(false, "player unknown ", SB_DEV_PLAYER);
    #endif
            return DEFAULT_BOOT_PLAYER;
        }
    }
#endif

    bool boot()
    {
        load_settings();
        variants_init();
        SB_EV("dev boot ", build_stamp());
        devlog::check_progress();       // a save that is inconsistent at power-on (the checks only run on a change)
        npc_roles_selfcheck();          // the NPC stand-in table (sb_characters.h), for every player

#if defined(SB_DEV_SCENARIO) && defined(SBT_CORE_GAME)
        SB_WARN("scenario ", SB_DEV_SCENARIO, " ignored: SBT_CORE_GAME build");
        return false;
#elif defined(SB_DEV_SCENARIO)
        scenario s = scenario_from_name(SB_DEV_SCENARIO);

        if(s == scenario::NONE)
        {
            SB_CHECK(false, "scenario unknown ", SB_DEV_SCENARIO);
            return false;
        }

        start_scenario(s);

        if(s != scenario::AS_ADAM && s != scenario::AS_CHARLY)
        {
            set_player_character(scenario_player(s, boot_player()));
            SB_EV("dev player ", character_name(player_character()));

            if(s == scenario::KING_CAUGHT)
            {
                progress::dev_set_king_trophy(player_character());      // (the plaque names the boot player)
            }
        }

        return true;
#else
        return false;
#endif
    }

    bool open_menu(bool on_map)
    {
        SB_SCENE("devmenu");
        g_changed = false;

        // Our own screen: a dark backdrop behind the box (the scene behind has closed), put back afterwards.
        bn::optional<bn::color> old_backdrop = bn::bg_palettes::transparent_color();
        bn::bg_palettes::set_transparent_color(bn::color(4, 6, 14));
        bool faded = is_faded();
        bool leave = false;

        // One page per area (decision 0068). Every scenario is on Story, Games or Map spots (Tools has the tour).
        auto row = [](int i, name_text& name, value_text& value) {
            constexpr const char* NAMES[] = { "Story", "Games", "Map spots", "Saves", "Tools" };
            name = NAMES[i];

            if(i == 3)
            {
                value = progress_summary();
            }
            else if(i == 4 && g_settings.overlay)
            {
                value = "Overlay on";
            }
        };

        auto act = [&leave](int i, key k) {
            if(k != key::A)
            {
                return reaction::NONE;
            }

            switch(i)
            {
            case 0:
                leave = scenario_list_page("Story", STORY_LIST, int(sizeof(STORY_LIST) / sizeof(STORY_LIST[0])), -1);
                break;

            case 1:
                leave = games_page();
                break;

            case 2:
                leave = scenario_list_page("Map spots", MAP_LIST, int(sizeof(MAP_LIST) / sizeof(MAP_LIST[0])), -1);
                break;

            case 3:
                leave = saves_page();
                break;

            default:
                leave = tools_page();
                break;
            }

            return leave ? reaction::CLOSE : reaction::REDRAW;
        };

        // The first frame draws the menu; fade in after it if the scene before faded out.
        page_view* outer = g_view;
        g_view = nullptr;

        if(faded)
        {
            // Draw once while still black, then fade in over it.
            label opening;
            panel(0, 0, 30, 20);
            opening.set(0, 0, "Dev menu", text_color::DARK, align::CENTER);
            fade_in(8);
            opening.clear();
        }

        run_list("Dev menu", 5, 0, row, act, [on_map]() {
            return value_text(on_map ? "from the map" : "from the title");
        });

        fade_out(8);
        panel_clear();
        g_view = outer;
        bn::bg_palettes::set_transparent_color(old_backdrop);
        return g_changed;
    }

    bool map_overlay_enabled()
    {
        return g_settings.overlay;
    }

    bool verbose_log_enabled()
    {
        return g_settings.verbose;
    }

    void checklist_tick(int index)
    {
        if(index >= 0 && index < CHECKLIST_COUNT && ! ticked(index))
        {
            g_settings.ticks |= 1u << index;
            save_settings();
            SB_EV("dev checklist ", index, " on");
        }
    }
}

#endif
