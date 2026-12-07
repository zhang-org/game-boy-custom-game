// Winter Derby's obstacles (decisions 0025 and 0032), shared by both modes: the arena (horse_arena.cpp) and Endless
// cross-country (horse_xc.cpp) lay out the same set, so what you learn on Easy is what comes up in Cross-country.
//
//   small fence (red, blue)    tap A. Too low knocks the pole; too high is fine.
//   tall fence (blue, red)     hold A. The same.
//   wall                       hold A (the tallest). The same.
//   garland                    hangs over the track at a rider's head height: hold B to duck under it. Sitting
//                              up (or jumping) under it pulls it down.
//   low ring                   a wreath hung low on a ribbon: jump through it with a tap. Too low or too high
//   high ring                  (hold A for a low ring) knocks it down. A high ring needs a hold.
//
// Every miss counts the same: "Knocked" in the arena, one of the 3 knocks in cross-country.
#ifndef SB_HORSE_JUMPS_H
#define SB_HORSE_JUMPS_H

#include "bn_fixed.h"
#include "bn_optional.h"
#include "bn_sprite_ptr.h"
#include "bn_string.h"
#include "bn_vector.h"

#include "horse_ride.h"

namespace sb::horse
{
    // In the order of tools/art/make_horse.py's FENCE_ELEMENTS (horse_fences: 3 frames each) for the first six.
    enum obstacle_kind
    {
        K_SMALL_RED, K_SMALL_BLUE, K_TALL_BLUE, K_TALL_RED, K_WALL, K_GARLAND, K_RING_LOW, K_RING_HIGH, K_COUNT
    };

    // After those 18 frames, horse_fences has each of them once more, in the same order, but only the half nearer
    // than the middle of the track (the near standard and the near halves of the poles; the wall's near face; the
    // garland's near post and strand): a second sprite in front of the horse and rider (Z_RING_FRONT), so the horse
    // runs between the near and far parts, over a jump or straight through a knocked one (decision 0060 for the
    // garland, v0.6.1 for every fence). Frame FRONT_FRAME + kind * 3 + state.
    constexpr int FRONT_FRAME = (K_GARLAND + 1) * 3;

    enum class obstacle_group : char
    {
        SMALL, TALL, DUCK, RING_LOW, RING_HIGH
    };

    // Why it came down.
    enum class miss : char
    {
        NONE, TOO_LOW, TOO_HIGH, NO_DUCK
    };

    struct obstacle_type
    {
        obstacle_group group;
        short half;                 // half its width along the track (px)
        short height;               // a fence: its top. A ring: the lowest hoof height through it. Garland: unused
        short top;                  // a ring: the highest hoof height through it
        short hold;                 // how long to hold A (frames): the takeoff pin and the bots. 0: no jump (duck)
        const char* hint;           // Easy's hint line
        const char* log_name;       // the dev log
    };

    const obstacle_type& obstacle_info(int kind);

    // The takeoff for this kind at this pace, as px before its middle (the top of the jump over the middle), or -1
    // for the garland (no jump).
    int takeoff_lead(int kind, bn::fixed pace);

    // Room to react (decision 0043): after landing from (or sitting up past) one obstacle, at least this many frames
    // on the ground before the next one needs its takeoff (or its duck), even at the duck dash's top speed (0.43 s;
    // 0.52 s at the plain gallop). The 6 frame stride after landing (RECOVER_FRAMES) is part of it.
    constexpr int MIN_GROUND_FRAMES = 26;

    // The smallest edge-to-edge gap (px) between obstacle kind `from` and the next one, `to`, at this pace that keeps
    // MIN_GROUND_FRAMES: the jump over `from` measured long (a full hold over any fence: too big is allowed; plus the
    // dash easing out in the air), the takeoff for `to` measured early (a full hold for any fence), and the ground
    // between at the top speed.
    int min_gap(int from, int to, bn::fixed pace);

    // One obstacle on a course. Its sprites are made only while it's near the screen (draw()).
    class obstacle
    {
    public:
        obstacle(int x, int kind) : _x(x), _kind(kind) {}

        int x() const { return _x; }
        int kind() const { return _kind; }
        const obstacle_type& info() const { return obstacle_info(_kind); }
        int right() const { return _x + info().half; }
        bool knocked() const { return _why != miss::NONE; }
        miss why() const { return _why; }
        bool done() const { return _done; }

        // One frame of judging (only for the next obstacle). Returns true the frame it gets knocked (why() says
        // why). Sets done() once the horse is past it.
        bool judge(const ride& r);

        // Knocked-down animations (the pole falling, the ring dropping). Every frame.
        void update();

        // Places (makes or frees) its sprites. hidden: the controls pages are open.
        void draw(const ride& r, bool hidden);

        void shift(int dx) { _x -= dx; }

        // The message for a knock ("Pole down!", "Too high! Missed the ring").
        static const char* knock_text(int kind, miss why);

    private:
        int _x;
        int _kind;
        miss _why = miss::NONE;
        bool _done = false;
        bool _ring_judged = false;
        int _falling = 0;           // frames left of a pole falling
        int _drop = 0;              // a knocked ring: px it has dropped ...
        int _drop_v = 0;            // ... and its speed
        bool _fallen = false;       // ... on the ground
        bn::optional<bn::sprite_ptr> _main, _front;
        bn::vector<bn::sprite_ptr, 3> _ribbon;

        void set_frame();
        void knock(miss why);
    };
}

#endif
