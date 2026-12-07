// Ornament progress: one ornament per game, upgraded Bronze -> Silver -> Gold, plus the story flags,
// hidden presents and snowman outfits of the town map. Everything is saved in sb_save extra record
// slots 21-22 (docs/decisions/0005-ornament-progress.md). The goals live in one table in sb_progress.cpp.
#ifndef SB_PROGRESS_H
#define SB_PROGRESS_H

namespace sb::progress
{
    constexpr int TIER_NONE = 0, TIER_BRONZE = 1, TIER_SILVER = 2, TIER_GOLD = 3;
    constexpr int PRESENT_COUNT = 10;       // one for each of the family (stage 4, decision 0026)
    constexpr int SNOWMAN_COUNT = 4;
    constexpr int SNOWMAN_OUTFITS = 4;      // outfit 0..3 (0 = bare)

    // The best tier the player has earned in a game (0..3) ...
    int earned_tier(int game);
    // ... and what Adam/Charly have handed over so far (0..3, never more than earned).
    int awarded_tier(int game);

    // Called by a game's results code, for its main mode only (Endless and Team modes give no ornaments).
    // level: 0 Easy, 1 Medium, 2 Hard (games whose goals go by score, Jingle Flap, Ice Fishing and Gingerbread Jump, pass 0).
    // value per game (docs/decisions/0008-game-redesigns.md):
    //   GAME_FLAPPY    score                         GAME_PINGPONG 1 if the player won the match
    //   GAME_SLED      1 if it reached the finish    GAME_CLIMB    height in metres (any level)
    //   GAME_FISHING   score (any level)             GAME_HORSE    total faults of a finished round (4 per
    //   GAME_SNOWBALL  1 if the player won                         knockdown or foot in the water)
    // Saves the earned tier if it improved. Returns the newly earned tier (1..3), or 0 if nothing new.
    int report_result(int game, int level, int value);

    // True for a game whose goals are scores at any level (Jingle Flap, Ice Fishing, Gingerbread Jump): one run can earn several
    // tiers, and its tiers don't open levels. False for a game whose levels give the tiers (Easy = Bronze ...).
    bool goal_by_score(int game);

    // The tier a result is worth by the goal table (0..3), whatever was earned before, without saving anything.
    // Same rules as report_result(): e.g. Jingle Flap's mid-run "BRONZE ORNAMENT!" pop-up asks it.
    int tier_for_result(int game, int level, int value);

    // Level 0 is always open; level 1 needs Bronze, level 2 needs Silver.
    bool level_unlocked(int game, int level);

    // The game's extra mode (Snow Dash's and Snowball Fight's Endless, Winter Derby's Cross-country) is hidden, with its
    // scores, until this: Snow Dash needs the skis (decision 0065), Winter Derby the jingle bells (decision 0113),
    // Snowball Fight its Gold (decision 0104).
    bool endless_unlocked(int game);
    // The mode that the game's Gold opens by itself (Snowball Fight's "Endless"), or nullptr.
    const char* gold_opens(int game);

    // The goal for a tier, short (fits ~26 characters): "Win on Medium", "Reach 50".
    const char* goal_text(int game, int tier);
    // The next goal with its tier name, "Silver: Reach 50", or "All gold!" when the game is done.
    // The text is in a small rotating buffer: copy it if you keep it (e.g. into a bn::string).
    const char* next_goal_text(int game);
    // "Bronze" / "Silver" / "Gold" ("" for TIER_NONE).
    const char* tier_name(int tier);

    // A game whose earned tier is above its awarded tier (the highest earned tier first), or -1.
    int pending_handover_game();
    // Awarded = earned for that game (saved).
    void mark_awarded(int game);

    int gold_count();
    bool all_gold();

    // Story flags (saved).
    bool intro_seen();
    void set_intro_seen();
    bool ending_seen();
    void set_ending_seen();

    // The 10 hidden presents on the town map, index 0..9 = the character each one is for (sb::chr; saved: 0-4 in
    // slot 22, 5-9 in slot 34, decision 0026; each found one goes under the tree).
    int presents_found_count();
    bool present_found(int index);
    void set_present_found(int index);
    int presents_left();

    // The ending (decision 0105) needs every ornament Gold and all the hidden presents, in any order. True when it
    // should start: both are done, every ornament is handed over, and it hasn't been seen yet.
    bool ending_due();

    // Snowman outfits, snowman index 0..3, outfit 0..3 (saved).
    int snowman_outfit(int index);
    void set_snowman_outfit(int index, int outfit);

    // Aiden's snowman (the Wang house's, world_snowmen[1]; living town 2, decision 0048): you pick its hat, scarf and
    // nose with Aiden. 0 = none (the nose: 0 = the carrot it's drawn with). Saved in record slot AIDEN_SNOWMAN (36).
    constexpr int AIDEN_SNOWMAN_HATS = 4;       // none, top hat, Santa hat, green beanie
    constexpr int AIDEN_SNOWMAN_SCARVES = 4;    // none, red, green, blue
    constexpr int AIDEN_SNOWMAN_NOSES = 3;      // carrot, coal button, red berry
    struct snowman_design { int hat = 0; int scarf = 0; int nose = 0; };
    snowman_design aiden_snowman();
    void set_aiden_snowman(const snowman_design& design);     // saved

    // The Santa hat Cherry knits for the player (decision 0058), saved per character (v0.6.1): whoever you play as
    // when you talk to Cherry on the map the first time gets one (and it goes on); after that, each talk takes that
    // character's hat off or puts it back on. Switching characters loads the new one's own state (none until Cherry
    // knits them one too). Playing as Cherry, you give anyone on the map theirs, or take it off, at the end of a talk
    // (decision 0091). Whoever's hat is on wears it everywhere, player or not: sb::character_sprite() and
    // sb::character_mini_sprite() give their sheets with the hat (except Cherry's: she wears hers anyway).
    // Saved in record slot SANTA_HAT (37): 2 bits per character; Reset progress clears it.
    bool santa_hat_given(int character);
    bool santa_hat_on(int character);                   // given and worn
    int santa_hat_count();                              // how many characters have one
    void give_santa_hat(int character);                 // saved: given and on
    void set_santa_hat_on(int character, bool on);      // saved (does nothing before it's given)

    // The skis (decision 0065): after the Snow Dash Gold (Hard cleared) Cherry walks up to the player on the map once,
    // says sledding is too easy for them and gives them a pair of skis (playing as Cherry: she gets her own out). The
    // skis unlock Snow Dash's Endless, which is hidden until then (not in its mode menu, not on the High scores
    // screen). Saved in record slot SKIS (39): bit 0 unlocked, bit 1 Cherry's walk-up done. Reset story clears it.
    bool skis_unlocked();
    void unlock_skis();                     // saved (once)
    bool skis_visit_done();                 // Cherry has been to see the player about the skis
    void set_skis_visit_done();             // saved (once)

    // The pony's jingle bells (decision 0113): after the Winter Derby Gold Ella walks up to the player on the map once
    // (playing as Ella: Alyssa) and gives them a red harness with gold bells. The pony wears it from then on (in Winter
    // Derby and in the park), and it unlocks Cross-country, which is hidden until then like Snow Dash's Endless.
    // Saved in record slot JINGLE_BELLS (46): bit 0 unlocked, bit 1 the walk-up done. Reset story clears it.
    bool bells_unlocked();
    bool bells_visit_done();                // Ella (or Alyssa) has been to see the player about the bells
    void give_bells();                      // both bits in one save: a crash or power cut can't lose or repeat the gift

    // Ma Long, Ping Pong's secret opponent (decision 0040), just for fun like the King of the Pond: no effect on
    // ornaments, goals, levels or the ending. Saved in record slot PINGPONG_MALONG (35); Reset story clears it.
    constexpr int MALONG_WINS_MAX = 255;    // the win count stops here
    bool malong_unlocked();                 // Ping Pong's Gold is earned (won on Hard): he's in Ping Pong's menu
    bool malong_beaten();                   // beaten at least once ...
    bool has_golden_paddle();               // ... which gave the player his golden paddle (the same thing)
    int malong_wins();                      // 0..MALONG_WINS_MAX: matches won against him, everyone together
    int malong_wins_of(int character);      // one person's wins against him, counted since decision 0104 (up to 99)
    bool malong_in_menu();                  // unlocked, and Bo has brought the news (or he was beaten before that existed)
    // A match against him was won: saved (beaten, +1 win). Returns true the first time (the paddle scene plays).
    bool set_malong_beaten();
    // The map tells the player about him once, after the Ping Pong Gold (Bo walks up): the map team's flag.
    bool malong_announced();
    void set_malong_announced();            // saved (once)
    bool malong_cheered();                  // Bo came after the first win (decision 0098) and has the golden paddle (0108)
    void set_malong_cheered();              // saved (once)

    // Easton the cat (decision 0073): saved in record slot EASTON (41). Reset story clears it. He remembers who has met
    // him (shy characters get a sniff the first time) and Billy's first fish (he doesn't like Billy until then).
    bool easton_met(int character);         // sb::chr ids
    void set_easton_met(int character);     // saved (once)
    bool easton_fish_given();
    void set_easton_fish_given(bool given = true);      // saved; false: Billy said No, so he's back to disliking him (0079)

    // Gingerbread Jump's gingerbread man (decision 0082): joins the first time anyone reaches 1000 m, and from then on catches
    // everyone once a climb. Shared, like Ma Long beaten and the King caught. Saved in record slot CLIMB_BABY (42);
    // Reset story clears it.
    bool climb_baby_joined();
    void set_climb_baby_joined();           // saved (once)

    // King of the Pond (Ice Fishing, decision 0018): saved in record slot FISHING_KING (33). Reset story clears it.
    // Billy (or his stand-in, sb::npc_role::IGLOO_FISHER) gives the bait on the map after the fishing Gold; the bait
    // is kept for good (catching the King doesn't use it up), so the King can be caught again and again.
    constexpr int KING_CAUGHT_MAX = 255;    // the count stops here
    bool has_king_bait();
    void give_king_bait();                  // saved (does nothing if the player already has it)
    int king_caught_count();                // 0..KING_CAUGHT_MAX, everyone together
    void add_king_caught();                 // saved, +1 (stops at KING_CAUGHT_MAX)
    // The King's trophy over the igloo (decision 0037): the first time you're back on the map after a catch, the
    // igloo's fisher walks up, thanks you and hangs it; the map then shows it for good. The catcher is the
    // character who brought the King back (the plaque names them), sb::chr ids.
    bool king_trophy_hung();
    int king_trophy_catcher();              // -1 while not hung
    void hang_king_trophy(int catcher);     // saved (once; needs king_caught_count() > 0)

    // Test builds only (main.cpp, SBT_CORE_EARNED / SBT_CORE_AWARDED): set the tiers exactly (also lower
    // ones). Awarded is kept at or below earned.
    void debug_set_earned(int game, int tier);
    void debug_set_awarded(int game, int tier);

#ifdef SB_PROGRESS_SELFTEST
    // Logs PASS / FAIL lines (BN_LOG) for the functions above. Changes the save: use a scratch save.
    void selftest();
#endif
}

#ifdef SB_DEV
namespace sb::progress
{
    // ---- Dev ROM only (sb_dev.cpp: progress page, presets, scenarios). Each one saves. ----
    // Clears every ornament tier, story flag, present and snowman outfit, the King bait and count, Ma Long,
    // Aiden's snowman, the Santa hat, the skis, the bells, Easton and the gingerbread man (slots 21, 22, 33-37, 39, 41, 42
    // and 46 to 0).
    void dev_clear();
    void dev_set_intro_seen(bool seen);
    void dev_set_ending_seen(bool seen);
    void dev_set_present_found(int index, bool found);
    // Ma Long (slot 35): beaten (the golden paddle) on/off, the win count (0..MALONG_WINS_MAX; > 0 also means beaten,
    // 0 with beaten false), and the map's "announced" flag.
    void dev_set_malong_beaten(bool beaten);
    void dev_set_malong_wins(int wins);
    void dev_set_malong_announced(bool announced);
    constexpr int DEV_EASTON_ALL = 0x7FF;   // Easton (slot 41) has met all ten, and had Billy's fish
    void dev_set_climb_baby(bool joined);   // Gingerbread Jump's gingerbread man (slot 42)
    // The skis (slot 39): unlocked and Cherry's walk-up done, both on or both off.
    void dev_set_skis(bool unlocked);
    // The jingle bells (slot 46): the same.
    void dev_set_bells(bool unlocked);
    // King of the Pond (slot 33): bait on/off, and the times caught set exactly (0..KING_CAUGHT_MAX).
    void dev_set_king_bait(bool has_bait);
    void dev_set_king_caught(int count);    // (0 also takes the trophy down)
    void dev_set_king_trophy(int catcher);  // -1: not hung
}
#endif

#endif
