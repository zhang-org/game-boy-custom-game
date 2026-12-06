#include "sb_controls.h"

#include "bn_keypad.h"
#include "bn_math.h"
#include "bn_optional.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_double_size_mode.h"
#include "bn_sprite_ptr.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_vector.h"

#include "bn_regular_bg_items_controls_card.h"
#include "bn_regular_bg_items_controls_frame.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_controls_buttons.h"
#include "bn_sprite_items_ornament_marks.h"
#include "bn_sprite_items_world_ornaments.h"

#include "sb_audio.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_text.h"
#include "sb_ui.h"

namespace sb
{
    namespace
    {
        // ---- layout (screen pixels; must match tools/art/make_controls.py)
        struct point
        {
            int x, y;
        };

        constexpr point CTRL_A = { 80, 117 };
        constexpr point CTRL_B = { 69, 128 };
        constexpr point CTRL_DPAD = { 27, 118 };
        constexpr point CTRL_START = { 48, 144 };

        // controls_buttons frames
        enum button_frame
        {
            F_A_LIT = 0, F_A_PRESSED, F_B_LIT, F_B_PRESSED, F_DPAD_LIT, F_DPAD_LEFT, F_DPAD_RIGHT,
            F_START_LIT, F_START_PRESSED, F_ICON_A, F_ICON_A_GLOW, F_ICON_B, F_ICON_B_GLOW,
            F_ICON_DPAD, F_ICON_DPAD_GLOW, F_ICON_START, F_ICON_START_GLOW, F_DIVIDER
        };

        // The panel's header: the page's topic, centred on the band across the panel's top (make_controls.py:
        // HEADER_Y1, HEADER_RULE_Y). The labels (or the card) start under its line.
        constexpr int HEADER_TOP = 23;          // the topic's 16 px row
        constexpr int BODY_TOP = 40;            // first label line (top of its 16 px row), under the header's line
        constexpr int LABEL_STEP = 14;
        constexpr int LABEL_STEP_TIGHT = 12;    // closer lines for a page with many labels and a long tip (fit_page())
        constexpr int TIP_STEP = 13;
        constexpr int TIP_STEP_TIGHT = 11;
        constexpr int STEP_MIN = 10;            // the closest lines can be (the font's letters are 10 px tall)

        // The line steps of a page's labels and tip (fit_page() picks them).
        struct page_steps
        {
            int label;          // a label line with an icon
            int follow;         // a follow-on line (key 0)
            int tip;
        };
        constexpr int TIP_X = 168;              // the tip is centred here ...
        constexpr int TIP_WIDTH = 126;          // ... and wrapped to this width
        constexpr int PANEL_BOTTOM = 156;

        // ---- the next-ornament card
        // The hook on the card's branch (tools/art/make_controls.py: CARD_HANG): the ornament's loop hangs from it.
        constexpr int CARD_HANG_X = CONTROLS_SCREEN_X + CONTROLS_SCREEN_W / 2;
        constexpr int CARD_HANG_Y = CONTROLS_SCREEN_Y + 13;
        constexpr int CARD_ROW_STEP = 24;
        // world_ornaments frames (tools/art/make_world_sprites.py: game g's tier t is g * 3 + t - 1) and
        // ornament_marks frames (tools/art/make_ornament_screen.py). They share one palette (the world sprites').
        constexpr int FRAME_STAR = 21, FRAME_SPARKLE = 23;
        constexpr int MARK_EMPTY = 0;

        // The mode the card describes (set_card_mode()): game < 0 = the main mode.
        struct card_mode
        {
            int game = -1;
            const char* name = nullptr;
            bool ornaments = true;
        };

        card_mode g_card_mode;

        // What the card says. Three kinds: the next ornament, all done, a mode without ornaments.
        struct card_info
        {
            enum kind_type { NEXT, DONE, FUN } kind = NEXT;
            const char* title = "";             // the panel's header (the topic)
            int tier = 0;                       // NEXT: the next tier; DONE: Gold
            bn::string<32> heading;             // red: "Next: Silver", "All done: Gold!", "Just for fun:"
            const char* text = "";              // dark, wrapped: the goal (progress::goal_text()), or "high score only"
            bn::string<48> best;                // dark, wrapped: "Best: 34 by Adam"
            const char* tip = "";               // blue, wrapped
        };

        // The record of a mode without ornaments, from the game's mode_record (sb_games.h), by the mode's name. If
        // no record has that name and the game has only one record, it's that one: a game with a single extra mode
        // may name it differently in its menu ("Cross-country") and on the High scores screen ("Endless").
        bn::string<40> mode_best(int game_id, const char* mode_name)
        {
            const game_info& info = game(game_id);
            bn::string<40> text;
            bn::string<40> only;
            int records = 0;

            if(info.mode_record && mode_name)
            {
                for(int index = 0; index < 8; ++index)
                {
                    const char* name = nullptr;
                    bn::string<40> record;

                    if(! info.mode_record(index, name, record))
                    {
                        break;
                    }

                    if(name && bn::string_view(name) == bn::string_view(mode_name))
                    {
                        return record;
                    }

                    if(++records == 1)
                    {
                        only = record;
                    }
                }
            }

            if(records == 1)
            {
                text = only;
            }

            return text;
        }

        card_info card_for(int game_id)
        {
            card_info card;
            bool main_mode = g_card_mode.game != game_id || g_card_mode.ornaments;

            if(! main_mode)
            {
                card.kind = card_info::FUN;
                card.title = g_card_mode.name && g_card_mode.name[0] ? g_card_mode.name : "Just for fun";
                card.heading = "Just for fun:";
                card.text = "high score only";
                bn::string<40> record = mode_best(game_id, g_card_mode.name);
                card.best = "Best: ";
                card.best.append(record.empty() ? bn::string_view("no record yet") : bn::string_view(record));
                card.tip = "No ornaments in this mode. Beat your best!";
                return card;
            }

            int earned = progress::earned_tier(game_id);
            bn::string<40> record = best_record_text(game_id);

            if(! record.empty())
            {
                card.best = "Best: ";
                card.best.append(record);
            }

            if(earned >= progress::TIER_GOLD)
            {
                card.kind = card_info::DONE;
                card.title = "Ornaments";
                card.tier = progress::TIER_GOLD;
                card.heading = "All done: Gold!";
                card.text = "You have every ornament.";
                card.tip = "Play for fun and beat your best!";
                return card;
            }

            card.kind = card_info::NEXT;
            card.title = "Ornaments";
            card.tier = earned + 1;
            card.heading = "Next: ";
            card.heading.append(progress::tier_name(card.tier));
            card.text = progress::goal_text(game_id, card.tier);
            card.tip = "Then collect it at the big tree!";
            return card;
        }

        int bx(int screen_x)
        {
            return screen_x - 120;
        }

        int by(int screen_y)
        {
            return screen_y - 80;
        }

        // A label line whose 16 px row starts at screen y `top`.
        int text_mid(int top)
        {
            return by(top) + 8;
        }

        // Splits `text` into lines no wider than `width` pixels. The lines point into `text` (no copies: this
        // runs deep in the pause menu's stack, and 8 strings of 48 characters a call overflowed it).
        bn::vector<bn::string_view, 8> wrap(bn::string_view text, int width)
        {
            bn::vector<bn::string_view, 8> lines;
            int count = text.size();
            int start = 0;          // the line so far is text[start, end)
            int end = 0;
            int pos = 0;

            while(pos < count)
            {
                int space = pos;

                while(space < count && text[space] != ' ')
                {
                    ++space;
                }

                if(end > start && text_width(text.substr(start, space - start)) > width && ! lines.full())
                {
                    lines.push_back(text.substr(start, end - start));
                    start = pos;
                }

                end = space;
                pos = space + 1;
            }

            if(end > start && ! lines.full())
            {
                lines.push_back(text.substr(start, end - start));
            }

            return lines;
        }

        // Everything on screen for one page.
        struct page_view
        {
            bn::vector<bn::sprite_ptr, 4> device;           // the lit buttons on the Miyoo
            unsigned device_keys[4] = {};
            bn::vector<bn::sprite_ptr, 6> icons;            // label icons
            unsigned icon_keys[6] = {};
            bn::vector<bn::sprite_ptr, 4> divider;
            bn::vector<label, 20> labels;
            label game_name, header, number, left_arrow, right_arrow, hint;

            bn::sprite_ptr make(int frame, int screen_x, int screen_y)
            {
                bn::sprite_ptr s = bn::sprite_items::controls_buttons.create_sprite(bx(screen_x), by(screen_y), frame);
                s.set_bg_priority(1);
                return s;
            }

            // the card's sprites (world sprite palette)
            bn::vector<bn::sprite_ptr, 3> row;              // Bronze, Silver, Gold: earned, or an empty bauble
            bn::optional<bn::sprite_ptr> big;               // the ornament hanging in the Miyoo's screen (2x)
            bn::optional<bn::sprite_ptr> sparkle;           // twinkles on it now and then
            int sparkle_t = -1;
            int sparkle_wait = 0;
            int card_kind = -1;                             // card_info::kind_type while the card shows

            // Frees everything the page (or card) shows, so the game's side has the palettes while it opens or closes.
            void clear()
            {
                device.clear();
                icons.clear();
                divider.clear();
                labels.clear();
                row.clear();
                big.reset();
                sparkle.reset();
                card_kind = -1;
                left_arrow.clear();
                game_name.clear();
                number.clear();
                hint.clear();
                right_arrow.clear();
                header.clear();
            }

            // Clears the page and draws what every page has: the lit controls, the title bar (the game's short
            // name at the left, the same on every page of the game) and the page's topic as the panel's header.
            void begin(int game_id, const char* topic, unsigned lit_keys, int index, int count, const char* hint_text)
            {
                clear();

                // the lit controls on the Miyoo
                const struct { unsigned key; point at; int frame; } lit[] = {
                    { KEY_A, CTRL_A, F_A_LIT }, { KEY_B, CTRL_B, F_B_LIT },
                    { KEY_DPAD, CTRL_DPAD, F_DPAD_LIT }, { KEY_START, CTRL_START, F_START_LIT },
                };

                for(const auto& l : lit)
                {
                    if(lit_keys & l.key)
                    {
                        device_keys[device.size()] = l.key;
                        device.push_back(make(l.frame, l.at.x, l.at.y));
                    }
                }

                // title bar: "< Ping Pong     A: Next  B: Map     1/4 >"
                const char* name = game_id >= 0 && game_id < GAME_COUNT ? short_title(game_id) : topic;
                left_arrow.set(bx(4), text_mid(0), "<", text_color::RED);
                game_name.set(bx(14), text_mid(0), name, text_color::BLUE);
                bn::string<8> n = to_text(index + 1);
                n.append("/");
                n.append(to_text(count));
                number.set(bx(229), text_mid(0), n, text_color::DARK, align::RIGHT);
                // the hint goes in the middle of the space left between the name and the page number
                int gap_left = 14 + text_width(name);
                int gap_right = 229 - text_width(n);
                hint.set(bx((gap_left + gap_right) / 2), text_mid(0), hint_text, text_color::DARK, align::CENTER);
                right_arrow.set(bx(236), text_mid(0), ">", text_color::RED, align::RIGHT);
                if(14 + text_width(name) + 8 + text_width(hint_text) + 8 > 229 - text_width(n))
                {
                    SB_WARN("howto title_bar ", game_id, " ", name);     // a shorter game_info::short_title
                }

                // the topic, centred on the panel's header band
                header.set(bx(TIP_X), text_mid(HEADER_TOP), topic, text_color::RED, align::CENTER);
                SB_CHECK(text_width(topic) <= TIP_WIDTH, "howto header_wide ", game_id, " ", topic);
            }

            // Centred lines in the panel from screen y `y` (the top of the first one's row). Returns the y after.
            int centred(const char* text, text_color color, int y, int step)
            {
                for(const auto& line : wrap(text, TIP_WIDTH))
                {
                    if(labels.full())
                    {
                        break;
                    }

                    labels.emplace_back();
                    labels.back().set(bx(TIP_X), text_mid(y), line, color, align::CENTER);
                    y += step;
                }

                return y;
            }

            // A line, then the tip (wrapped, blue, `step` px a line), from screen y `y`.
            void divider_and_tip(int y, const char* tip, int step = TIP_STEP)
            {
                y += 3;

                for(int i = 0; i < 4; ++i)
                {
                    divider.push_back(make(F_DIVIDER, 122 + i * 32, y));
                }

                y += 1;
                auto lines = wrap(tip, TIP_WIDTH);

                for(const auto& line : lines)
                {
                    if(labels.full())
                    {
                        break;
                    }

                    labels.emplace_back();
                    labels.back().set(bx(TIP_X), text_mid(y), line, text_color::BLUE, align::CENTER);
                    y += step;
                }
            }

            // The next-ornament card (the last page).
            void show_card(int game_id, int index, int count, const char* hint_text)
            {
                card_info card = card_for(game_id);
                begin(game_id, card.title, KEY_A, index, count, hint_text);
                card_kind = card.kind;
                SB_EV("howto card ", game_id, " ", card.kind == card_info::NEXT ? "next " : card.kind == card_info::DONE ?
                      "done " : "fun ", card.kind == card_info::FUN ? g_card_mode.name : progress::tier_name(card.tier));

                // the ornament in the Miyoo's screen: the next one (the prize), Gold when done, a plain star for a
                // mode without ornaments. 2x, its loop on the branch's hook.
                int big_frame = card.kind == card_info::FUN ? FRAME_STAR : game_id * 3 + card.tier - 1;
                big = bn::sprite_items::world_ornaments.create_sprite(bx(CARD_HANG_X + 1), by(CARD_HANG_Y + 17),
                                                                      big_frame);
                big->set_bg_priority(1);
                big->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
                big->set_scale(2);
                sparkle = bn::sprite_items::world_ornaments.create_sprite(0, 0, FRAME_SPARKLE);
                sparkle->set_bg_priority(1);
                sparkle->set_visible(false);
                sparkle_t = -1;
                sparkle_wait = 10;

                // The panel, centred top to bottom: the three ornaments of the main mode in a row (earned ones in
                // colour, the others empty), the heading, the goal, the best record, a line and the tip.
                bool has_row = card.kind != card_info::FUN;
                int heading_lines = wrap(card.heading.c_str(), TIP_WIDTH).size();
                int text_lines = wrap(card.text, TIP_WIDTH).size();
                int best_lines = card.best.empty() ? 0 : wrap(card.best.c_str(), TIP_WIDTH).size();
                int tip_lines = wrap(card.tip, TIP_WIDTH).size();
                int text_step = LABEL_STEP;
                int tip_step = TIP_STEP;
                auto height = [&]{
                    return (has_row ? 22 : 0) + (heading_lines + text_lines) * text_step +
                           (best_lines ? 2 + best_lines * 12 : 0) + 4 + tip_lines * tip_step;
                };
                constexpr int room = PANEL_BOTTOM - BODY_TOP;

                // A long goal text (sb_progress.cpp's GOALS: keep them to ~26 characters) or record mustn't run off
                // the panel: the lines close up first, then the best record goes, then the tip, then the row.
                if(height() > room)
                {
                    text_step = LABEL_STEP_TIGHT;
                    tip_step = TIP_STEP_TIGHT;
                }

                if(height() > room)
                {
                    best_lines = 0;
                }

                if(height() > room)
                {
                    tip_lines = 0;
                }

                if(height() > room)
                {
                    has_row = false;
                }

                int y = BODY_TOP + bn::max(0, (room - height()) / 2);

                if(has_row)
                {
                    int earned = progress::earned_tier(game_id);

                    for(int t = 0; t < 3; ++t)
                    {
                        int x = bx(TIP_X + (t - 1) * CARD_ROW_STEP);
                        int row_y = by(y + 8);
                        bn::sprite_ptr s = t < earned ?
                                    bn::sprite_items::world_ornaments.create_sprite(x, row_y, game_id * 3 + t) :
                                    bn::sprite_items::ornament_marks.create_sprite(x, row_y, MARK_EMPTY);
                        s.set_bg_priority(1);
                        row.push_back(bn::move(s));
                    }

                    y += 22;
                }

                y = centred(card.heading.c_str(), text_color::RED, y, text_step);
                y = centred(card.text, text_color::DARK, y, text_step);

                if(best_lines)
                {
                    y = centred(card.best.c_str(), text_color::DARK, y + 2, 12);
                }

                if(tip_lines)
                {
                    divider_and_tip(y, card.tip, tip_step);
                }
            }

            // The card's animation: a sparkle twinkles on the ornament now and then (all the time once it's
            // Gold), and the next ornament in the row blinks.
            void animate_card(int game_id, int t)
            {
                if(! big || ! sparkle)
                {
                    return;
                }

                if(sparkle_t < 0 && --sparkle_wait <= 0)
                {
                    // (a fixed pattern of spots around the ornament, so the screenshots repeat)
                    constexpr int SPOTS[][2] = { { -9, -6 }, { 8, 3 }, { -6, 9 }, { 10, -8 }, { 0, -3 }, { -11, 4 } };
                    const int* spot = SPOTS[(t / 7) % 6];
                    sparkle->set_position(bx(CARD_HANG_X + 1 + spot[0]), by(CARD_HANG_Y + 17 + spot[1]));
                    sparkle->set_visible(true);
                    sparkle_t = 0;
                    sparkle_wait = card_kind == card_info::NEXT ? 50 : 16;
                }

                if(sparkle_t >= 0)
                {
                    constexpr int SPARKLE_FRAMES = 20;
                    bn::fixed scale = bn::degrees_lut_sin(sparkle_t * 180 / SPARKLE_FRAMES);
                    sparkle->set_scale(bn::max(scale, bn::fixed(0.125)));

                    if(++sparkle_t > SPARKLE_FRAMES)
                    {
                        sparkle_t = -1;
                        sparkle->set_visible(false);
                    }
                }

                int earned = progress::earned_tier(game_id);

                if(card_kind == card_info::NEXT && earned < row.size())
                {
                    row[earned].set_visible((t / 24) % 2 == 0);
                }
            }

            // How tall the labels and the tip of `page` are with these line steps (from the first label's row to
            // the bottom of the tip's last line).
            static int page_height(const controls_page& page, const page_steps& steps)
            {
                int height = 0;

                for(const controls_label& l : page.labels)
                {
                    height += (l.key ? steps.label : steps.follow) + (l.key == KEY_DPAD ? 2 : 0);
                }

                int tip_lines = wrap(page.tip, TIP_WIDTH).size();
                return height + 4 + (tip_lines ? (tip_lines - 1) * steps.tip + 13 : 0);
            }

            // The line steps that fit the page under the header: the normal ones, or closer tip lines, then closer
            // label lines, then the closest lines the font allows.
            static page_steps fit_page([[maybe_unused]] int game_id, const controls_page& page)
            {
                constexpr int room = PANEL_BOTTOM - BODY_TOP;
                constexpr page_steps tries[] = {
                    { LABEL_STEP, LABEL_STEP, TIP_STEP },
                    { LABEL_STEP, LABEL_STEP, TIP_STEP_TIGHT },
                    { LABEL_STEP_TIGHT, LABEL_STEP_TIGHT, TIP_STEP_TIGHT },
                    { LABEL_STEP_TIGHT, STEP_MIN, STEP_MIN },
                };

                for(const page_steps& steps : tries)
                {
                    if(page_height(page, steps) <= room)
                    {
                        return steps;
                    }
                }

                // Too many labels or too long a tip: keep a page to ~5 label lines and ~4 short tip lines.
                SB_CHECK(false, "howto page_overflow ", game_id, " ", page.title);
                return tries[3];
            }

            void show(int game_id, const controls_page& page, int index, int count, const char* hint_text)
            {
                begin(game_id, page.title, page.lit, index, count, hint_text);
                page_steps steps = fit_page(game_id, page);

                // the labels
                int y = BODY_TOP;
                int indent = 118;

                for(const controls_label& l : page.labels)
                {
                    int x;

                    if(l.key == KEY_DPAD)
                    {
                        y += 2;
                        icon_keys[icons.size()] = l.key;
                        icons.push_back(make(F_ICON_DPAD, 106 + 8, y + 8));
                        x = indent = 130;
                    }
                    else if(l.key)
                    {
                        int frame = l.key == KEY_A ? F_ICON_A : l.key == KEY_B ? F_ICON_B : F_ICON_START;
                        icon_keys[icons.size()] = l.key;
                        icons.push_back(make(frame, l.key == KEY_START ? 104 + 4 : 104 + 5, y + 8));
                        x = indent = 118;
                    }
                    else
                    {
                        x = indent;
                    }

                    if(l.name && l.name[0])
                    {
                        labels.emplace_back();
                        labels.back().set(bx(x), text_mid(y), l.name, text_color::RED);
                        x += text_width(l.name) + 4;
                    }

                    if(l.text && l.text[0])
                    {
                        labels.emplace_back();
                        labels.back().set(bx(x), text_mid(y), l.text, text_color::DARK);
                    }

                    y += l.key ? steps.label : steps.follow;
                }

                // a line, then the tip
                divider_and_tip(y, page.tip, steps.tip);
            }

            // Pressed buttons sink in, and their label icons glow.
            void press(const controls_state& state)
            {
                for(int i = 0; i < device.size(); ++i)
                {
                    unsigned key = device_keys[i];
                    bool down = state.pressed & key;
                    int frame;

                    switch(key)
                    {
                    case KEY_A:
                        frame = down ? F_A_PRESSED : F_A_LIT;
                        break;
                    case KEY_B:
                        frame = down ? F_B_PRESSED : F_B_LIT;
                        break;
                    case KEY_DPAD:
                        frame = state.dpad < 0 ? F_DPAD_LEFT : state.dpad > 0 ? F_DPAD_RIGHT : F_DPAD_LIT;
                        break;
                    default:
                        frame = down ? F_START_PRESSED : F_START_LIT;
                        break;
                    }

                    device[i].set_tiles(bn::sprite_items::controls_buttons.tiles_item(), frame);
                }

                for(int i = 0; i < icons.size(); ++i)
                {
                    unsigned key = icon_keys[i];
                    bool on = (state.pressed & key) || (key == KEY_DPAD && state.dpad != 0);
                    int frame = key == KEY_A ? F_ICON_A : key == KEY_B ? F_ICON_B :
                                key == KEY_DPAD ? F_ICON_DPAD : F_ICON_START;
                    icons[i].set_tiles(bn::sprite_items::controls_buttons.tiles_item(), frame + (on ? 1 : 0));
                }
            }
        };

        bn::span<const controls_page> g_pages;
        controls_animation* g_animation = nullptr;
        int g_card_game = -1;           // the game whose card follows the registered pages
    }

    bool controls_pages(int game_id, bn::span<const controls_page> pages, controls_animation& animation, bool intro)
    {
        bool has_card = game_id >= 0 && game_id < GAME_COUNT;

        if(pages.empty() && ! has_card)
        {
            return true;
        }

        panel_clear();
        clear_notice();
        // The game's side opens first and closes last: it may free one of its backgrounds for the page (the
        // GBA has only 4, and the text uses one).
        animation.open();
        bn::optional<bn::regular_bg_ptr> frame = bn::regular_bg_items::controls_frame.create_bg(8, 48);
        frame->set_priority(1);

        // The game's pages, then the next-ornament card (drawn here, not by the game).
        int count = pages.size() + (has_card ? 1 : 0);
        int page = 0;
        bool on_card = false;
        bool animated = false;          // frame() has drawn something since the last open()
        bool result = false;
        bool redraw = true;
        page_view view;

        for(int t = 0; ; ++t)
        {
            if(redraw)
            {
                redraw = false;
                t = 0;
                bool last = page == count - 1;
                // B goes back a page, or out from the first one
                const char* a_hint = last ? "A: Play" : "A: Next";
                const char* b_hint = page > 0 ? "B: Back" : intro ? "B: Map" : "B: Menu";
                bn::string<24> hint(a_hint);
                hint.append("  ");
                hint.append(b_hint);
                bool card = has_card && page == pages.size();

                if(card != on_card)
                {
                    // The card's page has the Miyoo's screen filled in (the game doesn't show through it). One
                    // background at a time: the old one goes before the new one is made (BG memory).
                    on_card = card;
                    frame.reset();
                    view.clear();       // (the old page's palettes go before the game's side makes its own)
                    clear_notice();

                    if(card && animated)
                    {
                        // The game's animation stops while the card shows, so whatever it left on screen would
                        // stay: its sprites are under the card (BG priority 2/3), but its text labels ("Paused",
                        // "+1") are at priority 0, on top of it. close() then open() wipes the animation clean,
                        // with the same rules as at the start and end of the pages: the page's background is
                        // gone during close() (a game may take a background back there, Jingle Flap's sky) and
                        // made again after open() (which frees it again). Nothing is drawn in between: no update.
                        animation.close();
                        animation.open();
                        animated = false;
                    }

                    // The game's demo and the card's ornaments don't have to fit in the 16 sprite palettes
                    // together (Sled Dash's didn't on skis with the music notice up: a crash).
                    if(card)
                    {
                        animation.rest();
                    }
                    else
                    {
                        animation.wake();
                    }

                    frame = (card ? bn::regular_bg_items::controls_card : bn::regular_bg_items::controls_frame)
                                .create_bg(8, 48);
                    frame->set_priority(1);
                }

                if(card)
                {
                    view.show_card(game_id, page, count, hint.c_str());
                }
                else
                {
                    view.show(game_id, pages[page], page, count, hint.c_str());
                }
            }

            if(on_card)
            {
                view.animate_card(game_id, t);
                view.press(controls_state());
            }
            else
            {
                view.press(animation.frame(page, t));
                animated = true;
            }

            if(t == 0 && is_faded())
            {
                update();
                fade_in();
            }

            update();

            if(bn::keypad::left_pressed() || bn::keypad::right_pressed())
            {
                page = (page + (bn::keypad::left_pressed() ? count - 1 : 1)) % count;
                sfx(bn::sound_items::sfx_select);
                redraw = true;
            }
            else if(bn::keypad::a_pressed() || bn::keypad::start_pressed())
            {
                if(bn::keypad::a_pressed() && page < count - 1)
                {
                    ++page;
                    sfx(bn::sound_items::sfx_select);
                    redraw = true;
                }
                else
                {
                    sfx(bn::sound_items::sfx_confirm);
                    result = true;
                    break;
                }
            }
            else if(bn::keypad::b_pressed())
            {
                sfx(bn::sound_items::sfx_back);

                if(page == 0)
                {
                    break;
                }

                --page;
                redraw = true;
            }
        }

        view.clear();           // the page's sprites go before the game's side closes (it may need the palettes)
        clear_notice();
        frame.reset();
        animation.close();
        return result;
    }

    bool game_intro_pages(int game_id, bn::span<const controls_page> pages, controls_animation& animation)
    {
        // Dev ROM: games without sb::level_menu (Jingle Flap, Ping Pong) name their scene here. From the map
        // it's already "game:<id>" (scene() skips a name that's current); an SBT_CORE_GAME build needs it.
        SB_SCENE(devlog::game_scene_name(game_id));
        set_controls_pages(pages, &animation, game_id);
        reset_card_mode();      // a new run of the game starts in its main mode (mode_menu() comes after this)
        reset_pause_change_level();     // and with no "Change level" in the pause menu until its chooser starts a round

        if(howto_seen(game_id))
        {
            // Seen them before: straight on (they're under "How to play" in the pause menu).
            if(is_faded())
            {
                fade_in();
            }

            return true;
        }

        bool play = controls_pages(game_id, pages, animation, true);

        if(play)
        {
            set_howto_seen(game_id);
        }

        return play;
    }

    void set_controls_pages(bn::span<const controls_page> pages, controls_animation* animation, int game_id)
    {
        g_pages = animation ? pages : bn::span<const controls_page>();
        g_animation = animation;
        g_card_game = animation ? game_id : -1;

        if(! animation)
        {
            reset_card_mode();
            reset_pause_change_level();     // the game is ending (sb_ui.h)
        }
    }

    int show_controls_pages()
    {
        if(g_pages.empty() || ! g_animation)
        {
            return -1;
        }

        return controls_pages(g_card_game, g_pages, *g_animation, false) ? 1 : 0;
    }

    void set_card_mode(int game_id, const char* mode_name, bool ornaments)
    {
        g_card_mode.game = game_id;
        g_card_mode.name = mode_name;
        g_card_mode.ornaments = ornaments;
    }

    void reset_card_mode()
    {
        g_card_mode = card_mode();
    }
}
