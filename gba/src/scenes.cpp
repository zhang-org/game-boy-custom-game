// Title screen, the save files and character select, and the group photo they share with the ending.
#include "bn_bg_palette_ptr.h"
#include "bn_bg_palettes.h"
#include "bn_color.h"
#include "bn_fixed_point.h"
#include "bn_keypad.h"
#include "bn_optional.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_palettes.h"
#include "bn_sprite_text_generator.h"
#include "bn_sprite_ptr.h"
#include "bn_string.h"
#include "bn_vector.h"

#include "bn_music_items.h"
#include "bn_regular_bg_items_title_frame.h"
#include "bn_regular_bg_items_title_logo.h"
#include "bn_regular_bg_items_title_scene.h"
#include "bn_sprite_items_select_frame.h"
#include "bn_sprite_items_title_camera.h"
#include "bn_sprite_items_world_ornaments.h"
#include "bn_sprite_palette_items_font_pal_yellow.h"
#include "bn_sound_items.h"

#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_core.h"
#ifdef SB_DEV
    #include "sb_dev.h"
#endif
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_scenes.h"
#include "sb_snow.h"
#include "sb_text.h"
#include "sb_ui.h"

namespace sb
{
    namespace
    {
        // ---- the opening scene: the family gathers by the big tree for a group photo ----
        // The game's NAME is a picture: tools/art/game_title.txt + tools/art/make_ui.py make it (title_logo).
        constexpr int TITLE_LOGO_Y = 40;        // where the name rests (screen centre = 0)
        constexpr int WALK_DELAY = 9;           // frames between one person and the next starting to walk in
        constexpr int COUNTDOWN_BEAT = 36;      // frames per "3", "2", "1"
        constexpr bn::fixed WALK_SPEED = 1.6;
        constexpr int COUNTDOWN_X = 208, COUNTDOWN_Y = 110;   // middle of the "3", "2", "1": above the camera

        // The title tree (tools/art/make_title.py) is always the same, fully decorated tree with presents under it:
        // it does not show progress (decision 0036). title_scene palette entries 1-3 are its three groups of
        // lights (TREE_LIGHTS there, drawn lit); they take turns to dim, so the lights chase round the tree.
        constexpr int TREE_LIGHT_FIRST = 1, TREE_LIGHT_GROUPS = 3, TREE_LIGHT_STEP = 14;   // frames per step
        constexpr bn::color TREE_LIGHT_ON[TREE_LIGHT_GROUPS] = {
            bn::color(31, 26, 11), bn::color(31, 10, 9), bn::color(11, 25, 31)
        };
        constexpr bn::color TREE_LIGHT_DIM[TREE_LIGHT_GROUPS] = {
            bn::color(18, 14, 5), bn::color(18, 5, 5), bn::color(5, 13, 18)
        };
        // Where a sparkle twinkles in turn (screen pixels, top-left 0, 0): the star, then four baubles' shine.
        // Must match TITLE_SHINY in make_title.py.
        constexpr int TITLE_SHINY_SPOTS[][2] = { { 120, 42 }, { 107, 64 }, { 131, 72 }, { 101, 80 }, { 140, 84 } };
        constexpr int TITLE_SHINY_COUNT = sizeof(TITLE_SHINY_SPOTS) / sizeof(TITLE_SHINY_SPOTS[0]);
        constexpr int SPARKLE_FRAME = 23;       // world_ornaments frame

        void set_flash(bn::fixed intensity)
        {
            bn::bg_palettes::set_fade(bn::color(31, 31, 31), intensity);
            bn::sprite_palettes::set_fade(bn::color(31, 31, 31), intensity);
        }

        enum class stage
        {
            PHOTO, TITLE
        };
    }

    // ---- the group photo (sb_scenes.h) ----

    group_photo::group_photo() :
        _camera(bn::sprite_items::title_camera.create_sprite(CAMERA_X - 120, CAMERA_FEET_Y - 96))
    {
        for(int i = 0; i < character_count; ++i)
        {
            bool from_left = i % 2 == 0;
            bn::fixed start_x = from_left ? -24 : 264;
            bn::sprite_ptr sprite = character_sprite(i).create_sprite(start_x - 120, slot_y(i) - 96, FRAME_SIDE);
            sprite.set_bg_priority(2);
            sprite.set_z_order(-slot_y(i));
            sprite.set_horizontal_flip(! from_left);
            _family.push_back({ sprite, start_x });
        }

        _camera.set_bg_priority(2);
        _camera.set_z_order(-152);
    }

    void group_photo::set_start_x(int character, bn::fixed x)
    {
        // Standing there facing the camera; they turn to the side when they start walking to their slot.
        member& p = _family[character];
        p.x = x;
        p.sprite.set_x(x - 120);
        p.sprite.set_tiles(character_sprite(character).tiles_item(), FRAME_DOWN);
        p.sprite.set_horizontal_flip(false);
    }

    void group_photo::_show_countdown(const char* number)
    {
        // Big (double size) and yellow, just above the camera, so it reads well over the snow.
        constexpr int x = COUNTDOWN_X - 120, y = COUNTDOWN_Y - 80;
        _countdown.clear();
        bn::sprite_text_generator& generator = text_generator();
        generator.set_palette_item(bn::sprite_palette_items::font_pal_yellow);
        generator.set_bg_priority(0);
        generator.set_center_alignment();
        generator.generate(x, y, number, _countdown);
        generator.set_left_alignment();

        if(! _countdown_mat)
        {
            _countdown_mat = bn::sprite_affine_mat_ptr::create();
            _countdown_mat->set_scale(2);
        }

        for(bn::sprite_ptr& sprite : _countdown)
        {
            // Every sprite scales around its own middle: move it so the text grows around (x, y) instead.
            sprite.set_position(sprite.x() * 2 - x, sprite.y() * 2 - y);
            sprite.set_affine_mat(*_countdown_mat);
        }
    }

    void group_photo::_show_frame()
    {
        if(! _photo_frame)
        {
            _photo_frame = bn::regular_bg_items::title_frame.create_bg(0, 0);
            _photo_frame->set_priority(2);
        }
    }

    void group_photo::finish()
    {
        for(int i = 0; i < character_count; ++i)
        {
            _family[i].x = slot_x(i);
            _family[i].sprite.set_x(_family[i].x - 120);
            _family[i].sprite.set_horizontal_flip(false);
        }

        set_flash(0);
        _countdown.clear();
        _camera.set_tiles(bn::sprite_items::title_camera.tiles_item(), 0);
        _show_frame();
        _now = stage::DONE;
    }

    void group_photo::bounce(int time)
    {
        for(int i = 0; i < character_count; ++i)
        {
            bool up = ((time / 20) + i) % 2 == 0;
            _family[i].sprite.set_tiles(character_sprite(i).tiles_item(), up ? FRAME_CHEER : FRAME_DOWN);
        }
    }

    group_photo::stage group_photo::update()
    {
        ++_stage_time;

        switch(_now)
        {
        case stage::WALK:
        {
            bool all_there = true;

            for(int i = 0; i < character_count; ++i)
            {
                member& p = _family[i];

                if(_stage_time < i * WALK_DELAY)
                {
                    all_there = false;
                    continue;
                }

                bn::fixed target = slot_x(i);

                if(p.x != target)
                {
                    all_there = false;
                    bool right = target > p.x;
                    p.x += right ? WALK_SPEED : -WALK_SPEED;

                    if((right && p.x > target) || (! right && p.x < target))
                    {
                        p.x = target;
                    }

                    int step = (_stage_time / 6 + i) % 4;
                    int frame = step == 1 ? FRAME_SIDE_WALK_A : step == 3 ? FRAME_SIDE_WALK_B : FRAME_SIDE;
                    p.sprite.set_tiles(character_sprite(i).tiles_item(), frame);
                    p.sprite.set_horizontal_flip(! right);
                    p.sprite.set_x(p.x - 120);
                }
                else
                {
                    p.sprite.set_tiles(character_sprite(i).tiles_item(), FRAME_DOWN);
                    p.sprite.set_horizontal_flip(false);
                }
            }

            if(all_there)
            {
                _now = stage::POSE;
                _stage_time = 0;
            }

            break;
        }

        case stage::POSE:
            if(_stage_time == 30)
            {
                _now = stage::COUNT;
                _stage_time = 0;
            }

            break;

        case stage::COUNT:
        {
            int beat = _stage_time / COUNTDOWN_BEAT;

            if(_stage_time % COUNTDOWN_BEAT == 1 && beat < 3)
            {
                static const char* const numbers[3] = { "3", "2", "1" };
                _show_countdown(numbers[beat]);
                sfx(bn::sound_items::sfx_countdown);
            }

            if(_stage_time >= 3 * COUNTDOWN_BEAT + 6)
            {
                _countdown.clear();
                _now = stage::FLASH;
                _stage_time = 0;
            }

            break;
        }

        case stage::FLASH:
            // A bright white flash; at its brightest the picture is taken.
            if(_stage_time <= 3)
            {
                set_flash(bn::fixed(_stage_time) / 3);
            }

            if(_stage_time == 3)
            {
                sfx(bn::sound_items::sfx_record);
                _camera.set_tiles(bn::sprite_items::title_camera.tiles_item(), 1);

                for(int i = 0; i < character_count; ++i)
                {
                    _family[i].sprite.set_tiles(character_sprite(i).tiles_item(), FRAME_CHEER);
                }

                _photo_frame = bn::regular_bg_items::title_frame.create_bg(0, 0);
                _photo_frame->set_priority(2);
            }
            else if(_stage_time > 8)
            {
                set_flash(bn::max(bn::fixed(0), bn::fixed(1) - bn::fixed(_stage_time - 8) / 26));
            }

            if(_stage_time == 12)
            {
                _camera.set_tiles(bn::sprite_items::title_camera.tiles_item(), 0);
            }

            if(_stage_time >= 36)
            {
                set_flash(0);
                _now = stage::DONE;
                _stage_time = 0;
            }

            break;

        default:
            break;
        }

        return _now;
    }

    // ---- the title screen ----

#ifdef SB_DEV
    // Dev ROM: L+R+Start on the title closes it and opens the dev menu (sb_dev.h) as its own screen, then the
    // title comes back (without the group photo) unless a scenario was picked: then main() goes straight to
    // the map. The title itself is the same function as in the normal build, under another name.
    namespace
    {
        bool g_dev_menu_requested = false;
        bool g_dev_skip_photo = false;
    }

    void title_scene_body();

    void title_scene()
    {
        while(true)
        {
            g_dev_menu_requested = false;
            title_scene_body();

            if(! g_dev_menu_requested)
            {
                return;
            }

            update();       // Butano frees the title's backgrounds at the next frame
            // Leak check as on the map (open_menu() logs "EV scene devmenu" itself): scene_end() checks after the
            // next update(), so that frame runs before the title or the map builds again.
            SB_SCENE_BEGIN("devmenu");
            dev::open_menu(false);
            SB_SCENE_END();
            update();

            if(dev::scenario_pending())
            {
                return;
            }

            g_dev_skip_photo = true;
        }
    }

    #define SB_TITLE_SCENE title_scene_body
#else
    #define SB_TITLE_SCENE title_scene
#endif

    void SB_TITLE_SCENE()
    {
        SB_SCENE("title");
        bn::bg_palettes::set_transparent_color(bn::color(4, 6, 14));
        bn::regular_bg_ptr scene = bn::regular_bg_items::title_scene.create_bg(0, 0);
        scene.set_priority(3);
        // The name is 256 px tall and wraps around, so it waits invisible and starts just above the screen.
        bn::regular_bg_ptr logo = bn::regular_bg_items::title_logo.create_bg(0, -10);
        logo.set_visible(false);
        logo.set_priority(1);
        snowfall snow(24, 1);
        play_music(bn::music_items::map_song);

        group_photo photo;

        label subtitle, press;
        // After the ending (sb_ending.h): a little "All gold!" note under the family. (The tree itself is the
        // same for everybody.)
        bool completed = progress::ending_seen();
        label completed_note;

        // A sparkle that visits the star and some baubles in turn (after the photo).
        bn::optional<bn::sprite_ptr> twinkle;
        int twinkle_spot = 0;

        auto twinkle_at = [](int spot) {
            return bn::fixed_point(TITLE_SHINY_SPOTS[spot][0] - 120, TITLE_SHINY_SPOTS[spot][1] - 80);
        };

        // The lights chase round the tree from the start: one group of three is dim at a time.
        auto set_lights = [&](int step) {
            bn::bg_palette_ptr palette = scene.palette();

            for(int g = 0; g < TREE_LIGHT_GROUPS; ++g)
            {
                palette.set_color(TREE_LIGHT_FIRST + g, g == step % TREE_LIGHT_GROUPS ? TREE_LIGHT_DIM[g] :
                                                                                         TREE_LIGHT_ON[g]);
            }
        };

        int light_time = 0;
        set_lights(0);
        SB_EV("title tree");
        fade_in();

        stage now = stage::PHOTO;
        int stage_time = 0;
        bn::fixed logo_y = -10;
        bn::fixed logo_speed = 0;
        bool done = false;

        auto show_subtitle = [&]() {
            subtitle.set(0, -22, "Christmas Mini Games", text_color::YELLOW, align::CENTER);

            if(completed && completed_note.empty())
            {
                completed_note.set(-103, 70, "{All gold!", text_color::YELLOW);
            }

            if(! twinkle)
            {
                twinkle = bn::sprite_items::world_ornaments.create_sprite(twinkle_at(0), SPARKLE_FRAME);
                twinkle->set_bg_priority(2);
                twinkle->set_z_order(-200);
                twinkle->set_visible(false);
            }
        };

        // Jumps straight to the end of the opening (pressing START during the intro).
        auto finish_intro = [&]() {
            photo.finish();
            logo_y = TITLE_LOGO_Y;
            logo_speed = 0;
            logo.set_visible(true);
            logo.set_y(logo_y);
            now = stage::TITLE;
            stage_time = 100;
            show_subtitle();
        };

#ifdef SB_DEV
        // Back from the dev menu: straight to "Press START". The build commit shows in the bottom-left corner
        // (left of the family; above "All gold!" once the ending was seen). The dev menu shows the date too.
        label dev_stamp;
        dev_stamp.set(-114, completed ? 54 : 60, dev::build_commit(), text_color::WHITE);    // clear of the frame

        if(g_dev_skip_photo)
        {
            g_dev_skip_photo = false;
            finish_intro();
        }
#endif

        while(! done)
        {
            ++stage_time;

            switch(now)
            {
            case stage::PHOTO:
                if(photo.update() == group_photo::stage::DONE)
                {
                    now = stage::TITLE;
                    stage_time = 0;
                    logo_speed = 0;
                    logo.set_y(logo_y);
                    logo.set_visible(true);
                    sfx(bn::sound_items::sfx_whoosh);
                }

                break;

            case stage::TITLE:
                // The name drops in from the top and bounces once.
                if(logo_y < TITLE_LOGO_Y || logo_speed != 0)
                {
                    logo_speed += bn::fixed(0.4);
                    logo_y += logo_speed;

                    if(logo_y >= TITLE_LOGO_Y)
                    {
                        logo_y = TITLE_LOGO_Y;
                        logo_speed = logo_speed > 3 ? -logo_speed / 3 : bn::fixed(0);

                        if(logo_speed == 0)
                        {
                            show_subtitle();
                        }
                    }

                    logo.set_y(logo_y);
                }
                else
                {
                    if(stage_time % 60 == 0)
                    {
                        press.set(0, 70, "Press START", text_color::WHITE, align::CENTER);
                    }
                    else if(stage_time % 60 == 40)
                    {
                        press.clear();
                    }

                    // Everybody bounces happily.
                    photo.bounce(stage_time);
                }

                if(twinkle)
                {
                    // Every 70 frames on the next shiny thing, for 12 frames.
                    if(stage_time % 70 == 0)
                    {
                        twinkle_spot = (twinkle_spot + 1) % TITLE_SHINY_COUNT;
                        twinkle->set_position(twinkle_at(twinkle_spot));
                    }

                    twinkle->set_visible(stage_time % 70 < 12);
                }

                break;

            default:
                break;
            }

            if(++light_time % TREE_LIGHT_STEP == 0)
            {
                set_lights(light_time / TREE_LIGHT_STEP);
            }

            snow.update();
            update();

#ifdef SB_DEV
            if(bn::keypad::start_pressed() && bn::keypad::l_held() && bn::keypad::r_held())
            {
                g_dev_menu_requested = true;
                break;
            }
#endif

            if(bn::keypad::start_pressed() || bn::keypad::a_pressed())
            {
                if(now == stage::TITLE)
                {
                    sfx(bn::sound_items::sfx_confirm);
                    done = true;
                }
                else
                {
                    finish_intro();
                }
            }
        }

        fade_out();
        press.clear();
        subtitle.clear();
        completed_note.clear();
    }

    // ------------------------------------------------------------------------ the save files (decision 0089)
    namespace
    {
        // "Has anything happened in it?" (of the file behind the getters)
        bool file_started()
        {
            bool started = progress::intro_seen();

            for(int g = 0; g < GAME_COUNT; ++g)
            {
                started = started || ! best_record_text(g).empty();
            }

            return started;
        }

        // A question in the middle of the (empty) screen, "No" first and for B.
        bool ask_erase(const bn::string_view& line1, const bn::string_view& line2, const bn::string_view& no,
                       const bn::string_view& yes)
        {
            panel(2, 3, 26, 6);
            label l1, l2;
            l1.set(0, -46, line1, text_color::RED, align::CENTER);
            l2.set(0, -30, line2, text_color::DARK, align::CENTER);
            const bn::string_view choices[] = { no, yes };
            int choice = menu(9, 10, choices, 0, true);
            panel_clear();
            l1.clear();
            l2.clear();
            update();
            return choice == 1;
        }
    }

    bool save_file_scene(bool saved, bool& changed)
    {
        SB_SCENE("files");
        constexpr int CARD_X = 2, CARD_Y = 2, CARD_W = 26, CARD_H = 5;      // tiles
        bn::bg_palettes::set_transparent_color(bn::color(14, 20, 29));
        snowfall snow(16, 3);
        int selected = save_file();
        int t = 0;
        bool faded_in = false;
        bool started[save_file_count] = {};
        bn::optional<bn::sprite_item> looks[save_file_count];     // (copies: the player's item changes with the file)
        bn::optional<bn::sprite_ptr> people[save_file_count];
        label title, hint, cursor, names[save_file_count], lines[save_file_count][2];

        auto middle_y = [](int file) { return (CARD_Y + file * CARD_H) * 8 + CARD_H * 4 - 80; };

        auto show_hint = [&]() {
            hint.set(0, 70, started[selected] ? "A: Play   L: Erase   B: Title" : "A: Start   B: Title",
                     text_color::WHITE, align::CENTER);
        };

        auto show_cards = [&]() {
            panel_clear();
            title.set(0, -71, saved ? "Saved! You can switch off now." : "Choose your save",
                      saved ? text_color::YELLOW : text_color::WHITE, align::CENTER);

            for(int file = 0; file < save_file_count; ++file)
            {
                panel(CARD_X, CARD_Y + file * CARD_H, CARD_W, CARD_H, false);
                int y = middle_y(file);
                bn::string<16> name("File ");
                name.append(to_text(file + 1));

                // (Nothing between begin and end may save or call update(): Select there would save the music setting.)
                started[file] = save_peek_begin(file) && file_started();
                names[file].set(-58, started[file] ? y - 11 : y, name, text_color::BLUE);

                if(started[file])
                {
                    int hung = 0;

                    for(int g = 0; g < GAME_COUNT; ++g)
                    {
                        hung += progress::awarded_tier(g);
                    }

                    bn::string<32> ornaments("Ornaments ");
                    ornaments.append(to_text(hung));
                    ornaments.append("/");
                    ornaments.append(to_text(GAME_COUNT * progress::TIER_GOLD));

                    if(progress::ending_seen())
                    {
                        ornaments.append(" {");         // the star is on the tree
                    }

                    bn::string<32> presents("Presents ");
                    presents.append(to_text(progress::presents_found_count()));
                    presents.append("/");
                    presents.append(to_text(progress::PRESENT_COUNT));
                    lines[file][0].set(-58, y + 1, ornaments);
                    lines[file][1].set(-58, y + 12, presents);
                    looks[file] = character_sprite_as_saved(last_character());
                    people[file] = looks[file]->create_sprite(-80, y - 2, FRAME_DOWN);
                    people[file]->set_bg_priority(0);
                }
                else
                {
                    lines[file][0].set(0, y, "New game");
                }

                save_peek_end();
            }

            show_hint();
        };

        auto hide_cards = [&]() {
            title.clear();
            hint.clear();
            cursor.clear();

            for(int file = 0; file < save_file_count; ++file)
            {
                names[file].clear();
                lines[file][0].clear();
                lines[file][1].clear();
                people[file].reset();
            }

            panel_clear();
            update();       // (Butano frees the texts' tiles at the next frame)
        };

        show_cards();
        bool picked = false;

        while(true)
        {
            cursor.set(-102, middle_y(selected), ">", text_color::RED);

            for(int file = 0; file < save_file_count; ++file)
            {
                if(people[file])
                {
                    int step = file == selected ? (t / 8) % 4 : 0;
                    people[file]->set_tiles(looks[file]->tiles_item(), step == 1 ? FRAME_DOWN_WALK_A :
                                                                       step == 3 ? FRAME_DOWN_WALK_B : FRAME_DOWN);
                }
            }

            if(! faded_in)
            {
                fade_in();
                faded_in = true;
            }

            ++t;
            snow.update();
            update();

            if(bn::keypad::up_pressed() || bn::keypad::down_pressed())
            {
                selected = (selected + (bn::keypad::up_pressed() ? save_file_count - 1 : 1)) % save_file_count;
                sfx(bn::sound_items::sfx_select);
                show_hint();
            }
            else if(bn::keypad::a_pressed() || bn::keypad::start_pressed())
            {
                sfx(bn::sound_items::sfx_confirm);
                bool music_before = music_enabled();

                if(selected != save_file())
                {
                    changed = true;
                }

                select_save_file(selected);
                set_player_character(last_character());
                refresh_player_sprite();

                if(music_enabled() != music_before)
                {
                    stop_music();       // (each file has its own music on / off)
                    play_music(bn::music_items::map_song);
                }

                picked = true;
                break;
            }
            else if(bn::keypad::b_pressed())
            {
                sfx(bn::sound_items::sfx_back);
                break;
            }
            else if(bn::keypad::l_pressed() && started[selected])
            {
                sfx(bn::sound_items::sfx_select);
                hide_cards();
                bn::string<24> question("Erase File ");
                question.append(to_text(selected + 1));
                question.append("?");

                if(ask_erase(question, "Story and high scores, all of it.", "No, keep it", "Yes, erase it") &&
                   ask_erase("Are you really sure?", "You can't get it back!", "No!", "Yes, erase it"))
                {
                    bool music = music_enabled();
                    erase_save_file(selected);

                    if(selected == save_file())
                    {
                        changed = true;
                        set_player_character(last_character());
                        refresh_player_sprite();

                        if(! music)
                        {
                            stop_music();
                            play_music(bn::music_items::map_song);      // (a fresh save has the music on)
                        }
                    }

                    saved = false;
                }

                show_cards();
            }
        }

        fade_out();
        panel_clear();
        return picked;
    }

    bool opening_scenes(bool saved)
    {
        bool changed = false;

        while(true)
        {
            if(! saved)
            {
                SB_SCENE_BEGIN("title");
                title_scene();
                SB_SCENE_END();
                update();
#ifdef SB_DEV
                if(dev::scenario_pending())
                {
                    return changed;     // a scenario picked in the title's dev menu: the map takes it
                }
#endif
            }

            SB_SCENE_BEGIN("files");
            bool picked = save_file_scene(saved, changed);
            SB_SCENE_END();
            update();
            saved = false;

            if(picked)
            {
                break;
            }
        }

        SB_SCENE_BEGIN("charselect");
        character_select_scene(false);
        SB_SCENE_END();
        update();
        return changed;
    }

    void character_select_scene(bool from_map)
    {
        SB_SCENE("charselect");
        bn::bg_palettes::set_transparent_color(bn::color(14, 20, 29));
        snowfall snow(16, 3);
        panel_clear();

        constexpr int columns = 5;
        // Who's in which box, row by row (decision 0078). Only the order on this screen: the chr ids never change.
        // `i` and `selected` below are boxes; boxes[i] is the character in it.
        constexpr int boxes[character_count] = { chr::CHARLY, chr::ADAM, chr::CHERRY, chr::BILLY, chr::LILLIAN,
                                                 chr::BO, chr::CHENG, chr::ELLA, chr::AIDEN, chr::ALYSSA };
        static_assert([&]() {
            unsigned seen = 0;

            for(int who : boxes)
            {
                seen |= 1u << who;
            }

            return seen == (1u << character_count) - 1;
        }(), "everyone has one box");
        bn::vector<bn::sprite_ptr, character_count> sprites;

        auto cell_x = [](int i) { return -96 + (i % columns) * 48; };
        auto cell_y = [](int i) { return -22 + (i / columns) * 50; };

        for(int i = 0; i < character_count; ++i)
        {
            // A little box for every character (tiles: 6 wide, 6 tall), plain: no holly berry in the corner
            // (decision 0058, Adam: it cluttered the boxes).
            int tx = (cell_x(i) + 120) / 8 - 3 + 1;
            int ty = (cell_y(i) + 80) / 8 - 3;
            panel(tx - 1, ty - 1, 6, 6, false);
            // Inside the box, a little below its middle (the arrow hangs from the top border above the head).
            // Each box shows that person's own saved Santa hat (decision 0058, v0.6.1: the hat is per character).
            bn::sprite_ptr sprite = character_sprite_as_saved(boxes[i]).create_sprite(cell_x(i), cell_y(i) - 8, FRAME_DOWN);
            sprite.set_bg_priority(0);
            sprites.push_back(sprite);
        }

        // The chosen box: a red border with the arrow hanging from the middle of its top edge (one sprite, see
        // save_select_frame() in tools/art/make_ui.py). It sits still; the box's centre is 10 px above cell_y.
        // Created on the current player's box straight away: fade_in() below already shows frames, and a frame
        // made at (0, 0) flashed in the middle of the screen for one of them.
        int selected = 0;

        while(boxes[selected] != player_character())
        {
            ++selected;
        }

        bn::sprite_ptr highlight = bn::sprite_items::select_frame.create_sprite(cell_x(selected),
                                                                               cell_y(selected) - 10);
        highlight.set_bg_priority(0);

        label title, name, hint;
        title.set(0, -68, "Who's playing?", text_color::WHITE, align::CENTER);
        hint.set(0, 70, from_map ? "A: Choose   B: Back" : "A: Choose", text_color::WHITE, align::CENTER);

        int shown = -1;

        fade_in();

        for(int t = 0; ; ++t)
        {
            if(shown != selected)
            {
                shown = selected;
                bn::string<24> text(character_name(boxes[selected]));
                name.set(0, 50, text, text_color::YELLOW, align::CENTER);
            }

            highlight.set_position(cell_x(selected), cell_y(selected) - 10);

            for(int i = 0; i < character_count; ++i)
            {
                int frame = FRAME_DOWN;

                if(i == selected)
                {
                    int step = (t / 8) % 4;
                    frame = step == 1 ? FRAME_DOWN_WALK_A : step == 3 ? FRAME_DOWN_WALK_B : FRAME_DOWN;
                }

                sprites[i].set_tiles(character_sprite_as_saved(boxes[i]).tiles_item(), frame);
            }

            snow.update();
            update();

            int old = selected;

            if(bn::keypad::left_pressed())
            {
                selected = (selected % columns == 0) ? selected + columns - 1 : selected - 1;
            }
            else if(bn::keypad::right_pressed())
            {
                selected = (selected % columns == columns - 1) ? selected - columns + 1 : selected + 1;
            }
            else if(bn::keypad::up_pressed() || bn::keypad::down_pressed())
            {
                selected = (selected + columns) % character_count;
            }

            if(old != selected)
            {
                sfx(bn::sound_items::sfx_select);
            }

            if(bn::keypad::a_pressed() || bn::keypad::start_pressed())
            {
                sfx(bn::sound_items::sfx_confirm);
                set_player_character(boxes[selected]);
                // The box already shows their own saved hat (character_sprite_as_saved()), which character_sprite()
                // now gives too; set_item keeps the palette in step all the same (decision 0058).
                sprites[selected].set_item(character_sprite(boxes[selected]), FRAME_CHEER);
                wait_frames(30);
                break;
            }

            if(from_map && bn::keypad::b_pressed())
            {
                sfx(bn::sound_items::sfx_back);
                break;
            }
        }

        fade_out();
        panel_clear();
    }
}
