# 0146: Ping Pong in teams, for any number of people (version 24)

Adam, 2026-12-11. Today multiplayer Ping Pong is only 1 against 1. Now it fits a room of any size, as two even teams that
play one-on-one matches. Lines marked *(default)* are choices the agent made to fill gaps; Adam can change them.

## Rules

- **2 people:** exactly as now, 1 against 1, no extra screens. *(default)*
- **3 to 10 people:** always two teams. People choose their team on the teams screen like in other team games. Then
  the room fills the smaller team with CPUs so both sides are the same size (`.add_up`: 3 people become 2 v 2 with one
  CPU, 5 become 3 v 3).
- **Pick your opponent:** after the teams, a new screen shows both teams. Everyone picks who on the other team they want
  to play. A pick makes a pair at once, and both people are taken (first come). *(default)* When only CPUs are left
  without a partner, they pair up by themselves, CPU against CPU if needed. No timer: the screen waits for people,
  and the one with the host's powers can hold A to pair the rest at random (like other waiting screens).
- **The matches:** every pair plays one match, all at the same time *(default)*, each Miyoo showing its own table in
  the TV hall. The match rules don't change: first to 5 points, 2 ahead, the same serve and swing.
- **After your match** you watch the others: Left/Right switches which table you see *(default, like Snow Fort)*.
  A bar at the top shows both teams' wins so far.
- **Team score:** each match won gives the winner's team +1.
- **Tie:** if both teams won as many matches, the team that scored more points in total, over all its matches,
  wins. *(default)* Still equal: a tie.
- **Results:** a column per team: matches won at the top (and the total points when they decided a tie), then each
  person with their match, like "won 5-3" or "lost 2-5". When a name in the room is too long for the narrow column,
  every row shortens to "W 5-3" / "L 2-5", and with very long names to just "5-3" (your points first). *(default, open
  for Adam)*
- The top bar's box for your own team has a yellow edge, so you can tell which number is yours while watching.
- CPU vs CPU matches play for real (the CPU is the same as today's). Someone who drops gets the usual pause and choices
  (0127); a CPU standing in plays their match.
- `PARK_VERSION` goes up (24 here; whichever of this and 0145 merges second takes 25).

## Adam's answers to the review (2026-12-12)

- **Results keep the words:** always "won 5-3" / "lost 2-5", never "W 5-3" or a bare "5-3". Ping Pong makes the name column
  narrower (or shortens names) instead.
- **A pick that lost the race does nothing:** a miss sound, the cursor stays, you pick again. Never paired with someone
  you didn't point at.
- **Ping Pong is in Party Mode and Team Party,** now that it fits 2 to 10.
- **Someone leaves in the middle of a match:** a CPU finishes it for them, like other games' stand-ins, so the points
  for the tiebreak stay fair. No forfeit.
- *(agent's call)* Someone left without an opponent after people left gets a CPU opponent instead of sitting out. The
  last free pair still pairs by itself. The room's 3-2-1 over the pick screen stays as it is.
