# Setting up a Miyoo SD card for Christmas Park

For Adam and Charly, before a Miyoo Mini Plus is given as a gift. About 10 minutes plus the power-cut test.

**Why this exists:** the game writes its save at once, but only into the emulator's memory. RetroArch (the emulator inside Onion) copies it to the SD card when you close the game, or every `autosave_interval` seconds. Onion ships with that set to `"0"` (off), so a battery that dies mid-game loses everything since the game was started. The script below turns it on, and installs a small "save guard" that runs on the Miyoo. Background: [decision 0113](decisions/0113-saving-crashes-jingle-bells.md).

## Checklist

1. **Install Onion and boot it once.** Follow [Onion's install guide](https://onionui.github.io/docs/installation/fresh) (format FAT32, copy the Onion files, put the card in the Miyoo, let the installer finish, wait for the main menu). Do this first: the installer is what creates `RetroArch/.retroarch/retroarch.cfg`, and a fresh install, Onion's "Reinstall (reset settings)" or Tweaks > Reset > "Reset RetroArch configuration" puts the stock `autosave_interval = "0"` back. "Update (keep settings)" and OTA updates keep the file.
2. **Switch the Miyoo off, put the card in the computer, run the script** (the card's folder is `/Volumes/<name>` on a Mac, a drive letter like `E:\` on Windows). From the repo folder:
   - Mac: `tools/miyoo/setup-card.sh "/Volumes/ONION" --rom gba/christmas_park.gba`
   - Windows (PowerShell): `.\tools\miyoo\setup-card.ps1 E:\ -Rom .\gba\christmas_park.gba`

   Leave out the ROM option to only fix the settings. The script checks that it is an Onion card, backs up `retroarch.cfg` once (`retroarch.cfg.bak-before-christmas-park`), sets `autosave_interval = "10"`, prints the line before and after, installs the save guard, sets Onion's battery options (icon below 20%, save and exit at 5%), and copies the ROM to `Roms/GBA/christmas_park.gba`. It is safe to run twice and never touches save files. It also lists any per-core or per-game override file that sets `autosave_interval` to something else (those win over `retroarch.cfg`). If it says DIFFERENT, fix that file and run it again; the script doesn't edit them.
   Eject the card properly before taking it out.
3. **Check Onion's battery options.** On the Miyoo: Tweaks > System. "Low battery warning" should show `< 20%` and "Low batt.: Save and exit" `< 5%`. (5 is the menu's highest. Don't force more by hand: at or below that number Onion closes the game within 15 seconds and switches off, every time, **even while charging**.)
4. **Check the save guard.** Play until something is saved (the small blinking save icon), wait 30 seconds, close the game, switch off and put the card in the computer: `Saves/CurrentProfile/christmas_park_backup/gpSP/new.srm` must exist (`mGBA` if you use that core). With Onion's Terminal app: `cat /tmp/christmas_park_guard.log` says `running`.
5. **Power-cut test** (once per card, and once on the first card of every new Onion version):
   1. Start the game and earn something that saves: a new high score or an ornament. Look for the save icon.
   2. **Wait 20 seconds.**
   3. Cut the power without a clean shutdown: with the Miyoo on and not charging, take the battery out. (Holding POWER is a clean shutdown and proves nothing.)
   4. Put the battery back, boot, start the game: the high score or ornament must still be there.
   5. The repair: switch off, and on the computer replace `Saves/CurrentProfile/saves/gpSP/christmas_park.srm` with an empty file of the same name. Boot and start the game: everything must be back.

   If something is gone: check the script said `autosave_interval = "10"`, look for override files, and do step 4.
6. **Battery warning test.** Play with the battery running down past 20%. A yellow line at the bottom left says "Battery low: 20%. Please charge me!" for about 9 seconds, and again at 15% and 10%. Faster: unplugged, in Onion's Terminal app, type `echo 14 > /tmp/percBat`, then start the game: the 14% message comes within 25 seconds. (Onion puts the real number back by itself.)
7. **Before gifting: start fresh** (below), so the new owner doesn't get your test save.

## What the save guard does

`christmas_park_guard.sh`, in `.tmp_update/startup/` on the card. Onion runs it at every boot.
- **At boot, before a game can start:** if the game's save is missing, empty, cut short or damaged, it puts the newest good backup back. If only one of the three save files in it is damaged, only that one. It never replaces a good save.
- **While a game runs:** every 3 seconds it makes Linux write everything to the card. When Christmas Park's save changed, it makes a backup, after checking that the save is whole. It keeps the last two, and the save from before a "new game" (`keep.srm`).
- **Battery:** the warnings above, for every RetroArch game, not while charging. If the message can't be sent, the Miyoo buzzes three times.

**How long until progress is on the card: about 15 seconds at worst** (RetroArch 10, the guard 3, writing 1 or 2). Without the guard it is up to 45. If the power goes in the very moment the save is being written, the backup is used: that can lose the last thing saved.

**Start fresh.** One save file: in the game, on the save file screen, press L. The whole card (switch off first), delete all of these, or the guard brings the old save back:
- `Saves/CurrentProfile/saves/gpSP/christmas_park.srm` (and in `mGBA`)
- the folder `Saves/CurrentProfile/christmas_park_backup`
- the automatic save states (run the script with `--clear-state` / `-ClearState`)

**Get an old save back by hand:** switch off, copy `keep.srm` (or `old.srm`) from `christmas_park_backup/gpSP/` over `saves/gpSP/christmas_park.srm`, and delete the automatic save state.

**Remove it:** run the script with `--remove-guard` (Windows: `-RemoveGuard`), or delete `.tmp_update/startup/christmas_park_guard.sh`.

## Putting a newer ROM on a card

- **Keep the same file name, `christmas_park.gba`**, in `Roms/GBA/`. RetroArch finds the save by the ROM's file name (`Saves/CurrentProfile/saves/gpSP/christmas_park.srm`, or `.../mGBA/` if that core is used), so the save keeps working. Don't touch that `.srm` file.
- **Delete the game's automatic save state.** Onion restarts a game from its last automatic state, and a state made by an older ROM can crash a newer one. Delete these, if they exist:
  - `Saves/CurrentProfile/states/gpSP/christmas_park.state.auto`
  - `Saves/CurrentProfile/states/gpSP/christmas_park.state.auto.png`
  - the same two in `Saves/CurrentProfile/states/mGBA/`
  - any `christmas_park.state1`, `.state2`, ... in those folders (states saved by hand)

  The script does it for you: `setup-card.sh <card> --rom <new rom> --clear-state` (Windows: `-ClearState`). Without that flag it lists the files when it replaces a ROM.
- **Run the script again after every Onion update, reinstall or reset.** (Updates leave the guard where it is, but a reinstall or reset puts Onion's own settings back.)

## Notes for whoever maintains this

- Both scripts do the same thing (`tools/miyoo/setup-card.sh` for the Mac's bash 3.2, `tools/miyoo/setup-card.ps1` for Windows PowerShell 5.1). Change both together.
- `SH=dash dash tools/miyoo/test_guard.sh` tests the guard on a made-up card (about a minute). Run it after any change to the guard.
- The `.ps1` has not been run on Windows yet (only the `.sh` was tested, on a made-up card folder). First Windows run: do it on a copy of a card, or check the backup file.
