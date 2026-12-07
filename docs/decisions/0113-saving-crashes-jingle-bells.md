# 0113: v0.8: saves that survive a dead battery, no dead ends, and the pony's jingle bells

Date: 2026-12-07 · Status: accepted (Adam's answers) · Changes [0064](0064-settings-credits-save-reset-story.md) and [0104](0104-simpler-high-scores.md)

## Why
A Miyoo's battery died while playing v0.7.2 and the save was gone.
- The game writes every change to SRAM at once, but that is the emulator's memory. RetroArch copies it to the SD card when the game is closed, or every `autosave_interval` seconds. **Onion ships with `autosave_interval = "0"` (off).** A GBA game can't trigger that copy.
- Onion also has `savestate_auto_load = "true"`: the game starts again from the last automatic save state. Current mGBA and gpSP don't put SRAM back from a state, so after a power cut the state's memory can be **older than SRAM**. The game then carried on with the old data and could write it over the newer save.

## Saving
- **SD cards:** Adam and Charly prepare every family Miyoo's SD card before gifting. `tools/miyoo/make-card` makes a new card from an Onion setup folder; `setup-card` updates one in use. Both (Mac and Windows) set `autosave_interval = "5"` in the card's `retroarch.cfg` (backup first, safe to run twice), and `docs/miyoo-setup.md` has the checklist, including a power-cut test.
- **An old save state never overwrites a newer save:** the game notices that SRAM is newer than its memory, writes nothing, and starts again from SRAM. If SRAM is the older one, it still wins.
- **Another version's save state** freezes the game. From v0.8 on the gift ROM notices it and starts again. A v0.7.2 state in v0.8 can't be caught (mGBA refuses it, because `ROMCODE` in the Makefile changes with every release; gpSP doesn't), so the card scripts rename old states to `.old`.
- **Saved when it's won, not when the round ends:** the ornaments of Jingle Flap, Gingerbread Jump, Snow Dash, Snowball Fight and Ping Pong. Quitting Ice Fishing keeps an ornament its score reached. Winter Derby and Ping Pong can't be paused once the round is decided.
- **An empty SRAM never beats a save state with progress:** if the card's save was lost (no valid file, or only the new save a first start makes) and the emulator goes on from a save state, the game writes the file in memory back and plays on. Only the file being played can be saved this way. A file the player erased stays erased.
- **Save icon:** small and blinking in the top right for about 2 seconds whenever story progress or a high score is saved. It means "saved in the game"; with the setting above RetroArch writes it out within 5 seconds, and (without the save guard) it is safely on the SD card up to about 40 seconds after the change (Linux keeps a written file in its cache for about 30 to 35 more seconds; checked 2026-12-07, see `docs/miyoo-setup.md`).
- **Save guard:** the card script also installs `tools/miyoo/christmas_park_guard.sh`. It syncs every 3 seconds while a game runs (so on the card about 10 seconds after the change, not 40), backs up the save, repairs a damaged one at boot and warns at 20, 15 and 10% battery. **It knows the save's layout: whoever changes the `SNOWBRY` tag, the file offsets or the checksum changes `look` in it too.** Onion's own battery options: icon below 20%, save and exit at 5%.

## Crashes
- In the gift ROM an error must never be a dead end: the game starts again by itself with the progress kept. The dev ROM still shows the error screen.
- It also starts again after 10 seconds stuck or when the stack runs over. From the third crash in a row it waits 5 seconds each time.
- Text with no sprite, palette or tiles left is left out instead of being an error (gift ROM). The park's path search no longer uses 3 KB of the stack.

## Cross-country opens with Ella's visit (like Cherry's skis, 0065)
- It stays out of the mode menu, the how-to, the map and High Scores until the visit, not just until the Gold. The visit comes once, on the map, after the Winter Derby Gold has been handed over. A save that already has the Gold gets it the next time it's on the map; old Cross-country scores come back with it.
- The Gold banner and the guides no longer say "Cross-country is now open!". Snow Fort's Endless still opens with its Gold.
- Ella walks up. Playing as Ella, Alyssa does. Saved in record slot 46 `JINGLE_BELLS` (bit 0 unlocked, bit 1 visit done, both in one write as the gift is given, so a crash or power cut can't lose or repeat it); Reset story clears it.
- **The gift:** a red harness with gold jingle bells on the pony. Once given it shows in all of Winter Derby (Easy, Medium, Hard, Cross-country, the how-to) and on the pony in the park. The bells jingle when she jumps.

### The lines ("/" = row break, one box per bullet, [n] = the player)
Ella, to everyone but her siblings:
- [n]! Wait up!
- Gold in the Winter Derby?! / The pony won't stop bragging.
- The arena's too small for you / two now. Try Cross-country!
- Here, I made her a harness. / It has jingle bells on it!
- (the gift) You got jingle bells! / Cross-country is open: / ride as far as you can!
- Go on, make some noise! / She loves it!

Ella, to Alyssa or Aiden:
- [n]! Wait up!
- Mom told me you got the Gold. / I'm not jealous. At all.
- The arena's too easy now. / Go try Cross-country.
- I made these bells for her. / You can borrow them. BORROW.
- (the gift, as above)
- If you lose one, [n], / you're grooming her.

Alyssa, to Ella:
- Ella! Wait up!
- Gold?! But I'M the rider! / You just brush her!
- Okay, that was really good. / Try Cross-country next!
- I made her jingle bells. / They're off Mom's tree. Shh!
- (the gift, as above)
- If Mom asks, the bells were / Aiden's idea.

Ella in the park afterwards, to non-siblings, added to her current lines:
- She jingles in her sleep now.
- Everyone hears us coming now!
- I polish every single bell. / All twelve of them.
