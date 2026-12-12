# 0144: Multiplayer ninth feedback (version 23)

Adam's playtest of version 22, 2026-12-11. Everything here follows the chill rule (0129) and never changes a game's rules
when tuning CPUs (points to win, tries, rounds), except Stop the Clock, which Adam asked to be rethought.

## Feedback and what we do

- **Tug of War: the CPUs don't seem to Heave!, and they should be able to mess up.** They did heave about half the rings,
  but a Heave! from one CPU in a team is hard to see and they almost never got it wrong. Now a CPU goes for most rings
  (about 3 in 4), and about 1 in 4 of those tries is too early or too late, so it stumbles like a person does. A Heave! is
  easier to see on anyone: the person throws themselves back, with a puff of snow.
- **Snowman Defense (together, 5 waves) was too easy.** Same 5 waves, same 5 hearts and stars. Waves 2 to 4 have more
  yetis that come closer together and walk a bit quicker, and the Yeti King has more health.
- **Paint the Snow: the CPUs are a little too bad.** They stand still less, pick their way better and go for presents more often.
- **CPUs should differ.** Every CPU gets a "form" for each game (`cpu_form()` in park.h): an off day, normal, or good at
  this game, mostly in between, so 0 on average. It changes every game. Each game's CPU uses it on its own skill (reach,
  reaction, timing, mistakes) by about 10 to 15% a step, so the best CPU in a crowd is clearly better than the worst,
  but no CPU is ever perfect or useless. On average the CPUs are as strong as before.
- **Stop the Clock: "still sucks" because of how it looks and the game itself.** Adam left the fix to us. See below.

## Stop the Clock, rebuilt as a game show

What was wrong: the Pico Park room (0132, 0134) had small buttons on the floor, a shelf, launch pads and people walking over
to stop each other's clocks. With many people it was a busy jumble, and the counting, the point of the game, got lost.

The new game is a TV game show (like the stopwatch games in Mario Party and on TV quiz shows):

- **The stage:** a big glowing countdown board hangs over a stage with a row of podiums, one per person, in their color,
  with their character behind it and a big round button on top. With more than 5 people there are two rows, the back row
  raised like bleachers. Spotlights and a curtain.
- **Play:** the board counts down from 10. After a few seconds (4, 3.5, then 3 s, as before) the lights dim and the board
  shows "?.??". Press **A** once to slam your button and stop your clock. One press a round, no going back.
- **Seeing the others:** when someone presses, their podium lights up (you see that they stopped, not their time). It
  tempts you to stop too soon.
- **Rules kept from 0132:** the round ends at 0; a clock not stopped by then went over and gets nothing. Of the stopped
  clocks the closest gets 3 points, the next 2, the next 1. Three rounds. Equal points: less time off in total.
- **The reveal:** the lights come back and every podium shows its time, one by one, the closest last with a drumroll;
  the winner's podium flashes. Gone: walking, jumping, the shelf, launch pads, stopping other people's clocks.
- **Teams:** the same, podiums in the team colors, points added up (0142). Equal totals are still a tie.
- **CPUs:** count like people, a bit off every round, sometimes a lot, using their form. Weak enough that about half their
  rounds go over.

## Built (version 23)

- **Tug of War:** in bot games the CPUs heave on about 60% of the rings and stumble a few times a game (a good CPU less, an off-day CPU more).
- **Snowman Defense (5 waves):** waves 2 to 4 have extra yetis (+1, +1, +2 per 5 people, growing less past about 5 people), gaps between yetis 150/140/130/115 frames (were 150/150/150/135), pace +6% a wave (was +5%), and the King has 12/11 of his old health. Endless is unchanged. CPU-only games with no stars: 4 people 11% -> 29%, 6 people 46% -> 73% (people play much better than the CPUs).
- **Paint the Snow:** CPUs stand around 24% of the time (was 35%), pick their way more tightly, and go for presents 72% of the time (was 60%).
- **CPU form:** every game's cpu() uses `cpu_form`. Where a game already had its own per-CPU luck that made CPUs differ (Skate, Snow Fort, Sled, Hot Present), form replaces that luck, so CPUs don't vary twice. Skate's spread is narrower than before.
- **Stop the Clock:** rebuilt as above. The how-to picture has no D-pad (a game that sets all four directions in `.unused` hides it).
