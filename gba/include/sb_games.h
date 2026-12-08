// The list of mini games and the places on the town map where they are played.
#ifndef SB_GAMES_H
#define SB_GAMES_H

#include "bn_string.h"

namespace sb
{
    enum game_id
    {
        GAME_FLAPPY = 0,  // Jingle Flap: fly the sleigh between the chimneys, drop presents (endless, score)
        GAME_PINGPONG,    // Ping Pong: first to 5 (win by 2) vs. the CPU, Easy/Medium/Hard + training
        GAME_SLED,        // Snow Dash: ride to the finish line with 3 hearts, Easy/Medium/Hard (+ Endless, score)
        GAME_CLIMB,       // Gingerbread Jump (the Gingerbread Tower): endless jumper, bounce up from shelf to shelf (height)
        GAME_FISHING,     // Ice Fishing: 3 casts, the power meter sets the depth, hook fish on the way up (score)
        GAME_HORSE,       // Winter Derby: jump a course, fewest faults (+ Endless cross-country)
        GAME_SNOWBALL,    // Snowball Fight: Battle Royale arena (+ Endless)
        GAME_COUNT
    };

    struct game_info
    {
        const char* title;   // name of the game, e.g. "Snow Dash"
        const char* short_title;    // the name where room is short, e.g. "Snowball": the top left of the how-to pages
        const char* place;   // place on the map, e.g. "Cascade Mountain"
        void (*run)();       // plays the game (intro, play, game over, retry) and returns to the map
        // The game's best record as text for the map, intro and high score list (see best_record_text()
        // in sb_save.h), or nullptr for the plain best score. Lets a game with its own kind of record
        // (times, placings, one per difficulty) format it in its own file.
        bn::string<40> (*best_text)(bool compact) = nullptr;
        // The game's records in its other modes (Endless, Team...), for the High scores screen. For index 0, 1, ...
        // it sets `name` (the mode, "Endless") and `text` (the compact record, "1234  Adam", or empty if there's
        // none yet) and returns true; past the last mode it returns false. nullptr = no other modes. Defined in
        // the game's own file, like best_text, so each team only edits its own game.
        bool (*mode_record)(int index, const char*& name, bn::string<40>& text) = nullptr;
    };

    const game_info& game(int id);

    // The game's short name (game_info::short_title, or its title if it has none).
    const char* short_title(int id);

    // Each game's entry point (src/games/<name>.cpp). They read sb::player_character().
    void flappy_run();
    void pingpong_run();
    void sled_run();
    void climb_run();
    void fishing_run();
    void horse_run();
    void snowball_run();

    // Each game's best record as text (game_info::best_text), defined in the game's own file.
    bn::string<40> sled_best_text(bool compact);
    bn::string<40> climb_best_text(bool compact);
    bn::string<40> fishing_best_text(bool compact);
    bn::string<40> horse_best_text(bool compact);
    bn::string<40> snowball_best_text(bool compact);

    // Each game's records in its other modes (game_info::mode_record), defined in the game's own file.
    bool sled_mode_record(int index, const char*& name, bn::string<40>& text);
    bool horse_mode_record(int index, const char*& name, bn::string<40>& text);
    bool snowball_mode_record(int index, const char*& name, bn::string<40>& text);

    // Ping Pong (src/games/pingpong.cpp). A match result as one number that sorts correctly (any win beats any loss,
    // then the bigger margin: pingpong_result_won() tells a win). pingpong_result_text() turns a saved record (slot
    // PINGPONG_FIRST + level holds the most wins one person has there, decision 0017) into text: "12 wins".
    int pingpong_result_value(int my_points, int cpu_points);
    bool pingpong_result_won(int value);
    bn::string<8> pingpong_result_text(int value);
    const char* pingpong_level_name(int level);


    // Scenes (src/)
    void title_scene();
    bool character_select_scene();      // true: B, back without choosing
    // The three save files (decision 0089): picks one and loads it. `saved`: Settings > Save & Exit came here, so it
    // says "Saved! You can switch off now." `changed` is set when another save is behind the getters now (another file,
    // or the played one was erased). Returns false if B was pressed (back to the title).
    bool save_file_scene(bool saved, bool& changed);
    // The way into the game: the title (not when `saved`), the save files, then character select (B: back to the save
    // files). In the dev ROM it stops after the title if a scenario was picked there. Returns `changed` (above): the map
    // must forget what it remembers.
    bool opening_scenes(bool saved = false);
    void world_map_scene();
}

#endif
