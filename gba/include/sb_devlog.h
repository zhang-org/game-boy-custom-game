// Dev ROM event log and automatic checks (snowberry_dev.gba only).
//
// In the normal build (no SB_DEV) every macro here compiles to nothing and its arguments are NOT evaluated,
// so the gift ROM carries no logging code. In the dev build they print through BN_LOG, which the headless
// harness shows as "LOG: EV ..." / "LOG: CHECK FAIL ..." / "LOG: SHOT ...".
//
// Log grammar (keep to it: audits grep these lines). One space between fields, game ids are sb::game_id numbers:
//   EV scene <title|charselect|map|game:<id>|ornaments|ending|devmenu>
//   EV award <game> <tier>              a new ornament tier was earned (sb_progress)
//   EV unlock <game> <level>            a level became playable
//   EV handover <game> <tier>           a tier was handed over (hung on the tree)
//   EV save <ok|fail>                   the main save was written
//   EV present <index> <found_count>    a hidden present was found
//   EV snowman <index> <outfit>         a snowman outfit changed
//   EV variant <key>=<option letter>    a prototype variant was chosen (and once per variant at boot)
//   EV scenario <name>                  a dev scenario started
//   EV dev <what>                       anything else from the dev menu (preset, snapshot, checklist)
//   SHOT <name>                         ask the harness (--shot-on-log) to save a screenshot now
//   CHECK FAIL <check> <details>        an automatic check failed
//   CHECK OK <check>                    optional, for checks that run once (keep these rare)
#ifndef SB_DEVLOG_H
#define SB_DEVLOG_H

#ifdef SB_DEV
    #include "bn_log.h"

    #define SB_EV(...) BN_LOG("EV ", __VA_ARGS__)
    #define SB_SHOT(name) BN_LOG("SHOT ", name)
    #define SB_CHECK(cond, ...) \
        do { if(! (cond)) { BN_LOG("CHECK FAIL ", __VA_ARGS__); } } while(false)
    #define SB_DEV_ONLY(...) __VA_ARGS__
#else
    #define SB_EV(...) do { } while(false)
    #define SB_SHOT(name) do { } while(false)
    #define SB_CHECK(cond, ...) do { } while(false)
    #define SB_DEV_ONLY(...)
#endif

#endif
