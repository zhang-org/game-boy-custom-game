// Show Jumping's riding core: the scene (sky, hills, track), the horse and its rider, speed control, jumping,
// the ground (with raised banks), refusals and stumbles, landing puffs and the speed bar.
//
// A format's rules (Endless cross-country in horse_xc.cpp, and later the Accumulator) own a `ride`, lay out
// their own obstacles in world x (the distance ridden, in px), and each frame call step() with the buttons,
// then judge what happened (just_landed(), height(), front() ...) and call refuse() / stumble() / put_on().
//
// The clear-round course in horse.cpp still has its own copy of this code (it is today's default and stays
// untouched until Adam picks the main format, docs/decisions/0008-game-redesigns.md). The numbers here are the
// same as that course's, so both formats ride the same horse.
#ifndef SB_HORSE_RIDE_H
#define SB_HORSE_RIDE_H

#include "bn_fixed.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_vector.h"

#include "sb_snow.h"
#include "sb_text.h"

namespace sb::horse
{
    // ---- Tuning (pixels per frame at 60 frames per second; heights in px, up is positive) ----
    constexpr bn::fixed MIN_SPEED = 1.4;
    constexpr bn::fixed MAX_SPEED = 3.4;
    constexpr bn::fixed START_SPEED = 2.2;
    constexpr bn::fixed SPEED_UP = 0.025;           // per frame while > is held
    constexpr bn::fixed SLOW_DOWN = 0.035;          // per frame while < is held

    // A slow horse jumps high and short, a fast one long and low:
    //   speed 1.4: 45 px high, 64 px long    speed 2.2: 33 px, 86 px    speed 3.4: 18 px, 100 px
    constexpr bn::fixed JUMP_VY_FAST = 2.5;
    constexpr bn::fixed JUMP_VY_PER_SPEED = 0.7;
    constexpr bn::fixed GRAVITY = 0.17;

    constexpr int HORSE_HALF = 8;                   // half width of the horse's legs (the hitbox)
    constexpr int HIT_TOLERANCE = 3;                // hooves may brush this many px into a fence
    constexpr int REFUSE_GAP = 2;                   // on the ground this close to an obstacle = refusal
    constexpr int REFUSAL_FRAMES = 70;              // stop, turn away and come back
    constexpr int REFUSAL_BACK_PX = 90;             // how far back you circle round to

    // ---- Layout (Butano coordinates: (0, 0) is the screen centre) ----
    constexpr int PLAYER_X = -56;                   // horse sprite centre x
    constexpr int GROUND_Y = 60;                    // hoof line
    constexpr int SPEED_BAR_X = -98;
    constexpr int SPEED_BAR_Y = 72;

    // Depth: only a few z values (Butano has 16 sprite sort layers in total).
    constexpr int Z_FRONT = 1;
    constexpr int Z_HORSE = 2;
    constexpr int Z_BACK = 3;

    // The takeoff speed up for a jump at this speed, and how far the jump goes.
    bn::fixed jump_vy(bn::fixed speed);
    bn::fixed jump_length(bn::fixed speed);

    class ride
    {
    public:
        ride();

        // Back to the start: standing still at distance 0, no banks, no puffs.
        void reset();

        // One frame. faster / slower: > and < held; jump: A pressed this frame. While refusing, in the air or
        // stopped the buttons do nothing. Sets just_landed() / just_took_off() for this frame.
        void step(bool faster, bool slower, bool jump);

        // A frame standing still (the countdown): only the snow moves.
        void idle();

        // The rules' reactions.
        void refuse(int back_px = REFUSAL_BACK_PX);   // stop, turn away and come back back_px behind
        void stumble(int slow_frames, int pose_frames); // slower for slow_frames, the stumble pose for pose_frames
        void put_on(int ground_height);                 // land right here at this height (scrambled up a bank)
        void stop();                                    // slow down to a stand and stay there (the ride is over)

        // The ground: a raised bank from world x0 to x1 (height px above the track). Old ones behind the horse
        // are dropped when there's no room. The horse steps off the end of a bank on its own (a drop).
        void add_bank(int x0, int x1, int height);
        int ground_at(int world_x) const;

        // State.
        bn::fixed distance() const { return _distance; }
        int centre() const { return _distance.integer(); }      // world x of the horse
        int front() const { return centre() + HORSE_HALF; }
        int back() const { return centre() - HORSE_HALF; }
        bn::fixed speed() const { return _speed; }
        bn::fixed target_speed() const { return _target_speed; }
        int height() const { return _height.integer(); }
        bool airborne() const { return _airborne; }
        bool refusing() const { return _refusal > 0; }
        bool stopped() const { return _stopping && _speed == 0; }
        bool just_landed() const { return _just_landed; }
        bool just_took_off() const { return _just_took_off; }
        int frames() const { return _t; }                       // frames ridden

        // Screen x of a world x.
        int screen_x(int world_x) const { return PLAYER_X + world_x - _distance.integer(); }

        // Moves the whole world dx px back (dx > 0), so an endless ride never gets near bn::fixed's limit
        // (about 524000). dx must be a multiple of WORLD_SHIFT_STEP so the scrolling backgrounds don't jump.
        // The rules move their own obstacles by the same dx.
        static constexpr int WORLD_SHIFT_STEP = 6144;      // the backgrounds repeat every 2048, 1536 and 256 px
        void shift_world(int dx);

        // Landing dust (or a splash of snow) at a world x, on the ground there.
        void add_puff(int world_x);

        // The speed bar, its label and the takeoff marker (call with false before menus and text boxes).
        void set_hud_visible(bool visible);

        // Moves everything on screen. marker_takeoff: world x of the best takeoff spot to mark, or < 0 for none.
        void draw(int marker_takeoff = -1);

    private:
        struct ground_span
        {
            int x0, x1, height;
        };

        struct puff
        {
            bn::sprite_ptr sprite;
            int x;
            int timer;
        };

        bn::regular_bg_ptr _far, _mid, _near;
        bn::sprite_ptr _horse, _rider, _speed_bar, _marker;
        sb::snowfall _snow;
        sb::label _speed_label;
        bn::vector<ground_span, 4> _ground;
        bn::vector<puff, 6> _puffs;

        bn::fixed _distance, _speed, _target_speed, _height, _vy, _anim, _refusal_from;
        bool _airborne = false;
        bool _stopping = false;
        bool _just_landed = false;
        bool _just_took_off = false;
        bool _hud_visible = false;
        int _refusal = 0;
        int _refusal_back = REFUSAL_BACK_PX;
        int _slow = 0;
        int _pose = 0;
        int _t = 0;
        int _horse_frame = 0;

        void control_speed(bool faster, bool slower);
        void physics(bool jump);
        void update_refusal();
        void update_puffs();
        void animate();
    };
}

#endif
