# 0007: How the cartridge save memory (SRAM) is split up, with the dev ROM area

Replaces [0003](0003-sram-map.md). Nothing in the normal ROM changes: this adds ranges that only the dev ROM (`snowberry_dev.gba`, built with `-DSB_DEV`) uses.

The GBA cartridge has 32 KB of battery-backed SRAM. Each user gets a fixed range:

| Bytes | Used by | What |
|---|---|---|
| 0 - 2047 | `sb_save.cpp` | The main save: two copies (0 and 1024) of `save_data`, which must stay under 1024 bytes. |
| 2048 - 4095 | free | |
| 4096 - 18687 | `games/sled.cpp` | Sled Dash ghosts: one `ghost_run` per course (Easy, Medium, Hard), `GHOST_SRAM_STRIDE` = 4864 bytes apart, each with its own tag (`SBGHOST1`) and checksum. |
| 18688 - 18943 | `sb_dev.cpp` (dev ROM only) | Dev settings (256 bytes): tag `SBDEVST1`, checklist ticks, debug toggles (map overlay, verbose log), checksum. |
| 18944 - 19199 | `sb_variants.cpp` (dev ROM only) | Prototype variant choices (256 bytes), with their own tag and checksum. |
| 19200 - 27647 | `sb_dev.cpp` (dev ROM only) | 4 save snapshots of 2112 bytes each: a 64-byte header (tag `SBSNAP01`, a short description such as "B2 S1 G4 2 wait 3\|", the checksum of the data, the header's checksum), then a raw copy of bytes 0 - 2047. |
| 27648 - 32767 | free | |

Rules:
- A new user takes a free range and adds a row here, in a new decision file that replaces this one.
- Every block has a tag and a checksum, so a fresh cartridge (all 0xFF) or old data is ignored rather than misread.
- The normal ROM never reads or writes the dev ranges (all that code is behind `#ifdef SB_DEV`). The dev ROM has its own save file (`snowberry_dev.sav`), so in practice the dev ranges only ever exist in that file.
- A snapshot holds only the main save (scores, settings, ornament progress, flags). Sled Dash ghosts, dev settings and variant choices are not part of it, and restoring one leaves them as they are.
