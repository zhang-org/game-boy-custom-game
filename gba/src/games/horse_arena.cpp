// Show Jumping's main mode: a round in the show jumping arena (see horse_arena.h and decisions 0025 and 0032).
//
// Adam's stage 4 note: "There are fences, you jump over them, and you have to jump higher over the higher ones."
// So there are two kinds of fence, small and tall, both with striped poles in cups on white wing standards
// (graphics/horse/horse_fences, drawn by tools/art/make_horse.py):
//   * small fence   low poles, red or blue. Tap A.
//   * tall fence    tall poles, blue or red, or the painted brick wall (the tallest). Hold A.
// A jump that's too small (or too early, or too late) knocks a pole down: the pole falls and "Knocked" counts it.
// A jump that's too big is always fine. No fence numbers, no doubles, no refusals, no time, no faults.
// After Preview 4 Adam asked for "a few more simple things" (decision 0032), so a course also has:
//   * garland       hangs over the track: hold B to duck under it.
//   * low ring      a wreath on a ribbon: jump through it with a tap (a hold goes over the top).
//   * high ring     the same, higher: hold A.
// A miss knocks them down too, and "Knocked" counts them the same. The obstacles live in horse_jumps.cpp.
//
// The horse gallops on its own. Easy, Medium and Hard differ by speed and by how many tall fences there are. Easy is
// the only course with helpers (the "Small fence: tap A" line and the takeoff pin), as Adam asked after his
// checkpoint playtest.
//
// Test builds: USERFLAGS=-DSBT_HORSE_BOT=1 (strong), 2 (average) or 3 (weak) ride by themselves: the result line
// ("Show jumping round: ...") is logged at the end of each round. Add -DSBT_HORSE_BOT_LOOP and it rides round
// after round, Easy, Medium, Hard, Easy ... with no results card (and no records or ornaments), for knock counts.
// Add -DSBT_HORSE_BOT_HOLD=<frames> and it holds A that long at every fence (20: "always hold A"), with the same
// takeoff timing as its skill.
// Add -DSBT_HORSE_BOT_DASH=<frames> and it holds B (the duck dash, decision 0043) everywhere except from that many
// frames (give or take its timing) before each takeoff. The round line ends "ground_min <frames>": the shortest time
// on the ground between a landing and the next takeoff. The dev ROM checks every course against min_gap()
// ("CHECK FAIL horse course ...").
// The dev ROM logs every judging event: "EV horse knock|pass <fence> ...".
#include "horse_arena.h"

#include "bn_assert.h"
#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_string_view.h"

#include "bn_music_items.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_horse_finish.h"
#include "bn_sprite_items_horse_strip.h"

#include "sb_audio.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_scores.h"
#include "sb_ui.h"

namespace sb::horse
{
    namespace
    {
        // ---- The courses
        struct course_fence
        {
            short gap;          // px from the previous fence's middle (the first: from the start)
            char kind;
        };

        constexpr char S1 = K_SMALL_RED, S2 = K_SMALL_BLUE, T1 = K_TALL_BLUE, T2 = K_TALL_RED, W = K_WALL;
        constexpr char G = K_GARLAND, RL = K_RING_LOW, RH = K_RING_HIGH;

        // Easy: 10, mostly fences (2 tall), one low ring and one garland, roomy.
        constexpr course_fence EASY_COURSE[] = {
            { 320, S1 }, { 300, S2 }, { 300, T1 }, { 300, S1 }, { 300, RL }, { 300, S2 }, { 300, G }, { 300, T2 },
            { 300, S1 }, { 300, S2 },
        };

        // Medium: 12, 4 tall (two walls), both rings and two garlands, a little closer and faster.
        constexpr course_fence MEDIUM_COURSE[] = {
            { 320, S1 }, { 270, T1 }, { 270, RL }, { 270, S2 }, { 270, G }, { 280, W }, { 270, S1 }, { 270, RH },
            { 270, T2 }, { 270, G }, { 270, S2 }, { 280, W },
        };

        // Hard: 14, mixed: 6 tall (four walls), five rings, two garlands, closer and faster again.
        constexpr course_fence HARD_COURSE[] = {
            { 320, T1 }, { 250, RL }, { 260, W }, { 250, G }, { 250, RH }, { 250, S1 }, { 260, W }, { 250, RH },
            { 250, G }, { 260, W }, { 250, RL }, { 250, T2 }, { 250, RH }, { 260, W },
        };

        struct course_def
        {
            const course_fence* fences;
            int count;
            bn::fixed pace;             // the gallop: each course a little faster
        };

        constexpr course_def COURSES[3] = {
            { EASY_COURSE, 10, 2.3 }, { MEDIUM_COURSE, 12, 2.5 }, { HARD_COURSE, 14, 2.7 },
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
        [[maybe_unused]] bn::string<16> fence_name(int index, int k)
        {
            bn::string<16> text(sb::to_text(index + 1));
            text.append("-");
            text.append(obstacle_info(k).log_name);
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
#ifdef SBT_HORSE_BOT
        _auto_for = -1;
        _auto_held = -1;
        _auto_duck = 0;
        _auto_unduck = 0;
#endif

        // Lay out the whole course (at most MAX_FENCES fences).
        const course_def& c = COURSES[_level];
        BN_ASSERT(c.count <= MAX_FENCES, "horse_arena: too many fences: ", c.count);
        _ride.set_pace(c.pace);
        int x = 0;

        for(int i = 0; i < c.count; ++i)
        {
            x += c.fences[i].gap;
#ifdef SB_DEV
            // Room to react (decision 0043): every course keeps MIN_GROUND_FRAMES between obstacles, duck dash and all.
            if(i > 0)
            {
                int from = c.fences[i - 1].kind, to = c.fences[i].kind;
                int edge = c.fences[i].gap - obstacle_info(from).half - obstacle_info(to).half;
                SB_CHECK(edge >= min_gap(from, to, c.pace), "horse course ", LEVEL_NAMES[_level], " ", i + 1,
                         " gap ", edge, " < ", min_gap(from, to, c.pace));
            }
#endif
            _fences.push_back(obstacle(x, c.fences[i].kind));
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
#ifdef SBT_HORSE_BOT_LOOP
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
               " frames ", _finish_frames, " ground_min ", _ride.min_ground());
#ifdef SBT_HORSE_BOT_LOOP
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
        bool pressed = false, held = false, duck = false;
#ifdef SBT_HORSE_BOT
        autopilot(pressed, held, duck);
#else
        pressed = bn::keypad::a_pressed();
        held = bn::keypad::a_held();
        duck = bn::keypad::b_held();
#endif

        _ride.step(pressed, held, duck);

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

        for(obstacle& f : _fences)
        {
            f.update();
        }

        _banner.update();
        update_hud();
        draw();
        return _finished && _coast <= 0;
    }

    // ------------------------------------------------------------------------------------------- judging
    // Only the next obstacle is judged (horse_jumps.cpp: obstacle::judge()).
    void arena::judge()
    {
        if(_next >= _fences.size())
        {
            return;
        }

        obstacle& f = _fences[_next];

        if(f.judge(_ride))
        {
            knock(f);
        }

        if(f.done())
        {
            pass(f);
        }
    }

    void arena::knock(obstacle& f)
    {
        ++_knocked;

        SB_EV("horse knock ", fence_name(&f - _fences.begin(), f.kind()), f.why() == miss::TOO_HIGH ? " high" :
              f.why() == miss::NO_DUCK ? " noduck" : " low", " at ", _ride.frames());
        _ride.add_puff(f.x());
        _ride.knocked();
        sb::sfx(bn::sound_items::sfx_hurt);
        _banner.show(obstacle::knock_text(f.kind(), f.why()), sb::text_color::RED);
        SB_SHOT("horse_knock");
    }

    // The obstacle is behind you: the next one is up.
    void arena::pass(obstacle& f)
    {
        _next = bn::max(_next, &f - _fences.begin() + 1);
        SB_EV("horse pass ", fence_name(&f - _fences.begin(), f.kind()), f.knocked() ? " down" : " up", " at ",
              _ride.frames());

        if(! f.knocked())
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
    // Where to take off for the obstacle's own hold (the pin on Easy): the top of the jump over its middle. -1 for a
    // garland (nothing to jump).
    int arena::takeoff_for(const obstacle& f) const
    {
        int lead = takeoff_lead(f.kind(), _ride.pace());
        return lead < 0 ? -1 : f.x() - lead;
    }

    void arena::autopilot(bool& pressed, bool& held, bool& duck)
    {
#ifdef SBT_HORSE_BOT
        // Test builds only. SBT_HORSE_BOT = 1 (strong), 2 (average) or 3 (weak): how far off the takeoff
        // (in frames) and the hold (in frames) can be, at random for each obstacle. The average one misreads 10 % of
        // them (it does what another kind wants: another hold, or a duck), the weak one 30 %, and it tends to let go
        // too soon. A garland: it ducks from about 8 frames before it's under it to about 8 frames after, give or take
        // its timing (decision 0032: people hold the duck early).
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

        const obstacle& f = _fences[_next];
        int skill = SBT_HORSE_BOT;
        int timing = skill <= 1 ? 2 : skill == 2 ? 4 : 6;

        if(_auto_for != _next)
        {
            _auto_for = _next;
            int hold = skill <= 1 ? 2 : skill == 2 ? 4 : 5;
            int bias = skill >= 3 ? -3 : 0;
            int misread = skill <= 1 ? 0 : skill == 2 ? 10 : 30;     // % read wrong: another kind's move
            int plan = sb::rand_range(0, 99) < misread ? sb::rand_range(0, K_COUNT - 1) : f.kind();
            int base = obstacle_info(plan).hold;
            _auto_hold = base <= 0 ? 0 : bn::clamp(base + bias + sb::rand_range(-hold, hold), 2, HOLD_MAX + 4);
#ifdef SBT_HORSE_BOT_HOLD
            _auto_hold = SBT_HORSE_BOT_HOLD;      // one hold for every obstacle (e.g. 20: "always hold A")
#endif
            _auto_dx = (_ride.pace() * sb::rand_range(-timing, timing)).integer();
            _auto_duck = (_ride.pace() * (8 + sb::rand_range(-timing, timing))).integer();
            _auto_unduck = (_ride.pace() * (8 + sb::rand_range(-timing, timing))).integer();
#ifdef SBT_HORSE_BOT_DASH
            _auto_dash = sb::rand_range(-timing, timing);
#endif
        }

        int c = _ride.centre();

        if(_auto_hold <= 0)
        {
            // A duck: the rider must be down while within 8 px of the middle (horse_jumps.cpp).
            duck = c >= f.x() - 6 - _auto_duck && c <= f.x() + 10 + _auto_unduck;
#ifdef SBT_HORSE_BOT_DASH
            duck = duck || c < f.x();                   // dashing: down already, all the way to it
#endif
            return;
        }

        // Its own takeoff spot for the hold it's going to use.
        int takeoff = f.x() - jump_path(_auto_hold, _ride.pace()).to_apex + _auto_dx;
        bn::fixed d = _ride.distance();
#ifdef SBT_HORSE_BOT_DASH
        // Dashing (decision 0043): holds B (the duck dash) until SBT_HORSE_BOT_DASH frames before its takeoff,
        // give or take its timing, then lets go to slow down and jump.
        duck = takeoff - d > _ride.speed() * bn::max(1, SBT_HORSE_BOT_DASH + _auto_dash);
#endif

        if(d < takeoff && d + _ride.speed() >= takeoff)
        {
            pressed = true;
            held = true;
            _auto_held = 0;
        }
#else
        (void) pressed;
        (void) held;
        (void) duck;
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

        int hint = _finished || _next >= _fences.size() ? -1 : _fences[_next].kind();

        if(hint != _shown_hint)
        {
            _shown_hint = hint;
            const char* text = hint < 0 ? "To the finish!" : obstacle_info(hint).hint;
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

        for(obstacle& f : _fences)
        {
            // Its sprites are only made while it's near the screen (the controls pages and the ornament card need
            // room too), in the state it's in.
            f.draw(_ride, _scene_hidden);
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
        sb::show_top5_place();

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

        row(0, "Obstacles", _fences.size(), false);
        row(1, "Knocked", value, value > 0);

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
                how.append(off == 1 ? " knock too many" : " knocks too many");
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
