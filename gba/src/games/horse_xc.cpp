// Show Jumping's Endless mode: a cross-country ride that never ends (see horse_xc.h and decision 0025).
//
// The same mechanic as the arena, over country fences:
//   * log              a fallen trunk on two stakes: a small fence, tap A. Clip it and it rolls off its stakes.
//   * post and rails   a tall fence: hold A.
//   * stone wall       a tall fence: hold A.
// A jump that's too small (or too early, or too late) knocks the fence; a jump that's too big is always fine. The
// horse gallops on its own, a little faster every stage. Knock 3 and you're out.
// Score: 1 for each fence jumped without a knock, times the bonus for jumps in a row (x2 from 5 in a row, x3 from
// 10, up to x5 from 20). The record is record_slot::HORSE_ENDLESS (docs/decisions/0017-record-slots.md).
//
// Harder over time: every 8 fences is a new stage. The horse gallops faster, fences come closer together, more of
// them are tall, and from stage 4 two sometimes come one stride apart. There are no hints and no takeoff marker at
// any stage: out in the country you read each fence yourself (Adam's playtest of the checkpoint; the arena's Easy
// course is where the helpers are).
//
// Test builds: USERFLAGS=-DHORSE_AUTOPILOT (= 1, strong), =2 (average) or =3 (weak) ride by themselves; the result
// line ("Show jumping endless: ...") is logged at the end. -DHORSE_AUTOPILOT_LOOP rides again and again with no
// result box. USERFLAGS=-DHORSE_XC_ONLY=<kind> makes every fence one kind (see pick_kind()), to look at one.
#include "horse_xc.h"

#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_string_view.h"

#include "bn_music_items.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_horse_course.h"
#include "bn_sprite_items_horse_notes.h"
#include "bn_sprite_items_horse_obstacles.h"
#include "bn_sprite_items_horse_xc.h"

#include "sb_audio.h"
#include "sb_core.h"
#include "sb_games.h"
#include "sb_save.h"
#include "sb_ui.h"

namespace sb::horse
{
    namespace
    {
        enum kind
        {
            K_LOG, K_RAILS, K_WALL, K_COUNT
        };

        struct kind_info
        {
            int half;                               // half width
            int height;                             // its top (px above the ground)
            int hold;                               // how long the autopilot holds A (frames)
            const bn::sprite_item& item;
            int frame;                              // standing (the next frame: knocked)
        };

        // log (small), post and rails (tall), stone wall (tall)
        const kind_info KINDS[K_COUNT] = {
            { 11, 14, 3, bn::sprite_items::horse_xc, 0 },
            { 6, 23, HOLD_MAX, bn::sprite_items::horse_obstacles, 1 },
            { 9, 26, HOLD_MAX, bn::sprite_items::horse_course, 0 },
        };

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

        // How often each kind comes up per stage (log, rails, wall): more tall fences as you go.
        constexpr unsigned char WEIGHTS[STAGE_COUNT][K_COUNT] = {
            { 75, 25, 0 },
            { 60, 30, 10 },
            { 50, 30, 20 },
            { 45, 30, 25 },
            { 40, 30, 30 },
            { 35, 35, 30 },
            { 35, 35, 30 },
        };

        constexpr int FENCE_Y = GROUND_Y - 15;      // 32 px tall fence sprites stand on the ground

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
               _best_streak, ", stage ", stage() + 1, ", knocked ", _knocked, ", frames ", _ride.frames());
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
        bool pressed = false, held = false;
#ifdef HORSE_AUTOPILOT
        autopilot(pressed, held);
#else
        pressed = bn::keypad::a_pressed();
        held = bn::keypad::a_held();
#endif

        _ride.step(pressed, held);

        if(_ride.centre() > SHIFT_AT)
        {
            _ride.shift_world(SHIFT_BY);
            _cursor -= SHIFT_BY;

            for(obstacle& o : _obstacles)
            {
                o.x -= SHIFT_BY;
            }
        }

        if(_ending == 0)
        {
            judge();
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
        // Test builds only (USERFLAGS=-DHORSE_XC_ONLY=2): every fence is this kind (0 log, 1 post and rails,
        // 2 stone wall).
        (void) pair;
        return HORSE_XC_ONLY;
#endif
        (void) pair;
        const unsigned char* weights = WEIGHTS[stage()];
        int total = 0;

        for(int k = 0; k < K_COUNT; ++k)
        {
            total += weights[k];
        }

        int r = sb::rand_range(0, total - 1);

        for(int k = 0; k < K_COUNT; ++k)
        {
            if(r < weights[k])
            {
                return k;
            }

            r -= weights[k];
        }

        return K_LOG;
    }

    void endless::spawn_ahead()
    {
        // Drop the fences far behind.
        while(! _obstacles.empty())
        {
            const obstacle& o = _obstacles.front();
            int right = o.x + KINDS[o.kind].half;

            if(! o.done || _ride.screen_x(right) > -160)
            {
                break;
            }

            _obstacles.erase(_obstacles.begin());
        }

        while(_cursor < _ride.centre() + SPAWN_AHEAD && ! _obstacles.full())
        {
            int s = stage();
            bool pair = _last_kind >= 0 && sb::rand_range(0, 99) < PAIR_CHANCE[s];
            int gap = _last_kind < 0 ? FIRST_GAP :
                      pair ? sb::rand_range(PAIR_GAP_MIN, PAIR_GAP_MAX) : sb::rand_range(GAP_MIN[s], GAP_MAX[s]);
            spawn(pick_kind(pair), gap);
        }
    }

    void endless::spawn(int k, int gap)
    {
        const kind_info& info = KINDS[k];
        int x = _cursor + gap + info.half;
        bn::sprite_ptr sprite = info.item.create_sprite(_ride.screen_x(x), FENCE_Y, info.frame);
        sprite.set_bg_priority(1);
        sprite.set_z_order(Z_BACK);
        _obstacles.push_back({ x, k, bn::move(sprite) });
        _cursor = x + info.half;
        _last_kind = k;
    }

    int endless::next_index() const
    {
        for(int i = 0; i < _obstacles.size(); ++i)
        {
            if(! _obstacles[i].done)
            {
                return i;
            }
        }

        return -1;
    }

    endless::obstacle* endless::next_obstacle()
    {
        int i = next_index();
        return i >= 0 ? &_obstacles[i] : nullptr;
    }

    // ------------------------------------------------------------------------- judging
    // Hooves below the top while over it knock it down (once). Galloping into it on the ground does too.
    void endless::judge()
    {
        obstacle* o = next_obstacle();

        if(! o)
        {
            return;
        }

        const kind_info& info = KINDS[o->kind];
        int pl = o->x - info.half;
        int pr = o->x + info.half;

        if(! o->knocked && pl < _ride.front() && pr > _ride.back() && _ride.height() < info.height - HIT_TOLERANCE)
        {
            knock(*o);
        }

        if(_ride.back() > pr)
        {
            pass(*o);
        }
    }

    void endless::knock(obstacle& o)
    {
        const kind_info& info = KINDS[o.kind];
        o.knocked = true;
        o.sprite.set_tiles(info.item.tiles_item(), info.frame + (o.kind == K_RAILS ? 2 : 1));
        _ride.add_puff(o.x);
        _ride.knocked();
        sb::sfx(bn::sound_items::sfx_hurt);
        _streak = 0;

        if(_knocked < KNOCKS_OUT)
        {
            _shoes[_knocked].set_tiles(bn::sprite_items::horse_notes.tiles_item(), 1);
            ++_knocked;
        }

        _banner.show(o.kind == K_LOG ? "Knocked! The log rolled" : "Knocked it!", sb::text_color::RED);

        if(_knocked >= KNOCKS_OUT && _ending == 0)
        {
            // judge() stops now, so this fence would never be passed: count it here, so the card's "Fences N"
            // includes the one that knocked you out.
            o.done = true;
            ++_passed;
            _ending = ENDING_FRAMES;
            _ride.stop();
        }
    }

    // The fence is behind you: the next one is up.
    void endless::pass(obstacle& o)
    {
        if(o.done)
        {
            return;
        }

        o.done = true;
        ++_passed;

        if(! o.knocked)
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
    void endless::autopilot(bool& pressed, bool& held)
    {
#ifdef HORSE_AUTOPILOT
        // Test builds only. HORSE_AUTOPILOT = 1 (strong), 2 (average) or 3 (weak): how far off the takeoff and
        // the hold can be (in frames), as in the arena (horse_arena.cpp).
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

        if(_auto_for != i + _passed * 16)
        {
            _auto_for = i + _passed * 16;
            int skill = HORSE_AUTOPILOT;
            int timing = skill <= 1 ? 2 : skill == 2 ? 4 : 6;
            int hold = skill <= 1 ? 2 : skill == 2 ? 4 : 5;
            int bias = skill >= 3 ? -3 : 0;
            int misread = skill <= 1 ? 0 : skill == 2 ? 10 : 30;     // % read wrong (as in the arena)
            int base = sb::rand_range(0, 99) < misread ? KINDS[sb::rand_range(0, K_COUNT - 1)].hold : KINDS[o.kind].hold;
            _auto_hold = bn::clamp(base + bias + sb::rand_range(-hold, hold), 2, HOLD_MAX + 4);
            _auto_dx = (_ride.pace() * sb::rand_range(-timing, timing)).integer();
        }

        // The top of the jump over the middle.
        int takeoff = o.x - jump_path(_auto_hold, _ride.pace()).to_apex + _auto_dx;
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
            int x = _ride.screen_x(o.x);
            o.sprite.set_x(x);
            o.sprite.set_visible(x > -160 && x < 160 && ! _scene_hidden);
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

        bn::string<40> jumps("Fences ");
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
