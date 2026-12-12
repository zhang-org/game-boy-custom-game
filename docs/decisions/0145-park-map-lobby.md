# 0145: The multiplayer lobby becomes the park map (version 24)

Adam's feedback, 2026-12-11, after a family playtest. His dad hosted the room because he has the best Wi-Fi, but he
didn't know how to work the game as the host. Today the person who opens a room (seat 0) is two things at once: the
Miyoo everyone connects to, and the only one who can pick games, add CPUs, choose "Play again", skip waits and decide
what happens when someone's connection drops. This decision splits those two jobs.

Adam answered three rounds of questions; his answers are below. Adam also confirmed the small choices the agent filled in (2026-12-11).

## The room starter only runs the connection

- The person who starts the room hosts the connection, like now. Nothing else is special about them: no menu,
  no choices. If they leave, the room ends, like now.

## Joining: never "room full" below 10

- Joining is never refused because of the game that's chosen. 10 seats is the only limit; at 10 the join screen
  still says the room is full. Ping Pong no longer locks a room at 2 people.
- Games that don't fit the people in the room are grayed out in the game list, with how many people they're for,
  and can't be started. Party Mode still only plays games that fit.
- When you join: the character screen you have now (only free characters can be picked), then you appear next to
  the Christmas tree with a puff of snow, and everyone sees "NAME joined!".
- You can join while a game is on. You appear on the map and can walk, run and throw snowballs on your own. A banner
  says "Hot Present is on: you play the next game". When the game ends, everyone comes back to the map with you.
- The join screen's room card shows "Christmas Park", the people in it (n/10) and "PLAYING" while a game
  is on, but it can always be joined.

## The lobby is the park map

- After you choose a character you are on an exact copy of the single-player park map: the same picture, houses,
  trees, snow and walls (`gba/graphics/world/world_map.bmp`, `world_top.bmp`, the layout from
  `gba/tools/art/make_world.py` / `gba/include/sb_world_layout.h`). Everyone sees everyone walking. Each Miyoo's
  camera follows its own person.
- Family members only stand on the map when someone plays as them. No single-player townsfolk.
- No names over people's heads (Adam). CPUs carry a small "CPU" tag so they are clearly marked.
- **The Christmas tree** is full of everything: every ornament gold, the star, the pile of presents, the lights
  twinkling. It's only decoration now.
- **The game cabinet:** an arcade-looking cabinet stands in front of the tree (our own art). Press A at it to open
  the game menu that the host has today: the game list with tabs, CPUs, teams, Party Mode settings, Start.
- **One picker at a time.** The first person to press A at the cabinet is the picker until they close it with B or
  start a game. It's not about who deserves it, just the first one there, and only one at a time to keep it simple.
  No timeout and no taking over.
- **Watching.** Anyone else who presses A at the cabinet (or picks "Games" in the START menu) sees the same menu in
  watch mode: the picker's cursor moving and "Charly is picking". Their A wishes for a game, like guests' wishes now.
  When nobody is picking, "Games" in the START menu lets you browse without starting anything.
- **Fun extras on the map,** for while you wait: B runs (Adam), A facing nothing throws a
  snowball, sitting on benches, petting the reindeer. A snowball that hits someone makes a splat on them, nothing
  more (chill rule, 0129). Hidden presents and the single-player doormats are not part of it: the doormats are just
  decoration.

## Starting a game

- Everyone in the room plays (that's why games that don't fit are grayed out). When the picker presses Start, a banner
  "Snowball Dodge starts in 3..." shows on every map for 3 seconds, then everyone goes to the how-to together.
  The picker can cancel with B during those 3 seconds.
- **CPUs** are added by the picker in the cabinet menu, like now. They then stand on the map as their character
  (marked CPU), wander near the tree, and play every game until the picker removes them.
- **The picker gets the host's old powers** for that game and its results: what happens when someone drops (wait,
  CPU plays, go on without, kick), holding A to skip a waiting screen, moving CPUs on the teams screen, "Play again".
  If the picker drops out, those pass to the next person in the room (by seat).
- Pausing with START works like now: anyone pauses; they or the picker continue.

## After a game

- The results page starts with **"Play again"** chosen, not "Back to the park". The picker chooses. Pressing A asks a
  second time ("This is for everyone. Play again?" / "Back to the park?"), because it affects everyone. Everyone
  else does nothing on that page: no Ready button to press.
- "Back" (renamed from "Back to the lobby") puts everyone in a ring around the cabinet. Nobody owns the cabinet then:
  whoever presses A first picks the next game.
- "Play again" also takes in people who joined during the game. If the room no longer fits the game,
  "Play again" is grayed out and only "Back to the park" can be picked.

## START menu on the map

Games (the cabinet in watch or browse mode), Records, Change character, Go to the tree (puts you next to the
cabinet), plus what the START menu has now (Settings, Leave the room).

## Present Stack looks like the classic block game

Each cell of a piece is its own bevelled block (light top-left edge, dark bottom-right edge, dark outline), and a
piece's 4 cells are joined by a thick outline around the whole shape, so the shape is easy to read. Still in the
player's color. No ribbons or bows. The "next" preview uses the same look.

## Things to keep right (regression list)

- The map, the people on it, snowballs and the cabinet lock are part of the room state that rollback copies: whole
  numbers only, no `rand()`, nothing that depends on which Miyoo is "me" except the picture and sound.
- Someone joins in the middle of the 3-second warning, the how-to, the teams screen, a game, Finish!, the results or
  the podium; someone leaves (or drops) at each of those, including the picker and the room starter.
- Two people press A at the cabinet on the same frame: exactly one wins (the lower seat), the same on every Miyoo.
- The picker walks away or changes character while picking; the picker drops while the menu is open; the picker
  leaves during the results.
- Party Mode and Team Party with people joining between games; uneven teams; CPUs added and removed; the Records,
  high scores and wins still count.
- Far away (relay) and Home Wi-Fi rooms, not only Nearby; a reconnect after a drop lands you back where you were.
- `PARK_VERSION` goes to 24: version 23 Miyoos refuse version 24 rooms.

## Adam's answers to the review (2026-12-12)

- **A CPU makes room:** when all 10 seats are taken and some are CPUs, a joining person takes a CPU's seat (the CPU
  leaves with a puff of snow). A room is only full with 10 real people. The join card counts people, "n of 10".
- **Late joiners wait:** someone who joins during the 3-second "starts in 3..." or the teams screen doesn't cancel
  it. The game goes on without them; they walk the map and play the next one.
- **"Someone can't play?" only during a game:** from the 3-2-1 to the end of the results (and the podium). On the
  park map nobody has special powers.
- **"Open a room" instead of "Host":** "Open a room", "Ask whoever opened the room for the 4 numbers", "Waiting for
  the room" (and the like) on the connection screens.
- *(agent's calls, Adam can change them)*
  - Party Mode's pages between games work like a single game's results: only the picker presses A, nobody else
    needs to press Ready.
  - A Team Party win only counts for people who played at least one of its games.
  - The picker keeps the cabinet through short connection hiccups (up to 1 second, like pausing does).
  - "NAME joined!" and "is picking" never cover the cabinet menu's top box: they move below it while it is open.
  - CPU tags never overlap: they move apart when people stand close.
  - Present Stack's "next" preview uses 6-pixel blocks, so the shapes read better.
