# Making a Miyoo SD card for Christmas Park

For Adam and Charly. One command makes a card that is ready to gift. Why it needs more than copying the ROM: the game saves at once, but only into the emulator's memory, and Onion as it ships doesn't write that to the card until the game is closed ([decision 0113](decisions/0113-saving-crashes-jingle-bells.md)).

## A new card

You need the **Onion setup folder** (`Onion OS Setup`: Onion v4.3.1-1, already installed). It is not in the repo, and must never be: the repo is public and the folder holds BIOS files. Git ignores it in the repo's main folder.

1. **Format the card as FAT32.** Everything on it is lost. Mac: Disk Utility, pick the card itself (not the volume under it), Erase, "MS-DOS (FAT)", "Master Boot Record". Windows can't do it for cards over 32 GB: see [Onion's guide](https://onionui.github.io/docs/installation/fresh).
2. **Run make-card** from the repo folder. It needs about 1.5 GB and some minutes.
   - Mac: `tools/miyoo/make-card.sh "Onion OS Setup" /Volumes/ONION --rom gba/christmas_park.gba`
   - Windows: `.\tools\miyoo\make-card.ps1 '.\Onion OS Setup' E:\ -Rom .\gba\christmas_park.gba`

   Always make the card this way. Dragging the folder in Finder misses the hidden `.tmp_update` folder, and adds hidden files that Onion shows as games.
3. **Check it:** eject the card, put it back in, and run the same command with `--check` at the end (Windows `-Check`). It must say "All ... copied files are the same". This only works before the card's first start.

That's a finished card. It never formats or deletes anything, only takes an empty card, and doesn't change the setup folder.

**Every start**, the first one too, opens Onion's main menu, even if the Miyoo was switched off or lost power in a game ([decision 0115](decisions/0115-boot-to-main-menu.md)). Christmas Park is under Favorites, as the only favourite, and in Recents. There is no old game, save or play time on it. To go back to starting in the last game: Apps, Tweaks, System, Startup, "Auto-resume last game".

**What it changes** compared with the setup folder:

| | |
|---|---|
| RetroArch | `autosave_interval = "5"` (was off) |
| Hotkeys off | MENU+L2 (load state), MENU+R2 (save state), MENU+R (fast forward) |
| Wi-Fi | off, saves battery (Settings turns it on) |
| Battery | Onion's red icon below 20%, save and exit at 5% |
| Start | always the main menu, never a game (Onion's "Auto-resume last game" is off) |
| Christmas Park | always starts at its title screen, also after switching off in the game; only going back from the GameSwitcher (MENU in the game) keeps your place. Other games go on where you left off, as Onion does it |
| MENU button | on Onion's screens it opens the options, with "Refresh roms" in a game list (Onion's default opens the GameSwitcher); in a game it still opens the GameSwitcher |
| Favourites, Recents | Christmas Park is the only favourite, with its cover picture. The Recents tab is on and starts with Christmas Park in it. Onion shows four of the five icons, so a small scroll bar under the selected one shows all five ([decision 0126](decisions/0126-main-menu-scroll-bar.md)) |
| Games menu | NES, SNES, GB, GBC, GBA, Atari 2600, PSX; empty until you put games in `Roms/FC`, `SFC`, `GB`, `GBC`, `GBA`, `ATARI`, `PS` |
| Look | theme "3DS mini by MarsTaco" (the others are still there), battery percentage shown |
| Sound | menu music off, mute off; games and menu clicks keep their sound |
| New | the save guard (below) |

Volume, brightness and the 15-minute sleep stay as in the setup folder. `--keep-gbc` (`-KeepGbc`) also copies the old Game Boy Color Ping Pong. What isn't copied is listed in `tools/miyoo/card-leave-out.txt`.

**Multiplayer (not released yet).** `--multiplayer multiplayer/park/build/card/ChristmasPark` (`-Multiplayer`) makes Christmas Park open with a Single-player / Multi-player screen. It also makes Settings > Multi-player in the GBA game work (decision 0125). `multiplayer/park/build.sh` makes that folder (Mac only for now). Give the option with `--check` too. Nearby games need no Wi-Fi settings; Home Wi-Fi, Direct (called Far away before version 25) and Park server need the Miyoo connected to Wi-Fi once in Onion's settings.

## Test one card on a real Miyoo

Once per new version of these scripts. Then erase that card and make it again, so nobody gets your test save.

1. **Power cut:** earn a high score or an ornament (a small disk blinks in the top right). **Wait 15 seconds**, then take the battery out while it's on and not charging. (Holding POWER saves properly, so it proves nothing.) Start again: the main menu must open. Open the game: it must still be there.
2. **Repair:** switch off. On the computer, replace `Saves/CurrentProfile/saves/mGBA/christmas_park.srm` with an empty file of the same name. Start again and open the game: everything must be back.
3. **Battery warning:** unplugged, in Onion's Terminal app (install it with Package Manager), type `echo 14 > /tmp/percBat`, then start the game. Within 25 seconds a yellow line at the bottom left says "Battery low: 14%. Please charge me!" for about 9 seconds.
4. **Is the guard running?** After playing, `Saves/CurrentProfile/christmas_park_backup/mGBA/new.srm` is on the card.

## The save guard

`christmas_park_guard.sh`, in `.tmp_update/startup/` on the card. Onion runs it at every start.
- **At the start, before a game can open:** if the save is missing, empty, cut short or damaged, the newest good backup goes back. If only one of its three save files is damaged, only that one. A good save is never replaced.
- **While a game runs:** every 3 seconds it makes Linux write everything to the card. When the save changed, it checks that it's whole and backs it up: the last two, and the save from before a "new game" (`keep.srm`).
- **Battery:** a message at 20, 15 and 10%, not while charging. If it can't be shown, the Miyoo buzzes three times.

**Progress is on the card about 10 seconds after the disk blinks, at worst** (RetroArch 5, the guard 3, writing 1 or 2). Without the guard it would be up to 40. If the power goes in the very moment the save is written, the backup is used: that can lose the last thing saved.

## A card that's already in use

Saves are kept. Switch off, card in the computer, then:
- Mac: `tools/miyoo/setup-card.sh /Volumes/ONION --rom gba/christmas_park.gba`
- Windows: `.\tools\miyoo\setup-card.ps1 E:\ -Rom .\gba\christmas_park.gba`

It puts the new version on the card under the same name (so the save still belongs to it), sets the old version's save states aside as `.old` (**a state from v0.7.2 or older freezes v0.8**), and sets the autosave, the guard and the battery options. It doesn't change the hotkeys, Wi-Fi or menus. Safe to run twice. **Run it again after every Onion update, reinstall or reset.**

- **Copied the ROM by hand, or the game starts with a frozen or black picture:** run it with `--clear-state` (`-ClearState`).
- **It says DIFFERENT:** that file overrides the autosave. Set `autosave_interval = "5"` in it and run the script again.
- **Start fresh.** One save file: press L on the game's save file screen. The whole card: switch off and delete `christmas_park.srm` in `Saves/CurrentProfile/saves/mGBA/` (and `gpSP/`) **and** the folder `Saves/CurrentProfile/christmas_park_backup`, or the guard brings the old save back. Then run it with `--clear-state`.
- **Get an old save back:** switch off, copy `keep.srm` (or `old.srm`) from `christmas_park_backup/mGBA/` over `saves/mGBA/christmas_park.srm`, then run it with `--clear-state`.
- **Remove the guard:** `--remove-guard` (`-RemoveGuard`).
- **Don't set Onion's "Save and exit" above 5% by hand:** at or below that number Onion closes the game within 15 seconds and switches off, every time, even while charging.

## Notes for whoever maintains this

- Change each `.sh` together with its `.ps1`. **The `.ps1` files have not been run on Windows yet:** try the first one on an empty folder instead of a card.
- The setup's Onion starts GBA games with mGBA (32 KB saves, in `saves/mGBA/`). Newer Onion versions use gpSP (128 KB, `saves/gpSP/`). The guard handles both.
- `card-files/` is copied onto the card as it is (it has hidden files): the favourite, Recents, the menu options and the battery percentage. In `.tmp_update/config/`, `.name` means on and `.name_` off.
- **Starting in the main menu** is `.noAutoStart` (Onion then deletes `cmd_to_run.sh`, the last game, at every start), 0 in `startup/tab` and `startup/app` (both in `.tmp_update/config/`), and `.tmp_update/startup/boot_to_menu.sh`. That last one is for power lost while the GameSwitcher (MENU in a game) is open: Onion would open it again.
- **Starting at the title screen** is `.tmp_update/startup/christmas_park_title.sh`. It renames the game's automatic save state to `.old` at every boot, and when the game is opened from the menu: make-card adds a line to `Emu/GBA/launch.sh` for that. An Onion update can take that line out; then only the boot part works.
- **The main menu's scroll bar** is drawn into the theme's icons by `scroll-icons.sh`, which `make-card.sh` runs. It needs ffmpeg. `make-card.ps1` doesn't do it yet.
- The card has no `active_theme` file on purpose. At the first start Onion sees that it doesn't match `system.json` and applies the theme itself.
- **The gift's settings win once per Miyoo and card version** (decision 0131). Onion keeps a settings file per Miyoo in `.tmp_update/config/system/<id>.json` (theme, volume, brightness, sleep, Wi-Fi) and copies it over `system.json` at every start. On a card that a Miyoo used before, even one whose files were deleted but not formatted (Onion's folders are hidden), the old theme would come back. So make-card also writes the gift's settings to `.tmp_update/config/christmas_park/system.json` with a version stamp (`card`), and `.tmp_update/startup/christmas_park_settings.sh` puts them back the first time that card version starts on a Miyoo, applies the theme's icons and saves them as that Miyoo's own. Later changes on that Miyoo stay until the next card. **A setting the gift needs goes in `card-files/` or in make-card's `want_system`, never only on one Miyoo:** whatever is set by hand on a Miyoo doesn't reach the zip.
- PSX needs no BIOS file: the core has a built-in substitute. A few games may still want a real one.
- `GBA_cache6.db` is Onion's game list with the name "Christmas Park" in it. After "Refresh roms" Onion makes its own, and the game is called `christmas_park`.
- `SH=dash dash tools/miyoo/test_guard.sh` tests the guard (about a minute); again with `CORE=gpSP`.
