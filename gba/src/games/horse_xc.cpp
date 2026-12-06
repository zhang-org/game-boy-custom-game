// Show Jumping's Endless mode: a cross-country ride that never ends (see horse_xc.h and decisions 0025 and 0032).
//
// The same obstacles as the arena (horse_jumps.cpp), so Cross-country asks nothing Easy, Medium and Hard didn't
// teach (Adam after Preview 4: "the endless should have the same obstacles as the easy medium hard"):
//   * small fence      tap A.               * garland      hold B to duck under it.
//   * tall fence, wall hold A.               * low ring     jump through it: tap A.
//                                            * high ring    jump through it: hold A.
// A jump that's too small (or too early, or too late) knocks a fence; a jump that's too big is fine over a fence but
// misses a ring. The horse gallops on its own, a little faster every stage. Knock 3 and you're out.
// Score: 1 for each fence jumped without a knock, times the bonus for jumps in a row (x2 from 5 in a row, x3 from
// 10, up to x5 from 20). The record is record_slot::HORSE_ENDLESS (docs/decisions/0017-record-slots.md).
//
// Harder over time: every 8 obstacles is a new stage. The horse gallops faster, they come closer together, more of
// them are tall fences, walls, high rings and garlands, and from stage 4 two sometimes come one stride apart. There are no hints and no takeoff marker at
// any stage: out in the country you read each fence yourself (Adam's playtest of the checkpoint; the arena's Easy
// course is where the helpers are).
// But never closer than min_gap() (decision 0043): at least MIN_GROUND_FRAMES on the ground between a landing and
// the next takeoff, at the speed it's going (duck dash included), so it gets faster but never impossible.
//
// Test builds: USERFLAGS=-DHORSE_AUTOPILOT (= 1, strong), =2 (average) or =3 (weak) ride by themselves; the result
// line ("Show jumping endless: ...") is logged at the end. -DHORSE_AUTOPILOT_LOOP rides again and again with no
// result box. USERFLAGS=-DHORSE_XC_ONLY=<kind> makes every fence one kind (see pick_kind()), to look at one.
// -DHORSE_AUTOPILOT_DASH=<frames> dashes (holds B) between obstacles, as in the arena (horse_arena.cpp). The result
// line ends "ground_min <frames>".
#include "horse_xc.h"

#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_string_view.h"

#include "bn_music_items.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_horse_notes.h"

#include "sb_audio.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_save.h"
#include "sb_ui.h"

namespace sb::horse
{
    namespace
    {
        constexpr int KNOCKS_OUT = 3;
        constexpr int STAGE_EVERY = 8;              // obstacles per stage
        constexpr int STAGE_COUNT = 7;              // the last one goes on for ever
        constexpr bn::fixed PACE[STAGE_COUNT] = { 2.3, 2.4, 2.5, 2.6, 2.7, 2.8, 2.9 };     // the gallop per stage
        constexpr int STREAK_STEP = 5;              // every 5 in a row: one more point per jump
        constexpr int MAX_MULTIPLIER = 5;
        constexpr int FIRST_GAP = 300;
        constexpr int PAIR_GAP_MIN = 120;           // two fences one stride apart (edge to edge)
        constexpr int PAIR_GAP_MAX = 140;
        constexpr int SPAWN_AHEAD = 400;            // lay fences out this far in front of the horse
        constexpr int ENDING_FRAMES = 150;          // out: slow down, then the result box
        constexpr int OUT_BANNER_AT = 80;
        constexpr int SHIFT_AT = 10 * ride::WORLD_SHIFT_STEP;     // past this, move the world back ...
        constexpr int SHIFT_BY = 8 * ride::WORLD_SHIFT_STEP;      // ... by this much (see ride::shift_world)

        // Edge-to-edge gaps per stage.
        constexpr short GAP_MIN[STAGE_COUNT] = { 260, 230, 210, 190, 160, 140, 120 };
        constexpr short GAP_MAX[STAGE_COUNT] = { 330, 300, 270, 250, 220, 200, 180 };

        // Chance (%) that the next fence comes one stride after the last one, per stage.
        constexpr unsigned char PAIR_CHANCE[STAGE_COUNT] = { 0, 0, 0, 20, 30, 40, 45 };

        // How often each kind of obstacle comes up per stage: more tall fences, walls, high rings and garlands as
        // you go (decision 0032). A small or tall fence is red or blue at random.
        enum pick
        {
            P_SMALL, P_TALL, P_WALL, P_GARLAND, P_RING_LOW, P_RING_HIGH, P_COUNT
        };

        constexpr unsigned char WEIGHTS[STAGE_COUNT][P_COUNT] = {
            { 55, 20, 0, 10, 15, 0 },
            { 40, 20, 5, 10, 15, 10 },
            { 30, 20, 10, 12, 13, 15 },
            { 25, 20, 15, 12, 12, 16 },
            { 20, 20, 20, 12, 12, 16 },
            { 20, 18, 22, 12, 12, 16 },
            { 20, 18, 22, 12, 12, 16 },
        };

        int multiplier(int streak)
        {
            return bn::min(1 + streak / STREAK_STEP, MAX_MULTIPLIER);
        }
    }

    endless::endless()
    {
        for(int i = 0; i < KNOCKS_OUT; ++i)
        {
            bn::sprite_ptr shoe = bn::sprite_items::horse_notes.create_sprite(80 + i * 16, -70, 0);
            shoe.set_bg_priority(0);
            shoe.set_z_order(Z_HORSE);
            shoe.set_visible(false);
            _shoes.push_back(shoe);
        }

        reset();
    }

    void endless::reset()
    {
        _ride.reset();
        _obstacles.clear();
        _cursor = 0;
        _last_kind = -1;
        _passed = 0;
        _clear = 0;
        _score = 0;
        _streak = 0;
        _best_streak = 0;
        _knocked = 0;
        _ending = 0;
        _banner.clear();
        _shown_score = -1;
        _shown_streak = -1;
        _shown_run = -1;
        _shown_stage = 0;
        _ride.set_pace(PACE[0]);
#ifdef HORSE_AUTOPILOT
        _auto_for = -1;
        _auto_held = -1;
        _auto_duck = 0;
        _auto_unduck = 0;
#endif

        for(bn::sprite_ptr& shoe : _shoes)
        {
            shoe.set_tiles(bn::sprite_items::horse_notes.tiles_item(), 0);
        }

        spawn_ahead();
        update_hud();
        draw();
        set_hud_visible(false);         // shown when the countdown starts (not over the intro and menus)
    }

    void endless::set_hud_visible(bool visible)
    {
        _hud_visible = visible;
        _ride.set_hud_visible(visible);
        _score_label.set_visible(visible);
        _streak_label.set_visible(visible);
        _banner.set_visible(visible);

        for(bn::sprite_ptr& shoe : _shoes)
        {
            shoe.set_visible(visible);
        }
    }

    void endless::set_scene_visible(bool visible)
    {
        _scene_hidden = ! visible;
        draw();
    }

    int endless::stage() const
    {
        return bn::min(_passed / STAGE_EVERY, STAGE_COUNT - 1);
    }

    // ------------------------------------------------------------------------- playing
    bool endless::play()
    {
#ifdef HORSE_AUTOPILOT_LOOP
        // Test builds: ride after ride, no result box.
        for(int run = 1; ; ++run)
        {
#endif
        reset();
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

        if(quit)
        {
            return false;
        }

        BN_LOG("Show jumping endless: score ", _score, ", up ", _clear, " of ", _passed, ", best in a row ",
               _best_streak, ", stage ", stage() + 1, ", knocked ", _knocked, ", frames ", _ride.frames(),
               ", ground_min ", _ride.min_ground());
#ifdef HORSE_AUTOPILOT_LOOP
        BN_LOG("horse loop run ", run);
        }
#else
        return results();
#endif
    }

    // 3, 2, 1, GO!
    void endless::countdown()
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

    bool endless::step()
    {
        bool pressed = false, held = false, duck = false;
#ifdef HORSE_AUTOPILOT
        autopilot(pressed, held, duck);
#else
        pressed = bn::keypad::a_pressed();
        held = bn::keypad::a_held();
        duck = bn::keypad::b_held();
#endif

        _ride.step(pressed, held, duck);

        if(_ride.centre() > SHIFT_AT)
        {
            _ride.shift_world(SHIFT_BY);
            _cursor -= SHIFT_BY;

            for(obstacle& o : _obstacles)
            {
                o.shift(SHIFT_BY);
            }
        }

        if(_ending == 0)
        {
            judge();
        }

        for(obstacle& o : _obstacles)
        {
            o.update();
        }

        spawn_ahead();
        _banner.update();
        bool over = false;

        if(_ending > 0)
        {
            --_ending;

            if(_ending == OUT_BANNER_AT)
            {
                _banner.show("Knocked 3: you're out!", sb::text_color::RED, OUT_BANNER_AT + 1);
            }

            over = _ending == 0;
        }

        update_hud();
        draw();
        return over;
    }

    // ------------------------------------------------------------------------- the course
    int endless::pick_kind(bool pair) const
    {
#ifdef HORSE_XC_ONLY
        // Test builds only (USERFLAGS=-DHORSE_XC_ONLY=5): every obstacle is this kind (horse_jumps.h: 0 small red,
        // 1 small blue, 2 tall blue, 3 tall red, 4 wall, 5 garland, 6 low ring, 7 high ring).
        (void) pair;
        return HORSE_XC_ONLY;
#endif
        (void) pair;
        const unsigned char* weights = WEIGHTS[stage()];
        int total = 0;

        for(int k = 0; k < P_COUNT; ++k)
        {
            total += weights[k];
        }

        int r = sb::rand_range(0, total - 1);
        int p = 0;

        while(p < P_COUNT - 1 && r >= weights[p])
        {
            r -= weights[p];
            ++p;
        }

        bool blue = sb::rand_range(0, 1);

        switch(p)
        {
        case P_SMALL:
            return blue ? K_SMALL_BLUE : K_SMALL_RED;
        case P_TALL:
            return blue ? K_TALL_BLUE : K_TALL_RED;
        case P_WALL:
            return K_WALL;
        case P_GARLAND:
            return K_GARLAND;
        case P_RING_LOW:
            return K_RING_LOW;
        default:
            return K_RING_HIGH;
        }
    }

    void endless::spawn_ahead()
    {
        // Drop the fences far behind.
        while(! _obstacles.empty())
        {
            const obstacle& o = _obstacles.front();

            if(! o.done() || _ride.screen_x(o.right()) > -200)
            {
                break;
            }

            _obstacles.erase(_obstacles.begin());
        }

        while(_cursor < _ride.centre() + SPAWN_AHEAD && ! _obstacles.full())
        {
            int s = stage();
            bool pair = _last_kind >= 0 && sb::rand_range(0, 99) < PAIR_CHANCE[s];
            int k = pick_kind(pair);
            int gap = _last_kind < 0 ? FIRST_GAP :
                      pair ? sb::rand_range(PAIR_GAP_MIN, PAIR_GAP_MAX) : sb::rand_range(GAP_MIN[s], GAP_MAX[s]);

            if(_last_kind >= 0)
            {
                // Never too close for the speed (decision 0043): always MIN_GROUND_FRAMES on the ground between,
                // even with the duck dash, at the next stage's pace too (it may have sped up by the time it's here).
                // A gap that would be tighter becomes the tightest fair one, give or take a little (a pair: less).
                int floor = min_gap(_last_kind, k, PACE[bn::min(s + 1, STAGE_COUNT - 1)]);

                if(gap < floor)
                {
                    gap = floor + sb::rand_range(0, pair ? 8 : 24);
                }
            }

            spawn(k, gap);
        }
    }

    void endless::spawn(int k, int gap)
    {
        int half = obstacle_info(k).half;
        int x = _cursor + gap + half;
        _obstacles.push_back(obstacle(x, k));
        _cursor = x + half;
        _last_kind = k;
    }

    int endless::next_index() const
    {
        for(int i = 0; i < _obstacles.size(); ++i)
        {
            if(! _obstacles[i].done())
            {
                return i;
            }
        }

        return -1;
    }

    obstacle* endless::next_obstacle()
    {
        int i = next_index();
        return i >= 0 ? &_obstacles[i] : nullptr;
    }

    // ------------------------------------------------------------------------- judging
    // Only the next obstacle is judged (horse_jumps.cpp: obstacle::judge()).
    void endless::judge()
    {
        obstacle* o = next_obstacle();

        if(! o)
        {
            return;
        }

        if(o->judge(_ride))
        {
            knock(*o);
        }

        if(o->done() && _ending == 0)
        {
            pass(*o);
        }
    }

    void endless::knock(obstacle& o)
    {
        _ride.add_puff(o.x());
        _ride.knocked();
        sb::sfx(bn::sound_items::sfx_hurt);
        _streak = 0;

        if(_knocked < KNOCKS_OUT)
        {
            _shoes[_knocked].set_tiles(bn::sprite_items::horse_notes.tiles_item(), 1);
            ++_knocked;
        }

        _banner.show(obstacle::knock_text(o.kind(), o.why()), sb::text_color::RED);
        SB_EV("horse xc knock ", obstacle_info(o.kind()).log_name, o.why() == miss::TOO_HIGH ? " high" :
              o.why() == miss::NO_DUCK ? " noduck" : " low", " at ", _ride.frames());
        SB_SHOT("horse_knock");

        if(_knocked >= KNOCKS_OUT && _ending == 0)
        {
            // judge() stops now, so this obstacle would never be passed: count it here, so the card's count includes
            // the one that knocked you out.
            ++_passed;
            _ending = ENDING_FRAMES;
            _ride.stop();
        }
    }

    // The obstacle is behind you (judge() calls this once, the frame it's done): the next one is up.
    void endless::pass(obstacle& o)
    {
        ++_passed;

        if(! o.knocked())
        {
            ++_clear;
            ++_streak;
            _best_streak = bn::max(_best_streak, _streak);
            _score += multiplier(_streak);
            sb::sfx(bn::sound_items::sfx_point);

            if(_streak % STREAK_STEP == 0 && multiplier(_streak) > multiplier(_streak - 1))
            {
                bn::string<32> text(sb::to_text(_streak));
                text.append(" in a row! x");
                text.append(sb::to_text(multiplier(_streak)));
                _banner.show(text, sb::text_color::BLUE);
            }
        }

        if(stage() > _shown_stage)
        {
            _shown_stage = stage();
            _ride.set_pace(PACE[_shown_stage]);
            bn::string<32> text("Stage ");
            text.append(sb::to_text(_shown_stage + 1));
            text.append("!");
            _banner.show(text, sb::text_color::GREEN);
        }
    }

    // ------------------------------------------------------------------------- autopilot
    void endless::autopilot(bool& pressed, bool& held, bool& duck)
    {
#ifdef HORSE_AUTOPILOT
        // Test builds only. HORSE_AUTOPILOT = 1 (strong), 2 (average) or 3 (weak): how far off the takeoff, the hold
        // and the duck can be (in frames), and how often it misreads an obstacle, as in the arena (horse_arena.cpp).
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

        int i = next_index();

        if(i < 0 || _ending > 0)
        {
            return;
        }

        const obstacle& o = _obstacles[i];
        int skill = HORSE_AUTOPILOT;
        int timing = skill <= 1 ? 2 : skill == 2 ? 4 : 6;

        // Keyed on the obstacles passed so far: the next one's index moves when the ones behind are dropped, and
        // planning again then could put its takeoff behind it (it never jumped: decision 0043).
        if(_auto_for != _passed)
        {
            _auto_for = _passed;
            int hold = skill <= 1 ? 2 : skill == 2 ? 4 : 5;
            int bias = skill >= 3 ? -3 : 0;
            int misread = skill <= 1 ? 0 : skill == 2 ? 10 : 30;     // % read wrong (as in the arena)
            int plan = sb::rand_range(0, 99) < misread ? sb::rand_range(0, K_COUNT - 1) : o.kind();
            int base = obstacle_info(plan).hold;
            _auto_hold = base <= 0 ? 0 : bn::clamp(base + bias + sb::rand_range(-hold, hold), 2, HOLD_MAX + 4);
            _auto_dx = (_ride.pace() * sb::rand_range(-timing, timing)).integer();
            _auto_duck = (_ride.pace() * (8 + sb::rand_range(-timing, timing))).integer();
            _auto_unduck = (_ride.pace() * (8 + sb::rand_range(-timing, timing))).integer();
#ifdef HORSE_AUTOPILOT_DASH
            _auto_dash = sb::rand_range(-timing, timing);
#endif
        }

        int c = _ride.centre();

        if(_auto_hold <= 0)
        {
            duck = c >= o.x() - 6 - _auto_duck && c <= o.x() + 10 + _auto_unduck;
#ifdef HORSE_AUTOPILOT_DASH
            duck = duck || c < o.x();                   // dashing: down already, all the way to it
#endif
            return;
        }

        // The top of the jump over the middle.
        int takeoff = o.x() - jump_path(_auto_hold, _ride.pace()).to_apex + _auto_dx;
        bn::fixed d = _ride.distance();
#ifdef HORSE_AUTOPILOT_DASH
        // Dashing (decision 0043): holds B (the duck dash) until HORSE_AUTOPILOT_DASH frames before its takeoff,
        // give or take its timing, then lets go to slow down and jump.
        duck = takeoff - d > _ride.speed() * bn::max(1, HORSE_AUTOPILOT_DASH + _auto_dash);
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

    // ----------------------------------------------------------------------------- HUD
    void endless::update_hud()
    {
        if(_score != _shown_score || multiplier(_streak) != _shown_streak || _streak != _shown_run)
        {
            _shown_score = _score;
            _shown_run = _streak;
            _shown_streak = multiplier(_streak);
            bn::string<24> text("Score ");
            text.append(sb::to_text(_score));

            if(_shown_streak > 1)
            {
                text.append("  x");
                text.append(sb::to_text(_shown_streak));
            }

            _score_label.set(-114, -71, text, sb::text_color::WHITE);
            _score_label.set_visible(_hud_visible);

            if(_streak > 0)
            {
                bn::string<24> streak(sb::to_text(_streak));
                streak.append(" in a row");
                _streak_label.set(114, 72, streak, sb::text_color::WHITE, sb::align::RIGHT);
            }
            else
            {
                _streak_label.clear();
            }

            _streak_label.set_visible(_hud_visible);
        }
    }

    void endless::draw()
    {
        _ride.draw();       // no takeoff marker out here

        for(obstacle& o : _obstacles)
        {
            o.draw(_ride, _scene_hidden);
        }
    }

    // ----------------------------------------------------------------------------- the result box
    bn::string<40> endless::record_text()
    {
        bn::string<40> text;
        int value = sb::extra_score(sb::record_slot::HORSE_ENDLESS);

        if(value > 0)
        {
            text.append(sb::to_text(value));
            text.append("  ");
            text.append(sb::extra_name(sb::record_slot::HORSE_ENDLESS));
        }

        return text;
    }

    bool endless::results()
    {
        // No ornaments in Endless (decision 0008): only the best score.
        bool record = _score > 0 && sb::submit_extra(sb::record_slot::HORSE_ENDLESS, _score, sb::player_character());
        sb::play_jingle(record ? bn::music_items::jingle_record : bn::music_items::jingle_over);

        sb::panel(3, 0, 24, 14);
        sb::label title, line1, line2, heading, best, record_label;

        bn::string<40> text("Score ");
        text.append(sb::to_text(_score));
        title.set(0, -71, text, sb::text_color::BLUE, sb::align::CENTER);

        bn::string<40> jumps("Obstacles ");
        jumps.append(sb::to_text(_passed));
        jumps.append(", knocked ");
        jumps.append(sb::to_text(_knocked));
        line1.set(0, -59, jumps, sb::text_color::DARK, sb::align::CENTER);

        bn::string<40> streak("Most in a row ");
        streak.append(sb::to_text(_best_streak));
        streak.append(", stage ");
        streak.append(sb::to_text(stage() + 1));
        line2.set(0, -48, streak, sb::text_color::DARK, sb::align::CENTER);

        heading.set(0, -23, "{ Best score {", sb::text_color::RED, sb::align::CENTER);
        bn::string<40> best_text = record_text();
        best.set(0, -11, best_text.empty() ? bn::string_view("---") : bn::string_view(best_text),
                 sb::text_color::BLUE, sb::align::CENTER);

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
