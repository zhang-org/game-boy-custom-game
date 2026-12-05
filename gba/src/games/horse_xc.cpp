// Show Jumping's Endless mode: a cross-country ride that never ends (see horse_xc.h and decision 0020).
//
// The obstacles are natural ones, as on a real cross-country course:
//   * log            a fallen trunk, low and a little wide: tap A. Clip it and it rolls off its stakes. Jump it far
//                    too big and the horse lands heavy (a stumble, as in the arena: TOO_BIG in horse_ride.h).
//   * open ditch     a trench across the track: hold A and land past it (in it is a fall).
//   * water          wide: hold A long (landing in it, or galloping into it, is a splash).
//   * bank           a step of earth: tap A to jump up onto it, ride along the top, and the horse drops off the
//                    end. Galloping into the face is a fall (the horse scrambles up).
//   * post and rails, stone wall: tall, hold A long.
// The horse gallops on its own, as in the arena (no speed control, no refusals), a little faster every stage.
//
// Strikes: a knockdown, a fall or a splash. Three and you're out.
// Score: 1 for each obstacle jumped clear, times the clean streak bonus (x2 from 5 clear in a row, x3 from 10,
// up to x5 from 20). The record is record_slot::HORSE_ENDLESS (docs/decisions/0017-record-slots.md).
//
// Harder over time: every 8 obstacles is a new stage. The horse gallops faster, obstacles come closer together,
// the tall fences and water join in, and from stage 4 there are combinations (two obstacles one or two strides
// apart). There are no hints and no takeoff marker at any stage: out in the country you read each obstacle
// yourself (Adam's playtest of the checkpoint; the arena's Easy course is where the helpers are).
//
// Test builds: USERFLAGS=-DHORSE_AUTOPILOT (= 1, strong), =2 (average) or =3 (weak) ride by themselves; the result
// line ("Show jumping endless: ...") is logged at the end. -DHORSE_AUTOPILOT_LOOP rides again and again with no
// result box. USERFLAGS=-DHORSE_XC_ONLY=<kind> makes every obstacle one kind (see pick_kind()), to look at one.
#include "horse_xc.h"

#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_string_view.h"

#include "bn_music_items.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_horse_course.h"
#include "bn_sprite_items_horse_ditch.h"
#include "bn_sprite_items_horse_notes.h"
#include "bn_sprite_items_horse_obstacles.h"
#include "bn_sprite_items_horse_xc.h"
#include "bn_sprite_items_horse_xc_ditch.h"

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
            K_LOG, K_DITCH, K_RAILS, K_WATER, K_BANK, K_WALL, K_COUNT
        };

        constexpr int BANK_H = 14;                  // the top of a bank (make_horse.py XC_BANK_H)

        struct kind_info
        {
            int half;                               // half width (a bank: 0, it has a length)
            int height;                             // a fence's top (0 = judged on landing: ditch, water)
            int hold;                               // how long the autopilot holds A (frames)
        };

        // log, open ditch, post and rails, water, bank, stone wall
        constexpr kind_info KINDS[K_COUNT] = {
            { 11, 14, 4 }, { 20, 0, 9 }, { 6, 23, 10 }, { 30, 0, 16 }, { 0, BANK_H, 3 }, { 9, 26, 16 },
        };

        bool is_fence(int k)
        {
            return k == K_LOG || k == K_RAILS || k == K_WALL;
        }

        constexpr int STRIKES_OUT = 3;
        constexpr int STAGE_EVERY = 8;              // obstacles per stage
        constexpr int STAGE_COUNT = 7;              // the last one goes on for ever
        constexpr bn::fixed PACE[STAGE_COUNT] = { 2.3, 2.4, 2.5, 2.6, 2.7, 2.8, 2.9 };     // the gallop per stage
        constexpr int STREAK_STEP = 5;              // every 5 clean in a row: one more point per jump
        constexpr int MAX_MULTIPLIER = 5;
        constexpr int FIRST_GAP = 300;
        constexpr int COMBINATION_GAP_MIN = 100;    // between two obstacles of a combination (edge to edge)
        constexpr int COMBINATION_GAP_MAX = 120;
        constexpr int SPAWN_AHEAD = 400;            // lay obstacles out this far in front of the horse
        constexpr int ENDING_FRAMES = 150;          // out: slow down, then the result box
        constexpr int OUT_BANNER_AT = 80;
        constexpr int SHIFT_AT = 10 * ride::WORLD_SHIFT_STEP;     // past this, move the world back ...
        constexpr int SHIFT_BY = 8 * ride::WORLD_SHIFT_STEP;      // ... by this much (see ride::shift_world)

        // Edge-to-edge gaps per stage.
        constexpr short GAP_MIN[STAGE_COUNT] = { 260, 230, 210, 190, 160, 140, 120 };
        constexpr short GAP_MAX[STAGE_COUNT] = { 330, 300, 270, 250, 220, 200, 180 };

        // Chance (%) that the next obstacle is the second part of a combination, per stage.
        constexpr unsigned char COMBINATION_CHANCE[STAGE_COUNT] = { 0, 0, 0, 20, 30, 40, 45 };

        // How often each kind comes up per stage (log, ditch, rails, water, bank, wall).
        constexpr unsigned char WEIGHTS[STAGE_COUNT][K_COUNT] = {
            { 55, 45, 0,  0,  0,  0 },
            { 35, 25, 25, 0,  15, 0 },
            { 25, 20, 20, 20, 15, 0 },
            { 20, 15, 20, 20, 10, 15 },
            { 20, 15, 20, 20, 10, 15 },
            { 20, 15, 20, 20, 10, 15 },
            { 20, 15, 20, 20, 10, 15 },
        };

        constexpr int FENCE_Y = GROUND_Y - 15;      // 32 px tall fence sprites stand on the ground
        constexpr int GAP_Y = GROUND_Y - 7;         // the ditch and the water (64x32, cut into the track)

        int multiplier(int streak)
        {
            return bn::min(1 + streak / STREAK_STEP, MAX_MULTIPLIER);
        }
    }

    endless::endless()
    {
        for(int i = 0; i < STRIKES_OUT; ++i)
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
        _strikes = 0;
        _knockdowns = 0;
        _falls = 0;
        _splashes = 0;
        _ending = 0;
        _jump_log_x = -1;
        _banner.clear();
        _shown_score = -1;
        _shown_streak = -1;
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

        BN_LOG("Show jumping endless: score ", _score, ", clear ", _clear, " of ", _passed, ", best streak ",
               _best_streak, ", stage ", stage() + 1, ", knockdowns ", _knockdowns, " falls ", _falls, " splashes ",
               _splashes, ", frames ", _ride.frames());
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

        if(_ride.just_took_off())
        {
            const obstacle* o = next_obstacle();
            _jump_log_x = o && o->kind == K_LOG ? o->x : -1;
        }
        else if(_ride.just_landed())
        {
            check_landing();
        }

        if(_ride.centre() > SHIFT_AT)
        {
            _ride.shift_world(SHIFT_BY);
            _cursor -= SHIFT_BY;
            _jump_log_x = -1;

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
                _banner.show("Three strikes: you're out!", sb::text_color::RED, OUT_BANNER_AT + 1);
            }

            over = _ending == 0;
        }

        update_hud();
        draw();
        return over;
    }

    // ------------------------------------------------------------------------- the course
    int endless::pick_kind(bool combination) const
    {
#ifdef HORSE_XC_ONLY
        // Test builds only (USERFLAGS=-DHORSE_XC_ONLY=4): every obstacle is this kind (0 log, 1 open ditch,
        // 2 post and rails, 3 water, 4 bank, 5 stone wall).
        (void) combination;
        return HORSE_XC_ONLY;
#endif
        const unsigned char* weights = WEIGHTS[stage()];
        int w[K_COUNT];
        int total = 0;

        for(int k = 0; k < K_COUNT; ++k)
        {
            w[k] = weights[k];

            if(combination && k == K_BANK)
            {
                w[k] = 0;       // one stride apart: no bank
            }

            total += w[k];
        }

        int r = sb::rand_range(0, total - 1);

        for(int k = 0; k < K_COUNT; ++k)
        {
            if(r < w[k])
            {
                return k;
            }

            r -= w[k];
        }

        return K_LOG;
    }

    void endless::spawn_ahead()
    {
        // Drop the obstacles far behind.
        while(! _obstacles.empty())
        {
            const obstacle& o = _obstacles.front();
            int right = o.kind == K_BANK ? o.x + o.length : o.x + KINDS[o.kind].half;

            if(! o.done || _ride.screen_x(right) > -160)
            {
                break;
            }

            _obstacles.erase(_obstacles.begin());
        }

        while(_cursor < _ride.centre() + SPAWN_AHEAD && ! _obstacles.full())
        {
            int s = stage();
            bool combination = _last_kind >= 0 && _last_kind != K_BANK &&
                               sb::rand_range(0, 99) < COMBINATION_CHANCE[s];
            int gap = _last_kind < 0 ? FIRST_GAP :
                      combination ? sb::rand_range(COMBINATION_GAP_MIN, COMBINATION_GAP_MAX) :
                      sb::rand_range(GAP_MIN[s], GAP_MAX[s]);
            spawn(pick_kind(combination), gap);
        }
    }

    void endless::spawn(int k, int gap)
    {
        _obstacles.push_back(obstacle());
        obstacle& o = _obstacles.back();
        int left = _cursor + gap;
        o.kind = k;
        o.x = k == K_BANK ? left : left + KINDS[k].half;

        auto add = [&](const bn::sprite_item& item, int dx, int y, int frame) {
            bn::sprite_ptr sprite = item.create_sprite(_ride.screen_x(o.x) + dx, y, frame);
            sprite.set_bg_priority(1);
            sprite.set_z_order(Z_BACK);
            o.sprites.push_back(sprite);
            o.dx.push_back(dx);
            o.dy.push_back(y);
        };

        switch(k)
        {
        case K_LOG:
            add(bn::sprite_items::horse_xc, 0, FENCE_Y, 0);
            break;
        case K_DITCH:
            add(bn::sprite_items::horse_xc_ditch, 0, GAP_Y, 0);
            break;
        case K_RAILS:
            add(bn::sprite_items::horse_obstacles, 0, FENCE_Y, 1);
            break;
        case K_WATER:
            add(bn::sprite_items::horse_ditch, 0, GAP_Y, 0);
            break;
        case K_WALL:
            add(bn::sprite_items::horse_course, 0, FENCE_Y, 0);
            break;
        default:
        {
            // A bank: the face, 1-3 middle pieces and the drop, 32 px each.
            int pieces = sb::rand_range(3, 5);
            o.length = pieces * 32;

            for(int i = 0; i < pieces; ++i)
            {
                add(bn::sprite_items::horse_xc, 16 + i * 32, FENCE_Y, i == 0 ? 2 : i == pieces - 1 ? 4 : 3);
            }

            // The horse stands on it from when its front hooves reach the face (its middle is HORSE_HALF
            // behind) until its middle passes the drop.
            _ride.add_bank(o.x + 2 - HORSE_HALF, o.x + o.length - 3, BANK_H);
            break;
        }
        }

        _cursor = k == K_BANK ? o.x + o.length : o.x + KINDS[k].half;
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
    void endless::judge()
    {
        obstacle* o = next_obstacle();

        if(! o)
        {
            return;
        }

        if(is_fence(o->kind))
        {
            judge_fence(*o);
        }
        else if(o->kind == K_BANK)
        {
            judge_bank(*o);
        }
        else
        {
            judge_gap(*o);
        }
    }

    // Logs, rails, walls: hooves below the top while over it knock it down (once). Galloping into it on the
    // ground does too.
    void endless::judge_fence(obstacle& o)
    {
        const kind_info& info = KINDS[o.kind];
        int pl = o.x - info.half;
        int pr = o.x + info.half;

        bool over = pl < _ride.front() && pr > _ride.back();

        if(over && ! o.knocked && _ride.height() < info.height - HIT_TOLERANCE)
        {
            o.knocked = true;
            ++_knockdowns;

            switch(o.kind)
            {
            case K_LOG:
                o.sprites[0].set_tiles(bn::sprite_items::horse_xc.tiles_item(), 1);
                break;
            case K_RAILS:
                o.sprites[0].set_tiles(bn::sprite_items::horse_obstacles.tiles_item(), 3);
                break;
            default:
                o.sprites[0].set_tiles(bn::sprite_items::horse_course.tiles_item(), 1);
                break;
            }

            _ride.add_puff(o.x);
            _ride.stumble(30, 10);
            sb::sfx(bn::sound_items::sfx_hurt);
            strike(o, o.kind == K_LOG ? "Knockdown! The log rolled" : "Knockdown!");
        }

        if(_ride.back() > pr)
        {
            pass(o);
        }
    }

    // A log jumped far too big (TOO_BIG, horse_ride.h): a heavy landing, as in the arena. Not a strike.
    void endless::check_landing()
    {
        if(_jump_log_x < 0 || _ending > 0)
        {
            return;
        }

        int x = _jump_log_x;
        _jump_log_x = -1;

        for(const obstacle& o : _obstacles)
        {
            if(o.x == x && o.kind == K_LOG && ! o.knocked && _ride.jump_top() > KINDS[K_LOG].height + TOO_BIG)
            {
                _ride.land_heavy();
                _banner.show("Too big! Stumble", sb::text_color::DARK);
                return;
            }
        }
    }

    // Open ditches and water: judged where the horse lands, or where it gallops in on the ground.
    void endless::judge_gap(obstacle& o)
    {
        int c = _ride.centre();
        int half = KINDS[o.kind].half;
        bool landed_in = _ride.just_landed() && bn::abs(c - o.x) < half + HORSE_HALF / 2;
        bool ran_in = ! _ride.airborne() && c > o.x - half + 4 && c < o.x + half;

        if(! _ride.just_landed() && ! ran_in)
        {
            if(c > o.x + half + 2 && ! _ride.airborne())
            {
                pass(o);
            }

            return;
        }

        if(landed_in || ran_in)
        {
            if(o.kind == K_WATER)
            {
                ++_splashes;
                o.sprites[0].set_tiles(bn::sprite_items::horse_ditch.tiles_item(), 1);
                _ride.stumble(45, 18);
                sb::sfx(bn::sound_items::sfx_splash);
                strike(o, "Splash!");
            }
            else
            {
                ++_falls;
                _ride.add_puff(c);
                _ride.stumble(50, 30);
                sb::sfx(bn::sound_items::sfx_hurt);
                strike(o, "Fall! Into the ditch");
            }

            pass(o);
        }
        else if(c > o.x)
        {
            pass(o);
        }
    }

    // Banks: jump up onto the top. Too low (or no jump at all) and the horse hits the face (a fall: it
    // scrambles up).
    void endless::judge_bank(obstacle& o)
    {
        int face = o.x + 2;

        if(! o.knocked && _ride.front() > face && _ride.back() < face && _ride.height() < BANK_H - HIT_TOLERANCE)
        {
            o.knocked = true;
            ++_falls;
            _ride.put_on(BANK_H);
            _ride.add_puff(face);
            _ride.stumble(50, 30);
            sb::sfx(bn::sound_items::sfx_hurt);
            strike(o, "Fall! Hit the bank");
        }

        if((! _ride.airborne() && _ride.height() >= BANK_H && _ride.centre() >= face) ||
           _ride.back() > o.x + o.length)
        {
            pass(o);
        }
    }

    // The obstacle is behind you: the next one is up.
    void endless::pass(obstacle& o)
    {
        if(o.done)
        {
            return;
        }

        o.done = true;
        ++_passed;

        if(! o.faulted)
        {
            ++_clear;
            ++_streak;
            _best_streak = bn::max(_best_streak, _streak);
            _score += multiplier(_streak);
            sb::sfx(bn::sound_items::sfx_point);

            if(_streak % STREAK_STEP == 0 && multiplier(_streak) > multiplier(_streak - 1))
            {
                bn::string<32> text("Clean streak! x");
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

    void endless::strike(obstacle& o, const char* text)
    {
        o.faulted = true;
        _streak = 0;

        if(_strikes < STRIKES_OUT)
        {
            _shoes[_strikes].set_tiles(bn::sprite_items::horse_notes.tiles_item(), 1);
            ++_strikes;
        }

        _banner.show(text, sb::text_color::RED);

        if(_strikes >= STRIKES_OUT && _ending == 0)
        {
            _ending = ENDING_FRAMES;
            _ride.stop();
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

        // The top of the jump over the middle (a bank: be high as the front hooves reach the face).
        int apex = o.kind == K_BANK ? o.x + 2 : o.x;
        int takeoff = apex - jump_path(_auto_hold, _ride.pace()).to_apex + _auto_dx;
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
        if(_score != _shown_score || multiplier(_streak) != _shown_streak)
        {
            _shown_score = _score;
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
                bn::string<24> streak("Clean ");
                streak.append(sb::to_text(_streak));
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
            int sx = _ride.screen_x(o.x);

            for(int i = 0; i < o.sprites.size(); ++i)
            {
                int x = sx + o.dx[i];
                o.sprites[i].set_x(x);
                o.sprites[i].set_visible(x > -160 && x < 160 && ! _scene_hidden);
            }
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
        sb::label title, line1, line2, line3, heading, best, record_label;

        bn::string<40> text("Score ");
        text.append(sb::to_text(_score));
        title.set(0, -71, text, sb::text_color::BLUE, sb::align::CENTER);

        bn::string<40> jumps(sb::to_text(_clear));
        jumps.append(_clear == 1 ? " jump clear of " : " jumps clear of ");
        jumps.append(sb::to_text(_passed));
        line1.set(0, -59, jumps, sb::text_color::DARK, sb::align::CENTER);

        bn::string<40> streak("Best clean streak ");
        streak.append(sb::to_text(_best_streak));
        streak.append(", stage ");
        streak.append(sb::to_text(stage() + 1));
        line2.set(0, -48, streak, sb::text_color::DARK, sb::align::CENTER);

        bn::string<40> mistakes;

        auto add = [&](int count, const char* one, const char* many) {
            if(count > 0)
            {
                if(! mistakes.empty())
                {
                    mistakes.append(", ");
                }

                mistakes.append(sb::to_text(count));
                mistakes.append(" ");
                mistakes.append(count == 1 ? one : many);
            }
        };

        add(_knockdowns, "knockdown", "knockdowns");
        add(_falls, "fall", "falls");
        add(_splashes, "splash", "splashes");
        line3.set(0, -37, mistakes, sb::text_color::DARK, sb::align::CENTER);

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
