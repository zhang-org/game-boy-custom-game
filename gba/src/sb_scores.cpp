#include "sb_scores.h"

#include "bn_keypad.h"
#include "bn_optional.h"
#include "bn_sprite_builder.h"
#include "bn_sprite_palette_ptr.h"
#include "bn_sprite_tiles_item.h"
#include "bn_sprite_tiles_ptr.h"
#include "bn_string.h"
#include "bn_vector.h"

#include "bn_sound_items.h"
#include "bn_sprite_items_score_medals.h"

#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_ui.h"

namespace sb
{
#ifdef SB_DEV
    int g_dev_high_scores_opened = 0;
    int g_dev_high_scores_details = 0;
#endif

    namespace
    {
        // One page of a game's scores: a top 5, or people ranked by wins.
        struct score_page
        {
            int game;
            const char* name;           // "" = the game's only page
            score_board board = score_board::NONE;
            int tally = -1;             // win_tally (or MALONG), with `level`
            int level = 0;
        };

        constexpr int MALONG = 100;     // the wins against Ma Long (progress::malong_wins_of())

        // In the order the row on a game's page shows them, and Left / Right go through them (decision 0110): the levels
        // from Easy up, then the mode that comes after them.
        constexpr score_page PAGES[] = {
            { GAME_FLAPPY, "", score_board::FLAPPY },
            { GAME_PINGPONG, "Easy", score_board::NONE, win_tally::PINGPONG, 0 },
            { GAME_PINGPONG, "Medium", score_board::NONE, win_tally::PINGPONG, 1 },
            { GAME_PINGPONG, "Hard", score_board::NONE, win_tally::PINGPONG, 2 },
            { GAME_PINGPONG, "Ma Long", score_board::NONE, MALONG },
            { GAME_SLED, "Endless", score_board::SLED },
            { GAME_CLIMB, "", score_board::CLIMB },
            { GAME_FISHING, "", score_board::FISHING },
            { GAME_HORSE, "Cross-country", score_board::CROSS_COUNTRY },
            { GAME_SNOWBALL, "Easy", score_board::NONE, win_tally::SNOWBALL_ROYALE, 0 },
            { GAME_SNOWBALL, "Medium", score_board::NONE, win_tally::SNOWBALL_ROYALE, 1 },
            { GAME_SNOWBALL, "Hard", score_board::NONE, win_tally::SNOWBALL_ROYALE, 2 },
            { GAME_SNOWBALL, "Endless", score_board::SNOWBALL },
        };
        constexpr int PAGE_COUNT = sizeof(PAGES) / sizeof(PAGES[0]);

        // Hidden until it's unlocked in the game: the Endless modes, Cross-country and Ma Long (decision 0104).
        bool page_open(const score_page& page)
        {
            return page.tally == MALONG ? progress::malong_in_menu() :
                   page.tally >= 0 || progress::endless_unlocked(page.game);
        }

        // Who is at `place` (0..4) of a page, and their score or wins (0: nobody).
        top_entry entry_at(const score_page& page, int place)
        {
            if(! page_open(page))
            {
                return top_entry();
            }

            if(page.board != score_board::NONE)
            {
                return top_score(page.board, place);
            }

            if(page.tally < 0)
            {
                return top_entry();
            }

            // The most wins first; on a tie the level's leader (who got there first), then box order.
            int leader = page.tally == MALONG ? -1 : win_leader(page.tally, page.level).character;
            unsigned used = 0;
            top_entry found;

            for(int p = 0; p <= place; ++p)
            {
                found = top_entry();

                for(int c = 0; c < character_count; ++c)
                {
                    int wins = page.tally == MALONG ? progress::malong_wins_of(c) : win_count(page.tally, page.level, c);

                    if(! (used & (1u << c)) && (wins > found.score || (wins > 0 && wins == found.score && c == leader)))
                    {
                        found.score = wins;
                        found.character = c;
                    }
                }

                if(found.character < 0)
                {
                    return found;
                }

                used |= 1u << found.character;
            }

            return found;
        }

        bn::string<24> value_text(const score_page& page, int value)
        {
            bn::string<24> text;

            text.append(to_text(value));
            text.append(page.tally >= 0 ? (value == 1 ? " win" : " wins") : page.game == GAME_CLIMB ? " m" :
                        page.board == score_board::SNOWBALL ? (value == 1 ? " hit" : " hits") : "");
            return text;
        }

        // Someone's head and shoulders (rows 8-23 of their sheet's front view), or the top of their Santa hat (rows 0-7,
        // right above). Nothing if there's no palette or tiles left (over a busy game).
        bn::optional<bn::sprite_ptr> make_face(int character, int x, int y, bool hat_top = false)
        {
            const bn::sprite_item& item = character_sprite(character);
            bn::sprite_tiles_item head(item.tiles_item().graphics_tiles_ref(FRAME_DOWN).subspan(hat_top ? 0 : 2, hat_top ? 2 : 4),
                                       bn::bpp_mode::BPP_4);
            bn::optional<bn::sprite_tiles_ptr> tiles = head.create_tiles_optional();
            bn::optional<bn::sprite_palette_ptr> palette = item.palette_item().create_palette_optional();
            bn::optional<bn::sprite_ptr> result;

            if(tiles && palette)
            {
                bn::sprite_builder builder(bn::sprite_shape_size(16, hat_top ? 8 : 16), bn::move(*tiles), bn::move(*palette));
                builder.set_position(x, hat_top ? y - 12 : y);
                builder.set_bg_priority(0);
                result = builder.release_build_optional();
            }

            return result;
        }

        // A page on the screen: five rows with medal, face, name and score.
        class board_view
        {
        public:
            // `mine`: this place just came in (it blinks), or -1.
            void show(const score_page& page, const bn::string_view& title, const bn::string_view& footer, int mine)
            {
                clear();
                update();       // (the old text's tiles are free from the next frame on)
                panel(0, 0, 30, 20);
                _mine = mine;
                _t = 0;
                _title.set(0, -68, title, text_color::BLUE, align::CENTER);
                bn::string<48> sub;

                if(mine >= 0)
                {
                    sub = game(page.game).title;

                    if(page.name[0])
                    {
                        sub.append(" ");
                        sub.append(page.name);
                    }
                }
                else if(open_pages(page.game) > 1)
                {
                    show_modes(page);
                }
                else
                {
                    sub = page.name;
                }

                _sub.set(0, -54, sub, text_color::DARK, align::CENTER);
                _footer.set(0, 66, footer, text_color::DARK, align::CENTER);

                for(int place = 0; place < top_places; ++place)
                {
                    int y = -36 + place * 20;
                    top_entry entry = entry_at(page, place);

                    if(place < 3)
                    {
                        if(bn::optional<bn::sprite_ptr> medal =
                                   bn::sprite_items::score_medals.create_sprite_optional(-98, y, place))
                        {
                            medal->set_bg_priority(0);
                            _pictures.push_back(bn::move(*medal));
                        }
                    }
                    else
                    {
                        _ranks[place - 3].set(-98, y, to_text(place + 1), text_color::DARK, align::CENTER);
                    }

                    if(entry.score <= 0 || entry.character < 0 || entry.character >= character_count)
                    {
                        _names[place].set(-60, y, "---", text_color::GREY);
                        continue;
                    }

                    if(bn::optional<bn::sprite_ptr> face = make_face(entry.character, -74, y))
                    {
                        _pictures.push_back(bn::move(*face));

                        if(progress::santa_hat_on(entry.character))
                        {
                            if(bn::optional<bn::sprite_ptr> hat = make_face(entry.character, -74, y, true))
                            {
                                _pictures.push_back(bn::move(*hat));
                            }
                        }
                    }

                    // The one playing now stands out; the run that just came in even more.
                    text_color color = place == mine ? text_color::RED :
                                       entry.character == player_character() ? text_color::BLUE : text_color::DARK;
                    _names[place].set(-60, y, character_name(entry.character), color);
                    _values[place].set(106, y, value_text(page, entry.score), color, align::RIGHT);
                }
            }

            void step()
            {
                ++_t;

                if(_mine >= 0 && _t % 12 == 0)
                {
                    bool on = (_t / 12) % 3 != 2;
                    _names[_mine].set_visible(on);
                    _values[_mine].set_visible(on);
                }
            }

            void clear()
            {
                _title.clear();
                _sub.clear();
                _footer.clear();

                for(int place = 0; place < top_places; ++place)
                {
                    _names[place].clear();
                    _values[place].clear();
                }

                for(label& mode : _modes)
                {
                    mode.clear();
                }

                _arrows[0].clear();
                _arrows[1].clear();
                _ranks[0].clear();
                _ranks[1].clear();
                _pictures.clear();
            }

        private:
            static constexpr int MAX_MODES = 4;         // a game's pages (Easy, Medium, Hard, and Endless or Ma Long)
            static constexpr int MODE_BAR_FRAME = 3;    // score_medals: the bar's left end, then its middle
            static constexpr int MODE_BAR_SPRITES = 6;

            label _title, _sub, _footer, _ranks[2], _names[top_places], _values[top_places], _modes[MAX_MODES], _arrows[2];
            bn::vector<bn::sprite_ptr, top_places * 2 + 3 + MODE_BAR_SPRITES> _pictures;
            int _mine = -1, _t = 0;

            static int open_pages(int game_id)
            {
                int pages = 0;

                for(const score_page& page : PAGES)
                {
                    pages += page.game == game_id && page_open(page);
                }

                return pages;
            }

            // All the game's open levels and modes in a row under the title (decision 0110), arrows at its ends, and the
            // one you're looking at in white on a blue bar.
            void show_modes(const score_page& current)
            {
                constexpr int Y = -55, GAP = 14, PAD = 5, ARROW = 14;
                int width = -GAP;

                for(const score_page& page : PAGES)
                {
                    if(page.game == current.game && page_open(page))
                    {
                        width += text_width(page.name) + GAP;
                    }
                }

                int x = -width / 2;
                int count = 0;
                _arrows[0].set(x - ARROW, Y, "<", text_color::DARK, align::CENTER);
                _arrows[1].set(x + width + ARROW, Y, ">", text_color::DARK, align::CENTER);

                for(const score_page& page : PAGES)
                {
                    if(page.game != current.game || ! page_open(page) || count == MAX_MODES)
                    {
                        continue;
                    }

                    bool here = &page == &current;
                    int w = text_width(page.name);
                    _modes[count++].set(x, Y, page.name, here ? text_color::WHITE : text_color::DARK);

                    if(here)
                    {
                        int left = x - PAD + 8, right = x + w + PAD - 8;       // (the middles of its two ends)
                        add_bar(left, Y, MODE_BAR_FRAME, false);
                        add_bar(right, Y, MODE_BAR_FRAME, true);

                        for(int middle = left + 8; middle < right; middle += 16)
                        {
                            add_bar(bn::min(middle, right - 8), Y, MODE_BAR_FRAME + 1, false);
                        }
                    }

                    x += w + GAP;
                }
            }

            void add_bar(int x, int y, int frame, bool flip)
            {
                if(bn::optional<bn::sprite_ptr> bar = bn::sprite_items::score_medals.create_sprite_optional(x, y, frame);
                   bar && ! _pictures.full())
                {
                    bar->set_bg_priority(0);
                    bar->set_z_order(1);        // (behind its text)
                    bar->set_horizontal_flip(flip);
                    _pictures.push_back(bn::move(*bar));
                }
            }
        };

        // The page a game opens on: the last one in its row with a score (Endless or Ma Long, else the hardest level, as in
        // the list), else its first. -1 if they're all still hidden (Snow Dash before the skis, Winter Derby before the bells).
        int first_page(int game_id)
        {
            int first = -1;
            int scored = -1;

            for(int i = 0; i < PAGE_COUNT; ++i)
            {
                if(PAGES[i].game == game_id && page_open(PAGES[i]))
                {
                    first = first < 0 ? i : first;
                    scored = entry_at(PAGES[i], 0).score > 0 ? i : scored;
                }
            }

            return scored < 0 ? first : scored;
        }

        // Left / Right: the game's next or previous page, round and round.
        int next_page(int page, int step)
        {
            int game_id = PAGES[page].game;

            do
            {
                page = (page + step + PAGE_COUNT) % PAGE_COUNT;
            }
            while(PAGES[page].game != game_id || ! page_open(PAGES[page]));

            return page;
        }

        // A game's top 5s. Returns the game shown last, or -1 if Start closed everything.
        int show_boards(int game_id)
        {
            SB_DEV_ONLY(++g_dev_high_scores_details;)
            board_view view;
            int page = first_page(game_id);
            int shown = -1;
            int result = -2;

            while(result == -2)
            {
                if(shown != page)
                {
                    shown = page;
                    bn::string<48> title("{ ");
                    title.append(game(PAGES[page].game).title);
                    title.append(" {");
                    SB_EV("high scores page ", page, " ", game(PAGES[page].game).title, " ", PAGES[page].name);
                    view.show(PAGES[page], title, "Up/Down: Other games   B: Back", -1);
                }

                update();

                if(bn::keypad::start_pressed())
                {
                    result = -1;
                }
                else if(bn::keypad::a_pressed() || bn::keypad::b_pressed())
                {
                    result = PAGES[page].game;
                }
                else if(bn::keypad::left_pressed() || bn::keypad::right_pressed())
                {
                    page = next_page(page, bn::keypad::left_pressed() ? -1 : 1);
                }
                else if(bn::keypad::up_pressed() || bn::keypad::down_pressed())
                {
                    int step = bn::keypad::up_pressed() ? GAME_COUNT - 1 : 1;
                    int next = PAGES[page].game;

                    do
                    {
                        next = (next + step) % GAME_COUNT;
                    }
                    while(first_page(next) < 0);

                    page = first_page(next);
                }

                if(page != shown)
                {
                    sfx(bn::sound_items::sfx_select);
                }
            }

            view.clear();
            panel_clear();
            update();
            return result;
        }
    }

    bool high_scores_screen()
    {
        bool back = true;
        SB_DEV_ONLY(++g_dev_high_scores_opened;)
        constexpr int LEFT_X = -108, RIGHT_X = 108, TOP_Y = -44, ROW = 15;
        label title, footer, names[GAME_COUNT], records[GAME_COUNT];
        int cursor = 0;

        auto draw_name = [&](int row) {
            names[row].set(LEFT_X, TOP_Y + row * ROW, game(row).title, row == cursor ? text_color::BLUE : text_color::DARK);
        };

        auto draw_list = [&]() {
            panel(0, 0, 30, 20);
            title.set(0, -66, "{ High Scores {", text_color::BLUE, align::CENTER);
            footer.set(0, 66, "A: Top 5   B: Close", text_color::DARK, align::CENTER);

            for(int row = 0; row < GAME_COUNT; ++row)
            {
                draw_name(row);
                bn::string<40> text = best_record_text(row, true);
                int first = first_page(row);

                // Snowball Fight shows its Endless record once there is one (decision 0110; the doormat and the guides keep
                // the hardest level). A game with only a score in another mode (Winter Derby's Cross-country): that one.
                if(first >= 0 && (text.empty() || PAGES[first].board == score_board::SNOWBALL))
                {
                    const score_page& page = PAGES[first];

                    if(top_entry entry = entry_at(page, 0); entry.score > 0)
                    {
                        text = page.name;
                        text.append(" ");
                        text.append(to_text(entry.score));      // (no "hits": the name wouldn't fit next to it)
                        text.append("  ");
                        text.append(character_name(entry.character));
                    }
                }

                if(text_width(game(row).title) + 4 + text_width(text) > RIGHT_X - LEFT_X)
                {
                    // Too wide next to the name: without who got it (the top 5 says).
                    for(int c = text.size() - 2; c > 0; --c)
                    {
                        if(text[c] == ' ' && text[c + 1] == ' ')
                        {
                            text.resize(c);
                            break;
                        }
                    }
                }

                records[row].set(RIGHT_X, TOP_Y + row * ROW, text.empty() ? bn::string_view("---") : bn::string_view(text),
                                 text.empty() ? text_color::GREY : text_color::RED, align::RIGHT);
            }
        };

        auto clear_list = [&]() {
            title.clear();
            footer.clear();

            for(int row = 0; row < GAME_COUNT; ++row)
            {
                names[row].clear();
                records[row].clear();
            }
        };

        draw_list();
        update();

        while(! bn::keypad::b_pressed())
        {
            if(bn::keypad::start_pressed())
            {
                back = false;
                break;
            }

            if(bn::keypad::a_pressed() && first_page(cursor) < 0)
            {
                sfx(bn::sound_items::sfx_bump);      // (nothing to see yet)
            }
            else if(bn::keypad::a_pressed())
            {
                sfx(bn::sound_items::sfx_confirm);
                clear_list();
                int shown = show_boards(cursor);

                if(shown < 0)
                {
                    back = false;
                    break;
                }

                sfx(bn::sound_items::sfx_back);
                cursor = shown;
                draw_list();
            }
            else if(bn::keypad::up_pressed() || bn::keypad::down_pressed())
            {
                int old = cursor;
                cursor = (cursor + (bn::keypad::up_pressed() ? GAME_COUNT - 1 : 1)) % GAME_COUNT;
                sfx(bn::sound_items::sfx_select);
                draw_name(old);
                draw_name(cursor);
            }

            update();
        }

        sfx(bn::sound_items::sfx_back);
        clear_list();
        panel_clear();
        return back;
    }

    void show_top5_place()
    {
        int place = last_top_place();
        score_board board = last_top_board();
        clear_last_top_place();

        if(place < 0)
        {
            return;
        }

        constexpr bn::string_view TITLES[top_places] = { "{ New high score! {", "{ 2nd place! {", "{ 3rd place! {",
                                                         "4th place!", "5th place!" };

        for(const score_page& page : PAGES)
        {
            if(page.board == board)
            {
                board_view view;
                view.show(page, TITLES[place], "A: OK", place);
                sfx(place == 0 ? bn::sound_items::sfx_record : bn::sound_items::sfx_point);
                SB_EV("top5 shown board ", int(board), " place ", place + 1);

                // (Half a second first, so a press from the game doesn't skip it.)
                for(int t = 0; t < 30 || ! (bn::keypad::a_pressed() || bn::keypad::b_pressed() ||
                                            bn::keypad::start_pressed()); ++t)
                {
                    if(t == 20)
                    {
                        SB_SHOT("top5_place");
                    }

#if defined(SBT_CORE_GAME)
                    if(t > 60)
                    {
                        break;      // (bots don't press A here)
                    }
#endif
                    view.step();
                    update();
                }

                sfx(bn::sound_items::sfx_select);
                view.clear();
                panel_clear();
                update();
                return;
            }
        }
    }

    // ------------------------------------------------------------------------------------------ "New high score!"
    namespace
    {
        constexpr int BANNER_FRAMES = 130;
    }

    void new_best_banner::start(int best)
    {
#ifdef SBT_CORE_BEST
        best = SBT_CORE_BEST;
#endif
        _best = best;
        _told = best <= 0;
        _t = 0;
        _label.clear();
    }

    void new_best_banner::update(int score, int x, int y)
    {
        if(! _told && score > _best)
        {
            _told = true;
            _t = BANNER_FRAMES;
            sfx(bn::sound_items::sfx_record);
            SB_EV("new high score ", score, " beats ", _best);
        }

        if(_t <= 0)
        {
            return;
        }

        constexpr int drop[] = { 30, 20, 11, 4, -2, -1, 0 };
        int f = BANNER_FRAMES - _t;
        --_t;

        if(_t == 0)
        {
            _label.clear();
        }
        else if(f < 14)
        {
            if(f % 2 == 0)
            {
                _label.set(x, y + drop[f / 2], "{ New high score! {", text_color::YELLOW, align::CENTER);
            }
        }
        else if(_t < 30)
        {
            _label.set_visible((_t / 4) % 2 == 0);
        }

        if(f == 40)
        {
            SB_SHOT("new_high_score");
        }
    }

    void new_best_banner::clear()
    {
        _t = 0;
        _label.clear();
    }

    void new_best_banner::set_visible(bool visible)
    {
        _label.set_visible(visible);
    }
}
