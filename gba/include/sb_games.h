// The list of mini games and the places on the town map where they are played.
#ifndef SB_GAMES_H
#define SB_GAMES_H

#include "bn_string.h"

namespace sb
{
    enum game_id
    {
        GAME_FLAPPY = 0,  // Jingle Flap: fly the sleigh between the chimneys, drop presents (endless, score)
        GAME_PINGPONG,    // Ping Pong Pals: first to 5 (win by 2) vs. the CPU, Easy/Medium/Hard + training
        GAME_SLED,        // Sled Dash: time trial through slalom gates, Easy/Medium/Hard courses
        GAME_CATCH,       // Gift Tower: stack presents in your arms, deliver the tower to the sleigh
        GAME_FISHING,     // Ice Fishing: cast, wait, reel, fill the bucket (timed rounds)
        GAME_HORSE,       // Show Jumping: jump a course, fewest faults (clear round = 0)
        GAME_SNOWBALL,    // Snowball Fight: hit whoever pops up from the forts, 5 waves
        GAME_COUNT
    };

    struct game_info
    {
        const char* title;   // name of the game, e.g. "Sled Dash"
        const char* place;   // place on the map, e.g. "Big Hill"
        void (*run)();       // plays the game (intro, play, game over, retry) and returns to the map
        // The game's best record as text for the map, intro and high score list (see best_record_text()
        // in sb_save.h), or nullptr for the plain best score. Lets a game with its own kind of record
        // (times, placings, one per difficulty) format it in its own file.
        bn::string<40> (*best_text)(bool compact) = nullptr;
    };

    const game_info& game(int id);

    // Each game's entry point (src/games/<name>.cpp). They read sb::player_character().
    void flappy_run();
    void pingpong_run();
    void sled_run();
    void catch_run();
    void fishing_run();
    void horse_run();
    void snowball_run();

    // Each game's best record as text (game_info::best_text), defined in the game's own file.
    bn::string<40> catch_best_text(bool compact);
    bn::string<40> fishing_best_text(bool compact);
    bn::string<40> horse_best_text(bool compact);
    bn::string<40> snowball_best_text(bool compact);

    // Ping Pong results (src/games/pingpong.cpp). A result is saved as one number that sorts correctly
    // (any win beats any loss, then the bigger margin); these turn it back into text like "5-2".
    int pingpong_result_value(int my_points, int cpu_points);
    bool pingpong_result_won(int value);
    bn::string<8> pingpong_result_text(int value);
    const char* pingpong_level_name(int level);

    // Sled Dash records (src/games/sled.cpp): best time per course, kept in sb_save extra records.
    int sled_record_slot();                     // first extra record slot (one per course: Easy, Medium, Hard)
    bn::string<12> sled_record_text(int value); // e.g. "41.3s"
    const char* sled_course_name(int course);

    // Scenes (src/)
    void title_scene();
    void character_select_scene(bool from_map);
    void world_map_scene();
}

#endif
