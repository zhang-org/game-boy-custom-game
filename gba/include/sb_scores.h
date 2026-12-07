// High scores (decision 0090): the High Scores screen (Start > High scores), the top 5 after a run that made it, and
// "New high score!" during a run. The numbers themselves are in sb_save.h.
#ifndef SB_SCORES_H
#define SB_SCORES_H

#include "sb_text.h"

namespace sb
{
    // The list of games with each one's best and who got it; A opens a game's top 5 (its levels and modes stand in a
    // row, Left / Right move along it; Up / Down: the other games). Needs the whole screen. True if B closed it
    // (Start: false).
    bool high_scores_screen();

    // After a run was submitted (submit_score(), submit_extra()): if it made its board's top 5, shows the board with the
    // run blinking ("2nd place!") and waits for A. Does nothing otherwise, or if it was shown already. Call it before the
    // result box, with the game's HUD text hidden. Leaves the UI layer empty.
    void show_top5_place();

    // "New high score!" the moment a run passes the old best: bounces in like the ornament pop-ups, stays a moment, blinks
    // and goes. Never on a first score (nothing to beat).
    class new_best_banner
    {
    public:
        // A run starts; `best` is the record to beat (0: none).
        void start(int best);
        // Once a frame. x, y: where it settles (centred).
        void update(int score, int x, int y);
        // The run is ahead of the record (or there is none): a "Best" on the screen should follow the score now.
        [[nodiscard]] bool leading(int score) const { return score > _best; }
        [[nodiscard]] bool showing() const { return _t > 0; }
        void clear();
        void set_visible(bool visible);

    private:
        label _label;
        int _best = 0;
        int _t = 0;
        bool _told = true;
    };

#ifdef SB_DEV
    extern int g_dev_high_scores_opened;    // dev ROM: the tour checks that the screen ...
    extern int g_dev_high_scores_details;   // ... and a game's top 5 opened
#endif
}

#endif
