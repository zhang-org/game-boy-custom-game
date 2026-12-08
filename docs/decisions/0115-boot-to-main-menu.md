# 0115: Gift cards start in Onion's main menu

Date: 2026-12-07 · Status: accepted (Adam, for v0.8.1) · Adds to the SD cards in [0113](0113-saving-crashes-jingle-bells.md).

Adam, after trying the first card: it shouldn't open the game every time you switch it on, because that gets in the way of people who want other games on the device.

## Starting
- **Every start opens the main menu**, the first one too, and also after switching off or losing power in a game or in the GameSwitcher.
- Christmas Park stays the only favourite, with its cover, and stays in Recents.
- Whoever wants the old way: Apps, Tweaks, System, Startup, "Auto-resume last game".
- Progress isn't affected: the game goes on from its save when you open it.

## The card's other menu choices
- **Theme:** "3DS mini by MarsTaco", with the battery percentage. The other themes are still there.
- **Games:** NES, SNES, GB, GBC, GBA, Atari 2600 and PSX, shown even when empty.
- **Recents tab on.** It starts with Christmas Park in it, so MENU in the game never shows an empty list.
- **Sound:** menu music off, mute off. Games and menu clicks keep their sound.
- **Hotkeys off:** MENU+L2 (load state), MENU+R2 (save state), MENU+R (fast forward).
- **Wi-Fi off**, to save battery.

`make-card` sets all of this on a new card. `setup-card` (a card in use) doesn't change menus. How it works: [miyoo-setup.md](../miyoo-setup.md).

## v0.8.1
Only the card changed. The game is the same ROM as in the v0.8 playtest, so `ROMCODE` stays `ZS08`: save states from that playtest still work.
