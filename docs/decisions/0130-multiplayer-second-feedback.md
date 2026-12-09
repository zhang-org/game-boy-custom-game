# 0130: Multiplayer second feedback round (Adam, 2026-12-09)

Adam played version 12 (decision 0129) and gave this feedback. This is the spec for multiplayer version 13. The rules from 0129 still apply, and so do these:

- **Chill rule:** simple mechanics, gentle ramps, the crowd is the hard part.
- **Don't change a game's rules** (points to win, lives, tries, rounds) unless this file says so. Making something easier or a CPU weaker is tuning, not a rule change.

## Shared

- **L and R reach the games.** Games get L and R as well as A, B and the D-pad, so Snow Brawl can use them. That changes the packets, so `PARK_VERSION` goes to 13. In menus L and R still switch tabs.
- **START on the how-to pages no longer skips.** It opens the START menu (Settings, back to the lobby, and so on) as everywhere else. The host still skips a how-to by holding A (the filling bar, then a confirm).
- **The teams button** cycles "No teams", "Random teams", "Choose teams". All four lobby buttons must fit on the screen. If they don't, shorten the button padding or the other labels a little, but keep these words.
- **Removed:** Jump Rope.

## Games

- **Red Light, Santa:** the warning before Santa turns varies at random, sometimes long and sometimes very short (about 0.3 to 1.2 s), and he stays turned for a random time. Now and then he fakes it: he starts to turn and then doesn't. There's always some warning, but you can't count on its length.
- **Snow Brawl:** more depth, so you can get good at it.
  - **Shield:** hold L or R for a shield that shrinks while held and breaks if it's held too long or hit too much.
  - **Roll:** L or R plus left or right is a dodge roll, safe for a moment.
  - **Ledge grab:** you grab the stage's edge automatically, with a short safe moment, and get up with a jump or an attack.
  - **Combos and hit-stun:** light hits chain into each other for a moment, and a heavy hit freezes both fighters briefly on impact before the victim flies off.
  - **Aiming a charged hit:** while you charge (hold A), the direction you hold sets where the hit goes when you let go.
  - Keep it readable with 10 people.
- **Cookie Grab:** the score bar moves to the bottom of the screen, so you can see more of the sky.
- **Snow Volleyball:** rebuild it like Mario Party's volleyball (Superstars, Jamboree), on a 2.5D court like Hockey's where you move in all directions.
  - The ball has a shadow, plus a pink circle on the ground where it will land.
  - A hits: the 1st touch is a bump, the 2nd a set, the 3rd goes over. B jumps, and B then A at the net is a spike.
  - Serve: hold A and let go.
  - At most 3 touches per side. First to 5 points, 2 ahead.
  - 1v1, 2v2 or 3v3.
  - Use Hockey's team bar.
- **Scaling with more people:** Snowman Defense (normal version), Balance Floe, Cookie Kitchen and Find the Elf get harder with more people, because more people makes them easier: more yetis, more things landing, more orders, bigger crowds or less time. Keep it chill with 2.
- **Balance Floe:** pushing presents is too hard. Make it easy.
- **Road Crossing:** keep a queue of the people who are out. When the group gets a heart back, the one who went out longest ago comes back first.
- **Snow Fort:** people who are out are not drawn at all (no clouds). Their own Miyoo follows someone still in: a teammate, or whoever has the most hearts. Left and Right switch who you watch, with an "Out: watching NAME" tag.

## Process

One overnight workflow on `adam/mp-feedback`, added to PR #180. In the morning: a card zip, Christmas-Park-v13-SD-card.zip. Don't copy it to the Miyoos and don't merge until Adam says so.
