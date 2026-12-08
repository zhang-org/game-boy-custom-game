# 0119: How multiplayer connects and opens

Date: 2026-12-08 · Status: proposed (Claude, built overnight for Adam; Adam's own choices are marked) · Adds to [0118](0118-multiplayer.md).

- **Our own connection code, not RetroArch netplay.** Hosting and joining happen inside the game without closing it, the host knows who is connected, nobody can hold up the others, and 10 players can be tested on a Mac. RetroArch only shows the picture.
- **One character each** in a room (Adam). You choose who you are once; the room only asks again if someone else already has them.
- **After a game everyone goes back to the lobby** and the host picks the next one, any that fits the number of people (Adam).
- **Party Mode is 3, 5 or 10 games,** the host picks (Adam). Points for places 1 to 4: 5, 3, 2, 1. In a "together" game everyone gets its stars.
- **MENU and the sleep timer do nothing while you are in a room,** because either would end it for the others. START opens "Keep playing / Leave".
- **Opening it:** `make-card --multiplayer` adds one line to Onion's GBA launch script, so the Christmas Park everyone already has opens the Single player / Multiplayer screen first. If anything is wrong with that screen, the GBA game opens as before. Without the option, cards are made as in v0.8.1.
