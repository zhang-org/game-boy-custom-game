// The story ending: the star on the big tree, the group photo and the end credits (sb_ending.h).
#include "sb_ending.h"

#include "bn_bg_palette_ptr.h"
#include "bn_bg_palettes.h"
#include "bn_color.h"
#include "bn_keypad.h"
#include "bn_math.h"
#include "bn_optional.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_palette_ptr.h"
#include "bn_sprite_palettes.h"
#include "bn_sprite_ptr.h"
#include "bn_sprite_text_generator.h"
#include "bn_string_view.h"
#include "bn_vector.h"

#include "bn_music_items.h"
#include "bn_regular_bg_items_ending_ground.h"
#include "bn_regular_bg_items_ending_sky.h"
#include "bn_regular_bg_items_ending_tree.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_title_camera.h"
#include "bn_sprite_items_world_ornaments.h"
#include "bn_sprite_palette_items_font_pal_white.h"
#include "bn_sprite_palette_items_font_pal_yellow.h"

#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_core.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_scenes.h"
#include "sb_snow.h"
#include "sb_text.h"

namespace sb
{
    namespace
    {
        // ================================================================================================
        // THE END CREDITS: edit this table. One entry per line, from top to bottom:
        //   TITLE    big first line (yellow, a little extra space after it)
        //   HEADING  a heading (yellow), e.g. "Music"
        //   TEXT     a normal line (white): names, thanks, ...
        //   GAP      an empty line
        //   CAST     everyone in character select's order (character_order), one line each with their picture (no text needed)
        //   LAST     the last line: it stops in the middle of the screen, then the credits end
        // Lines are at most ~30 characters (the screen is 240 px wide). Font icons: '{' star, '@' heart,
        // '}' music note, '|' present, '~' snowflake (sb_text.h).
        // ================================================================================================
        enum class credit
        {
            TITLE, HEADING, TEXT, GAP, CAST, LAST
        };

        struct credit_line
        {
            credit kind;
            const char* text = "";
        };

        constexpr credit_line credits[] = {
            { credit::TITLE, "~ Christmas Park ~" },
            { credit::TEXT, "A Christmas gift, 2026" },
            { credit::GAP },
            { credit::GAP },
            { credit::HEADING, "Made by" },
            { credit::TEXT, "Adam & Charly" },
            { credit::GAP },
            { credit::GAP },
            { credit::HEADING, "Starring" },
            { credit::CAST },
            { credit::GAP },
            { credit::GAP },
            { credit::GAP },
            { credit::GAP },
            { credit::LAST, "Thanks for playing! @" },
        };

        // ---- the tree (positions must match tools/art/make_ending.py: ORNAMENTS, STAR) ----
        constexpr int ORNAMENT_SPOTS[GAME_COUNT][2] = {
            { 120, 35 }, { 101, 57 }, { 120, 61 }, { 139, 57 }, { 96, 81 }, { 120, 85 }, { 144, 81 },
        };
        constexpr int STAR_X = 120, STAR_Y = 11;
        constexpr int STAR_FRAME = 22, SPARKLE_FRAME = 23;   // world_ornaments frames
        constexpr int STAR_START_Y = 100;       // where the star starts its flight up (between Adam and Charly)
        constexpr int STAR_FLIGHT = 130;        // frames the star takes to reach the top
        constexpr int ADAM_X = 92, CHARLY_X = 148;   // where Adam and Charly stand by the tree (feet on y 130)
        constexpr int GUIDE_FEET_Y = 130;
        constexpr bn::fixed GUIDE_SPEED = 1.4;
        constexpr bn::fixed CAMERA_SPEED = 1.5;     // the camera walking in before the photo

        // The tree's lights: ending_tree palette colours 1..6 (drawn dark), and the tinsel, 7..8.
        constexpr int LIGHT_INDEX = 1, LIGHT_COUNT = 6, TINSEL_INDEX = 7;
        constexpr bn::color LIGHTS_ON[LIGHT_COUNT] = {
            bn::color(31, 9, 9), bn::color(31, 27, 10), bn::color(11, 21, 31), bn::color(31, 15, 24),
            bn::color(31, 31, 31), bn::color(11, 28, 14),
        };
        constexpr bn::color LIGHTS_DIM[LIGHT_COUNT] = {
            bn::color(22, 7, 8), bn::color(22, 19, 7), bn::color(8, 14, 22), bn::color(22, 10, 17),
            bn::color(21, 21, 23), bn::color(8, 18, 10),
        };
        constexpr bn::color TINSEL_ON[2] = { bn::color(30, 24, 8), bn::color(22, 16, 4) };
        constexpr bn::color TINSEL_SHINE = bn::color(31, 29, 16);
        // Before the lights come on, the scene is a darker blue night (the tree more than the people). The dark
        // lifts by one step a frame when the lights come on: the tree's darkness is steps / 50, the sprites' / 125.
        constexpr bn::color NIGHT = bn::color(1, 2, 8);
        constexpr int NIGHT_STEPS = 25;

        // ---- the credits ----
        constexpr int CREDITS_GROUND_Y = 48;    // centred y of the ground's top edge: lines rise from behind it
        constexpr int LAST_LINE_STOP_Y = -14;   // the last line stops here
        constexpr int PARADE_FEET_Y = 152;
        constexpr int PARADE_GAP = 30;
        constexpr bn::fixed PARADE_SPEED = 0.4;
        constexpr bn::fixed SCROLL_SPEED = 0.3;
        constexpr bn::fixed SCROLL_FAST = 2;

        // Waits count three times faster while A is held (the words go by quicker).
        int wait_step()
        {
            return bn::keypad::a_held() ? 3 : 1;
        }

        struct sparkle
        {
            bn::sprite_ptr sprite;
            bn::fixed x, y, dx, dy;
            int life;
        };

        // Everything on screen in the tree part and the photo: the tree, its ornaments, star, lights, sparkles.
        class tree_scene
        {

        public:
            tree_scene() :
                _bg(bn::regular_bg_items::ending_tree.create_bg(0, 0)),
                _snow(20, 1)
            {
                _bg.set_priority(3);

                for(int game = 0; game < GAME_COUNT; ++game)
                {
                    bn::sprite_ptr sprite = bn::sprite_items::world_ornaments.create_sprite(
                                ORNAMENT_SPOTS[game][0] - 120, ORNAMENT_SPOTS[game][1] - 80, game * 3 + 2);
                    sprite.set_bg_priority(3);
                    _ornaments.push_back(sprite);
                }

                _apply_dark();
                darken(_ornaments[0].palette());
            }

            // Keeps this sprite palette in the night's darkness until the lights come on.
            void darken(const bn::sprite_palette_ptr& palette)
            {
                if(_dark > 0 && ! _darkened.full())
                {
                    _darkened.push_back(palette);
                    _apply_dark();
                }
            }

            void add_sparkle(bn::fixed x, bn::fixed y, bn::fixed dx = 0, bn::fixed dy = 0, int life = 14)
            {
                if(_sparkles.full())
                {
                    _sparkles.erase(_sparkles.begin());
                }

                bn::sprite_ptr sprite = bn::sprite_items::world_ornaments.create_sprite(x - 120, y - 80,
                                                                                         SPARKLE_FRAME);
                sprite.set_bg_priority(3);
                sprite.set_z_order(-1);
                _sparkles.push_back({ sprite, x, y, dx, dy, life });
            }

            void glint_ornament(int game)
            {
                add_sparkle(ORNAMENT_SPOTS[game][0] + 4, ORNAMENT_SPOTS[game][1] - 3, 0, 0, 16);
            }

            // The star appears at the start of its flight.
            void show_star(bn::fixed x, bn::fixed y)
            {
                if(! _star)
                {
                    _star = bn::sprite_items::world_ornaments.create_sprite(
                                x - 120, y - 80, STAR_FRAME);
                    _star->set_bg_priority(3);
                    _star->set_z_order(-2);
                }

                _star->set_position(x - 120, y - 80);
            }

            void star_landed()
            {
                show_star(STAR_X, STAR_Y);
                _star_on_top = true;

                for(int i = 0; i < 8; ++i)
                {
                    bn::fixed angle = i * 45 + 22;
                    add_sparkle(STAR_X, STAR_Y, bn::degrees_lut_cos_safe(angle) * 2, bn::degrees_lut_sin_safe(angle) * 2,
                                18);
                }
            }

            void light_up()
            {
                _lit = true;
                _lit_time = 0;
            }

            // One frame: snow, twinkling lights, sparkles. Then sb::update().
            void frame()
            {
                ++_time;
                _snow.update();

                if(_lit)
                {
                    ++_lit_time;
                    bn::bg_palette_ptr palette = _bg.palette();

                    if(_dark > 0)
                    {
                        --_dark;
                        _apply_dark();

                        if(_dark == 0)
                        {
                            _darkened.clear();
                        }
                    }

                    for(int i = 0; i < LIGHT_COUNT; ++i)
                    {
                        // The lights come on one colour after another, then each one blinks now and then.
                        bool on = _lit_time > i * 4;
                        bool dim = on && (_lit_time + i * 23) % 56 < 10;
                        palette.set_color(LIGHT_INDEX + i, ! on ? bn::color(6, 6, 8) : dim ? LIGHTS_DIM[i] :
                                                                                           LIGHTS_ON[i]);
                    }

                    bool shine = (_lit_time / 12) % 4 == 0;
                    palette.set_color(TINSEL_INDEX, shine ? TINSEL_SHINE : TINSEL_ON[0]);
                    palette.set_color(TINSEL_INDEX + 1, TINSEL_ON[1]);

                    // The ornaments glint one after another, again and again.
                    if(_lit_time % 24 == 0)
                    {
                        glint_ornament((_lit_time / 24) % GAME_COUNT);
                    }
                }

                if(_star_on_top)
                {
                    // The golden star sparkles all the time.
                    constexpr int every = 9;

                    if(_time % every == 0)
                    {
                        int k = (_time / every) % 5;
                        bn::fixed angle = k * 72 - 90;
                        add_sparkle(STAR_X + bn::degrees_lut_cos_safe(angle) * 9, STAR_Y + bn::degrees_lut_sin_safe(angle) * 9);
                    }
                }

                for(int i = 0; i < _sparkles.size();)
                {
                    sparkle& s = _sparkles[i];
                    --s.life;

                    if(s.life <= 0)
                    {
                        _sparkles.erase(_sparkles.begin() + i);
                        continue;
                    }

                    s.x += s.dx;
                    s.y += s.dy;
                    s.sprite.set_position(s.x - 120, s.y - 80);
                    s.sprite.set_visible(s.life > 6 || s.life % 2 == 0);
                    ++i;
                }

                update();
            }

            void wait(int frames)
            {
                for(int t = 0; t < frames; t += wait_step())
                {
                    frame();
                }
            }

        private:
            bn::regular_bg_ptr _bg;
            snowfall _snow;
            bn::vector<bn::sprite_ptr, GAME_COUNT> _ornaments;
            bn::optional<bn::sprite_ptr> _star;
            bn::vector<sparkle, 12> _sparkles;
            bn::vector<bn::sprite_palette_ptr, 4> _darkened;
            int _dark = NIGHT_STEPS;
            bool _lit = false;

            void _apply_dark()
            {
                bn::bg_palette_ptr bg_palette = _bg.palette();
                bg_palette.set_fade(NIGHT, bn::fixed(_dark) / 50);

                for(bn::sprite_palette_ptr& palette : _darkened)
                {
                    palette.set_fade(NIGHT, bn::fixed(_dark) / 125);
                }
            }
            bool _star_on_top = false;
            int _time = 0;
            int _lit_time = 0;
        };

        void set_white_fade(bn::fixed intensity)
        {
            bn::bg_palettes::set_fade(bn::color(31, 31, 31), intensity);
            bn::sprite_palettes::set_fade(bn::color(31, 31, 31), intensity);
        }

        // Part 1 and 2: the star, the lights and the group photo.
        void tree_and_photo()
        {
            bn::bg_palettes::set_transparent_color(bn::color(4, 6, 14));
            stop_music();
            tree_scene tree;

            // Adam and Charly come to the tree from both sides.
            bn::optional<bn::sprite_ptr> guides[2];
            bn::fixed guide_x[2] = { -16, 256 };
            constexpr int guide_target[2] = { ADAM_X, CHARLY_X };

            for(int g = 0; g < 2; ++g)
            {
                guides[g] = character_sprite(g).create_sprite(guide_x[g] - 120, GUIDE_FEET_Y - 96, FRAME_SIDE);
                guides[g]->set_bg_priority(2);
                guides[g]->set_z_order(-GUIDE_FEET_Y);
                guides[g]->set_horizontal_flip(g == 1);
                tree.darken(guides[g]->palette());
            }

            auto set_guides = [&](int frame) {
                for(int g = 0; g < 2; ++g)
                {
                    guides[g]->set_tiles(character_sprite(g).tiles_item(), frame);
                    guides[g]->set_horizontal_flip(false);
                }
            };

            label caption;
            auto say = [&](const bn::string_view& text) {
                caption.set(0, 70, text, text_color::DARK, align::CENTER);
            };

            fade_in(30);
            say("All seven ornaments are gold!");

            // Walk in while the ornaments glint one by one.
            for(int t = 0; t < 150; ++t)
            {
                for(int g = 0; g < 2; ++g)
                {
                    bn::fixed target = guide_target[g];

                    if(guide_x[g] != target)
                    {
                        bool right = target > guide_x[g];
                        guide_x[g] += right ? GUIDE_SPEED : -GUIDE_SPEED;

                        if((right && guide_x[g] > target) || (! right && guide_x[g] < target))
                        {
                            guide_x[g] = target;
                        }

                        int step = (t / 6 + g) % 4;
                        int frame = step == 1 ? FRAME_SIDE_WALK_A : step == 3 ? FRAME_SIDE_WALK_B : FRAME_SIDE;
                        guides[g]->set_tiles(character_sprite(g).tiles_item(), frame);
                        guides[g]->set_x(guide_x[g] - 120);
                    }
                    else
                    {
                        guides[g]->set_tiles(character_sprite(g).tiles_item(), FRAME_UP);
                        guides[g]->set_horizontal_flip(false);
                    }
                }

                if(t >= 20 && t % 16 == 4 && (t - 20) / 16 < GAME_COUNT)
                {
                    tree.glint_ornament((t - 20) / 16);
                    sfx(bn::sound_items::sfx_select);
                }

                tree.frame();
            }

            set_guides(FRAME_UP);
            tree.wait(30);

            // (Watched again in a save that saw the ending before v0.7, with presents still hidden: not this line.)
            if(progress::presents_left() == 0)
            {
                say("And all ten presents are back!");
                tree.wait(100);
            }

            say("Now the golden star on top!");
            set_guides(FRAME_DOWN);
            tree.wait(60);
            set_guides(FRAME_UP);
            tree.wait(20);

            // Together they toss the star up to the top of the tree.
            set_guides(FRAME_CHEER);
            sfx(bn::sound_items::sfx_whoosh);

            for(int t = 0; t <= STAR_FLIGHT; ++t)
            {
                bn::fixed p = bn::fixed(t) / STAR_FLIGHT;
                bn::fixed rise = 1 - (1 - p) * (1 - p);
                bn::fixed x = STAR_X + bn::degrees_lut_sin_safe(p * 540) * (1 - p) * 34;     // around the tree
                bn::fixed y = STAR_START_Y - (STAR_START_Y - STAR_Y) * rise;
                tree.show_star(x, y);

                if(t % 5 == 0 && t < STAR_FLIGHT - 5)
                {
                    tree.add_sparkle(x + rand_range(-3, 3), y + 6 + rand_range(0, 3), 0, bn::fixed(0.3), 16);
                }

                if(t == 40)
                {
                    set_guides(FRAME_UP);
                }

                tree.frame();
            }

            // It lands: a flash, and the tree lights up.
            tree.star_landed();
            sfx(bn::sound_items::sfx_hb_perfect);
            play_jingle(bn::music_items::jingle_record);
            tree.light_up();
            say("The big tree lights up!");

            for(int t = 0; t <= 24; ++t)
            {
                set_white_fade(t < 4 ? bn::fixed(t) / 6 : bn::max(bn::fixed(0), bn::fixed(0.5) - bn::fixed(t - 4) / 40));
                tree.frame();
            }

            set_white_fade(0);

            for(int t = 0; t < 170; t += wait_step())
            {
                bool up = (t / 16) % 2 == 0;
                guides[0]->set_tiles(character_sprite(0).tiles_item(), up ? FRAME_CHEER : FRAME_DOWN);
                guides[1]->set_tiles(character_sprite(1).tiles_item(), up ? FRAME_DOWN : FRAME_CHEER);
                tree.frame();
            }

            set_guides(FRAME_DOWN);
            say("Everyone, come for a photo!");
            tree.wait(90);
            caption.clear();

            // The camera on its tripod toddles in from the right to where the photo needs it.
            {
                constexpr int camera_y = group_photo::CAMERA_FEET_Y - 96;
                bn::fixed camera_x = 256 + 16;
                bn::sprite_ptr camera = bn::sprite_items::title_camera.create_sprite(camera_x - 120, camera_y);
                camera.set_bg_priority(2);
                camera.set_z_order(-group_photo::CAMERA_FEET_Y);

                for(int t = 0; camera_x > group_photo::CAMERA_X; ++t)
                {
                    camera_x = bn::max(bn::fixed(group_photo::CAMERA_X), camera_x - CAMERA_SPEED);
                    bool hop = camera_x > group_photo::CAMERA_X && (t / 5) % 2 == 1;
                    camera.set_position(camera_x - 120, camera_y - (hop ? 1 : 0));
                    tree.frame();
                }

                tree.wait(10);
            }

            // Part 2: the group photo (the same as on the title screen). Adam and Charly are already here,
            // and its camera takes the place of the one that just walked in.
            play_music(bn::music_items::map_song);
            guides[0].reset();
            guides[1].reset();
            group_photo photo;
            photo.set_start_x(0, ADAM_X);
            photo.set_start_x(1, CHARLY_X);

            while(photo.update() != group_photo::stage::DONE)
            {
                if(photo.photo_taken())
                {
                    // Saved right away, so switching off during the credits still counts.
                    progress::set_ending_seen();
                }

                tree.frame();
            }

            label merry, christmas;
            merry.set(-62, -50, "Merry", text_color::YELLOW, align::CENTER);
            christmas.set(62, -50, "Christmas!", text_color::YELLOW, align::CENTER);
            sfx(bn::sound_items::sfx_confirm);

            for(int t = 0; t < 330; t += wait_step())
            {
                photo.bounce(t);
                tree.frame();
            }

            fade_out(40);
            merry.clear();
            christmas.clear();
        }

        // ---- part 3: the credits ----

        struct credit_row
        {
            const char* text;
            credit kind;
            int character;      // CAST rows: who
            int cast;           // ... and their place in character_order
            int y;              // top of the row in "credits space"
        };

        constexpr int row_height(credit kind)
        {
            return kind == credit::TITLE ? 24 : kind == credit::CAST ? 34 : 16;
        }

        struct shown_row
        {
            int row;
            bn::vector<bn::sprite_ptr, 12> sprites;
            bn::optional<bn::sprite_ptr> portrait;
        };

        // can_skip: B or START leaves early (Settings > Credits; the real ending plays them to the end).
        // Returns true if B left them early.
        bool credits_roll(bool can_skip)
        {
            bool back = false;
            bn::vector<credit_row, 64> rows;
            int y = 0;

            for(const credit_line& line : credits)
            {
                if(line.kind == credit::CAST)
                {
                    for(int i = 0; i < character_count && ! rows.full(); ++i)
                    {
                        int who = character_order[i];
                        rows.push_back({ character_name(who), credit::CAST, who, i, y });
                        y += row_height(credit::CAST);
                    }
                }
                else if(! rows.full())
                {
                    rows.push_back({ line.text, line.kind, -1, -1, y });
                    y += row_height(line.kind);
                }
            }

            bn::bg_palettes::set_transparent_color(bn::color(1, 2, 6));
            bn::regular_bg_ptr sky = bn::regular_bg_items::ending_sky.create_bg(0, 0);
            sky.set_priority(3);
            // The ground is in front of the credit lines (they rise from behind it), the family walks on top.
            bn::regular_bg_ptr ground = bn::regular_bg_items::ending_ground.create_bg(0, 0);
            ground.set_priority(0);
            snowfall snow(18, 1);

            // Everyone strolls along the snow at the bottom, in the same order.
            bn::vector<bn::sprite_ptr, character_count> parade;
            bn::fixed parade_x = 0;

            constexpr int loop = PARADE_GAP * character_count;

            // Where person i walks when the parade has gone parade_x pixels.
            auto parade_spot = [&](int i) {
                return ((parade_x.integer() + i * PARADE_GAP) % loop) - loop / 2;
            };

            for(int i = 0; i < character_count; ++i)
            {
                // Already at their spots while the screen fades in.
                bn::sprite_ptr sprite = character_sprite(character_order[i]).create_sprite(parade_spot(i), PARADE_FEET_Y - 96,
                                                                          FRAME_SIDE);
                sprite.set_bg_priority(0);
                sprite.set_z_order(-10);
                parade.push_back(sprite);
            }

            bn::vector<shown_row, 14> shown;
            int next_row = 0;
            bn::fixed scroll = 0;
            const credit_row& last = rows.back();
            bn::fixed scroll_end = last.y + row_height(last.kind) / 2 + CREDITS_GROUND_Y + 16 - LAST_LINE_STOP_Y;
            int hold = 0;

            // Screen (centred) y of the middle of a row.
            auto row_y = [&](const credit_row& row) {
                return CREDITS_GROUND_Y + 16 + row.y + row_height(row.kind) / 2 - scroll;
            };

            bn::sprite_text_generator& generator = text_generator();
            play_music(bn::music_items::map_song);
            fade_in(30);

            for(int t = 0; ; ++t)
            {
                // Show the rows that have come up to the ground, drop the ones gone off the top.
                while(next_row < rows.size() && row_y(rows[next_row]) < CREDITS_GROUND_Y + 24 && ! shown.full())
                {
                    const credit_row& row = rows[next_row];
                    shown_row s;
                    s.row = next_row;
                    bn::fixed ry = row_y(row);

                    if(row.text && row.text[0])
                    {
                        bool yellow = row.kind == credit::TITLE || row.kind == credit::HEADING;
                        generator.set_palette_item(yellow ? bn::sprite_palette_items::font_pal_yellow :
                                                            bn::sprite_palette_items::font_pal_white);
                        generator.set_bg_priority(1);
                        generator.set_center_alignment();
                        int text_x = 0;

                        if(row.kind == credit::CAST)
                        {
                            text_x = (row.cast % 2 == 0) ? 10 : -10;
                        }

                        generator.generate(text_x, ry, row.text, s.sprites);
                        generator.set_left_alignment();
                        generator.set_bg_priority(0);
                    }

                    if(row.kind == credit::CAST)
                    {
                        // The picture stands on the left for every other name, on the right for the rest.
                        int half = text_width(row.text) / 2;
                        bool left = row.cast % 2 == 0;
                        int px = left ? 10 - half - 14 : -10 + half + 14;
                        s.portrait = character_sprite(row.character).create_sprite(px, ry, FRAME_DOWN);
                        s.portrait->set_bg_priority(1);
                    }

                    shown.push_back(bn::move(s));
                    ++next_row;
                }

                for(int i = 0; i < shown.size();)
                {
                    shown_row& s = shown[i];
                    bn::fixed ry = row_y(rows[s.row]);

                    if(ry < -100)
                    {
                        shown.erase(shown.begin() + i);
                        continue;
                    }

                    for(bn::sprite_ptr& sprite : s.sprites)
                    {
                        sprite.set_y(ry);
                    }

                    if(s.portrait)
                    {
                        // A little hop now and then.
                        int c = rows[s.row].character;
                        int beat = (t + c * 13) % 90;
                        s.portrait->set_y(ry - (beat < 8 ? 2 : 0));
                        s.portrait->set_tiles(character_sprite(c).tiles_item(), beat < 8 ? FRAME_CHEER : FRAME_DOWN);
                    }

                    ++i;
                }

                // The family: walking along, until the end, when they stop and cheer.
                bool ending = scroll >= scroll_end;

                if(! ending)
                {
                    parade_x += PARADE_SPEED;
                }

                for(int i = 0; i < character_count; ++i)
                {
                    parade[i].set_x(parade_spot(i));

                    if(ending)
                    {
                        bool up = ((hold / 16) + i) % 2 == 0;
                        parade[i].set_tiles(character_sprite(character_order[i]).tiles_item(), up ? FRAME_CHEER : FRAME_DOWN);
                    }
                    else
                    {
                        int step = (t / 8 + i) % 4;
                        int frame = step == 1 ? FRAME_SIDE_WALK_A : step == 3 ? FRAME_SIDE_WALK_B : FRAME_SIDE;
                        parade[i].set_tiles(character_sprite(character_order[i]).tiles_item(), frame);
                    }
                }

                if(ending)
                {
                    hold += wait_step();

                    if(hold >= 300)
                    {
                        break;
                    }
                }
                else
                {
                    scroll = bn::min(scroll_end, scroll + (bn::keypad::a_held() ? SCROLL_FAST : SCROLL_SPEED));
                }

                if(can_skip && (bn::keypad::b_pressed() || bn::keypad::start_pressed()))
                {
                    back = bn::keypad::b_pressed();
                    break;
                }

                snow.update();
                update();
            }

            fade_out(60);
            stop_music();
            return back;
        }
    }

    void play_ending()
    {
        tree_and_photo();
        credits_roll(false);    // ends faded to black, with everything released
        update();               // Butano frees the last VRAM at the next frame
    }

    bool play_credits()
    {
        bool back = credits_roll(true);     // only the credits: no progress is read or changed
        update();
        return back;
    }
}
