// Show Jumping's main mode: a round in the show jumping arena (see horse_arena.h).
//
// The fences are the real ones (painted poles on wing standards, graphics/horse/horse_obstacles frames 7+):
//   * vertical, tall vertical   poles one above the other, no spread. Tall: slow down and jump high.
//   * planks                    flat painted boards: a vertical that's a little taller.
//   * oxer, square oxer         two elements side by side (a spread): keep your speed for a long jump.
//   * triple bar                three poles rising away from you: a long, flat jump, keep going.
//   * wall                      the stone wall: the tallest, slow right down.
//   * water                     a wide water jump: go fast, land past it (a foot in the water is a fault).
//   * liverpool                 a vertical over a water tray: ride it like a vertical.
//   * joker (Accumulator only)  the last fence: tall and hard, +16 clear, -16 down, 0 if you ride around it.
// Combinations: a double (6a, 6b) or a treble (5a, 5b, 5c) is two or three fences one or two strides apart
// (the related distance): there's no time to change much speed in between, so set it up before element a.
// A refusal or run-out inside a combination means retaking it from element a (as in the real rules); the faults
// already made there stay.
//
// The courses get harder from Easy to Hard: more and bigger fences, water, the wall and the triple bar, a double,
// then a treble, and a tighter time allowed. Easy is the only course with helpers (the "what's next" line and the
// takeoff marker), as Adam asked after his checkpoint playtest.
//
// A refusal (or a run-out: the same at speed, the horse ducks past the wing) stops the horse, turns it away and
// brings it back for another try. Twice at the same fence (or combination) and the fence is taken out of your way
// (in the real sport that would be the end of your round: here you ride on so nobody gets stuck).
//
// Test builds: USERFLAGS=-DHORSE_AUTOPILOT=1 (perfect), 2 (average) or 3 (weak) ride by themselves (3 rides
// around the joker); the result line ("Show jumping round: ...") is logged at the end of each round. Add
// -DHORSE_TEST_REFUSE_B and the autopilot refuses each combination's element b once (the retake from element a).
// The dev ROM logs every judging event: "EV horse knock|refusal|runout|retake|pass <fence> ...".
#include "horse_arena.h"

#include "bn_assert.h"
#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_sprite_text_generator.h"
#include "bn_string_view.h"

#include "bn_music_items.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_horse_course.h"
#include "bn_sprite_items_horse_ditch.h"
#include "bn_sprite_items_horse_finish.h"
#include "bn_sprite_items_horse_obstacles.h"
#include "bn_sprite_items_horse_strip.h"
#include "bn_sprite_palette_items_font_pal_white.h"

#include "sb_audio.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_ui.h"

namespace sb::horse
{
    namespace
    {
        // ---- The fences
        enum kind
        {
            F_VERTICAL, F_TALL, F_PLANKS, F_OXER, F_SQUARE, F_TRIPLE, F_WALL, F_WATER, F_LIVERPOOL, F_JOKER, F_COUNT
        };

        // horse_obstacles frames (tools/art/make_horse.py: arena_frames()).
        enum obstacle_frame
        {
            OF_VERTICAL = 7, OF_VERTICAL_DOWN, OF_TALL, OF_TALL_DOWN, OF_PLANKS, OF_PLANKS_DOWN, OF_TRIPLE_LOW,
            OF_TRIPLE_MID, OF_TRIPLE_HIGH, OF_TRIPLE_DOWN, OF_JOKER, OF_JOKER_DOWN, OF_SQUARE, OF_SQUARE_DOWN
        };

        enum art
        {
            ART_OBSTACLES, ART_WALL, ART_WATER
        };

        constexpr int FENCE_Y = GROUND_Y - 15;      // the 32 px tall fence sprites stand on the ground
        constexpr int WATER_Y = GROUND_Y - 7;       // the water (64x32, cut into the track)

        struct pole
        {
            short dx;           // from the fence's middle
            short half;         // half width
            short height;
        };

        struct piece
        {
            char art;
            char frame;
            char down;          // frame when knocked down (the water: the splash)
            signed char pole;   // which pole knocks it down (-1: none, the liverpool's tray)
            short dx;
        };

        struct fence_type
        {
            const char* name;           // the hint line (Easy) and the results
            const char* advice;         // the hint line (Easy)
            int poles;                  // 0 = the water jump
            pole p[3];
            int pieces;
            piece art[3];
            bn::fixed best_speed;       // what the autopilot aims for
        };

        constexpr int WATER_HALF = 30;

        constexpr fence_type TYPES[F_COUNT] = {
            { "vertical", "any speed", 1, { { 0, 6, 15 } },
              1, { { ART_OBSTACLES, OF_VERTICAL, OF_VERTICAL_DOWN, 0, 0 } }, 2.6 },
            { "tall vertical", "slow down!", 1, { { 0, 6, 23 } },
              1, { { ART_OBSTACLES, OF_TALL, OF_TALL_DOWN, 0, 0 } }, 1.8 },
            { "planks", "steady", 1, { { 0, 7, 19 } },
              1, { { ART_OBSTACLES, OF_PLANKS, OF_PLANKS_DOWN, 0, 0 } }, 2.0 },
            { "oxer", "keep your speed", 2, { { -16, 6, 15 }, { 16, 6, 15 } },
              2, { { ART_OBSTACLES, OF_VERTICAL, OF_VERTICAL_DOWN, 0, -16 },
                   { ART_OBSTACLES, OF_VERTICAL, OF_VERTICAL_DOWN, 1, 16 } }, 2.4 },
            { "square oxer", "steady, keep going", 2, { { -12, 6, 18 }, { 12, 6, 18 } },
              2, { { ART_OBSTACLES, OF_SQUARE, OF_SQUARE_DOWN, 0, -12 },
                   { ART_OBSTACLES, OF_SQUARE, OF_SQUARE_DOWN, 1, 12 } }, 2.1 },
            { "triple bar", "keep going", 3, { { -14, 3, 11 }, { 0, 3, 16 }, { 14, 3, 21 } },
              3, { { ART_OBSTACLES, OF_TRIPLE_LOW, OF_TRIPLE_DOWN, 0, -14 },
                   { ART_OBSTACLES, OF_TRIPLE_MID, OF_TRIPLE_DOWN, 1, 0 },
                   { ART_OBSTACLES, OF_TRIPLE_HIGH, OF_TRIPLE_DOWN, 2, 14 } }, 2.2 },
            { "wall", "slow, jump high", 1, { { 0, 9, 26 } },
              1, { { ART_WALL, 0, 1, 0, 0 } }, 1.6 },
            { "water", "go fast!", 0, {},
              1, { { ART_WATER, 0, 1, 0, 0 } }, 2.9 },
            { "liverpool", "steady", 1, { { 0, 6, 18 } },
              2, { { ART_WATER, 0, 0, -1, 0 }, { ART_OBSTACLES, OF_SQUARE, OF_SQUARE_DOWN, 0, 0 } }, 1.9 },
            { "joker", "slow, high (or ride around)", 1, { { 0, 7, 27 } },
              1, { { ART_OBSTACLES, OF_JOKER, OF_JOKER_DOWN, 0, 0 } }, 1.6 },
        };

        int left_edge(int k, int x)
        {
            return k == F_WATER ? x - WATER_HALF : x + TYPES[k].p[0].dx - TYPES[k].p[0].half;
        }

        int right_edge(int k, int x)
        {
            if(k == F_WATER)
            {
                return x + WATER_HALF;
            }

            const pole& last = TYPES[k].p[TYPES[k].poles - 1];
            return x + last.dx + last.half;
        }

        int top_of(int k)
        {
            int top = 10;

            for(int i = 0; i < TYPES[k].poles; ++i)
            {
                top = bn::max(top, int(TYPES[k].p[i].height));
            }

            return top;
        }

        // ---- The courses
        struct course_fence
        {
            short gap;          // px from the previous fence's middle (the first: from the start)
            char kind;
            char element;       // 0: a new number; 1, 2: element b, c of the previous number's combination
        };

        // Related distances inside combinations (middle to middle): one or two strides between landing and takeoff
        // at about 2.3 px a frame (a jump of ~88 px).
        constexpr short ONE_STRIDE = 130;
        constexpr short TWO_STRIDES = 175;

        constexpr course_fence EASY_COURSE[] = {
            { 320, F_VERTICAL, 0 }, { 290, F_PLANKS, 0 }, { 300, F_OXER, 0 }, { 280, F_VERTICAL, 0 },
            { 300, F_TALL, 0 }, { 300, F_VERTICAL, 0 }, { TWO_STRIDES, F_OXER, 1 }, { 300, F_PLANKS, 0 },
            { 290, F_OXER, 0 },
        };

        constexpr course_fence MEDIUM_COURSE[] = {
            { 320, F_VERTICAL, 0 }, { 280, F_OXER, 0 }, { 290, F_TALL, 0 }, { 320, F_WATER, 0 },
            { 300, F_PLANKS, 0 }, { 300, F_VERTICAL, 0 }, { ONE_STRIDE, F_OXER, 1 }, { 310, F_WALL, 0 },
            { 290, F_TRIPLE, 0 }, { 300, F_OXER, 0 }, { TWO_STRIDES, F_TALL, 1 }, { 280, F_VERTICAL, 0 },
        };

        constexpr course_fence HARD_COURSE[] = {
            { 320, F_TALL, 0 }, { 270, F_SQUARE, 0 }, { 280, F_LIVERPOOL, 0 }, { 280, F_WALL, 0 },
            { 290, F_VERTICAL, 0 }, { ONE_STRIDE, F_OXER, 1 }, { TWO_STRIDES, F_TALL, 2 }, { 290, F_WATER, 0 },
            { 260, F_TRIPLE, 0 }, { 250, F_PLANKS, 0 }, { 280, F_SQUARE, 0 }, { ONE_STRIDE, F_TALL, 1 },
            { 270, F_WALL, 0 }, { 260, F_TRIPLE, 0 }, { 250, F_TALL, 0 },
        };

        // Accumulator: fences 1-8 (worth 1-8 points), then the joker.
        constexpr course_fence EASY_ACCUMULATOR[] = {
            { 320, F_VERTICAL, 0 }, { 280, F_VERTICAL, 0 }, { 290, F_PLANKS, 0 }, { 300, F_OXER, 0 },
            { 280, F_VERTICAL, 0 }, { 300, F_TALL, 0 }, { 290, F_OXER, 0 }, { 290, F_PLANKS, 0 },
            { 320, F_JOKER, 0 },
        };

        constexpr course_fence MEDIUM_ACCUMULATOR[] = {
            { 320, F_VERTICAL, 0 }, { 280, F_OXER, 0 }, { 290, F_TALL, 0 }, { 320, F_WATER, 0 },
            { 290, F_PLANKS, 0 }, { 300, F_WALL, 0 }, { 290, F_TRIPLE, 0 }, { 280, F_SQUARE, 0 },
            { 240, F_JOKER, 0 },
        };

        constexpr course_fence HARD_ACCUMULATOR[] = {
            { 320, F_TALL, 0 }, { 270, F_SQUARE, 0 }, { 280, F_WALL, 0 }, { 270, F_TRIPLE, 0 },
            { 260, F_LIVERPOOL, 0 }, { 280, F_WATER, 0 }, { 250, F_TALL, 0 }, { 260, F_SQUARE, 0 },
            { 180, F_JOKER, 0 },
        };

        struct course_def
        {
            const course_fence* fences;
            int count;
            bn::fixed time_speed;       // the time allowed = the course ridden at this speed, plus slack ...
            int slack_seconds;          // ... rounded up to whole seconds
        };

        // The bots (HORSE_AUTOPILOT) ride each fence at its best speed: the perfect one is clear with about 7 / 5 /
        // 2 s to spare on the Course's Easy / Medium / Hard (with 1 s of slack on Hard, even it was 0.03 s over).
        constexpr course_def COURSES[2][3] = {
            { { EASY_COURSE, 9, 1.9, 3 }, { MEDIUM_COURSE, 12, 2.0, 2 }, { HARD_COURSE, 15, 2.1, 3 } },
            { { EASY_ACCUMULATOR, 9, 1.9, 3 }, { MEDIUM_ACCUMULATOR, 9, 2.0, 2 }, { HARD_ACCUMULATOR, 9, 2.1, 2 } },
        };

        constexpr const char* LEVEL_NAMES[] = { "Easy", "Medium", "Hard" };

        constexpr int FAULTS = 4;                   // a knockdown, a refusal or run-out, a foot in the water
        constexpr int JOKER_POINTS = 16;            // twice the last fence
        constexpr bn::fixed RUNOUT_SPEED = 2.7;     // a refusal at this speed or more is a run-out
        constexpr int FINISH_AFTER_PX = 280;        // from the last fence to the finish line
        constexpr int FINISH_POLE_DX = 13;          // the finish post is near the left edge of its sprite
        constexpr int FINISH_COAST_FRAMES = 90;
        constexpr int RETAKE_RUNWAY = 110;          // retaking a combination: back this far before element a
        constexpr int RECORD_BASE = 1000000;        // record value = BASE - (faults * 10000 + hundredths)

        int frames_to_hundredths(int frames)
        {
            return frames * 100 / 60;
        }

        bn::string<12> time_text(int hundredths)
        {
            bn::string<12> text(sb::to_text(hundredths / 100));
            text.append(".");
            text.append(sb::to_text((hundredths / 10) % 10));
            return text;
        }

        // The results card's time, to the hundredth as in the real sport: 33.03 s against 33 s allowed has to look
        // over (33.0 would look inside it).
        bn::string<12> time_text_exact(int hundredths)
        {
            bn::string<12> text(time_text(hundredths));
            text.append(sb::to_text(hundredths % 10));
            return text;
        }

        int record_value(int faults, int hundredths)
        {
            return RECORD_BASE - (bn::min(faults, 99) * 10000 + bn::min(hundredths, 9999));
        }

        // The Accumulator's record (record_slot::HORSE_ACCUM_FIRST + level, decision 0017): the most points, then the
        // faster time, as 1 + points * 10000 + (9999 - hundredths). Always above 0, so a 0-point round is a record too.
        int accumulator_record_value(int points, int hundredths)
        {
            return 1 + bn::min(points, 999) * 10000 + (9999 - bn::min(hundredths, 9999));
        }

        const bn::sprite_item& art_item(int a)
        {
            switch(a)
            {
            case ART_WALL:
                return bn::sprite_items::horse_course;
            case ART_WATER:
                return bn::sprite_items::horse_ditch;
            default:
                return bn::sprite_items::horse_obstacles;
            }
        }

        // "6a", "12", "J". letter: -1 for a fence on its own, 0 / 1 / 2 for element a / b / c of a combination.
        bn::string<4> fence_label(int number, int letter)
        {
            if(number == 0)
            {
                return bn::string<4>("J");
            }

            bn::string<4> text(sb::to_text(number));

            if(letter >= 0)
            {
                text.push_back(char('a' + letter));
            }

            return text;
        }
    }

    // ----------------------------------------------------------------------------------------- the round
    arena::arena()
    {
        reset(0, FORMAT_COURSE);
    }

    bool arena::helpers() const
    {
        return _level == 0;     // Easy only (Adam's playtest)
    }

    void arena::reset(int level, int format)
    {
        _level = bn::clamp(level, 0, 2);
        _format = format == FORMAT_ACCUMULATOR ? FORMAT_ACCUMULATOR : FORMAT_COURSE;
        _ride.reset();
        _fences.clear();
        _finish.reset();
        _finish_strip.reset();
        _banner.clear();
        _finished = false;
        _finish_frames = 0;
        _coast = 0;
        _next = 0;
        _knockdowns = 0;
        _refusals = 0;
        _runouts = 0;
        _splashes = 0;
        _time_faults = 0;
        _points = 0;
        _fences_clear = 0;
        _joker = 0;
        _joker_state = 0;
        _shown_tenths = -1;
        _shown_score = -1;
        _shown_hint = -1;
        _hint_label.clear();
#ifdef HORSE_AUTOPILOT
        _auto_for = -1;
#endif

        // Lay out the whole course (at most MAX_FENCES fences).
        const course_def& c = COURSES[_format][_level];
        BN_ASSERT(c.count <= MAX_FENCES, "horse_arena: too many fences: ", c.count);
        int x = 0;
        int number = 0;
        int start = 0;

        for(int i = 0; i < c.count; ++i)
        {
            const course_fence& cf = c.fences[i];
            x += cf.gap;

            if(cf.element == 0)
            {
                ++number;
                start = i;
            }

            bool joker = cf.kind == F_JOKER;
            bool combination = cf.element > 0 || (i + 1 < c.count && c.fences[i + 1].element > 0);
            add_fence(x, cf.kind, joker ? 0 : number, combination ? cf.element : -1, start);
        }

        _finish_x = x + FINISH_AFTER_PX;
        // The time allowed: whole seconds, so "45" on the clock means exactly 45.0 s.
        int frames = (bn::fixed(_finish_x) / c.time_speed).integer();
        _time_allowed = ((frames + 59) / 60 + c.slack_seconds) * 60;

        int sx = _ride.screen_x(_finish_x);
        _finish = bn::sprite_items::horse_finish.create_sprite(sx + FINISH_POLE_DX, GROUND_Y - 60, 0);
        _finish->set_bg_priority(2);
        _finish->set_z_order(Z_BACK);
        _finish_strip = bn::sprite_items::horse_strip.create_sprite(sx, GROUND_Y - 6, 0);
        _finish_strip->set_bg_priority(1);
        _finish_strip->set_z_order(Z_BACK);

        update_hud();
        draw();
        set_hud_visible(false);         // shown when the countdown starts (not over the intro and menus)
    }

    void arena::add_fence(int x, int k, int number, int letter, int combination_start)
    {
        _fences.push_back(fence());
        fence& f = _fences.back();
        f.x = x;
        f.kind = k;
        f.number = number;
        f.letter = letter;
        f.combination_start = combination_start;
    }

    // A fence's sprites are only made while it's near the screen (a Hard course has 15 fences and up to 40
    // sprites, and the controls pages and the ornament card need room too), in the state it's in.
    void arena::make_sprites(fence& f)
    {
        const fence_type& type = TYPES[f.kind];
        int sx = _ride.screen_x(f.x);

        for(int i = 0; i < type.pieces; ++i)
        {
            const piece& p = type.art[i];
            int y = p.art == ART_WATER ? WATER_Y : FENCE_Y;
            bool down = f.knocked && (f.kind == F_WATER || p.pole == f.knocked_pole);
            bn::sprite_ptr sprite = art_item(p.art).create_sprite(sx + p.dx, y, down ? p.down : p.frame);
            sprite.set_bg_priority(1);
            sprite.set_z_order(Z_BACK);
            f.sprites.push_back(bn::move(sprite));
            f.dx.push_back(p.dx);
        }

        // The number on a little board above it.
        bn::sprite_text_generator& generator = sb::text_generator();
        generator.set_palette_item(bn::sprite_palette_items::font_pal_white);
        generator.set_bg_priority(1);
        generator.set_center_alignment();
        bn::string<4> label = fence_label(f.number, f.letter);
        generator.generate(sx, GROUND_Y - top_of(f.kind) - 12, label, f.plate);
        generator.set_left_alignment();
        generator.set_bg_priority(0);

        for(bn::sprite_ptr& sprite : f.plate)
        {
            sprite.set_z_order(Z_BACK);
            f.plate_dx.push_back(sprite.x().integer() - sx);
        }
    }

    void arena::free_sprites(fence& f)
    {
        f.sprites.clear();
        f.dx.clear();
        f.plate.clear();
        f.plate_dx.clear();
    }

    void arena::set_hud_visible(bool visible)
    {
        _hud_visible = visible;
        _ride.set_hud_visible(visible);
        _time_label.set_visible(visible);
        _score_label.set_visible(visible);
        _hint_label.set_visible(visible);
        _banner.set_visible(visible);
    }

    void arena::set_scene_visible(bool visible)
    {
        _scene_hidden = ! visible;
        draw();
    }

    int arena::faults() const
    {
        return (_knockdowns + _refusals + _splashes) * FAULTS + _time_faults;
    }

    int arena::score() const
    {
        return bn::max(0, _points + _joker - _time_faults);
    }

    int arena::result_value() const
    {
        return _format == FORMAT_ACCUMULATOR ? score() : faults();
    }

    int arena::count_clean() const
    {
        int clean = 0;

        for(const fence& f : _fences)
        {
            if(! f.faulted_ever && ! f.skipped && ! f.around && f.done)
            {
                ++clean;
            }
        }

        return clean;
    }

    bool arena::play()
    {
        countdown();
        bool quit = false;

        while(true)
        {
            if(bn::keypad::start_pressed())
            {
                set_hud_visible(false);
                bool leave = game_pause();
                set_hud_visible(true);

                if(leave)
                {
                    quit = true;
                    break;
                }
            }

            bool done = step();
            update();

            if(done)
            {
                break;
            }
        }

        set_hud_visible(false);
        _banner.clear();
        _hint_label.clear();
        _time_label.clear();
        _score_label.clear();
        _shown_tenths = -1;
        _shown_score = -1;
        _shown_hint = -1;

        if(quit)
        {
            return false;
        }

        BN_LOG("Show jumping round: ", _format == FORMAT_ACCUMULATOR ? "accumulator " : "course ", LEVEL_NAMES[_level],
               ", faults ", faults(), ", points ", score(), " (fences ", _points, " joker ", _joker, " time -",
               _time_faults, "), time ", frames_to_hundredths(_finish_frames), " allowed ",
               frames_to_hundredths(_time_allowed), ", knockdowns ", _knockdowns, " refusals ", _refusals,
               " (run-outs ", _runouts, ") water ", _splashes, ", clean ", count_clean(), "/", _fences.size());
        return results();
    }

    // 3, 2, 1, GO!
    void arena::countdown()
    {
        set_hud_visible(true);
        sb::label big;
        constexpr bn::string_view counts[] = { "3", "2", "1" };

        for(const bn::string_view& text : counts)
        {
            big.set(0, -30, text, sb::text_color::YELLOW, sb::align::CENTER);
            sb::sfx(bn::sound_items::sfx_countdown);

            for(int i = 0; i < 40; ++i)
            {
                _ride.idle();
                sb::update();
            }
        }

        big.set(0, -30, "GO!", sb::text_color::YELLOW, sb::align::CENTER);
        sb::sfx(bn::sound_items::sfx_go);

        for(int i = 0; i < 30; ++i)
        {
            step();
            sb::update();
        }
    }

    bool arena::step()
    {
        bool faster = false, slower = false, jump = false;
#ifdef HORSE_AUTOPILOT
        autopilot(faster, slower, jump);
#else
        faster = bn::keypad::right_held();
        slower = bn::keypad::left_held();
        jump = bn::keypad::a_pressed();
#endif

        _ride.step(faster, slower, jump);

        if(! _finished)
        {
            judge();

            if(_ride.frames() == _time_allowed + 1)
            {
                _banner.show("Over the time allowed!", sb::text_color::RED);
            }

            if(_ride.centre() >= _finish_x)
            {
                cross_finish();
            }
        }
        else
        {
            --_coast;
        }

        _banner.update();
        update_hud();
        draw();
        return _finished && _coast <= 0;
    }

    // ------------------------------------------------------------------------------------------- judging
    void arena::judge()
    {
        // Nothing is judged while the horse turns away and circles back after a refusal: it may still be
        // standing past a combination's element a, which has to be jumped again, not ridden through.
        if(_next >= _fences.size() || _ride.refusing())
        {
            return;
        }

        fence& f = _fences[_next];

        if(f.kind == F_WATER)
        {
            judge_water(f);

            if(! f.done)
            {
                refusal_check(f);
            }

            return;
        }

        // Poles: on the ground, a refusal comes first. At top speed the horse covers 3-4 px a frame, so its
        // front can reach the first pole in the same frame it gets to the refusal line: that's one run-out,
        // not a knockdown as well.
        if(! _ride.airborne())
        {
            refusal_check(f);

            if(_ride.refusing() || f.done)
            {
                return;
            }
        }

        judge_poles(f);
    }

    // Poles: hooves below a pole's top while over it knock it down (one knockdown per fence per attempt).
    void arena::judge_poles(fence& f)
    {
        const fence_type& type = TYPES[f.kind];

        if(! f.around)
        {
            for(int i = 0; i < type.poles; ++i)
            {
                const pole& p = type.p[i];
                int pl = f.x + p.dx - p.half;
                int pr = f.x + p.dx + p.half;

                if(! f.knocked && pl < _ride.front() && pr > _ride.back() && _ride.height() < p.height - HIT_TOLERANCE)
                {
                    knock(f, i);
                }
            }
        }

        if(_ride.back() > right_edge(f.kind, f.x))
        {
            pass(f);
        }
    }

    // The water jump: judged where the horse lands.
    void arena::judge_water(fence& f)
    {
        if(! _ride.just_landed())
        {
            return;
        }

        int c = _ride.centre();

        if(bn::abs(c - f.x) < WATER_HALF + HORSE_HALF / 2)
        {
            f.knocked = true;
            f.faulted_ever = true;
            ++_splashes;

            if(! f.sprites.empty())
            {
                f.sprites[0].set_tiles(bn::sprite_items::horse_ditch.tiles_item(), 1);
            }

            _ride.stumble(45, 18);
            sb::sfx(bn::sound_items::sfx_splash);
            _banner.show(_format == FORMAT_ACCUMULATOR ? "In the water! No points" : "Foot in the water! 4 faults",
                         sb::text_color::RED);
            pass(f);
        }
        else if(c > f.x)
        {
            pass(f);
        }
    }

    void arena::knock(fence& f, int pole_index)
    {
        f.knocked = true;
        f.knocked_pole = pole_index;
        f.faulted_ever = true;
        const fence_type& type = TYPES[f.kind];

        for(int i = 0; i < type.pieces && i < f.sprites.size(); ++i)
        {
            if(type.art[i].pole == pole_index)
            {
                f.sprites[i].set_tiles(art_item(type.art[i].art).tiles_item(), type.art[i].down);
            }
        }

        SB_EV("horse knock ", fence_label(f.number, f.letter), " at ", _ride.frames());
        _ride.add_puff(f.x + type.p[pole_index].dx);
        _ride.stumble(30, 10);
        sb::sfx(bn::sound_items::sfx_hurt);

        if(f.kind == F_JOKER)
        {
            _joker = -JOKER_POINTS;
            _joker_state = 2;
            _banner.show("Joker down! -16", sb::text_color::RED);
        }
        else
        {
            ++_knockdowns;
            _banner.show(_format == FORMAT_ACCUMULATOR ? "Knockdown! No points" : "Knockdown! 4 faults",
                         sb::text_color::RED);
        }
    }

    // Running up to a fence on the ground without taking off: a refusal (or a run-out, at speed).
    void arena::refusal_check(fence& f)
    {
        if(_ride.airborne() || _ride.refusing())
        {
            return;
        }

        if(_ride.front() < left_edge(f.kind, f.x) - REFUSE_GAP)
        {
            return;
        }

        // Took off too early and came down on the fence (or right in front of it): that's a knockdown
        // (judge_poles() counts it), not a refusal. The water: coming down short is a refusal.
        if(f.kind != F_WATER && (_ride.just_landed() || f.landed_on))
        {
            f.landed_on = true;
            return;
        }

        if(f.kind == F_JOKER)
        {
            // The joker can be left out: the horse goes round it.
            if(! f.around)
            {
                f.around = true;
                _joker_state = 3;
                _banner.show("Rode around the joker", sb::text_color::DARK);
            }

            return;
        }

        bool runout = _ride.speed() >= RUNOUT_SPEED;
        ++_refusals;
        f.faulted_ever = true;

        if(runout)
        {
            ++_runouts;
        }

        fence& first = _fences[f.combination_start];
        ++first.refusals;
        SB_EV("horse ", runout ? "runout " : "refusal ", fence_label(f.number, f.letter), " at ", _ride.frames());

        // Circle back for another try, but not past the fence before (or, inside a combination, back to well
        // before element a: the whole combination is jumped again).
        int index = &f - _fences.begin();
        bool retake = f.letter > 0 && first.refusals < 2;
        int back;

        if(retake)
        {
            back = _ride.centre() - (left_edge(first.kind, first.x) - RETAKE_RUNWAY);
        }
        else
        {
            back = REFUSAL_BACK_PX;
        }

        int before = f.combination_start - 1;

        if(before >= 0)
        {
            back = bn::min(back, _ride.centre() - right_edge(_fences[before].kind, _fences[before].x) - 24);
        }

        _ride.refuse(back);
        bool accumulator = _format == FORMAT_ACCUMULATOR;

        if(first.refusals >= 2)
        {
            f.skipped = true;       // taken out of your way (it isn't drawn any more)
            _banner.show(accumulator ? "Refused again: no points" : "Refused again: skip it, 4 faults",
                         sb::text_color::RED);
            pass(f);
        }
        else if(retake)
        {
            bn::string<40> text(runout ? "Run-out! Back to " : "Refusal! Back to ");
            text.append(fence_label(first.number, 0));
            text.append(accumulator ? "" : ", 4 faults");
            _banner.show(text, sb::text_color::RED);
            retake_combination(index);
        }
        else
        {
            bn::string<40> text(runout ? "Run-out!" : "Refusal!");
            text.append(accumulator ? " Try again" : " 4 faults");
            _banner.show(text, sb::text_color::RED);
        }
    }

    // A refusal inside a combination: it's jumped again from element a (rebuilt).
    void arena::retake_combination(int index)
    {
        int start = _fences[index].combination_start;

        for(int i = start; i <= index; ++i)
        {
            fence& f = _fences[i];
            const fence_type& type = TYPES[f.kind];
            f.knocked = false;
            f.knocked_pole = -1;
            f.landed_on = false;
            f.done = false;

            for(int p = 0; p < type.pieces && p < f.sprites.size(); ++p)
            {
                f.sprites[p].set_tiles(art_item(type.art[p].art).tiles_item(), type.art[p].frame);
            }
        }

        _next = start;
        SB_EV("horse retake ", fence_label(_fences[start].number, _fences[start].letter));
    }

    // The fence is behind you: the next one is up.
    void arena::pass(fence& f)
    {
        if(f.done)
        {
            return;
        }

        f.done = true;
        _next = bn::max(_next, &f - _fences.begin() + 1);
        SB_EV("horse pass ", fence_label(f.number, f.letter), f.knocked ? " down" : f.skipped ? " skipped" : " clear",
              " at ", _ride.frames());

        if(f.kind == F_JOKER)
        {
            if(! f.knocked && ! f.around && ! f.skipped)
            {
                _joker = JOKER_POINTS;
                _joker_state = 1;
                _banner.show("Joker clear! +16", sb::text_color::BLUE);
                sb::sfx(bn::sound_items::sfx_record);
            }

            return;
        }

        if(! f.knocked && ! f.skipped)
        {
            sb::sfx(bn::sound_items::sfx_point);

            if(_format == FORMAT_ACCUMULATOR)
            {
                _points += f.number;
                ++_fences_clear;
                bn::string<8> text("+");
                text.append(sb::to_text(f.number));
                _banner.show(text, sb::text_color::BLUE, 40);
            }
        }
    }

    void arena::cross_finish()
    {
        _finished = true;
        _finish_frames = _ride.frames();
        _coast = FINISH_COAST_FRAMES;
        _ride.stop();

        if(_finish_frames > _time_allowed)
        {
            _time_faults = (_finish_frames - _time_allowed + 59) / 60;     // 1 for every second or part of one
        }

        if(_format == FORMAT_ACCUMULATOR)
        {
            bn::string<24> text(sb::to_text(score()));
            text.append(score() == 1 ? " point" : " points");
            _banner.show(text, sb::text_color::BLUE, FINISH_COAST_FRAMES);
            sb::sfx(bn::sound_items::sfx_go);
        }
        else if(faults() == 0)
        {
            _banner.show("Clear round!", sb::text_color::BLUE, FINISH_COAST_FRAMES);
            sb::sfx(bn::sound_items::sfx_record);
        }
        else
        {
            bn::string<24> text(sb::to_text(faults()));
            text.append(faults() == 1 ? " fault" : " faults");
            _banner.show(text, sb::text_color::DARK, FINISH_COAST_FRAMES);
            sb::sfx(bn::sound_items::sfx_go);
        }
    }

    // ------------------------------------------------------------------------------------------- autopilot
    int arena::takeoff_for(const fence& f, bn::fixed speed) const
    {
        // The middle of the jump over the middle of the fence.
        return f.x - (jump_length(speed) / 2).integer();
    }

    void arena::autopilot(bool& faster, bool& slower, bool& jump)
    {
#ifdef HORSE_AUTOPILOT
        // Test builds only: rides each fence at its best speed and takes off at the best spot.
        // HORSE_AUTOPILOT = 1 (perfect), 2 (average) or 3 (weak): how far off the speed and the takeoff are.
        if(_next >= _fences.size() || _ride.refusing())
        {
            faster = ! _ride.refusing();
            return;
        }

        const fence& f = _fences[_next];
        int skill = HORSE_AUTOPILOT;
        int plan = _next * 4 + f.refusals;

        if(_auto_for != plan)
        {
            _auto_for = plan;
            int timing = skill <= 1 ? 0 : skill == 2 ? 7 : 14;
            int speed = skill <= 1 ? 0 : skill == 2 ? 25 : 50;
            _auto_dx = sb::rand_range(-timing, timing);
            _auto_speed = TYPES[f.kind].best_speed + bn::fixed(sb::rand_range(-speed, speed)) / 100;
        }

        faster = _ride.target_speed() < _auto_speed - bn::fixed(0.05);
        slower = _ride.target_speed() > _auto_speed + bn::fixed(0.05);

        if(f.kind == F_JOKER && skill >= 3)
        {
            return;     // the weak rider goes round the joker
        }

#ifdef HORSE_TEST_REFUSE_B
        // Test the combination retake: the first try at each element b isn't jumped (a refusal or run-out),
        // so the whole combination has to be jumped again from element a.
        if(f.letter == 1 && _fences[f.combination_start].refusals == 0)
        {
            return;
        }
#endif

        int takeoff = takeoff_for(f, _ride.speed()) + _auto_dx;
        bn::fixed d = _ride.distance();
        jump = d >= takeoff && d < takeoff + _ride.speed() + 1;
#else
        (void) faster;
        (void) slower;
        (void) jump;
#endif
    }

    // ------------------------------------------------------------------------------------------------- HUD
    void arena::update_hud()
    {
        int frames = _finished ? _finish_frames : _ride.frames();
        int tenths = frames_to_hundredths(frames) / 10;

        if(tenths != _shown_tenths)
        {
            _shown_tenths = tenths;
            bn::string<24> text(time_text(tenths * 10));
            text.append(" / ");
            text.append(sb::to_text(_time_allowed / 60));
            _time_label.set(-114, -71, text, frames > _time_allowed ? sb::text_color::RED : sb::text_color::WHITE);
            _time_label.set_visible(_hud_visible);
        }

        int shown = _format == FORMAT_ACCUMULATOR ? _points + _joker : faults();

        if(shown != _shown_score)
        {
            _shown_score = shown;
            bn::string<24> text(_format == FORMAT_ACCUMULATOR ? "Points " : "Faults ");
            text.append(sb::to_text(shown));
            sb::text_color color = _format == FORMAT_ACCUMULATOR ? sb::text_color::WHITE :
                                   shown ? sb::text_color::RED : sb::text_color::WHITE;
            _score_label.set(114, -71, text, color, sb::align::RIGHT);
            _score_label.set_visible(_hud_visible);
        }

        // Easy only: which fence is next and how to ride it.
        if(! helpers())
        {
            return;
        }

        int hint = _finished ? -2 : _next;

        if(hint != _shown_hint)
        {
            _shown_hint = hint;

            if(! _finished && _next < _fences.size())
            {
                const fence& f = _fences[_next];
                const fence_type& type = TYPES[f.kind];
                bn::string<48> text;

                if(f.kind == F_JOKER)
                {
                    text.append("Joker: ");
                }
                else
                {
                    text.append(fence_label(f.number, f.letter));
                    text.append(": ");
                    text.append(type.name);
                    text.append(", ");
                }

                text.append(type.advice);
                _hint_label.set(0, -58, text, sb::text_color::YELLOW, sb::align::CENTER);
            }
            else
            {
                _hint_label.set(0, -58, "To the finish!", sb::text_color::YELLOW, sb::align::CENTER);
            }

            _hint_label.set_visible(_hud_visible);
        }
    }

    void arena::draw()
    {
        int marker = -1;

        if(helpers() && ! _finished && _next < _fences.size())
        {
            const fence& f = _fences[_next];

            if(! (f.kind == F_JOKER && f.around))
            {
                marker = takeoff_for(f, _ride.target_speed());
            }
        }

        _ride.draw(marker);

        for(fence& f : _fences)
        {
            int sx = _ride.screen_x(f.x);
            bool near = sx > -200 && sx < 200;

            if(near && f.sprites.empty())
            {
                make_sprites(f);
            }
            else if(! near && ! f.sprites.empty())
            {
                free_sprites(f);
            }

            bool on_screen = sx > -160 && sx < 160 && ! f.skipped && ! _scene_hidden;

            for(int i = 0; i < f.sprites.size(); ++i)
            {
                f.sprites[i].set_x(sx + f.dx[i]);
                f.sprites[i].set_visible(on_screen);
            }

            for(int i = 0; i < f.plate.size(); ++i)
            {
                f.plate[i].set_x(sx + f.plate_dx[i]);
                f.plate[i].set_visible(on_screen);
            }
        }

        if(_finish)
        {
            int sx = _ride.screen_x(_finish_x);
            bool on_screen = sx > -150 && sx < 150 && ! _scene_hidden;
            _finish->set_x(sx + FINISH_POLE_DX);
            _finish_strip->set_x(sx);
            _finish->set_visible(on_screen);
            _finish_strip->set_visible(on_screen);
        }
    }

    // -------------------------------------------------------------------------------------- the results card
    bn::string<16> arena::record_value_text(int value)
    {
        int packed = RECORD_BASE - value;
        int f = packed / 10000;
        bn::string<16> text;

        if(f == 0)
        {
            text.append("Clear ");
        }
        else
        {
            text.append(sb::to_text(f));
            text.append("f ");
        }

        text.append(time_text(packed % 10000));
        text.append("s");
        return text;
    }

    bn::string<16> arena::accumulator_value_text(int value)
    {
        int points = (value - 1) / 10000;
        bn::string<16> text(sb::to_text(points));
        text.append(points == 1 ? " pt" : " pts");
        return text;
    }

    // The card: the result, where it came from (faults by cause or points by part, the time against the time
    // allowed), what this level's ornament needed and whether you got it, the best round. Returns true to ride
    // again.
    bool arena::results()
    {
        bool accumulator = _format == FORMAT_ACCUMULATOR;
        int value = result_value();
        int hundredths = frames_to_hundredths(_finish_frames);
        int tier = _level + 1;
        int had = sb::progress::earned_tier(sb::GAME_HORSE);

        // The record first, then the ornament: award_ornament() saves the tier and then waits on its banner, so a
        // power-off during the banner must not lose the record. Each format keeps its own records
        // (docs/decisions/0017-record-slots.md): the Course its best round (fewest faults, then time) in 18-20, the
        // Accumulator its best points (then time) in 29-31.
        int slot = (accumulator ? sb::record_slot::HORSE_ACCUM_FIRST : sb::record_slot::HORSE_FIRST) + _level;
        bool record = sb::submit_extra(slot, accumulator ? accumulator_record_value(value, hundredths) :
                                                           record_value(faults(), hundredths),
                                       sb::player_character());

        int earned = sb::award_ornament(sb::GAME_HORSE, _level, value);

        if(earned == 0)
        {
            bool good = record || (accumulator ? _joker_state == 1 : faults() == 0);
            sb::play_jingle(good ? bn::music_items::jingle_record : bn::music_items::jingle_over);
        }

        // Everything fits in the box (rows 0..13), so the menu below (rows 14..19) doesn't cover it.
        sb::panel(3, 0, 24, 14);
        sb::label title, left[4], right[4], goal, status, best, record_label;
        constexpr int LEFT_X = -88, RIGHT_X = 88, ROW0 = -58, STEP = 11;

        bn::string<40> text(LEVEL_NAMES[_level]);
        text.append(": ");

        if(accumulator)
        {
            text.append(sb::to_text(value));
            text.append(value == 1 ? " point" : " points");
        }
        else if(value == 0)
        {
            text.append("Clear round!");
        }
        else
        {
            text.append(sb::to_text(value));
            text.append(value == 1 ? " fault" : " faults");
        }

        title.set(0, -71, text, accumulator || value == 0 ? sb::text_color::BLUE : sb::text_color::RED,
                  sb::align::CENTER);

        // The time against the time allowed (both formats).
        bn::string<40> clock("Time ");
        clock.append(time_text_exact(hundredths));
        clock.append("s, allowed ");
        clock.append(sb::to_text(_time_allowed / 60));
        clock.append("s");

        auto row = [&](int i, const bn::string_view& what, int amount, bool sign) {
            left[i].set(LEFT_X, ROW0 + i * STEP, what, sb::text_color::DARK);
            bn::string<12> number;

            if(sign && amount > 0)
            {
                number.append("+");
            }

            number.append(sb::to_text(amount));
            right[i].set(RIGHT_X, ROW0 + i * STEP, number, amount == 0 ? sb::text_color::DARK :
                         (sign ? amount > 0 : amount < 0) ? sb::text_color::BLUE : sb::text_color::RED,
                         sb::align::RIGHT);
        };

        if(accumulator)
        {
            bn::string<40> line("Fences 1-8: ");
            line.append(sb::to_text(_fences_clear));
            line.append(" clear");
            row(0, line, _points, true);

            constexpr const char* JOKER[] = { "Joker: not reached", "Joker: clear", "Joker: knocked down",
                                              "Joker: ridden around" };
            row(1, JOKER[_joker_state], _joker, true);
            row(2, clock, -_time_faults, true);

            bn::string<40> misses("Knockdowns ");
            misses.append(sb::to_text(_knockdowns + (_joker_state == 2 ? 1 : 0)));
            misses.append(", refusals ");
            misses.append(sb::to_text(_refusals));
            left[3].set(LEFT_X, ROW0 + 3 * STEP, misses, sb::text_color::DARK);
        }
        else
        {
            // Faults by cause: how many times, and the faults they cost.
            auto cause = [](const char* what, int count) {
                bn::string<40> line(what);
                line.append(" x");
                line.append(sb::to_text(count));
                return line;
            };

            row(0, cause("Knockdowns", _knockdowns), _knockdowns * FAULTS, false);
            row(1, cause(_runouts ? "Refusals/run-outs" : "Refusals", _refusals), _refusals * FAULTS, false);
            row(2, cause("Foot in the water", _splashes), _splashes * FAULTS, false);
            row(3, clock, _time_faults, false);
        }

        // What this level's ornament needed, and how it went.
        bn::string<48> needed(sb::progress::tier_name(tier));
        needed.append(": ");
        needed.append(sb::progress::goal_text(sb::GAME_HORSE, tier));
        goal.set(0, ROW0 + 4 * STEP + 2, needed, sb::text_color::RED, sb::align::CENTER);

        bn::string<40> how;
        sb::text_color how_color = sb::text_color::DARK;

        if(earned > 0)
        {
            how.append(sb::progress::tier_name(tier));
            how.append(" ornament earned!");
            how_color = sb::text_color::BLUE;
        }
        else if(sb::progress::tier_for_result(sb::GAME_HORSE, _level, value) >= tier)
        {
            how.append("Done! You have ");
            how.append(sb::progress::tier_name(bn::max(had, tier)));
            how.append(" already");
            how_color = sb::text_color::BLUE;
        }
        else
        {
            // How far off: the goal table isn't visible from here, so find the line by asking it.
            int line = -1;

            if(accumulator)
            {
                for(int p = value + 1; p <= 120 && line < 0; ++p)
                {
                    if(sb::progress::tier_for_result(sb::GAME_HORSE, _level, p) >= tier)
                    {
                        line = p;
                    }
                }
            }
            else
            {
                for(int f = value - 1; f >= 0 && line < 0; --f)
                {
                    if(sb::progress::tier_for_result(sb::GAME_HORSE, _level, f) >= tier)
                    {
                        line = f;
                    }
                }
            }

            how.append("Not yet");

            if(line >= 0)
            {
                int off = bn::abs(value - line);
                how.append(": ");
                how.append(sb::to_text(off));
                how.append(accumulator ? (off == 1 ? " point short" : " points short") :
                                         (off == 1 ? " fault too many" : " faults too many"));
            }

            how_color = sb::text_color::RED;
        }

        status.set(0, ROW0 + 5 * STEP + 2, how, how_color, sb::align::CENTER);

        {
            bn::string<40> best_line("Best: ");
            int best_value = sb::extra_score(slot);

            if(best_value > 0)
            {
                best_line.append(accumulator ? accumulator_value_text(best_value) : record_value_text(best_value));
                best_line.append("  ");
                best_line.append(sb::extra_name(slot));
            }
            else
            {
                best_line.append("---");
            }

            best.set(0, ROW0 + 6 * STEP + 2, best_line, sb::text_color::DARK, sb::align::CENTER);
        }

        for(int t = 0; t < 50; ++t)
        {
            if(record && t % 20 == 0)
            {
                record_label.set(0, 21, "{ NEW RECORD! {", sb::text_color::YELLOW, sb::align::CENTER);
            }

            sb::update();
        }

        if(record)
        {
            sb::sfx(bn::sound_items::sfx_record);
        }

        constexpr bn::string_view items[] = { "Ride again", "Back to map" };
        int choice = sb::menu(8, 14, items, 0, true);
        sb::panel_clear();
        return choice == 0;
    }
}
