// Gift Tower: Santa's sleigh flies over the toy workshop and drops presents. Catch them on a stack in your
// arms, then carry the stack to the delivery sleigh to cash it in. Taller stacks are worth much more, but
// they wobble when you move. Every delivery earns a little time back: deliver well and the round lasts longer.
//
//   * Each present adds to the stack. The catch point is the top of the stack, and it leans with it.
//   * Moving (starting, stopping, turning) pushes the stack; tall stacks tip further and need you to step
//     under them to balance. Hold B to tiptoe (gentle steps). Catching off-centre also pushes it. Leaning too
//     far drops only the top present (two from a stack of 6 or more).
//   * Coal knocks the WHOLE stack over (the presents are lost) and takes a little time away.
//   * The delivery sleigh flies in and lands at a random spot on the street (its shadow shows where), waits a
//     few seconds (a shrinking bar), then takes off and lands somewhere else. Press A next to it to deliver:
//     points = the presents x a height bonus (x1 for 1-2, x2 for 3-4, x3 for 5-6, x4 for 7-8, x5 for 9-10).
//   * Time: the round starts with ~40 s. Each delivery adds a small bonus (bigger for taller stacks) and a
//     clock present adds a few seconds, but the bonus time of a round is capped (bonus_cap_seconds), so a
//     round never goes on forever. Anything still in your arms when time runs out is lost.
//   * Coal storms: now and then Santa drops a burst of coal with only one or two presents in it. Storm coal
//     falls faster and bounces along the street: a bouncing lump that hits you counts as a hit.
//   * Special presents: the rare golden present (100 points on delivery) and the clock present (a few seconds
//     back at once, within the cap; it doesn't go on the stack).
//
// Prototype variant gift_sleigh (sb_variants.h, dev ROM): A = the sleigh stays its whole time after a delivery
// (the default), B = it takes off right after a delivery.
//
// Records: the best score per level (sb_save extra records CATCH_RECORD_SLOT + level, see
// docs/decisions/0009-record-slots.md). Art: tools/art/make_catch.py -> graphics/catch/. Music: catch_song.
#include "bn_bg_palettes.h"
#include "bn_color.h"
#include "bn_fixed.h"
#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_vector.h"

#include "bn_music_items.h"
#include "bn_regular_bg_items_catch_bg.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_catch_bar.h"
#include "bn_sprite_items_catch_items.h"
#include "bn_sprite_items_catch_parked.h"
#include "bn_sprite_items_catch_sleigh.h"

#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_save.h"
#include "sb_snow.h"
#include "sb_text.h"
#include "sb_ui.h"
#include "sb_variants.h"

namespace
{
    // ============================================================================ tuning
    struct level_def
    {
        const char* name;
        int start_seconds;          // the clock at the start of a round
        int bonus_cap_seconds;      // the most bonus time a round can earn (deliveries + clock presents)
        bn::fixed fall_start;       // fall speed at the start (px/frame) ...
        bn::fixed fall_end;         // ... and after RAMP_SECONDS of play
        int spawn_start, spawn_end; // frames between drops at the start / after RAMP_SECONDS
        int coal_percent;           // chance a normal drop is coal
        int wobble_percent;         // how hard moving pushes the stack (100 = normal)
        int sleigh_wait_seconds;    // how long the delivery sleigh waits at a stop
        int coal_seconds;           // the time a coal hit takes away
        int storm_every_seconds;    // about this long between coal storms
        int storm_drops;            // drops in a storm (one or two of them are presents)
    };

    constexpr level_def LEVELS[3] = {
        //  name      start cap  fall          spawn    coal wobble wait coal-s storm drops
        { "Easy",     40,   40,  0.6,  1.0,    70, 50,  6,   90,    10,  2,     32,   4 },
        { "Medium",   40,   35,  0.75, 1.3,    60, 42,  11,  110,   8,   3,     24,   5 },
        { "Hard",     40,   30,  0.9,  1.6,    52, 36,  15,  130,   6,   3,     18,   6 },
    };
    constexpr int LEVEL_COUNT = 3;
    constexpr int RAMP_SECONDS = 60;                  // the drops reach their top speed after this much play

    // Time bonus per delivery, in seconds, by the stack's height bonus (x1 .. x5): 1-4 presents +1 s,
    // 5-6 +2 s, 7-8 +3 s, 9-10 +4 s. Always clipped to what's left of the level's bonus cap. (Stage 2: it was
    // +2 .. +6 s, and Adam found that normal deliveries gave too much time back.)
    constexpr int DELIVERY_BONUS_SECONDS[6] = { 0, 1, 1, 2, 3, 4 };
    constexpr int CLOCK_SECONDS = 5;                  // a clock present
    constexpr int CLOCK_CHANCE = 4;                   // % chance a drop is a clock present (while bonus is left)

    // Player
    constexpr bn::fixed WALK_SPEED = 1.6;             // top speed (px/frame)
    constexpr bn::fixed WALK_ACCEL = 0.15;            // speed gained / lost per frame
    constexpr bn::fixed TIPTOE_SPEED = 0.8;           // holding B
    constexpr bn::fixed TIPTOE_ACCEL = 0.08;
    constexpr int PLAYER_Y = 58;                      // centre of the 16x32 character sprite (feet at ~74)
    constexpr int PLAYER_LIMIT_X = 108;
    constexpr int BODY_HALF_WIDTH = 8;                // a bouncing lump of coal this close hits you
    constexpr int COAL_COOLDOWN = 40;                 // frames after a coal hit when coal can't hit again

    // The stack. Lean is how far (px) the TOP of the stack is off to the side; the presents below lean
    // less. Every frame: moving pushes the lean, a spring pulls it back, tall stacks tip (the taller, the
    // weaker the spring), and past TOPPLE_LEAN the top present or two slide off. All the small factors are per
    // mille (1/1000) and applied with int maths, because bn::fixed * bn::fixed drops everything below 1/64.
    constexpr int MAX_STACK = 10;
    constexpr int SPRING_PERMILLE = 80;               // pull back towards straight ...
    constexpr int TIP_PERMILLE_PER_GIFT = 8;          // ... minus this for every present (tall = tippy)
    constexpr int PUSH_PERMILLE = 150;                // a change of speed pushes the lean by this ...
    constexpr int PUSH_PERMILLE_PER_GIFT = 70;        // ... plus this for every present (was 60)
    constexpr int DAMP_PERMILLE = 50;                 // the wobble dies down this much per frame
    constexpr int CATCH_PUSH_DIVISOR = 12;            // catching off-centre: lean speed += offset / this (was 14)
    constexpr int TOPPLE_LEAN = 15;                   // (was 16: a little more sensitive since stage 2)
    constexpr int WOBBLE_DROP_TWO_FROM = 6;           // a stack this tall loses two presents, not one
    constexpr int WARN_LEAN = 8;                      // the stack flashes past this lean (was 9)
    constexpr int CATCH_HALF_WIDTH = 11;              // a present is caught this close to the top of the stack
    constexpr int GIFT_STEP_SMALL = 8;                // height a small present adds to the stack (px)
    constexpr int GIFT_STEP_BIG = 11;                 // ... a big one, a golden one

    // Scoring
    constexpr int POINTS_SMALL = 10;
    constexpr int POINTS_BIG = 25;
    constexpr int POINTS_GOLD = 100;
    constexpr int GOLD_CHANCE = 3;                    // % chance a drop is a golden present
    constexpr int BIG_CHANCE = 24;                    // % chance of a big present

    // Santa's flying sleigh (drops the presents; its flight path is the same as before the big run)
    constexpr int SLEIGH_Y = -46;
    constexpr bn::fixed SLEIGH_SPEED = 1;
    constexpr int SLEIGH_TURN_X = 160;
    constexpr int SLEIGH_DROP_LIMIT_X = 104;
    constexpr int DROP_SPREAD = 22;

    // Coal storms
    constexpr int STORM_GAP = 16;                     // frames between the drops of a storm
    constexpr int STORM_FALL_PERCENT = 150;           // storm coal falls this much faster
    constexpr int STORM_BOUNCES = 2;                  // ... and bounces this many times on the street
    constexpr int STORM_FIRST_PERCENT = 60;           // the first storm comes after this % of storm_every

    // The delivery sleigh: flies in, lands at a random spot on the street, waits, takes off.
    constexpr int PARKED_Y = 58;                      // its centre when parked (runners at ~72)
    constexpr int PARKED_LIMIT_X = 96;                // it lands between -96 and 96
    constexpr int PARKED_MIN_MOVE = 60;               // ... at least this far from its last stop
    constexpr int ARRIVE_FRAMES = 72;                 // the flight in
    constexpr int LEAVE_FRAMES = 48;                  // the flight out
    constexpr int AWAY_FRAMES = 30;                   // off screen between two stops
    constexpr int FIRST_AWAY_FRAMES = 20;             // ... before the first stop of a round
    constexpr int FLY_DX = 140;                       // it flies in from this far to the side ...
    constexpr int FLY_DY = 160;                       // ... and this high above its stop
    constexpr int BAR_Y = PARKED_Y + 18;              // the wait bar, on the snow under its runners (above it,
                                                      // it covered the bottom of your stack when you stood by it)
    constexpr int BAR_FRAMES = 16;                    // catch_bar frames: 0 full .. 15 empty
    constexpr int BAR_BLINK_FRAMES = 90;              // the bar blinks for the last 1.5 s
    constexpr int DELIVER_REACH = 22;                 // walk this close to it to deliver
    constexpr int DELIVER_FRAMES_PER_GIFT = 5;        // presents fly into the sack one by one

    constexpr int PARKED_FRAME_IDLE = 0;
    constexpr int PARKED_FRAME_GLOW = 1;
    constexpr int PARKED_FRAME_FLY = 2;               // 2 frames: 2..3
    constexpr int PARKED_FRAME_SHADOW = 4;

    // Layout
    constexpr int GROUND_Y = 66;
    constexpr int LANDED_FRAMES = 40;
    constexpr int ITEM_COUNT = 16;
    constexpr int STACK_BASE_Y = 39;                  // centre of the bottom present (held over the head)

    // Depth: only a few z values (Butano has 16 sprite sort layers in total).
    constexpr int Z_STACK = -1;
    constexpr int Z_PLAYER = 0;
    constexpr int Z_BACK = 2;
    constexpr int Z_SHADOW = 3;

    // HUD: "Score" on the left, "Stack N: points" in the middle, "Time" on the right; "+1s" / "-3s" pops up
    // between the last two.
    constexpr int TIME_POPUP_X = 70;

    // Records: sb_save extra record slots CATCH_RECORD_SLOT .. +2 (Easy, Medium, Hard).
    constexpr int CATCH_RECORD_SLOT = sb::record_slot::CATCH_FIRST;

    // ============================================================================ data
    enum class kind
    {
        SMALL, BIG, GOLD, CLOCK, COAL
    };

    enum class item_state
    {
        FREE, FALLING, LANDED, TUMBLING, BOUNCING
    };

    struct item
    {
        bn::sprite_ptr sprite;
        item_state state = item_state::FREE;
        kind type = kind::SMALL;
        int frame = 0;
        int timer = 0;
        int bounces = 0;              // storm coal: bounces left on the street
        bn::fixed x;
        bn::fixed y;
        bn::fixed speed;
        bn::fixed vx;
    };

    struct gift
    {
        bn::sprite_ptr sprite;
        kind type = kind::SMALL;
        int frame = 0;
    };

    enum class cart_phase
    {
        AWAY, ARRIVING, WAITING, LOADING, LEAVING
    };

    constexpr int ITEM_FRAME_SMALL = 0;   // 3 colours: 0..2
    constexpr int ITEM_FRAME_BIG = 3;     // 2 colours: 3..4
    constexpr int ITEM_FRAME_GOLD = 5;    // 2 sparkle frames: 5..6
    constexpr int ITEM_FRAME_COAL = 7;    // 2 frames: 7..8
    constexpr int ITEM_FRAME_CLOCK = 9;   // 2 tick frames: 9..10

    int points_of(kind type)
    {
        return type == kind::GOLD ? POINTS_GOLD : type == kind::BIG ? POINTS_BIG : POINTS_SMALL;
    }

    int height_bonus(int stack)
    {
        return stack >= 9 ? 5 : stack >= 7 ? 4 : stack >= 5 ? 3 : stack >= 3 ? 2 : 1;
    }

    bn::fixed clamp_fixed(bn::fixed v, bn::fixed lo, bn::fixed hi)
    {
        return v < lo ? lo : v > hi ? hi : v;
    }

    class catch_game
    {
    public:
        catch_game() :
            _bg(bn::regular_bg_items::catch_bg.create_bg(0, 0)),
            _sleigh(bn::sprite_items::catch_sleigh.create_sprite(40, SLEIGH_Y)),
            _cart(bn::sprite_items::catch_parked.create_sprite(0, PARKED_Y)),
            _cart_shadow(bn::sprite_items::catch_parked.create_sprite(0, PARKED_Y, PARKED_FRAME_SHADOW)),
            _bar(bn::sprite_items::catch_bar.create_sprite(0, BAR_Y)),
            _player(sb::character_sprite(sb::player_character()).create_sprite(0, PLAYER_Y, sb::FRAME_CHEER)),
            _snow(14, 2)
        {
            _bg.set_priority(3);
            _sleigh.set_bg_priority(1);
            _sleigh.set_z_order(Z_BACK);
            _cart.set_bg_priority(1);
            _cart.set_z_order(Z_BACK);
            _cart_shadow.set_bg_priority(1);
            _cart_shadow.set_z_order(Z_SHADOW);
            _bar.set_bg_priority(1);
            _bar.set_z_order(Z_BACK);
            _player.set_bg_priority(1);
            _player.set_z_order(Z_PLAYER);

            for(int i = 0; i < ITEM_COUNT; ++i)
            {
                item it { bn::sprite_items::catch_items.create_sprite(0, 0), item_state::FREE, kind::SMALL, 0, 0, 0,
                          0, 0, 0, 0 };
                it.sprite.set_bg_priority(1);
                it.sprite.set_z_order(Z_BACK);
                it.sprite.set_visible(false);
                _items.push_back(it);
            }

            reset(0);
        }

        void reset(int level)
        {
            _level = level;
            _leave_after_delivery = sb::variant(sb::variant_id::GIFT_SLEIGH) == 1;

            for(item& it : _items)
            {
                it.state = item_state::FREE;
                it.sprite.set_visible(false);
            }

            _stack.clear();
            _score = 0;
            _delivered = 0;
            _deliveries = 0;
            _best_stack = 0;
            _dropped = 0;
            _coal_hits = 0;
            _storms = 0;
            _golds = 0;
            _clocks = 0;
            _frames_left = def().start_seconds * 60;
            _bonus_left = def().bonus_cap_seconds * 60;
            _bonus_earned = 0;
            _cap_warned = false;
            _play_frames = 0;
            _spawn_timer = 50;
            _storm_timer = def().storm_every_seconds * 60 * STORM_FIRST_PERCENT / 100;
            _storm_left = 0;
            _storm_gifts = 0;
            _coal_cooldown = 0;
            _shake_timer = 0;
            _player_x = 0;
            _vx = 0;
            _lean = 0;
            _lean_v = 0;
            _facing_left = false;
            _walk_timer = 0;
            _sleigh_x = -SLEIGH_TURN_X + 20;
            _sleigh_dir = 1;
            _cart_phase = cart_phase::AWAY;
            _cart_timer = FIRST_AWAY_FRAMES;
            _cart_x = 0;
            _cart_dir = 1;
            _cart_wait = 0;
            _cart_left = 0;
            _delivering = 0;
            _deliver_points = 0;
            _deliver_seconds = 0;
            _shown_score = -1;
            _shown_seconds = -1;
            _shown_stack = -1;
            _popup_timer = 0;
            _hint_timer = 0;
            _time_popup_timer = 0;
            _popup.clear();
            _hint.clear();
            _prompt.clear();
            _time_popup.clear();
            _shown_prompt = false;
            _bg.set_position(0, 0);
            _player.set_visible(true);
            place_player(false);
            place_sleigh();
            place_cart();
        }

        // Shows the scene in its idle pose (used behind the intro box): the delivery sleigh parked on the right.
        void show_idle()
        {
            _sleigh_x = 30;
            place_sleigh();
            _cart_phase = cart_phase::WAITING;
            _cart_x = 70;
            _cart_dir = -1;
            _cart_wait = 1;
            _cart_left = 1;
            place_cart();
            _bar.set_visible(false);
            place_player(false);
        }

        // One frame of play. Returns false when time is up (and any delivery has finished).
        bool update()
        {
            ++_play_frames;

            if(_frames_left > 0)
            {
                --_frames_left;
                int seconds = (_frames_left + 59) / 60;

                if(_frames_left % 60 == 0 && seconds > 0 && seconds <= 5)
                {
                    sb::sfx(bn::sound_items::sfx_countdown);
                }

                if(_frames_left == 10 * 60 && ! _stack.empty())
                {
                    hint("10 seconds! Deliver your stack!", sb::text_color::YELLOW);
                }
            }

            if(_coal_cooldown > 0)
            {
                --_coal_cooldown;
            }

            update_player();
            update_sleigh();
            update_spawning();
            update_items();
            update_stack();
            update_cart();
            update_effects();
            update_hud();
            _snow.update();

            if(_frames_left <= 0 && _delivering == 0)
            {
                if(! _stack.empty())
                {
                    // Time's up: whatever is still in your arms is lost.
                    show_popup(_player_x, STACK_BASE_Y - 20, "Lost!", sb::text_color::RED);
                    spill(0, _lean >= 0 ? 1 : -1);
                }

                return false;
            }

            return true;
        }

        // A short pause at the end so you can see what happened.
        void end_pause()
        {
            _prompt.clear();
            _shown_prompt = false;

            for(int t = 0; t < 50; ++t)
            {
                update_sleigh();
                update_items();
                update_effects();
                _snow.update();
                sb::update();
            }

            _bg.set_position(0, 0);
        }

        int score() const
        {
            return _score;
        }

        int level() const
        {
            return _level;
        }

        int delivered() const
        {
            return _delivered;
        }

        int deliveries() const
        {
            return _deliveries;
        }

        int best_stack() const
        {
            return _best_stack;
        }

        int bonus_seconds() const
        {
            return _bonus_earned / 60;
        }

        // A one-line summary for the log (autopilot runs read it to tune the goals and the round length).
        void log_summary() const
        {
            BN_LOG("Gift Tower level ", _level, ": score ", _score, ", delivered ", _delivered, " in ", _deliveries,
                   " trips, tallest ", _best_stack, ", dropped ", _dropped, ", coal hits ", _coal_hits, ", storms ",
                   _storms, ", golden ", _golds, ", clocks ", _clocks, ", bonus ", _bonus_earned / 60, "s, round ",
                   _play_frames / 60, "s, sleigh ", _leave_after_delivery ? "leaves" : "stays");
        }

        void set_hud_visible(bool visible)
        {
            _score_label.set_visible(visible);
            _time_label.set_visible(visible);
            _stack_label.set_visible(visible);
            _popup.set_visible(visible);
            _hint.set_visible(visible);
            _prompt.set_visible(visible);
            _time_popup.set_visible(visible);
        }

        void clear_hud()
        {
            _score_label.clear();
            _time_label.clear();
            _stack_label.clear();
            _popup.clear();
            _hint.clear();
            _prompt.clear();
            _time_popup.clear();
            _shown_prompt = false;
            _bar.set_visible(false);
        }

    private:
        bn::regular_bg_ptr _bg;
        bn::sprite_ptr _sleigh;
        bn::sprite_ptr _cart;           // the delivery sleigh
        bn::sprite_ptr _cart_shadow;
        bn::sprite_ptr _bar;
        bn::sprite_ptr _player;
        sb::snowfall _snow;
        bn::vector<item, ITEM_COUNT> _items;
        bn::vector<gift, MAX_STACK> _stack;
        sb::label _score_label, _time_label, _stack_label, _popup, _hint, _prompt, _time_popup;
        bool _shown_prompt = false;
        bool _leave_after_delivery = false;
#ifdef CATCH_AUTOPILOT_LAG
        mutable int _autopilot_dir = 0;
#endif

        int _level = 0;
        int _score = 0;
        int _delivered = 0;           // presents delivered
        int _deliveries = 0;
        int _best_stack = 0;
        int _dropped = 0;             // presents dropped by wobbling
        int _coal_hits = 0;
        int _storms = 0;
        int _golds = 0;               // golden presents caught
        int _clocks = 0;              // clock presents caught
        int _frames_left = 0;
        int _bonus_left = 0;          // frames of bonus time this round can still earn
        int _bonus_earned = 0;
        bool _cap_warned = false;
        int _play_frames = 0;
        int _spawn_timer = 0;
        int _storm_timer = 0;         // frames until the next coal storm
        int _storm_left = 0;          // drops left in the storm now (0 = no storm)
        int _storm_gifts = 0;         // ... how many of them are presents
        int _coal_cooldown = 0;
        int _shake_timer = 0;
        bn::fixed _player_x;
        bn::fixed _vx;
        bn::fixed _lean;              // px the top of the stack is off to the side (+ = right)
        bn::fixed _lean_v;
        bool _facing_left = false;
        int _walk_timer = 0;
        bn::fixed _sleigh_x;
        int _sleigh_dir = 1;
        cart_phase _cart_phase = cart_phase::AWAY;
        int _cart_timer = 0;          // frames into ARRIVING / LEAVING, or left of AWAY
        int _cart_x = 0;              // where it stands (or will land)
        int _cart_dir = 1;            // the way it flies (+1 = to the right)
        int _cart_wait = 0;           // frames of this stop
        int _cart_left = 0;           // ... still left
        int _delivering = 0;          // frames left of the presents flying into the sack
        int _deliver_points = 0;
        int _deliver_seconds = 0;
        int _shown_score = -1;
        int _shown_seconds = -1;
        int _shown_stack = -1;
        int _popup_timer = 0;
        int _hint_timer = 0;
        int _time_popup_timer = 0;

        const level_def& def() const
        {
            return LEVELS[_level];
        }

        // 0 at the start of the round, 1 after RAMP_SECONDS of play.
        bn::fixed progress() const
        {
            int total = RAMP_SECONDS * 60;
            return bn::fixed(bn::min(_play_frames, total)) / total;
        }

        bn::fixed fall_speed() const
        {
            return def().fall_start + (def().fall_end - def().fall_start) * progress();
        }

        int spawn_interval() const
        {
            return def().spawn_start + ((def().spawn_end - def().spawn_start) * progress()).integer();
        }

        // ---------------------------------------------------------------- input
#ifdef CATCH_AUTOPILOT
        // Test builds only (make USERFLAGS=-DCATCH_AUTOPILOT=N): walks under the lowest falling present,
        // balances the stack (steps under the lean; not with CATCH_AUTOPILOT_BALANCE=0), steps away from coal (not
        // with CATCH_AUTOPILOT_DODGE=0) and delivers once it holds N presents and the sleigh is there.
        // CATCH_AUTOPILOT_LAG=F makes it look again only every F frames (a slower, more human player: it misses
        // presents, overshoots and turns back; F = 10 scored about like Adam's first rounds).
#ifndef CATCH_AUTOPILOT_DODGE
#define CATCH_AUTOPILOT_DODGE 1
#endif
#ifndef CATCH_AUTOPILOT_BALANCE
#define CATCH_AUTOPILOT_BALANCE 1
#endif
        bool autopilot_wants_delivery() const
        {
            int n = _stack.size();
            return n > 0 && (n >= CATCH_AUTOPILOT || _frames_left < 8 * 60 ||
                             (_cart_phase == cart_phase::WAITING && _cart_left < 3 * 60 && n >= 3 &&
                              bn::abs(_player_x.integer() - _cart_x) < 40));
        }

        // -1 / 1: step that way to get out from under a lump of coal; 0: nothing close.
        int autopilot_coal_threat() const
        {
            if(! CATCH_AUTOPILOT_DODGE || _coal_cooldown > 0)
            {
                return 0;
            }

            bn::fixed tx = top_x();
            int ty = top_y();

            for(const item& it : _items)
            {
                if(it.type != kind::COAL)
                {
                    continue;
                }

                bn::fixed dx = it.x - tx;

                if(it.state == item_state::FALLING && it.speed > 0)
                {
                    int frames = ((bn::fixed(ty) - it.y - 6) / it.speed).integer();

                    if(frames >= 0 && frames < 40 && bn::abs(dx) < CATCH_HALF_WIDTH + 8)
                    {
                        return dx > 0 ? -1 : 1;
                    }
                }
                else if(it.state == item_state::BOUNCING)
                {
                    bn::fixed bx = it.x - _player_x;

                    if(bn::abs(bx) < 30 && (bx > 0) == (it.vx < 0))
                    {
                        return bx > 0 ? -1 : 1;
                    }
                }
            }

            return 0;
        }

        int autopilot_direction() const
        {
            int lean = _lean.integer();
            int lean_v = (_lean_v * 6).integer();

            if(CATCH_AUTOPILOT_BALANCE && bn::abs(lean + lean_v) > 3 && ! _stack.empty())
            {
                return lean + lean_v > 0 ? 1 : -1;
            }

            if(int away = autopilot_coal_threat())
            {
                return away;
            }

            if(autopilot_wants_delivery() && (_cart_phase == cart_phase::WAITING ||
                                              _cart_phase == cart_phase::ARRIVING))
            {
                int dx = _cart_x - _player_x.integer();
                return dx > 4 ? 1 : dx < -4 ? -1 : 0;
            }

            const item* target = nullptr;

            for(const item& it : _items)
            {
                if(it.state == item_state::FALLING && it.type != kind::COAL && (! target || it.y > target->y))
                {
                    target = &it;
                }
            }

            if(! target)
            {
                return 0;
            }

            bn::fixed dx = target->x - top_x();
            return dx > 3 ? 1 : dx < -3 ? -1 : 0;
        }
#endif

        bool deliver_pressed() const
        {
#ifdef CATCH_AUTOPILOT
            return autopilot_wants_delivery();
#else
            return bn::keypad::a_pressed();
#endif
        }

        int input_direction() const
        {
#ifdef CATCH_AUTOPILOT
#ifdef CATCH_AUTOPILOT_LAG
            // A slower, more human bot: it only looks again every CATCH_AUTOPILOT_LAG frames and keeps going
            // the way it chose until then (so it overshoots, stops short and turns back, like a person).
            if(_play_frames % CATCH_AUTOPILOT_LAG == 0)
            {
                _autopilot_dir = autopilot_direction();
            }

            return _autopilot_dir;
#else
            return autopilot_direction();
#endif
#else
            return bn::keypad::left_held() ? -1 : bn::keypad::right_held() ? 1 : 0;
#endif
        }

        // ---------------------------------------------------------------- player
        void update_player()
        {
            int dir = _frames_left > 0 && _delivering == 0 ? input_direction() : 0;
            bool tiptoe = bn::keypad::b_held();
            bn::fixed top = tiptoe ? TIPTOE_SPEED : WALK_SPEED;
            bn::fixed accel = tiptoe ? TIPTOE_ACCEL : WALK_ACCEL;
            bn::fixed target = top * dir;
            bn::fixed old_vx = _vx;

            if(_vx < target)
            {
                _vx = bn::min(target, _vx + accel);
            }
            else if(_vx > target)
            {
                _vx = bn::max(target, _vx - accel);
            }

            _player_x += _vx;

            if(_player_x < -PLAYER_LIMIT_X || _player_x > PLAYER_LIMIT_X)
            {
                _player_x = clamp_fixed(_player_x, -PLAYER_LIMIT_X, PLAYER_LIMIT_X);
                _vx = 0;
            }

            // A change of speed pushes the stack the other way (the presents want to stay where they were).
            bn::fixed accel_now = _vx - old_vx;
            int n = _stack.size();

            if(n > 0)
            {
                int push = (PUSH_PERMILLE + PUSH_PERMILLE_PER_GIFT * n) * def().wobble_percent / 100;
                _lean_v -= accel_now * push / 1000;
            }

            if(dir != 0)
            {
                _facing_left = dir < 0;
                _walk_timer += tiptoe ? 1 : 2;
            }
            else
            {
                _walk_timer = 0;
            }

            place_player(dir != 0);
        }

        void place_player(bool moving)
        {
            int frame = _stack.empty() ? sb::FRAME_DOWN : sb::FRAME_CHEER;

            if(moving && _stack.empty())
            {
                int step = (_walk_timer / 10) % 4;
                frame = step == 1 ? sb::FRAME_SIDE_WALK_A : step == 3 ? sb::FRAME_SIDE_WALK_B : sb::FRAME_SIDE;
            }

            int bob = moving && (_walk_timer / 10) % 2 ? 1 : 0;
            _player.set_tiles(sb::character_sprite(sb::player_character()).tiles_item(), frame);
            _player.set_horizontal_flip(moving && _stack.empty() && _facing_left);
            // Blink for a moment after a coal hit.
            _player.set_visible(_coal_cooldown == 0 || (_coal_cooldown / 3) % 2 == 0);
            _player.set_position(_player_x, PLAYER_Y + bob);
        }

        // ---------------------------------------------------------------- the stack
        // Height of the stack's top above the bottom present's centre.
        int stack_height() const
        {
            int h = 0;

            for(int i = 0; i + 1 < _stack.size(); ++i)
            {
                h += _stack[i].type == kind::SMALL ? GIFT_STEP_SMALL : GIFT_STEP_BIG;
            }

            return h;
        }

        // Where the top of the stack is (the catch point): x and the y of the top present's lid.
        bn::fixed top_x() const
        {
            return _player_x + _lean;
        }

        int top_y() const
        {
            if(_stack.empty())
            {
                return STACK_BASE_Y + 2;
            }

            const gift& top = _stack.back();
            return STACK_BASE_Y - stack_height() - (top.type == kind::SMALL ? 2 : 5);
        }

        void update_stack()
        {
            int n = _stack.size();

            if(n == 0)
            {
                _lean = 0;
                _lean_v = 0;
                return;
            }

            // Spring back, tip over (tall stacks), and damping. Int maths for the small factors.
            int spring = SPRING_PERMILLE - TIP_PERMILLE_PER_GIFT * n;
            _lean_v -= _lean * spring / 1000;
            _lean_v -= _lean_v * DAMP_PERMILLE / 1000;
            _lean += _lean_v;

            if(bn::abs(_lean) > TOPPLE_LEAN)
            {
                wobble_drop();
                n = _stack.size();

                if(n == 0)
                {
                    return;
                }
            }

            // Place the presents: each one leans more the higher it is (a gentle curve).
            int y = STACK_BASE_Y;
            bool warn = bn::abs(_lean) > WARN_LEAN && (_play_frames / 4) % 2 == 0;

            for(int i = 0; i < n; ++i)
            {
                gift& g = _stack[i];
                int rel = (i + 1) * 1000 / n;                          // 0..1000 up the stack
                int bend = rel * rel / 1000;                           // curve
                bn::fixed x = _player_x + _lean * bend / 1000;
                g.sprite.set_position(x, y);
                g.sprite.set_visible(! warn || i < n - 2);

                if(g.type == kind::GOLD)
                {
                    g.sprite.set_tiles(bn::sprite_items::catch_items.tiles_item(),
                                       ITEM_FRAME_GOLD + (_play_frames / 8) % 2);
                }

                y -= g.type == kind::SMALL ? GIFT_STEP_SMALL : GIFT_STEP_BIG;
            }
        }

        void add_to_stack(const item& it)
        {
            gift g { bn::sprite_items::catch_items.create_sprite(it.x, it.y, it.frame), it.type, it.frame };
            g.sprite.set_bg_priority(1);
            g.sprite.set_z_order(Z_STACK);
            _stack.push_back(g);
            _best_stack = bn::max(_best_stack, _stack.size());

            // Catching off-centre gives the stack a push.
            _lean_v += (it.x - top_x()) / CATCH_PUSH_DIVISOR;

            int n = _stack.size();
            sb::sfx(it.type == kind::GOLD ? bn::sound_items::sfx_point : bn::sound_items::sfx_catch);

            if(it.type == kind::GOLD)
            {
                ++_golds;
                show_popup(_player_x, top_y() - 12, "Golden! 100", sb::text_color::YELLOW);
            }
            else if(n == 3 || n == 5 || n == 7 || n == 9)
            {
                bn::string<24> text("x");
                text.append(sb::to_text(height_bonus(n)));
                text.append(" stack!");
                show_popup(_player_x, top_y() - 12, text, sb::text_color::YELLOW);
            }
            else if(n == MAX_STACK)
            {
                show_popup(_player_x, top_y() - 12, "Full! Deliver!", sb::text_color::YELLOW);
            }
        }

        // The presents from index `first` up fall off the stack and tumble to the ground (dir: which way).
        void spill(int first, int dir)
        {
            for(int i = first; i < _stack.size(); ++i)
            {
                gift& g = _stack[i];

                // Hand the sprite to a free item so it can tumble to the ground.
                for(item& it : _items)
                {
                    if(it.state == item_state::FREE)
                    {
                        it.state = item_state::TUMBLING;
                        it.type = g.type;
                        it.frame = g.frame;
                        it.timer = 0;
                        it.bounces = 0;
                        it.x = g.sprite.x();
                        it.y = g.sprite.y();
                        it.vx = dir * (bn::fixed(1) / 2 + bn::fixed(i - first) / 4);
                        it.speed = -1 - bn::fixed(sb::rand_range(0, 4)) / 4;
                        it.sprite.set_tiles(bn::sprite_items::catch_items.tiles_item(), it.frame);
                        it.sprite.set_position(it.x, it.y);
                        it.sprite.set_z_order(Z_BACK);
                        it.sprite.set_visible(true);
                        break;
                    }
                }
            }

            while(_stack.size() > first)
            {
                _stack.pop_back();
            }

            if(_stack.empty())
            {
                _lean = 0;
                _lean_v = 0;
            }
        }

        // Leaned too far: the top present slides off (two from a tall stack), and the rest steadies a bit.
        void wobble_drop()
        {
            int n = _stack.size();
            int count = bn::min(n, n >= WOBBLE_DROP_TWO_FROM ? 2 : 1);
            int dir = _lean >= 0 ? 1 : -1;
            BN_LOG("Gift Tower: ", count, " fell off a stack of ", n, " at frame ", _play_frames);
            _dropped += count;
            spill(n - count, dir);
            _lean = _lean * 3 / 10;
            _lean_v = _lean_v / 4;
            sb::sfx(bn::sound_items::sfx_bump);
            show_popup(_player_x + dir * 20, STACK_BASE_Y - 20, count == 1 ? "Wobble! -1" : "Wobble! -2",
                       sb::text_color::RED);
            SB_SHOT("catch_wobble");
        }

        // ---------------------------------------------------------------- time
        // Adds bonus time, within what's left of the round's cap. Returns the seconds given.
        int add_time(int seconds)
        {
            int give = bn::min(seconds * 60, _bonus_left);
            _bonus_left -= give;
            _bonus_earned += give;
            _frames_left += give;
            int given = give / 60;

            if(given > 0)
            {
                bn::string<16> text("+");
                text.append(sb::to_text(given));
                text.append("s");
                time_popup(text, sb::text_color::GREEN);
            }

            if(_bonus_left == 0 && ! _cap_warned)
            {
                _cap_warned = true;
                hint("That's all the bonus time!", sb::text_color::YELLOW);
            }

            return given;
        }

        void take_time(int seconds)
        {
            _frames_left = bn::max(0, _frames_left - seconds * 60);
            bn::string<16> text("-");
            text.append(sb::to_text(seconds));
            text.append("s");
            time_popup(text, sb::text_color::RED);
        }

        // ---------------------------------------------------------------- the delivery sleigh
        // Picks the next stop: a random spot on the street, well away from the last one.
        void pick_cart_stop()
        {
            int x = _cart_x;

            for(int tries = 0; tries < 8; ++tries)
            {
                x = sb::rand_range(-PARKED_LIMIT_X, PARKED_LIMIT_X);

                if(bn::abs(x - _cart_x) >= PARKED_MIN_MOVE)
                {
                    break;
                }
            }

            _cart_x = x;
            // It flies in from the wider side of the screen, so the flight is easy to see.
            _cart_dir = x > 0 ? 1 : x < 0 ? -1 : (sb::rand_range(0, 1) ? 1 : -1);
            _cart_wait = def().sleigh_wait_seconds * 60;
            _cart_left = _cart_wait;
        }

        void update_cart()
        {
            switch(_cart_phase)
            {
            case cart_phase::AWAY:
                if(--_cart_timer <= 0)
                {
                    pick_cart_stop();
                    _cart_phase = cart_phase::ARRIVING;
                    _cart_timer = 0;
                }
                break;

            case cart_phase::ARRIVING:
                if(++_cart_timer >= ARRIVE_FRAMES)
                {
                    _cart_phase = cart_phase::WAITING;
                    sb::sfx(bn::sound_items::sfx_land);
                    SB_SHOT("catch_landed");
                }
                break;

            case cart_phase::WAITING:
                if(_frames_left > 0 && --_cart_left <= 0)
                {
                    take_off();
                }
                break;

            case cart_phase::LOADING:
                update_loading();
                break;

            default:    // LEAVING
                if(++_cart_timer >= LEAVE_FRAMES)
                {
                    _cart_phase = cart_phase::AWAY;
                    _cart_timer = AWAY_FRAMES;
                }
                break;
            }

            update_deliver_prompt();
            place_cart();
        }

        void take_off()
        {
            _cart_phase = cart_phase::LEAVING;
            _cart_timer = 0;
            sb::sfx(bn::sound_items::sfx_whoosh);
        }

        void place_cart()
        {
            int x = _cart_x;
            int y = PARKED_Y;
            int frame = PARKED_FRAME_IDLE;
            bool flying = false;

            if(_cart_phase == cart_phase::ARRIVING)
            {
                // From high up to the side, gliding down to the stop: x even, y slowing down to land.
                int u = (ARRIVE_FRAMES - _cart_timer) * 1000 / ARRIVE_FRAMES;   // 1000 .. 0
                x = _cart_x - _cart_dir * u * FLY_DX / 1000;
                y = PARKED_Y - (u * u / 1000) * FLY_DY / 1000;
                flying = true;
            }
            else if(_cart_phase == cart_phase::LEAVING)
            {
                int u = _cart_timer * 1000 / LEAVE_FRAMES;                      // 0 .. 1000
                x = _cart_x + _cart_dir * u * FLY_DX / 1000;
                y = PARKED_Y - (u * u / 1000) * FLY_DY / 1000;
                flying = true;
            }
            else if(_cart_phase == cart_phase::LOADING)
            {
                frame = (_delivering / 4) % 2 ? PARKED_FRAME_GLOW : PARKED_FRAME_IDLE;
            }

            if(flying)
            {
                frame = PARKED_FRAME_FLY + (sb::frame_count() / 6) % 2;
            }

            bool shown = _cart_phase != cart_phase::AWAY;
            _cart.set_visible(shown);
            _cart.set_position(x, y);
            _cart.set_horizontal_flip(_cart_dir < 0);
            _cart.set_tiles(bn::sprite_items::catch_parked.tiles_item(), frame);

            // The shadow marks the stop while it flies in (blinking), and stays under it while it's there.
            bool shadow = _cart_phase == cart_phase::ARRIVING || _cart_phase == cart_phase::WAITING ||
                          _cart_phase == cart_phase::LOADING;
            _cart_shadow.set_visible(shadow && (_cart_phase != cart_phase::ARRIVING || (_cart_timer / 8) % 4 != 3));
            _cart_shadow.set_position(_cart_x, PARKED_Y);

            // The wait bar shrinks while it waits (and pauses while you load it).
            bool bar = _cart_phase == cart_phase::WAITING || _cart_phase == cart_phase::LOADING;

            if(bar && _cart_wait > 0)
            {
                int used = _cart_wait - _cart_left;
                int bar_frame = bn::max(0, bn::min(BAR_FRAMES - 1, used * BAR_FRAMES / _cart_wait));
                _bar.set_tiles(bn::sprite_items::catch_bar.tiles_item(), bar_frame);
                _bar.set_position(_cart_x, BAR_Y);
                bar = _cart_left > BAR_BLINK_FRAMES || _cart_phase == cart_phase::LOADING ||
                      (_cart_left / 6) % 2 == 0;
            }

            _bar.set_visible(bar);
        }

        bool in_reach() const
        {
            return bn::abs(_player_x.integer() - _cart_x) <= DELIVER_REACH;
        }

        void update_deliver_prompt()
        {
            bool show = _cart_phase == cart_phase::WAITING && ! _stack.empty() && _frames_left > 0 && in_reach();

            if(show != _shown_prompt)
            {
                _shown_prompt = show;

                if(show)
                {
                    _prompt.set(bn::max(-90, bn::min(90, _cart_x)), PARKED_Y - 42, "A: Deliver",
                                sb::text_color::YELLOW, sb::align::CENTER);
                }
                else
                {
                    _prompt.clear();
                }
            }

            if(show && deliver_pressed())
            {
                start_delivery();
            }
        }

        void start_delivery()
        {
            _prompt.clear();
            _shown_prompt = false;
            int base = 0;

            for(const gift& g : _stack)
            {
                base += points_of(g.type);
            }

            int n = _stack.size();
            _deliver_points = base * height_bonus(n);
            _deliver_seconds = DELIVERY_BONUS_SECONDS[height_bonus(n)];
            _delivered += n;
            ++_deliveries;
            _delivering = n * DELIVER_FRAMES_PER_GIFT + 1;
            _vx = 0;
            _cart_phase = cart_phase::LOADING;

            bn::string<24> text("+");
            text.append(sb::to_text(_deliver_points));

            if(height_bonus(n) > 1)
            {
                text.append(" (x");
                text.append(sb::to_text(height_bonus(n)));
                text.append(")");
            }

            show_popup(_cart_x, PARKED_Y - 50, text, sb::text_color::YELLOW);
            SB_SHOT("catch_deliver");
        }

        void update_loading()
        {
            --_delivering;

            // The presents fly from the top of the stack into the sack, one by one.
            if(_delivering % DELIVER_FRAMES_PER_GIFT == 0 && ! _stack.empty())
            {
                _stack.pop_back();
                sb::sfx(bn::sound_items::sfx_select);
            }

            if(_delivering <= 0)
            {
                _delivering = 0;
                _stack.clear();
                _score += _deliver_points;
                sb::sfx(bn::sound_items::sfx_record);

                if(_frames_left > 0)
                {
                    add_time(_deliver_seconds);     // (a delivery that ends after time's up scores, but no more time)
                }

                if(_leave_after_delivery || _cart_left <= 0)
                {
                    take_off();
                }
                else
                {
                    _cart_phase = cart_phase::WAITING;
                }
            }
        }

        // ---------------------------------------------------------------- Santa's sleigh
        void update_sleigh()
        {
            bn::fixed sx = sack_x();
            bool can_drop = sx >= -SLEIGH_DROP_LIMIT_X && sx <= SLEIGH_DROP_LIMIT_X;
            _sleigh_x += SLEIGH_SPEED * _sleigh_dir * (can_drop ? 1 : 3);

            if(_sleigh_x > SLEIGH_TURN_X)
            {
                _sleigh_dir = -1;
            }
            else if(_sleigh_x < -SLEIGH_TURN_X)
            {
                _sleigh_dir = 1;
            }

            place_sleigh();
        }

        void place_sleigh()
        {
            int t = sb::frame_count();
            bn::fixed bob = bn::sin(bn::fixed(t % 128) / 128) * 3;
            _sleigh.set_position(_sleigh_x, SLEIGH_Y + bob);
            _sleigh.set_horizontal_flip(_sleigh_dir < 0);
            _sleigh.set_tiles(bn::sprite_items::catch_sleigh.tiles_item(), (t / 10) % 2);
        }

        bn::fixed sack_x() const
        {
            return _sleigh_x - 20 * _sleigh_dir;
        }

        // ---------------------------------------------------------------- items
        void update_spawning()
        {
            if(_frames_left <= 0)
            {
                return;
            }

            if(_storm_left == 0 && --_storm_timer <= 0)
            {
                start_storm();
            }

            if(--_spawn_timer > 0)
            {
                return;
            }

            bn::fixed sx = sack_x();

            if(sx < -SLEIGH_DROP_LIMIT_X || sx > SLEIGH_DROP_LIMIT_X)
            {
                return;   // wait until the sleigh is back over the street
            }

            if(_storm_left > 0)
            {
                // A storm drop: coal, except for one or two presents somewhere in the burst.
                bool present = sb::rand_range(1, _storm_left) <= _storm_gifts;
                spawn(sx, present ? kind::SMALL : kind::COAL, ! present);
                _storm_gifts -= present ? 1 : 0;
                _spawn_timer = STORM_GAP;

                if(--_storm_left == 0)
                {
                    _storm_timer = def().storm_every_seconds * 60 + sb::rand_range(-4, 4) * 60;
                    _spawn_timer = 40;
                }

                return;
            }

            spawn(sx, roll_kind(), false);
            _spawn_timer = spawn_interval() + sb::rand_range(-10, 10);
        }

        void start_storm()
        {
            _storm_left = def().storm_drops;
            _storm_gifts = sb::rand_range(1, 2);
            _spawn_timer = bn::min(_spawn_timer, 20);
            ++_storms;
            hint("Coal storm!", sb::text_color::RED);
            sb::sfx(bn::sound_items::sfx_hurt);
            SB_EV("catch storm ", _storms, " at ", _play_frames / 60, "s");
        }

        kind roll_kind() const
        {
            int roll = sb::rand_range(0, 99);
            int coal = _play_frames < 6 * 60 ? 0 : def().coal_percent;
            bool clock_ok = _bonus_left >= 2 * 60 && _play_frames >= 8 * 60 && ! clock_falling();
            int clock = clock_ok ? CLOCK_CHANCE : 0;

            if(roll < coal)
            {
                return kind::COAL;
            }

            roll -= coal;

            if(roll < GOLD_CHANCE)
            {
                return kind::GOLD;
            }

            roll -= GOLD_CHANCE;

            if(roll < clock)
            {
                return kind::CLOCK;
            }

            roll -= clock;
            return roll < BIG_CHANCE ? kind::BIG : kind::SMALL;
        }

        bool clock_falling() const
        {
            for(const item& it : _items)
            {
                if(it.type == kind::CLOCK && it.state == item_state::FALLING)
                {
                    return true;
                }
            }

            return false;
        }

        void spawn(bn::fixed sx, kind type, bool storm)
        {
            item* free_item = nullptr;

            for(item& it : _items)
            {
                if(it.state == item_state::FREE)
                {
                    free_item = &it;
                    break;
                }
            }

            if(! free_item)
            {
                return;
            }

            item& it = *free_item;
            it.type = type;

            switch(type)
            {
            case kind::COAL:
                it.frame = ITEM_FRAME_COAL;
                break;

            case kind::GOLD:
                it.frame = ITEM_FRAME_GOLD;
                break;

            case kind::CLOCK:
                it.frame = ITEM_FRAME_CLOCK;
                break;

            case kind::BIG:
                it.frame = ITEM_FRAME_BIG + sb::rand_range(0, 1);
                break;

            default:
                it.frame = ITEM_FRAME_SMALL + sb::rand_range(0, 2);
                break;
            }

            it.state = item_state::FALLING;
            it.timer = 0;
            it.bounces = storm ? STORM_BOUNCES : 0;
            it.x = clamp_fixed(sx + sb::rand_range(-DROP_SPREAD, DROP_SPREAD), -110, 110);
            it.y = SLEIGH_Y + 6;
            it.speed = fall_speed() * (100 + sb::rand_range(0, 20)) / 100;

            if(storm)
            {
                it.speed = it.speed * STORM_FALL_PERCENT / 100;
            }

            it.vx = 0;
            it.sprite.set_tiles(bn::sprite_items::catch_items.tiles_item(), it.frame);
            it.sprite.set_position(it.x, it.y);
            it.sprite.set_z_order(Z_BACK);
            it.sprite.set_visible(true);
        }

        void animate(item& it)
        {
            if(it.type == kind::GOLD)
            {
                it.sprite.set_tiles(bn::sprite_items::catch_items.tiles_item(), ITEM_FRAME_GOLD + (it.timer / 8) % 2);
            }
            else if(it.type == kind::COAL)
            {
                it.sprite.set_tiles(bn::sprite_items::catch_items.tiles_item(), ITEM_FRAME_COAL + (it.timer / 20) % 2);
            }
            else if(it.type == kind::CLOCK)
            {
                it.sprite.set_tiles(bn::sprite_items::catch_items.tiles_item(), ITEM_FRAME_CLOCK + (it.timer / 15) % 2);
            }
        }

        void update_items()
        {
            for(item& it : _items)
            {
                if(it.state == item_state::FREE)
                {
                    continue;
                }

                ++it.timer;

                if(it.state == item_state::LANDED)
                {
                    if(it.timer >= LANDED_FRAMES)
                    {
                        it.state = item_state::FREE;
                        it.sprite.set_visible(false);
                    }
                    else if(it.timer > LANDED_FRAMES - 16)
                    {
                        it.sprite.set_visible((it.timer / 3) % 2 == 0);
                    }

                    continue;
                }

                if(it.state == item_state::TUMBLING || it.state == item_state::BOUNCING)
                {
                    // A present from a toppled stack (flies off and lands in the snow), or storm coal bouncing
                    // along the street (it hits you if you're in its way).
                    it.x += it.vx;
                    it.y += it.speed;
                    it.speed += bn::fixed(1) / 8;

                    if(it.state == item_state::BOUNCING)
                    {
                        animate(it);

                        // (Not while you load the sleigh: a delivery that has started always counts in full,
                        // like a falling lump, which passes by then too.)
                        if(_coal_cooldown == 0 && _delivering == 0 && bn::abs(it.x - _player_x) < BODY_HALF_WIDTH &&
                           it.y > PLAYER_Y - 6 && _frames_left > 0)
                        {
                            hit_by_coal(it);
                            it.sprite.set_position(it.x, it.y);
                            continue;
                        }
                    }

                    if(it.y >= GROUND_Y)
                    {
                        it.y = GROUND_Y;

                        if(it.state == item_state::BOUNCING && it.bounces > 0 && it.x > -120 && it.x < 120)
                        {
                            --it.bounces;
                            it.speed = it.bounces > 0 ? bn::fixed(-1.6) : bn::fixed(-1.1);
                            sb::sfx(bn::sound_items::sfx_bounce);
                        }
                        else
                        {
                            it.state = item_state::LANDED;
                            it.timer = 0;
                        }
                    }

                    it.sprite.set_position(it.x, it.y);
                    continue;
                }

                it.y += it.speed;
                animate(it);

                // Caught on top of the stack (or on your head when you hold nothing)?
                bn::fixed dx = it.x - top_x();
                int ty = top_y();

                // Nothing is caught while you load the sleigh, or once time is up (it falls past, into the snow).
                if(_delivering == 0 && _frames_left > 0 && it.y + 6 >= ty && it.y + 6 <= ty + 8 &&
                   dx >= -CATCH_HALF_WIDTH &&
                   dx <= CATCH_HALF_WIDTH && ! (it.type == kind::COAL && _coal_cooldown > 0))
                {
                    if(it.type == kind::COAL)
                    {
                        hit_by_coal(it);
                    }
                    else if(it.type == kind::CLOCK)
                    {
                        it.state = item_state::FREE;
                        it.sprite.set_visible(false);
                        ++_clocks;
                        sb::sfx(bn::sound_items::sfx_point);
                        _lean_v += dx / CATCH_PUSH_DIVISOR;

                        if(add_time(CLOCK_SECONDS) > 0)
                        {
                            show_popup(it.x, ty - 14, "Clock! More time", sb::text_color::GREEN);
                        }
                    }
                    else if(_stack.full())
                    {
                        // No room: it bounces off.
                        it.state = item_state::TUMBLING;
                        it.vx = dx >= 0 ? 1 : -1;
                        it.speed = -1;
                        sb::sfx(bn::sound_items::sfx_bump);
                    }
                    else
                    {
                        it.state = item_state::FREE;
                        it.sprite.set_visible(false);
                        add_to_stack(it);
                    }

                    continue;
                }

                if(it.y >= GROUND_Y)
                {
                    it.y = GROUND_Y;

                    if(it.type == kind::COAL && it.bounces > 0)
                    {
                        // Storm coal bounces along the street, rolling a little to one side.
                        it.state = item_state::BOUNCING;
                        --it.bounces;
                        it.speed = -1.6;
                        it.vx = bn::fixed(sb::rand_range(4, 8)) / 10 * (sb::rand_range(0, 1) ? 1 : -1);
                        sb::sfx(bn::sound_items::sfx_bounce);
                    }
                    else
                    {
                        it.state = item_state::LANDED;
                        it.timer = 0;
                    }
                }

                it.sprite.set_position(it.x, it.y);
            }
        }

        // A lump of coal hit you (on the stack, on your head, or bouncing into you): the whole stack falls over
        // and the clock loses a few seconds.
        void hit_by_coal(item& it)
        {
            sb::sfx(bn::sound_items::sfx_coal);
            int dir = it.x >= top_x() ? -1 : 1;     // the stack falls away from where it hit
            it.state = item_state::TUMBLING;
            it.vx = -dir;
            it.speed = -1;
            it.bounces = 0;
            _shake_timer = 14;
            _coal_cooldown = COAL_COOLDOWN;
            ++_coal_hits;

            if(! _stack.empty())
            {
                BN_LOG("Gift Tower: coal knocked over a stack of ", _stack.size(), " at frame ", _play_frames);
                sb::sfx(bn::sound_items::sfx_crash);
                show_popup(_player_x + dir * 16, STACK_BASE_Y - 24, "Coal! Stack lost", sb::text_color::RED);
                spill(0, dir);
                SB_SHOT("catch_coal");
            }
            else
            {
                show_popup(_player_x, STACK_BASE_Y - 16, "Coal!", sb::text_color::RED);
            }

            take_time(def().coal_seconds);
        }

        // ---------------------------------------------------------------- effects and HUD
        void show_popup(bn::fixed x, int y, const bn::string_view& text, sb::text_color color)
        {
            _popup.set(clamp_fixed(x, -64, 64).integer(), y, text, color, sb::align::CENTER);
            _popup_timer = 60;
        }

        void hint(const bn::string_view& text, sb::text_color color)
        {
            _hint.set(0, -56, text, color, sb::align::CENTER);
            _hint_timer = 120;
        }

        // "+3s" / "-2s" on the HUD row, just left of the clock (lower down, Santa's red sleigh flies behind it).
        void time_popup(const bn::string_view& text, sb::text_color color)
        {
            _time_popup.set(TIME_POPUP_X, -72, text, color, sb::align::RIGHT);
            _time_popup_timer = 60;
        }

        void update_effects()
        {
            if(_popup_timer > 0 && --_popup_timer == 0)
            {
                _popup.clear();
            }

            if(_hint_timer > 0 && --_hint_timer == 0)
            {
                _hint.clear();
            }

            if(_time_popup_timer > 0 && --_time_popup_timer == 0)
            {
                _time_popup.clear();
            }

            if(_shake_timer > 0)
            {
                --_shake_timer;
                _bg.set_position(_shake_timer == 0 ? 0 : sb::rand_range(-2, 2), _shake_timer == 0 ? 0 : sb::rand_range(-2, 2));
            }
        }

        void update_hud()
        {
            if(_shown_score != _score)
            {
                _shown_score = _score;
                bn::string<24> text("Score ");
                text.append(sb::to_text(_score));
                _score_label.set(-114, -72, text, sb::text_color::WHITE);
            }

            int seconds = (_frames_left + 59) / 60;

            if(seconds != _shown_seconds)
            {
                _shown_seconds = seconds;
                bn::string<24> text("Time ");
                text.append(sb::to_text(seconds));
                _time_label.set(114, -72, text, seconds <= 10 ? sb::text_color::YELLOW : sb::text_color::WHITE,
                                sb::align::RIGHT);
            }

            // The stack's worth if you deliver it now.
            int n = _stack.size();

            if(n != _shown_stack)
            {
                _shown_stack = n;

                if(n == 0)
                {
                    _stack_label.clear();
                }
                else
                {
                    int base = 0;

                    for(const gift& g : _stack)
                    {
                        base += points_of(g.type);
                    }

                    bn::string<32> text("Stack ");
                    text.append(sb::to_text(n));
                    text.append(": ");
                    text.append(sb::to_text(base * height_bonus(n)));
                    _stack_label.set(0, -72, text, n >= 7 ? sb::text_color::YELLOW : sb::text_color::WHITE,
                                     sb::align::CENTER);
                }
            }
        }
    };

    int g_level_choice = 0;

    bool choose_level()
    {
        // Two lines in the empty sky left of the menu box (one line across the top ran over the sleigh).
        sb::label title, title2;
        title.set(-76, -58, "How busy", sb::text_color::WHITE, sb::align::CENTER);
        title2.set(-76, -45, "is Santa?", sb::text_color::WHITE, sb::align::CENTER);
        // Easy / Medium / Hard with the ornament locks and the next ornament goal (sb_ui.h).
        bool chosen = sb::level_menu(sb::GAME_CATCH, g_level_choice);
        sb::panel_clear();
        return chosen;
    }

    // The result box: score, deliveries, and the best score at every level. Returns true to play again.
    bool show_results(const catch_game& game)
    {
        // The record first, then the ornament: award_ornament() saves the tier and then waits on its banner,
        // so a power-off during the banner must not lose the record. (The banner plays the jingle: the
        // result box then doesn't.)
        bool record = game.score() > 0 &&
                      sb::submit_extra(CATCH_RECORD_SLOT + game.level(), game.score(), sb::player_character());
        bool banner = sb::award_ornament(sb::GAME_CATCH, game.level(), game.score()) > 0;

        if(! banner)
        {
            sb::play_jingle(record ? bn::music_items::jingle_record : bn::music_items::jingle_over);
        }

        // Everything fits in the box (rows 0..13) so the menu below (rows 14..19) doesn't cover it.
        sb::panel(3, 0, 24, 14);
        sb::label title, result, detail1, detail2, heading, lines[LEVEL_COUNT], record_label;
        title.set(0, -71, "Time's up!", sb::text_color::BLUE, sb::align::CENTER);

        bn::string<40> text(LEVELS[game.level()].name);
        text.append(": ");
        text.append(sb::to_text(game.score()));
        text.append(" points");
        result.set(0, -59, text, sb::text_color::DARK, sb::align::CENTER);

        bn::string<40> d1(sb::to_text(game.delivered()));
        d1.append(" presents in ");
        d1.append(sb::to_text(game.deliveries()));
        d1.append(game.deliveries() == 1 ? " trip" : " trips");
        detail1.set(0, -48, d1, sb::text_color::DARK, sb::align::CENTER);

        bn::string<40> d2("Tallest ");
        d2.append(sb::to_text(game.best_stack()));
        d2.append("  Bonus time +");
        d2.append(sb::to_text(game.bonus_seconds()));
        d2.append("s");
        detail2.set(0, -37, d2, sb::text_color::DARK, sb::align::CENTER);
        heading.set(0, -24, "{ Best scores {", sb::text_color::RED, sb::align::CENTER);

        for(int l = 0; l < LEVEL_COUNT; ++l)
        {
            bn::string<40> best(LEVELS[l].name);
            best.append(":  ");
            int value = sb::extra_score(CATCH_RECORD_SLOT + l);

            if(value > 0)
            {
                best.append(sb::to_text(value));
                best.append("  ");
                best.append(sb::extra_name(CATCH_RECORD_SLOT + l));
            }
            else
            {
                best.append("---");
            }

            lines[l].set(-72, -12 + l * 11, best, l == game.level() ? sb::text_color::BLUE : sb::text_color::DARK);
        }

        for(int t = 0; t < 50; ++t)
        {
            if(record && t % 20 == 0)
            {
                record_label.set(0, 22, "{ NEW RECORD! {", sb::text_color::YELLOW, sb::align::CENTER);
            }

            sb::update();
        }

        SB_SHOT("catch_results");

        if(record)
        {
            sb::sfx(bn::sound_items::sfx_record);
        }

        constexpr bn::string_view items[] = { "Play again", "Back to map" };
        int choice = sb::menu(8, 14, items, 0, true);
        sb::panel_clear();
        return choice == 0;
    }

    bn::string<16> record_value_text(int value)
    {
        return sb::to_text(value);
    }
}

// The best record shown on the map, the intro and the high score list (sb_games.h: game_info::best_text):
// the hardest level with a score, e.g. "Hard 860 by Adam".
bn::string<40> sb::catch_best_text(bool compact)
{
    static constexpr const char* names[] = { "Easy", "Medium", "Hard" };
    return level_record_text(CATCH_RECORD_SLOT, LEVEL_COUNT, names, record_value_text, compact);
}

void sb::catch_run()
{
    // Shown on the start screen (scroll with Up/Down) and in the pause menu. '#' = heading.
    static constexpr bn::string_view howto[] = {
        "#Build a tower",
        "< > walk. Catch Santa's",
        "presents on top of the",
        "stack in your arms.",
        "Gift 10  Big 25  { 100",
        "",
        "#Deliver",
        "The sleigh lands at a",
        "new spot on the street",
        "and waits until its bar",
        "runs out. Press A next",
        "to it to cash in your",
        "stack. Taller = more:",
        "3 presents x2, 5 x3,",
        "7 x4, 9 or 10 x5!",
        "",
        "#Time",
        "Every delivery wins a",
        "few seconds back (more",
        "for tall stacks), and so",
        "does a clock present.",
        "What's still in your",
        "arms at the end is lost.",
        "",
        "#Don't let it fall",
        "Moving makes the stack",
        "wobble: step under the",
        "lean. Hold B to walk",
        "gently. Lean too far and",
        "the top presents fall.",
        "",
        "#Watch out for coal",
        "Coal knocks your whole",
        "stack over and costs",
        "time. In a coal storm it",
        "falls fast and bounces!",
    };

    bn::bg_palettes::set_transparent_color(bn::color(4, 5, 12));

    {
        catch_game g;
        g.show_idle();
        play_music(bn::music_items::catch_song);
        fade_in();

        if(game_intro(GAME_CATCH, howto))
        {
            while(choose_level())
            {
                g.reset(g_level_choice);
                bool quit = false;

                while(true)
                {
                    bool playing = g.update();
                    sb::update();

                    if(bn::keypad::start_pressed() && playing)
                    {
                        g.set_hud_visible(false);
                        bool leave = game_pause();
                        g.set_hud_visible(true);

                        if(leave)
                        {
                            quit = true;
                            break;
                        }
                    }

                    if(! playing)
                    {
                        break;
                    }
                }

                if(quit)
                {
                    break;
                }

                g.log_summary();
                g.end_pause();
                g.clear_hud();

                if(! show_results(g))
                {
                    break;
                }

                play_music(bn::music_items::catch_song);
            }
        }

        fade_out();
        g.clear_hud();
    }

    panel_clear();
}
