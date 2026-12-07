#include "sb_characters_mini.h"

#include "bn_sprite_palette_ptr.h"

#include "bn_sprite_items_chr_adam_mini.h"
#include "bn_sprite_items_chr_aiden_mini.h"
#include "bn_sprite_items_chr_alyssa_mini.h"
#include "bn_sprite_items_chr_billy_mini.h"
#include "bn_sprite_items_chr_bo_mini.h"
#include "bn_sprite_items_chr_charly_mini.h"
#include "bn_sprite_items_chr_cheng_mini.h"
#include "bn_sprite_items_chr_cherry_mini.h"
#include "bn_sprite_items_chr_ella_mini.h"
#include "bn_sprite_items_chr_lillian_mini.h"
#include "bn_sprite_items_chr_adam_hat_mini.h"
#include "bn_sprite_items_chr_aiden_hat_mini.h"
#include "bn_sprite_items_chr_alyssa_hat_mini.h"
#include "bn_sprite_items_chr_billy_hat_mini.h"
#include "bn_sprite_items_chr_bo_hat_mini.h"
#include "bn_sprite_items_chr_charly_hat_mini.h"
#include "bn_sprite_items_chr_cheng_hat_mini.h"
#include "bn_sprite_items_chr_ella_hat_mini.h"
#include "bn_sprite_items_chr_lillian_hat_mini.h"
#include "bn_sprite_items_chr_mini_arrow.h"
#include "bn_sprite_items_chr_mini_ring.h"

#include "sb_characters.h"
#include "sb_core.h"
#include "sb_progress.h"

#ifdef SB_DEV
    #include "bn_bg_palettes.h"
    #include "bn_keypad.h"
    #include "bn_optional.h"
    #include "bn_sound_items.h"
    #include "bn_string.h"
    #include "bn_vector.h"

    #include "sb_audio.h"
    #include "sb_core.h"
    #include "sb_devlog.h"
    #include "sb_text.h"
#endif

namespace sb
{
    namespace
    {
        // The same order as the characters in sb_characters.cpp.
        constexpr const bn::sprite_item* minis[character_count] = {
            &bn::sprite_items::chr_adam_mini,
            &bn::sprite_items::chr_charly_mini,
            &bn::sprite_items::chr_billy_mini,
            &bn::sprite_items::chr_bo_mini,
            &bn::sprite_items::chr_cherry_mini,
            &bn::sprite_items::chr_lillian_mini,
            &bn::sprite_items::chr_cheng_mini,
            &bn::sprite_items::chr_ella_mini,
            &bn::sprite_items::chr_aiden_mini,
            &bn::sprite_items::chr_alyssa_mini,
        };

        // The player's Santa hat copies (decision 0058; Cherry wears hers anyway). Same palette layout as the plain
        // minis (only the hair light is the hat's red for some), so team scarves still work.
        constexpr const bn::sprite_item* hat_minis[character_count] = {
            &bn::sprite_items::chr_adam_hat_mini,
            &bn::sprite_items::chr_charly_hat_mini,
            &bn::sprite_items::chr_billy_hat_mini,
            &bn::sprite_items::chr_bo_hat_mini,
            &bn::sprite_items::chr_cherry_mini,
            &bn::sprite_items::chr_lillian_hat_mini,
            &bn::sprite_items::chr_cheng_hat_mini,
            &bn::sprite_items::chr_ella_hat_mini,
            &bn::sprite_items::chr_aiden_hat_mini,
            &bn::sprite_items::chr_alyssa_hat_mini,
        };

        // A redrawn sheet must keep the frame order (make_characters_mini.py).
        static_assert(bn::sprite_items::chr_adam_mini.tiles_item().graphics_count() == MINI_FRAME_COUNT);
        static_assert(bn::sprite_items::chr_alyssa_mini.tiles_item().graphics_count() == MINI_FRAME_COUNT);
        static_assert(bn::sprite_items::chr_adam_hat_mini.tiles_item().graphics_count() == MINI_FRAME_COUNT);
        static_assert(bn::sprite_items::chr_alyssa_hat_mini.tiles_item().graphics_count() == MINI_FRAME_COUNT);
        static_assert(bn::sprite_items::chr_mini_arrow.tiles_item().graphics_count() == MINI_ARROW_FRAME_COUNT);
        static_assert(bn::sprite_items::chr_mini_ring.tiles_item().graphics_count() == MINI_RING_FRAME_COUNT);

        // The team rings' colours (make_characters_mini.py MARKER_COLOURS), as 5-bit GBA colours.
        constexpr bn::color team_colors[MINI_TEAM_COUNT][2] = {
            { bn::color(29, 7, 7), bn::color(20, 3, 3) },      // red
            { bn::color(7, 15, 30), bn::color(3, 8, 20) },     // blue
            { bn::color(7, 24, 9), bn::color(3, 15, 5) },      // green
        };
    }

    const bn::sprite_item& character_mini_sprite(int character)
    {
        if(progress::santa_hat_on(character))
        {
            return *hat_minis[character];
        }

        return *minis[character];
    }

    const bn::sprite_item& mini_arrow_sprite()
    {
        return bn::sprite_items::chr_mini_arrow;
    }

    const bn::sprite_item& mini_ring_sprite()
    {
        return bn::sprite_items::chr_mini_ring;
    }

    bn::color mini_team_color(int team, bool shade)
    {
        return team_colors[team][shade ? 1 : 0];
    }

    void set_mini_team(bn::sprite_ptr& sprite, int character, int team)
    {
        bn::sprite_palette_ptr palette = sprite.palette();

        if(team >= 0 && team < MINI_TEAM_COUNT)
        {
            palette.set_color(mini_scarf_color_index, team_colors[team][0]);
            palette.set_color(mini_scarf_shade_color_index, team_colors[team][1]);
        }
        else
        {
            const bn::span<const bn::color>& own = character_mini_sprite(character).palette_item().colors_ref();
            palette.set_color(mini_scarf_color_index, own[mini_scarf_color_index]);
            palette.set_color(mini_scarf_shade_color_index, own[mini_scarf_shade_color_index]);
        }
    }

#ifdef SB_DEV
    void mini_art_gallery()
    {
        // Everyone on the snow in two rows. Left/Right: the animation. Up/Down: who has the arrow and ring.
        // A: team scarves and rings on/off. B: back. Uses 10 + 1 sprite palettes and the dark text palette.
        struct animation
        {
            const char* name;
            const char* shot;
            int frames[4];
            bool flip;
        };

        constexpr animation ANIMATIONS[] = {
            { "Walk down", "minis_walk_down", { MINI_DOWN_WALK_A, MINI_DOWN, MINI_DOWN_WALK_B, MINI_DOWN }, false },
            { "Walk up", "minis_walk_up", { MINI_UP_WALK_A, MINI_UP, MINI_UP_WALK_B, MINI_UP }, false },
            { "Walk right", "minis_walk_right", { MINI_SIDE_WALK_A, MINI_SIDE, MINI_SIDE_WALK_B, MINI_SIDE }, false },
            { "Walk left", "minis_walk_left", { MINI_SIDE_WALK_A, MINI_SIDE, MINI_SIDE_WALK_B, MINI_SIDE }, true },
            { "Throw down", "minis_throw_down", { MINI_DOWN, MINI_DOWN_WINDUP, MINI_DOWN_THROW, MINI_DOWN }, false },
            { "Throw up", "minis_throw_up", { MINI_UP, MINI_UP_WINDUP, MINI_UP_THROW, MINI_UP }, false },
            { "Throw right", "minis_throw_right", { MINI_SIDE, MINI_SIDE_WINDUP, MINI_SIDE_THROW, MINI_SIDE }, false },
            { "Throw left", "minis_throw_left", { MINI_SIDE, MINI_SIDE_WINDUP, MINI_SIDE_THROW, MINI_SIDE }, true },
            { "Hit", "minis_hit", { MINI_HIT, MINI_HIT, MINI_DOWN, MINI_DOWN }, false },
            { "Knocked down", "minis_down", { MINI_KNOCKED_DOWN, MINI_KNOCKED_DOWN, MINI_KNOCKED_DOWN,
                                              MINI_KNOCKED_DOWN }, false },
            { "Cheer", "minis_cheer", { MINI_CHEER, MINI_DOWN, MINI_CHEER, MINI_DOWN }, false },
            { "Roll right", "minis_roll_right", { MINI_ROLL, MINI_ROLL + 1, MINI_ROLL + 2, MINI_ROLL + 3 }, false },
            { "Roll down", "minis_roll_down", { MINI_TUCK_DOWN, MINI_TUCK_OVER, MINI_TUCK_SEAT, MINI_TUCK_DOWN }, false },
            { "Roll up", "minis_roll_up", { MINI_TUCK_UP, MINI_TUCK_SEAT, MINI_TUCK_OVER, MINI_TUCK_UP }, false },
        };
        constexpr int ANIMATION_COUNT = int(sizeof(ANIMATIONS) / sizeof(ANIMATIONS[0]));
        constexpr int STEP_FRAMES = 12;      // frames per animation step

        auto spot_x = [](int i) { return -96 + (i % 5) * 48; };
        auto spot_y = [](int i) { return i < 5 ? -20 : 28; };

        bn::optional<bn::color> old_backdrop = bn::bg_palettes::transparent_color();
        bn::bg_palettes::set_transparent_color(bn::color(28, 30, 31));     // snow

        bn::vector<bn::sprite_ptr, character_count> people;
        bn::vector<bn::sprite_ptr, character_count> rings;
        label names[character_count];

        for(int i = 0; i < character_count; ++i)
        {
            people.push_back(character_mini_sprite(i).create_sprite(spot_x(i), spot_y(i), MINI_DOWN));
            bn::sprite_ptr ring = mini_ring_sprite().create_sprite(spot_x(i), spot_y(i) + 2, MINI_RING);
            ring.set_z_order(1);
            ring.set_visible(false);
            rings.push_back(ring);
            names[i].set(spot_x(i), spot_y(i) + 18, character_name(i), text_color::DARK, align::CENTER);
        }

        bn::sprite_ptr arrow = mini_arrow_sprite().create_sprite(0, 0, MINI_ARROW);
        arrow.set_z_order(-1);

        label title, hint1, hint2;
        hint1.set(0, 56, "< > move   ^ _ who", text_color::DARK, align::CENTER);
        hint2.set(0, 72, "A: teams   B: back", text_color::DARK, align::CENTER);

        int current = 0;
        int selected = 0;
        bool teams = false;
        bool redraw = true;
        int tick = 0;
        update();       // ignore the press that opened the page
        SB_EV("dev minis open");

        while(true)
        {
            if(redraw)
            {
                bn::string<32> text("Mini art: ");
                text.append(ANIMATIONS[current].name);
                title.set(0, -64, text, text_color::DARK, align::CENTER);

                for(int i = 0; i < character_count; ++i)
                {
                    set_mini_team(people[i], i, teams ? i % MINI_TEAM_COUNT : MINI_NO_TEAM);
                    people[i].set_horizontal_flip(ANIMATIONS[current].flip);
                }

                tick = 0;
                redraw = false;
                SB_EV("dev minis ", ANIMATIONS[current].shot, teams ? " teams" : "");
                SB_SHOT(ANIMATIONS[current].shot);
            }

            int step = (tick / STEP_FRAMES) % 4;

            for(int i = 0; i < character_count; ++i)
            {
                people[i].set_tiles(character_mini_sprite(i).tiles_item(), ANIMATIONS[current].frames[step]);

                bool shown = teams || i == selected;
                int ring_frame = teams ? MINI_RING_RED + i % MINI_TEAM_COUNT : MINI_RING;

                // While hit, the player can't be hit again: the ring blinks white.
                if(! teams && ANIMATIONS[current].frames[step] == MINI_HIT && (tick / 4) % 2)
                {
                    ring_frame = MINI_RING_FLASH;
                }

                rings[i].set_visible(shown);
                rings[i].set_tiles(mini_ring_sprite().tiles_item(), ring_frame);
            }

            arrow.set_position(spot_x(selected), spot_y(selected) - 14);
            arrow.set_tiles(mini_arrow_sprite().tiles_item(), (tick / 16) % 2 ? MINI_ARROW_BOB : MINI_ARROW);

            update();
            ++tick;

            if(bn::keypad::b_pressed())
            {
                sfx(bn::sound_items::sfx_back);
                break;
            }

            if(bn::keypad::left_pressed() || bn::keypad::right_pressed())
            {
                current = (current + (bn::keypad::left_pressed() ? ANIMATION_COUNT - 1 : 1)) % ANIMATION_COUNT;
                sfx(bn::sound_items::sfx_select);
                redraw = true;
            }
            else if(bn::keypad::up_pressed() || bn::keypad::down_pressed())
            {
                selected = (selected + (bn::keypad::up_pressed() ? character_count - 1 : 1)) % character_count;
                sfx(bn::sound_items::sfx_select);
            }
            else if(bn::keypad::a_pressed())
            {
                teams = ! teams;
                sfx(bn::sound_items::sfx_confirm);
                redraw = true;
            }
        }

        // Put everyone's own scarf back: the palettes outlive these sprites only if someone else still uses them,
        // but a game creating a mini right after must not inherit a team colour.
        for(int i = 0; i < character_count; ++i)
        {
            set_mini_team(people[i], i, MINI_NO_TEAM);
        }

        bn::bg_palettes::set_transparent_color(old_backdrop);
        SB_EV("dev minis close");
    }
#endif
}
