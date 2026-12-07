# Setting up a Miyoo SD card for Christmas Park

For Adam and Charly, before a Miyoo Mini Plus is given as a gift. About 10 minutes plus the power-cut test.

**Why this exists:** the game writes its save at once, but only into the emulator's memory. RetroArch (the emulator inside Onion) copies it to the SD card when you close the game, or every `autosave_interval` seconds. Onion ships with that set to `"0"` (off), so a battery that dies mid-game loses everything since the game was started. The script below turns it on. Background: [decision 0113](decisions/0113-saving-crashes-jingle-bells.md).

## Checklist

1. **Install Onion and boot it once.** Follow [Onion's install guide](https://onionui.github.io/docs/installation/fresh) (format FAT32, copy the Onion files, put the card in the Miyoo, let the installer finish, wait for the main menu). Do this first: the installer is what creates `RetroArch/.retroarch/retroarch.cfg`, and a fresh install, Onion's "Reinstall (reset settings)" or Tweaks > Reset > "Reset RetroArch configuration" puts the stock `autosave_interval = "0"` back. "Update (keep settings)" and OTA updates keep the file.
2. **Switch the Miyoo off, put the card in the computer, run the script** (the card's folder is `/Volumes/<name>` on a Mac, a drive letter like `E:\` on Windows). From the repo folder:
   - Mac: `tools/miyoo/setup-card.sh "/Volumes/ONION" --rom gba/christmas_park.gba`
   - Windows (PowerShell): `.\tools\miyoo\setup-card.ps1 E:\ -Rom .\gba\christmas_park.gba`

   Leave out the ROM option to only fix the setting. The script checks that it is an Onion card, backs up `retroarch.cfg` once (`retroarch.cfg.bak-before-christmas-park`), sets `autosave_interval = "10"`, prints the line before and after, and copies the ROM to `Roms/GBA/christmas_park.gba`. It is safe to run twice and never touches save files. It also lists any per-core or per-game override file that sets `autosave_interval` to something else (those win over `retroarch.cfg`). If it says DIFFERENT, fix that file and run it again; the script doesn't edit them.
3. **Check Onion's low-battery save.** On the Miyoo: Tweaks > System > "Low batt.: Save and exit". It should show `< 4%` (the default; anything but Off is fine). This is the clean path: Onion closes RetroArch properly, which writes the save. It only works while `savestate_auto_save = "true"` in `retroarch.cfg`, which the script warns about and never changes. A battery that drops faster than Onion checks (it can happen on a worn battery) is what the autosave is for.
4. **Power-cut test** (once per card, and once on the first card of every new Onion version):
   1. Start the game and earn something that saves: a new high score on an arcade game, or an ornament. Look for the small blinking save icon in the top right.
   2. **Wait a full minute** without touching anything (see "How long until it is on the card", below).
   3. Cut the power without a clean shutdown: with the Miyoo on and not charging, take the battery out. (Holding POWER is a clean shutdown and proves nothing.)
   4. Put the battery back, boot, start the game, and look: the high score or ornament must still be there.
   If it is gone: check the script said `autosave_interval = "10"`, and look for override files again.

## How long until it is on the card

Honest answer: **up to about 45 seconds**, not 10.
- RetroArch writes the save file 10 seconds at most after the game changed it (only when it changed).
- But that write only goes to Linux's memory cache. Linux's usual defaults flush it to the card 30 seconds after, checked every 5 seconds (so 30 to 35 s). RetroArch doesn't force it (no `fsync`), and Onion doesn't change those settings. Only a clean shutdown or Onion's low-battery exit runs `sync` at once.
- So: earn something, then leave the game running about a minute before trusting it.

These numbers are the Linux defaults; the Miyoo's firmware may change them (not checked on a real device). The power-cut test is the real proof.

## Putting a newer ROM on a card

- **Keep the same file name, `christmas_park.gba`**, in `Roms/GBA/`. RetroArch finds the save by the ROM's file name (`Saves/CurrentProfile/saves/gpSP/christmas_park.srm`, or `.../mGBA/` if that core is used), so the save keeps working. Don't touch that `.srm` file.
- **Delete the game's automatic save state.** Onion restarts a game from its last automatic state, and a state made by an older ROM can crash a newer one. Delete these, if they exist:
  - `Saves/CurrentProfile/states/gpSP/christmas_park.state.auto`
  - `Saves/CurrentProfile/states/gpSP/christmas_park.state.auto.png`
  - the same two in `Saves/CurrentProfile/states/mGBA/`
  - any `christmas_park.state1`, `.state2`, ... in those folders (states saved by hand)

  The script does it for you: `setup-card.sh <card> --rom <new rom> --clear-state` (Windows: `-ClearState`). Without that flag it lists the files when it replaces a ROM.
- Run the script again after any Onion update that reinstalls RetroArch, and after "Reset RetroArch configuration".

## Notes for whoever maintains this

- Both scripts do the same thing (`tools/miyoo/setup-card.sh` for the Mac's bash 3.2, `tools/miyoo/setup-card.ps1` for Windows PowerShell 5.1). Change both together.
- The `.ps1` has not been run on Windows yet (only the `.sh` was tested, on a made-up card folder). First Windows run: do it on a copy of a card, or check the backup file.
