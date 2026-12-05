// Show Jumping's main mode: a round in the show jumping arena (see horse_arena.h and decision 0025).
//
// Adam's stage 4 note: "There are fences, you jump over them, and you have to jump higher over the higher ones."
// So there are two kinds of fence, small and tall, both with striped poles in cups on white wing standards
// (graphics/horse/horse_fences, drawn by tools/art/make_horse.py):
//   * small fence   low poles, red or blue. Tap A.
//   * tall fence    tall poles, blue or red, or the painted brick wall (the tallest). Hold A.
// A jump that's too small (or too early, or too late) knocks a pole down: the pole falls and "Knocked" counts it.
// A jump that's too big is always fine. No fence numbers, no doubles, no refusals, no time, no faults.
//
// The horse gallops on its own. Easy, Medium and Hard differ by speed and by how many tall fences there are. Easy is
// the only course with helpers (the "Small fence: tap A" line and the takeoff pin), as Adam asked after his
// checkpoint playtest.
//
// Test builds: USERFLAGS=-DHORSE_AUTOPILOT=1 (strong), 2 (average) or 3 (weak) ride by themselves: the result line
// ("Show jumping round: ...") is logged at the end of each round. Add -DHORSE_AUTOPILOT_LOOP and it rides round
// after round, Easy, Medium, Hard, Easy ... with no results card (and no records or ornaments), for knock counts.
// Add -DHORSE_AUTOPILOT_HOLD=<frames> and it holds A that long at every fence (20: "always hold A"), with the same
// takeoff timing as its skill.
// The dev ROM logs every judging event: "EV horse knock|pass <fence> ...".
#include "horse_arena.h"

#include "bn_assert.h"
#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_string_view.h"

#include "bn_music_items.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_horse_fences.h"
#include "bn_sprite_items_horse_finish.h"
#include "bn_sprite_items_horse_strip.h"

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
            F_SMALL_RED, F_SMALL_BLUE, F_TALL_BLUE, F_TALL_RED, F_WALL, F_COUNT
        };

        // horse_fences elements (tools/art/make_horse.py: FENCE_ELEMENTS, in the same order as `kind`), 3 frames
        // each: standing, falling, down.
        constexpr int FENCE_Y = GROUND_Y - 23;      // the 32x64 fence frames: the ground under the middle on row 55
        constexpr int FALL_FRAMES = 10;             // a knocked pole shows its falling frame this long

        struct fence_type
        {
            bool tall;                  // the hint line (Easy): "Tall fence: hold A" or "Small fence: tap A"
            short half;                 // the top pole: half width ...
            short height;               // ... and height (px above the ground)
            int hold;                   // how long to hold A (frames): the takeoff pin and the bots use it
        };

        constexpr int TAP = 3;
        constexpr int HOLD = HOLD_MAX;

        constexpr fence_type TYPES[F_COUNT] = {
            { false, 6, 15, TAP }, { false, 6, 15, TAP },       // small: red, blue
            { true, 6, 25, HOLD }, { true, 6, 25, HOLD },       // tall: blue, red
            { true, 9, 29, HOLD },                              // the wall (tallest and a little wider)
        };

        // ---- The courses
        struct course_fence
        {
            short gap;          // px from the previous fence's middle (the first: from the start)
            char kind;
        };

        constexpr char S1 = F_SMALL_RED, S2 = F_SMALL_BLUE, T1 = F_TALL_BLUE, T2 = F_TALL_RED, W = F_WALL;

        // Easy: 8 fences, 2 tall, roomy.
        constexpr course_fence EASY_COURSE[] = {
            { 320, S1 }, { 300, S2 }, { 300, T1 }, { 300, S1 }, { 300, S2 }, { 300, T2 }, { 300, S1 }, { 300, S2 },
        };

        // Medium: 10 fences, 4 tall (two of them walls), a little closer and faster.
        constexpr course_fence MEDIUM_COURSE[] = {
            { 320, S1 }, { 270, T1 }, { 270, S2 }, { 270, S1 }, { 280, W }, { 270, S2 }, { 270, T2 }, { 270, S1 },
            { 280, W }, { 270, S2 },
        };

        // Hard: 12 fences, 8 tall (four of them walls), closer and faster again.
        constexpr course_fence HARD_COURSE[] = {
            { 320, T1 }, { 250, S1 }, { 260, W }, { 250, T2 }, { 250, S2 }, { 260, W }, { 250, T1 }, { 260, W },
            { 250, S1 }, { 250, T2 }, { 260, W }, { 250, S2 },
        };

        struct course_def
        {
            const course_fence* fences;
            int count;
            bn::fixed pace;             // the gallop: each course a little faster
        };

        constexpr course_def COURSES[3] = {
            { EASY_COURSE, 8, 2.3 }, { MEDIUM_COURSE, 10, 2.5 }, { HARD_COURSE, 12, 2.7 },
        };

        constexpr const char* LEVEL_NAMES[] = { "Easy", "Medium", "Hard" };

        constexpr int FINISH_AFTER_PX = 280;        // from the last fence to the finish line
        constexpr int FINISH_POLE_DX = 13;          // the finish post is near the left edge of its sprite
        constexpr int FINISH_COAST_FRAMES = 90;

        // The record (record_slot::HORSE_FIRST + level, decision 0025): fewest poles knocked, as
        // BASE - knocked * 10000. Older versions saved faults: stage 3 as 2000000 - faults * 10000 (4 faults a pole
        // or a foot in the water), the speed version as 1000000 - (faults * 10000 + hundredths). Both are always
        // lower, so the first new round on a level replaces them; until then they show as poles knocked.
        constexpr int RECORD_BASE = 3000000;
        constexpr int STAGE3_BASE = 2000000;
        constexpr int SPEED_BASE = 1000000;
        constexpr int MAX_KNOCKED = 99;

        int record_value(int knocked)
        {
            return RECORD_BASE - bn::min(knocked, MAX_KNOCKED) * 10000;
        }

        // A short name for the dev log (unused in the gift ROM): the fence's place in the course (1, 2 ...) and its kind.
        [[maybe_unused]] bn::string<12> fence_name(int index, int k)
        {
            bn::string<12> text(sb::to_text(index + 1));
            text.append(k == F_WALL ? "-wall" : TYPES[k].tall ? "-tall" : "-small");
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
        _knocked = 0;
        _shown_knocked = -1;
        _shown_hint = -1;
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

        for(int i = 0; i < c.count; ++i)
        {
            x += c.fences[i].gap;
            _fences.push_back(fence());
            _fences.back().x = x;
            _fences.back().kind = c.fences[i].kind;
        }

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

    // The fence in its state: the knocked pole falling (for FALL_FRAMES), then down.
    void arena::set_frame(fence& f)
    {
        if(f.sprite)
        {
            int state = f.knocked ? (f.falling > 0 ? 1 : 2) : 0;
            f.sprite->set_tiles(bn::sprite_items::horse_fences.tiles_item(), f.kind * 3 + state);
        }
    }

    void arena::set_hud_visible(bool visible)
    {
        _hud_visible = visible;
        _ride.set_hud_visible(visible);
        _knocked_label.set_visible(visible);
        _hint_label.set_visible(visible);
        _banner.set_visible(visible);
    }

    void arena::set_scene_visible(bool visible)
    {
        _scene_hidden = ! visible;
        draw();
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
        _knocked_label.clear();
        _shown_knocked = -1;
        _shown_hint = -1;

        if(quit)
        {
            return false;
        }

        BN_LOG("Show jumping round: ", LEVEL_NAMES[_level], " knocked ", _knocked, " of ", _fences.size(),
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
                    set_frame(f);
                }
            }
        }

        _banner.update();
        update_hud();
        draw();
        return _finished && _coast <= 0;
    }

    // ------------------------------------------------------------------------------------------- judging
    // Hooves below the top pole while over it knock it down (once per fence). On the ground the horse runs straight
    // into it: that knocks it too.
    void arena::judge()
    {
        if(_next >= _fences.size())
        {
            return;
        }

        fence& f = _fences[_next];
        const fence_type& type = TYPES[f.kind];
        int pl = f.x - type.half;
        int pr = f.x + type.half;

        if(! f.knocked && pl < _ride.front() && pr > _ride.back() && _ride.height() < type.height - HIT_TOLERANCE)
        {
            knock(f);
        }

        if(_ride.back() > pr)
        {
            pass(f);
        }
    }

    void arena::knock(fence& f)
    {
        f.knocked = true;
        f.falling = FALL_FRAMES;
        set_frame(f);
        ++_knocked;

        SB_EV("horse knock ", fence_name(&f - _fences.begin(), f.kind), " at ", _ride.frames());
        _ride.add_puff(f.x);
        _ride.knocked();
        sb::sfx(bn::sound_items::sfx_hurt);
        _banner.show("Pole down!", sb::text_color::RED);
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
        SB_EV("horse pass ", fence_name(&f - _fences.begin(), f.kind), f.knocked ? " down" : " up", " at ",
              _ride.frames());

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

        if(_knocked == 0)
        {
            _banner.show("Perfect! Nothing knocked!", sb::text_color::BLUE, FINISH_COAST_FRAMES);
            sb::sfx(bn::sound_items::sfx_record);
        }
        else
        {
            bn::string<24> text("Finished! Knocked: ");
            text.append(sb::to_text(_knocked));
            _banner.show(text, sb::text_color::DARK, FINISH_COAST_FRAMES);
            sb::sfx(bn::sound_items::sfx_go);
        }
    }

    // ------------------------------------------------------------------------------------------- autopilot
    // Where to take off for the fence's own hold (the pin on Easy): the top of the jump over its middle.
    int arena::takeoff_for(const fence& f) const
    {
        return f.x - jump_path(TYPES[f.kind].hold, _ride.pace()).to_apex;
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
        int skill = HORSE_AUTOPILOT;

        if(_auto_for != _next)
        {
            _auto_for = _next;
            int timing = skill <= 1 ? 2 : skill == 2 ? 4 : 6;
            int hold = skill <= 1 ? 2 : skill == 2 ? 4 : 5;
            int bias = skill >= 3 ? -3 : 0;
            int misread = skill <= 1 ? 0 : skill == 2 ? 10 : 30;     // % of fences read wrong: another one's hold
            int base = sb::rand_range(0, 99) < misread ? TYPES[sb::rand_range(0, F_COUNT - 1)].hold :
                                                          TYPES[f.kind].hold;
            _auto_hold = bn::clamp(base + bias + sb::rand_range(-hold, hold), 2, HOLD_MAX + 4);
#ifdef HORSE_AUTOPILOT_HOLD
            _auto_hold = HORSE_AUTOPILOT_HOLD;      // one hold for every fence (e.g. 20: "always hold A")
#endif
            _auto_dx = (_ride.pace() * sb::rand_range(-timing, timing)).integer();
        }

        // Its own takeoff spot for the hold it's going to use.
        int takeoff = f.x - jump_path(_auto_hold, _ride.pace()).to_apex + _auto_dx;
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
        if(_knocked != _shown_knocked)
        {
            _shown_knocked = _knocked;
            bn::string<24> text("Knocked: ");
            text.append(sb::to_text(_knocked));
            _knocked_label.set(-114, -71, text, _knocked ? sb::text_color::RED : sb::text_color::WHITE);
            _knocked_label.set_visible(_hud_visible);
        }

        // Easy only: how to jump the next fence.
        if(! helpers())
        {
            return;
        }

        int hint = _finished || _next >= _fences.size() ? -1 : TYPES[_fences[_next].kind].tall ? 1 : 0;

        if(hint != _shown_hint)
        {
            _shown_hint = hint;
            const char* text = hint < 0 ? "To the finish!" : hint ? "Tall fence: hold A" : "Small fence: tap A";
            _hint_label.set(0, -58, text, sb::text_color::YELLOW, sb::align::CENTER);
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
            // A fence's sprite is only made while it's near the screen (the controls pages and the ornament card
            // need room too), in the state it's in.
            int sx = _ride.screen_x(f.x);
            bool near = sx > -200 && sx < 200;

            if(near && ! f.sprite)
            {
                f.sprite = bn::sprite_items::horse_fences.create_sprite(sx, FENCE_Y, f.kind * 3);
                f.sprite->set_bg_priority(1);
                f.sprite->set_z_order(Z_BACK);
                set_frame(f);
            }
            else if(! near && f.sprite)
            {
                f.sprite.reset();
            }

            if(f.sprite)
            {
                f.sprite->set_x(sx);
                f.sprite->set_visible(sx > -160 && sx < 160 && ! _scene_hidden);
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
        int knocked;

        if(value > STAGE3_BASE)
        {
            knocked = (RECORD_BASE - value) / 10000;
        }
        else
        {
            // An older record in faults (4 a pole): the same number of poles, rounded up.
            int faults = value > SPEED_BASE ? (STAGE3_BASE - value) / 10000 : (SPEED_BASE - value) / 10000;
            knocked = (faults + 3) / 4;
        }

        bn::string<16> text(sb::to_text(bn::clamp(knocked, 0, MAX_KNOCKED)));
        text.append(" knocked");
        return text;
    }

    // The card: how many poles came down, what this level's ornament needed and whether you got it, the best
    // round. Returns true to ride again.
    bool arena::results()
    {
        int value = _knocked;
        int tier = _level + 1;
        int had = sb::progress::earned_tier(sb::GAME_HORSE);

        // The record first, then the ornament: award_ornament() saves the tier and then waits on its banner, so a
        // power-off during the banner must not lose the record (decision 0025: fewest knocked, slots 18-20).
        int slot = sb::record_slot::HORSE_FIRST + _level;
        bool record = sb::submit_extra(slot, record_value(value), sb::player_character());
        int earned = sb::award_ornament(sb::GAME_HORSE, _level, value);

        if(earned == 0)
        {
            sb::play_jingle(record || value == 0 ? bn::music_items::jingle_record : bn::music_items::jingle_over);
        }

        // Everything fits in the box (rows 0..13), so the menu below (rows 14..19) doesn't cover it.
        sb::panel(3, 0, 24, 14);
        sb::label title, left[2], right[2], goal, status, best, record_label;
        constexpr int LEFT_X = -88, RIGHT_X = 88, ROW0 = -52, STEP = 12;

        bn::string<40> text(LEVEL_NAMES[_level]);
        text.append(value == 0 ? ": nothing knocked!" : ": finished!");
        title.set(0, -71, text, value == 0 ? sb::text_color::BLUE : sb::text_color::DARK, sb::align::CENTER);

        auto row = [&](int i, const char* what, int amount, bool red) {
            left[i].set(LEFT_X, ROW0 + i * STEP, what, sb::text_color::DARK);
            bn::string<12> number(sb::to_text(amount));
            right[i].set(RIGHT_X, ROW0 + i * STEP, number, red ? sb::text_color::RED : sb::text_color::DARK,
                         sb::align::RIGHT);
        };

        row(0, "Fences", _fences.size(), false);
        row(1, "Poles knocked", value, value > 0);

        // What this level's ornament needed, and how it went.
        bn::string<48> needed(sb::progress::tier_name(tier));
        needed.append(": ");
        needed.append(sb::progress::goal_text(sb::GAME_HORSE, tier));
        goal.set(0, ROW0 + 2 * STEP + 6, needed, sb::text_color::RED, sb::align::CENTER);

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

            for(int k = value - 1; k >= 0 && line < 0; --k)
            {
                if(sb::progress::tier_for_result(sb::GAME_HORSE, _level, k) >= tier)
                {
                    line = k;
                }
            }

            how.append("Not yet");

            if(line >= 0)
            {
                int off = value - line;
                how.append(": ");
                how.append(sb::to_text(off));
                how.append(off == 1 ? " pole too many" : " poles too many");
            }

            how_color = sb::text_color::RED;
        }

        status.set(0, ROW0 + 3 * STEP + 6, how, how_color, sb::align::CENTER);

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

            best.set(0, ROW0 + 4 * STEP + 8, best_line, sb::text_color::DARK, sb::align::CENTER);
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
