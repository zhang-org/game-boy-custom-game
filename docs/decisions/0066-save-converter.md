# 0066: The save converter: older saves are converted, never wiped; save version 8 with 50 record slots

Date: 2026-12-06 · Status: accepted (Adam: "add the save converter in its own PR") · Replaces the "older saves are not converted" rule of [0009](0009-record-slots.md), [0013](0013-win-tallies.md) and [0017](0017-record-slots.md) for every save from version 7 on, and grows 0017's slot table (with [0065](0065-skiing-gateless-levels-hidden-endless.md)'s slot 39) by slots 40-49. The SRAM map in [0007](0007-dev-sram-area.md) doesn't change.

## Why
The skiing PR (#140) took record slot 39, the last of the 40. More slots means a bigger `save_data`, so a new save version. Until now an older save version started fresh: that was fine before anyone had the gift, but it would wipe the family's progress after Christmas, and it already would wipe Adam's and Charly's test saves. So the save version may only change together with a converter.

## The rule
- **Never bump the save version without a converter step.** Every released layout (version 7 on) is converted field by field into the next one on the first boot; nothing is lost.
- Only ever **add** fields to `save_data` in a new version, keeping the fields before in the same order, so a step stays a plain copy with the new fields set to what a fresh save holds.
- The old layout is **frozen** in `sb_save.cpp` (`save_data_v7`, with a `static_assert` on its size). It never changes again.
- `save_data` must stay **under 1024 bytes** (two copies at SRAM 0 and 1024; `static_assert`s also check the copies don't overlap and stay out of the Sled Dash ghost area at 4096).
- Versions before 7 were never released (before v0.1): they still start fresh and their Sled Dash ghost area is erased (`EV reset older_save`), as before.

## Version 8
- Tag `SNOWBRY8`. `sb::extra_record_count` goes from 40 to **50**: slots **40-49 are free** (`record_slot::FIRST_FREE` stays 40; claim the lowest one in a decision file). 50 is the most that fits: `save_data` is now 1012 bytes (it was 852), and a 51st slot would make it 1028.
- Everything else (tag, sequence, the 8 best scores, music on/off, last character, records 0-39, the win tallies, the checksum) keeps its order and meaning. The new slots start empty (score 0, nobody), like a fresh save's.

## How the conversion works (`save_init()` in `gba/src/sb_save.cpp`)
1. Both copies are read as the current version. If one is valid, it loads as before (newest sequence wins).
2. Otherwise `load_older_save()` looks for a valid v7 copy (tag, checksum and fields checked against the v7 layout) and takes the newest one. `convert_v7_to_v8()` copies every field into the v8 layout and keeps the sequence number.
3. The result is written **once**, to the slot the normal write logic picks (sequence + 1, which is the other slot than the v7 copy it came from; if a copy ever sat in the "wrong" slot the sequence steps once more so it still never overwrites its source). The v7 copy stays until the second write, so a power cut during the conversion leaves it loadable, and the next boot converts it again.
4. The Sled Dash ghost area (and everything else in SRAM) is left as it is.
5. The next boot finds the v8 copy and loads it without converting again.

The dev ROM logs `EV save converted 7 -> 8 from slot<n> sequence <s> every field kept` and compares every field (`CHECK FAIL save convert ...` if one differs). A dev snapshot from before is converted the same way when restored.

## Adding version 9 later
Freeze today's `save_data` as `save_data_v8`, add `convert_v8_to_v9()`, make `load_older_save()` also accept a v8 copy and chain the steps (v7 -> v8 -> v9), and add the step to `SB_SAVE_SELFTEST` (`save_selftest()`). Write it up in a new decision file. A newer save in an older ROM (a downgrade) still starts fresh: only developers ever do that.

## Tested
`SB_SAVE_SELFTEST`: a v7 image with a different value in every field converts with everything kept, slots 40-49 empty, written once to the other slot, the v7 copy and the ghost area kept; a reload doesn't convert again; slots 40 and 49 save; a power cut during the conversion converts again; a corrupt newer copy (v8 or v7) falls back to the valid one; a fresh cartridge starts a new v8 save; a v6 save starts fresh. Adam's real v0.6.1 skiing save converted with every field equal and the High scores, ornaments and character-select screens pixel-identical in the v7 and v8 gift ROMs.
