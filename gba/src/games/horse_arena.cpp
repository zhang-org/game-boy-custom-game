// Show Jumping's main mode: a round in the show jumping arena (see horse_arena.h and decision 0020).
//
// The fences are real show jumping fences (striped poles in cups on white wing standards, graphics/horse/
// horse_fences, drawn by tools/art/make_horse.py):
//   * vertical, tall vertical   poles one above the other, no spread. Tap A for the low one; hold for the tall.
//   * planks                    flat painted boards: a vertical that's a little taller (a short hold).
//   * oxer, square oxer         two elements one behind the other (a spread): hold A long, it's wide.
//   * triple bar                three poles rising away from you: long and high, hold A long.
//   * wall                      a painted brick wall with coping blocks on top: the tallest, hold A long.
//   * water                     a wide water jump: hold A long and land past the white lath (a foot in it: 4).
//   * liverpool                 a vertical over a water tray: jump it like the planks (the tray is only scary).
// Too big: a jump far higher than a low fence (the vertical, the planks, the liverpool) lands heavy (TOO_BIG in
// horse_ride.h): the horse stumbles and can't take off again for a moment. No faults for that, but every course
// puts low fences in doubles, trebles and related lines (the next fence one stride on), where a heavy landing
// leaves no time to jump the next one. So holding A as long as you can is never the safe way round.
//
// The horse gallops on its own (no speed control, no refusals): miss the takeoff and it crashes through the poles
// (a knockdown, the pole falls) or splashes through the water. Easy is the only course with helpers (the "what's
// next" line and the takeoff pin), as Adam asked after his checkpoint playtest.
//
// Test builds: USERFLAGS=-DHORSE_AUTOPILOT=1 (strong), 2 (average) or 3 (weak) ride by themselves: the result line
// ("Show jumping round: ...") is logged at the end of each round. Add -DHORSE_AUTOPILOT_LOOP and it rides round
// after round, Easy, Medium, Hard, Easy ... with no results card (and no records or ornaments), for clear rates.
// Add -DHORSE_AUTOPILOT_HOLD=<frames> and it holds A that long at every fence (20: "always hold A"), with the same
// takeoff timing as its skill.
// The dev ROM logs every judging event: "EV horse knock|water|heavy|pass <fence> ...".
#include "horse_arena.h"

#include "bn_assert.h"
#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_sprite_text_generator.h"
#include "bn_string_view.h"

#include "bn_music_items.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_horse_fences.h"
#include "bn_sprite_items_horse_finish.h"
#include "bn_sprite_items_horse_strip.h"
#include "bn_sprite_items_horse_water.h"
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
            F_VERTICAL, F_TALL, F_PLANKS, F_OXER, F_SQUARE, F_TRIPLE, F_WALL, F_WATER, F_LIVERPOOL, F_COUNT
        };

        // horse_fences elements (tools/art/make_horse.py: FENCE_ELEMENTS), 3 frames each: standing, falling, down.
        enum element
        {
            E_VERTICAL, E_TALL, E_PLANKS, E_OXER_FRONT, E_OXER_BACK, E_SQUARE, E_TRIPLE_LOW, E_TRIPLE_MID,
            E_TRIPLE_HIGH, E_WALL, E_LIVERPOOL, E_WATER = -1
        };

        constexpr int FENCE_Y = GROUND_Y - 23;      // the 32x64 fence frames: the ground under the middle on row 55
        constexpr int WATER_Y = GROUND_Y - 7;       // the water jump (64x32): the ground on row 23
        constexpr int FALL_FRAMES = 10;             // a knocked pole shows its falling frame this long

        struct pole
        {
            short dx;           // from the fence's middle
            short half;         // half width
            short height;
        };

        struct piece
        {
            signed char element;
            signed char pole;   // which pole knocks it down
            short dx;
        };

        struct fence_type
        {
            const char* name;           // the hint line (Easy)
            const char* advice;         // the hint line (Easy)
            int poles;                  // 0 = the water jump
            pole p[3];
            int pieces;
            piece art[3];
            int hold;                   // how long to hold A (frames): the takeoff pin and the bots use it
            int apex_dx;                // where the top of the jump should be, from the middle
            int too_big;                // a jump higher than this lands heavy (0: never; tall and wide fences)
        };

        constexpr int WATER_HALF = 30;

        constexpr fence_type TYPES[F_COUNT] = {
            { "vertical", "tap A", 1, { { 0, 6, 15 } }, 1, { { E_VERTICAL, 0, 0 } }, 4, 0, 15 + TOO_BIG },
            { "tall vertical", "hold A", 1, { { 0, 6, 25 } }, 1, { { E_TALL, 0, 0 } }, 10, 0, 0 },
            { "planks", "hold A a bit", 1, { { 0, 7, 20 } }, 1, { { E_PLANKS, 0, 0 } }, 6, 0, 20 + TOO_BIG },
            { "oxer", "hold A long", 2, { { -16, 6, 15 }, { 16, 6, 17 } },
              2, { { E_OXER_FRONT, 0, -16 }, { E_OXER_BACK, 1, 16 } }, 15, 2, 0 },
            { "square oxer", "hold A long", 2, { { -13, 6, 20 }, { 13, 6, 20 } },
              2, { { E_SQUARE, 0, -13 }, { E_SQUARE, 1, 13 } }, 14, 0, 0 },
            { "triple bar", "hold A long", 3, { { -15, 3, 12 }, { 0, 3, 18 }, { 15, 3, 24 } },
              3, { { E_TRIPLE_LOW, 0, -15 }, { E_TRIPLE_MID, 1, 0 }, { E_TRIPLE_HIGH, 2, 15 } }, 16, 4, 0 },
            { "wall", "hold A long", 1, { { 0, 9, 29 } }, 1, { { E_WALL, 0, 0 } }, 16, 0, 0 },
            { "water", "hold A long", 0, {}, 1, { { E_WATER, 0, 0 } }, 16, 4, 0 },
            { "liverpool", "hold A a bit", 1, { { 0, 6, 19 } }, 1, { { E_LIVERPOOL, 0, 0 } }, 6, 0, 19 + TOO_BIG },
        };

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

            return top + 8;     // the standards' tops (above the far cup)
        }

        // ---- The courses
        struct course_fence
        {
            short gap;          // px from the previous fence's middle (the first: from the start)
            char kind;
            char element;       // 0: a new number; 1, 2: element b, c of the previous number's combination
        };

        // Related distances (middle to middle): one stride between landing and takeoff, after a jump of the right
        // size. After a heavy landing (a low fence jumped too big) there's no time to take off for the next one.
        // A double or treble's elements share a number (6a, 6b); a related line is the next number, one stride on.
        // Tuned with the bots (decision 0020): Easy's are a little longer, Hard's gallop is faster.
        constexpr short EASY_STRIDE = 135;          // Easy's double
        constexpr short ONE_STRIDE = 130;           // Medium's and Hard's doubles and treble
        constexpr short MEDIUM_LINE = 135;
        constexpr short LINE = 140;                 // Easy's and Hard's related lines

        constexpr course_fence EASY_COURSE[] = {
            { 320, F_VERTICAL, 0 }, { 290, F_PLANKS, 0 }, { 290, F_VERTICAL, 0 }, { EASY_STRIDE, F_VERTICAL, 1 },
            { 300, F_OXER, 0 }, { 300, F_VERTICAL, 0 }, { LINE, F_TALL, 0 }, { 300, F_PLANKS, 0 },
            { LINE, F_VERTICAL, 0 },
        };

        constexpr course_fence MEDIUM_COURSE[] = {
            { 320, F_VERTICAL, 0 }, { MEDIUM_LINE, F_OXER, 0 }, { 290, F_PLANKS, 0 }, { MEDIUM_LINE, F_TALL, 0 },
            { 310, F_WATER, 0 }, { 300, F_VERTICAL, 0 }, { ONE_STRIDE, F_VERTICAL, 1 }, { 300, F_WALL, 0 },
            { 290, F_LIVERPOOL, 0 }, { ONE_STRIDE, F_OXER, 1 }, { 300, F_TRIPLE, 0 }, { 290, F_PLANKS, 0 },
        };

        constexpr course_fence HARD_COURSE[] = {
            { 320, F_TALL, 0 }, { 280, F_SQUARE, 0 }, { 280, F_LIVERPOOL, 0 }, { LINE, F_WALL, 0 },
            { 290, F_VERTICAL, 0 }, { ONE_STRIDE, F_PLANKS, 1 }, { LINE, F_OXER, 2 }, { 300, F_WATER, 0 },
            { 280, F_TRIPLE, 0 }, { 270, F_PLANKS, 0 }, { LINE, F_SQUARE, 0 }, { 280, F_VERTICAL, 0 },
            { LINE, F_TALL, 1 }, { 290, F_LIVERPOOL, 0 }, { LINE, F_WALL, 0 },
        };

        struct course_def
        {
            const course_fence* fences;
            int count;
            bn::fixed pace;             // the gallop: each course a little faster
        };

        constexpr course_def COURSES[3] = {
            { EASY_COURSE, 9, 2.3 }, { MEDIUM_COURSE, 12, 2.4 }, { HARD_COURSE, 15, 2.5 },
        };

        constexpr const char* LEVEL_NAMES[] = { "Easy", "Medium", "Hard" };

        constexpr int FAULTS = 4;                   // a knockdown, a foot in the water
        constexpr int FINISH_AFTER_PX = 280;        // from the last fence to the finish line
        constexpr int FINISH_POLE_DX = 13;          // the finish post is near the left edge of its sprite
        constexpr int FINISH_COAST_FRAMES = 90;

        // The record (record_slot::HORSE_FIRST + level, decision 0020): fewest faults, as BASE - faults * 10000.
        // The speed version (decision 0017) saved 1000000 - (faults * 10000 + hundredths), always lower, so the
        // first auto-run round on a level replaces an old record.
        constexpr int RECORD_BASE = 2000000;
        constexpr int OLD_RECORD_BASE = 1000000;

        int record_value(int faults)
        {
            return RECORD_BASE - bn::min(faults, 99) * 10000;
        }

        const bn::sprite_item& art_item(int element)
        {
            return element == E_WATER ? bn::sprite_items::horse_water : bn::sprite_items::horse_fences;
        }

        // A piece's frame: the water 0 (1: the splash), a fence element 3 * element + 0 standing / 1 falling / 2 down.
        int art_frame(int element, int state)
        {
            return element == E_WATER ? (state > 0 ? 1 : 0) : element * 3 + state;
        }

        // "6a", "12". letter: -1 for a fence on its own, 0 / 1 / 2 for element a / b / c of a combination.
        bn::string<4> fence_label(int number, int letter)
        {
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
        reset(0);
    }

    bool arena::helpers() const
    {
        return _level == 0;     // Easy only (Adam's playtest)
    }

    void arena::reset(int level)
    {
        _level = bn::clamp(level, 0, 2);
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
        _splashes = 0;
        _heavy = 0;
        _jump_for = -1;
        _shown_score = -1;
        _shown_hint = -1;
        _shown_fence = -1;
        _hint_label.clear();
#ifdef HORSE_AUTOPILOT
        _auto_for = -1;
        _auto_held = -1;
#endif

        // Lay out the whole course (at most MAX_FENCES fences).
        const course_def& c = COURSES[_level];
        BN_ASSERT(c.count <= MAX_FENCES, "horse_arena: too many fences: ", c.count);
        _ride.set_pace(c.pace);
        int x = 0;
        int number = 0;

        for(int i = 0; i < c.count; ++i)
        {
            const course_fence& cf = c.fences[i];
            x += cf.gap;

            if(cf.element == 0)
            {
                ++number;
            }

            bool combination = cf.element > 0 || (i + 1 < c.count && c.fences[i + 1].element > 0);
            add_fence(x, cf.kind, number, combination ? cf.element : -1);
        }

        _fence_count = number;
        _finish_x = x + FINISH_AFTER_PX;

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

    void arena::add_fence(int x, int k, int number, int letter)
    {
        _fences.push_back(fence());
        fence& f = _fences.back();
        f.x = x;
        f.kind = k;
        f.number = number;
        f.letter = letter;
    }

    // A fence's sprites are only made while it's near the screen (a Hard course has 15 fences and up to 30
    // sprites, and the controls pages and the ornament card need room too), in the state it's in.
    void arena::make_sprites(fence& f)
    {
        const fence_type& type = TYPES[f.kind];
        int sx = _ride.screen_x(f.x);

        for(int i = 0; i < type.pieces; ++i)
        {
            const piece& p = type.art[i];
            int y = p.element == E_WATER ? WATER_Y : FENCE_Y;
            bn::sprite_ptr sprite = art_item(p.element).create_sprite(sx + p.dx, y, art_frame(p.element, 0));
            sprite.set_bg_priority(1);
            sprite.set_z_order(Z_BACK);
            f.sprites.push_back(bn::move(sprite));
            f.dx.push_back(p.dx);
        }

        set_piece_frames(f);

        // The number on a little board above it.
        bn::sprite_text_generator& generator = sb::text_generator();
        generator.set_palette_item(bn::sprite_palette_items::font_pal_white);
        generator.set_bg_priority(1);
        generator.set_center_alignment();
        bn::string<4> label = fence_label(f.number, f.letter);
        int plate_y = f.kind == F_WATER ? GROUND_Y - 22 : GROUND_Y - top_of(f.kind) - 10;
        generator.generate(sx, plate_y, label, f.plate);
        generator.set_left_alignment();
        generator.set_bg_priority(0);

        for(bn::sprite_ptr& sprite : f.plate)
        {
            sprite.set_z_order(Z_BACK);
            f.plate_dx.push_back(sprite.x().integer() - sx);
        }
    }

    // Each piece in its state: the knocked pole falling (for FALL_FRAMES), then down; the water splashing.
    void arena::set_piece_frames(fence& f)
    {
        const fence_type& type = TYPES[f.kind];

        for(int i = 0; i < type.pieces && i < f.sprites.size(); ++i)
        {
            const piece& p = type.art[i];
            int state = 0;

            if(f.knocked && (p.element == E_WATER || p.pole == f.knocked_pole))
            {
                state = f.falling > 0 ? 1 : 2;
            }

            f.sprites[i].set_tiles(art_item(p.element).tiles_item(), art_frame(p.element, state));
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
        _fence_label.set_visible(visible);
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
        return (_knockdowns + _splashes) * FAULTS;
    }

    // Numbered fences jumped clear, as the HUD counts them: a double is one fence, clear if every element is.
    int arena::count_clean() const
    {
        int clean = 0;

        for(int number = 1; number <= _fence_count; ++number)
        {
            bool clear = true;
            bool done = false;

            for(const fence& f : _fences)
            {
                if(f.number == number)
                {
                    clear = clear && ! f.knocked;
                    done = f.done;
                }
            }

            if(clear && done)
            {
                ++clean;
            }
        }

        return clean;
    }

    bool arena::play()
    {
#ifdef HORSE_AUTOPILOT_LOOP
        // Test builds: round after round (Easy, Medium, Hard, Easy ...), no results card.
        for(int round = 1; ; ++round)
        {
#endif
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
        _fence_label.clear();
        _score_label.clear();
        _shown_score = -1;
        _shown_hint = -1;
        _shown_fence = -1;

        if(quit)
        {
            return false;
        }

        BN_LOG("Show jumping round: ", LEVEL_NAMES[_level], " faults ", faults(), " knockdowns ", _knockdowns,
               " water ", _splashes, " clean ", count_clean(), "/", _fence_count, " heavy ", _heavy,
               " frames ", _finish_frames);
#ifdef HORSE_AUTOPILOT_LOOP
        BN_LOG("horse loop round ", round);
        reset((_level + 1) % 3);
        }
#else
        return results();
#endif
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
        bool pressed = false, held = false;
#ifdef HORSE_AUTOPILOT
        autopilot(pressed, held);
#else
        pressed = bn::keypad::a_pressed();
        held = bn::keypad::a_held();
#endif

        _ride.step(pressed, held);

        if(_ride.just_took_off())
        {
            _jump_for = _next;
        }
        else if(_ride.just_landed())
        {
            check_landing();
        }

        if(! _finished)
        {
            judge();

            if(_ride.centre() >= _finish_x)
            {
                cross_finish();
            }
        }
        else
        {
            --_coast;
        }

        for(fence& f : _fences)
        {
            if(f.falling > 0)
            {
                --f.falling;

                if(f.falling == 0)
                {
                    set_piece_frames(f);
                }
            }
        }

        _banner.update();
        update_hud();
        draw();
        return _finished && _coast <= 0;
    }

    // ------------------------------------------------------------------------------------------- judging
    void arena::judge()
    {
        if(_next >= _fences.size())
        {
            return;
        }

        fence& f = _fences[_next];

        if(f.kind == F_WATER)
        {
            judge_water(f);
        }
        else
        {
            judge_poles(f);
        }
    }

    // Poles: hooves below a pole's top while over it knock it down (one knockdown per fence). On the ground the
    // horse runs straight into the first pole: that's a knockdown too.
    void arena::judge_poles(fence& f)
    {
        const fence_type& type = TYPES[f.kind];

        for(int i = 0; i < type.poles && ! f.knocked; ++i)
        {
            const pole& p = type.p[i];
            int pl = f.x + p.dx - p.half;
            int pr = f.x + p.dx + p.half;

            if(pl < _ride.front() && pr > _ride.back() && _ride.height() < p.height - HIT_TOLERANCE)
            {
                knock(f, i);
            }
        }

        if(_ride.back() > right_edge(f.kind, f.x))
        {
            pass(f);
        }
    }

    // The water jump: a landing in it, or galloping into it on the ground, is a foot in the water.
    void arena::judge_water(fence& f)
    {
        int c = _ride.centre();

        if(_ride.just_landed() && bn::abs(c - f.x) < WATER_HALF + 2)
        {
            splash(f);
        }
        else if(! _ride.airborne() && c > f.x - WATER_HALF + 4 && c < f.x + WATER_HALF)
        {
            splash(f);
        }
        else if(c > f.x + WATER_HALF + 2 && ! _ride.airborne())
        {
            pass(f);
        }
    }

    // A jump far too big for a low fence lands heavy (TOO_BIG, horse_ride.h): no faults, but a stumble.
    void arena::check_landing()
    {
        if(_jump_for < 0 || _jump_for >= _fences.size())
        {
            return;
        }

        const fence& f = _fences[_jump_for];
        int too_big = TYPES[f.kind].too_big;
        _jump_for = -1;

        if(too_big > 0 && ! f.knocked && _ride.jump_top() > too_big)
        {
            ++_heavy;
            _ride.land_heavy();
            SB_EV("horse heavy ", fence_label(f.number, f.letter), " top ", _ride.jump_top(), " at ", _ride.frames());
            _banner.show("Too big! Stumble", sb::text_color::DARK);
        }
    }

    void arena::splash(fence& f)
    {
        f.knocked = true;
        ++_splashes;
        set_piece_frames(f);
        SB_EV("horse water ", fence_label(f.number, f.letter), " at ", _ride.frames());
        _ride.stumble(45, 18);
        sb::sfx(bn::sound_items::sfx_splash);
        _banner.show("Water! 4 faults", sb::text_color::RED);
        pass(f);
    }

    void arena::knock(fence& f, int pole_index)
    {
        f.knocked = true;
        f.knocked_pole = pole_index;
        f.falling = FALL_FRAMES;
        set_piece_frames(f);
        const fence_type& type = TYPES[f.kind];

        SB_EV("horse knock ", fence_label(f.number, f.letter), " pole ", pole_index, " at ", _ride.frames());
        _ride.add_puff(f.x + type.p[pole_index].dx);
        _ride.stumble(30, 10);
        sb::sfx(bn::sound_items::sfx_hurt);
        ++_knockdowns;
        _banner.show("Knockdown! 4 faults", sb::text_color::RED);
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
        SB_EV("horse pass ", fence_label(f.number, f.letter), f.knocked ? " down" : " clear", " at ", _ride.frames());

        if(! f.knocked)
        {
            sb::sfx(bn::sound_items::sfx_point);
        }
    }

    void arena::cross_finish()
    {
        _finished = true;
        _finish_frames = _ride.frames();
        _coast = FINISH_COAST_FRAMES;
        _ride.stop();

        if(faults() == 0)
        {
            _banner.show("Clear round!", sb::text_color::BLUE, FINISH_COAST_FRAMES);
            sb::sfx(bn::sound_items::sfx_record);
        }
        else
        {
            bn::string<24> text(sb::to_text(faults()));
            text.append(" faults");
            _banner.show(text, sb::text_color::DARK, FINISH_COAST_FRAMES);
            sb::sfx(bn::sound_items::sfx_go);
        }
    }

    // ------------------------------------------------------------------------------------------- autopilot
    // Where to take off for the fence's own hold (the pin on Easy): the top of the jump over its middle.
    int arena::takeoff_for(const fence& f) const
    {
        const fence_type& type = TYPES[f.kind];
        return f.x + type.apex_dx - jump_path(type.hold, _ride.pace()).to_apex;
    }

    void arena::autopilot(bool& pressed, bool& held)
    {
#ifdef HORSE_AUTOPILOT
        // Test builds only. HORSE_AUTOPILOT = 1 (strong), 2 (average) or 3 (weak): how far off the takeoff
        // (in frames) and the hold (in frames) can be, at random for each fence. The average one misreads 10 % of
        // the fences (it holds A as long as for another kind), the weak one 30 %, and it tends to let go too soon.
        if(_auto_held >= 0)
        {
            held = _auto_held < _auto_hold;
            ++_auto_held;

            if(! held)
            {
                _auto_held = -1;
            }

            return;
        }

        if(_next >= _fences.size() || _finished)
        {
            return;
        }

        const fence& f = _fences[_next];
        const fence_type& type = TYPES[f.kind];
        int skill = HORSE_AUTOPILOT;

        if(_auto_for != _next)
        {
            _auto_for = _next;
            int timing = skill <= 1 ? 2 : skill == 2 ? 4 : 6;
            int hold = skill <= 1 ? 2 : skill == 2 ? 4 : 5;
            int bias = skill >= 3 ? -3 : 0;
            int misread = skill <= 1 ? 0 : skill == 2 ? 10 : 30;     // % of fences read wrong: another one's hold
            int base = sb::rand_range(0, 99) < misread ? TYPES[sb::rand_range(0, F_COUNT - 1)].hold : type.hold;
            _auto_hold = bn::clamp(base + bias + sb::rand_range(-hold, hold), 2, HOLD_MAX + 4);
#ifdef HORSE_AUTOPILOT_HOLD
            _auto_hold = HORSE_AUTOPILOT_HOLD;      // one hold for every fence (e.g. 20: "always hold A")
#endif
            _auto_dx = (_ride.pace() * sb::rand_range(-timing, timing)).integer();
        }

        // Its own takeoff spot for the hold it's going to use.
        int takeoff = f.x + type.apex_dx - jump_path(_auto_hold, _ride.pace()).to_apex + _auto_dx;
        bn::fixed d = _ride.distance();

        if(d < takeoff && d + _ride.speed() >= takeoff)
        {
            pressed = true;
            held = true;
            _auto_held = 0;
        }
#else
        (void) pressed;
        (void) held;
#endif
    }

    // ------------------------------------------------------------------------------------------------- HUD
    void arena::update_hud()
    {
        int number = _next < _fences.size() ? _fences[_next].number : _fence_count + 1;

        if(number != _shown_fence)
        {
            _shown_fence = number;
            bn::string<24> text;

            if(number <= _fence_count)
            {
                text.append("Fence ");
                text.append(sb::to_text(number));
                text.append(" of ");
                text.append(sb::to_text(_fence_count));
            }
            else
            {
                text.append("Finish!");
            }

            _fence_label.set(-114, -71, text, sb::text_color::WHITE);
            _fence_label.set_visible(_hud_visible);
        }

        int shown = faults();

        if(shown != _shown_score)
        {
            _shown_score = shown;
            bn::string<24> text("Faults ");
            text.append(sb::to_text(shown));
            _score_label.set(114, -71, text, shown ? sb::text_color::RED : sb::text_color::WHITE, sb::align::RIGHT);
            _score_label.set_visible(_hud_visible);
        }

        // Easy only: which fence is next and how to jump it.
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
                bn::string<48> text(fence_label(f.number, f.letter));
                text.append(": ");
                text.append(type.name);
                text.append(", ");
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
            marker = takeoff_for(_fences[_next]);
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

            bool on_screen = sx > -160 && sx < 160 && ! _scene_hidden;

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
        bn::string<16> text;

        if(value > OLD_RECORD_BASE)
        {
            int f = (RECORD_BASE - value) / 10000;

            if(f == 0)
            {
                text.append("Clear round");
            }
            else
            {
                text.append(sb::to_text(f));
                text.append(" faults");
            }

            return text;
        }

        // The speed version's record (decision 0017): faults and time.
        int packed = OLD_RECORD_BASE - value;
        int f = packed / 10000;
        int hundredths = packed % 10000;
        text.append(f == 0 ? "Clear " : "");

        if(f > 0)
        {
            text.append(sb::to_text(f));
            text.append("f ");
        }

        text.append(sb::to_text(hundredths / 100));
        text.append(".");
        text.append(sb::to_text((hundredths / 10) % 10));
        text.append("s");
        return text;
    }

    // The card: the result, where the faults came from, what this level's ornament needed and whether you got
    // it, the best round. Returns true to ride again.
    bool arena::results()
    {
        int value = faults();
        int tier = _level + 1;
        int had = sb::progress::earned_tier(sb::GAME_HORSE);

        // The record first, then the ornament: award_ornament() saves the tier and then waits on its banner, so a
        // power-off during the banner must not lose the record (decision 0020: fewest faults, slots 18-20).
        int slot = sb::record_slot::HORSE_FIRST + _level;
        bool record = sb::submit_extra(slot, record_value(value), sb::player_character());
        int earned = sb::award_ornament(sb::GAME_HORSE, _level, value);

        if(earned == 0)
        {
            sb::play_jingle(record || value == 0 ? bn::music_items::jingle_record : bn::music_items::jingle_over);
        }

        // Everything fits in the box (rows 0..13), so the menu below (rows 14..19) doesn't cover it.
        sb::panel(3, 0, 24, 14);
        sb::label title, left[3], right[3], goal, status, best, record_label;
        constexpr int LEFT_X = -88, RIGHT_X = 88, ROW0 = -56, STEP = 12;

        bn::string<40> text(LEVEL_NAMES[_level]);
        text.append(": ");

        if(value == 0)
        {
            text.append("Clear round!");
        }
        else
        {
            text.append(sb::to_text(value));
            text.append(" faults");
        }

        title.set(0, -71, text, value == 0 ? sb::text_color::BLUE : sb::text_color::RED, sb::align::CENTER);

        auto row = [&](int i, const bn::string_view& what, int amount) {
            left[i].set(LEFT_X, ROW0 + i * STEP, what, sb::text_color::DARK);
            bn::string<12> number(sb::to_text(amount));
            right[i].set(RIGHT_X, ROW0 + i * STEP, number, amount == 0 ? sb::text_color::DARK : sb::text_color::RED,
                         sb::align::RIGHT);
        };

        auto cause = [](const char* what, int count) {
            bn::string<40> line(what);
            line.append(" x");
            line.append(sb::to_text(count));
            return line;
        };

        row(0, cause("Knockdowns", _knockdowns), _knockdowns * FAULTS);
        row(1, cause("Water", _splashes), _splashes * FAULTS);

        bn::string<40> clean("Clear fences: ");
        clean.append(sb::to_text(count_clean()));
        clean.append(" of ");
        clean.append(sb::to_text(_fence_count));
        left[2].set(LEFT_X, ROW0 + 2 * STEP, clean, sb::text_color::DARK);

        // What this level's ornament needed, and how it went.
        bn::string<48> needed(sb::progress::tier_name(tier));
        needed.append(": ");
        needed.append(sb::progress::goal_text(sb::GAME_HORSE, tier));
        goal.set(0, ROW0 + 3 * STEP + 4, needed, sb::text_color::RED, sb::align::CENTER);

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

            for(int f = value - 1; f >= 0 && line < 0; --f)
            {
                if(sb::progress::tier_for_result(sb::GAME_HORSE, _level, f) >= tier)
                {
                    line = f;
                }
            }

            how.append("Not yet");

            if(line >= 0)
            {
                int off = (value - line + FAULTS - 1) / FAULTS;
                how.append(": ");
                how.append(sb::to_text(off));
                how.append(off == 1 ? " knockdown too many" : " knockdowns too many");
            }

            how_color = sb::text_color::RED;
        }

        status.set(0, ROW0 + 4 * STEP + 4, how, how_color, sb::align::CENTER);

        {
            bn::string<40> best_line("Best: ");
            int best_value = sb::extra_score(slot);

            if(best_value > 0)
            {
                best_line.append(record_value_text(best_value));
                best_line.append("  ");
                best_line.append(sb::extra_name(slot));
            }
            else
            {
                best_line.append("---");
            }

            best.set(0, ROW0 + 5 * STEP + 4, best_line, sb::text_color::DARK, sb::align::CENTER);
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
