// Gingerbread Jump (Gingerbread Jump until decisions 0092 and 0093; 0021, 0027, 0035): an endless jumper. Your character bounces
// by themselves from platform to platform, up out of the gingerbread house (it was Santa's workshop), past the town's rooftops, through the clouds and on into
// the stars. Left/Right steers (off one side of the playfield, back on the other); that's all the controls.
// Fall off the bottom of the screen and the climb is over: the record is the best height in metres.
//
//   * Platforms: candy-cane bars (each place has its own), candy trains and flying sleds that move, cracked cookies
//     (or another one-jump block: they break after one jump, decision 0081), jack-in-the-box springs (a big jump) and,
//     now and then, a gingerbread rocket that tows you a long way up (a reindeer before decision 0101).
//   * No toys to dodge and nothing to throw (decision 0027): the climb gets harder through the platforms alone.
//     Higher up the gaps grow, more platforms move (and faster), more of the in-between ones break, and the
//     spare shelves that catch a missed jump thin out.
//   * Zoomed out (decision 0027): the world is drawn at about 3/4 of the old size (smaller platforms, the
//     character scaled to 3/4) and the camera keeps you low on the screen, so you see about 90 px above your
//     feet at the top of a bounce (over two of the biggest gaps). Since decision 0035 the bounce is 69 px (was 52).
//   * The playfield is the middle 144 px of the screen; the side panels show the height, the next ornament and
//     the best. There is always a platform you can reach: two bounceable platforms that stay are never more than
//     MAX_GAP apart (one bounce is about JUMP_HEIGHT).
//
// Ornaments: by height at any time (like Jingle Flap's score), report_result(GAME_CLIMB, 0, metres). The goal
// numbers live in sb_progress.cpp (the integrator sets them). Record: the game's best score slot, in metres
// (submit_score(GAME_CLIMB, ...), decision 0021).
//
// Prototype variant climb_feel (sb_variants.h, dev ROM): A Normal, B Snappy (heavier, faster), C Floaty. All three
// bounce the same height, so the level is the same.
//
// Round 7 (decision 0041): the clouds and above are a bit fairer; the rocket lets you go high on the screen over
// a band of easy shelves; after the clouds come the Aurora, the Moon (a floaty bounce, same height) and the North
// Star (star platforms that bob). (Round 7's family at the side panels' windows was taken out again in round 8,
// decision 0046: too distracting.)
//
// Round 9 (decision 0062): every place (level) is 200 m tall and the ornaments are at 200 / 400 / 600 m, the end of
// the workshop, the rooftops and the clouds. The Aurora's wind is gone. Each place has its own platforms (toy
// shelves, snowy roofs, rainbows, ice, moon rock, gold stars), cookies are a bit rarer (none
// in the clouds since decision 0077), and a rocket always stands on top of a shelf.
//
// v0.6.1 (decision 0062, Adam's playtest): no more cloud puffs at all, and the cookies (gingerbread, including the
// "twins" level with a chain platform) no longer break under you with no bounce: you land and jump off once, then
// it bursts into crumbs (crack, burst, halves falling, crumbs, and the sfx_crumble crunch). A cookie shows a bold
// crack, so you can tell before you land (its little shiver went again in decision 0081).
//
// Decision 0081: the cookies stay in the workshop and on the rooftops. Each place above the clouds has its own
// one-jump block (thin ice, moon cheese, a comet) and its own mix of small and normal shelves (decision 0088: no wide ones any more).
// Everything about a place is one row of PLACES: move, add or take out a row to change the order of the climb.
//
// Decision 0082: the Stars are gone, so the North Star starts at 1000 m. The first time anyone gets there a big moment
// plays and a little gingerbread man joins (climb_gift.h); in every climb from then on it catches you once.
//
// Test switches: SBT_CLIMB_BOT=1..3 (weak / average / strong bot, plays run after run, logs each height; use it
// with SBT_CORE_GAME=3), SBT_CLIMB_BOT=4 (the sweep: every bot from every place, 200 m each, logs who gets there),
// SBT_CLIMB_START=<metres> (start that high). SBT_CLIMB_BABY=0|1, SBT_CLIMB_FALLS=<n> (the gingerbread
// man off / on, and n forced falls). Dev ROM: Up / Down on "Get ready" picks the place you start at, or the 1000 m
// gift, and L the gingerbread man on / off (nothing is saved from such a climb), R during a climb calls a rocket.
// Art: tools/art/make_climb.py -> graphics/climb/. Music: catch_song.
#include <initializer_list>

#include "bn_assert.h"
#include "bn_bg_palettes.h"
#include "bn_blending.h"
#include "bn_color.h"
#include "bn_fixed.h"
#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_optional.h"
#include "bn_regular_bg_item.h"
#include "bn_regular_bg_ptr.h"
#include "bn_span.h"
#include "bn_sprite_affine_mat_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_vector.h"

#include "bn_music_items.h"
#include "bn_regular_bg_items_climb_bg_aurora.h"
#include "bn_regular_bg_items_climb_bg_clouds.h"
#include "bn_regular_bg_items_climb_bg_moon.h"
#include "bn_regular_bg_items_climb_bg_north.h"
#include "bn_regular_bg_items_climb_bg_roofs.h"
#include "bn_regular_bg_items_climb_bg_shop.h"
#include "bn_regular_bg_items_climb_frame.h"
#include "bn_sound_item.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_climb_breaks.h"
#include "bn_sprite_items_climb_perch.h"
#include "bn_sprite_items_climb_platforms.h"
#include "bn_sprite_items_climb_spring.h"
#include "bn_sprite_items_climb_sprinkles.h"
#include "bn_sprite_items_climb_tow_rocket.h"
#include "bn_sprite_items_world_ornaments.h"

#include "climb_gift.h"
#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_controls.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_scores.h"
#include "sb_text.h"
#include "sb_ui.h"
#include "sb_variants.h"

namespace
{
    using bn::fixed;

    // ------------------------------------------------------------------------------------------ the playfield
    // World coordinates: x as on screen (0 = the middle), y = height in pixels, UP is positive. The camera `cam`
    // is the height at the middle of the screen, so a thing at height y is drawn at screen y = cam - y.
    //
    // Zoomed out (decision 0027): everything is drawn at about 3/4 of the stage 3 size. The character sprite is
    // scaled by ZOOM, the platforms are drawn 24 px wide (were 30), a bounce is 52 px (was 68; 69 since decision 0035) and a metre is
    // 7.5 px (was 10), so the heights in metres, and the goals, mean about the same climb as before.
    constexpr int FIELD_HALF = 72;          // the playfield is x -72..71 (144 px); the side panels cover the rest
    constexpr int FIELD_W = FIELD_HALF * 2;
    constexpr int REBASE_AT = 1024;         // every 1024 px of climb, all heights move down by it (bn::fixed stays small)
    constexpr fixed ZOOM = 0.75;            // the character sprite's scale

    // The height shown is in metres: 2 metres every 15 px (7.5 px each).
    constexpr int metres_of_px(int px)
    {
        return px * 2 / 15;
    }

    constexpr int px_of_metres(int m)
    {
        return m * 15 / 2;
    }

    // ------------------------------------------------------------------------------------------ feel
    // How the bounce feels (variant climb_feel). Every row bounces about JUMP_HEIGHT px (bounce^2 / 2 gravity):
    // the level generator is built on that. Speeds in px/frame, accelerations in px/frame^2. Stage 4 made every
    // bounce gentler (decision 0027): Normal took about 0.97 s up and down (was 0.83 s), and the steering is scaled
    // down with the zoom (about 0.85x), so it feels the same against the smaller world. Round 5 (decision 0035)
    // made the bounce about a third higher in two steps of about 15% (69 px, was 52) and only about 7% longer
    // (Normal 1.03 s, was 0.97 s), so the gentle timing stays; the spring still lifts SPRING_HEIGHT.
    struct feel
    {
        fixed gravity, bounce, spring, max_fall;
        fixed max_vx, accel, friction;
    };

    constexpr feel FEELS[] = {
        { 0.1436, 4.45, 6.227, 4.84, 2.1, 0.38, 0.26 },   // A Normal: a bounce takes about 1.03 s
        { 0.1858, 5.064, 7.083, 5.52, 2.4, 0.51, 0.38 },  // B Snappy: heavier and quicker (0.91 s)
        { 0.11074, 3.909, 5.468, 4.29, 1.9, 0.30, 0.19 }, // C Floaty: lighter and slower (1.18 s)
    };
    static_assert(sizeof(FEELS) / sizeof(FEELS[0]) == sb::variant_option_count(sb::variant_id::CLIMB_FEEL));

    constexpr int JUMP_HEIGHT = 69;         // a normal bounce lifts the feet this high (all feels; 52 before 0035)
    constexpr int SPRING_HEIGHT = 135;      // a jack-in-the-box: about 18 m
    constexpr int FOOT_HALF = 6;            // landing reach either side of the feet's middle (to the scaled body's edge and a pixel more)
    constexpr int BODY_H = 18;              // the (scaled) character's height above the feet, for the rocket
    constexpr int CAM_FEET = 10;            // rising, the camera keeps the feet at or below screen y +10 (low on
                                            // the screen, so you see far up; the platform you bounced from stays
                                            // on screen: at most 10 + 69 = 79 px below the middle; 24 before 0035)
    constexpr int BOOST_FRAMES = 120;       // the rocket tows you up for 2 s ...
    constexpr fixed BOOST_SPEED = 5.25;     // ... at this speed (630 px, about 84 m)
    // Round 7 (decision 0041): while the rocket tows you, and while you coast up after it lets go, the camera
    // rises a little slower than you until your feet are CAM_TOW px above the middle of the screen (CAM_FEET is
    // below it), so at the top of the coast you see about 108 px below you (was 70) and have time to pick a
    // shelf. From your next landing the camera catches up gently. The shelves round where you drop are easy
    // (CATCH_BELOW .. CATCH_ABOVE round the top of the coast): plain shelves, small gaps and a spare in half of them.
    constexpr int CAM_TOW = -28;
    constexpr fixed CAM_TOW_RATE = 0.8;     // the camera's speed while it lets you ride up, as a share of yours
    constexpr fixed CAM_CATCH_UP = 1.5;     // after the drop, how much faster than you it may rise to catch up
    constexpr int CATCH_BELOW = 140, CATCH_ABOVE = 16;
    constexpr int CATCH_GAP = 28;         // (26 before decision 0077)
    constexpr int CATCH_SPARE_PCT = 50;     // a spare in half of those gaps (every gap before decision 0077)

    // The gingerbread rocket (decision 0101; a reindeer before that, so older decisions call it one. Not the white
    // rockets that slide on the Moon: those are platforms, F_ROCKET).
    // Where and how often a rocket turns up (follow-up to decision 0041: more often, and not on a fixed rhythm).
    // After one, the next can't come for ROCKET_SPACE_MIN..MAX m (a new random spacing each time; it was always
    // 250 m), then each plain chain shelf has a ROCKET_PCT % chance (was 4). The tow itself (BOOST_FRAMES x
    // BOOST_SPEED) is unchanged.
    // Round 9 (decision 0062, Adam: they should sit on the platforms so they're easy to get): it stands on top of
    // that shelf, in the middle, its fins on the surface (it used to hover up to 36 px to the side and 40 px up).
    // Land anywhere on the shelf's middle and you touch it; you usually touch it on the way down already.
    constexpr int ROCKET_FIRST = 120;       // none in the first part of the workshop
    constexpr int ROCKET_SPACE_MIN = 150, ROCKET_SPACE_MAX = 230;
    constexpr int ROCKET_PCT = 6;
    constexpr int ROCKET_STAND = 8;         // its middle above the shelf's surface (the standing frames' fins are
                                            // on row 24 of the 32x32 sprite, 8 px below its middle)
    constexpr int ROCKET_TOUCH_X = 15;      // you touch it within this many px of its middle (its body is 26 wide)
    // The touch test in collide(): the feet within 8 px above its middle and BODY_H + 10 below it. Standing on a
    // shelf, it's touched by feet anywhere from the surface up to 16 px above it.
    static_assert(ROCKET_STAND <= 8 + BODY_H, "a rocket on a shelf must be touched by feet on that shelf");

    // ------------------------------------------------------------------------------------------ the level
    // The "chain": a line of platforms you can bounce on that stay (shelves and movers), each at most MAX_GAP above
    // the one before. Cookies (gone once used) and the spare shelves between them are never part of it. A platform
    // whose surface goes below the bottom of the screen is gone: nothing solid you can't see.
    // The gaps grow with the height (metres m) from 12-21 px at the start to 28-40 px from 400 m on.
    constexpr int MAX_GAP = 40;
    // High above the North Star the gaps grow past that (decision 0088, north_step()), up to this between the middles
    // of two bobbing stars. Still always possible: a bounce lifts you 69 px, and at full speed you steer about 90 px
    // before you drop to a surface 52 px up (46 plus both bobs), while nothing is more than 72 px round the wrap.
    constexpr int NORTH_MAX_GAP = 46;
    static_assert(MAX_GAP <= JUMP_HEIGHT - 12, "the chain must stay reachable with room to spare");
    static_assert(CAM_FEET + JUMP_HEIGHT < 80, "the platform you bounced from must stay on screen");
    constexpr int PLATFORM_HALF = 12;       // a normal platform's surface is 24 px wide
    // The shelves' sizes (decision 0081): 16, 24 and 48 px wide, as drawn (make_climb.py's SMALL, NORMAL and WIDE).
    // WIDE is only the golden perch now (decision 0088, Adam: the wide shelves made the game too easy).
    // Movers and one-jump blocks are always NORMAL; a jack-in-the-box or a rocket never stands on a SMALL one.
    enum shelf_size : uint8_t { SMALL, NORMAL, WIDE };
    constexpr int SIZE_HALF[] = { 8, PLATFORM_HALF, 24 };

    // The furthest a platform of that size goes from the middle of the playfield.
    constexpr int edge_of(shelf_size size)
    {
        return FIELD_HALF - SIZE_HALF[size] - 1;
    }

    constexpr int SPRING_TOP = 9;           // a shut jack-in-the-box's lid, above its platform's surface (it
                                            // matches the art: climb_spring's lid band, drawn 16 px up)
    constexpr int SPRING_HALF = 5;
    // A chain shelf with a jack-in-the-box is at most this far above the last one, so the lid (SPRING_TOP higher than
    // the shelf) is as easy to catch as the biggest plain gap is to land on.
    constexpr int SPRING_MAX_GAP = 35;
    static_assert(SPRING_MAX_GAP + SPRING_TOP <= JUMP_HEIGHT - 8, "a jack-in-the-box's lid must stay catchable");
    constexpr int SURFACE_ROW = 4;          // the platform frames' surface row (make_climb.py)

    // Round 7 (decision 0041): the gaps stop growing a little sooner (at most 26-36 px, was 28-40 from 400 m), so
    // the clouds and above are a bit less sparse. MAX_GAP stays the promise.
    constexpr int GAP_MIN_TOP = 26, GAP_MAX_TOP = 36;
    static_assert(GAP_MAX_TOP <= MAX_GAP);

    int gap_min(int m)
    {
        return bn::min(12 + m * 4 / 100, GAP_MIN_TOP);
    }

    int gap_max(int m)
    {
        return bn::min(21 + m * 5 / 100, GAP_MAX_TOP);
    }

    // Platform frames (climb_platforms). A wide shelf is two frames side by side; the stars' second twinkle follows
    // the first.
    enum platform_frame
    {
        F_SHELF, F_SHELF_SNOW, F_GINGER, F_GINGER_CRACK, F_GINGER_BROKEN, F_GINGER_BURST, F_CRUMBS, F_TRAIN, F_TRAIN_2,
        F_SLED, F_SLED_2, F_FLOOR, F_ICE, F_MOON_ROCK, F_STAR, F_STAR_2, F_ROCKET, F_ROCKET_2,
        F_ROOF, F_RAINBOW, F_PLANE, F_PLANE_2,     // round 9 (decision 0062): each place's own platforms
        F_ICE_SMALL, F_ICE_WIDE, F_ICE_WIDE_R, F_MOON_SMALL, F_MOON_WIDE, F_MOON_WIDE_R,    // 0081
        F_STAR_SMALL, F_STAR_SMALL_2, F_STAR_WIDE, F_STAR_WIDE_R, F_STAR_WIDE_2, F_STAR_WIDE_2_R
    };

    // The one-jump blocks: you jump off it once and it breaks (v0.6.1, decision 0062; a block per place since 0081).
    // All are 24 px wide and drawn cracked right through. Five frames each, in the same order: whole, cracking,
    // broken, bursting, the last bits.
    struct break_block
    {
        const char* name;                   // (for the dev log)
        const bn::sprite_item* item;
        int first;                          // its first frame
        fixed fall;                         // how fast the bits fall (px/frame^2)
        const bn::sound_item* sound;
        fixed pitch;                        // ... and its speed (1 = as recorded)
    };

    constexpr break_block COOKIE = { "cookie", &bn::sprite_items::climb_platforms, F_GINGER, 0.125,
                                     &bn::sound_items::sfx_crumble, 1 };
    // Shatters; the splinters drop fast.
    constexpr break_block THIN_ICE = { "thin ice", &bn::sprite_items::climb_breaks, 0, 0.16,
                                       &bn::sound_items::sfx_crumble, 1.6 };
    // Crumbles into dust that drifts down slowly (the Moon's low gravity).
    constexpr break_block MOON_CHEESE = { "moon cheese", &bn::sprite_items::climb_breaks, 5, 0.04,
                                          &bn::sound_items::sfx_crumble, 0.7 };
    // Bursts into stardust that hangs in the air. (It was the Stars' block: decision 0082.)
    constexpr break_block COMET = { "comet", &bn::sprite_items::climb_breaks, 10, 0.02,
                                    &bn::sound_items::sfx_hb_perfect, 0.8 };

    constexpr fixed BREAK_VOLUME = 0.7;     // as sb::sfx(), which can't change the pitch

    // A block breaking, by frames since you jumped off it (platform::state).
    constexpr int BREAK_CRACK_END = 3, BREAK_BURST_END = 9, BREAK_HALVES_END = 27, BREAK_BITS_END = 44;

    int break_frame(const break_block& block, int state)
    {
        int stage = state == 0 ? 0 : state <= BREAK_CRACK_END ? 1 : state <= BREAK_BURST_END ? 3 :
                    state <= BREAK_HALVES_END ? 2 : 4;
        return block.first + stage;
    }

    // What a shelf looks like in each size (the first frame), or NO_SIZE: that place doesn't have it.
    constexpr int NO_SIZE = -1;

    struct shelf_look
    {
        int frame[3];       // by shelf_size
    };

    // ------------------------------------------------------------------------------------------ the places
    // The climb, from the bottom up: one row per place, each ZONE_HEIGHT m tall (round 9, decision 0062); the last
    // one goes on for ever. Everything about a place is in its row, and nothing else in the code names a place or
    // knows the order: to change the climb, move, add or take out rows (decision 0081). (The ornaments, in
    // sb_progress.cpp, are by height: 200, 400 and 600 m, the tops of the first three.)
    // BY_HEIGHT: the number comes from the height instead (gap_min() .. twin_pct() below).
    constexpr int BY_HEIGHT = -1;

    struct place
    {
        const char* name;                       // the banner
        bn::color sky;
        const bn::regular_bg_item* backdrop;
        shelf_look shelf;                       // stays put
        int mover;                              // slides side to side (two frames)
        const break_block* block;               // one jump, then it breaks; nullptr = none here
        int small_pct = 0;                      // how many shelves are small (the rest are normal)
        int gap_lo = BY_HEIGHT, gap_hi = BY_HEIGHT;             // px up to the next chain platform
        int movers = BY_HEIGHT;                 // % of chain platforms that move
        int spares = BY_HEIGHT;                 // % of gaps with a spare shelf
        bool floaty = false;                    // a floaty bounce, the same height (FLOATY_GRAVITY)
        bool bobs = false;                      // the shelves bob up and down (BOB_AMP) and twinkle
    };

    constexpr place PLACES[] = {
        {
            .name = "Gingerbread", .sky = bn::color(9, 5, 4), .backdrop = &bn::regular_bg_items::climb_bg_shop,
            .shelf = { { NO_SIZE, F_SHELF, NO_SIZE } }, .mover = F_TRAIN, .block = &COOKIE
        },
        {
            .name = "Rooftops!", .sky = bn::color(3, 4, 9), .backdrop = &bn::regular_bg_items::climb_bg_roofs,
            .shelf = { { NO_SIZE, F_ROOF, NO_SIZE } }, .mover = F_SLED, .block = &COOKIE
        },
        // The clouds (decision 0077, Adam: too few platforms, and a cookie makes no sense up there): no blocks, a
        // spare rainbow in nearly half the gaps (55% in 0077; 0081: "just a little bit less"), smaller gaps and
        // fewer movers. Decision 0088: a tiny bit harder (gaps 24-32, 30% movers and 45% spares before).
        {
            .name = "Clouds!", .sky = bn::color(4, 7, 15), .backdrop = &bn::regular_bg_items::climb_bg_clouds,
            .shelf = { { NO_SIZE, F_RAINBOW, NO_SIZE } }, .mover = F_PLANE, .block = nullptr,
            .gap_lo = 25, .gap_hi = 33, .movers = 33, .spares = 38
        },
        // Sheets of ice and short shards.
        {
            .name = "Aurora!", .sky = bn::color(1, 3, 5), .backdrop = &bn::regular_bg_items::climb_bg_aurora,
            .shelf = { { F_ICE_SMALL, F_ICE, F_ICE_WIDE } }, .mover = F_SLED, .block = &THIN_ICE,
            .small_pct = 40, .movers = 38, .spares = 40
        },
        // Rocks, nearly half of them tiny.
        {
            .name = "The Moon: floaty!", .sky = bn::color(1, 1, 4), .backdrop = &bn::regular_bg_items::climb_bg_moon,
            .shelf = { { F_MOON_SMALL, F_MOON_ROCK, F_MOON_WIDE } }, .mover = F_ROCKET, .block = &MOON_CHEESE,
            .small_pct = 45, .gap_lo = 26, .gap_hi = 35,
            .floaty = true
        },
        // Small and normal stars. It goes on for ever and gets a little harder every NORTH_STEP_M (decision 0088:
        // north_step()); these are the numbers at 1000 m.
        {
            .name = "North Star!", .sky = bn::color(1, 1, 4), .backdrop = &bn::regular_bg_items::climb_bg_north,
            .shelf = { { F_STAR_SMALL, F_STAR, F_STAR_WIDE } }, .mover = F_ROCKET, .block = &COMET,
            .small_pct = 25, .gap_lo = 24, .gap_hi = 31, .movers = 32, .spares = 40,
            .bobs = true
        },
    };
    constexpr int ZONE_COUNT = sizeof(PLACES) / sizeof(PLACES[0]);
    constexpr int ZONE_HEIGHT = 200;

    constexpr bool places_ok()
    {
        for(const place& p : PLACES)
        {
            // Every place needs a normal shelf (the start, the rocket's drop), a look for each size it uses, and
            // gaps within the promise.
            if(p.shelf.frame[NORMAL] < 0 || (p.small_pct > 0 && p.shelf.frame[SMALL] < 0) ||
               p.small_pct > 100 || p.gap_hi > MAX_GAP)
            {
                return false;
            }
        }

        return true;
    }

    static_assert(places_ok());

    constexpr int zone_start(int zone)
    {
        return zone * ZONE_HEIGHT;
    }

    constexpr int zone_of(int metres)
    {
        return bn::clamp(metres / ZONE_HEIGHT, 0, ZONE_COUNT - 1);
    }

    constexpr const place& place_at(int metres)
    {
        return PLACES[zone_of(metres)];
    }

    // The North Star gets harder the higher you go (decision 0088): every NORTH_STEP_M m above its start the gaps grow,
    // the spares and one-jump extras thin out and more stars are small, up to NORTH_STEPS (2600 m), where it stays:
    // one or two platforms in reach at a time, sometimes only round the edge of the screen, but never out of reach.
    // From the first step on there are also stretches of one kind: all small stars, all movers, and from the second
    // step all one-jump comets.
    constexpr int NORTH_STEP_M = 200;
    constexpr int NORTH_STEPS = 8;

    constexpr int north_step(int metres)
    {
        return bn::clamp((metres - zone_start(ZONE_COUNT - 1)) / NORTH_STEP_M, 0, NORTH_STEPS);
    }

    constexpr int NORTH_GAP_LO_TOP = 36, NORTH_GAP_HI_TOP = NORTH_MAX_GAP;     // the gaps at the last step
    constexpr int NORTH_SPARES_TOP = 8;         // % of gaps with a spare shelf at the last step
    constexpr int NORTH_SMALL_TOP = 45;         // % of small stars at the last step
    constexpr int COMET_GAP_LO = 26, COMET_GAP_HI = 34;     // a stretch of comets: you get one try at each jump, so
                                                // never far up (but over 21 px: the last one is off the screen)
    constexpr int COMET_REACH = 56;             // ... nor far to the side

    // From `from` at the first step to `to` at the last.
    constexpr int north_mix(int step, int from, int to)
    {
        return from + (to - from) * step / NORTH_STEPS;
    }

    enum class stretch : uint8_t { MIXED, SMALLS, MOVERS, COMETS };

    // A floaty place (the Moon): gravity x0.7 and the bounce x0.837 (the square root), so every bounce is as high as
    // anywhere else (the level and both promises stay the same) but takes about 20% longer. The choice is made at
    // each bounce, so a jump never changes height half way.
    constexpr fixed FLOATY_GRAVITY = 0.7;
    constexpr fixed FLOATY_SPEED = 0.8367;

    // A bobbing place (the North Star): its shelves bob BOB_AMP px up and down every 2 s. Chain gaps there are at most
    // MAX_GAP - 2 x BOB_AMP between their middles, so they're never more than MAX_GAP apart.
    constexpr int BOB_AMP = 3;

    constexpr int ZONE_FADE = 24;           // frames to fade the old backdrop out (and as many for the new one in)

    enum platform_kind : uint8_t
    {
        SHELF,      // stays put
        MOVER,      // a toy train or a sled, sliding side to side
        BREAKS,     // the place's one-jump block (break_block): one bounce, then it breaks
    };

    // Sort layers: all game sprites are at BG priority 2 (in front of the backdrop, behind the side panels at 1).
    constexpr int Z_PLAYER = 0, Z_ROCKET = 1, Z_SPRING = 2, Z_PLATFORM = 3, Z_TRAIL = 4;
    constexpr int SPRITE_PRIORITY = 2;

    // Distance from a to b along x, the short way round the wrapping playfield (-72..71).
    fixed wrap_dx(fixed a, fixed b)
    {
        fixed d = b - a;

        while(d >= FIELD_HALF)
        {
            d -= FIELD_W;
        }

        while(d < -FIELD_HALF)
        {
            d += FIELD_W;
        }

        return d;
    }

    fixed wrap_x(fixed x)
    {
        while(x >= FIELD_HALF)
        {
            x -= FIELD_W;
        }

        while(x < -FIELD_HALF)
        {
            x += FIELD_W;
        }

        return x;
    }

    struct platform
    {
        bn::sprite_ptr sprite;
        bn::optional<bn::sprite_ptr> spring;
        bn::optional<bn::sprite_ptr> right;     // a wide shelf's right half
        fixed x, y;             // middle of the surface, and its height
        fixed prev_y;           // the surface last frame (a bobbing star moves)
        fixed base_y;           // the North Star's bobbing stars: the middle of the bob (y moves round it)
        int bob = -1;           // ... and where in the bob it starts (degrees), or -1 = it doesn't bob
        fixed vx = 0;           // movers
        int state = 0;          // a one-jump block: frames since you jumped off it and it started to break (0 = whole)
        int spring_dx = 0;      // the jack-in-the-box's place on the shelf
        int spring_pop = 0;     // frames it stays open
        platform_kind kind = SHELF;
        shelf_size size = NORMAL;
        const break_block* block = nullptr;     // BREAKS: which one
        bool has_spring = false;
        bool chain = false;     // part of the reachable line (for the bot and the checks)
        int look = 0;           // the frame (by place)
        bool perch = false;     // the golden ledge the gingerbread man sets you down on (climb_perch, PERCH_HALF wide)
    };

    struct tow_rocket
    {
        bn::sprite_ptr sprite;
        fixed x, y;             // middle
        int t = 0;
        bool towing = false;
        bool leaving = false;
        bool seen = false;      // it has come on screen (the dev log's shot)
        fixed base_y = 0;       // standing on a bobbing North Star: the middle of its bob ...
        int bob = -1;           // ... and the star's place in it (as platform::bob), or -1 = it doesn't bob
        bool standing = false;  // on its shelf, waiting for you (round 9)
        fixed grab_x = 0, grab_y = 0;   // towing: how far it still is from your hands
    };

    // What the rocket leaves behind it while it tows you.
    struct sprinkle
    {
        bn::sprite_ptr sprite;
        fixed x, y;
        int t = 0;
    };

    constexpr int SPRINKLE_FRAMES = 30;

    constexpr int ORNAMENT_POPUP_FRAMES = 110;
    constexpr const char* ORNAMENT_POPUPS[3] = { "{ BRONZE! {", "{ SILVER! {", "{ GOLD! {" };

    // What the player (or the bot) presses this frame. (A only starts the climb from "Get ready".)
    struct input
    {
        bool left = false, right = false, go = false, start = false;
    };

    // ------------------------------------------------------------------------------------------ the gingerbread man
    // Decision 0082 (climb_gift.h): the first time anyone reaches GIFT_M, the big moment plays and the gingerbread man
    // joins (saved at once, shared by everyone). It's there in every climb from then on, and the first time you fall
    // off the bottom it catches you: CATCH_DIVE frames to get under you, CATCH_CARRY to carry you up, then CATCH_CALM
    // standing on a safe platform before you bounce on. Once per climb.
    constexpr int GIFT_M = 1000;
    constexpr int ZONE_NORTH = ZONE_COUNT - 1;      // the last place, for ever
    [[maybe_unused]] constexpr int GIFT_STOP_M = GIFT_M - 15;       // the dev ROM's "1000 m gift" starts here
    static_assert(GIFT_M == zone_start(ZONE_NORTH), "the moment opens the North Star");
    constexpr int CATCH_AT = 92;            // the feet this far below the middle of the screen: you've fallen (12 px out)
    constexpr int CATCH_DIVE = 16, CATCH_CARRY = 66, CATCH_CALM = 44;
    constexpr int PERCH_HALF = SIZE_HALF[WIDE];
    constexpr int PERCH_GAP = 26;           // a perch is made this far below a platform that's easy to reach from it
    // A platform to be set down on is this far below the middle of the screen (the next ones are well in view).
    constexpr int SAFE_LOW = 48, SAFE_HIGH = 6;

    // ============================================================================================== the game
    class climb_game
    {
    public:
        climb_game() :
            _backdrop(PLACES[0].backdrop->create_bg(8, 48)),
            _frame(bn::regular_bg_items::climb_frame.create_bg(8, 48)),
            _mat(bn::sprite_affine_mat_ptr::create()),
            _player(sb::character_sprite(sb::player_character()).create_sprite(0, 0, sb::FRAME_DOWN)),
            _player_wrap(sb::character_sprite(sb::player_character()).create_sprite(0, 0, sb::FRAME_DOWN))
        {
            _backdrop.set_priority(3);
            _frame.set_priority(1);

            for(bn::sprite_ptr* s : { &_player, &_player_wrap })
            {
                s->set_bg_priority(SPRITE_PRIORITY);
                s->set_z_order(Z_PLAYER);
                s->set_affine_mat(_mat);
            }

            _player_wrap.set_visible(false);
            _feel = FEELS[sb::variant(sb::variant_id::CLIMB_FEEL)];
            reset();
        }

        // A new climb: back on the gingerbread floor.
        void reset()
        {
            _platforms.clear();
            _rocket.reset();
            _sprinkles.clear();
            _moment.reset();
            _moment_played = false;
            _fumble_left = false;
            _baby.clear();
            _gotcha.clear();
            _gotcha_t = 0;
            _floor.clear();
            _feel = FEELS[sb::variant(sb::variant_id::CLIMB_FEEL)];
            _grav = _feel.gravity;
            _max_fall = _feel.max_fall;
            _tow_cam = false;
            _cam_catchup = false;
            _catch_lo = -100000;
            _catch_hi = -100000;
            _origin = 0;
            _x = 0;
            _y = 0;
            _vx = 0;
            _vy = 0;
            _cam = 56;
            _facing = 1;
            _squash = 0;
            _boost = 0;
            _flip = 0;
            _best_px = 0;
            _shown_metres = -1;
            _phase = phase::READY;
            _fall_t = 0;
            _frames = 0;
            _springs = 0;
            _boosts = 0;
            _blocks_broken = 0;
            _last_rocket_m = 0;
            _rocket_space = sb::rand_range(0, ROCKET_SPACE_MAX - ROCKET_SPACE_MIN);
            _gen_y = 0;
            _gen_x = 0;
            _gen_size = NORMAL;
            _stretch = stretch::MIXED;
            _stretch_left = 0;
            _zone = 0;
            _zone_fade = 0;
            _next_zone = 0;
            _notice_t = 0;
            _popup_t = 0;
            _popped_tier = sb::progress::earned_tier(sb::GAME_CLIMB);
            _mat_sx = -1;
            _mat_sy = -1;
            _mat_angle = -1;
            _mat_flip = 0;
            _notice.clear();
            _popup.clear();
            _backdrop.set_item(*PLACES[0].backdrop);
            _backdrop.set_blending_enabled(false);
            bn::bg_palettes::set_transparent_color(PLACES[0].sky);
            _floor_alive = true;

            for(int i = 0; i < 5; ++i)
            {
                bn::sprite_ptr s = bn::sprite_items::climb_platforms.create_sprite(0, 0, F_FLOOR);
                s.set_bg_priority(SPRITE_PRIORITY);
                s.set_z_order(Z_PLATFORM);
                _floor.push_back(bn::move(s));
            }

            // Dev ROM and test builds: start high up (the floor is far below), with the zone of that height.
            if(test_climb())
            {
                _popped_tier = sb::progress::TIER_GOLD;     // (it saves nothing: no ornament pop-ups)
            }

            if(_start_m > 0)
            {
                _origin = px_of_metres(_start_m);
                _floor_alive = false;
                _floor.clear();
                _zone = zone_of(_start_m);
                _last_rocket_m = _start_m;
                _backdrop.set_item(*PLACES[_zone].backdrop);
                bn::bg_palettes::set_transparent_color(PLACES[_zone].sky);
                add_platform(SHELF, 0, 0, true);
            }

            fill_level();

            if(has_baby())
            {
                _baby.join(_x, _cam - _y, _facing);
            }

            render();
            update_hud(true);
        }

        // ------------------------------------------------------------------------------ one frame
        // Returns false once the climb is over (fallen off the bottom, and the fall has played).
        bool update(const input& in)
        {
            ++_frames;
            fixed cam_before = _cam;
            int origin_before = _origin;

            switch(_phase)
            {
            case phase::READY:
                // (Not in the first frames: the A that closed the pages or the result box is still down.)
                if(_frames > 10 && (in.go || in.left || in.right))
                {
                    _phase = phase::PLAY;
                    bounce(_feel.bounce);
                    hide_ready();
                }

                break;

            case phase::PLAY:
                step_player(in);
                step_world();
                collide();
                follow_camera();
                fill_level();

                if(moment_due())
                {
                    start_moment();
                }
                else if(_y < _cam - CATCH_AT && _vy < 0 && (_baby.ready() || fumbled()))
                {
                    _fumble_left = _baby.ready();
                    start_catch();
                }
                else if(_y < _cam - 80 - 40)
                {
                    _phase = phase::FALLEN;
                    _fall_t = 0;
                    sb::sfx(bn::sound_items::sfx_miss);
                    SB_EV("climb fell ", metres(), " m ", _frames / 60, "s springs ", _springs, " rocket ",
                          _boosts, " blocks ", _blocks_broken);
#ifdef SB_DEV
                    // For the fairness audit: the gap from the last surface you bounced on to the lowest chain
                    // platform above it (always <= MAX_GAP unless the generator broke its promise).
                    {
                        fixed next = 100000;

                        for(const platform& p : _platforms)
                        {
                            if(p.chain && p.y > _last_land + 1 && p.y < next)
                            {
                                next = p.y;
                            }
                        }

                        SB_EV("climb fell_detail last_land ", metres_at(_last_land), " m next_gap ",
                              (next - _last_land).integer());
                    }
#endif
                }

                break;

            case phase::MOMENT:
                step_moment(in);
                break;

            case phase::CATCH:
                step_world();
                step_catch();
                break;

            default:    // phase::FALLEN
                step_world();
                ++_fall_t;

                if(_fall_t > 50)
                {
                    return false;
                }

                break;
            }

#ifdef SBT_CLIMB_FALLS
            if(! fall_test())
            {
                return false;
            }
#endif

            step_zone();
            step_popups();

            // (It waits for a place's name or an ornament to go first.)
            if(_new_best.showing() || (_popup_t <= 0 && _notice_t <= 0))
            {
                _new_best.update(metres(), 0, -24);
            }

            if(_phase != phase::MOMENT && _phase != phase::CATCH)
            {
                _baby.update(_x, _cam - _y, _cam - cam_before + (_origin - origin_before));
            }

            render();
            update_hud(false);
            return true;
        }

        // The 1000 m moment is playing: no pause then (you can't fall, and A goes on).
        bool in_moment() const
        {
            return _phase == phase::MOMENT;
        }

        bool ready() const
        {
            return _phase == phase::READY;
        }

        int metres() const
        {
            return metres_of_px(_best_px);
        }

        int frames() const
        {
            return _frames;
        }

        int springs() const
        {
            return _springs;
        }

        int blocks_broken() const
        {
            return _blocks_broken;
        }

        int boosts() const
        {
            return _boosts;
        }

        // "Get ready": text in the middle of the playfield. (The next ornament is in the left panel, so no goal box:
        // it would cover you on the floor.)
        void show_ready()
        {
            _ready1.set(0, -46, "Get ready!", sb::text_color::YELLOW, sb::align::CENTER);
            _ready2.set(0, -32, "Press A", sb::text_color::WHITE, sb::align::CENTER);
#if defined(SB_DEV) && ! defined(SBT_CLIMB_BOT)
            bn::string<32> place("Up/Down: ");

            if(_gift_stop)
            {
                place.append("1000 m gift");
            }
            else
            {
                place.append(sb::to_text(_start_m));
                place.append(" m");
            }

            _ready3.set(0, -71, place, sb::text_color::WHITE, sb::align::CENTER);
            // (It says so, on the results too: Adam lost a 2900 m climb to L without knowing. Decision 0104.)
            _ready5.set(0, -18, test_climb() ? "Practice: won't save!" : "", sb::text_color::WHITE, sb::align::CENTER);
            _ready4.set(0, -58, has_baby() || _gift_stop ? "L: Crumb on" : "L: Crumb off", sb::text_color::WHITE,
                        sb::align::CENTER);
#endif
        }

        // A climb that didn't start on the floor, or with the gingerbread man switched on or off by hand (dev ROM,
        // test builds): no record, no ornament, and the moment isn't saved.
        bool test_climb() const
        {
            return _start_m > 0 || (_baby_switch >= 0 && bool(_baby_switch) != sb::progress::climb_baby_joined());
        }

        void clear_crumb()
        {
            _baby.clear();
        }

        // The gingerbread man flies along in this climb.
        bool has_baby() const
        {
            return ! _gift_stop && (_baby_switch >= 0 ? _baby_switch == 1 : sb::progress::climb_baby_joined());
        }

#ifdef SB_DEV
        // Dev ROM, on "Get ready" (decisions 0077, 0082): Up / Down starts the climb at the next / previous place; the
        // last stop is "1000 m gift". Play again keeps it.
        void pick_place(int step)
        {
            if(_phase != phase::READY)
            {
                return;
            }

            // Every place, then higher and higher above the North Star (decision 0088), then the gift.
            constexpr int STOPS[] = { 0, 200, 400, 600, 800, 1000, 1400, 1800, 2200, 2600, GIFT_STOP_M };
            constexpr int COUNT = sizeof(STOPS) / sizeof(STOPS[0]);
            int stop = COUNT - 1;

            while(! _gift_stop && stop > 0 && (stop == COUNT - 1 || STOPS[stop] > _start_m))
            {
                --stop;
            }

            stop = (stop + step + COUNT) % COUNT;
            _gift_stop = stop == COUNT - 1;
            _start_m = STOPS[stop];
            reset();
            show_ready();
            SB_EV("climb dev start ", _start_m, " m ", _gift_stop ? "gift" : place_at(_start_m).name);
        }

        // L: the gingerbread man on / off for this climb and the next ones (not at the gift stop: there it's met).
        void switch_baby()
        {
            if(_phase == phase::READY && ! _gift_stop)
            {
                _baby_switch = ! has_baby();
                reset();
                show_ready();
                SB_EV("climb dev baby ", _baby_switch);
            }
        }
#endif

        void hide_ready()
        {
            _ready1.clear();
            _ready2.clear();
            _ready3.clear();
            _ready4.clear();
            _ready5.clear();
        }

        // The HUD text and the ready box: hidden under the pause box, the pages and the results.
        void set_hud_visible(bool visible)
        {
            for(sb::label* l : { &_hud_height_title, &_hud_height, &_hud_next_title, &_hud_next_at,
                                 &_hud_best_title, &_hud_best, &_hud_best_name, &_notice, &_popup, &_ready1,
                                 &_ready2, &_ready3, &_ready4, &_ready5, &_gotcha })
            {
                l->set_visible(visible);
            }

            _new_best.set_visible(visible);

            if(_hud_ornament)
            {
                _hud_ornament->set_visible(visible);
            }
        }

        void clear_hud()
        {
            for(sb::label* l : { &_hud_height_title, &_hud_height, &_hud_next_title, &_hud_next_at,
                                 &_hud_best_title, &_hud_best, &_hud_best_name, &_notice, &_popup, &_ready1,
                                 &_ready2, &_ready3, &_ready4, &_ready5, &_gotcha })
            {
                l->clear();
            }

            _new_best.clear();
            _hud_ornament.reset();
            _shown_metres = -1;
            _next_tier_shown = -1;
        }

        // Every game sprite and the side panels on or off (the controls pages draw their own in the Miyoo's screen).
        void set_scene_visible(bool visible)
        {
            _frame.set_visible(visible);
            _player.set_visible(visible);
            _player_wrap.set_visible(visible);

            for(platform& p : _platforms)
            {
                p.sprite.set_visible(visible);

                if(p.spring)
                {
                    p.spring->set_visible(visible);
                }
            }

            for(bn::sprite_ptr& s : _floor)
            {
                s.set_visible(visible);
            }

            if(_rocket)
            {
                _rocket->sprite.set_visible(visible);
            }

            for(sprinkle& k : _sprinkles)
            {
                k.sprite.set_visible(visible);
            }

            _baby.set_visible(visible);

            if(visible)
            {
                render();
            }
        }

        bn::regular_bg_ptr& backdrop()
        {
            return _backdrop;
        }

        // The pages scroll the backdrop for their own picture; this puts it back.
        void place_backdrop()
        {
            int total = _origin + _cam.integer();
            _backdrop.set_position(8, 48 + (total / 6) % 256);
        }

        // Called while a dev run or the bot plays: the rocket ride (dev ROM: R).
        void call_rocket()
        {
            if(_phase == phase::PLAY && _boost == 0 && ! _rocket)
            {
                start_boost(true);
            }
        }

#ifdef SBT_CLIMB_BOT
        input autopilot();

        // SBT_CLIMB_BOT=4, the sweep: climb n of every bot (1 to 4) from every place in turn, each until it falls
        // or is ZONE_HEIGHT above its start.
        void sweep_start(int n)
        {
            _bot = 1 + n % 4;
            _start_m = zone_start((n / 4) % ZONE_COUNT);
        }

        bool sweep_done() const
        {
            return SBT_CLIMB_BOT == 4 && metres() >= _start_m + ZONE_HEIGHT;
        }

        void sweep_log() const
        {
            BN_LOG("climb sweep bot ", _bot, " from ", _start_m, sweep_done() ? " passed " : " fell ", metres(),
                   " frames ", _frames, " rocket ", _boosts);
        }
#endif

    private:
        enum class phase
        {
            READY,      // standing on the floor until A (or Left/Right)
            PLAY,
            MOMENT,     // the 1000 m moment (decision 0082)
            CATCH,      // the gingerbread man is catching you
            FALLEN,     // off the bottom: a moment before the results
        };

        bn::regular_bg_ptr _backdrop;
        bn::regular_bg_ptr _frame;
        bn::sprite_affine_mat_ptr _mat;
        bn::sprite_ptr _player;
        bn::sprite_ptr _player_wrap;        // the copy on the other side while you go through the edge
        bn::vector<platform, 32> _platforms;
        bn::vector<bn::sprite_ptr, 5> _floor;
        bn::optional<tow_rocket> _rocket;
        bn::vector<sprinkle, 12> _sprinkles;
        feel _feel = FEELS[0];
        fixed _grav, _max_fall;     // this jump's gravity and fastest fall (the Moon's are lower)
        bool _tow_cam = false;      // the rocket's camera (CAM_TOW), until the next landing ...
        bool _cam_catchup = false;  // ... then the camera catches up gently
        fixed _catch_lo, _catch_hi; // the easy shelves round where the rocket drops you

        int _origin = 0;            // the heights below are relative to this (REBASE_AT steps)
        fixed _x, _y, _vx, _vy;     // the player's feet
        fixed _cam;
        int _facing = 1;
        int _squash = 0;            // frames left of the landing squash
        int _boost = 0;
        bn::optional<bn::sound_handle> _rocket_sound;       // the tow's engine (as long as the tow)
        int _flip = 0;              // the spring somersault: frames left
        int _best_px = 0;           // the highest the feet have been, in px from the floor
        int _shown_metres = -1;
        phase _phase = phase::READY;
        int _fall_t = 0;
        int _frames = 0;
        int _springs = 0, _boosts = 0;
        int _blocks_broken = 0;    // one-jump blocks you've jumped off this climb
        int _last_rocket_m = 0;
        int _rocket_space = 0;    // metres from the last rocket before the next can come (random each time)
        fixed _gen_y, _gen_x;       // the last chain platform ...
        shelf_size _gen_size = NORMAL;      // ... and its size
        stretch _stretch = stretch::MIXED;  // the North Star's stretches (decision 0088) ...
        int _stretch_left = 0;              // ... and how many chain platforms are left of this one
        fixed _last_land;           // where the feet last bounced (dev audit)
        bool _floor_alive = true;
        int _zone = 0, _next_zone = 0, _zone_fade = 0;
        int _notice_t = 0;
        int _popup_t = 0, _popup_tier = 0, _popped_tier = 0;
        int _next_tier_shown = -1;
        fixed _mat_sx, _mat_sy, _mat_angle;
        int _mat_flip = 0;

        sb::label _hud_height_title, _hud_height, _hud_next_title, _hud_next_at;
        bn::optional<bn::sprite_ptr> _hud_ornament;     // the next ornament, in the left panel
        sb::label _hud_best_title, _hud_best, _hud_best_name;
        sb::new_best_banner _new_best;      // "New high score!" (decision 0090)
        bool _best_is_mine = false;         // the Best box follows this climb now
        sb::label _notice, _popup, _ready1, _ready2;
        sb::label _ready3, _ready4, _ready5;    // dev ROM: where the climb starts, the gingerbread man on / off, practice
        sb::label _gotcha;
        int _gotcha_t = 0;

        // The gingerbread man (decision 0082).
        sb::climb::gingerbread_man _baby;
        bn::optional<sb::climb::gift_scene> _moment;
        int _catch_t = 0;
        bool _fumble_left = false;      // see fumbled()
        fixed _catch_bx, _catch_by;     // where the baby was (screen) ...
        fixed _catch_x, _catch_y;       // ... where you fell ...
        fixed _safe_x, _safe_y;         // ... and the safe platform you're carried to
        bool _moment_played = false;    // in this climb
        bool _gift_stop = false;        // dev ROM: "1000 m gift", a little below 1000 m, and the moment always plays
#ifdef SBT_CLIMB_BABY
        int _baby_switch = SBT_CLIMB_BABY;
#else
        int _baby_switch = -1;          // dev ROM: L on "Get ready" (-1: as saved)
#endif
#ifdef SBT_CLIMB_FALLS
        // Test builds: SBT_CLIMB_FALLS catches with the bot, spread over every place (half of them start just below it),
        // a quarter right after a tow. A fall within FALL_WATCH frames of being set down is logged as BAD.
        static constexpr int FALL_WATCH = 300;
        int _fall_wait = 60, _fall_watch = -1, _falls_here = 0;
        bool _fall_forced = false, _fall_tow = false;

        bool fall_test()        // false: on to the next place
        {
            static int s_done = 0, s_bad = 0, s_place = 0;

            if(_phase == phase::CATCH)
            {
                _fall_forced = false;

                if(_catch_t == CATCH_DIVE + CATCH_CARRY + CATCH_CALM - 1)
                {
                    bool solid = false;

                    for(const platform& p : _platforms)
                    {
                        solid = solid || (p.kind == SHELF && p.state == 0 && p.bob < 0 && p.y == _y &&
                                          bn::abs(p.x - _x) < 3);
                    }

                    int screen = (_cam - _y).integer();
                    BN_LOG("FALLTEST ", s_done + 1, " set down at ", metres_at(_y), " m screen y ", screen,
                           solid && screen > -20 && screen < 62 ? " solid" : " BAD PLACE");
                    s_bad += ! (solid && screen > -20 && screen < 62);
                    _fall_watch = 0;
                }
            }
            else if(_phase == phase::PLAY && _fall_watch >= 0)
            {
                if(++_fall_watch > FALL_WATCH)
                {
                    _fall_watch = -1;
                    ++s_done;
                    ++_falls_here;
                    _baby.join(_x, _cam - _y, _facing);
                    _fall_tow = sb::rand_range(0, 3) == 0;
                    _fall_wait = sb::rand_range(1, 240);
                }
            }
            else if(_phase == phase::PLAY && ! _fall_forced && --_fall_wait <= 0)
            {
                if(_fall_tow)
                {
                    call_rocket();
                    _fall_tow = false;
                    _fall_wait = BOOST_FRAMES + 2;
                }
                else if(_boost == 0)
                {
                    _fall_forced = true;
                }
            }
            else if(_phase == phase::FALLEN && _fall_watch >= 0)
            {
                BN_LOG("FALLTEST BAD second fall ", _fall_watch, " frames after the catch at ", metres(), " m");
                ++s_bad;
                ++s_done;
                _fall_watch = -1;
                _falls_here = 8;
            }

            if(_falls_here >= 8)
            {
                _falls_here = 0;
                _fall_forced = false;
                _fall_wait = sb::rand_range(1, 120);
                s_place = (s_place + 1) % (ZONE_COUNT * 2);
                _start_m = bn::max(0, zone_start(s_place / 2) - (s_place % 2 ? 9 : 0));

                if(s_done >= SBT_CLIMB_FALLS)
                {
                    BN_LOG("FALLTEST DONE ", s_done, " catches, bad ", s_bad);
                    s_done = -1000000;
                }

                return false;
            }

            return true;
        }
#endif
#ifdef SBT_CLIMB_BOT
        int _bot = bn::min(SBT_CLIMB_BOT, 3);
#endif
#ifdef SBT_CLIMB_START
        int _start_m = SBT_CLIMB_START;
#else
        int _start_m = 0;       // where the climb starts: always 0 in the gift ROM
#endif

        int metres_at(fixed y) const
        {
            return metres_of_px(_origin + y.integer());
        }

        // -------------------------------------------------------------------------- the player
        void bounce(fixed speed)
        {
            _last_land = _y;
            set_gravity();
            _vy = place_at(metres_at(_y)).floaty ? speed * FLOATY_SPEED : speed;
            _squash = 6;

            if(_tow_cam)
            {
                _tow_cam = false;
                _cam_catchup = true;
            }
        }

        // This jump's gravity: lower on the Moon (chosen as you leave a surface, so the height never changes mid-jump).
        void set_gravity()
        {
            bool floaty = place_at(metres_at(_y)).floaty;
            _grav = floaty ? _feel.gravity * FLOATY_GRAVITY : _feel.gravity;
            _max_fall = floaty ? _feel.max_fall * FLOATY_SPEED : _feel.max_fall;
        }

        void stop_rocket_sound()
        {
            if(_rocket_sound && _rocket_sound->active())
            {
                _rocket_sound->stop();
            }

            _rocket_sound.reset();
        }

        void start_boost([[maybe_unused]] bool from_dev)
        {
            _boost = BOOST_FRAMES;
            _flip = 0;
            ++_boosts;
            _rocket_sound = sb::sfx(bn::sound_items::sfx_climb_rocket);

            if(! _rocket)
            {
                bn::sprite_ptr s = bn::sprite_items::climb_tow_rocket.create_sprite(0, 0);
                s.set_bg_priority(SPRITE_PRIORITY);
                s.set_z_order(Z_ROCKET);
                _rocket.emplace(tow_rocket{ bn::move(s), _x, _y + 30 });
            }

            _rocket->grab_x = wrap_dx(_x, _rocket->x);
            _rocket->grab_y = _rocket->y - (_y + 28);
            _rocket->towing = true;
            _rocket->sprite.set_z_order(Z_PLAYER - 1);      // (in front of you: a Santa hat goes behind its handle)
            _rocket->standing = false;
            _tow_cam = true;
            _cam_catchup = false;
            // Where the coast will top out: the tow, then the rise after it (v^2 / 2g at the gravity here).
            fixed release = _y + BOOST_SPEED * BOOST_FRAMES;
            fixed g = place_at(metres_at(release)).floaty ? _feel.gravity * FLOATY_GRAVITY : _feel.gravity;
            fixed coast = BOOST_SPEED * BOOST_SPEED / (g * 2);
            fixed top = release + coast;
            _catch_lo = top - CATCH_BELOW;
            _catch_hi = top + CATCH_ABOVE;
            SB_EV("climb rocket ", metres(), from_dev ? " dev" : "");
            SB_SHOT("climb_rocket");
        }

        void step_player(const input& in)
        {
            // Steering: quick to start and quicker still to turn round; it eases off when you let go.
            int dir = in.left == in.right ? 0 : (in.left ? -1 : 1);

            if(dir != 0)
            {
                bool turning = (_vx > 0 && dir < 0) || (_vx < 0 && dir > 0);
                fixed accel = turning ? _feel.accel * 2 : _feel.accel;
                _vx = bn::clamp(_vx + accel * dir, -_feel.max_vx, _feel.max_vx);
                _facing = dir;
            }
            else if(_vx > 0)
            {
                _vx = bn::max(fixed(0), _vx - _feel.friction);
            }
            else if(_vx < 0)
            {
                _vx = bn::min(fixed(0), _vx + _feel.friction);
            }

            _x = wrap_x(_x + _vx);

            // Up and down.
            if(_boost > 0)
            {
                --_boost;
                _vy = BOOST_SPEED;

                if(_boost == 0)
                {
                    set_gravity();      // the coast after the tow

                    if(_rocket)
                    {
                        _rocket->towing = false;
                        _rocket->leaving = true;
                        _squash = 6;
                    }
                }
            }
            else
            {
                _vy = bn::max(_vy - _grav, -_max_fall);
            }

            _y += _vy;

            if(_squash > 0)
            {
                --_squash;
            }

            if(_flip > 0)
            {
                --_flip;
            }

            int px = _origin + _y.integer();

            if(px > _best_px)
            {
                _best_px = px;
            }
        }

        // -------------------------------------------------------------------------- the world
        void step_world()
        {
            for(int i = 0; i < _platforms.size(); )
            {
                platform& p = _platforms[i];
                p.prev_y = p.y;

                if(p.bob >= 0)
                {
                    p.y = p.base_y + bn::degrees_lut_sin((p.bob + _frames * 3) % 360) * BOB_AMP;
                }

                if(p.kind == MOVER)
                {
                    p.x += p.vx;

                    if(bn::abs(p.x) > edge_of(NORMAL))
                    {
                        p.vx = -p.vx;
                        p.x += p.vx;
                    }
                }

                if(p.state > 0)
                {
                    ++p.state;

                    if(p.kind == BREAKS && p.state > BREAK_BURST_END)
                    {
                        // The bits fall away, slowly enough to see them.
                        p.y -= bn::min(p.state - BREAK_BURST_END, 40) * p.block->fall;
                    }

                    // (Dev ROM: shots of the breaking block, one per stage, for checking it by eye.)
                    if(p.kind == BREAKS && _blocks_broken <= 8)
                    {
                        if(p.state == BREAK_CRACK_END + 2)
                        {
                            SB_SHOT("climb_block_burst");
                        }
                        else if(p.state == BREAK_HALVES_END - 6)
                        {
                            SB_SHOT("climb_block_halves");
                        }
                        else if(p.state == BREAK_BITS_END - 8)
                        {
                            SB_SHOT("climb_block_bits");
                        }
                    }
                }

                if(p.spring_pop > 0)
                {
                    --p.spring_pop;
                }

                // (A bobbing star goes by the middle of its bob, so the one you bounced from is never taken early.)
                bool gone = (p.bob >= 0 ? p.base_y : p.y) < _cam - 82 ||
                            (p.kind == BREAKS && p.state > BREAK_BITS_END);

                if(gone)
                {
                    _platforms.erase(_platforms.begin() + i);
                    continue;
                }

                ++i;
            }

            if(_rocket)
            {
                tow_rocket& r = *_rocket;
                ++r.t;

                if(! r.seen && ! r.towing && _cam - r.y > -40)
                {
                    r.seen = true;
                    SB_SHOT("climb_rocket_seen");
                }

                if(r.standing && r.bob >= 0)
                {
                    r.y = r.base_y + bn::degrees_lut_sin((r.bob + _frames * 3) % 360) * BOB_AMP;
                }

                if(r.towing)
                {
                    // (It slides there from where it stood instead of jumping.)
                    r.grab_x -= r.grab_x / 4;
                    r.grab_y -= r.grab_y / 4;
                    r.x = wrap_x(_x + r.grab_x);
                    r.y = _y + 28 + r.grab_y;       // the candy cane handle in your raised hands

                    if(r.t % 3 == 0 && ! _sprinkles.full())
                    {
                        // From one fin, then the other (no random numbers here: the level uses the same ones).
                        int n = _boost / 3;
                        bn::sprite_ptr s = bn::sprite_items::climb_sprinkles.create_sprite(0, 0, n % 4);
                        s.set_bg_priority(SPRITE_PRIORITY);
                        s.set_z_order(Z_TRAIL);
                        s.set_visible(false);
                        _sprinkles.push_back(sprinkle{ bn::move(s), wrap_x(r.x + (n % 2 ? 10 : -10) + n * 5 % 7 - 3),
                                                       r.y - 18 });
                    }
                }
                else if(r.leaving)
                {
                    r.y += 9;           // straight up and away, faster than you're still rising

                    if(r.y > _cam + 110)
                    {
                        _rocket.reset();
                    }
                }
                else if(r.y < _cam - 80 - 30)
                {
                    _rocket.reset();
                }
            }

            if(_floor_alive && _cam > 82)
            {
                _floor_alive = false;
                _floor.clear();
            }
        }

        void collide()
        {
#ifdef SBT_CLIMB_FALLS
            if(_fall_forced)
            {
                return;
            }
#endif

            fixed prev_y = _y - _vy;

            // Landing: only while falling, crossing a surface from above, and not towed. The feet last frame are
            // compared with where the surface was last frame: before decision 0081 a rising star now and then
            // slipped past your feet between two frames, and you fell through it.
            if(_vy < 0 && _boost == 0)
            {
                bool on_floor = _floor_alive && prev_y >= 0 && _y <= 0;

                if(on_floor)
                {
                    _y = 0;
                    bounce(_feel.bounce);
                    sb::sfx(bn::sound_items::sfx_bounce);
                }

                for(platform& p : _platforms)
                {
                    if(on_floor)
                    {
                        break;
                    }

                    if(p.state > 0)
                    {
                        continue;
                    }

                    fixed dx = bn::abs(wrap_dx(p.x, _x));

                    // The jack-in-the-box first: its lid is above the shelf.
                    if(p.has_spring)
                    {
                        fixed top = p.y + SPRING_TOP;
                        fixed sdx = bn::abs(wrap_dx(p.x + p.spring_dx, _x));

                        if(prev_y >= p.prev_y + SPRING_TOP && _y <= top && sdx <= SPRING_HALF + FOOT_HALF)
                        {
                            _y = top;
                            bounce(_feel.spring);
                            _flip = 40;
                            p.spring_pop = 40;
                            ++_springs;
                            sb::sfx(bn::sound_items::sfx_jump);
                            SB_SHOT("climb_spring");
                            break;
                        }
                    }

                    if(prev_y >= p.prev_y && _y <= p.y && dx <= SIZE_HALF[p.size] + FOOT_HALF)
                    {
                        _y = p.y;
                        bounce(_feel.bounce);
                        sb::sfx(bn::sound_items::sfx_bounce);

                        if(p.kind == BREAKS)
                        {
                            // A one-jump block: you jump off it once, and it breaks (v0.6.1).
                            p.state = 1;
                            p.block->sound->play(BREAK_VOLUME, p.block->pitch, 0);
                            ++_blocks_broken;
                            SB_EV("climb block broke ", p.block->name, " at ", metres(), " m");
                        }

                        break;
                    }
                }
            }

            // The rocket: touch it to be towed.
            if(_rocket && ! _rocket->towing && ! _rocket->leaving && _phase == phase::PLAY)
            {
                tow_rocket& r = *_rocket;

                if(bn::abs(wrap_dx(r.x, _x)) <= ROCKET_TOUCH_X && _y <= r.y + 8 && _y + BODY_H >= r.y - 10)
                {
                    start_boost(false);
                }
            }
        }

        // -------------------------------------------------------------------------- the gingerbread man (decision 0082)
        // The first climb ever to reach 1000 m. (A test climb plays it too if it passes 1000 m without the baby on a save
        // that hasn't met it, but saves nothing. Up there already, or switched off by hand: no.)
        bool moment_due() const
        {
            if(_best_px < px_of_metres(GIFT_M) || _baby.here() || _moment_played)
            {
                return false;
            }

            return _gift_stop || (_start_m < GIFT_M && _baby_switch < 0 && ! sb::progress::climb_baby_joined());
        }

        void start_moment()
        {
            if(! test_climb())
            {
                sb::progress::set_climb_baby_joined();      // saved now: switching off during the moment keeps it
            }

            _moment_played = true;
            _phase = phase::MOMENT;
            _moment.emplace(_x, _cam - _y);
            stop_rocket_sound();
            _boost = 0;
            _flip = 0;
            _squash = 0;
            _tow_cam = false;
            _cam_catchup = false;
            _notice.clear();
            _notice_t = 0;
            _popup.clear();
            _popup_t = 0;

            if(_rocket)
            {
                _rocket->towing = false;      // it flies on by itself
                _rocket->standing = false;
                _rocket->leaving = true;
            }

            SB_SHOT("climb_1000_start");
        }

        void step_moment(const input& in)
        {
            if(_zone_fade == 0 && _zone != ZONE_NORTH)
            {
                start_zone_fade(ZONE_NORTH);
            }

            if(_rocket && _moment->old_level_gone())
            {
                _rocket.reset();
            }
            else
            {
                step_world();
            }

            if(_moment->old_level_gone() && ! _moment->new_level())
            {
                _platforms.clear();
            }

            // You rise a little more, until the perch you'll stand on is above 1000 m.
            fixed perch_px = _cam - sb::climb::gift_scene::PERCH_Y;

            if(_origin + perch_px.integer() < px_of_metres(GIFT_M) + 4)
            {
                _cam += fixed(0.25);
            }

            bool going = _moment->update(in.go, _zone == ZONE_NORTH && _zone_fade == 0);

            if(_moment->new_level() && _platforms.empty())
            {
                // The North Star begins: the perch, and easy shelves over it.
                perch_px = _cam - sb::climb::gift_scene::PERCH_Y;
                add_perch(0, perch_px);
                _gen_y = perch_px;
                _gen_x = 0;
                _catch_lo = perch_px;
                _catch_hi = perch_px + 150;
                _last_rocket_m = metres_at(perch_px);
                fill_level();
            }

            if(! going)
            {
                _x = 0;
                _vx = 0;
                _y = _cam - sb::climb::gift_scene::PERCH_Y;
                _facing = -1;
                _moment.reset();
                _phase = phase::PLAY;
                _notice.set(0, -60, PLACES[ZONE_NORTH].name, sb::text_color::YELLOW, sb::align::CENTER);
                _notice_t = 90;
                bounce(_feel.bounce);
                sb::sfx(bn::sound_items::sfx_bounce);
                _baby.join(_x, _cam - _y, _facing);
                SB_SHOT("climb_1000_go");
            }
        }

        // The golden ledge: wide, still and solid, wherever it is.
        platform& add_perch(fixed x, fixed y)
        {
            platform& p = add_platform(SHELF, x, y, true);
            p.sprite = bn::sprite_items::climb_perch.create_sprite(0, 0);
            p.sprite.set_bg_priority(SPRITE_PRIORITY);
            p.sprite.set_z_order(Z_PLATFORM);
            p.perch = true;
            p.size = WIDE;
            p.prev_y = y;
            p.bob = -1;
            p.y = y;
            return p;
        }

        // A platform that stays put and holds, with the one to jump to next close by.
        bool safe_platform(const platform& p) const
        {
            if(p.kind != SHELF || p.size == SMALL || p.state > 0 || p.has_spring || p.bob >= 0 || p.y < _cam - SAFE_LOW ||
               p.y > _cam - SAFE_HIGH)
            {
                return false;
            }

            if(_rocket && bn::abs(_rocket->y - p.y) < 30 && bn::abs(wrap_dx(_rocket->x, p.x)) < 30)
            {
                return false;       // (you'd be towed off again at once)
            }

            return next_from(p.x, p.y);
        }

        // A still platform 10 to 34 px above, no more than 46 px round to the side.
        bool next_from(fixed x, fixed y) const
        {
            for(const platform& n : _platforms)
            {
                if(n.kind == SHELF && n.y >= y + 10 && n.y <= y + 34 && bn::abs(wrap_dx(x, n.x)) <= 46)
                {
                    return true;
                }
            }

            return false;
        }

        void pick_safe_platform()
        {
            const platform* best = nullptr;

            for(const platform& p : _platforms)
            {
                if(safe_platform(p) && (! best || bn::abs(p.y - (_cam - 30)) < bn::abs(best->y - (_cam - 30))))
                {
                    best = &p;
                }
            }

            if(best)
            {
                _safe_x = best->x;
                _safe_y = best->y;
                SB_EV("climb catch to a shelf ", metres_at(_safe_y), " m ", place_at(metres_at(_safe_y)).name);
                return;
            }

            // None: a perch, PERCH_GAP under the chain platform (a still one if there is one) nearest the middle.
            const platform* above = nullptr;

            for(int still = 2; still >= 0 && ! above; --still)      // (2: and not a small one)
            {
                for(const platform& n : _platforms)
                {
                    if(n.chain && n.state == 0 && (n.kind == SHELF || ! still) && (n.size != SMALL || still < 2) && n.base_y - PERCH_GAP >= _cam - SAFE_LOW - 8 &&
                       n.base_y - PERCH_GAP <= _cam && (! above || n.base_y < above->base_y))
                    {
                        above = &n;
                    }
                }
            }

            constexpr int EDGE = FIELD_HALF - PERCH_HALF - 1;
            _safe_x = 0;
            _safe_y = _cam - 34;

            if(above)
            {
                _safe_y = above->base_y - PERCH_GAP;
                _safe_x = bn::clamp(above->x + (above->x > 0 ? -34 : 34), fixed(-EDGE), fixed(EDGE));
            }

            // Make room for it.
            for(int i = 0; i < _platforms.size(); )
            {
                const platform& p = _platforms[i];

                if(bn::abs(p.base_y - _safe_y) < 16 &&
                   (p.kind == MOVER || bn::abs(wrap_dx(p.x, _safe_x)) < PERCH_HALF + SIZE_HALF[p.size] + 2))
                {
                    if(_rocket && _rocket->standing && bn::abs(_rocket->base_y - p.base_y) < 12)
                    {
                        _rocket.reset();
                    }

                    _platforms.erase(_platforms.begin() + i);
                }
                else
                {
                    ++i;
                }
            }

            if(_platforms.full())
            {
                _platforms.erase(_platforms.begin());
            }

            add_perch(_safe_x, _safe_y);
            SB_EV("climb catch to a perch ", metres_at(_safe_y), " m ", place_at(metres_at(_safe_y)).name);
        }

        // You missed the very first jump off the safe platform, and the baby is still there getting its breath back: it
        // has you again (once), so a catch is never followed by a fall straight away.
        bool fumbled() const
        {
            return _fumble_left && _baby.here() && _last_land == _safe_y;
        }

        void start_catch()
        {
            _phase = phase::CATCH;
            _catch_t = 0;
            _catch_bx = _baby.x();
            _catch_by = _baby.y();
            _catch_x = bn::clamp(_x, fixed(-FIELD_HALF + 12), fixed(FIELD_HALF - 12));
            _catch_y = _y;
            _vx = 0;
            _vy = 0;
            _flip = 0;
            _squash = 0;
            _baby.start_catch();
            sb::sfx(bn::sound_items::sfx_whoosh);
            pick_safe_platform();
        }

        void step_catch()
        {
            ++_catch_t;
            constexpr int RIDE = sb::climb::gingerbread_man::RIDE;
            fixed low = _cam - _catch_y;        // where you fell, on the screen

            if(_catch_t <= CATCH_DIVE)
            {
                // Down it dives, under you.
                fixed u = fixed(_catch_t) / CATCH_DIVE;
                _x = wrap_x(_x + wrap_dx(_x, _catch_x) * u);
                _baby.carry(_catch_bx + (_catch_x - _catch_bx) * u, _catch_by + (low + RIDE - _catch_by) * u * u,
                            _catch_x > _catch_bx, false);
                return;
            }

            int t = _catch_t - CATCH_DIVE;

            if(t <= CATCH_CARRY)
            {
                if(t == 1)
                {
                    sb::sfx(bn::sound_items::sfx_catch);
                }

                // Up with you on its back, wobbling, over the platform and down onto it.
                fixed u = fixed(t) / CATCH_CARRY;
                u = u * u * (3 - u * 2);
                fixed hump = bn::degrees_lut_sin((u * 180).integer());
                fixed wobble = bn::degrees_lut_sin((t * 20) % 360) * 2 * (1 - u);
                _x = _catch_x + (_safe_x - _catch_x) * u + wobble;
                _y = _catch_y + (_safe_y - _catch_y) * u + hump * 16;
                _facing = _safe_x >= _catch_x ? 1 : -1;
                _baby.carry(_x, _cam - _y + RIDE, _facing > 0, true);

                if(t == CATCH_CARRY / 2)
                {
                    int x = bn::clamp(_safe_x.integer(), -40, 40);
                    _gotcha.set(x, (_cam - _safe_y).integer() - 44, "Gotcha!", sb::text_color::YELLOW, sb::align::CENTER);
                    _gotcha_t = 70;
                    _popup.clear();         // (an ornament or place banner still showing would run into it)
                    _popup_t = 0;
                    _notice.clear();
                    _notice_t = 0;
                    SB_SHOT("climb_gotcha");
                }

                if(t == CATCH_CARRY)
                {
                    _x = _safe_x;
                    _y = _safe_y;
                    _squash = 6;
                    sb::sfx(bn::sound_items::sfx_land);
                    _baby.rest(_x - _facing * 21 * (bn::abs(_x - _facing * 21) < FIELD_HALF - 8 ? 1 : -1), _cam - _y - 8);
                }

                return;
            }

            // A moment of calm: you stand there, it gets its breath back.
            _baby.update(_x, _cam - _y, 0);

            if(_squash > 0)
            {
                --_squash;
            }

            if(t >= CATCH_CARRY + CATCH_CALM)
            {
                _phase = phase::PLAY;
                _tow_cam = false;
                _cam_catchup = true;
                bounce(_feel.bounce);
                sb::sfx(bn::sound_items::sfx_bounce);
                SB_EV("climb catch done ", metres_at(_y), " m");
            }
        }

        void follow_camera()
        {
            if(_tow_cam)
            {
                // The rocket: the camera rises a little slower than you, until your feet are CAM_TOW above the
                // middle of the screen; then it keeps them there. It never goes down.
                if(_vy > 0)
                {
                    _cam += _vy * CAM_TOW_RATE;
                }

                if(_cam - _y < CAM_TOW)
                {
                    _cam = _y + CAM_TOW;
                }
            }
            else if(_cam - _y < CAM_FEET)
            {
                fixed step = _y + CAM_FEET - _cam;

                if(_cam_catchup)
                {
                    // After the rocket's drop: catch up a little faster than you rise, not in one jump.
                    fixed most = bn::max(_vy, fixed(0)) + CAM_CATCH_UP;

                    if(step > most)
                    {
                        step = most;
                    }
                    else
                    {
                        _cam_catchup = false;
                    }
                }

                _cam += step;
            }
            else if(_cam_catchup && _vy <= 0)
            {
                _cam_catchup = false;
            }

            if(_cam > REBASE_AT * 2)
            {
                rebase(REBASE_AT);
            }

            // Ornaments by height, announced as you pass them (saved when the climb ends).
            int tier = sb::progress::tier_for_result(sb::GAME_CLIMB, 0, metres());

            if(tier > _popped_tier)
            {
                _popped_tier = tier;
                _popup_tier = tier;
                _popup_t = ORNAMENT_POPUP_FRAMES;
                sb::sfx(bn::sound_items::sfx_record);
                SB_EV("climb ornament ", tier, " at ", metres(), " m");
            }

            int zone = zone_of(metres_at(_cam));

            if(zone > _zone && _zone_fade == 0)
            {
                start_zone_fade(zone);
                _notice.set(0, -60, PLACES[zone].name, sb::text_color::YELLOW, sb::align::CENTER);
                _notice_t = 90;
                SB_EV("climb zone ", zone, " at ", metres(), " m");
            }
        }

        // Moves every height down by `by` px (so bn::fixed never gets near its limit) and remembers it in _origin.
        void rebase(int by)
        {
            _origin += by;
            _y -= by;
            _cam -= by;
            _gen_y -= by;
            _last_land -= by;
            _safe_y -= by;
            _catch_lo -= by;
            _catch_hi -= by;

            for(platform& p : _platforms)
            {
                p.y -= by;
                p.prev_y -= by;
                p.base_y -= by;
            }

            if(_rocket)
            {
                _rocket->y -= by;
                _rocket->base_y -= by;
            }

            for(sprinkle& k : _sprinkles)
            {
                k.y -= by;
            }
        }

        // -------------------------------------------------------------------------- the level generator
        platform& add_platform(platform_kind kind, fixed x, fixed y, bool chain, shelf_size size = NORMAL)
        {
            BN_ASSERT(! _platforms.full(), "Gingerbread Jump: too many platforms");
            const place& here = place_at(metres_at(y));
            const bn::sprite_item* item = &bn::sprite_items::climb_platforms;
            int look;

            // (The last step of a place can end in the next one, which may not have that size: then a normal one.)
            if(kind != SHELF || here.shelf.frame[size] < 0)
            {
                size = NORMAL;
            }

            x = bn::clamp(x, fixed(-edge_of(size)), fixed(edge_of(size)));

            switch(kind)
            {
            case SHELF:
                look = here.shelf.frame[size];
                break;

            case MOVER:
                look = here.mover;
                break;

            default:    // BREAKS
                BN_ASSERT(here.block, "Gingerbread Jump: no one-jump block in this place");
                item = here.block->item;
                look = here.block->first;
                break;
            }

            bn::sprite_ptr s = item->create_sprite(0, 0, look);
            s.set_bg_priority(SPRITE_PRIORITY);
            s.set_z_order(Z_PLATFORM);
            _platforms.push_back(platform{ bn::move(s), bn::optional<bn::sprite_ptr>(),
                                           bn::optional<bn::sprite_ptr>(), x, y, y, y });
            platform& p = _platforms.back();
            p.kind = kind;
            p.size = size;
            p.look = look;
            p.chain = chain;

            if(kind == BREAKS)
            {
                p.block = here.block;
            }

            if(size == WIDE)
            {
                bn::sprite_ptr right = item->create_sprite(0, 0, look + 1);
                right.set_bg_priority(SPRITE_PRIORITY);
                right.set_z_order(Z_PLATFORM);
                p.right = bn::move(right);
            }

            if(kind == SHELF && here.bobs)
            {
                p.bob = (x.integer() * 37 + y.integer() * 11) & 255;    // each star in its own time
                p.y = p.base_y + bn::degrees_lut_sin((p.bob + _frames * 3) % 360) * BOB_AMP;
                p.prev_y = p.y;
            }

            return p;
        }

        // A size for a shelf at m metres, by the place's mix.
        static shelf_size pick_size(int m)
        {
            return sb::rand_range(0, 99) < north_mix(north_step(m), place_at(m).small_pct, NORTH_SMALL_TOP) ? SMALL :
                                                                                                              NORMAL;
        }

        // The North Star's stretches: 5 to 8 chain platforms of one kind, then 4 to 7 mixed ones at least.
        void next_stretch(int m)
        {
            if(_stretch_left > 0)
            {
                --_stretch_left;
                return;
            }

            int step = north_step(m);
            bool special = step > 0 && _stretch == stretch::MIXED && sb::rand_range(0, 99) < 40 + step * 5;
            _stretch = ! special ? stretch::MIXED :
                       stretch(sb::rand_range(int(stretch::SMALLS), int(step > 1 ? stretch::COMETS : stretch::MOVERS)));
            _stretch_left = special ? sb::rand_range(4, 7) : sb::rand_range(3, 6);

            if(special)
            {
                SB_EV("climb stretch ", int(_stretch), " of ", _stretch_left + 1, " at ", m, " m");
            }
        }

        // A random x for a platform: anywhere (inside the playfield), but after a big gap not too far round from
        // the last chain platform, so you have time to steer there. From 300 m that allowance widens (more
        // steering at full speed), up to anywhere from 580 m: even at the biggest gap a full-speed steer covers
        // about 80 px before the feet drop to the next surface, and nothing is more than 72 px round the wrap.
        fixed pick_x(fixed from_x, int gap, int m, shelf_size size)
        {
            const int edge = edge_of(size);

            if(gap <= 30)
            {
                return sb::rand_range(-edge, edge);
            }

            int reach = 72 - (gap - 30) * 28 / 10;      // 72 px round at a 30 px gap, 44 at the biggest (40) ...
            reach = bn::min(72, reach + bn::max(0, m - 300) / 10);     // ... and wider from 300 m

            for(int tries = 0; tries < 8; ++tries)
            {
                int x = sb::rand_range(-edge, edge);

                if(bn::abs(wrap_dx(from_x, x)) <= reach)
                {
                    return x;
                }
            }

            return bn::clamp(from_x, fixed(-edge), fixed(edge));
        }

        // An x for an extra (a platform of `size`), clear of the platforms at a and b: 4 px or more to the side of
        // both. If it finds no such place (the wide perch), the clearest one it tried.
        fixed pick_x_away(fixed a, shelf_size size_a, fixed b, shelf_size size_b, shelf_size size)
        {
            const int edge = edge_of(size);
            fixed best_x = 0, best_room = -1000;

            for(int tries = 0; tries < 10 && best_room < 4; ++tries)
            {
                int x = sb::rand_range(-edge, edge);
                fixed room = bn::min(bn::abs(wrap_dx(a, x)) - SIZE_HALF[size_a], bn::abs(wrap_dx(b, x)) - SIZE_HALF[size_b]) -
                             SIZE_HALF[size];

                if(room > best_room)
                {
                    best_room = room;
                    best_x = x;
                }
            }

            return best_x;
        }

        // The first shelves keep out from under "Get ready! / Press A" (show_ready(): screen y -46 and -32 while the
        // camera is at its start, 56), so no shelf runs through the words.
        bool under_ready_text(fixed y) const
        {
            return _phase == phase::READY && y >= 76 && y <= 116;      // (only the first shelves)
        }

        fixed clear_of_ready_text(fixed x, fixed y) const
        {
            constexpr int CLEAR = 46;       // the words' half width (about 34 px) plus half a shelf
            constexpr int EDGE = edge_of(NORMAL);

            if(! under_ready_text(y) || bn::abs(x) >= CLEAR)
            {
                return x;
            }

            int out = sb::rand_range(CLEAR, EDGE);
            return x < 0 ? fixed(-out) : fixed(out);
        }

        // Keeps the level built up to just above the top of the screen.
        void fill_level()
        {
            while(_gen_y < _cam + 100 && _platforms.size() < _platforms.max_size() - 3)
            {
                add_chain_step();
            }
        }

        // How the level gets harder with the height m (metres), now that there are no toys (decision 0027).
        // Percentages of chain steps. Round 7 (decision 0041) made the clouds and above a bit fairer: fewer movers
        // (at most 45%, was 55%), less gingerbread (35%, was 45%) and fewer twins (20%, was 30%), and the spare
        // shelves never go below 20% (they were gone by 460 m). The gaps are smaller too (gap_max()).
        static int mover_pct(int m)
        {
            if(int pct = place_at(m).movers; pct != BY_HEIGHT)
            {
                return pct;
            }

            return m < 40 ? 0 : bn::min(10 + (m - 40) / 13, 45);           // 10% at 40 m, 45% from 495 m
        }

        // Decision 0056 (Adam: the movers were too fast, the game too hard): 0.35 px/frame at first, 0.95 from 840 m
        // (it was 0.5 to 1.7, close to your top steering speed of 2.1 px/frame).
        static fixed mover_speed(int m)
        {
            return fixed(0.35) + fixed(bn::min(m, 840)) / 1400;             // 0.35 px/frame, 0.95 from 840 m
        }

        // The one-jump blocks (round 9, decision 0062, Adam: keep the cookies, but a bit less often): 10% at 80 m up
        // to 25% from 320 m (was 15% to 35%). Only where the place has one. (v0.6.1: the cloud puffs that were rolled
        // after these, 15% to 30% from 120 m, are gone; Adam wanted no cloud blocks at all.)
        static int break_pct(int m)
        {
            // 10% at 80 m, 25% from 320 m (thinning out again high above the North Star)
            return m < 80 ? 0 : north_mix(north_step(m), bn::min(10 + (m - 80) / 16, 25), 10);
        }

        static int spare_pct(int m)
        {
            if(int pct = place_at(m).spares; pct != BY_HEIGHT)
            {
                return north_mix(north_step(m), pct, NORTH_SPARES_TOP);
            }

            return m < 100 ? 60 : bn::max(20, 60 - (m - 100) / 6);        // the safety net thins to 20% by 340 m
        }

        // The one-jump "twins", level with a chain platform (round 9: fewer too; was 10% to 20%).
        static int twin_pct(int m)
        {
            return m < 250 ? 0 : north_mix(north_step(m), bn::min(6 + (m - 250) / 25, 14), 6);  // 6% at 250 m, 14% from 450 m
        }

        void add_chain_step()
        {
            int m = metres_at(_gen_y);
            const place& here = place_at(m);

            // What the next chain platform is: a shelf or a mover (both stay; a one-jump block is never part of the
            // chain, since it's gone once used and you could miss the next one and fall back below it).
            // (The one exception: a stretch of comets above the North Star. By the time you bounce off one, the platform
            // before it is off the screen, so you can't fall back to it and get stuck: you go on up or the climb ends.)
            platform_kind kind = sb::rand_range(0, 99) < mover_pct(m) ? MOVER : SHELF;
            next_stretch(m);
            stretch part = _stretch;

            // Where the rocket drops you: plain shelves (see below), so no stretch there.
            if(_gen_y + NORTH_MAX_GAP >= _catch_lo && _gen_y <= _catch_hi)
            {
                part = stretch::MIXED;
            }

            if(part != stretch::MIXED)
            {
                kind = part == stretch::SMALLS ? SHELF : part == stretch::MOVERS ? MOVER : BREAKS;
            }

            // A jack-in-the-box on a plain shelf now and then (never on the biggest gaps: its lid is higher).
            bool spring = kind == SHELF && part == stretch::MIXED && m >= 10 && sb::rand_range(0, 99) < (m < 300 ? 6 : 8);

            // Now and then a rocket, standing on top of a plain shelf (never where the last one drops you).
            bool rocket = ! _rocket && kind == SHELF && part == stretch::MIXED && ! spring && m >= ROCKET_FIRST &&
                        m - _last_rocket_m >= _rocket_space && sb::rand_range(0, 99) < ROCKET_PCT;

            // Its size (decision 0081). A box or a rocket needs room to stand on.
            shelf_size size = kind != SHELF || spring || rocket ? NORMAL : part == stretch::SMALLS ? SMALL : pick_size(m);
            int gap = sb::rand_range(gap_min(m), gap_max(m));

            if(part == stretch::COMETS)
            {
                gap = sb::rand_range(COMET_GAP_LO, COMET_GAP_HI);
            }
            else if(here.gap_lo != BY_HEIGHT)
            {
                int step = north_step(m);
                gap = sb::rand_range(north_mix(step, here.gap_lo, NORTH_GAP_LO_TOP),
                                     north_mix(step, here.gap_hi, NORTH_GAP_HI_TOP));
            }

            // Where the rocket drops you: plain shelves, small gaps and some spares (decisions 0041, 0077).
            bool catching = _gen_y + gap >= _catch_lo && _gen_y <= _catch_hi;

            if(catching)
            {
                kind = SHELF;
                size = NORMAL;
                spring = false;
                rocket = false;
                gap = bn::min(gap, CATCH_GAP);
            }

            if(spring)
            {
                gap = bn::min(gap, SPRING_MAX_GAP);
            }

            // The North Star's stars bob: keep their middles closer, so they're never more than MAX_GAP apart (higher
            // up, where the gaps grow: NORTH_MAX_GAP between the middles).
            if(here.bobs || place_at(metres_at(_gen_y + gap)).bobs)
            {
                gap = bn::min(gap, spring ? SPRING_MAX_GAP - BOB_AMP * 2 : north_step(m) > 0 ? NORTH_MAX_GAP : MAX_GAP - BOB_AMP * 2);
            }

            fixed y = _gen_y + gap;
            fixed prev_x = _gen_x;

            fixed want_x = pick_x(prev_x, gap, m, size);

            for(int tries = 0; kind == BREAKS && tries < 20 && bn::abs(wrap_dx(prev_x, want_x)) > COMET_REACH; ++tries)
            {
                want_x = pick_x(prev_x, gap, m, size);
            }

            platform& p = add_platform(kind, clear_of_ready_text(want_x, y), y, true, size);
            fixed x = p.x;
            size = p.size;

            if(kind == MOVER)
            {
                fixed speed = mover_speed(m);
                p.vx = sb::rand_range(0, 1) ? speed : -speed;
            }

            if(spring)
            {
                p.has_spring = true;
                p.spring_dx = sb::rand_range(-6, 6);
                bn::sprite_ptr s = bn::sprite_items::climb_spring.create_sprite(0, 0);
                s.set_bg_priority(SPRITE_PRIORITY);
                s.set_z_order(Z_SPRING);
                p.spring = bn::move(s);
            }

            SB_CHECK(gap <= (north_step(m) > 0 ? NORTH_MAX_GAP : MAX_GAP) && gap > 0, "climb gap ", gap, " at ", m);

            if(rocket)
            {
                SB_CHECK(size != SMALL, "climb rocket on a small shelf at ", m);
                bn::sprite_ptr s = bn::sprite_items::climb_tow_rocket.create_sprite(0, 0);
                s.set_bg_priority(SPRITE_PRIORITY);
                s.set_z_order(Z_ROCKET);
                _rocket.emplace(tow_rocket{ bn::move(s), p.x, p.y + ROCKET_STAND });
                _rocket->standing = true;
                _rocket->base_y = p.base_y + ROCKET_STAND;
                _rocket->bob = p.bob;
                _last_rocket_m = m;
                _rocket_space = sb::rand_range(ROCKET_SPACE_MIN, ROCKET_SPACE_MAX);
                SB_EV("climb rocket spawn ", m, " m on ", here.name, " shelf");
            }

            // Extras between the last chain platform and this one: a spare shelf, or higher up a one-jump block.
            fixed mid = _gen_y + gap / 2;
            bool room = gap >= 18 && _platforms.size() < _platforms.max_size() - 5 && ! under_ready_text(mid);
            int extra_roll = sb::rand_range(0, 99);

            // (Both ends of the step must be in a place with a block: no cookie on the last step up into the clouds.)
            bool blocks = here.block && place_at(metres_at(y + 2)).block;

            if(catching)
            {
                if(room && extra_roll < CATCH_SPARE_PCT)
                {
                    add_platform(SHELF, pick_x_away(prev_x, _gen_size, x, size, NORMAL), mid + sb::rand_range(-3, 3),
                                 false);
                }
            }
            else if(part == stretch::MOVERS)
            {
                // (only movers)
            }
            else if(room && blocks && part != stretch::SMALLS && extra_roll < break_pct(m))
            {
                add_platform(BREAKS, pick_x_away(prev_x, _gen_size, x, size, NORMAL), mid + sb::rand_range(-3, 3),
                             false);
            }
            else if(room && part != stretch::COMETS && sb::rand_range(0, 99) < spare_pct(m))
            {
                shelf_size spare = part == stretch::SMALLS ? SMALL : pick_size(m);
                add_platform(SHELF, pick_x_away(prev_x, _gen_size, x, size, spare), mid + sb::rand_range(-3, 3),
                             false, spare);
            }

            // Higher up, a one-jump "twin" level with the next chain platform, elsewhere.
            if(blocks && ! spring && ! catching && (part == stretch::MIXED || part == stretch::COMETS) && _platforms.size() < _platforms.max_size() - 5 &&
               sb::rand_range(0, 99) < twin_pct(m))
            {
                add_platform(BREAKS, pick_x_away(x, size, x, size, NORMAL), y + sb::rand_range(-2, 2), false);
            }

            _gen_size = size;
            _gen_y = y;
            _gen_x = x;
        }

        // -------------------------------------------------------------------------- zones, notices
        void start_zone_fade(int zone)
        {
            _next_zone = zone;
            _zone_fade = ZONE_FADE * 2;
            _backdrop.set_blending_enabled(true);
        }

        void step_zone()
        {
            if(_zone_fade > 0)
            {
                --_zone_fade;

                if(_zone_fade == ZONE_FADE)
                {
                    _zone = _next_zone;
                    _backdrop.set_item(*PLACES[_zone].backdrop);
                    bn::bg_palettes::set_transparent_color(PLACES[_zone].sky);
                    SB_SHOT("climb_zone");
                }

                fixed alpha = _zone_fade > ZONE_FADE ? fixed(_zone_fade - ZONE_FADE) / ZONE_FADE :
                                                       fixed(ZONE_FADE - _zone_fade) / ZONE_FADE;
                bn::blending::set_transparency_alpha(alpha);

                if(_zone_fade == 0)
                {
                    _backdrop.set_blending_enabled(false);
                    bn::blending::set_transparency_alpha(1);
                }
            }
        }

        void step_popups()
        {
            if(_notice_t > 0 && --_notice_t == 0)
            {
                _notice.clear();
            }

            if(_gotcha_t > 0 && --_gotcha_t == 0)
            {
                _gotcha.clear();
            }

            if(_popup_t <= 0)
            {
                return;
            }

            constexpr int POPUP_Y = -40;
            constexpr int drop[] = { 30, 20, 11, 4, -2, -1, 0 };
            int f = ORNAMENT_POPUP_FRAMES - _popup_t;
            --_popup_t;

            if(_popup_t == 0)
            {
                _popup.clear();
            }
            else if(f < 14)
            {
                if(f % 2 == 0)
                {
                    _popup.set(0, POPUP_Y + drop[f / 2], ORNAMENT_POPUPS[_popup_tier - 1], sb::text_color::YELLOW,
                               sb::align::CENTER);
                }
            }
            else if(_popup_t < 30)
            {
                _popup.set_visible((_popup_t / 4) % 2 == 0);
            }
        }

        // -------------------------------------------------------------------------- the HUD
        // The smallest height (metres) that earns `tier`, from the goal table, or -1 if none does.
        static int target_for(int tier)
        {
            constexpr int TOP = 100000;

            if(sb::progress::tier_for_result(sb::GAME_CLIMB, 0, TOP) < tier)
            {
                return -1;
            }

            int lo = 0, hi = TOP;

            while(lo < hi)
            {
                int mid = (lo + hi) / 2;

                if(sb::progress::tier_for_result(sb::GAME_CLIMB, 0, mid) >= tier)
                {
                    hi = mid;
                }
                else
                {
                    lo = mid + 1;
                }
            }

            return lo;
        }

        static constexpr int RIGHT_X = 98;

        // The Best box: the height and who climbed it. While you lead, only the height changes.
        void show_best(int best, const char* name)
        {
            bn::string<16> text(sb::to_text(best));
            text.append("m");
            _hud_best.set(RIGHT_X, -50, text, sb::text_color::YELLOW, sb::align::CENTER);

            if(! _best_is_mine || _hud_best_name.empty())
            {
                if(sb::text_width(name) <= 40)
                {
                    _hud_best_name.set(RIGHT_X, -36, name, sb::text_color::WHITE, sb::align::CENTER);
                }
                else
                {
                    _hud_best_name.clear();
                }
            }
        }

        void update_hud(bool force)
        {
            constexpr int LEFT_X = -99;

            if(force)
            {
                _hud_height_title.set(LEFT_X, -71, "Height", sb::text_color::WHITE, sb::align::CENTER);
                _hud_next_title.set(LEFT_X, -22, "Next", sb::text_color::WHITE, sb::align::CENTER);
                _hud_best_title.set(RIGHT_X, -71, "Best", sb::text_color::WHITE, sb::align::CENTER);
                int best = sb::best_score(sb::GAME_CLIMB);
                _best_is_mine = false;
                // (Dev ROM, started above the record: nothing to beat, and the box keeps the real one.)
                _new_best.start(_start_m > best ? 1000000 : best);

                if(best > 0)
                {
                    show_best(best, sb::best_name(sb::GAME_CLIMB));
                }
                else
                {
                    _hud_best.set(RIGHT_X, -50, "---", sb::text_color::WHITE, sb::align::CENTER);
                    _hud_best_name.clear();
                }

                _next_tier_shown = -1;
            }

            int m = metres();

            if(m != _shown_metres)
            {
                _shown_metres = m;

                if(m > 0 && _new_best.leading(m))
                {
                    show_best(m, sb::character_name(sb::player_character()));      // live (decision 0090)
                    _best_is_mine = true;
                }

                bn::string<16> text(sb::to_text(m));

                if(m < 10000)
                {
                    text.append("m");
                }

                _hud_height.set(LEFT_X, -50, text, sb::text_color::YELLOW, sb::align::CENTER);
            }

            int next = bn::max(sb::progress::earned_tier(sb::GAME_CLIMB), _popped_tier) + 1;

            if(next != _next_tier_shown)
            {
                _next_tier_shown = next;

                // The ornament itself (the one on the tree) and the height that earns it.
                int tier = bn::min(next, int(sb::progress::TIER_GOLD));
                int frame = sb::GAME_CLIMB * 3 + tier - 1;      // world_ornaments: game g's tier t is g * 3 + t - 1

                if(! _hud_ornament)
                {
                    _hud_ornament = bn::sprite_items::world_ornaments.create_sprite(LEFT_X, 0, frame);
                    _hud_ornament->set_bg_priority(0);
                }
                else
                {
                    _hud_ornament->set_tiles(bn::sprite_items::world_ornaments.tiles_item(), frame);
                }

                if(next > sb::progress::TIER_GOLD)
                {
                    _hud_next_at.set(LEFT_X, 16, "done!", sb::text_color::WHITE, sb::align::CENTER);
                }
                else
                {
                    int target = target_for(next);

                    if(target > 0)
                    {
                        bn::string<16> text(sb::to_text(target));
                        text.append("m");
                        _hud_next_at.set(LEFT_X, 16, text, sb::text_color::WHITE, sb::align::CENTER);
                    }
                    else
                    {
                        _hud_next_at.set(LEFT_X, 16, "---", sb::text_color::WHITE, sb::align::CENTER);
                    }
                }
            }
        }

        // -------------------------------------------------------------------------- drawing
        static void put(bn::sprite_ptr& s, fixed x, fixed screen_y)
        {
            bool on = screen_y > -110 && screen_y < 110;
            s.set_visible(on);

            if(on)
            {
                s.set_position(x, screen_y);
            }
        }

        void render()
        {
            // The backdrop drifts down slowly as you climb.
            place_backdrop();

            for(platform& p : _platforms)
            {
                fixed sy = _cam - p.y + 8 - SURFACE_ROW;
                int frame = p.look;
                const bn::sprite_item* item = &bn::sprite_items::climb_platforms;

                if(p.kind == BREAKS)
                {
                    item = p.block->item;
                    frame = break_frame(*p.block, p.state);
                }
                else if(p.kind == MOVER)
                {
                    frame = p.look + (_frames / 8) % 2;
                }
                else if(p.bob >= 0 && ((_frames + p.bob) / 20) % 2)
                {
                    frame = p.look + (p.size == WIDE ? 2 : 1);      // twinkling
                }

                if(! p.perch)
                {
                    p.sprite.set_tiles(item->tiles_item(), frame);
                }

                if(p.kind == MOVER)
                {
                    p.sprite.set_horizontal_flip(p.vx < 0);
                }

                if(p.right)
                {
                    p.right->set_tiles(item->tiles_item(), frame + 1);
                    put(p.sprite, p.x - 16, sy);
                    put(*p.right, p.x + 16, sy);
                }
                else
                {
                    put(p.sprite, p.x, sy);
                }

                if(p.spring)
                {
                    // The box stands on the shelf: its bottom row on the surface.
                    p.spring->set_tiles(bn::sprite_items::climb_spring.tiles_item(), p.spring_pop > 0 ? 1 : 0);
                    put(*p.spring, p.x + p.spring_dx, _cam - p.y - 16);
                }
            }

            for(int i = 0; i < _floor.size(); ++i)
            {
                put(_floor[i], -64 + i * 32, _cam + 8 - SURFACE_ROW);
            }

            if(_rocket)
            {
                tow_rocket& r = *_rocket;
                // Standing on its shelf it waits (frames 2-3: it glints and puffs now and then); flying, its flames flicker.
                int frame = r.standing ? 2 + ((r.t / 20) % 4 == 3) : (r.t / 4) % 2;
                r.sprite.set_tiles(bn::sprite_items::climb_tow_rocket.tiles_item(), frame);
                fixed bob = r.towing || r.leaving || r.standing ? fixed(0) : bn::degrees_lut_sin((r.t * 4) % 360) * 3;
                put(r.sprite, r.x, _cam - r.y + bob);

            }

            // Its trail: sprinkles and icing sugar that stay behind.
            for(int i = 0; i < _sprinkles.size(); )
            {
                sprinkle& k = _sprinkles[i];

                if(++k.t > SPRINKLE_FRAMES || _cam - k.y > 90)
                {
                    _sprinkles.erase(_sprinkles.begin() + i);
                    continue;
                }

                k.y -= fixed(k.t) / 16;
                put(k.sprite, k.x, _cam - k.y);
                ++i;
            }

            if(_moment)
            {
                // The old platforms twinkle out, the new ones appear from the bottom up.
                int from = _moment->new_level() ? _moment->new_level_from() : (_moment->old_level_shown() ? -200 : 200);

                for(platform& p : _platforms)
                {
                    if(_cam - p.y < from)
                    {
                        p.sprite.set_visible(false);

                        if(p.spring)
                        {
                            p.spring->set_visible(false);
                        }
                    }
                }
            }

            render_player();
        }

        void render_player()
        {
            int frame = sb::FRAME_SIDE;
            fixed sx = 1, sy = 1, angle = 0;

            if(_phase == phase::READY)
            {
                frame = sb::FRAME_DOWN;
            }
            else if(_phase == phase::FALLEN)
            {
                frame = sb::FRAME_SIT;
                angle = (_frames * 24) % 360;
            }
            else if(_moment)
            {
                frame = _moment->player_frame();
            }
            else if(_phase == phase::CATCH)
            {
                bool riding = _catch_t <= CATCH_DIVE + CATCH_CARRY;
                frame = _catch_t <= CATCH_DIVE ? sb::FRAME_CHEER : riding ? sb::FRAME_SIT : sb::FRAME_DOWN;
            }
            else if(_boost > 0)
            {
                frame = sb::FRAME_CHEER;
            }
            else if(_vy > _feel.bounce / 2)
            {
                frame = sb::FRAME_SIDE_WALK_A;
            }
            else if(_vy < 0)
            {
                frame = sb::FRAME_SIDE_WALK_B;
            }

            if(_flip > 0)
            {
                angle = (40 - _flip) * 9 * -_facing;

                if(angle < 0)
                {
                    angle += 360;
                }
            }

            if(_squash > 0)
            {
                // Landing: squashed flat, springing back over 6 frames.
                sy = fixed(1) - fixed(_squash) / 24;
                sx = fixed(1) + fixed(_squash) / 30;
            }
            else if(_vy > _feel.bounce * 3 / 4 && _phase == phase::PLAY)
            {
                sy = fixed(1.08);
                sx = fixed(0.94);
            }

            bool flip_x = (_moment ? ! _moment->facing_right() : _facing < 0) && frame != sb::FRAME_DOWN;
            // Zoomed out: the whole character at ZOOM (decision 0027), squashed on top of that.
            fixed zoom = _moment ? _moment->zoom() : ZOOM;
            sx *= zoom;
            sy *= zoom;

            if(sx != _mat_sx || sy != _mat_sy)
            {
                _mat.set_scale(sx, sy);
                _mat_sx = sx;
                _mat_sy = sy;
            }

            if(angle != _mat_angle)
            {
                _mat.set_rotation_angle(angle);
                _mat_angle = angle;
            }

            if(int(flip_x) + 1 != _mat_flip)
            {
                _mat.set_horizontal_flip(flip_x);
                _mat_flip = int(flip_x) + 1;
            }

            const bn::sprite_item& item = sb::character_sprite(sb::player_character());
            _player.set_tiles(item.tiles_item(), frame);
            _player_wrap.set_tiles(item.tiles_item(), frame);

            // The feet stay on the ground while scaled: the sprite scales round its middle, 16 * sy px above them.
            fixed screen_y = (_moment ? _moment->feet_y() : _cam - _y) - sy * 16;
            put(_player, _moment ? _moment->player_x() : _x, screen_y);

            if(_moment)
            {
                _player_wrap.set_visible(false);
                return;
            }

            if(_x > FIELD_HALF - 7 || _x < -FIELD_HALF + 7)
            {
                put(_player_wrap, _x > 0 ? _x - FIELD_W : _x + FIELD_W, screen_y);
            }
            else
            {
                _player_wrap.set_visible(false);
            }
        }

        friend class climb_controls;
    };

#ifdef SBT_CLIMB_BOT
    // Test builds only (make USERFLAGS=-DSBT_CLIMB_BOT=N): 1 weak, 2 average, 3 strong. It aims for the highest
    // platform it can still land on (it knows gingerbread breaks) and steers there. The weaker bots look again
    // less often and aim less well, like a person. (Stage 4 kept their aim and reaction times in screen pixels and
    // frames, so the smaller platforms count against them as they would against a person.)
    input climb_game::autopilot()
    {
        static int s_lag = 0;
        static fixed s_target_x;
        static bool s_has_target = false;
        static int s_error = 0;
        // (4, only in the sweep: slow and clumsy, so it often misses the edge of a platform. It shows what a
        // platform's size does: the others aim well enough to hit the smallest ones.)
        constexpr int LOOKS[] = { 9, 4, 1, 9 };         // looks again every ... frames
        constexpr int ERRORS[] = { 9, 5, 1, 20 };       // aims at most ... px off
        const int LOOK_EVERY = LOOKS[_bot - 1];
        const int AIM_ERROR = ERRORS[_bot - 1];
        input in;

        if(_phase == phase::READY || _phase == phase::MOMENT)
        {
            in.go = _phase == phase::MOMENT ? _frames % 64 == 0 : _frames > 30;
            return in;
        }

        if(++s_lag >= LOOK_EVERY)
        {
            s_lag = 0;
            // Where the feet will top out, frame by frame as step_player() moves them (bn::fixed's half-precision
            // multiply and divide made v^2 / 2g a few px too high with the stage 4 gravity).
            fixed apex = _y;

            for(fixed v = _vy - _grav; v > 0 && _boost == 0; v -= _grav)
            {
                apex += v;
            }

            // The highest surface it can land on: below the apex, and below the feet if already falling.
            fixed limit = _vy > 0 ? apex - 6 : _y;
            fixed best_y = -100000;
            s_has_target = false;

            for(const platform& p : _platforms)
            {
                if(p.state > 0)
                {
                    continue;
                }

                // A jack-in-the-box's lid if it can reach it, else the shelf it stands on (below the lid's top the
                // box doesn't stop you, so anywhere on the shelf will do).
                for(int lid = p.has_spring ? 1 : 0; lid >= 0; --lid)
                {
                    fixed top = lid ? p.y + SPRING_TOP : p.y;
                    fixed px = lid ? p.x + p.spring_dx : p.x;

                    if(p.kind == MOVER)
                    {
                        px += p.vx * 12;
                    }

                    if(top <= limit && top > best_y && top > _cam - 78)
                    {
                        best_y = top;
                        s_target_x = px;
                        s_has_target = true;
                        break;
                    }
                }
            }

            // A rocket it can reach on this bounce beats any platform (a person goes for it too): its feet must
            // get up to the rocket's touch box (see the touch test in collide()) and not be past it.
            if(_rocket && ! _rocket->towing && ! _rocket->leaving && _boost == 0)
            {
                const tow_rocket& r = *_rocket;

                if(_vy > 0 && apex >= r.y - BODY_H - 8 && _y <= r.y + 8)
                {
                    s_target_x = r.x;
                    s_has_target = true;
                }
            }

            s_error = sb::rand_range(-AIM_ERROR, AIM_ERROR);
        }

        if(s_has_target)
        {
            fixed d = wrap_dx(_x, s_target_x + s_error);

            // Brake early enough to stop over it.
            fixed stop = _vx * _vx / (_feel.friction * 2);

            if(d > 2 + (_vx > 0 ? stop : fixed(0)))
            {
                in.right = true;
            }
            else if(d < -2 - (_vx < 0 ? stop : fixed(0)))
            {
                in.left = true;
            }
        }

        return in;
    }
#endif

    // ============================================================================================== how to play
    // The controls pages (sb_controls.h), worded per decision 0018: Jingle Flap and Ping Pong are the model.
    constexpr sb::controls_label BOUNCE_LABELS[] = {
        { sb::KEY_DPAD, "", "Move" }, { 0, "", "out one side," }, { 0, "", "in the other" },
    };
    constexpr sb::controls_label PLATFORM_LABELS[] = {
        { 0, "Box", "big jump" }, { 0, "Cracked", "1 jump only" },
    };
    constexpr sb::controls_label PAUSE_LABELS[] = {
        { sb::KEY_START, "Start", "Pause" }, { 0, "", "How to play" },
    };
    constexpr sb::controls_page CONTROLS_PAGES[] = {
        { "Bounce", BOUNCE_LABELS, "You bounce by yourself. Don't fall!", sb::KEY_DPAD },
        { "Platforms", PLATFORM_LABELS, "Grab a cookie rocket for a free ride up!", 0 },
        { "Pause", PAUSE_LABELS, "A new place every 200 m!", sb::KEY_START },
    };
    // Once the gingerbread man has joined (decision 0082; no spoiler before that).
    constexpr sb::controls_page CONTROLS_PAGES_BABY[] = {
        { "Bounce", BOUNCE_LABELS, "Crumb catches you once!", sb::KEY_DPAD },
        CONTROLS_PAGES[1], CONTROLS_PAGES[2],
    };

    bn::span<const sb::controls_page> howto_pages()
    {
        return sb::progress::climb_baby_joined() ? bn::span<const sb::controls_page>(CONTROLS_PAGES_BABY) :
                                                   bn::span<const sb::controls_page>(CONTROLS_PAGES);
    }

    enum controls_page_index { PAGE_BOUNCE, PAGE_PLATFORMS, PAGE_PAUSE };

    // The Miyoo's screen shows a corner of the gingerbread house: bars and your character acting each page out.
    class climb_controls : public sb::controls_animation
    {
    public:
        explicit climb_controls(climb_game& game) :
            _game(game)
        {
        }

        void open() override
        {
            _game.set_hud_visible(false);
            _game.set_scene_visible(false);
            _game.backdrop().set_item(*PLACES[0].backdrop);
            _game.backdrop().set_blending_enabled(false);
            bn::blending::set_transparency_alpha(1);
            _mat = bn::sprite_affine_mat_ptr::create();
            const bn::sprite_item& item = sb::character_sprite(sb::player_character());
            _player = make(item, sb::FRAME_SIDE, Z_PLAYER);
            _player_wrap = make(item, sb::FRAME_SIDE, Z_PLAYER);
            _mat->set_scale(ZOOM);
            _player->set_affine_mat(*_mat);
            _player_wrap->set_affine_mat(*_mat);

            for(int i = 0; i < 2; ++i)
            {
                _shelves.push_back(make(bn::sprite_items::climb_platforms, F_SHELF, Z_PLATFORM));
            }

            _box = make(bn::sprite_items::climb_spring, 0, Z_SPRING);
            _rocket = make(bn::sprite_items::climb_tow_rocket, 2, Z_ROCKET);
        }

        sb::controls_state frame(int page, int t) override
        {
            // The gingerbread wall behind, below the first ledge of sweets.
            _game.backdrop().set_position(8 + sb::CONTROLS_SCREEN_X - 110, 48 + sb::CONTROLS_SCREEN_Y - 70);
            hide_all();

            if(page != PAGE_PAUSE)
            {
                _paused.clear();
            }

            switch(page)
            {
            case PAGE_BOUNCE:
                return act_bounce(t);

            case PAGE_PLATFORMS:
                return act_platforms(t);

            default:
                return act_pause(t);
            }
        }

        void close() override
        {
            _paused.clear();
            _player.reset();
            _player_wrap.reset();
            _mat.reset();
            _shelves.clear();
            _box.reset();
            _rocket.reset();
            // The backdrop back as the climb had it.
            _game.backdrop().set_item(*PLACES[_game._zone].backdrop);
            _game.backdrop().set_blending_enabled(false);
            bn::blending::set_transparency_alpha(1);
            _game._zone_fade = 0;
            _game.set_scene_visible(true);
            _game.set_hud_visible(true);
        }

    private:
        climb_game& _game;
        bn::optional<bn::sprite_affine_mat_ptr> _mat;
        bn::optional<bn::sprite_ptr> _player, _player_wrap, _box, _rocket;
        bn::vector<bn::sprite_ptr, 2> _shelves;
        sb::label _paused;

        static bn::sprite_ptr make(const bn::sprite_item& item, int frame, int z)
        {
            bn::sprite_ptr s = item.create_sprite(0, 0, frame);
            s.set_bg_priority(SPRITE_PRIORITY);
            s.set_z_order(z);
            s.set_visible(false);
            return s;
        }

        // A point in the Miyoo's screen (lx 0..71, ly 0..55) to Butano coordinates.
        static fixed bx(fixed lx)
        {
            return sb::CONTROLS_SCREEN_X + lx - 120;
        }

        static fixed by(fixed ly)
        {
            return sb::CONTROLS_SCREEN_Y + ly - 80;
        }

        void hide_all()
        {
            for(bn::optional<bn::sprite_ptr>* s : { &_player, &_player_wrap, &_box, &_rocket })
            {
                if(*s)
                {
                    (*s)->set_visible(false);
                }
            }

            for(bn::sprite_ptr& s : _shelves)
            {
                s.set_visible(false);
            }
        }

        static void show(bn::optional<bn::sprite_ptr>& s, fixed lx, fixed ly)
        {
            s->set_position(bx(lx), by(ly));
            s->set_visible(true);
        }

        // A shelf whose surface is at (lx, ly).
        void shelf(int i, int frame, fixed lx, fixed ly)
        {
            bn::sprite_ptr& s = _shelves[i];
            s.set_tiles(bn::sprite_items::climb_platforms.tiles_item(), frame);
            s.set_position(bx(lx), by(ly) + 8 - SURFACE_ROW);
            s.set_visible(true);
        }

        // The player with the feet at (lx, ly); wraps at the Miyoo's screen edges like the playfield.
        void player(int frame, fixed lx, fixed ly, bool left, fixed angle = 0)
        {
            const bn::sprite_item& item = sb::character_sprite(sb::player_character());
            _player->set_tiles(item.tiles_item(), frame);
            _player_wrap->set_tiles(item.tiles_item(), frame);
            _mat->set_horizontal_flip(left);
            _mat->set_rotation_angle(angle);
            show(_player, lx, ly - 12);         // (scaled to ZOOM: 24 px tall, the middle 12 px above the feet)

            if(lx > sb::CONTROLS_SCREEN_W - 6)
            {
                show(_player_wrap, lx - sb::CONTROLS_SCREEN_W, ly - 12);
            }
            else if(lx < 6)
            {
                show(_player_wrap, lx + sb::CONTROLS_SCREEN_W, ly - 12);
            }
        }

        // A bounce of `height` px every `period` frames: the feet's height above the surface at frame t.
        static fixed hop(int t, int period, int height)
        {
            int k = t % period;
            int half = period / 2;
            int d = k - half;
            return fixed(height) - fixed(height) * d * d / (half * half);
        }

        // ---- Bounce: two shelves side by side; you bounce along to the right, out of one side and back in.
        sb::controls_state act_bounce(int t)
        {
            sb::controls_state state;
            constexpr int SURF = 50;
            shelf(0, F_SHELF, 18, SURF);
            shelf(1, F_SHELF, 54, SURF);
            int k = t % 294;
            fixed lx = fixed(k) * 72 / 294;     // right round once in 294 frames (7 bounces)
            fixed h = hop(t, 42, 29);      // 29 px (was 22): the higher bounce of decision 0035
            int frame = h > 20 ? sb::FRAME_SIDE_WALK_A : sb::FRAME_SIDE;
            player(frame, lx, SURF - h, false);
            state.dpad = 1;
            return state;
        }

        // ---- Platforms: a jack-in-the-box throws you up; a cracked cookie holds you for one jump, then breaks (v0.6.1; it
        // stands for every place's one-jump block); the gingerbread rocket takes you up (decision 0101).
        sb::controls_state act_platforms(int t)
        {
            sb::controls_state state;
            constexpr int SURF = 50;
            int k = t % 300;

            if(k < 80)
            {
                // Fall onto the box, it pops, and up you go out of the top.
                int s = k;
                shelf(0, F_SHELF, 36, SURF);
                bool popped = s >= 22;
                _box->set_tiles(bn::sprite_items::climb_spring.tiles_item(), popped ? 1 : 0);
                show(_box, 36, SURF - 16);
                fixed feet = popped ? fixed(SURF - SPRING_TOP) - (s - 22) * 3 : fixed(-10) + s * s * fixed(0.1);
                fixed angle = popped ? fixed(((s - 22) * 12) % 360) : fixed(0);
                player(popped ? sb::FRAME_SIDE_WALK_A : sb::FRAME_SIDE_WALK_B, 38, feet, false, angle);
            }
            else if(k >= 200)
            {
                // Fall onto the rocket's shelf, catch hold, and up you both go out of the top.
                constexpr int GRAB = 22;
                int s = k - 200;
                shelf(0, F_SHELF, 36, SURF);
                int up = s < GRAB ? 0 : (s - GRAB) * (s - GRAB) / 12;
                bool gone = up > 80;
                _rocket->set_tiles(bn::sprite_items::climb_tow_rocket.tiles_item(), s < GRAB ? 2 : (s / 4) % 2);

                if(! gone)
                {
                    show(_rocket, 36, SURF - ROCKET_STAND - up);
                    // (As in the game: your feet are 28 px under its middle, so it lifts off before you do.)
                    fixed feet = s < GRAB ? fixed(-10) + s * s * fixed(0.1) :
                                            bn::min(fixed(SURF), fixed(SURF - ROCKET_STAND - up + 28));
                    player(s < GRAB ? sb::FRAME_SIDE_WALK_B : sb::FRAME_CHEER, 36, feet, false);
                }
            }
            else
            {
                // Fall onto the cracked cookie, bounce off it once ... and it bursts into crumbs, so
                // on the way back down you drop right through where it was.
                // (It sits higher than the box's shelf, so its crumbs have room to fall in the small screen.)
                constexpr int COOKIE_SURF = 38;
                constexpr int LAND = 22;        // -10 + 0.1 s^2 reaches the cookie (38) at s = 22
                int s = k - 80;
                fixed feet;
                bool rising = false;

                if(s < LAND)
                {
                    feet = fixed(-10) + s * s * fixed(0.1);
                }
                else
                {
                    int u = s - LAND;           // the same speed back up (4.4 px/frame), the same gravity
                    feet = fixed(COOKIE_SURF) - u * fixed(4.4) + u * u * fixed(0.1);
                    rising = u < 22;
                }

                int broke = s < LAND ? 0 : s - LAND + 1;    // as platform::state in the game

                if(broke <= BREAK_BITS_END)
                {
                    int n = bn::max(broke - BREAK_BURST_END, 0);
                    fixed drop = fixed(bn::min(n, 40) * (n + 1)) / 80;    // the bits fall (slower than in the game,
                                                                            // so the crumbs show in the small screen)
                    shelf(0, break_frame(COOKIE, broke), 36, COOKIE_SURF + drop);
                }

                player(rising ? sb::FRAME_SIDE_WALK_A : sb::FRAME_SIDE_WALK_B, 36, feet, false);
            }

            return state;
        }

        // ---- Pause: Start, and the climb stops.
        sb::controls_state act_pause(int t)
        {
            sb::controls_state state;
            constexpr int SURF = 50;
            int lt = t % 90;
            shelf(0, F_SHELF, 36, SURF);
            fixed h = lt < 36 ? hop(lt, 36, 20) : fixed(13);
            player(sb::FRAME_SIDE, 36, SURF - h, false);

            if(lt >= 30 && lt < 40)
            {
                state.pressed = sb::KEY_START;
            }

            if(lt >= 36)
            {
                if(_paused.empty())
                {
                    _paused.set(sb::CONTROLS_SCREEN_X + sb::CONTROLS_SCREEN_W / 2 - 120, sb::CONTROLS_SCREEN_Y + 8 - 80,
                                "Paused", sb::text_color::WHITE, sb::align::CENTER);
                }
            }
            else
            {
                _paused.clear();
            }

            return state;
        }
    };

    // ============================================================================================== results
    constexpr int CRUMB_SHORT_M = 200;      // under this, Crumb offers you a crumb

    // The result box: the height, the best and NEW RECORD!, then Play again / Back to map. Returns true to play again.
    // Once he has joined, Crumb stands in it and says something (decision 0101).
    bool show_results(const climb_game& game)
    {
        int m = game.metres();
        // The record first, then the ornament: award_ornament() saves the tier and then waits on its banner, so a
        // power-off during the banner must not lose the record. (The banner plays its jingle: the box then doesn't.)
        bool record = m > 0 && ! game.test_climb() && sb::submit_score(sb::GAME_CLIMB, m, sb::player_character());
        bool banner = ! game.test_climb() && sb::award_ornament(sb::GAME_CLIMB, 0, m) > 0;
        sb::show_top5_place();

        if(! banner)
        {
            sb::play_jingle(record ? bn::music_items::jingle_record : bn::music_items::jingle_over);
        }

        constexpr int x = 3, y = 1, w = 24, h = 12;
        sb::panel(x, y, w, h);
        sb::label title, result, best, record_label;
        // With Crumb the lines stand closer together, to make room for him.
        bool with_crumb = game.has_baby();
        bn::optional<sb::climb::results_crumb> crumb;
        constexpr const char* fell[] = { "You fell!", "Cookie crumbled!", "That's a long way down!" };     // (the last: from 200 m)
        static int last = -1;
        title.set(0, with_crumb ? -63 : -64, game.test_climb() ? "Practice: not saved!" : fell[sb::pick_line(m >= 200 ? 3 : 2, last)], sb::text_color::BLUE, sb::align::CENTER);

        bn::string<32> text("Height: ");
        text.append(sb::to_text(m));
        text.append(" m");
        result.set(0, with_crumb ? -48 : -44, text, sb::text_color::DARK, sb::align::CENTER);

        bn::string<48> best_text("{ Best: ");
        best_text.append(sb::climb_best_text(false));

        if(sb::text_width(best_text) > (w - 2) * 8)
        {
            best_text = "{ Best: ";
            best_text.append(sb::to_text(sb::best_score(sb::GAME_CLIMB)));
            best_text.append(" m");
        }

        best.set(0, with_crumb ? -34 : -24, best_text, sb::text_color::RED, sb::align::CENTER);

        for(int t = 0; t < 50; ++t)
        {
            if(record && t % 20 == 0)
            {
                record_label.set(0, with_crumb ? -20 : -6, "{ NEW RECORD! {", sb::text_color::YELLOW, sb::align::CENTER);
            }

            // (A few frames in: by then the tiles of the pages before this one are free.)
            if(with_crumb && t == 8)
            {
                crumb.emplace(record ? sb::climb::results_crumb::mood::CHEER :
                              m < CRUMB_SHORT_M ? sb::climb::results_crumb::mood::OFFER :
                                                  sb::climb::results_crumb::mood::FRIENDLY, game.frames());
            }

            if(crumb)
            {
                crumb->update();
            }

            sb::update();
        }

        SB_SHOT("climb_results");

        if(record)
        {
            sb::sfx(bn::sound_items::sfx_record);
        }

        constexpr bn::string_view items[] = { "Play again", "Back to map" };
        int choice = sb::menu(8, 13, items, 0, true, crumb ? &*crumb : nullptr);
        sb::panel_clear();
        return choice == 0;
    }
}

// The best record on the map, the intro, the High scores screen and the ornament card: "523 m by Adam".
bn::string<40> sb::climb_best_text(bool compact)
{
    bn::string<40> text;
    int best = best_score(GAME_CLIMB);

    if(best > 0)
    {
        text.append(to_text(best));
        text.append(" m");
        text.append(compact ? "  " : " by ");
        text.append(best_name(GAME_CLIMB));
    }

    return text;
}

void sb::climb_run()
{
    bn::bg_palettes::set_transparent_color(PLACES[0].sky);

    {
        climb_game game;
        play_music(bn::music_items::catch_song);
        fade_in();

        // How to play: the picture pages (and the next-ornament card) the first time, and in the pause menu.
        climb_controls controls(game);
        bool quit = ! game_intro_pages(GAME_CLIMB, howto_pages(), controls);
#ifdef SBT_CLIMB_BOT
        int run = 0;

        if(SBT_CLIMB_BOT == 4)
        {
            game.sweep_start(0);
            game.reset();
        }
#endif

        while(! quit)
        {
            game.show_ready();
            SB_SHOT("climb_ready");

            while(true)
            {
                input in;
                in.left = bn::keypad::left_held();
                in.right = bn::keypad::right_held();
                in.go = bn::keypad::a_pressed() || (game.in_moment() && bn::keypad::b_pressed());
                in.start = bn::keypad::start_pressed();
#ifdef SBT_CLIMB_BOT
                in = game.autopilot();
#endif
#ifdef SB_DEV
                if(bn::keypad::r_pressed())
                {
                    game.call_rocket();
                }

                if(bn::keypad::up_pressed() || bn::keypad::down_pressed())
                {
                    game.pick_place(bn::keypad::up_pressed() ? 1 : -1);
                }

                if(bn::keypad::l_pressed())
                {
                    game.switch_baby();
                }
#endif

                if((in.start || bn::keypad::start_pressed()) && ! game.in_moment())
                {
                    game.set_hud_visible(false);
                    set_controls_pages(howto_pages(), &controls, GAME_CLIMB);     // (the baby may have just joined)
                    bool leave = game_pause();
                    game.set_hud_visible(true);

                    if(leave)
                    {
                        quit = true;
                        break;
                    }

                    continue;
                }

                bool playing = game.update(in);
                sb::update();

#ifdef SBT_CLIMB_BOT
                if(game.sweep_done())
                {
                    break;
                }
#endif

                if(! playing)
                {
                    break;
                }
            }

            if(quit)
            {
                // Quit mid-climb: the height so far still counts as a record, and an ornament it already reached
                // (its pop-up showed) is kept, with the banner, so it's saved and the map hands it over.
                int m = game.metres();

                if(m > 0 && ! game.test_climb())
                {
                    submit_score(GAME_CLIMB, m, player_character());
                }

                if(! game.test_climb() &&
                   progress::tier_for_result(GAME_CLIMB, 0, m) > progress::earned_tier(GAME_CLIMB))
                {
                    game.clear_hud();
                    award_ornament(GAME_CLIMB, 0, m);
                }

                game.clear_hud();
                show_top5_place();

                break;
            }

#ifdef SBT_CLIMB_BOT
            ++run;

            if(SBT_CLIMB_BOT == 4)
            {
                game.sweep_log();
                game.sweep_start(run);
                game.reset();
                continue;
            }

            BN_LOG("climb: run ", run, " end height ", game.metres(), " frames ", game.frames(), " springs ",
                   game.springs(), " rocket ", game.boosts(), " blocks ", game.blocks_broken());
            submit_score(GAME_CLIMB, game.metres(), player_character());
            progress::report_result(GAME_CLIMB, 0, game.metres());
            game.reset();
            continue;
#endif

            game.clear_hud();
            game.clear_crumb();     // (he may still be flying home; now he's on the results)
            bool again = show_results(game);

            if(! again)
            {
                break;
            }

            game.reset();
            play_music(bn::music_items::catch_song);
        }

        fade_out();
        game.clear_hud();
        set_controls_pages({}, nullptr);    // the pause menu forgets the pages (they point at `controls`)
        bn::blending::set_transparency_alpha(1);
    }

    panel_clear();
}
