// Starting the game again by itself (decision 0113): the gift can't be fixed by the people who play it, so nothing may
// be a dead end. Three things use it:
//   * a crash in the gift ROM: an error (BN_ASSERT, BN_ERROR: Butano's error screen) the game stuck for
//     10 seconds, or a stack that has grown over the variables. The dev ROM keeps the error screen and has no freeze watchdog.
//   * SRAM that isn't what this session wrote, after an old save state was loaded (sb_save.cpp, both ROMs).
//   * a save state made by another version of the ROM (gift ROM, from v0.8 on). gpSP loads those without asking, Onion
//     does it by itself at every start, and the game would hang. mGBA refuses them if ROMCODE (Makefile) differs.
// The restart is as clean as a power-on: interrupts, DMA, timers and sound stop, all memory is cleared, and the
// ROM runs from its first instruction. SRAM isn't touched. It calls no BIOS function (gpSP and mGBA emulate theirs).
#ifndef SB_RESTART_H
#define SB_RESTART_H

namespace sb
{
    enum class restart_reason
    {
        CRASH,      // the third in a row (each within 20 seconds of the last start) and later ones wait 5 seconds first
        SRAM,
        OTHER_ROM,
    };

    // Works from anywhere (an interrupt, a full stack).
    [[noreturn]] void restart(restart_reason reason);

    // How often the game has restarted for this reason without running well since (20 seconds for CRASH,
    // 5 minutes for the others). 0 after a power-on.
    int restart_count(restart_reason reason);

    // Right after bn::core::init(): errors restart the game from here on (gift ROM).
    void restart_on_errors();

    // Also where a save state of another version is noticed, in the V-Blank interrupt.
    // From here on the game must call sb::update() at least once every 10 seconds (gift ROM). Counted in the
    // GBA's own frames: pausing, sleeping, fast-forward and save states of the emulator can't set it off.
    void restart_watchdog_start();

    // Every frame (sb::update()).
    void restart_frame();
}

#endif
