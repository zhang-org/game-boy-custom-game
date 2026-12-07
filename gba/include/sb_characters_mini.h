// The 16x16 "mini" family characters, for games that put everyone on one screen (Snowball Fight's arena),
// and the player marker (an arrow over the head, a ring under the feet).
// Art: graphics/characters/chr_<name>_mini.bmp, chr_mini_arrow.bmp and chr_mini_ring.bmp, drawn by
// tools/art/make_characters_mini.py from the same table as the 16x32 sprites (see sb_characters.h).
//
//   bn::sprite_ptr me = sb::character_mini_sprite(id).create_sprite(x, y, sb::MINI_DOWN);
//   me.set_tiles(sb::character_mini_sprite(id).tiles_item(), sb::MINI_SIDE_WALK_A);   // + set_horizontal_flip
//
// Marker, for a mini at x, y:
//   ring:  mini_ring_sprite() at (x, y + 2), with a higher z_order than the mini (drawn behind it). It's 32x16 and
//          24 px across, so it shows on both sides of the feet and in front of them.
//   arrow: mini_arrow_sprite() at (x, y - 14): it floats 2 px over the head. MINI_ARROW_BOB is drawn a pixel lower
//          in its frame, so keep the same y and alternate the two frames for a bob.
#ifndef SB_CHARACTERS_MINI_H
#define SB_CHARACTERS_MINI_H

#include "bn_color.h"
#include "bn_sprite_item.h"
#include "bn_sprite_ptr.h"

namespace sb
{
    // Frames in every mini sheet (16x16 each). SIDE frames face right: set_horizontal_flip(true) for left.
    enum mini_frame
    {
        MINI_DOWN = 0, MINI_DOWN_WALK_A, MINI_DOWN_WALK_B,
        MINI_UP, MINI_UP_WALK_A, MINI_UP_WALK_B,
        MINI_SIDE, MINI_SIDE_WALK_A, MINI_SIDE_WALK_B,
        MINI_DOWN_WINDUP, MINI_UP_WINDUP, MINI_SIDE_WINDUP,  // arm back, snowball in the hand (the only "tell")
        MINI_DOWN_THROW, MINI_UP_THROW, MINI_SIDE_THROW,     // arm forward: the ball has just left
        MINI_HIT,           // a snowball splat on the face, eyes squeezed shut, arms flung out
        MINI_KNOCKED_DOWN,  // lying on the snow (head left, feet right), dizzy stars
        MINI_CHEER,         // arms up, happy: the winner
        MINI_ROLL,          // a roll to the right: 4 frames, curled up, a quarter turn further each (flip for left)
        MINI_TUCK_DOWN = MINI_ROLL + 4,     // curled up, from the front
        MINI_TUCK_UP,       // ... from behind
        MINI_TUCK_OVER,     // ... from behind, upside down
        MINI_TUCK_SEAT,     // ... the seat and boots, going over
        MINI_FRAME_COUNT
    };

    // Frames of the arrow sheet (16x16 each).
    enum mini_arrow_frame
    {
        MINI_ARROW = 0,         // yellow arrow pointing down at the player
        MINI_ARROW_BOB,         // the same, a pixel lower: alternate the two for a bob
        MINI_ARROW_FRAME_COUNT
    };

    // Frames of the ring sheet (32x16 each).
    enum mini_ring_frame
    {
        MINI_RING = 0,          // yellow ring on the snow (the player)
        MINI_RING_FLASH,        // white ring (blink it while the player can't be hit)
        MINI_RING_RED,          // team rings (no game uses them now), the same colours as mini_team_color()
        MINI_RING_BLUE,
        MINI_RING_GREEN,
        MINI_RING_FRAME_COUNT
    };

    // Teams for set_mini_team(), in the same order as the team rings.
    enum mini_team
    {
        MINI_NO_TEAM = -1, MINI_TEAM_RED, MINI_TEAM_BLUE, MINI_TEAM_GREEN, MINI_TEAM_COUNT
    };

    // Every mini sheet uses the same palette layout (see make_characters_mini.py). Colours 14 and 15 are the
    // scarf (Adam and Charly: their collar), and the team colour goes there.
    constexpr int mini_scarf_color_index = 14;
    constexpr int mini_scarf_shade_color_index = 15;

    // 16x16 sprite sheet for a character (the same ids as character_sprite()). Like character_sprite(), anyone
    // whose Santa hat is on gets the copy with the hat (decisions 0058 and 0091); it only changes on the map.
    const bn::sprite_item& character_mini_sprite(int character);

    // The player marker.
    const bn::sprite_item& mini_arrow_sprite();
    const bn::sprite_item& mini_ring_sprite();

    // A team colour (shade = the darker one, for the scarf's shadow).
    bn::color mini_team_color(int team, bool shade = false);

    // Dresses a mini in a team's scarf (MINI_NO_TEAM puts their own scarf back). It recolours the sprite's
    // palette, which every sprite of that character shares: fine, as each person is on screen once.
    void set_mini_team(bn::sprite_ptr& sprite, int character, int team);

#ifdef SB_DEV
    // Dev ROM: the dev menu's "Mini art" page. Every mini on the snow, animated, with the markers.
    void mini_art_gallery();
#endif
}

#endif
