// Ornament progress (see sb_progress.h and docs/decisions/0005-ornament-progress.md).
//
// The goal table (GOALS below) is shared: the big-run game teams don't edit this file. A team proposes its numbers
// in its PR (with autopilot data), and the integrator sets them here (docs/decisions/0008-game-redesigns.md).
//
// Storage: two sb_save extra records, used as bit fields in their score (like the instructions-read flags
// in slot 23). 0 = nothing yet, so a new or older save reads as "no ornaments, nothing seen".
//   slot 21: earned tier of game g in bits 2g..2g+1
//   slot 22: awarded tier of game g in bits 2g..2g+1 (bits 0-13), intro seen (bit 14), ending seen
//            (bit 15), presents found (bits 16-20, one per present), snowman i's outfit in bits 21+2i..22+2i
//
// Fields are written with sb::set_extra_score(), which saves any value (a snowman outfit can go back down).
// Tiers still only go up: report_result() never lowers one.
#include "sb_progress.h"

#include "bn_algorithm.h"
#include "bn_string.h"

#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_characters.h"
#include "sb_core.h"
#include "sb_save.h"

#ifdef SB_PROGRESS_SELFTEST
    #include "bn_log.h"
    #include "bn_sram.h"
#endif

namespace sb::progress
{
    namespace
    {
        constexpr int EARNED_SLOT = record_slot::PROGRESS_EARNED;
        constexpr int STATE_SLOT = record_slot::PROGRESS_STATE;

        constexpr int INTRO_BIT = 14;
        constexpr int ENDING_BIT = 15;
        constexpr int PRESENT_FIRST_BIT = 16;   // presents 0-4 (stage 3 had 5) ...
        constexpr int SNOWMAN_FIRST_BIT = 21;
        constexpr int PRESENTS_IN_STATE = 5;
        constexpr int MORE_PRESENTS_SLOT = record_slot::PRESENTS_MORE;     // ... and 5-9 (stage 4: 10, decision 0026)
        static_assert(PRESENT_FIRST_BIT + PRESENTS_IN_STATE <= SNOWMAN_FIRST_BIT, "presents overlap the snowmen");
        static_assert(PRESENT_COUNT - PRESENTS_IN_STATE <= 30, "slot 34 must stay a positive int");

        // Where present `index` is saved: (slot, bit).
        int present_slot(int index)
        {
            return index < PRESENTS_IN_STATE ? STATE_SLOT : MORE_PRESENTS_SLOT;
        }

        int present_bit(int index)
        {
            return index < PRESENTS_IN_STATE ? PRESENT_FIRST_BIT + index : index - PRESENTS_IN_STATE;
        }

        // King of the Pond (decision 0018): bit 0 = has the bait, bits 1-8 = times caught, bits 9-12 = the trophy
        // over the igloo: 0 = not hung yet, else the character who brought the King back + 1 (decision 0037).
        constexpr int KING_SLOT = record_slot::FISHING_KING;
        constexpr int KING_BAIT_BIT = 0;
        constexpr int KING_COUNT_SHIFT = 1;
        constexpr int KING_COUNT_BITS = 8;
        constexpr int KING_TROPHY_SHIFT = 9;
        constexpr int KING_TROPHY_BITS = 4;
        static_assert(KING_CAUGHT_MAX == (1 << KING_COUNT_BITS) - 1);
        static_assert(KING_COUNT_SHIFT + KING_COUNT_BITS == KING_TROPHY_SHIFT);

        static_assert(GAME_COUNT * 2 <= INTRO_BIT, "awarded tiers overlap the story flags");
        static_assert(SNOWMAN_FIRST_BIT + SNOWMAN_COUNT * 2 <= 31, "slot 22 must stay a positive int");

        // ------------------------------------------------------------------------------- goal table
        // Set by the integrators from the teams' autopilot runs and Adam's playtest scores (stage 2: 2026-12-04;
        // stage 3: Gingerbread Jump, Ice Fishing and Winter Derby, 2026-12-05; stage 4: Gingerbread Jump Bronze and Show
        // Jumping's knocked poles, 2026-12-05).
        enum class goal_kind
        {
            SCORE,      // value >= target[t] earns tier t+1, at any level (several tiers in one run)
            AT_LEAST,   // a result at level L earns tier L+1 if value >= target[L]
            AT_MOST,    // a result at level L earns tier L+1 if value <= target[L]
        };

        struct goal
        {
            goal_kind kind;
            int target[3];
            const char* text[3];     // Bronze, Silver, Gold: short (they get "Silver: " in front)
        };

        // Each team proposes its numbers in its PR, from autopilot runs, and the integrator writes them here
        // (decision 0008). The value each game reports is listed in sb_progress.h (report_result()).
        constexpr goal GOALS[GAME_COUNT] = {
            // GAME_FLAPPY: score (Gold was 100 until v0.6.1, decision 0076)
            { goal_kind::SCORE, { 25, 50, 75 }, { "Reach 25", "Reach 50", "Reach 75" } },
            // GAME_PINGPONG: 1 = won the match
            { goal_kind::AT_LEAST, { 1, 1, 1 }, { "Win on Easy", "Win on Medium", "Win on Hard" } },
            // GAME_SLED (Downhill): 1 = reached the finish line of that level with a heart left (stage 3: no timer,
            // 3 hearts; decision 0023).
            { goal_kind::AT_LEAST, { 1, 1, 1 },
              { "Finish on Easy", "Finish on Medium", "Finish on Hard" } },
            // GAME_CLIMB (Gingerbread Jump, Gift Tower's slot): best height in metres, at any level (decision 0021).
            // Round 9 (decision 0062): every place is 200 m, so 200 m = the rooftops, 400 m = the clouds, 600 m = the
            // stars (8-climb bots: weak 5/3/2, average 8/7/6, strong 8/8/8 of 8). Older history below:
            // 120 m was where the rooftops started, 400 m in the clouds, 750 m among the stars. Stage 4 (no toys, gentler
            // jumps, decision 0027): SBT_CLIMB_BOT bots (2 x 1 200 000 frames each) reach them in 56 / 16 / 2 %
            // (weak), 94 / 82 / 27 % (average) and 99 / 95 / 50 % (strong) of climbs (PR #95). Bronze moved from
            // 150 m (weak 48 %) so the weakest climbers keep about their Preview 3 share; Silver and Gold stay put
            // and are a little easier than before, in the spirit of Adam's "a little too much".
            // Round 9 (decision 0062, Adam): every place is 200 m tall, so the ornaments are at the tops of the first
            // three: 200 m (the workshop), 400 m (the rooftops) and 600 m (the clouds).
            { goal_kind::SCORE, { 200, 400, 600 }, { "Reach 200 m", "Reach 400 m", "Reach 600 m" } },
            // GAME_FISHING: score of a 3-cast run, at any level (decision 0019). Stage 4 (a fixed set of fish per
            // cast, deeper casts, decision 0029): SBT_FISH_BOT bots (2 x 150 000 frames each) reach them in
            // 58 / 3-6 / 0 % (weak, which never waits for a fish), 100 / 93-96 / 20-26 % (average) and
            // 100 / 94-100 / 39-50 % (strong) of runs (PR #97). Gold gives the King bait on the map.
            { goal_kind::SCORE, { 200, 400, 600 }, { "Score 200", "Score 400", "Score 600" } },
            // (v0.6.1, decision 0061: A reels at Up's old speed and Up is gone. Adam kept 200/400/600: tapping A
            // reels as slowly as you like, so the faster reel doesn't make the goals harder for a real player.)
            // GAME_HORSE: knocks in a finished round (decision 0025): a pole down, and since decision 0032 also a
            // missed ring or a garland not ducked under. SBT_HORSE_BOT bots with the rings and garlands (~120
            // rounds per level) reach Easy 2 or fewer in 85 % (weak) / 100 % (average) of rounds, Medium 1 or fewer
            // in 18 % / 93 %, Hard none in 1 % / 55 %; the strong bot never knocks. "Always hold A" now misses every
            // low ring and garland: it scrapes Easy (exactly 2) and nothing more.
            { goal_kind::AT_MOST, { 2, 1, 0 },
              { "Easy, up to 2 knocked", "Medium, up to 1 knocked", "Hard, nothing knocked" } },
            // GAME_SNOWBALL: 1 = won (the new game: won Battle Royale at that level; the old one: all 5 waves)
            { goal_kind::AT_LEAST, { 1, 1, 1 }, { "Win on Easy", "Win on Medium", "Win on Hard" } },
        };

        const goal& goal_of(int game)
        {
            return GOALS[game];
        }

        bool valid_game(int game)
        {
            return game >= 0 && game < GAME_COUNT;
        }

        int field(int slot, int shift, int bits)
        {
            return (extra_score(slot) >> shift) & ((1 << bits) - 1);
        }

        // Writes one field and saves (only if it changed).
        void set_field(int slot, int shift, int bits, int value)
        {
            int mask = ((1 << bits) - 1) << shift;
            int old_value = extra_score(slot);
            int new_value = (old_value & ~mask) | ((value << shift) & mask);
            set_extra_score(slot, new_value);
        }

        // The tier a result earns, ignoring what was earned before.
        int tier_for(int game, int level, int value)
        {
            const goal& g = goal_of(game);

            if(g.kind == goal_kind::SCORE)
            {
                int tier = TIER_NONE;

                for(int t = 0; t < 3; ++t)
                {
                    if(value >= g.target[t])
                    {
                        tier = t + 1;
                    }
                }

                return tier;
            }

            if(level < 0 || level > 2)
            {
                return TIER_NONE;
            }

            bool made_it = g.kind == goal_kind::AT_LEAST ? value >= g.target[level] : value <= g.target[level];
            return made_it ? level + 1 : TIER_NONE;
        }
    }

    int earned_tier(int game)
    {
        return valid_game(game) ? field(EARNED_SLOT, game * 2, 2) : TIER_NONE;
    }

    int awarded_tier(int game)
    {
        return valid_game(game) ? field(STATE_SLOT, game * 2, 2) : TIER_NONE;
    }

    int tier_for_result(int game, int level, int value)
    {
        return valid_game(game) ? tier_for(game, level, value) : TIER_NONE;
    }

    int report_result(int game, int level, int value)
    {
        if(! valid_game(game))
        {
            return TIER_NONE;
        }

        int tier = tier_for_result(game, level, value);
        SB_DEV_ONLY(devlog::check_level_open(game, level);)     // dev ROM: a result for a locked level?

        if(tier > earned_tier(game))
        {
            SB_DEV_ONLY(int old_tier = earned_tier(game);)
            set_field(EARNED_SLOT, game * 2, 2, tier);
#ifdef SB_DEV
            SB_EV("award ", game, " ", tier);

            for(int open_level = 1; open_level <= 2 && ! goal_by_score(game); ++open_level)
            {
                if(old_tier < open_level && tier >= open_level)
                {
                    SB_EV("unlock ", game, " ", open_level);
                }
            }

            devlog::check_progress();
#endif
            return tier;
        }

        return TIER_NONE;
    }

    bool goal_by_score(int game)
    {
        return valid_game(game) && goal_of(game).kind == goal_kind::SCORE;
    }

    bool level_unlocked(int game, int level)
    {
        return level <= 0 || earned_tier(game) >= level;
    }

    const char* gold_opens(int game)
    {
        return game == GAME_SNOWBALL ? "Endless" : nullptr;
    }

    bool endless_unlocked(int game)
    {
        return game == GAME_SLED ? skis_unlocked() : game == GAME_HORSE ? bells_unlocked() :
               ! gold_opens(game) || earned_tier(game) >= TIER_GOLD;
    }

    const char* goal_text(int game, int tier)
    {
        if(! valid_game(game) || tier < TIER_BRONZE || tier > TIER_GOLD)
        {
            return "";
        }

        return goal_of(game).text[tier - 1];
    }

    const char* next_goal_text(int game)
    {
        // A few buffers in turn, so two calls in one expression (or one BN_LOG) don't overwrite each other.
        static bn::string<40> texts[4];
        static int next_text = 0;
        bn::string<40>& text = texts[next_text];
        next_text = (next_text + 1) % 4;
        int tier = earned_tier(game);

        if(tier >= TIER_GOLD)
        {
            return "All gold!";
        }

        text = tier_name(tier + 1);
        text.append(": ");
        text.append(goal_text(game, tier + 1));
        return text.c_str();
    }

    const char* tier_name(int tier)
    {
        switch(tier)
        {
        case TIER_BRONZE:
            return "Bronze";
        case TIER_SILVER:
            return "Silver";
        case TIER_GOLD:
            return "Gold";
        default:
            return "";
        }
    }

    int pending_handover_game()
    {
        int best = -1;

        for(int game = 0; game < GAME_COUNT; ++game)
        {
            if(earned_tier(game) > awarded_tier(game) && (best < 0 || earned_tier(game) > earned_tier(best)))
            {
                best = game;
            }
        }

        return best;
    }

    void mark_awarded(int game)
    {
        if(valid_game(game))
        {
            SB_DEV_ONLY(int old_tier = awarded_tier(game);)
            set_field(STATE_SLOT, game * 2, 2, earned_tier(game));
#ifdef SB_DEV
            if(awarded_tier(game) != old_tier)
            {
                SB_EV("handover ", game, " ", awarded_tier(game));
            }

            devlog::check_progress();
#endif
        }
    }

    int gold_count()
    {
        int count = 0;

        for(int game = 0; game < GAME_COUNT; ++game)
        {
            count += earned_tier(game) == TIER_GOLD;
        }

        return count;
    }

    bool all_gold()
    {
        return gold_count() == GAME_COUNT;
    }

    bool intro_seen()
    {
        return field(STATE_SLOT, INTRO_BIT, 1);
    }

    void set_intro_seen()
    {
        set_field(STATE_SLOT, INTRO_BIT, 1, 1);
        SB_DEV_ONLY(devlog::check_progress();)
    }

    bool ending_seen()
    {
        return field(STATE_SLOT, ENDING_BIT, 1);
    }

    void set_ending_seen()
    {
        set_field(STATE_SLOT, ENDING_BIT, 1, 1);
        SB_DEV_ONLY(devlog::check_progress();)
    }

    int presents_found_count()
    {
        int count = 0;

        for(int i = 0; i < PRESENT_COUNT; ++i)
        {
            count += present_found(i);
        }

        return count;
    }

    int presents_left()
    {
        return PRESENT_COUNT - presents_found_count();
    }

    bool ending_due()
    {
        // (all_gold() counts earned ornaments: the last one is handed over first, then the ending starts)
        return all_gold() && presents_left() == 0 && ! ending_seen() && pending_handover_game() < 0;
    }

    bool present_found(int index)
    {
        return index >= 0 && index < PRESENT_COUNT && field(present_slot(index), present_bit(index), 1);
    }

    void set_present_found(int index)
    {
        if(index >= 0 && index < PRESENT_COUNT)
        {
            SB_DEV_ONLY(bool was_found = present_found(index);)
            set_field(present_slot(index), present_bit(index), 1, 1);
#ifdef SB_DEV
            if(! was_found)
            {
                SB_EV("present ", index, " ", presents_found_count());
            }

            devlog::check_progress();
#endif
        }
    }

    int snowman_outfit(int index)
    {
        if(index < 0 || index >= SNOWMAN_COUNT)
        {
            return 0;
        }

        return field(STATE_SLOT, SNOWMAN_FIRST_BIT + index * 2, 2);
    }

    void set_snowman_outfit(int index, int outfit)
    {
        if(index >= 0 && index < SNOWMAN_COUNT && outfit >= 0 && outfit < SNOWMAN_OUTFITS)
        {
            SB_DEV_ONLY(int old_outfit = snowman_outfit(index);)
            set_field(STATE_SLOT, SNOWMAN_FIRST_BIT + index * 2, 2, outfit);
#ifdef SB_DEV
            if(outfit != old_outfit)
            {
                SB_EV("snowman ", index, " ", outfit);
            }

            devlog::check_progress();
#endif
        }
    }

    bool has_king_bait()
    {
        return field(KING_SLOT, KING_BAIT_BIT, 1);
    }

    void give_king_bait()
    {
        if(! has_king_bait())
        {
            set_field(KING_SLOT, KING_BAIT_BIT, 1, 1);
            SB_EV("king bait");
            SB_DEV_ONLY(devlog::check_progress();)
        }
    }

    int king_caught_count()
    {
        return field(KING_SLOT, KING_COUNT_SHIFT, KING_COUNT_BITS);
    }

    void add_king_caught()
    {
        int count = king_caught_count();

        if(count < KING_CAUGHT_MAX)
        {
            set_field(KING_SLOT, KING_COUNT_SHIFT, KING_COUNT_BITS, count + 1);
        }

        SB_EV("king caught ", king_caught_count());
        SB_DEV_ONLY(devlog::check_progress();)
    }

    bool king_trophy_hung()
    {
        return field(KING_SLOT, KING_TROPHY_SHIFT, KING_TROPHY_BITS) != 0;
    }

    int king_trophy_catcher()
    {
        return field(KING_SLOT, KING_TROPHY_SHIFT, KING_TROPHY_BITS) - 1;
    }

    void hang_king_trophy(int catcher)
    {
        if(! king_trophy_hung() && king_caught_count() > 0 && catcher >= 0 && catcher < (1 << KING_TROPHY_BITS) - 1)
        {
            set_field(KING_SLOT, KING_TROPHY_SHIFT, KING_TROPHY_BITS, catcher + 1);
            SB_EV("king trophy hung ", catcher);
            SB_DEV_ONLY(devlog::check_progress();)
        }
    }

    void debug_set_earned(int game, int tier)
    {
        if(valid_game(game) && tier >= TIER_NONE && tier <= TIER_GOLD)
        {
            set_field(EARNED_SLOT, game * 2, 2, tier);

            if(awarded_tier(game) > tier)
            {
                set_field(STATE_SLOT, game * 2, 2, tier);     // awarded never above earned
            }

            SB_DEV_ONLY(devlog::check_progress();)
        }
    }

    void debug_set_awarded(int game, int tier)
    {
        if(valid_game(game) && tier >= TIER_NONE && tier <= TIER_GOLD)
        {
            // Never more than earned, so a handover can't go negative.
            set_field(STATE_SLOT, game * 2, 2, tier < earned_tier(game) ? tier : earned_tier(game));
            SB_DEV_ONLY(devlog::check_progress();)
        }
    }

    // ------------------------------------------------------------------------------- Ma Long (decision 0040)
    namespace
    {
        // Slot 35: bit 0 = beaten (the golden paddle), bit 1 = announced on the map, bits 2-9 = wins against him.
        constexpr int MALONG_SLOT = record_slot::PINGPONG_MALONG;
        constexpr int MALONG_BEATEN_BIT = 0;
        constexpr int MALONG_ANNOUNCED_BIT = 1;
        constexpr int MALONG_WINS_SHIFT = 2;
        constexpr int MALONG_WINS_BITS = 8;
        static_assert(MALONG_WINS_MAX == (1 << MALONG_WINS_BITS) - 1);
        constexpr int MALONG_CHEERED_BIT = MALONG_WINS_SHIFT + MALONG_WINS_BITS;     // (10)
        static_assert(MALONG_CHEERED_BIT < 31, "slot 35 must stay a positive int");
    }

    bool malong_unlocked()
    {
        return earned_tier(GAME_PINGPONG) >= TIER_GOLD;
    }

    bool malong_in_menu()
    {
        return malong_unlocked() && (malong_announced() || malong_beaten());
    }

    namespace
    {
        constexpr int MALONG_PERSON_BITS = 7, MALONG_PERSON_MAX = 99;
        static_assert(record_slot::MALONG_WINS_FIRST + (character_count + 3) / 4 <= record_slot::FIRST_FREE);
    }

    int malong_wins_of(int character)
    {
        return character < 0 || character >= character_count ? 0 :
               field(record_slot::MALONG_WINS_FIRST + character / 4, character % 4 * MALONG_PERSON_BITS, MALONG_PERSON_BITS);
    }

    bool malong_beaten()
    {
        return field(MALONG_SLOT, MALONG_BEATEN_BIT, 1);
    }

    bool has_golden_paddle()
    {
        return malong_beaten();
    }

    int malong_wins()
    {
        return field(MALONG_SLOT, MALONG_WINS_SHIFT, MALONG_WINS_BITS);
    }

    bool set_malong_beaten()
    {
        bool first = ! malong_beaten();
        int wins = malong_wins();
        int value = extra_score(MALONG_SLOT) | (1 << MALONG_BEATEN_BIT);
        value = (value & ~(MALONG_WINS_MAX << MALONG_WINS_SHIFT)) |
                ((wins < MALONG_WINS_MAX ? wins + 1 : wins) << MALONG_WINS_SHIFT);
        set_extra_score(MALONG_SLOT, value);       // (one write, so the flag and the count are saved together)
        int who = player_character();

        if(who >= 0 && who < character_count && malong_wins_of(who) < MALONG_PERSON_MAX)
        {
            set_field(record_slot::MALONG_WINS_FIRST + who / 4, who % 4 * MALONG_PERSON_BITS, MALONG_PERSON_BITS,
                      malong_wins_of(who) + 1);
        }

        SB_EV("malong beaten wins ", malong_wins(), first ? " first: golden paddle" : "");
        SB_DEV_ONLY(devlog::check_progress();)
        return first;
    }

    bool malong_announced()
    {
        return field(MALONG_SLOT, MALONG_ANNOUNCED_BIT, 1);
    }

    bool malong_cheered()
    {
        return field(MALONG_SLOT, MALONG_CHEERED_BIT, 1);
    }

    void set_malong_cheered()
    {
        if(! malong_cheered())
        {
            set_field(MALONG_SLOT, MALONG_CHEERED_BIT, 1, 1);
            SB_EV("malong cheered");
        }
    }

    void set_malong_announced()
    {
        if(! malong_announced())
        {
            set_field(MALONG_SLOT, MALONG_ANNOUNCED_BIT, 1, 1);
            SB_EV("malong announced");
            SB_DEV_ONLY(devlog::check_progress();)
        }
    }

    // ------------------------------------------------------------------------------- the Santa hat (decision 0058)
    namespace
    {
        // Slot 37, per character (v0.6.1): character c's given bit is 2c, worn bit 2c + 1 (10 people: bits 0-19).
        // The round-9 single flag was bits 0-1, so an old save reads as Adam's hat (chr::ADAM = 0).
        constexpr int SANTA_HAT_SLOT = record_slot::SANTA_HAT;
        constexpr int SANTA_HAT_PEOPLE = 10;
        static_assert(SANTA_HAT_PEOPLE * 2 <= 30);

        bool santa_hat_person(int character)
        {
            return character >= 0 && character < SANTA_HAT_PEOPLE;
        }
    }

    bool santa_hat_given(int character)
    {
        return santa_hat_person(character) && field(SANTA_HAT_SLOT, character * 2, 1);
    }

    bool santa_hat_on(int character)
    {
#ifdef SBT_MAP_SANTA_HAT
        // Test builds (make DEV=1 USERFLAGS=-DSBT_MAP_SANTA_HAT): everyone always wears it, whatever the save or a
        // dev scenario says (to see it everywhere, e.g. with SCENARIO=tour). Cherry's talk can't take it off then.
        return santa_hat_person(character);
#else
        return santa_hat_given(character) && field(SANTA_HAT_SLOT, character * 2 + 1, 1);
#endif
    }

    int santa_hat_count()
    {
        int count = 0;

        for(int c = 0; c < SANTA_HAT_PEOPLE; ++c)
        {
            count += santa_hat_given(c);
        }

        return count;
    }

    void give_santa_hat(int character)
    {
        if(santa_hat_person(character))
        {
            int value = extra_score(SANTA_HAT_SLOT) | (3 << (character * 2));

            if(extra_score(SANTA_HAT_SLOT) != value)
            {
                set_extra_score(SANTA_HAT_SLOT, value);     // (one write: given and on together)
                SB_EV("santa hat given to ", character);
            }
        }
    }

    void set_santa_hat_on(int character, bool on)
    {
        if(santa_hat_given(character) && santa_hat_on(character) != on)
        {
            set_field(SANTA_HAT_SLOT, character * 2 + 1, 1, on);
            SB_EV("santa hat ", character, on ? " on" : " off");
        }
    }

    // ------------------------------------------------------------------------------- the skis (decision 0065)
    namespace
    {
        // Slot 39: bit 0 = unlocked (Snow Dash's Endless shows), bit 1 = Cherry's walk-up on the map done.
        constexpr int SKIS_SLOT = record_slot::SKIS;
        constexpr int SKIS_UNLOCKED_BIT = 0;
        constexpr int SKIS_VISIT_BIT = 1;
    }

    bool skis_unlocked()
    {
#ifdef SBT_SLED_SKIS
        // Test builds (make DEV=1 USERFLAGS=-DSBT_SLED_SKIS): the skis are always unlocked, whatever the save says.
        return true;
#else
        return field(SKIS_SLOT, SKIS_UNLOCKED_BIT, 1);
#endif
    }

    void unlock_skis()
    {
        if(! field(SKIS_SLOT, SKIS_UNLOCKED_BIT, 1))
        {
            set_field(SKIS_SLOT, SKIS_UNLOCKED_BIT, 1, 1);
            SB_EV("skis unlocked");
            SB_DEV_ONLY(devlog::check_progress();)
        }
    }

    bool skis_visit_done()
    {
        return field(SKIS_SLOT, SKIS_VISIT_BIT, 1);
    }

    void set_skis_visit_done()
    {
        if(! skis_visit_done())
        {
            set_field(SKIS_SLOT, SKIS_VISIT_BIT, 1, 1);
            SB_EV("skis visit done");
            SB_DEV_ONLY(devlog::check_progress();)
        }
    }

    // ------------------------------------------------------------------------------- the jingle bells (decision 0113)
    namespace
    {
        // Slot 46: bit 0 = unlocked (the pony wears them, Cross-country shows), bit 1 = Ella's walk-up on the map done.
        constexpr int BELLS_SLOT = record_slot::JINGLE_BELLS;
        constexpr int BELLS_UNLOCKED_BIT = 0;
        constexpr int BELLS_VISIT_BIT = 1;
    }

    bool bells_unlocked()
    {
#ifdef SBT_HORSE_BELLS
        // Test builds (make DEV=1 USERFLAGS=-DSBT_HORSE_BELLS): always unlocked, whatever the save says.
        return true;
#else
        return field(BELLS_SLOT, BELLS_UNLOCKED_BIT, 1);
#endif
    }

    void unlock_bells()
    {
        if(! field(BELLS_SLOT, BELLS_UNLOCKED_BIT, 1))
        {
            set_field(BELLS_SLOT, BELLS_UNLOCKED_BIT, 1, 1);
            SB_EV("bells unlocked");
            SB_DEV_ONLY(devlog::check_progress();)
        }
    }

    bool bells_visit_done()
    {
        return field(BELLS_SLOT, BELLS_VISIT_BIT, 1);
    }

    void set_bells_visit_done()
    {
        if(! bells_visit_done())
        {
            set_field(BELLS_SLOT, BELLS_VISIT_BIT, 1, 1);
            SB_EV("bells visit done");
            SB_DEV_ONLY(devlog::check_progress();)
        }
    }

    // ------------------------------------------------------------------------------- Easton the cat (decision 0073)
    namespace
    {
        // Slot 41: bit c = character c has met him (10 people: bits 0-9), bit 10 = he's had Billy's fish.
        constexpr int EASTON_SLOT = record_slot::EASTON;
        constexpr int EASTON_PEOPLE = 10;
        constexpr int EASTON_FISH_BIT = EASTON_PEOPLE;
    }

    bool easton_met(int character)
    {
        return character >= 0 && character < EASTON_PEOPLE && field(EASTON_SLOT, character, 1);
    }

    void set_easton_met(int character)
    {
        if(character >= 0 && character < EASTON_PEOPLE && ! easton_met(character))
        {
            set_field(EASTON_SLOT, character, 1, 1);
        }
    }

    bool easton_fish_given()
    {
        return field(EASTON_SLOT, EASTON_FISH_BIT, 1);
    }

    void set_easton_fish_given(bool given)
    {
        if(easton_fish_given() != given)
        {
            set_field(EASTON_SLOT, EASTON_FISH_BIT, 1, given ? 1 : 0);
        }
    }

    // ------------------------------------------------------------------------------- the gingerbread man (decision 0082)
    namespace
    {
        constexpr int CLIMB_BABY_SLOT = record_slot::CLIMB_BABY;     // bit 0 = it has joined
    }

    bool climb_baby_joined()
    {
        return field(CLIMB_BABY_SLOT, 0, 1);
    }

    void set_climb_baby_joined()
    {
        if(! climb_baby_joined())
        {
            set_field(CLIMB_BABY_SLOT, 0, 1, 1);
            SB_EV("climb baby joined");
        }
    }

    // ------------------------------------------------------------------------------- Aiden's snowman (decision 0048)
    namespace
    {
        // Slot 36: hat bits 0-1, scarf bits 2-3, nose bits 4-5.
        constexpr int AIDEN_SNOWMAN_SLOT = record_slot::AIDEN_SNOWMAN;
        static_assert(AIDEN_SNOWMAN_HATS <= 4 && AIDEN_SNOWMAN_SCARVES <= 4 && AIDEN_SNOWMAN_NOSES <= 4);
    }

    snowman_design aiden_snowman()
    {
        snowman_design d;
        d.hat = field(AIDEN_SNOWMAN_SLOT, 0, 2);
        d.scarf = field(AIDEN_SNOWMAN_SLOT, 2, 2);
        d.nose = field(AIDEN_SNOWMAN_SLOT, 4, 2);
        d.hat = d.hat < AIDEN_SNOWMAN_HATS ? d.hat : 0;
        d.scarf = d.scarf < AIDEN_SNOWMAN_SCARVES ? d.scarf : 0;
        d.nose = d.nose < AIDEN_SNOWMAN_NOSES ? d.nose : 0;
        return d;
    }

    void set_aiden_snowman(const snowman_design& design)
    {
        int value = (bn::clamp(design.hat, 0, AIDEN_SNOWMAN_HATS - 1)) |
                    (bn::clamp(design.scarf, 0, AIDEN_SNOWMAN_SCARVES - 1) << 2) |
                    (bn::clamp(design.nose, 0, AIDEN_SNOWMAN_NOSES - 1) << 4);

        if(value != extra_score(AIDEN_SNOWMAN_SLOT))
        {
            set_extra_score(AIDEN_SNOWMAN_SLOT, value);
            SB_EV("aiden snowman hat ", design.hat, " scarf ", design.scarf, " nose ", design.nose);
        }
    }

#ifdef SB_PROGRESS_SELFTEST
    namespace
    {
        int g_failures = 0;

        void check(bool ok, const char* what)
        {
            if(ok)
            {
                BN_LOG("PROGRESS PASS ", what);
            }
            else
            {
                ++g_failures;
                BN_LOG("PROGRESS FAIL ", what);
            }
        }

        bool same(const char* a, const char* b)
        {
            return bn::string_view(a) == bn::string_view(b);
        }
    }

    void selftest()
    {
        g_failures = 0;
        BN_LOG("PROGRESS selftest start: slot21=", extra_score(EARNED_SLOT), " slot22=", extra_score(STATE_SLOT));

        bool fresh = extra_score(EARNED_SLOT) == 0 && extra_score(STATE_SLOT) == 0;
        check(fresh, "fresh save reads as all zero (run with a new .sav)");

        if(! fresh)
        {
            BN_LOG("PROGRESS selftest needs a fresh save, stopping");
            return;
        }

        bool all_zero = true;

        for(int game = 0; game < GAME_COUNT; ++game)
        {
            all_zero = all_zero && earned_tier(game) == 0 && awarded_tier(game) == 0;
        }

        check(all_zero, "no tiers on a fresh save");
        check(! intro_seen() && ! ending_seen() && presents_found_count() == 0 && snowman_outfit(0) == 0,
              "no flags on a fresh save");
        check(pending_handover_game() == -1, "no handover on a fresh save");

        // Locks
        check(level_unlocked(GAME_SLED, 0) && ! level_unlocked(GAME_SLED, 1) && ! level_unlocked(GAME_SLED, 2),
              "only Easy open at first");

        // Jingle Flap: score thresholds, several tiers in one run
        check(report_result(GAME_FLAPPY, 0, 10) == 0, "flappy 10 earns nothing");
        check(report_result(GAME_FLAPPY, 0, 30) == TIER_BRONZE, "flappy 30 -> bronze");
        check(report_result(GAME_FLAPPY, 0, 26) == 0, "flappy 26 again -> nothing new");
        check(report_result(GAME_FLAPPY, 0, 120) == TIER_GOLD, "flappy 120 -> gold (skips silver)");
        check(earned_tier(GAME_FLAPPY) == TIER_GOLD, "flappy earned gold");
        check(report_result(GAME_FLAPPY, 0, 60) == 0 && earned_tier(GAME_FLAPPY) == TIER_GOLD,
              "lower score never lowers a tier");
        check(level_unlocked(GAME_FLAPPY, 2), "gold opens every level");

        // Ping Pong: win at level L -> tier L+1
        check(report_result(GAME_PINGPONG, 0, 0) == 0, "pingpong loss earns nothing");
        check(report_result(GAME_PINGPONG, 1, 1) == TIER_SILVER, "pingpong win Medium -> silver");
        check(report_result(GAME_PINGPONG, 0, 1) == 0 && earned_tier(GAME_PINGPONG) == TIER_SILVER,
              "pingpong win Easy after silver -> nothing, stays silver");
        check(level_unlocked(GAME_PINGPONG, 2) && level_unlocked(GAME_PINGPONG, 1), "silver opens Hard");

        // Winter Derby: poles knocked (decision 0025; the checks follow the GOALS row)
        constexpr const goal& horse = GOALS[GAME_HORSE];
        check(report_result(GAME_HORSE, 0, horse.target[0] + 1) == 0, "horse Easy one knock too many -> nothing");
        check(report_result(GAME_HORSE, 0, horse.target[0]) == TIER_BRONZE, "horse Easy at the limit -> bronze");
        check(level_unlocked(GAME_HORSE, 1) && ! level_unlocked(GAME_HORSE, 2), "bronze opens Medium only");
        check(report_result(GAME_HORSE, 1, horse.target[1] + 1) == 0, "horse Medium one knock too many -> nothing");
        check(report_result(GAME_HORSE, 1, horse.target[1]) == TIER_SILVER, "horse Medium at the limit -> silver");
        check(tier_for_result(GAME_HORSE, 2, horse.target[2] + 1) == 0 && tier_for_result(GAME_HORSE, 2, 0) == TIER_GOLD,
              "tier_for_result: horse Hard at most its limit");

        // Sled: 1 = reached the finish
        check(report_result(GAME_SLED, 0, 0) == 0, "sled wipeout -> nothing");
        check(report_result(GAME_SLED, 0, 1) == TIER_BRONZE, "sled finish on Easy -> bronze");

        // Fishing: score at any level, like Jingle Flap
        check(goal_by_score(GAME_FISHING) && goal_by_score(GAME_FLAPPY) && goal_by_score(GAME_CLIMB) &&
              ! goal_by_score(GAME_HORSE) && ! goal_by_score(GAME_COUNT), "goal_by_score: flappy, climb and fishing only");
        check(tier_for_result(GAME_FISHING, 0, 199) == 0 && tier_for_result(GAME_FISHING, 0, 200) == TIER_BRONZE &&
              tier_for_result(GAME_FISHING, 0, 400) == TIER_SILVER && tier_for_result(GAME_FISHING, 0, 599) == TIER_SILVER &&
              tier_for_result(GAME_FISHING, 0, 600) == TIER_GOLD &&
              tier_for_result(GAME_FISHING, 2, 200) == TIER_BRONZE, "tier_for_result: fishing 199/200/400/599/600, any level");

        // Fishing / Gingerbread Jump / Snowball
        check(report_result(GAME_FISHING, 2, 1000) == TIER_GOLD, "fishing 1000 -> gold");
        check(report_result(GAME_CLIMB, 0, 10) == 0, "climb 10 m -> nothing");
        check(report_result(GAME_SNOWBALL, 5, 1) == 0, "bad level -> nothing");
        check(report_result(GAME_COUNT, 0, 1) == 0 && earned_tier(-1) == 0, "bad game -> nothing");

        // tier_for_result: the goal table only, never saves
        check(tier_for_result(GAME_FLAPPY, 0, 24) == 0 && tier_for_result(GAME_FLAPPY, 0, 25) == TIER_BRONZE &&
              tier_for_result(GAME_FLAPPY, 0, 50) == TIER_SILVER && tier_for_result(GAME_FLAPPY, 0, 74) == TIER_SILVER &&
              tier_for_result(GAME_FLAPPY, 0, 75) == TIER_GOLD,
              "tier_for_result: flappy 24/25/50/74/75");
        check(tier_for_result(GAME_CLIMB, 0, 199) == 0 && tier_for_result(GAME_CLIMB, 0, 200) == TIER_BRONZE &&
              tier_for_result(GAME_CLIMB, 0, 400) == TIER_SILVER && tier_for_result(GAME_CLIMB, 0, 599) == TIER_SILVER &&
              tier_for_result(GAME_CLIMB, 1, 600) == TIER_GOLD && earned_tier(GAME_CLIMB) == 0,
              "tier_for_result: climb 199/200/400/599/600 m, any level, nothing saved");
        check(tier_for_result(GAME_SLED, 2, 1) == TIER_GOLD && tier_for_result(GAME_SLED, 2, 0) == 0,
              "tier_for_result: sled finish on Hard");
        check(tier_for_result(GAME_PINGPONG, 0, 0) == 0 && tier_for_result(GAME_PINGPONG, 3, 1) == 0 &&
              tier_for_result(-1, 0, 100) == 0, "tier_for_result: loss, bad level, bad game");

        // Texts
        check(same(tier_name(TIER_SILVER), "Silver") && same(tier_name(TIER_NONE), ""), "tier names");
        check(same(goal_text(GAME_FLAPPY, TIER_SILVER), "Reach 50"), "goal text");
        check(same(next_goal_text(GAME_FLAPPY), "All gold!"), "next goal: all gold");
        check(same(next_goal_text(GAME_PINGPONG), "Gold: Win on Hard"), "next goal: pingpong");
        check(same(next_goal_text(GAME_CLIMB), "Bronze: Reach 200 m"), "next goal: climb");
        BN_LOG("PROGRESS next goals: ", next_goal_text(GAME_SLED), " | ", next_goal_text(GAME_HORSE));

        // Gold count
        check(gold_count() == 2 && ! all_gold(), "two golds");

        // Handover: highest earned first (flappy 3, fishing 3, pingpong 2, horse 2, sled 1)
        check(pending_handover_game() == GAME_FLAPPY, "handover: flappy first");
        mark_awarded(GAME_FLAPPY);
        check(awarded_tier(GAME_FLAPPY) == TIER_GOLD, "flappy awarded gold");
        check(pending_handover_game() == GAME_FISHING, "handover: fishing next");
        mark_awarded(GAME_FISHING);
        check(pending_handover_game() == GAME_PINGPONG, "handover: pingpong next");
        mark_awarded(GAME_PINGPONG);
        mark_awarded(GAME_HORSE);
        check(pending_handover_game() == GAME_SLED, "handover: sled last");
        mark_awarded(GAME_SLED);
        check(pending_handover_game() == -1, "handover: none left");

        // Upgrade after an award -> pending again
        check(report_result(GAME_SLED, 1, 1) == TIER_SILVER && pending_handover_game() == GAME_SLED,
              "upgrade makes a new handover");
        mark_awarded(GAME_SLED);

        // Flags
        set_intro_seen();
        check(intro_seen() && ! ending_seen(), "intro flag");
        set_ending_seen();
        check(ending_seen(), "ending flag");
        set_present_found(0);
        set_present_found(3);
        set_present_found(3);
        set_present_found(PRESENT_COUNT + 2);   // (out of range: nothing happens)
        check(presents_found_count() == 2 && present_found(3) && ! present_found(1), "presents");
        set_present_found(7);                   // (presents 5-9 live in slot 34, decision 0026)
        check(presents_found_count() == 3 && present_found(7) && ! present_found(6) &&
              extra_score(MORE_PRESENTS_SLOT) == 1 << 2, "presents 5-9 in slot 34");

        // Snowmen
        set_snowman_outfit(1, 2);
        check(snowman_outfit(1) == 2, "snowman 1 -> outfit 2");
        set_snowman_outfit(1, 3);
        set_snowman_outfit(1, 0);
        check(snowman_outfit(1) == 0, "snowman 1 cycles back to 0");
        set_snowman_outfit(2, 1);
        check(snowman_outfit(2) == 1 && snowman_outfit(1) == 0, "snowman 2 -> outfit 1, snowman 1 still 0");

        // Nothing above disturbed the tiers
        check(awarded_tier(GAME_FLAPPY) == TIER_GOLD && awarded_tier(GAME_SLED) == TIER_SILVER &&
              earned_tier(GAME_HORSE) == TIER_SILVER, "tiers intact after flag writes");

        // Read the save back from SRAM
        int slot21 = extra_score(EARNED_SLOT);
        int slot22 = extra_score(STATE_SLOT);
        save_init();
        check(extra_score(EARNED_SLOT) == slot21 && extra_score(STATE_SLOT) == slot22, "SRAM reload keeps 21-22");
        check(earned_tier(GAME_FISHING) == TIER_GOLD && intro_seen() && presents_found_count() == 3 &&
              snowman_outfit(2) == 1, "values after reload");
        check(snowman_outfit(1) == 0, "snowman 1 lowered 3 -> 0 survives reload");

        // A lowered outfit is saved and leaves the neighbouring fields alone
        set_snowman_outfit(3, 3);
        save_init();
        check(snowman_outfit(3) == 3, "snowman 3 -> outfit 3 after reload");
        set_snowman_outfit(3, 1);
        save_init();
        check(snowman_outfit(3) == 1 && snowman_outfit(2) == 1 && snowman_outfit(1) == 0,
              "snowman 3 lowered 3 -> 1 survives reload, others unchanged");
        check(presents_found_count() == 3 && ending_seen() && awarded_tier(GAME_SLED) == TIER_SILVER,
              "flags and awarded tiers intact after lowering an outfit");

        // Test switch setter can lower a tier, and pulls awarded down with it
        debug_set_earned(GAME_SLED, TIER_BRONZE);
        check(earned_tier(GAME_SLED) == TIER_BRONZE && awarded_tier(GAME_SLED) == TIER_BRONZE,
              "debug lowering earned lowers awarded");

        // Everything gold
        for(int game = 0; game < GAME_COUNT; ++game)
        {
            debug_set_earned(game, TIER_GOLD);
        }

        check(all_gold() && gold_count() == GAME_COUNT, "all gold");
        check(pending_handover_game() != -1, "all gold leaves handovers pending");
        debug_set_awarded(GAME_CLIMB, TIER_GOLD);
        check(awarded_tier(GAME_CLIMB) == TIER_GOLD, "debug awarded");

        // The ending (decision 0105): every Gold handed over and all the presents, whichever comes last, and only once.
        // A save that saw it with presents missing (before v0.7) stays finished.
        check(ending_seen() && presents_left() == PRESENT_COUNT - 3 && ! ending_due(), "ending: seen, presents missing");
        set_field(STATE_SLOT, ENDING_BIT, 1, 0);

        for(int game = 0; game < GAME_COUNT; ++game)
        {
            mark_awarded(game);
        }

        check(! ending_due(), "ending: all gold, presents missing");

        for(int present = 0; present < PRESENT_COUNT; ++present)
        {
            check(! ending_due(), "ending: not before the last present");
            set_present_found(present);
        }

        check(presents_left() == 0 && ending_due(), "ending: all gold, all presents");
        debug_set_awarded(GAME_SLED, TIER_SILVER);
        check(! ending_due(), "ending: the last handover first");
        debug_set_earned(GAME_SLED, TIER_SILVER);
        check(! ending_due(), "ending: all presents, a gold missing");
        debug_set_earned(GAME_SLED, TIER_GOLD);
        mark_awarded(GAME_SLED);
        save_init();
        check(ending_due(), "ending: due after a reload");
        set_ending_seen();
        check(! ending_due(), "ending: only once");

        // Play counters (sb_save.h, slot 28): 4 bits per game, halved when one would pass 15
        check(most_played_game() == -1 && play_count(GAME_SLED) == 0, "no plays on a fresh save");
        count_play(GAME_SLED);
        count_play(GAME_SLED);
        count_play(GAME_HORSE);
        check(play_count(GAME_SLED) == 2 && play_count(GAME_HORSE) == 1 && most_played_game() == GAME_SLED,
              "play counters: sled 2, horse 1, most played sled");

        for(int i = 0; i < 14; ++i)
        {
            count_play(GAME_HORSE);
        }

        check(play_count(GAME_HORSE) == 15 && play_count(GAME_SLED) == 2 && most_played_game() == GAME_HORSE,
              "play counters: horse 15");
        count_play(GAME_HORSE);
        check(play_count(GAME_HORSE) == 9 && play_count(GAME_SLED) == 1 && play_count(GAME_FLAPPY) == 0,
              "play counters halve at 16 (horse 8+1, sled 1, unplayed stays 0)");
        count_play(-1);
        count_play(GAME_COUNT);
        check(extra_score(record_slot::PLAY_COUNTS) > 0 && extra_score(EARNED_SLOT) != 0,
              "play counters: bad game ignored, tiers untouched");
        save_init();
        check(play_count(GAME_HORSE) == 9 && most_played_game() == GAME_HORSE, "play counters survive reload");

        // Win tallies (sb_save.h, decisions 0013 and 0017): the leader in the level slot, ties keep the first
        using namespace win_tally;
        check(win_leader(PINGPONG, 2).character == -1 && win_count(PINGPONG, 2, 3) == 0, "tally: empty");
        check(record_win(PINGPONG, 2, 3) && win_leader(PINGPONG, 2).character == 3 &&
              extra_score(record_slot::PINGPONG_FIRST + 2) == 1, "tally: first win leads");
        check(! record_win(PINGPONG, 2, 9) && win_leader(PINGPONG, 2).character == 3, "tally: a tie keeps the first");
        check(record_win(PINGPONG, 2, 9) && win_leader(PINGPONG, 2).character == 9 &&
              win_leader(PINGPONG, 2).wins == 2, "tally: more wins take the lead");
        check(win_count(PINGPONG, 2, 3) == 1 && win_count(PINGPONG, 1, 9) == 0 && win_count(SNOWBALL_ROYALE, 2, 9) == 0,
              "tally: counts are separate per level and game");

        for(int i = 0; i < win_tally_max + 3; ++i)
        {
            record_win(SNOWBALL_ROYALE, 0, 0);
        }

        check(win_count(SNOWBALL_ROYALE, 0, 0) == win_tally_max && win_count(SNOWBALL_ROYALE, 0, 1) == 0 &&
              extra_score(record_slot::SNOWBALL_FIRST) == win_tally_max, "tally: stops at the max, neighbour untouched");
        submit_extra(record_slot::SNOWBALL_FIRST + 1, 99999, 4);         // not a real leader (SBT_CORE_LONG_RECORDS)
        check(win_leader(SNOWBALL_ROYALE, 1).character == -1 && record_win(SNOWBALL_ROYALE, 1, 2) &&
              extra_score(record_slot::SNOWBALL_FIRST + 1) == 1, "tally: a stray record is replaced");
        check(! record_win(PINGPONG, 3, 0) && ! record_win(PINGPONG, 0, 10) && ! record_win(2, 0, 0),
              "tally: out of range ignored");
        save_init();
        check(win_count(PINGPONG, 2, 9) == 2 && win_leader(PINGPONG, 2).character == 9 &&
              win_count(SNOWBALL_ROYALE, 0, 0) == win_tally_max, "tally: survives reload");

        // Ma Long (decision 0040, slot 35): beaten (the golden paddle), wins and announced; nothing else changes
        {
            int slot21_before = extra_score(EARNED_SLOT);
            int slot22_before = extra_score(STATE_SLOT);
            check(! malong_beaten() && ! has_golden_paddle() && malong_wins() == 0 && ! malong_announced(),
                  "malong: fresh save");
            bool first = set_malong_beaten();
            bool second = set_malong_beaten();
            check(first && ! second && malong_wins() == 2 && has_golden_paddle(), "malong: first win gives the paddle once");
            check(malong_wins_of(player_character()) == 2 && malong_wins_of((player_character() + 1) % character_count) == 0,
                  "malong: the wins are the player's");
            set_malong_announced();
            set_malong_announced();
            check(malong_announced() && malong_wins() == 2 && malong_beaten(), "malong: announced keeps the rest");
            check(extra_score(EARNED_SLOT) == slot21_before && extra_score(STATE_SLOT) == slot22_before,
                  "malong: ornament progress untouched");
            save_init();
            check(malong_beaten() && malong_wins() == 2 && malong_announced(), "malong: survives reload");

            for(int i = 0; i < MALONG_WINS_MAX + 5; ++i)
            {
                set_malong_beaten();
            }

            check(malong_wins() == MALONG_WINS_MAX && malong_beaten() && malong_announced() &&
                  extra_score(MALONG_SLOT) > 0, "malong: wins stop at the max");
        }

        // Aiden's snowman (decision 0048, slot 36): hat, scarf and nose, each on its own
        {
            snowman_design d = aiden_snowman();
            check(d.hat == 0 && d.scarf == 0 && d.nose == 0, "aiden snowman: bare on a fresh save");
            d.hat = 3;
            d.scarf = 2;
            d.nose = 1;
            set_aiden_snowman(d);
            save_init();
            d = aiden_snowman();
            check(d.hat == 3 && d.scarf == 2 && d.nose == 1, "aiden snowman: survives reload");
            d.scarf = 0;
            set_aiden_snowman(d);
            d = aiden_snowman();
            check(d.hat == 3 && d.scarf == 0 && d.nose == 1, "aiden snowman: scarf off keeps the rest");
            check(malong_wins() == MALONG_WINS_MAX && malong_beaten(),
                  "aiden snowman: other slots untouched");
        }

        // The Santa hat (decision 0058, slot 37): per character (v0.6.1): given, then on/off; nothing before it's given
        {
            check(! santa_hat_given(0) && ! santa_hat_on(0) && santa_hat_count() == 0,
                  "santa hat: not given on a fresh save");
            set_santa_hat_on(0, true);
            check(! santa_hat_on(0) && extra_score(SANTA_HAT_SLOT) == 0, "santa hat: can't be worn before it's given");
            give_santa_hat(0);
            check(santa_hat_given(0) && santa_hat_on(0) && ! santa_hat_given(1) && ! santa_hat_on(1),
                  "santa hat: given and on, for that character only");
            set_santa_hat_on(0, false);
            give_santa_hat(9);
            check(santa_hat_on(9) && ! santa_hat_on(0) && santa_hat_given(0) && santa_hat_count() == 2,
                  "santa hat: a second character's hat leaves the first one's off");
            set_santa_hat_on(9, false);
            set_santa_hat_on(9, true);
            save_init();
            check(santa_hat_given(0) && ! santa_hat_on(0) && santa_hat_on(9) && ! santa_hat_given(5),
                  "santa hat: each character's state survives reload");
            set_santa_hat_on(0, true);
            check(santa_hat_on(0) && santa_hat_on(9) && aiden_snowman().hat == 3,
                  "santa hat: back on, other slots untouched");
            check(! santa_hat_given(-1) && ! santa_hat_given(10), "santa hat: out-of-range characters have none");
        }

        // The skis (decision 0065, slot 39): unlocked and Cherry's walk-up, each on its own
        {
            int hat_before = extra_score(SANTA_HAT_SLOT);
            int sled_before = earned_tier(GAME_SLED);
            check(! skis_unlocked() && ! skis_visit_done() && extra_score(SKIS_SLOT) == 0, "skis: none on a fresh save");
            set_skis_visit_done();
            check(skis_visit_done() && ! skis_unlocked() && extra_score(SKIS_SLOT) == 2, "skis: the walk-up alone");
            unlock_skis();
            unlock_skis();
            check(skis_unlocked() && skis_visit_done() && extra_score(SKIS_SLOT) == 3, "skis: unlocked (twice)");
            check(extra_score(SANTA_HAT_SLOT) == hat_before && earned_tier(GAME_SLED) == sled_before,
                  "skis: other slots untouched, no ornament from them");
            save_init();
            check(skis_unlocked() && skis_visit_done(), "skis: survive reload");

            // The jingle bells (decision 0113, slot 46): the same two bits, and only they open Cross-country
            int horse_before = earned_tier(GAME_HORSE);
            check(! bells_unlocked() && ! bells_visit_done() && extra_score(BELLS_SLOT) == 0, "bells: none on a fresh save");
            check(! gold_opens(GAME_HORSE) && ! endless_unlocked(GAME_HORSE), "bells: Cross-country hidden without them");
            set_bells_visit_done();
            check(bells_visit_done() && ! bells_unlocked() && extra_score(BELLS_SLOT) == 2, "bells: the walk-up alone");
            unlock_bells();
            unlock_bells();
            check(bells_unlocked() && endless_unlocked(GAME_HORSE) && extra_score(BELLS_SLOT) == 3, "bells: unlocked (twice)");
            check(extra_score(SKIS_SLOT) == 3 && extra_score(SANTA_HAT_SLOT) == hat_before &&
                  earned_tier(GAME_HORSE) == horse_before, "bells: other slots untouched, no ornament from them");
            save_init();
            check(bells_unlocked() && bells_visit_done(), "bells: survive reload");

            // Easton (decision 0073, slot 41): who he's met, one by one, and Billy's fish
            check(extra_score(EASTON_SLOT) == 0 && ! easton_met(0) && ! easton_met(9) && ! easton_fish_given(),
                  "easton: knows nobody on a fresh save");
            set_easton_met(4);
            set_easton_met(4);
            check(easton_met(4) && ! easton_met(3) && ! easton_met(5) && ! easton_fish_given() &&
                  extra_score(EASTON_SLOT) == 1 << 4, "easton: met one person (twice)");
            set_easton_fish_given();
            set_easton_met(9);
            set_easton_met(10);
            set_easton_met(-1);
            check(easton_fish_given() && extra_score(EASTON_SLOT) == ((1 << 4) | (1 << 9) | (1 << 10)),
                  "easton: the fish has its own bit, nobody out of range");
            set_easton_fish_given(false);
            check(! easton_fish_given() && easton_met(4) && easton_met(9) &&
                  extra_score(EASTON_SLOT) == ((1 << 4) | (1 << 9)), "easton: no second fish, and he only forgets the fish");
            set_easton_fish_given();
            check(extra_score(SKIS_SLOT) == 3 && extra_score(SANTA_HAT_SLOT) == hat_before,
                  "easton: other slots untouched");
            save_init();
            check(easton_met(4) && easton_met(9) && ! easton_met(0) && easton_fish_given(), "easton: survives reload");

            // Gingerbread Jump's gingerbread man (decision 0082, slot 42)
            int easton_before = extra_score(EASTON_SLOT);
            check(extra_score(CLIMB_BABY_SLOT) == 0 && ! climb_baby_joined(), "climb baby: not there on a fresh save");
            set_climb_baby_joined();
            set_climb_baby_joined();
            check(climb_baby_joined() && extra_score(CLIMB_BABY_SLOT) == 1 && extra_score(EASTON_SLOT) == easton_before,
                  "climb baby: joined (twice), other slots untouched");
            save_init();
            check(climb_baby_joined(), "climb baby: survives reload");
        }

        // King of the Pond (decision 0018, slot 33): bait flag and count, independent of each other
        check(! has_king_bait() && king_caught_count() == 0, "king: no bait, none caught on a fresh save");
        int slot22_before_king = extra_score(STATE_SLOT);
        give_king_bait();
        give_king_bait();
        check(has_king_bait() && king_caught_count() == 0 && extra_score(KING_SLOT) == 1, "king: bait given (twice)");
        add_king_caught();
        add_king_caught();
        check(has_king_bait() && king_caught_count() == 2, "king: caught twice, bait kept");
        check(! king_trophy_hung() && king_trophy_catcher() == -1, "king: trophy not hung yet");
        hang_king_trophy(7);
        hang_king_trophy(2);
        check(king_trophy_hung() && king_trophy_catcher() == 7 && king_caught_count() == 2 && has_king_bait(),
              "king: trophy hung once, by the first catcher");
        check(extra_score(STATE_SLOT) == slot22_before_king && earned_tier(GAME_FISHING) == TIER_GOLD,
              "king: progress bits untouched");
        save_init();
        check(has_king_bait() && king_caught_count() == 2 && king_trophy_catcher() == 7, "king: survives reload");

        for(int i = 0; i < KING_CAUGHT_MAX + 5; ++i)
        {
            add_king_caught();
        }

        check(king_caught_count() == KING_CAUGHT_MAX && has_king_bait() && extra_score(KING_SLOT) > 0 &&
              king_trophy_catcher() == 7, "king: count stops at the max, bait and trophy kept");

        // Settings > Reset story (decision 0064): the story goes, the records stay
        submit_extra(record_slot::SLED_ENDLESS, 1234, 0);
        submit_score(GAME_FLAPPY, 77, 1);
        record_win(win_tally::PINGPONG, 2, 3);
        set_howto_seen(GAME_HORSE);
        give_santa_hat(3);                                                      // (on top of the hats above)
        unlock_skis();
        unlock_bells();
        set_present_found(9);
        set_malong_announced();
        int plays_before = play_count(GAME_HORSE);
        int most_before = most_played_game();
        int ghost_before = 0x5A;
        unsigned char ghost_byte = ghost_before;
        bn::sram::write_offset(ghost_byte, sram_sled_ghosts_offset + 1000);     // a stand-in for a Sled ghost
        check(earned_tier(GAME_FLAPPY) == TIER_GOLD && best_score(GAME_FLAPPY) >= 77 && howto_seen(GAME_HORSE),
              "reset: something to reset");
        save_reset_story();

        auto story_gone = [&]() {
            bool tiers_gone = true;

            for(int game = 0; game < GAME_COUNT; ++game)
            {
                tiers_gone = tiers_gone && earned_tier(game) == 0 && awarded_tier(game) == 0;
            }

            return tiers_gone && extra_score(EARNED_SLOT) == 0 && extra_score(STATE_SLOT) == 0 &&
                   ! intro_seen() && ! ending_seen() && presents_found_count() == 0 &&
                   extra_score(MORE_PRESENTS_SLOT) == 0 && snowman_outfit(2) == 0 && pending_handover_game() == -1 &&
                   ! level_unlocked(GAME_SLED, 1) && ! has_king_bait() && king_caught_count() == 0 &&
                   ! king_trophy_hung() && extra_score(KING_SLOT) == 0 && ! malong_unlocked() && ! malong_beaten() &&
                   ! malong_announced() && malong_wins() == 0 && extra_score(MALONG_SLOT) == 0 &&
                   aiden_snowman().hat == 0 && extra_score(AIDEN_SNOWMAN_SLOT) == 0 &&
                   extra_score(SANTA_HAT_SLOT) == 0 && santa_hat_count() == 0 &&
                   extra_score(SKIS_SLOT) == 0 && ! skis_unlocked() && ! skis_visit_done() &&
                   extra_score(BELLS_SLOT) == 0 && ! bells_unlocked() && ! bells_visit_done() &&
                   extra_score(EASTON_SLOT) == 0 && ! easton_met(4) && ! easton_fish_given() &&
                   extra_score(CLIMB_BABY_SLOT) == 0 && ! climb_baby_joined() &&
                   ! howto_seen(GAME_HORSE) &&
                   extra_score(record_slot::HOWTO_FLAGS) == 0;
        };

        auto records_kept = [&]() {
            return extra_score(record_slot::SLED_ENDLESS) == 1234 && best_score(GAME_FLAPPY) >= 77 &&
                   win_count(win_tally::PINGPONG, 2, 3) >= 1 && play_count(GAME_HORSE) == plays_before &&
                   most_played_game() == most_before;
        };

        check(story_gone(), "reset: ornaments, flags, presents, outfits, King, Ma Long, snowman, hats, skis, bells, Easton, gingerbread man, how-tos gone");
        check(records_kept(), "reset: best scores, records, win tallies and play counters kept");
        bn::sram::read_offset(ghost_byte, sram_sled_ghosts_offset + 1000);
        check(ghost_byte == ghost_before, "reset: Sled ghost area kept");
        save_init();
        check(story_gone() && records_kept(), "reset: the same after reload");
        // The kept records give nothing back by themselves: only a new result earns an ornament again.
        check(earned_tier(GAME_FLAPPY) == 0 && report_result(GAME_FLAPPY, 0, 30) == TIER_BRONZE,
              "reset: ornaments are earned again by playing");

        BN_LOG("PROGRESS selftest done: slot21=", extra_score(EARNED_SLOT), " slot22=", extra_score(STATE_SLOT),
               g_failures ? " FAILURES " : " ALL PASS ", g_failures);
    }
#endif
}

#ifdef SB_DEV
// ---- Dev ROM only (sb_progress.h): setters that can also clear flags, for the dev menu ----
namespace sb::progress
{
    void dev_clear()
    {
        set_extra_score(EARNED_SLOT, 0);
        set_extra_score(STATE_SLOT, 0);
        set_extra_score(KING_SLOT, 0);
        set_extra_score(MORE_PRESENTS_SLOT, 0);
        set_extra_score(MALONG_SLOT, 0);
        set_extra_score(AIDEN_SNOWMAN_SLOT, 0);
        set_extra_score(SANTA_HAT_SLOT, 0);
        set_extra_score(SKIS_SLOT, 0);
        set_extra_score(BELLS_SLOT, 0);
        set_extra_score(EASTON_SLOT, 0);
        set_extra_score(CLIMB_BABY_SLOT, 0);
    }

    void dev_set_climb_baby(bool joined)
    {
        set_extra_score(CLIMB_BABY_SLOT, joined);
    }

    void dev_set_skis(bool unlocked)
    {
        set_extra_score(SKIS_SLOT, unlocked ? (1 << SKIS_UNLOCKED_BIT) | (1 << SKIS_VISIT_BIT) : 0);
    }

    void dev_set_bells(bool unlocked)
    {
        set_extra_score(BELLS_SLOT, unlocked ? (1 << BELLS_UNLOCKED_BIT) | (1 << BELLS_VISIT_BIT) : 0);
    }

    void dev_set_king_bait(bool has_bait)
    {
        set_field(KING_SLOT, KING_BAIT_BIT, 1, has_bait);
    }

    void dev_set_king_caught(int count)
    {
        count = count < 0 ? 0 : count > KING_CAUGHT_MAX ? KING_CAUGHT_MAX : count;
        set_field(KING_SLOT, KING_COUNT_SHIFT, KING_COUNT_BITS, count);

        if(count == 0)
        {
            set_field(KING_SLOT, KING_TROPHY_SHIFT, KING_TROPHY_BITS, 0);     // (no King, no trophy)
        }
    }

    void dev_set_king_trophy(int catcher)
    {
        set_field(KING_SLOT, KING_TROPHY_SHIFT, KING_TROPHY_BITS,
                  catcher >= 0 && catcher < (1 << KING_TROPHY_BITS) - 1 ? catcher + 1 : 0);
    }

    void dev_set_intro_seen(bool seen)
    {
        set_field(STATE_SLOT, INTRO_BIT, 1, seen);
    }

    void dev_set_ending_seen(bool seen)
    {
        set_field(STATE_SLOT, ENDING_BIT, 1, seen);
    }

    void dev_set_present_found(int index, bool found)
    {
        if(index >= 0 && index < PRESENT_COUNT)
        {
            set_field(present_slot(index), present_bit(index), 1, found);
        }
    }

    void dev_set_malong_beaten(bool beaten)
    {
        set_field(MALONG_SLOT, MALONG_BEATEN_BIT, 1, beaten);
        set_field(MALONG_SLOT, MALONG_CHEERED_BIT, 1, 0);      // (so Bo comes to cheer)

        if(! beaten)
        {
            set_field(MALONG_SLOT, MALONG_WINS_SHIFT, MALONG_WINS_BITS, 0);    // (no win without beating him)
        }
        else if(malong_wins() == 0)
        {
            set_field(MALONG_SLOT, MALONG_WINS_SHIFT, MALONG_WINS_BITS, 1);
        }
    }

    void dev_set_malong_wins(int wins)
    {
        wins = wins < 0 ? 0 : wins > MALONG_WINS_MAX ? MALONG_WINS_MAX : wins;
        set_field(MALONG_SLOT, MALONG_WINS_SHIFT, MALONG_WINS_BITS, wins);
        set_field(MALONG_SLOT, MALONG_BEATEN_BIT, 1, wins > 0);
    }

    void dev_set_malong_announced(bool announced)
    {
        set_field(MALONG_SLOT, MALONG_ANNOUNCED_BIT, 1, announced);
    }
}
#endif
