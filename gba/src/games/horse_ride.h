// Winter Derby's riding core: the scene (sky, hills, track), the horse and its rider, the auto-run gallop,
// jumping (tap A for a small jump, hold A for a higher, longer one) and landing puffs (decisions 0020 and 0025).
//
// A mode's rules own a `ride`, lay out their own fences in world x (the distance ridden, in px), set the
// gallop speed with set_pace(), and each frame call step() with the A button, then judge what happened
// (height(), front(), back() ...) and call knocked() when a pole comes down.
//
// Every mode rides with it: the show jumping arena (horse_arena.cpp) and Endless cross-country (horse_xc.cpp).
// The controls pages (horse_howto.cpp) borrow the scene's track through howto_open() / howto_track() /
// howto_close(), and ride their little horse with the same jump (jump_path()).
#ifndef SB_HORSE_RIDE_H
#define SB_HORSE_RIDE_H

#include "bn_fixed.h"
#include "bn_optional.h"
#include "sb_test_flags.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_sprite_tiles_ptr.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_vector.h"

#include "sb_snow.h"
#include "sb_text.h"

namespace sb::horse
{
    // ---- Tuning (pixels per frame at 60 frames per second; heights in px, up is positive) ----
    // The horse gallops on its own at the mode's pace (set_pace()). A takes off; while A stays held (up to
    // HOLD_MAX frames, while still rising) gravity is lighter, so a longer hold is a higher and longer jump:
    //   tap (A held ~3 frames): ~21 px high, ~77 px long at 2.4 px a frame
    //   held 9 frames:          ~28 px high, ~94 px long
    //   held 16 frames or more: ~35 px high, ~108 px long
    constexpr bn::fixed START_PACE = 2.4;
    constexpr bn::fixed JUMP_VY = 2.3;
    constexpr bn::fixed GRAVITY = 0.17;
    constexpr bn::fixed HOLD_GRAVITY = 0.06;        // while A is held, rising, for up to HOLD_MAX frames
    constexpr int HOLD_MAX = 16;
    constexpr int RECOVER_FRAMES = 6;               // after landing, a short stride before the next takeoff
    // A jump that's too big is fine (decision 0025: no stumble, no heavy landing). Only a jump that's too small
    // (or too early or late) knocks a pole down.
    constexpr int BUFFER_FRAMES = 8;                // A pressed this soon before it can jump still jumps

    constexpr int HORSE_HALF = 6;                   // half width of the horse's legs (the hitbox)
    constexpr int HIT_TOLERANCE = 4;                // hooves may brush this many px into a fence
    // Ducking (hold B, decision 0032): the rider stays in the saddle and folds forward over the horse's neck.
    // The legs (the bottom 8 rows of the sitting frame) stay put; the head and body (the 24 rows above) turn
    // forward by CROUCH_ANGLE degrees about the waist, and the whole rider sinks CROUCH_DROP px into the saddle.
    constexpr int CROUCH_ANGLE = 75;
    constexpr int CROUCH_DROP = 3;
    // The duck dash (decision 0043): while ducking, the horse gallops DUCK_BOOST faster (20 %: 2.3 -> 2.76 px a
    // frame on Easy, 2.9 -> 3.48 in Cross-country's last stage). It eases in over DUCK_BOOST_IN frames and back out
    // over DUCK_BOOST_OUT once B is let go (or the horse is in the air), on a smooth S curve, so it never jerks.
    // No takeoff while ducking, so it's a risk: let go of B to slow down and jump.
    constexpr bn::fixed DUCK_BOOST = 0.2;
    constexpr int DUCK_BOOST_IN = 12;
    constexpr int DUCK_BOOST_OUT = 8;

    // The horse_horse frame to draw for a pose: with the harness and its jingle bells on once Ella has given them to you
    // (decision 0113; the second half of the sheet).
    int dressed_frame(int frame);

    // ---- Layout (Butano coordinates: (0, 0) is the screen centre) ----
    constexpr int PLAYER_X = -56;                   // horse sprite centre x
    constexpr int GROUND_Y = 60;                    // hoof line

    // Depth: only a few z values (Butano has 16 sprite sort layers in total).
    constexpr int Z_FRONT = 1;
    constexpr int Z_HORSE = 2;
    constexpr int Z_BACK = 3;

    // The shape of a jump with A held for `hold` frames after takeoff, at this pace, with the ride's own physics:
    // how far it goes (px from takeoff to landing), how far to the highest point, and how high it gets.
    struct jump_shape
    {
        int length = 0;
        int to_apex = 0;
        int height = 0;
    };

    jump_shape jump_path(int hold, bn::fixed pace);

    // A message in the middle of the screen ("Pole down!") on a small white plate, so it reads over
    // anything behind it (the red barn too). Use the colours made for white boxes: RED, BLUE, GREEN, DARK.
    // Messages never wipe each other out: a new one waits (up to 3 in line) until the one showing has been up
    // for at least MIN_FRAMES, then takes over. Call update() once per frame.
    class banner
    {
    public:
        static constexpr int Y = -40;               // above the horse's highest jump, under the hint line
        static constexpr int FRAMES = 70;           // how long a message stays up when nothing is waiting
        static constexpr int MIN_FRAMES = 40;       // ... and at least this long when something is

        void show(const bn::string_view& text, sb::text_color color, int frames = FRAMES);
        void update();
        void clear();                               // this one and the waiting ones
        void set_visible(bool visible);
        bool showing() const { return _age >= 0; }

    private:
        struct message
        {
            bn::string<40> text;
            sb::text_color color = sb::text_color::DARK;
            int frames = FRAMES;
        };

        sb::label _label;
        bn::vector<bn::sprite_ptr, 16> _plate;
        bn::vector<message, 3> _waiting;
        message _current;
        int _age = -1;                              // frames the current one has been up (-1: none)
        bool _visible = true;

        void start(const message& m);
    };

    // The player's rider on the horse: sitting up, or crouched low over the neck (ducking). Upright it is the
    // character's own sitting frame (sb::FRAME_SIDE_SIT); crouched it is a 64x32 sprite drawn from that frame when
    // the rider is made, so it works for everyone (hats and hair too) without a frame of its own: the legs stay in
    // the saddle, and the head and body lean forward about the waist, with any hole where they meet filled in
    // (decision 0060). scale (the controls pages: 0.75) shrinks both, about the same points.
    class rider
    {
    public:
        rider(int bg_priority, int z_order, bn::fixed scale = 1);

        // x, y: the centre of the upright sitting frame (the seat stays on the saddle when crouched).
        void place(bn::fixed x, bn::fixed y, bool crouched);
        void set_visible(bool visible);

    private:
        bn::sprite_tiles_ptr _crouch_tiles;         // the crouched rider, drawn once (horse_ride.cpp: crouch_tiles())
        bn::sprite_ptr _body;                       // upright: the sitting frame
        bn::sprite_ptr _crouch;                     // crouched
        bn::fixed _scale;
        bool _crouched = false;
        bool _visible = true;
    };

    class ride
    {
    public:
        ride();

        // Back to the start: standing still at distance 0, no puffs.
        void reset();

        // The gallop speed (px a frame). The horse eases to it (it starts from a standstill at "GO!").
        void set_pace(bn::fixed pace) { _pace = pace; }
        bn::fixed pace() const { return _pace; }

        // One frame. jump_pressed: A pressed this frame; jump_held: A is down; duck_held: B is down (decision
        // 0032: on the ground the rider crouches low on the horse's neck, under a garland; no takeoff
        // while ducking).
        // In the air the press is kept for BUFFER_FRAMES (it jumps as soon as it can). Sets just_landed() /
        // just_took_off() for this frame.
        void step(bool jump_pressed, bool jump_held, bool duck_held = false);

        // A frame standing still (the countdown): only the snow moves.
        void idle();

        // The rules' reactions.
        void knocked();                                 // hit a pole: the horse ducks its head for a moment
        void stop();                                    // slow down to a stand and stay there (the ride is over)

        // State.
        bn::fixed distance() const { return _distance; }
        int centre() const { return _distance.integer(); }      // world x of the horse
        int front() const { return centre() + HORSE_HALF; }
        int back() const { return centre() - HORSE_HALF; }
        bn::fixed speed() const { return _speed; }
        bn::fixed boost() const { return _boost; }              // the duck dash: 0 (none) to 1 (full)
        // The fastest it can go at this pace: with the full duck dash (Cross-country spaces obstacles for it).
        static bn::fixed top_speed(bn::fixed pace) { return pace + pace * DUCK_BOOST; }
        int height() const { return _height.integer(); }
        bool airborne() const { return _airborne; }
        bool ducking() const { return _ducking; }
        bool stopped() const { return _stopping && _speed == 0; }
        bool just_landed() const { return _just_landed; }
        bool just_took_off() const { return _just_took_off; }
        int frames() const { return _t; }                       // frames ridden
        // The shortest time on the ground between a landing and the next takeoff this ride (frames; -1: none yet).
        // The test logs report it (decision 0043: MIN_GROUND_FRAMES).
        int min_ground() const { return _min_ground; }

        // Screen x of a world x.
        int screen_x(int world_x) const { return PLAYER_X + world_x - _distance.integer(); }

        // Moves the whole world dx px back (dx > 0), so an endless ride never gets near bn::fixed's limit
        // (about 524000). dx must be a multiple of WORLD_SHIFT_STEP so the scrolling backgrounds don't jump.
        // The rules move their own obstacles by the same dx.
        static constexpr int WORLD_SHIFT_STEP = 6144;      // the backgrounds repeat every 2048, 1536 and 256 px
        void shift_world(int dx);

        // Landing dust (a puff of snow) at a world x, on the ground.
        void add_puff(int world_x);

        // The takeoff marker (call with false before menus and text boxes).
        void set_hud_visible(bool visible);

        // The falling snow (the duck audit hides it: horse.cpp, SBT_HORSE_DUCK_SHEET).
        void set_snow_visible(bool visible) { _snow.set_visible(visible); }

        // Moves everything on screen. marker_takeoff: world x of the best takeoff spot to mark, or < 0 for none.
        void draw(int marker_takeoff = -1);

        // ---- The controls pages (horse_howto.cpp) show a close-up of the track in the Miyoo's screen.
        // howto_open(): hides the horse, rider, snow, puffs and HUD, and frees the sky background (the page needs
        // it: the GBA has 4 and the text uses one). howto_track(): places the track so game-screen pixel
        // (crop_x + scroll, crop_y) shows at the Miyoo screen's top-left. howto_close(): everything back.
        // Several open / close in a row are fine.
        void howto_open();
        void howto_track(int scroll, int crop_x, int crop_y);
        void howto_close();

    private:
        struct puff
        {
            bn::sprite_ptr sprite;
            int x;
            int timer;
        };

        bn::optional<bn::regular_bg_ptr> _far;
        bn::regular_bg_ptr _mid, _near;
        bn::sprite_ptr _horse;
        rider _rider;
        bn::sprite_ptr _marker;
        sb::snowfall _snow;
        bn::vector<puff, 6> _puffs;
        bn::vector<puff, 4> _kicks;                         // the duck dash's little snow kicks behind the hooves
        bn::vector<bn::sprite_ptr, 4> _smoke;               // the farmhouse chimney's puffs (only while it's on screen)
        int _smoke_frame[4] = {};
        int _smoke_t = 0;                                   // frames, for the smoke (it goes on in the countdown too)

        bn::fixed _distance, _speed, _pace, _height, _vy, _anim;
        bn::fixed _gallop;                                  // the speed without the duck dash
        bn::fixed _boost_t;                                 // the duck dash's ramp, 0 to 1 (linear) ...
        bn::fixed _boost;                                   // ... and eased (an S curve)
        bool _airborne = false;
        bool _holding = false;
        bool _ducking = false;
        bool _stopping = false;
        bool _just_landed = false;
        bool _just_took_off = false;
        bool _hud_visible = false;
        bool _howto = false;
        int _hold_t = 0;
        int _buffer = 0;
        int _recover = 0;
        int _pose = 0;
        int _t = 0;
        int _horse_frame = 0;
        int _ground_t = -1;                                 // frames since the last landing (-1: none yet)
        int _min_ground = -1;

        void physics(bool jump_pressed, bool jump_held, bool duck_held);
        void update_puffs();
        void update_boost();
        void animate();
        void draw_smoke(int mid_x);
    };

    // What the controls pages need from whichever mode's scene is alive (the arena or cross-country).
    class scene
    {
    public:
        virtual ~scene() = default;
        virtual ride& riding() = 0;
        // Hides (false) or shows again (true) the mode's own sprites and labels: fences, HUD.
        virtual void set_scene_visible(bool visible) = 0;
    };
}

#endif
