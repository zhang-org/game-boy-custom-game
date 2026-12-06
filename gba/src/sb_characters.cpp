#include "sb_characters.h"

#ifdef SB_DEV
    #include "bn_log.h"
#endif

#include "bn_sprite_items_chr_adam.h"
#include "bn_sprite_items_chr_aiden.h"
#include "bn_sprite_items_chr_alyssa.h"
#include "bn_sprite_items_chr_billy.h"
#include "bn_sprite_items_chr_bo.h"
#include "bn_sprite_items_chr_charly.h"
#include "bn_sprite_items_chr_cheng.h"
#include "bn_sprite_items_chr_cherry.h"
#include "bn_sprite_items_chr_ella.h"
#include "bn_sprite_items_chr_lillian.h"
#include "bn_sprite_items_chr_adam_hat.h"
#include "bn_sprite_items_chr_aiden_hat.h"
#include "bn_sprite_items_chr_alyssa_hat.h"
#include "bn_sprite_items_chr_billy_hat.h"
#include "bn_sprite_items_chr_bo_hat.h"
#include "bn_sprite_items_chr_charly_hat.h"
#include "bn_sprite_items_chr_cheng_hat.h"
#include "bn_sprite_items_chr_ella_hat.h"
#include "bn_sprite_items_chr_lillian_hat.h"

#include "sb_core.h"
#include "sb_progress.h"

namespace sb
{
    namespace
    {
        struct character_entry
        {
            const bn::sprite_item& sprite;
            const bn::sprite_item& hat;     // the same frames with the Santa hat Cherry knits for the player (decision
                                            // 0058; chr_<name>_hat.bmp, make_characters.py). Cherry: her own sheet
            const char* name;
        };

        // To add someone: draw graphics/characters/chr_<name>.bmp (+ .json) and its hat copy, add a line here and
        // bump character_count in sb_characters.h.
        constexpr character_entry characters[character_count] = {
            { bn::sprite_items::chr_adam, bn::sprite_items::chr_adam_hat, "Adam" },
            { bn::sprite_items::chr_charly, bn::sprite_items::chr_charly_hat, "Charly" },
            { bn::sprite_items::chr_billy, bn::sprite_items::chr_billy_hat, "Billy" },
            { bn::sprite_items::chr_bo, bn::sprite_items::chr_bo_hat, "Bo" },
            { bn::sprite_items::chr_cherry, bn::sprite_items::chr_cherry, "Cherry" },
            { bn::sprite_items::chr_lillian, bn::sprite_items::chr_lillian_hat, "Lillian" },
            { bn::sprite_items::chr_cheng, bn::sprite_items::chr_cheng_hat, "Cheng" },
            { bn::sprite_items::chr_ella, bn::sprite_items::chr_ella_hat, "Ella" },
            { bn::sprite_items::chr_aiden, bn::sprite_items::chr_aiden_hat, "Aiden" },
            { bn::sprite_items::chr_alyssa, bn::sprite_items::chr_alyssa_hat, "Alyssa" },
        };

        // A hat copy must have the same frames as the plain sheet (the games pick frames by number).
        constexpr bool same_frames()
        {
            for(const character_entry& c : characters)
            {
                if(c.hat.tiles_item().graphics_count() != c.sprite.tiles_item().graphics_count() ||
                   c.hat.shape_size() != c.sprite.shape_size())
                {
                    return false;
                }
            }

            return true;
        }

        static_assert(same_frames(), "a chr_<name>_hat sheet has different frames from chr_<name>");

        // What character_sprite() gives for the player: one object, so code that keeps the reference (the town map)
        // sees the hat go on or off (refresh_player_sprite()).
        bn::sprite_item g_player_sprite = bn::sprite_items::chr_adam;
    }

    const bn::sprite_item& character_sprite(int character)
    {
        if(character == player_character())
        {
            refresh_player_sprite();
            return g_player_sprite;
        }

        return characters[character].sprite;
    }

    const bn::sprite_item& character_sprite_as_saved(int character)
    {
        if(character == player_character())
        {
            return character_sprite(character);
        }

        const character_entry& c = characters[character];
        return progress::santa_hat_on(character) ? c.hat : c.sprite;
    }

    void refresh_player_sprite()
    {
        const character_entry& c = characters[player_character()];
        g_player_sprite = progress::santa_hat_on(player_character()) ? c.hat : c.sprite;
    }

    const char* character_name(int character)
    {
        return characters[character].name;
    }

    // ------------------------------------------------------------------------ NPC roles and stand-ins (0018)
    namespace
    {
        struct npc_role_entry
        {
            const char* name;
            int person;
            int stand_in;       // -1 = none (the guides)
        };

        // Stand-ins: a housemate where the house has one to spare, otherwise someone from the Wang house (three
        // people). Never a guide, and never Billy: the igloo (King bait) must never be left empty.
        constexpr npc_role_entry npc_roles[npc_role_count] = {
            { "GUIDE_ADAM", chr::ADAM, -1 },
            { "GUIDE_CHARLY", chr::CHARLY, -1 },
            { "IGLOO_FISHER", chr::BILLY, chr::LILLIAN },
            { "CHEN_HOUSE", chr::LILLIAN, chr::ALYSSA },
            { "PENG_HOUSE_A", chr::CHENG, chr::BO },
            { "PENG_HOUSE_B", chr::BO, chr::CHENG },
            { "QIU_HOUSE", chr::CHERRY, chr::AIDEN },
            { "WANG_HOUSE_A", chr::AIDEN, chr::ELLA },
            { "WANG_HOUSE_B", chr::ELLA, chr::ALYSSA },
            { "WANG_HOUSE_C", chr::ALYSSA, chr::ELLA },
        };

        bool valid_role(int role)
        {
            return role >= 0 && role < npc_role_count;
        }
    }

    int npc_role_default(int role)
    {
        return valid_role(role) ? npc_roles[role].person : -1;
    }

    int npc_role_stand_in(int role)
    {
        return valid_role(role) ? npc_roles[role].stand_in : -1;
    }

    int npc_role_of(int character)
    {
        for(int role = 0; role < npc_role_count; ++role)
        {
            if(npc_roles[role].person == character)
            {
                return role;
            }
        }

        return -1;
    }

    int npc_role_filler(int role, int player)
    {
        if(! valid_role(role))
        {
            return -1;
        }

        const npc_role_entry& entry = npc_roles[role];

        if(entry.person == player)
        {
            return entry.stand_in;      // -1 for a guide: the other brother guides alone
        }

        // Is this role's person standing in for the player's role? Then they're over there, and this spot is empty.
        int player_role = npc_role_of(player);

        if(player_role >= 0 && npc_roles[player_role].stand_in == entry.person)
        {
            return -1;
        }

        return entry.person;
    }

    bool npc_role_stood_in(int role, int player)
    {
        return valid_role(role) && npc_roles[role].person == player && npc_roles[role].stand_in >= 0;
    }

    const char* npc_role_name(int role)
    {
        return valid_role(role) ? npc_roles[role].name : "?";
    }

#ifdef SB_DEV
    bool npc_roles_selfcheck()
    {
        int checks = 0;
        int failures = 0;

        auto check = [&](bool ok, int player, int role, const char* why) {
            ++checks;

            if(! ok)
            {
                ++failures;
                BN_LOG("CHECK FAIL npc_roles ", player >= 0 ? character_name(player) : "-", " ",
                       npc_role_name(role), " ", why);
            }
        };

        // The table itself: every person is the default of exactly one role, no stand-in is a guide, Billy or
        // the role's own person, and only the guides have no stand-in.
        for(int c = 0; c < character_count; ++c)
        {
            int roles = 0;

            for(int role = 0; role < npc_role_count; ++role)
            {
                roles += npc_roles[role].person == c;
            }

            check(roles == 1, c, npc_role_of(c), "not the default of exactly one role");
        }

        for(int role = 0; role < npc_role_count; ++role)
        {
            int in = npc_roles[role].stand_in;
            bool guide = role == npc_role::GUIDE_ADAM || role == npc_role::GUIDE_CHARLY;
            check(guide == (in < 0), -1, role, "stand-in missing, or a guide with one");
            check(in != chr::ADAM && in != chr::CHARLY && in != chr::BILLY && in != npc_roles[role].person &&
                  in < character_count, -1, role, "bad stand-in");
        }

        // Every player: nobody twice, the player never, exactly one role empty, the guides' rule, the igloo filled.
        for(int player = 0; player < character_count; ++player)
        {
            bool seen[character_count] = {};
            int empty = 0;

            for(int role = 0; role < npc_role_count; ++role)
            {
                int who = npc_role_filler(role, player);

                if(who < 0)
                {
                    ++empty;
                    continue;
                }

                check(who < character_count && who != player, player, role, "filled by the player or nobody real");
                check(who >= character_count || ! seen[who], player, role, "someone in two roles");
                check(who == npc_roles[role].person || who == npc_roles[role].stand_in, player, role,
                      "neither the default nor the stand-in");
                check(npc_role_stood_in(role, player) == (who != npc_roles[role].person), player, role,
                      "stood_in disagrees");

                if(who >= 0 && who < character_count)
                {
                    seen[who] = true;
                }
            }

            check(empty == 1, player, -1, "not exactly one role empty");
            check(npc_role_filler(npc_role::IGLOO_FISHER, player) >= 0, player, npc_role::IGLOO_FISHER, "igloo empty");
        }

        // The rules from the stage 3 plan, spelled out.
        check(npc_role_filler(npc_role::GUIDE_ADAM, chr::ADAM) == -1 &&
              npc_role_filler(npc_role::GUIDE_CHARLY, chr::ADAM) == chr::CHARLY, chr::ADAM, npc_role::GUIDE_ADAM,
              "as Adam: Charly guides alone");
        check(npc_role_filler(npc_role::GUIDE_CHARLY, chr::CHARLY) == -1 &&
              npc_role_filler(npc_role::GUIDE_ADAM, chr::CHARLY) == chr::ADAM, chr::CHARLY, npc_role::GUIDE_CHARLY,
              "as Charly: Adam guides alone");
        check(npc_role_filler(npc_role::IGLOO_FISHER, chr::BILLY) == chr::LILLIAN &&
              npc_role_filler(npc_role::CHEN_HOUSE, chr::BILLY) == -1 &&
              npc_role_stood_in(npc_role::IGLOO_FISHER, chr::BILLY), chr::BILLY, npc_role::IGLOO_FISHER,
              "as Billy: Lillian runs the igloo, her spot is empty");
        check(npc_role_filler(npc_role::IGLOO_FISHER, chr::ELLA) == chr::BILLY &&
              ! npc_role_stood_in(npc_role::IGLOO_FISHER, chr::ELLA) &&
              npc_role_filler(npc_role::WANG_HOUSE_B, chr::ELLA) == chr::ALYSSA &&
              npc_role_filler(npc_role::WANG_HOUSE_C, chr::ELLA) == -1, chr::ELLA, npc_role::WANG_HOUSE_B,
              "as Ella: Billy at the igloo, Alyssa in Ella's spot");
        check(npc_role_filler(npc_role::GUIDE_ADAM, chr::BILLY) == chr::ADAM &&
              npc_role_filler(npc_role::GUIDE_CHARLY, chr::BILLY) == chr::CHARLY, chr::BILLY, npc_role::GUIDE_ADAM,
              "as Billy: both guides");
        check(npc_role_filler(npc_role::COUNT, chr::BILLY) == -1 && npc_role_filler(-1, chr::BILLY) == -1 &&
              npc_role_default(99) == -1 && npc_role_of(-1) == -1, -1, -1, "bad arguments give -1");

        if(failures == 0)
        {
            BN_LOG("EV npc_roles ok ", checks);
        }

        return failures == 0;
    }
#endif
}
