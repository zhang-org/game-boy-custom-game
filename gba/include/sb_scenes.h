// Shared pieces of the scenes in scenes.cpp (the title screen and character select are declared in sb_games.h).
#ifndef SB_SCENES_H
#define SB_SCENES_H

#include "bn_fixed.h"
#include "bn_optional.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_affine_mat_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_vector.h"

#include "sb_characters.h"
#include "sb_text.h"

namespace sb
{
    // The family group photo by the big tree, used by the title screen and the ending (sb_ending.h):
    // everyone walks in from the sides (WALK), stands still (POSE), "3", "2", "1" (COUNT), a white flash takes
    // the picture: a photo border appears and everyone cheers (FLASH), then DONE.
    // Create it over a background with the tree in the middle; update() once per frame.
    // Uses BG priority 2 for the people, the camera and the photo border (the scene behind should be 3).
    class group_photo
    {

    public:
        enum class stage
        {
            WALK, POSE, COUNT, FLASH, DONE
        };

        // Where everyone stands: the centre x and the feet y, in screen pixels (0, 0 = top-left corner).
        // Character i stands at slot i: the first five in the back row, the rest in front.
        static constexpr int slot_x(int character)
        {
            return character < 5 ? 120 - 42 + character * 24 : 120 - 54 + (character - 5) * 24;
        }

        static constexpr int slot_y(int character)
        {
            return character < 5 ? 130 : 146;
        }

        // Creates the family off screen (even ones on the left, odd ones on the right) and the camera.
        group_photo();

        // Where the camera on its tripod stands (screen pixels: centre x, feet y).
        static constexpr int CAMERA_X = 208, CAMERA_FEET_Y = 152;

        // Puts someone somewhere else to start from (screen x, on their slot's row), e.g. already near the tree.
        // They stand facing the camera until it's their turn to walk to their slot.
        void set_start_x(int character, bn::fixed x);

        // Runs one frame of the photo. Returns the stage it's in afterwards (DONE once the flash has faded).
        stage update();

        // True only during the update() in which the picture was taken (the brightest moment of the flash).
        bool photo_taken() const
        {
            return _now == stage::FLASH && _stage_time == 3;
        }

        // Jumps straight to the finished photo: everyone at their slot facing the camera, border shown, DONE.
        void finish();

        // After the photo: everybody bounces happily (time = frames since the photo).
        void bounce(int time);

        bn::sprite_ptr& person(int character)
        {
            return _family[character].sprite;
        }

        stage now() const
        {
            return _now;
        }

    private:
        struct member
        {
            bn::sprite_ptr sprite;
            bn::fixed x;
        };

        bn::vector<member, character_count> _family;
        bn::sprite_ptr _camera;
        bn::optional<bn::regular_bg_ptr> _photo_frame;
        bn::vector<bn::sprite_ptr, 2> _countdown;
        bn::optional<bn::sprite_affine_mat_ptr> _countdown_mat;
        stage _now = stage::WALK;
        int _stage_time = 0;

        void _show_frame();
        void _show_countdown(const char* number);
    };
}

#endif
