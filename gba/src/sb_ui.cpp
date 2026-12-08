#include "sb_ui.h"

#include "bn_bg_tiles.h"
#include "bn_blending.h"
#include "bn_log.h"
#include "bn_keypad.h"
#include "bn_optional.h"
#include "bn_regular_bg_item.h"
#include "bn_regular_bg_map_cell_info.h"
#include "bn_regular_bg_map_item.h"
#include "bn_regular_bg_map_ptr.h"
#include "bn_regular_bg_ptr.h"
#include "bn_string.h"
#include "bn_vector.h"

#include "bn_bg_palette_items_box_palette.h"
#include "bn_music_items.h"
#include "bn_regular_bg_tiles_items_box_tiles.h"
#include "bn_sound_items.h"
#include "bn_sprite_palette_items_font_pal_dark.h"

#include "sb_audio.h"
#include "sb_controls.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_text.h"

namespace sb
{
    namespace
    {
        // award_ornament() just showed the banner (and its jingle): the next game_over() skips its jingle.
        bool g_banner_jingle_played = false;
        // bank_ornament(): the tier whose banner the next award_ornament() of that game shows.
        int g_banked_game = -1, g_banked_tier = 0;

        constexpr int columns = 32;
        constexpr int rows = 32;

        enum box_tile
        {
            T_EMPTY = 0, T_TL, T_TOP, T_TR, T_LEFT, T_FILL, T_RIGHT, T_BL, T_BOTTOM, T_BR, T_CREAM, T_HOLLY,
            T_SAVE, T_SAVE_ON_FILL = T_SAVE + 4
        };

        struct panel_map
        {
            alignas(int) bn::regular_bg_map_cell cells[columns * rows] = {};
            bn::regular_bg_map_item map_item;

            panel_map() :
                map_item(cells[0], bn::size(columns, rows))
            {
            }
        };

        // "{ Best: " and the game's record, in the widest form that fits in max_width pixels: the long form
        // ("Medium Clear 23.5s by Charly"), then without " by <name>", then the compact form ("Med Clear
        // 23.5s  Charly"). Empty if the game has no record yet.
        bn::string<48> best_line(int game_index, int max_width)
        {
            bn::string<40> record = best_record_text(game_index);
            bn::string<48> text;

            if(record.empty())
            {
                return text;
            }

            text = "{ Best: ";
            text.append(record);

            if(text_width(text) <= max_width)
            {
                return text;
            }

            // Without the name: cut at the last " by ".
            for(int i = record.size() - 4; i > 0; --i)
            {
                if(bn::string_view(record.data() + i, 4) == " by ")
                {
                    text = "{ Best: ";
                    text.append(bn::string_view(record.data(), i));
                    break;
                }
            }

            if(text_width(text) <= max_width)
            {
                return text;
            }

            text = "{ Best: ";
            text.append(best_record_text(game_index, true));
            return text;
        }

        panel_map g_map;
        bn::optional<bn::regular_bg_ptr> g_bg;
        bn::optional<bn::regular_bg_map_ptr> g_bg_map;

        // ---- The save icon (sb_ui.h): 2x2 cells of the layer, over empty cells or a box's fill.
        constexpr int layer_home_y = 48;        // where ui_init() puts the layer (map tile 0 at the top)
        constexpr int icon_frames = 120, icon_on_frames = 16, icon_blink_frames = 24;
        constexpr int icon_check_frames = 8;    // how often the place is checked again
        constexpr int icon_give_up_frames = 600;
        constexpr int icon_places[][2] = {      // the cell of its top-left corner
            { 28, 0 }, { 28, 2 }, { 26, 0 }, { 28, 4 }, { 26, 2 }, { 24, 0 }, { 27, 1 }, { 26, 1 }, { 25, 1 }, { 28, 7 },
        };
        constexpr int icon_min_x = 24 * 8;      // where the leftmost place starts
        int g_icon_timer = 0, g_icon_waited = 0;
        bool g_icon_low = false;                // save_icon_keep_low()
        int g_icon_x = -1, g_icon_y = 0;        // where it's drawn now (-1: it isn't)
        int g_icon_under = T_EMPTY;             // the tile it covers (the same in all 4 cells)

        // put_tile() and set_cell() are always inline: a box is hundreds of cells, all drawn in one frame.
        [[gnu::always_inline]] inline void put_tile(int x, int y, int tile)
        {
            bn::regular_bg_map_cell& cell = g_map.cells[g_map.map_item.cell_index(x, y)];
            bn::regular_bg_map_cell_info info(cell);
            info.set_tile_index(tile);
            info.set_palette_id(0);
            info.set_horizontal_flip(false);
            info.set_vertical_flip(false);
            cell = info.cell();
        }

        int tile_at(int x, int y)
        {
            return bn::regular_bg_map_cell_info(g_map.cells[g_map.map_item.cell_index(x, y)]).tile_index();
        }

        void remove_icon()
        {
            for(int i = 0; i < 4 && g_icon_x >= 0; ++i)
            {
                put_tile(g_icon_x + i % 2, g_icon_y + i / 2, g_icon_under);
            }

            g_icon_x = -1;
        }

        // The sprites the last frame showed in front of or at the UI layer's priority (every text label and most HUDs),
        // read from OAM, as a bit per place they touch. (A real GBA may misread OAM while it draws the screen, which
        // could only put the icon over a label. Emulators, the Miyoo's too, always read it right.)
        unsigned covered_places()
        {
            constexpr unsigned char widths[3][4] = { { 8, 16, 32, 64 }, { 16, 32, 32, 64 }, { 8, 8, 16, 32 } };
            constexpr unsigned char heights[3][4] = { { 8, 16, 32, 64 }, { 8, 8, 16, 32 }, { 16, 32, 32, 64 } };
            const volatile unsigned short* oam = reinterpret_cast<const volatile unsigned short*>(0x07000000);
            unsigned covered = 0;

            for(int i = 0; i < 128; ++i, oam += 4)
            {
                unsigned attr0 = oam[0];

                if((attr0 & 0x300) == 0x200 || (oam[2] & 0xC00))
                {
                    continue;       // hidden, or behind the layer
                }

                int top = attr0 & 0xFF;

                if(top >= 160)
                {
                    top -= 256;
                }

                if(top >= 72)
                {
                    continue;
                }

                unsigned attr1 = oam[1];
                int left = attr1 & 0x1FF;
                left = left >= 240 ? left - 512 : left;
                int shape = bn::min(int(attr0 >> 14), 2), size = attr1 >> 14;
                int scale = (attr0 & 0x300) == 0x300 ? 2 : 1;
                int right = left + widths[shape][size] * scale, bottom = top + heights[shape][size] * scale;

                if(right <= icon_min_x || bottom <= 0)
                {
                    continue;       // touches no place: most sprites end here
                }

                int place = 0;

                for(const auto& cell : icon_places)
                {
                    int x = cell[0] * 8, y = cell[1] * 8;

                    if(left < x + 16 && right > x && top < y + 16 && bottom > y)
                    {
                        covered |= 1u << place;
                    }

                    ++place;
                }
            }

            return covered;
        }

        void place_icon()
        {
            remove_icon();
            unsigned covered = covered_places();

            for(const auto& cell : icon_places)
            {
                int x = cell[0], y = cell[1];
                int under = tile_at(x, y);

                bool free = under == T_FILL || (under == T_EMPTY && (y >= 4 || ! g_icon_low));

                if(! (covered & 1) && free && tile_at(x + 1, y) == under &&
                   tile_at(x, y + 1) == under && tile_at(x + 1, y + 1) == under)
                {
                    g_icon_under = under;
                    g_icon_x = x;
                    g_icon_y = y;

                    for(int i = 0; i < 4; ++i)
                    {
                        put_tile(x + i % 2, y + i / 2, (under == T_FILL ? T_SAVE_ON_FILL : T_SAVE) + i);
                    }

                    return;
                }

                covered >>= 1;
            }
        }

        // Before a box opens or closes over the icon: it finds its place again.
        void remove_icon_from(int x, int y, int w, int h)
        {
            if(g_icon_x >= 0 && g_icon_x + 2 > x && g_icon_x < x + w && g_icon_y + 2 > y && g_icon_y < y + h)
            {
                remove_icon();
            }
        }

        // (After remove_icon_from().)
        [[gnu::always_inline]] inline void set_cell(int x, int y, int tile)
        {
            if(x < 0 || y < 0 || x >= columns || y >= rows)
            {
                return;
            }

            put_tile(x, y, tile);
        }

        void commit()
        {
            g_bg_map->reload_cells_ref();
        }

        void clear_rect(int x, int y, int w, int h)
        {
            remove_icon_from(x, y, w, h);

            for(int yy = y; yy < y + h; ++yy)
            {
                for(int xx = x; xx < x + w; ++xx)
                {
                    set_cell(xx, yy, T_EMPTY);
                }
            }

            commit();
        }

        // Screen position (Butano coordinates) of the middle of a text line that starts at a tile.
        int text_x(int tile_x)
        {
            return tile_x * 8 - 120;
        }

        int text_y(int tile_y)
        {
            return tile_y * 8 - 80 + 8;
        }

        bool confirm_pressed()
        {
            return bn::keypad::a_pressed();
        }
    }

    void ui_init()
    {
        if(g_bg)
        {
            return;
        }

        bn::bg_tiles::set_allow_offset(false);
        bn::regular_bg_item item(bn::regular_bg_tiles_items::box_tiles, bn::bg_palette_items::box_palette,
                                 g_map.map_item);
        // A 256x256 background at (8, 48) puts map tile (0, 0) at the top-left corner of the screen.
        g_bg = item.create_bg(8, layer_home_y);
        g_bg->set_priority(0);
        g_bg_map = g_bg->map();
        bn::bg_tiles::set_allow_offset(true);
    }

    void save_icon_show()
    {
        // (The blinking goes on where it is: a whole number of blinks more.)
        g_icon_timer = g_icon_timer % icon_blink_frames + icon_frames;
        g_icon_waited = 0;
    }

    void save_icon_keep_low(bool low)
    {
        g_icon_low = low;
    }

    void save_icon_frame()
    {
#ifdef SBT_CORE_SAVE_ICON
        // Test builds only: always on, its place checked every 8 frames.
        g_icon_timer = icon_frames - frame_count() % icon_check_frames;
        g_icon_waited = 0;
#endif

        if(g_icon_timer <= 0)
        {
            return;
        }

        int old_x = g_icon_x, old_y = g_icon_y;

        if(! g_bg || is_faded() || g_bg->y() != layer_home_y)
        {
            // Dark, or a box slides in: it waits.
            remove_icon();

            if(++g_icon_waited > icon_give_up_frames)
            {
                g_icon_timer = 0;
            }
        }
        else
        {
            --g_icon_timer;
            int t = icon_blink_frames - 1 - g_icon_timer % icon_blink_frames;     // 0.. in each blink

            if(t >= icon_on_frames || g_icon_timer == 0)
            {
                remove_icon();
            }
            else if(t % icon_check_frames == 0)
            {
                place_icon();
            }
        }

        if(g_bg && (g_icon_x != old_x || g_icon_y != old_y))
        {
            commit();
        }
    }

    void ui_release()
    {
        remove_icon();
        g_bg_map.reset();
        g_bg.reset();
    }

    void panel(int x, int y, int w, int h, bool holly)
    {
        ui_init();
        remove_icon_from(x, y, w, h);

        for(int yy = y; yy < y + h; ++yy)
        {
            for(int xx = x; xx < x + w; ++xx)
            {
                int tile = T_FILL;
                bool top = yy == y;
                bool bottom = yy == y + h - 1;
                bool left = xx == x;
                bool right = xx == x + w - 1;

                if(top)
                {
                    tile = left ? (holly ? T_HOLLY : T_TL) : right ? T_TR : T_TOP;
                }
                else if(bottom)
                {
                    tile = left ? T_BL : right ? T_BR : T_BOTTOM;
                }
                else if(left)
                {
                    tile = T_LEFT;
                }
                else if(right)
                {
                    tile = T_RIGHT;
                }

                set_cell(xx, yy, tile);
            }
        }

        commit();
    }

    void panel_clear()
    {
        if(g_bg)
        {
            clear_rect(0, 0, columns, rows);
        }
    }

    int menu(int x, int y, const bn::span<const bn::string_view>& items, int start, bool allow_cancel,
             menu_animation* animation, bool start_closes)
    {
        int count = items.size();
        int widest = 0;

        for(const bn::string_view& item : items)
        {
            widest = bn::max(widest, text_width(item));
        }

        int w = (widest + 7) / 8 + 4;
        int h = count * 2 + 2;

        // Keep the whole box on the 30x20 tile screen.
        x = bn::max(0, bn::min(x, 30 - w));
        y = bn::max(0, bn::min(y, 20 - h));
        panel(x, y, w, h);

        bn::vector<label, 8> labels;

        for(int i = 0; i < count && i < 8; ++i)
        {
            labels.emplace_back();
            labels.back().set(text_x(x + 2), text_y(y + 1 + i * 2), items[i]);
        }

        label cursor;
        int selected = start;
        int result = -1;
        bool done = false;

        while(! done)
        {
            cursor.set(text_x(x) + 8, text_y(y + 1 + selected * 2), ">", text_color::RED);

            if(animation)
            {
                animation->update();
            }

            update();

            if(bn::keypad::up_pressed())
            {
                selected = (selected + count - 1) % count;
                sfx(bn::sound_items::sfx_select);
            }
            else if(bn::keypad::down_pressed())
            {
                selected = (selected + 1) % count;
                sfx(bn::sound_items::sfx_select);
            }
            else if(confirm_pressed())
            {
                sfx(bn::sound_items::sfx_confirm);
                result = selected;
                done = true;
            }
            else if(allow_cancel && bn::keypad::b_pressed())
            {
                sfx(bn::sound_items::sfx_back);
                done = true;
            }
            else if(start_closes && bn::keypad::start_pressed())
            {
                sfx(bn::sound_items::sfx_back);
                result = MENU_START;
                done = true;
            }
        }

        clear_rect(x, y, w, h);
        return result;
    }

    void message(const bn::string_view& line1, const bn::string_view& line2, const bn::string_view& line3)
    {
        SB_LEAK_GUARD("message");      // dev ROM: the box gives back every sprite it made
        constexpr int x = 1, y = 13, w = 28, h = 7;
        panel(x, y, w, h);

        label l1, l2, l3, arrow;
        l1.set(text_x(x + 1) + 4, text_y(y + 1) - 2, line1);
        l2.set(text_x(x + 1) + 4, text_y(y + 3) - 4, line2);
        l3.set(text_x(x + 1) + 4, text_y(y + 5) - 6, line3);

        // Ignore the button press that opened this message.
        update();

        for(int t = 0; ; ++t)
        {
            if((t / 16) % 2 == 0)
            {
                arrow.set(text_x(x + w - 2), text_y(y + 5) - 4, "_", text_color::RED);
            }
            else
            {
                arrow.clear();
            }

            update();

            if(bn::keypad::a_pressed() || bn::keypad::b_pressed())
            {
                sfx(bn::sound_items::sfx_select);
                break;
            }
        }

        clear_rect(x, y, w, h);
    }

    namespace
    {
        // "Change level" in the pause menu (docs/decisions/0036-pause-change-level.md): shown once the game being
        // played has started a round from its level_menu() / mode_menu(); picked, it ends the round like "Quit to
        // map" and change_level_chosen() tells the game to open its chooser again.
        bool g_pause_change_level = false;
        bool g_change_level_chosen = false;

        // The instructions of the game being played (for "How to play" in the pause menu).
        bn::span<const bn::string_view> g_howto;
        int g_howto_game = -1;

        constexpr int HOWTO_VISIBLE = 6;        // lines shown at once
        constexpr int HOWTO_LINE_Y = -30;       // screen y of the first visible line
        constexpr int HOWTO_LINE_STEP = 13;

        // A scrolling block of instructions inside the box at tile (x, y, w). Lines starting with '#' are
        // headings (blue). Returns how far down it is scrolled.
        struct howto_text
        {
            bn::span<const bn::string_view> lines;
            int x;
            int top = 0;
            label shown[HOWTO_VISIBLE];
            label up_arrow, down_arrow;

            int max_top() const
            {
                return bn::max(0, lines.size() - HOWTO_VISIBLE);
            }

            bool at_bottom() const
            {
                return top >= max_top();
            }

            void draw()
            {
                for(int i = 0; i < HOWTO_VISIBLE; ++i)
                {
                    int index = top + i;

                    if(index < lines.size())
                    {
                        bn::string_view line = lines[index];
                        bool heading = ! line.empty() && line[0] == '#';

                        if(heading)
                        {
                            line.remove_prefix(1);
                        }

                        if(line.empty())
                        {
                            shown[i].clear();
                        }
                        else
                        {
                            shown[i].set(text_x(x + 1) + 4, HOWTO_LINE_Y + i * HOWTO_LINE_STEP, line,
                                         heading ? text_color::BLUE : text_color::DARK);
                        }
                    }
                    else
                    {
                        shown[i].clear();
                    }
                }
            }

            // Up/Down scroll (holding repeats). Returns true if it moved.
            bool update_scroll(int t)
            {
                int old = top;
                bool repeat = t % 6 == 0;

                if(bn::keypad::down_pressed() || (bn::keypad::down_held() && repeat))
                {
                    top = bn::min(top + 1, max_top());
                }
                else if(bn::keypad::up_pressed() || (bn::keypad::up_held() && repeat))
                {
                    top = bn::max(top - 1, 0);
                }

                if(old != top)
                {
                    sfx(bn::sound_items::sfx_select);
                    draw();
                }

                // Blinking arrows show that there is more above / below.
                bool blink = (t / 16) % 2 == 0;
                int ax = text_x(x) + 8 * 23;

                if(top > 0 && blink)
                {
                    up_arrow.set(ax, HOWTO_LINE_Y - 4, "^", text_color::RED);
                }
                else
                {
                    up_arrow.clear();
                }

                if(! at_bottom() && blink)
                {
                    down_arrow.set(ax, HOWTO_LINE_Y + (HOWTO_VISIBLE - 1) * HOWTO_LINE_STEP + 4, "_", text_color::RED);
                }
                else
                {
                    down_arrow.clear();
                }

                return old != top;
            }
        };
    }

    namespace
    {
        // The start screen's instructions with the next ornament goal in front (they also show under
        // "How to play" in the pause menu, so they live as long as the game).
        bn::vector<bn::string_view, 64> g_intro_lines;
        bn::string<40> g_intro_goal_heading;
        bn::string<40> g_intro_goal;

        // (Re)writes the goal lines from the ornament earned so far. Also called each time "How to play" opens
        // from the pause menu, so the goal is right after an ornament was earned and "Play again" was picked.
        void set_intro_goal(int game_index)
        {
            int tier = progress::earned_tier(game_index);

            if(tier >= progress::TIER_GOLD)
            {
                g_intro_goal_heading = "#All gold!";
                g_intro_goal = "Play for fun!";
            }
            else
            {
                g_intro_goal_heading = "#Next ornament: ";
                g_intro_goal_heading.append(progress::tier_name(tier + 1));
                g_intro_goal = progress::goal_text(game_index, tier + 1);
            }

            if(g_intro_lines.size() >= 2)
            {
                // (a string_view keeps the old length: point the lines at the new text again)
                g_intro_lines[0] = g_intro_goal_heading;
                g_intro_lines[1] = g_intro_goal;
            }
        }

        bn::span<const bn::string_view> howto_with_goal(int game_index, const bn::span<const bn::string_view>& howto)
        {
            g_intro_lines.clear();
            set_intro_goal(game_index);
            g_intro_lines.push_back(g_intro_goal_heading);
            g_intro_lines.push_back(g_intro_goal);
            g_intro_lines.push_back("");

            for(const bn::string_view& line : howto)
            {
                if(! g_intro_lines.full())
                {
                    g_intro_lines.push_back(line);
                }
            }

            return bn::span<const bn::string_view>(g_intro_lines.data(), g_intro_lines.size());
        }
    }

    bool game_intro(int game_index, const bn::span<const bn::string_view>& game_howto)
    {
        SB_SCENE(devlog::game_scene_name(game_index));    // dev ROM (the map names it first when it starts a game)
        SB_LEAK_GUARD("game_intro");
        bn::span<const bn::string_view> howto = howto_with_goal(game_index, game_howto);
        g_howto = howto;
        g_howto_game = game_index;
        reset_pause_change_level();     // a new run of a game: no "Change level" until its chooser starts a round

        const game_info& info = game(game_index);
        constexpr int x = 2, y = 1, w = 26, h = 18;
        panel(x, y, w, h);

        if(is_faded())
        {
            fade_in();
        }

        label title, best, start;
        title.set(0, text_y(y + 1), info.title, text_color::BLUE, align::CENTER);

        bn::string<48> best_text = best_line(game_index, (w - 2) * 8);     // (inside the box's border)
        bool has_record = ! best_text.empty();

        if(! has_record)
        {
            best_text.append(info.place);
        }

        best.set(0, text_y(y + 3) - 6, best_text, has_record ? text_color::RED : text_color::GREEN, align::CENTER);

        howto_text text;
        text.lines = howto;
        text.x = x;
        text.draw();

        // The very first time, read it all: A only works once you have scrolled to the bottom (once is
        // enough: scrolling back up to reread something keeps it unlocked).
        bool must_read = ! howto_seen(game_index);
        bool can_start = ! must_read;
        update();
        bool result = false;

        for(int t = 0; ; ++t)
        {
            text.update_scroll(t);
            can_start = can_start || text.at_bottom();

            if(t % 40 == 0)
            {
                start.set(0, text_y(y + 16) - 2, can_start ? "A: Start    B: Map" : "_ Scroll down to read  B: Map",
                          text_color::DARK, align::CENTER);
            }
            else if(t % 40 == 30 && can_start)
            {
                start.clear();
            }

            update();

            if(can_start && (bn::keypad::a_pressed() || bn::keypad::start_pressed()))
            {
                sfx(bn::sound_items::sfx_confirm);

                if(must_read)
                {
                    set_howto_seen(game_index);
                }

                result = true;
                break;
            }

            if(bn::keypad::b_pressed())
            {
                sfx(bn::sound_items::sfx_back);
                break;
            }
        }

        clear_rect(x, y, w, h);
        return result;
    }

    // "How to play" from the pause menu: the game's controls pages if it has them, otherwise the same
    // instructions as on the start screen, scrollable, B or A to close. Returns true to go straight back to
    // the game (A on the last controls page).
    bool show_howto()
    {
        int pages = show_controls_pages();

        if(pages >= 0)
        {
            return pages == 1;      // the game has picture pages (sb_controls.h)
        }

        if(g_howto.empty())
        {
            return false;
        }

        if(g_howto_game >= 0 && g_howto.data() == g_intro_lines.data())
        {
            set_intro_goal(g_howto_game);
        }

        constexpr int x = 2, y = 1, w = 26, h = 18;
        panel(x, y, w, h);
        label title, hint;
        title.set(0, text_y(y + 1), "How to play", text_color::BLUE, align::CENTER);
        hint.set(0, text_y(y + 16) - 2, "^_ Scroll    B: Back", text_color::DARK, align::CENTER);

        howto_text text;
        text.lines = g_howto;
        text.x = x;
        text.draw();
        update();

        for(int t = 0; ; ++t)
        {
            text.update_scroll(t);
            update();

            if(bn::keypad::b_pressed() || bn::keypad::a_pressed() || bn::keypad::start_pressed())
            {
                sfx(bn::sound_items::sfx_back);
                break;
            }
        }

        clear_rect(x, y, w, h);
        return false;
    }

    void resume_countdown()
    {
        constexpr int x = 13, y = 8, w = 4, h = 3;
        constexpr bn::string_view numbers[] = { "3", "2", "1" };
        panel(x, y, w, h);
        label number;

        for(const bn::string_view& text : numbers)
        {
            number.set(0, text_y(y) + 4, text, text_color::BLUE, align::CENTER);    // (the colour of "Paused": it fits)
            sfx(bn::sound_items::sfx_countdown);

            for(int frame = 0; frame < 30; ++frame)
            {
                update();
            }
        }

        number.clear();
        clear_rect(x, y, w, h);
        update();
    }

    bool game_pause(bool count)
    {
        SB_LEAK_GUARD("game_pause");
        clear_notice();
        sfx(bn::sound_items::sfx_select);

        while(true)
        {
            constexpr int x = 9, y = 3, w = 12, h = 3;
            panel(x, y, w, h);
            label title;
            title.set(0, text_y(y) + 4, "Paused", text_color::BLUE, align::CENTER);

            // With a level chooser: Continue / Change level / How to play / Quit to map. Without: no Change level
            // (the choices after it move up one, so `choice` is counted as if it were there).
            constexpr bn::string_view all_items[] = { "Continue", "Change level", "How to play", "Quit to map" };
            constexpr bn::string_view short_items[] = { "Continue", "How to play", "Quit to map" };
            bool with_change = g_pause_change_level;
            int choice = with_change ? menu(8, 7, all_items, 0, true, nullptr, true) :
                                       menu(8, 7, short_items, 0, true, nullptr, true);
            title.clear();
            clear_rect(x, y, w, h);

            if(! with_change && choice >= 1)
            {
                ++choice;
            }

            if(choice == 1)
            {
                // Change level: the round ends as if quit; the game sees change_level_chosen() and opens its chooser.
                g_change_level_chosen = true;
                update();
                return true;
            }

            if(choice == 2)
            {
                if(! show_howto())
                {
                    continue;
                }

                choice = 0;         // A on the last page: back to the game
            }

            update();

            if(choice != 3 && count)
            {
                resume_countdown();
            }

            return choice == 3;
        }
    }

    bool change_level_chosen()
    {
        bool chosen = g_change_level_chosen;
        g_change_level_chosen = false;
        return chosen;
    }

    void reset_pause_change_level()
    {
        g_pause_change_level = false;
        g_change_level_chosen = false;
        g_banked_game = -1;         // (a game starts or ends)
    }

    bool game_over(int game_index, int score, bool record, const bn::string_view& detail)
    {
        SB_LEAK_GUARD("game_over");
        if(! g_banner_jingle_played)
        {
            play_jingle(record ? bn::music_items::jingle_record : bn::music_items::jingle_over);
        }

        g_banner_jingle_played = false;

        constexpr int x = 3, y = 1, w = 24, h = 12;
        panel(x, y, w, h);

        label title, detail_label, score_label, best_label, record_label;
        title.set(0, text_y(y + 1), "Game Over", text_color::BLUE, align::CENTER);

        if(! detail.empty())
        {
            detail_label.set(0, text_y(y + 3), detail, text_color::DARK, align::CENTER);
        }

        bn::string<32> score_text("Score: ");
        score_text.append(to_text(score));
        score_label.set(0, text_y(y + 5), score_text, text_color::DARK, align::CENTER);

        bn::string<48> best_text = best_line(game_index, (w - 2) * 8);     // (inside the box's border)

        if(best_text.empty())
        {
            best_text = "No record yet";
        }

        best_label.set(0, text_y(y + 7), best_text, text_color::RED, align::CENTER);

        // Let the result sink in before the menu appears (and swallow buttons mashed during play).
        for(int t = 0; t < 50; ++t)
        {
            if(record && t % 20 == 0)
            {
                record_label.set(0, text_y(y + 9), "{ NEW RECORD! {", text_color::YELLOW, align::CENTER);
            }

            update();
        }

        if(record)
        {
            sfx(bn::sound_items::sfx_record);
        }

        constexpr bn::string_view items[] = { "Play again", "Back to map" };
        int choice = 0;

        while(true)
        {
            choice = menu(8, 13, items, 0, true);

            if(choice >= 0)
            {
                break;
            }

            choice = 1;
            break;
        }

        clear_rect(x, y, w, h);
        return choice == 0;
    }

    // ------------------------------------------------------------------------------------------ ornaments

    void faded_label::set(int x, int y, const bn::string_view& text, align alignment)
    {
        _sprites.clear();

        bn::sprite_text_generator& generator = text_generator();
        generator.set_palette_item(bn::sprite_palette_items::font_pal_dark);
        generator.set_bg_priority(0);

        if(alignment == align::CENTER)
        {
            generator.set_center_alignment();
        }
        else if(alignment == align::RIGHT)
        {
            generator.set_right_alignment();
        }

        generator.generate(x, y, text, _sprites);
        generator.set_left_alignment();

        for(bn::sprite_ptr& sprite : _sprites)
        {
            sprite.set_blending_enabled(true);
        }

        bn::blending::set_transparency_alpha(bn::fixed(0.35));
    }

    bn::string<48> next_ornament_text(int game_index)
    {
        int tier = progress::earned_tier(game_index);

        if(tier >= progress::TIER_GOLD)
        {
            return bn::string<48>("All gold! Play for fun!");
        }

        bn::string<48> text(progress::tier_name(tier + 1));
        text.append(" ornament: ");
        text.append(progress::goal_text(game_index, tier + 1));
        return text;
    }

    namespace
    {
        constexpr const char* LEVEL_NAMES[3] = { "Easy", "Medium", "Hard" };

        int highest_open_level(int game_index)
        {
            int level = 0;

            while(level < 2 && progress::level_unlocked(game_index, level + 1))
            {
                ++level;
            }

            return level;
        }

        // The box under a level menu with the next ornament goal.
    }

    void goal_box::show(int game_index)
    {
        panel(X, Y, W, H);
        _shown = true;
        int tier = progress::earned_tier(game_index);

        if(tier >= progress::TIER_GOLD)
        {
            _line1.set(0, text_y(Y + 1) - 2, "{ All gold! {", text_color::RED, align::CENTER);
            _line2.set(0, text_y(Y + 3) - 4, "Play for fun!", text_color::DARK, align::CENTER);
            return;
        }

        bn::string<40> heading("{ Next ornament: ");
        heading.append(progress::tier_name(tier + 1));
        heading.append(" {");
        _line1.set(0, text_y(Y + 1) - 2, heading, text_color::RED, align::CENTER);
        _line2.set(0, text_y(Y + 3) - 4, progress::goal_text(game_index, tier + 1), text_color::DARK,
                   align::CENTER);
    }

    void goal_box::show_text(const bn::string_view& line1, const bn::string_view& line2)
    {
        panel(X, Y, W, H);
        _shown = true;
        _line1.set(0, text_y(Y + 1) - 2, line1, text_color::RED, align::CENTER);
        _line2.set(0, text_y(Y + 3) - 4, line2, text_color::DARK, align::CENTER);
    }

    void goal_box::hide()
    {
        _line1.clear();
        _line2.clear();

        if(_shown)
        {
            _shown = false;
            clear_rect(X, Y, W, H);
        }
    }

    namespace
    {
        // Where a level menu's cursor starts: the game's remembered `level`, moved to the highest open level the
        // first time and whenever the earned tier changed since the menu last saw it, never on a locked level.
        int start_level(int game_index, int level)
        {
            // The earned tier the menu last saw, per game.
            static int seen_tier[GAME_COUNT] = { -1, -1, -1, -1, -1, -1, -1 };
            static_assert(GAME_COUNT == 7, "seen_tier needs one -1 per game");

            int highest = highest_open_level(game_index);
            int tier = progress::earned_tier(game_index);

            if(seen_tier[game_index] != tier)
            {
                seen_tier[game_index] = tier;
                level = highest;
            }

            return bn::max(0, bn::min(level, highest));
        }

        // "Get the Silver ornament / to unlock Hard: / <goal>", for A on a locked level.
        void explain_locked_level(int game_index, int level)
        {
            bn::string<40> line1("Get the ");
            line1.append(progress::tier_name(level));
            line1.append(" ornament");
            bn::string<40> line2("to unlock ");
            line2.append(LEVEL_NAMES[level]);
            line2.append(":");
            message(line1, line2, progress::goal_text(game_index, level));
        }
    }

    bool level_menu(int game_index, int& level, int x, int y)
    {
        SB_LEAK_GUARD("level_menu");
        level = start_level(game_index, level);

        constexpr bn::string_view locked_suffix = "  locked";
        bool locked[3];
        int widest = 0;

        for(int i = 0; i < 3; ++i)
        {
            locked[i] = ! progress::level_unlocked(game_index, i);
            int width = text_width(LEVEL_NAMES[i]) + (locked[i] ? text_width(locked_suffix) : 0);
            widest = bn::max(widest, width);
        }

        int w = (widest + 7) / 8 + 4;
        int h = 3 * 2 + 2;
        x = bn::max(0, bn::min(x, 30 - w));
        y = bn::max(0, bn::min(y, 20 - h));
        bn::fixed old_alpha = bn::blending::transparency_alpha();

        panel(x, y, w, h);
        label names[3];
        faded_label faded[3];

        for(int i = 0; i < 3; ++i)
        {
            if(locked[i])
            {
                bn::string<24> text(LEVEL_NAMES[i]);
                text.append(locked_suffix);
                faded[i].set(text_x(x + 2), text_y(y + 1 + i * 2), text);
            }
            else
            {
                names[i].set(text_x(x + 2), text_y(y + 1 + i * 2), LEVEL_NAMES[i]);
            }
        }

        goal_box goal;
        goal.show(game_index);
        label cursor;
        int selected = level;
        bool result = false;

        while(true)
        {
            cursor.set(text_x(x) + 8, text_y(y + 1 + selected * 2), ">", text_color::RED);
            update();

            if(bn::keypad::up_pressed())
            {
                selected = (selected + 2) % 3;
                sfx(bn::sound_items::sfx_select);
            }
            else if(bn::keypad::down_pressed())
            {
                selected = (selected + 1) % 3;
                sfx(bn::sound_items::sfx_select);
            }
            else if(confirm_pressed())
            {
                if(locked[selected])
                {
                    // Explain what opens it (the tier before it: Bronze opens Medium, Silver opens Hard).
                    sfx(bn::sound_items::sfx_bump);
                    goal.hide();
                    explain_locked_level(game_index, selected);
                    goal.show(game_index);
                    continue;
                }

                sfx(bn::sound_items::sfx_confirm);
                level = selected;
                SB_DEV_ONLY(devlog::check_level_open(game_index, level);)     // dev ROM: never a locked one
                result = true;
                break;
            }
            else if(bn::keypad::b_pressed())
            {
                sfx(bn::sound_items::sfx_back);
                break;
            }
        }

        goal.hide();
        clear_rect(x, y, w, h);
        bn::blending::set_transparency_alpha(old_alpha);
        g_pause_change_level = g_pause_change_level || result;     // the pause menu gets "Change level"
        return result;
    }

    namespace
    {
        // One row of mode_menu()'s list: a mode's header ("Battle Royale"), one of its levels, or "Play" for a mode
        // without levels.
        struct mode_row
        {
            enum kind_type : int8_t { HEADER, LEVEL, PLAY } kind;
            int8_t mode;
            int8_t level;       // LEVEL: 0..2
        };

        constexpr int MODE_ROW_STEP = 12;       // px between the list's rows
        constexpr int MODE_ROW_TOP = 13;        // the first row's middle, px below the box's top
        constexpr int MODE_ROW_BOTTOM = 12;     // the last row's middle, px above the box's bottom
        constexpr int MODE_HEADER_X = 8;        // px from the box's left: a header
        constexpr int MODE_CURSOR_X = 12;       // ... the cursor
        constexpr int MODE_ENTRY_X = 22;        // ... an entry (a level, "Play")
        constexpr int MODE_MAX_ROWS = 32;
        constexpr int MODE_MAX_VISIBLE = 8;
        constexpr int MODE_TOP_LIMIT = 3;       // the box may grow up to this tile row (or the caller's, if higher)
    }

    bool mode_menu(int game_index, bn::span<const game_mode> modes, int& mode, int& level, int x, int y)
    {
        SB_LEAK_GUARD("mode_menu");
        BN_ASSERT(! modes.empty(), "mode_menu: no modes");
        constexpr bn::string_view locked_suffix = "  locked";
        constexpr bn::string_view play_text = "Play";

        // The list: each mode's header, then its levels (or "Play"), and the width they need.
        bn::vector<mode_row, MODE_MAX_ROWS> rows;
        int widest = 0;

        for(int m = 0; m < modes.size(); ++m)
        {
            const game_mode& gm = modes[m];
            BN_ASSERT(rows.size() + 4 <= MODE_MAX_ROWS, "mode_menu: too many modes");
            rows.push_back({ mode_row::HEADER, int8_t(m), 0 });
            widest = bn::max(widest, MODE_HEADER_X + text_width(gm.name));

            if(gm.levels == mode_levels::NONE)
            {
                rows.push_back({ mode_row::PLAY, int8_t(m), 0 });
                widest = bn::max(widest, MODE_ENTRY_X + text_width(play_text));
            }
            else
            {
                for(int i = 0; i < 3; ++i)
                {
                    bool locked = gm.levels == mode_levels::LOCKED && ! progress::level_unlocked(game_index, i);
                    rows.push_back({ mode_row::LEVEL, int8_t(m), int8_t(i) });
                    widest = bn::max(widest, MODE_ENTRY_X + text_width(LEVEL_NAMES[i]) +
                                             (locked ? text_width(locked_suffix) : 0));
                }
            }
        }

        auto locked_row = [&](const mode_row& r) {
            return r.kind == mode_row::LEVEL && modes[r.mode].levels == mode_levels::LOCKED &&
                   ! progress::level_unlocked(game_index, r.level);
        };

        // The box: from the caller's tile row (or higher, up to MODE_TOP_LIMIT, if the list needs it) down to the
        // goal box at most. A list too long for that scrolls, with arrows at the right.
        int total = rows.size();
        int top_limit = bn::min(y, MODE_TOP_LIMIT);
        int max_h = goal_box::Y - top_limit;
        int max_visible = bn::min(MODE_MAX_VISIBLE,
                                  (max_h * 8 - MODE_ROW_TOP - MODE_ROW_BOTTOM) / MODE_ROW_STEP + 1);
        int visible = bn::min(total, max_visible);
        bool scrolls = visible < total;
        int h = (MODE_ROW_TOP + (visible - 1) * MODE_ROW_STEP + MODE_ROW_BOTTOM + 7) / 8;
        int w = (widest + 8 + (scrolls ? 8 : 0) + 7) / 8;
        x = bn::max(0, bn::min(x, 30 - w));
        y = bn::max(top_limit, bn::min(y, goal_box::Y - h));
        bn::fixed old_alpha = bn::blending::transparency_alpha();
        int left = text_x(x);
        int top = y * 8 - 80;

        auto row_y = [&](int visible_index) {
            return top + MODE_ROW_TOP + visible_index * MODE_ROW_STEP;
        };

        // Where the cursor starts: the remembered mode and level (a LOCKED mode's never on a locked level, and on
        // the highest open one the first time and whenever a new one has opened, as in level_menu()).
        int start_mode = bn::max(0, bn::min(mode, modes.size() - 1));
        int open_level = start_level(game_index, level);
        int cursor = 0;

        for(int r = 0; r < total; ++r)
        {
            const mode_row& row = rows[r];

            if(row.mode != start_mode || row.kind == mode_row::HEADER)
            {
                continue;
            }

            if(row.kind == mode_row::PLAY ||
               row.level == (modes[start_mode].levels == mode_levels::LOCKED ? open_level :
                             bn::max(0, bn::min(level, 2))))
            {
                cursor = r;
                break;
            }
        }

        panel(x, y, w, h);
        label names[MODE_MAX_VISIBLE];
        faded_label faded[MODE_MAX_VISIBLE];
        label up_arrow, down_arrow, cursor_label;
        goal_box goal;
        int first = 0;              // the first visible row
        int drawn_first = -1;
        int goal_mode = -1;         // the mode the goal box describes

        // Keeps the cursor on screen, with its mode's header too when it's the first entry.
        auto scroll_to_cursor = [&]() {
            if(cursor - 1 >= 0 && rows[cursor - 1].kind == mode_row::HEADER && cursor - 1 < first)
            {
                first = cursor - 1;
            }
            else if(cursor < first)
            {
                first = cursor;
            }
            else if(cursor >= first + visible)
            {
                first = cursor - visible + 1;
            }

            first = bn::max(0, bn::min(first, total - visible));
        };

        auto draw_rows = [&]() {
            for(int i = 0; i < visible; ++i)
            {
                const mode_row& row = rows[first + i];
                names[i].clear();
                faded[i].clear();

                if(row.kind == mode_row::HEADER)
                {
                    names[i].set(left + MODE_HEADER_X, row_y(i), modes[row.mode].name, text_color::BLUE);
                }
                else if(row.kind == mode_row::PLAY)
                {
                    names[i].set(left + MODE_ENTRY_X, row_y(i), play_text);
                }
                else if(locked_row(row))
                {
                    bn::string<24> text(LEVEL_NAMES[row.level]);
                    text.append(locked_suffix);
                    faded[i].set(left + MODE_ENTRY_X, row_y(i), text);
                }
                else
                {
                    names[i].set(left + MODE_ENTRY_X, row_y(i), LEVEL_NAMES[row.level]);
                }
            }

            int arrow_x = left + w * 8 - 6;

            if(first > 0)
            {
                up_arrow.set(arrow_x, row_y(0), "^", text_color::RED, align::RIGHT);
            }
            else
            {
                up_arrow.clear();
            }

            if(first + visible < total)
            {
                down_arrow.set(arrow_x, row_y(visible - 1), "_", text_color::RED, align::RIGHT);
            }
            else
            {
                down_arrow.clear();
            }

            drawn_first = first;
        };

        // The box below follows the highlighted entry's mode: the next ornament for the LOCKED mode, the mode's
        // note for the others.
        auto draw_goal = [&]() {
            int m = rows[cursor].mode;

            if(m == goal_mode)
            {
                return;
            }

            goal_mode = m;
            goal.hide();

            if(modes[m].levels == mode_levels::LOCKED)
            {
                goal.show(game_index);
            }
            else
            {
                goal.show_text(modes[m].name, modes[m].note ? modes[m].note : "Just for fun: no ornaments");
            }
        };

        auto highlight = [&]() {
            scroll_to_cursor();

            if(first != drawn_first)
            {
                draw_rows();
            }

            cursor_label.set(left + MODE_CURSOR_X, row_y(cursor - first), ">", text_color::RED);
            draw_goal();
            SB_EV("menu ", game_index, " ", rows[cursor].mode, " ",
                  rows[cursor].kind == mode_row::PLAY ? -1 : int(rows[cursor].level), locked_row(rows[cursor]) ?
                  " locked" : "");
        };

        // The next / previous entry (headers are skipped), wrapping around.
        auto step = [&](int direction) {
            do
            {
                cursor = (cursor + direction + total) % total;
            }
            while(rows[cursor].kind == mode_row::HEADER);
        };

        highlight();
        bool result = false;

        while(true)
        {
            update();

            if(bn::keypad::up_pressed() || bn::keypad::down_pressed())
            {
                step(bn::keypad::up_pressed() ? -1 : 1);
                sfx(bn::sound_items::sfx_select);
                highlight();
            }
            else if(confirm_pressed())
            {
                const mode_row& row = rows[cursor];
                const game_mode& m = modes[row.mode];

                if(locked_row(row))
                {
                    // Explain what opens it (the tier before it: Bronze opens Medium, Silver opens Hard).
                    sfx(bn::sound_items::sfx_bump);
                    goal.hide();
                    explain_locked_level(game_index, row.level);
                    panel(x, y, w, h);      // the message's box can reach the list's bottom edge: draw it again
                    goal_mode = -1;
                    draw_goal();
                    continue;
                }

                sfx(bn::sound_items::sfx_confirm);
                mode = row.mode;

                if(row.kind == mode_row::LEVEL)
                {
                    level = row.level;
                }

                if(m.levels == mode_levels::LOCKED)
                {
                    SB_DEV_ONLY(devlog::check_level_open(game_index, level);)     // dev ROM: never a locked one
                }

                // The pause menu's How to play ends on this mode's card (sb_controls.h: a mode without the ornament
                // locks says "Just for fun: high score only" with its best).
                set_card_mode(game_index, m.name, m.levels == mode_levels::LOCKED);
                SB_EV("mode ", game_index, " ", mode, " ", m.levels == mode_levels::NONE ? -1 : level);
                result = true;
                break;
            }
            else if(bn::keypad::b_pressed())
            {
                sfx(bn::sound_items::sfx_back);
                break;
            }
        }

        goal.hide();
        clear_rect(x, y, w, h);
        bn::blending::set_transparency_alpha(old_alpha);
        g_pause_change_level = g_pause_change_level || result;     // the pause menu gets "Change level"
        return result;
    }

    void ornament_banner(int game_index, int tier)
    {
        SB_LEAK_GUARD("ornament_banner");
        if(tier < progress::TIER_BRONZE || tier > progress::TIER_GOLD)
        {
            return;
        }

        ui_init();
        constexpr int x = 3, y = 3, w = 24, h = 13;
        constexpr int home_y = layer_home_y;
        // The layer wraps every 256 px: -120 keeps the box above the screen (all but its last 8 px) without
        // its top wrapping round into the bottom of the screen.
        constexpr int start_offset = -120;
        panel(x, y, w, h);
        g_bg->set_y(home_y + start_offset);

        play_jingle(bn::music_items::jingle_record);

        // Slide down from above the screen, overshoot a little and settle.
        constexpr int slide_frames = 18;

        for(int f = 1; f <= slide_frames; ++f)
        {
            int left = slide_frames - f;
            g_bg->set_y(home_y + start_offset * left * left / (slide_frames * slide_frames));
            update();
        }

        constexpr int bounce[] = { 6, 9, 7, 3, 0, -2, -1, 0 };

        for(int offset : bounce)
        {
            g_bg->set_y(home_y + offset);
            update();
        }

        sfx(bn::sound_items::sfx_record);

        static constexpr const char* titles[3] = { "BRONZE ORNAMENT!", "SILVER ORNAMENT!", "GOLD ORNAMENT!" };
        label title, game_name, goal, collect, next, prompt;
        label sparkles[4];
        constexpr int sparkle_x[4] = { -84, 82, -72, 70 };
        constexpr int sparkle_row[4] = { 0, 0, 2, 2 };     // rows below the title

        game_name.set(0, text_y(y + 3) - 2, game(game_index).title, text_color::BLUE, align::CENTER);

        bn::string<40> goal_line("{ ");
        goal_line.append(progress::goal_text(game_index, tier));
        goal_line.append(" {");
        goal.set(0, text_y(y + 5) - 2, goal_line, text_color::DARK, align::CENTER);
        collect.set(0, text_y(y + 7) - 2, "Collect it at the big tree!", text_color::DARK, align::CENTER);

        bn::string<48> next_line;

        if(tier >= progress::TIER_GOLD)
        {
            if(const char* mode = progress::gold_opens(game_index))
            {
                next_line = mode;
                next_line.append(" is now open!");
            }
            else
            {
                next_line = "Top tier! It sparkles!";
            }
        }
        else if(progress::goal_by_score(game_index))
        {
            next_line = "Next: ";
            next_line.append(progress::tier_name(tier + 1));
            next_line.append(" - ");
            next_line.append(progress::goal_text(game_index, tier + 1));
        }
        else
        {
            next_line = LEVEL_NAMES[tier];
            next_line.append(" is now open!");
        }

        next.set(0, text_y(y + 9) - 2, next_line, text_color::BLUE, align::CENTER);

        for(int i = 0; i < 4; ++i)
        {
            sparkles[i].set(sparkle_x[i], text_y(y + 1 + sparkle_row[i]) - 2, "{", text_color::YELLOW, align::CENTER);
        }

        // Flash the title, twinkle the stars, then wait for A.
        constexpr int min_frames = 60;
        update();

        for(int t = 0; ; ++t)
        {
            if(t % 8 == 0)
            {
                title.set(0, text_y(y + 1) - 2, titles[tier - 1],
                          (t / 8) % 2 == 0 ? text_color::YELLOW : text_color::RED, align::CENTER);
            }

            for(int i = 0; i < 4; ++i)
            {
                sparkles[i].set_visible(((t / 6) + i) % 4 < 2);
            }

            if(t == 24 || t == 40)
            {
                sfx(bn::sound_items::sfx_point);
            }

            if(t >= min_frames)
            {
                if(t % 40 == 0)
                {
                    prompt.set(0, text_y(y + 11) - 2, "A: Continue", text_color::DARK, align::CENTER);
                }
                else if(t % 40 == 30)
                {
                    prompt.clear();
                }
            }

            update();

            if(t >= min_frames && (bn::keypad::a_pressed() || bn::keypad::b_pressed() ||
                                   bn::keypad::start_pressed()))
            {
                sfx(bn::sound_items::sfx_confirm);
                break;
            }
        }

        title.clear();
        game_name.clear();
        goal.clear();
        collect.clear();
        next.clear();
        prompt.clear();

        for(label& sparkle : sparkles)
        {
            sparkle.clear();
        }

        // Slide back up.
        for(int f = 1; f <= 8; ++f)
        {
            g_bg->set_y(home_y + start_offset * f * f / 64);
            update();
        }

        clear_rect(x, y, w, h);
        g_bg->set_y(home_y);
        // Swallow the button that closed it, so it doesn't also pick a menu entry.
        update();
    }

    void bank_ornament(int game_index, int level, int value)
    {
        if(int tier = progress::report_result(game_index, level, value); tier > 0)
        {
            g_banked_game = game_index;
            g_banked_tier = tier;
        }
    }

    int award_ornament(int game_index, int level, int value)
    {
        int tier = progress::report_result(game_index, level, value);
        g_banner_jingle_played = false;     // (only flappy calls game_over() right after this)

        if(g_banked_game == game_index)
        {
            tier = bn::max(tier, g_banked_tier);
            g_banked_game = -1;
        }

        BN_LOG("ORNAMENT game ", game_index, " level ", level, " value ", value, " -> new tier ", tier,
               " (earned ", progress::earned_tier(game_index), ")");

        if(tier > 0)
        {
            ornament_banner(game_index, tier);
            g_banner_jingle_played = true;
        }

        return tier;
    }
}
