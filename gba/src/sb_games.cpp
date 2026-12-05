#include "sb_games.h"

// The game list. Each game's record texts (best_text, mode_record) live in its own file (src/games/<game>.cpp),
// so a team changing its game never edits this table (docs/decisions/0008-game-redesigns.md).

namespace sb
{
    namespace
    {
        constexpr game_info games[GAME_COUNT] = {
            { "Jingle Flap", "Reindeer Roost", flappy_run },
            { "Ping Pong Pals", "Rec Hall", pingpong_run },
            { "Sled Dash", "Big Hill", sled_run, sled_best_text, sled_mode_record },
            { "Gift Tower", "Toy Workshop", catch_run, catch_best_text },
            { "Ice Fishing", "Frozen Pond", fishing_run, fishing_best_text, fishing_mode_record },
            { "Show Jumping", "Stable", horse_run, horse_best_text, horse_mode_record },
            { "Snowball Fight", "Snow Fort", snowball_run, snowball_best_text, snowball_mode_record },
        };
    }

    const game_info& game(int id)
    {
        return games[id];
    }
}
