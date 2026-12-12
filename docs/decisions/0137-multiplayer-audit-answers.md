# 0137: Answers to the version 16 audit's design questions (Adam, 2026-12-11)

The full multiplayer audit for version 16 (PR #187, decision 0136) fixed clear bugs and asked Adam about everything that changes how a game plays or sounds. His answers, all for multiplayer version 16. Rules from 0129-0136 still apply.

## Changes

- **Snow Brawl:** hit sounds (bump, smash) and the knockout crash play only for the people involved: the attacker and the one hit (or knocked out). Shield sounds stay as they are.
- **Reindeer Relay (rule change, Adam's choice):** a smaller team runs as many legs as the bigger team, its people taking turns, so in a 1 v 9 the lone player runs every leg. No reindeer fill-ins for the smaller team.
- **Tug of War:** a second B press in the same ring after a good heave does nothing (no stumble, no miss sound).
- **Snow Fort how-to:** when the line "Blizzard? Run to the middle!" shows, the demo has skipped ahead so the blizzard is closing in.
- **Cookie Kitchen:** CPU cooks work a bit slower, so one human with CPUs doesn't always get 3 stars. The star goals stay the same.
- **Ice Bumpers:** team games show their own goal and 3 how-to lines (teams, teammates, the smaller team's big tubes). Free-for-all text stays.
- **Balance Floe:** the splash is only for a person falling in and a lost present. Penguin dives get a small hop sound.
- **Paint the Snow:**
  - A present pickup's smash plays only for the one who grabbed it. With more than 4 players, only the first new present of a wave glints for everyone.
  - Team results show each person's part as a percentage (their share of their team's painting) instead of a running tile count like 15299. Scoring is unchanged.
  - The end "aww" for everyone who didn't win stays.
- **Stop the Clock:** a button click plays only for the one who pressed it (CPUs too); launch pads are personal as well. "Someone stopped your clock" plays the hurt sound; landing on a head keeps the bump.
- **Curling:** the 12-second turn skip stays, but a countdown shows in its last seconds so nobody is surprised.
- **End-of-game fanfare:** stays as the audit made it: only the winners, together games with stars, or a new top 5.
