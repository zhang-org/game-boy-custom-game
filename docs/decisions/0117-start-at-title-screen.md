# 0117: Christmas Park always starts at its title screen

Date: 2026-12-07 · Status: accepted (Adam, for v0.8.1) · Adds to [0113](0113-saving-crashes-jingle-bells.md) and [0115](0115-boot-to-main-menu.md).

Adam switched off in the middle of a game. Opening it again went on from that moment (Onion's automatic save state). It should always start at the title screen.

- **Opened from Onion's menu, or after switching on:** the title screen. Ornaments, story and high scores are all there; a round you were in the middle of is gone.
- **Going back from the GameSwitcher** (MENU in the game) keeps your place, so pressing MENU by accident doesn't cost a round.
- Other games still go on where you left off.
- An old save state is now never loaded after a power cut either. The game's own protection (0113) stays.
- The price: the game can't get a lost save back from a save state any more (0113). The save guard's backups do that.

How it works: [miyoo-setup.md](../miyoo-setup.md).
