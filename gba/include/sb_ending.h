// The story ending (Gold on all 7 ornaments): Adam and Charly put the star on the big tree, the tree lights up,
// everyone gathers for a group photo ("Merry Christmas!"), then the end credits roll.
// The credits are one table at the top of src/sb_ending.cpp. The art: tools/art/make_ending.py.
#ifndef SB_ENDING_H
#define SB_ENDING_H

namespace sb
{
    // Plays the whole ending (about 70 seconds; holding A speeds up the words and the credits, nothing skips
    // the photo). Call it with the screen faded to black and nothing of the previous scene alive (it uses every
    // background layer except the UI layer, and up to 15 sprite palettes). Marks the ending as seen
    // (sb::progress::set_ending_seen()) as soon as the photo is taken, so switching off during the credits
    // still counts. Returns with the screen faded to black and everything released.
    // golden_star: the sparkling golden star (all 10 hidden presents found) instead of the normal one.
    void play_ending(bool golden_star);

    // Settings > Credits (decision 0064): only the last part of the ending, everyone walking along the snow while the
    // credits roll (holding A speeds them up, B or START leaves). Changes no progress (the ending isn't marked seen),
    // so it can be watched any time. Same rules as play_ending(): start faded to black with the screen to itself;
    // returns faded to black with everything released.
    void play_credits();
}

#endif
