// Gingerbread Jump's gingerbread man, Crumb (decisions 0082 and 0088), used by climb.cpp:
//
//   * gift_scene: the 1000 m moment. The first time anyone gets there (saved, shared by everyone) the climb stops:
//     you float safely, the sky fills with shooting stars, "1000 m!" stamps down, and a little gingerbread man tumbles down
//     from the stars, talks to you and joins you. It's all in screen coordinates; climb.cpp moves the world under it.
//   * gingerbread_man: from then on he flies along just below you in every climb. The first time you fall off the bottom it
//     catches you (climb.cpp picks the safe platform and moves you); then it's worn out, waves and flies home.
//
// Art: tools/art/make_climb_gift.py. Music: climb_gift_song.
#ifndef SB_CLIMB_GIFT_H
#define SB_CLIMB_GIFT_H

#include "bn_fixed.h"
#include "bn_optional.h"
#include "bn_sprite_affine_mat_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_vector.h"

#include "sb_text.h"
#include "sb_ui.h"

namespace sb::climb
{
    constexpr int FIELD_HALF = 72;      // the playfield is x -72..71 and wraps round

    // ---- the baby beside you
    class gingerbread_man
    {
    public:
        static constexpr int RIDE = 10;     // your feet, above its middle, while it carries you (on its hands)

        void clear();
        // Beside the player (feet at screen x, y), ready to catch them.
        void join(bn::fixed x, bn::fixed feet_y, int facing);
        // Still there for this climb's catch.
        [[nodiscard]] bool ready() const { return _state == state::FOLLOW; }
        [[nodiscard]] bool here() const { return _state != state::NONE; }
        [[nodiscard]] bn::fixed x() const { return _x; }
        [[nodiscard]] bn::fixed y() const { return _y; }

        // Every frame of normal play: it bobs along (behind every platform, so it never hides one), or rests, waves and
        // flies home after a catch. `cam_rise`: how far the camera rose this frame.
        void update(bn::fixed player_x, bn::fixed feet_y, bn::fixed cam_rise);

        // The catch (climb.cpp drives it): where it is now, and what it looks like.
        void start_catch();
        void carry(bn::fixed x, bn::fixed y, bool right, bool loaded);
        // It has set you down: it rests there (hovering), then waves and goes.
        void rest(bn::fixed x, bn::fixed y);

        void set_visible(bool visible);

    private:
        enum class state { NONE, FOLLOW, CATCH, REST };

        bn::optional<bn::sprite_ptr> _sprite, _wrap, _crumbs;
        state _state = state::NONE;
        bn::fixed _x, _y, _dy;
        bn::fixed _floor;           // it doesn't sink below where you stood when it joined (screen y, moves with the camera)
        bool _waiting = false;      // you haven't left that spot yet: it's in front of the platforms
        bn::fixed _rest_x, _rest_y;     // where it goes to rest after a catch
        bool _right = true;
        int _t = 0;

        void draw(int frame, bn::fixed y);
    };

    // ---- the 1000 m moment
    class gift_scene
    {
    public:
        // The player's feet stand here at the end (screen y): climb.cpp puts the safe platform under them.
        static constexpr int PERCH_Y = 34;

        gift_scene(bn::fixed player_x, bn::fixed feet_y);
        ~gift_scene();
        gift_scene(const gift_scene&) = delete;
        gift_scene& operator=(const gift_scene&) = delete;

        // One frame. `sky_ready`: the North Star's backdrop has faded in (the light rays use the same blending).
        // Returns false once it's over.
        bool update(bool go, bool sky_ready);

        // How the player looks now.
        bn::fixed player_x() const { return _px; }
        bn::fixed feet_y() const { return _feet; }
        bn::fixed zoom() const { return _zoom; }            // 0.75 (as in the climb) to 1 (the camera has moved in)
        int player_frame() const { return _frame; }
        bool facing_right() const { return _right; }

        // The old platforms twinkle out in the first frames; the new ones appear from the bottom up at the end:
        // how far up (screen y; below it they show), or -200 once they all do.
        bool old_level_gone() const;
        bool old_level_shown() const;
        bool new_level() const { return _step == step::DOWN; }
        int new_level_from() const;
        // The baby's place at the end, for gingerbread_man::join().
        bool finished() const { return _done; }

    private:
        enum class step { FLOAT, TITLE, ARRIVE, MEET, TALK, JOY, DOWN };

        struct wish
        {
            bn::sprite_ptr sprite;
            bn::fixed x, y, speed;
            int wait;
        };

        struct bit
        {
            bn::sprite_ptr sprite;
            bn::fixed x, y, vx, vy;
            int life;
        };

        step _step = step::FLOAT;
        int _t = 0;                 // frames in this step
        int _all = 0;               // frames since the start
        int _line = 0;              // the box being read
        int _flash = 0;
        bool _done = false;
        bn::fixed _px, _feet, _x0, _y0, _zoom;
        int _frame = 0;
        bool _right = true;
        bn::fixed _bx, _by;         // the baby's middle
        bn::fixed _rays_alpha;

        bn::vector<wish, 24> _wishes;
        bn::vector<bit, 16> _bits;
        bn::vector<bn::sprite_ptr, 4> _rays;
        bn::vector<bn::sprite_ptr, 2> _title;
        bn::optional<bn::sprite_affine_mat_ptr> _title_mat, _baby_mat;
        bn::optional<bn::sprite_ptr> _baby;
        sb::label _text[3], _arrow, _joined1, _joined2;

        void next(step s);
        void step_wishes(int wanted);
        void add_bit(int frame, bn::fixed x, bn::fixed y, bn::fixed vx, bn::fixed vy, int life);
        void step_bits();
        void place_title(bn::fixed scale);
        void step_rays(bn::fixed target);
        void baby_frame(int frame, bool right);
        void show_line();
        void step_flash();
    };

    // ---- Crumb in the result box (decision 0101), once he has joined: bottom left, with two lines beside him
    class results_crumb : public menu_animation
    {
    public:
        // A new best, a short climb (he offers you a crumb), anything in between.
        enum class mood { CHEER, OFFER, FRIENDLY };

        // `pick` chooses between the mood's lines (never the same one twice in a row).
        results_crumb(mood look, int pick);

        void update() override;

    private:
        mood _mood;
        int _t = 0;
        bn::sprite_ptr _man;
        bn::optional<bn::sprite_ptr> _bit;      // the crumb he holds out
        label _text[2];
    };
}

#endif
