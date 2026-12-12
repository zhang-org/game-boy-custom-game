# 0142: Team Party Mode and team versions of versus games

Adam, 2026-12-11.

## Team Party Mode
- **A switch on Party Mode**, not a new card: in the lobby, Party Mode gets a Teams setting, like a single game's.
- **The teams are made once, before the first game**, as Random teams or Choose teams. They stay the same for every game of the party.
- **Odd numbers:** a CPU joins the smaller team so the teams are even.
- **Games:** only team games that fit the crowd, picked at random. A game repeats only if there aren't enough for the party's length (3, 5 or 10).
  - Never Ping Pong (2 people) or the together games.
  - Curling only at 1 v 1 or 2 v 2, Volleyball at most 3 v 3.
- **Scoring:** the team that wins a game gets 1 point; in a tie both teams get 1. The team with the most points wins the party.
- **Podium:** it shows the winning team, and everyone on it gets a Party win.
- **A tie at the end:** one more game, a "Decider!" picked at random from the team games, breaks it.

## New team versions of versus games
They are playable in Team Party Mode, and also on their own (the Teams tab, random or chosen teams).
- **A CPU evens uneven teams in these games**, also when the teams were chosen by hand, so adding up is always fair.
- **Points games** (Penguin Slide, Stop the Clock, Find the Elf): the team's points added up.
- **Races** (Sled, Skate, Red Light): places become points. With N people, 1st gets N, 2nd N-1 and so on down to 1 for last; 0 if you didn't finish. The team with the most wins.
- **Distance games:** Road Crossing lanes and Gingerbread Race metres added up.
- **Survival games** (Snowball Dodge, Hot Present): a round ends when one team has nobody left, and that team loses the round. Rounds stay as they are. In Hot Present you can pass to anyone, friends too.
- **Not changed:** the rules of each game played alone (points, rounds, time).
- **Results:** a team page shows each person's own number, as in the team games now (.own).

## Built (version 21)
- **Party Mode settings:** the 4th lobby button ("5 games" / "5 in teams") opens a box with two rows: Games (3/5/10) and Teams (No teams / Random teams / Choose teams). Teams are made once, on a "Teams for the party" screen if chosen by hand, and kept for every game. A party CPU evens the teams and goes after the podium.
- **Even teams:** in a Team Party and in add-up games, a team can have at most 5 people (or half the game's max). The teams screen says "At most 5 on a team!" and won't start. If the host goes on anyway, people are moved to the smaller team at random.
- **Scoring:** +1 per game to the winning team (both in a tie), with a tally in the top right of the results page. A tie after the last game plays a Decider: at most 3, then the podium shows a tie. The podium shows the winning team. Every person on it gets a Party win; CPUs never do.
- **New `.add_up` games** (TEAMS_CAN, CPUs always even the teams; helpers `team_sum()` and `place_points()`):
  - Penguin Slide: points added up.
  - Stop the Clock: points added up; equal totals are a tie.
  - Find the Elf: the first team to find 5 elves wins.
  - Sled and Skate: place points, from N for 1st down to 1 for last.
  - Red Light: place points for reaching the presents; the game still ends when 3 have arrived.
  - Road Crossing: lanes added up. When a team is out, the other team plays on until it passes them (a "team chase").
  - Gingerbread Race: metres added up.
  - Snowball Dodge: a round is lost when a team has nobody left on the ice; stars for rounds won. 2 v 2 and up is one long round, as when played alone.
  - Hot Present: the team with nobody left loses; you can pass to anyone.
- **Played alone,** all ten games give the same score lines as before.
