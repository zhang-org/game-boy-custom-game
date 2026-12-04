#include "sb_ornament_screen.h"

#include "bn_bg_palette_ptr.h"
#include "bn_keypad.h"
#include "bn_math.h"
#include "bn_optional.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_double_size_mode.h"
#include "bn_sprite_ptr.h"
#include "bn_string.h"
#include "bn_vector.h"

#include "bn_regular_bg_items_ornament_tree.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_ornament_corner.h"
#include "bn_sprite_items_ornament_marks.h"
#include "bn_sprite_items_world_ornaments.h"
#include "bn_sprite_palette_items_ornament_gold_text.h"

#include "sb_audio.h"
#include "sb_core.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_snow.h"
#include "sb_text.h"
#include "sb_ui.h"

namespace sb
{
    namespace
    {
        // Ornament centres on screen (screen pixels), in game_id order; the star is selectable as slot 7.
        // Must match SLOTS / STAR in tools/art/make_ornament_screen.py.
        constexpr int SLOT_COUNT = GAME_COUNT + 1;
        constexpr int STAR_SLOT = GAME_COUNT;
        constexpr int SLOT_X[SLOT_COUNT] = { 45, 75, 27, 60, 93, 41, 79, 60 };
        constexpr int SLOT_Y[SLOT_COUNT] = { 65, 65, 98, 98, 98, 129, 129, 15 };
        // Rows for Up / Down (the star is a row of its own above the top one).
        constexpr int SLOT_ROW[SLOT_COUNT] = { 1, 1, 2, 2, 2, 3, 3, 0 };
        constexpr int ROW_COUNT = 4;

        // world_ornaments frames (tools/art/make_world_sprites.py) and ornament_marks frames.
        constexpr int FRAME_STAR = 21, FRAME_GOLDEN_STAR = 22, FRAME_SPARKLE = 23;
        constexpr int MARK_EMPTY = 0, MARK_EMPTY_STAR = 1;

        // The info panel (tile units) and its text column (Butano x of the panel's middle).
        constexpr int PANEL_X = 15, PANEL_W = 15;
        constexpr int TEXT_X = (PANEL_X * 8 + PANEL_W * 4) - 120;
        constexpr int TEXT_MAX_W = PANEL_W * 8 - 20;

        // Sprite sort layers: few shared (bg priority, z) pairs. Text is at (0, 0).
        constexpr int SPRITE_PRIORITY = 1;
        constexpr int Z_ORNAMENT = 2, Z_CURSOR = 1, Z_SPARKLE = 0;

        // Tree lights: palette entries 1..4 of the picture (see make_ornament_screen.py).
        constexpr int LIGHTS_FIRST = 1, LIGHTS_COUNT = 4;

        int sx(int screen_x)
        {
            return screen_x - 120;
        }

        int sy(int screen_y)
        {
            return screen_y - 80;
        }

        bn::fixed sin_deg(int degrees)
        {
            degrees %= 360;
            return bn::degrees_lut_sin(degrees < 0 ? degrees + 360 : degrees);
        }

        int star_state()   // 0 empty mount, 1 star, 2 golden star
        {
            if(! progress::all_gold())
            {
                return 0;
            }

            return progress::presents_found_count() >= progress::PRESENT_COUNT ? 2 : 1;
        }

        // Splits `text` into up to 2 lines that fit TEXT_MAX_W, at the space that makes them most even.
        void wrap(const char* text, bn::string<40>& line1, bn::string<40>& line2)
        {
            line2.clear();
            line1 = text;

            if(text_width(line1) <= TEXT_MAX_W)
            {
                return;
            }

            bn::string<40> all = line1;
            int split = -1;
            int best = 1000;

            for(int i = 0; i < all.size(); ++i)
            {
                if(all[i] == ' ')
                {
                    int left = text_width(bn::string_view(all.data(), i));
                    int right = text_width(bn::string_view(all.data() + i + 1, all.size() - i - 1));
                    int widest = bn::max(left, right);

                    if(widest < best)
                    {
                        best = widest;
                        split = i;
                    }
                }
            }

            if(split >= 0)
            {
                line1.assign(all.data(), split);
                line2.assign(all.data() + split + 1, all.size() - split - 1);
            }
        }

        // A line of text on the info panel. The shared YELLOW text (light yellow) is hard to read on the white
        // panel, so here YELLOW lines ("Gold ornament", "{ Star {" ...) are written in dark gold instead
        // (ornament_gold_text, tools/art/make_ornament_screen.py).
        class panel_line
        {
        public:
            void set(int x, int y, const bn::string_view& text, text_color color, align alignment)
            {
                clear();

                if(color != text_color::YELLOW)
                {
                    _text.set(x, y, text, color, alignment);
                    return;
                }

                bn::sprite_text_generator& generator = text_generator();
                generator.set_palette_item(bn::sprite_palette_items::ornament_gold_text);
                generator.set_bg_priority(0);

                if(alignment == align::CENTER)
                {
                    generator.set_center_alignment();
                }
                else if(alignment == align::RIGHT)
                {
                    generator.set_right_alignment();
                }

                generator.generate(x, y, text, _gold);
                generator.set_left_alignment();
            }

            void clear()
            {
                _text.clear();
                _gold.clear();
            }

        private:
            label _text;
            bn::vector<bn::sprite_ptr, 16> _gold;
        };

        class info_panel
        {
        public:
            void show(int slot)
            {
                // Lines (Butano y of each line's middle).
                constexpr int Y_TITLE = -66, Y_PLACE = -52, Y_TIER = -33, Y_BEST = -19, Y_NEXT = 0, Y_GOAL = 14;
                constexpr int Y_GOAL2 = 28, Y_GOLD = 50, Y_PRESENTS = 64;

                for(panel_line& l : _lines)
                {
                    l.clear();
                }

                bn::string<40> goal1, goal2;

                if(slot == STAR_SLOT)
                {
                    int state = star_state();
                    _lines[0].set(TEXT_X, sy(80) + Y_TITLE, "The Star", text_color::DARK, align::CENTER);
                    _lines[1].set(TEXT_X, sy(80) + Y_PLACE, "Top of the tree", text_color::BLUE, align::CENTER);

                    if(state == 0)
                    {
                        _lines[2].set(TEXT_X, sy(80) + Y_TIER, "Not yet", text_color::DARK, align::CENTER);
                        _lines[3].set(TEXT_X, sy(80) + Y_NEXT, "Next: the Star", text_color::GREEN, align::CENTER);
                        int to_go = GAME_COUNT - progress::gold_count();
                        goal1 = "Gold on all 7";
                        goal2 = to_text(to_go);
                        goal2.append(" more to go");
                    }
                    else if(state == 1)
                    {
                        _lines[2].set(TEXT_X, sy(80) + Y_TIER, "{ Star {", text_color::YELLOW, align::CENTER);
                        _lines[3].set(TEXT_X, sy(80) + Y_NEXT, "Next: Golden", text_color::GREEN, align::CENTER);
                        int to_find = progress::PRESENT_COUNT - progress::presents_found_count();
                        bn::string<40> find("Find ");
                        find.append(to_text(to_find));
                        find.append(to_find == 1 ? " more present" : " more presents");
                        wrap(find.c_str(), goal1, goal2);
                    }
                    else
                    {
                        _lines[2].set(TEXT_X, sy(80) + Y_TIER, "{ Golden Star {", text_color::YELLOW, align::CENTER);
                        _lines[3].set(TEXT_X, sy(80) + Y_NEXT, "All done!", text_color::GREEN, align::CENTER);
                    }
                }
                else
                {
                    const game_info& info = game(slot);
                    int tier = progress::earned_tier(slot);
                    _lines[0].set(TEXT_X, sy(80) + Y_TITLE, info.title, text_color::DARK, align::CENTER);
                    _lines[1].set(TEXT_X, sy(80) + Y_PLACE, info.place, text_color::BLUE, align::CENTER);

                    if(tier == progress::TIER_NONE)
                    {
                        _lines[2].set(TEXT_X, sy(80) + Y_TIER, "No ornament yet", text_color::DARK, align::CENTER);
                    }
                    else
                    {
                        bn::string<24> tier_line(progress::tier_name(tier));
                        tier_line.append(" ornament");
                        text_color color = tier == progress::TIER_GOLD ? text_color::YELLOW :
                                           tier == progress::TIER_SILVER ? text_color::BLUE : text_color::RED;
                        _lines[2].set(TEXT_X, sy(80) + Y_TIER, tier_line, color, align::CENTER);
                    }

                    // The best result so far, so the player can see how close the next goal is.
                    bn::string<40> best = best_record_text(slot, true);

                    if(best.empty())
                    {
                        _lines[8].set(TEXT_X, sy(80) + Y_BEST, "Not played yet", text_color::DARK, align::CENTER);
                    }
                    else
                    {
                        bn::string<48> best_line("Best: ");
                        best_line.append(best);

                        if(text_width(best_line) <= TEXT_MAX_W)
                        {
                            _lines[8].set(TEXT_X, sy(80) + Y_BEST, best_line, text_color::RED, align::CENTER);
                        }
                        else if(text_width(best) <= TEXT_MAX_W)
                        {
                            _lines[8].set(TEXT_X, sy(80) + Y_BEST, best, text_color::RED, align::CENTER);
                        }
                    }

                    if(tier < progress::TIER_GOLD)
                    {
                        bn::string<24> next("Next: ");
                        next.append(progress::tier_name(tier + 1));
                        _lines[3].set(TEXT_X, sy(80) + Y_NEXT, next, text_color::GREEN, align::CENTER);
                        wrap(progress::goal_text(slot, tier + 1), goal1, goal2);
                    }
                    else
                    {
                        _lines[3].set(TEXT_X, sy(80) + Y_NEXT, "Gold! All done", text_color::GREEN, align::CENTER);
                    }
                }

                if(! goal1.empty())
                {
                    _lines[4].set(TEXT_X, sy(80) + Y_GOAL, goal1, text_color::DARK, align::CENTER);
                }

                if(! goal2.empty())
                {
                    _lines[5].set(TEXT_X, sy(80) + Y_GOAL2, goal2, text_color::DARK, align::CENTER);
                }

                bn::string<24> gold("{ Gold ");
                gold.append(to_text(progress::gold_count()));
                gold.append("/");
                gold.append(to_text(GAME_COUNT));
                _lines[6].set(TEXT_X, sy(80) + Y_GOLD, gold, progress::all_gold() ? text_color::YELLOW : text_color::DARK,
                              align::CENTER);

                bn::string<24> presents("| Presents ");
                presents.append(to_text(progress::presents_found_count()));
                presents.append("/");
                presents.append(to_text(progress::PRESENT_COUNT));
                bool all_presents = progress::presents_found_count() >= progress::PRESENT_COUNT;
                _lines[7].set(TEXT_X, sy(80) + Y_PRESENTS, presents, all_presents ? text_color::YELLOW : text_color::DARK,
                              align::CENTER);

            }

        private:
            panel_line _lines[9];
        };

        // One hanging thing on the tree (an ornament, an empty bauble or the star), shown at 2x.
        bn::sprite_ptr make_hanging(int slot)
        {
            bn::optional<bn::sprite_ptr> sprite;

            if(slot == STAR_SLOT)
            {
                int state = star_state();

                if(state == 0)
                {
                    sprite = bn::sprite_items::ornament_marks.create_sprite(0, 0, MARK_EMPTY_STAR);
                }
                else
                {
                    sprite = bn::sprite_items::world_ornaments.create_sprite(0, 0, state == 2 ? FRAME_GOLDEN_STAR :
                                                                                               FRAME_STAR);
                }
            }
            else
            {
                int tier = progress::earned_tier(slot);

                if(tier == progress::TIER_NONE)
                {
                    sprite = bn::sprite_items::ornament_marks.create_sprite(0, 0, MARK_EMPTY);
                }
                else
                {
                    sprite = bn::sprite_items::world_ornaments.create_sprite(0, 0, slot * 3 + tier - 1);
                }
            }

            sprite->set_position(sx(SLOT_X[slot]), sy(SLOT_Y[slot]));
            sprite->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
            sprite->set_scale(2);
            sprite->set_bg_priority(SPRITE_PRIORITY);
            sprite->set_z_order(Z_ORNAMENT);
            return *sprite;
        }

        bool sparkles(int slot)
        {
            return slot == STAR_SLOT ? star_state() > 0 : progress::earned_tier(slot) == progress::TIER_GOLD;
        }

        // The slot to go to from `from` with the D-pad (dx, dy), or `from` if there is none.
        int next_slot(int from, int dx, int dy)
        {
            if(dx != 0)
            {
                // Left / Right: along the rows in reading order (the star is in the middle of the top).
                constexpr int order[SLOT_COUNT] = { STAR_SLOT, 0, 1, 2, 3, 4, 5, 6 };
                int at = 0;

                for(int i = 0; i < SLOT_COUNT; ++i)
                {
                    if(order[i] == from)
                    {
                        at = i;
                    }
                }

                return order[(at + dx + SLOT_COUNT) % SLOT_COUNT];
            }

            int row = SLOT_ROW[from] + dy;

            if(row < 0 || row >= ROW_COUNT)
            {
                return from;
            }

            int best = from;
            int best_distance = 1000;

            for(int i = 0; i < SLOT_COUNT; ++i)
            {
                int distance = bn::abs(SLOT_X[i] - SLOT_X[from]);

                if(SLOT_ROW[i] == row && distance < best_distance)
                {
                    best = i;
                    best_distance = distance;
                }
            }

            return best;
        }
    }

    void show_ornament_screen(int selected_game)
    {
        if(! is_faded())
        {
            fade_out();
        }

        panel_clear();
        int selected = selected_game >= 0 && selected_game < SLOT_COUNT ? selected_game : 0;

        {
            bn::regular_bg_ptr tree = bn::regular_bg_items::ornament_tree.create_bg(0, 0);
            tree.set_priority(3);
            bn::bg_palette_ptr tree_palette = tree.palette();
            tree_palette.set_rotate_range(LIGHTS_FIRST, LIGHTS_COUNT);

            bn::vector<bn::sprite_ptr, SLOT_COUNT> hanging;

            for(int slot = 0; slot < SLOT_COUNT; ++slot)
            {
                hanging.push_back(make_hanging(slot));
            }

            // The cursor: four corner brackets (the art is the top-left one).
            bn::vector<bn::sprite_ptr, 4> corners;

            for(int i = 0; i < 4; ++i)
            {
                bn::sprite_ptr corner = bn::sprite_items::ornament_corner.create_sprite(0, 0);
                corner.set_horizontal_flip(i & 1);
                corner.set_vertical_flip(i & 2);
                corner.set_bg_priority(SPRITE_PRIORITY);
                corner.set_z_order(Z_CURSOR);
                corners.push_back(corner);
            }

            bn::sprite_ptr sparkle = bn::sprite_items::world_ornaments.create_sprite(0, 0, FRAME_SPARKLE);
            sparkle.set_bg_priority(SPRITE_PRIORITY);
            sparkle.set_z_order(Z_SPARKLE);
            sparkle.set_visible(false);
            int sparkle_t = -1;
            int sparkle_wait = 20;

            snowfall snow(14, SPRITE_PRIORITY);
            panel(PANEL_X, 0, PANEL_W, 20);
            info_panel info;
            info.show(selected);

            bn::fixed cursor_x = SLOT_X[selected];
            bn::fixed cursor_y = SLOT_Y[selected];
            bool first_frame = true;
            const int lights_frames = progress::all_gold() ? 8 : 18;

            for(int t = 0; ; ++t)
            {
                // The ornaments sway gently on their hooks, the selected one a bit more. (Only sideways: rotating the
                // 2x pixel art, even by a few degrees, made it look smeared.)
                for(int slot = 0; slot < GAME_COUNT; ++slot)
                {
                    bn::fixed amplitude = slot == selected ? bn::fixed(2.5) : bn::fixed(1);
                    bn::fixed sway = sin_deg(t * 2 + slot * 51) * amplitude;
                    hanging[slot].set_x(sx(SLOT_X[slot]) + sway.round_integer());
                }

                // The cursor glides to the selected slot and breathes in and out.
                cursor_x += (SLOT_X[selected] - cursor_x) / 3;
                cursor_y += (SLOT_Y[selected] - cursor_y) / 3;
                int reach = (selected == STAR_SLOT ? 13 : 18) + (sin_deg(t * 8) * 2).round_integer();

                for(int i = 0; i < 4; ++i)
                {
                    // the bracket is in the sprite's top-left corner (flipped for the others)
                    int dx = (i & 1) ? reach - 4 : 4 - reach;
                    int dy = (i & 2) ? reach - 4 : 4 - reach;
                    corners[i].set_position(sx(cursor_x.round_integer()) + dx, sy(cursor_y.round_integer()) + dy);
                }

                // A sparkle now and then on a gold ornament or the star.
                if(sparkle_t < 0 && --sparkle_wait <= 0)
                {
                    int golds[SLOT_COUNT];
                    int gold_count = 0;

                    for(int slot = 0; slot < SLOT_COUNT; ++slot)
                    {
                        if(sparkles(slot))
                        {
                            golds[gold_count++] = slot;
                        }
                    }

                    if(gold_count > 0)
                    {
                        int slot = golds[rand_range(0, gold_count - 1)];
                        sparkle.set_position(sx(SLOT_X[slot] + rand_range(-10, 10)),
                                             sy(SLOT_Y[slot] + rand_range(-10, 8)));
                        sparkle_t = 0;
                        sparkle.set_visible(true);
                    }

                    sparkle_wait = rand_range(14, 40);
                }

                if(sparkle_t >= 0)
                {
                    constexpr int SPARKLE_FRAMES = 20;
                    bn::fixed scale = sin_deg(sparkle_t * 180 / SPARKLE_FRAMES);
                    sparkle.set_scale(bn::max(scale, bn::fixed(0.125)));

                    if(++sparkle_t > SPARKLE_FRAMES)
                    {
                        sparkle_t = -1;
                        sparkle.set_visible(false);
                    }
                }

                // The tree lights twinkle (faster once every ornament is gold: the tree lights up).
                tree_palette.set_rotate_count((t / lights_frames) % LIGHTS_COUNT);
                snow.update();

                if(first_frame)
                {
                    first_frame = false;
                    update();
                    fade_in();
                }

                update();

                int dx = bn::keypad::left_pressed() ? -1 : bn::keypad::right_pressed() ? 1 : 0;
                int dy = bn::keypad::up_pressed() ? -1 : bn::keypad::down_pressed() ? 1 : 0;

                if(dx != 0 || dy != 0)
                {
                    int next = next_slot(selected, dx, dy);

                    if(next != selected)
                    {
                        selected = next;
                        sfx(bn::sound_items::sfx_select);
                        info.show(selected);
                    }
                }
                else if(bn::keypad::b_pressed() || bn::keypad::start_pressed())
                {
                    sfx(bn::sound_items::sfx_back);
                    break;
                }
            }

            fade_out();
            panel_clear();
            tree_palette.set_rotate_count(0);
        }
    }
}
