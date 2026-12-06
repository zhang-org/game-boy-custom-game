// The family characters. Art: graphics/characters/chr_<name>.bmp (16x32 frames, see
// tools/art/make_characters.py for the frame order and how to change someone's look).
#ifndef SB_CHARACTERS_H
#define SB_CHARACTERS_H

#include "bn_sprite_item.h"
#include "bn_sprite_palette_ptr.h"     // (for refresh_player_sprite()'s callers)

namespace sb
{
    constexpr int character_count = 10;

    // Frames in every character sheet. SIDE frames face right: use set_horizontal_flip(true) for left.
    enum character_frame
    {
        FRAME_DOWN = 0, FRAME_DOWN_WALK_A, FRAME_DOWN_WALK_B,
        FRAME_UP, FRAME_UP_WALK_A, FRAME_UP_WALK_B,
        FRAME_SIDE, FRAME_SIDE_WALK_A, FRAME_SIDE_WALK_B,
        FRAME_SIT,       // sitting, facing the viewer (sled)
        FRAME_SIDE_SIT,  // sitting, facing right (riding, fishing)
        FRAME_CHEER,     // arms up, happy
        FRAME_COUNT
    };

    // 16x32 sprite sheet for a character. Create sprites with
    //   sb::character_sprite(id).create_sprite(x, y, sb::FRAME_DOWN)
    // and change frame with sprite.set_tiles(sb::character_sprite(id).tiles_item(), frame).
    //
    // The player's Santa hat (decision 0058): for the player (sb::player_character()), while their own
    // progress::santa_hat_on(player) (saved per character, v0.6.1),
    // it gives the same sheet with the Santa hat Cherry knitted for them, so every game shows it without asking. For
    // the player it always returns the same object, refreshed on each call. The hat sheet's palette is the plain
    // sheet's (make_characters.py: the same palette, or for Bo and Charly the same with the hidden hair shine slot
    // turned red), so it never costs another sprite palette.
    const bn::sprite_item& character_sprite(int character);

    // Like character_sprite(), but anyone's own saved Santa hat shows (the hat is saved per character, v0.6.1), not
    // just the player's. Only for screens that show each person as "a choice of who you are" (character select);
    // everywhere else only the player wears it.
    const bn::sprite_item& character_sprite_as_saved(int character);

    // After the hat goes on or off: updates the object character_sprite() gave for the player. A sprite that already
    // shows the player still has the old palette: call sprite.palette().set_colors(item.palette_item()) and set its
    // tiles again (Cherry's talk on the town map does). Changing palette colours in place adds no palette.
    void refresh_player_sprite();

    // First name shown on screen (short: max 7 letters).
    const char* character_name(int character);

    // Character ids (the order of the table in sb_characters.cpp), for code that means one person.
    namespace chr
    {
        constexpr int ADAM = 0, CHARLY = 1, BILLY = 2, BO = 3, CHERRY = 4, LILLIAN = 5, CHENG = 6, ELLA = 7,
                      AIDEN = 8, ALYSSA = 9;
    }

    // ------------------------------------------------------------------------ NPC roles and stand-ins (0018)
    // Every person the town map puts somewhere has a role. Each role has a default person and a stand-in, who
    // takes over when the player IS the default (so a role is never empty because you play as that person).
    //   - The guides are the exception: they have no stand-in. Playing as Adam, Charly is the only guide the
    //     whole time (GUIDE_ADAM is empty), and the other way round.
    //   - A stand-in leaves their own role empty while they stand in (one person can't be in two places).
    //     There are 10 people and 10 roles, and the player is one of them, so exactly one role is empty:
    //     the player's own guide role, or the stand-in's own role.
    //   - No stand-in is a guide, and the igloo's fisher is nobody's stand-in, so the igloo is never empty.
    // The house roles go by house (decision 0011's family houses), so the map team can match them to its spots
    // (world_npc_spots' favourite = npc_role_default's name). Any game can ask too: Ice Fishing's King of the
    // Pond helper is npc_role_filler(npc_role::IGLOO_FISHER, player_character()).
    namespace npc_role
    {
        enum id : int
        {
            GUIDE_ADAM,         // by the big tree: Adam (no stand-in)
            GUIDE_CHARLY,       // by the big tree: Charly (no stand-in)
            IGLOO_FISHER,       // the pond igloo: Billy (gives the King bait after the fishing Gold)
            CHEN_HOUSE,         // Lillian
            PENG_HOUSE_A,       // Cheng
            PENG_HOUSE_B,       // Bo
            QIU_HOUSE,          // Cherry
            WANG_HOUSE_A,       // Aiden
            WANG_HOUSE_B,       // Ella
            WANG_HOUSE_C,       // Alyssa
            COUNT
        };
    }

    constexpr int npc_role_count = npc_role::COUNT;

    // The role's default person, and its stand-in (-1 for the guides). -1 / -1 for a bad role.
    int npc_role_default(int role);
    int npc_role_stand_in(int role);

    // Who fills the role when `player` is the player's character: the default, the stand-in (the player is the
    // default), or -1 = nobody stands there this time (a guide the player is, or a stand-in's own role).
    int npc_role_filler(int role, int player);

    // True when npc_role_filler() gives the stand-in (lines that fit someone helping out, e.g. at the igloo).
    bool npc_role_stood_in(int role, int player);

    // The role whose default is `character` (-1 if none).
    int npc_role_of(int character);

    // A short name for logs and the dev ROM ("IGLOO_FISHER").
    const char* npc_role_name(int role);

#ifdef SB_DEV
    // Dev ROM only (sb::dev::boot()): checks the table for every player and logs "CHECK FAIL npc_roles ..." or
    // "EV npc_roles ok <checks>". Returns true when it passed.
    bool npc_roles_selfcheck();
#endif
}

#endif
