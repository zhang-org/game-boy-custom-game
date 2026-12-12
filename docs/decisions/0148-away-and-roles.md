# 0148: People who step away, the picker, and the room opener (version 24)

Date: 2026-12-12 (night) · Status: **Claude's calls**, made while Adam was away; he asked for it to be finished
without him. Adam can change any of them. Adds to [0145](0145-park-map-lobby.md) and [0127](0127-waiting-pausing-records.md).

Adam asked the audit of version 24 to look hard at situations where people are not next to each other or not paying
attention: someone goes to the bathroom and says "play without me", the person with the best Wi-Fi opens the room but
doesn't know how to play, the picker walks off. The audit fixed 23 clear bugs (for example, nobody could let a CPU play
for the room opener). These are the choices that were left, and what we do.

## Stepping away

- **"Take a break"** in everyone's own START menu, on the map and in games. A CPU plays for you in this game and every
  next one; on the map your character sits on a bench with a small "Break" tag. Any button brings you back
  ("Grandma is back!"), never a Wi-Fi drop that ends by itself. Everyone on a break: the results wait for someone to come
  back, CPUs don't start games on their own. No rules or points change. The picker can also put someone on a break, on the map too (only a
  break, never removing them).
- **"Don't wait any longer"** now gives a CPU to everyone it skips (they were statues before, and could block a serve
  or a throw). They take it back with any button. The hint says "Hold A: a CPU plays for Uncle".
- **The room opener who only wants to host:** opens the room, chooses "Take a break" once, puts the Miyoo down. A CPU
  plays for them all evening while their Miyoo runs the connection. No special hosting mode. Their character starts
  facing down like everyone else, so a curious first A doesn't make them the picker.
- **"Close the room"** (only the opener has it) asks again with the cursor on No: "This ends the room for everyone."

## When the picker or boss walks off

- **Changes Adam's "no timeout" in 0145, gently:** a picker who is using the cabinet is never interrupted. After 60
  seconds without a button from them, anyone else at the cabinet can hold A for 1.5 s (the green bar) to take it over
  ("Adam goes on for Charly").
- **The same for the boss** (who picked the game) on every screen that waits for them (how-to, teams, a "Waiting for"
  pause, results, Party pages): after 30 seconds without a button from the boss, anyone can hold A to take over. On the how-to and teams screen a boss
  who is ready and only waits for someone slow like everyone else gets 60 seconds. Buttons in a menu (Settings, Records)
  count as buttons.
- **Everyone sees who can move things on:** "Charly can go on" under the waiting and pause messages; after the 30
  seconds it becomes "Hold A to go on".
- **The picker leaves or drops during "starts in 3...":** the game starts anyway (everyone agreed); the boss passes to
  the next person as usual.

## Joining and leaving

- **Joining a full room during a game:** the joiner waits on "Joining after this game..." (not "Couldn't join") until
  the results or the park, then a CPU that isn't playing makes room. A running game never loses a CPU.
- **A Miyoo that never comes back:** on the park map, a place that has been disconnected for over 60 seconds (10 minutes for someone on a break, whose
  Miyoo may be asleep) is freed
  (the character vanishes in a puff). They can join again normally.

## Games and looks

- **Ping Pong teams wait for the slowest match:** finished players start out watching the closest match, the bar says
  "Waiting for 1 match", and the boss can hold A: "CPUs finish the other matches" (from the score as it is). No points
  or win-by-2 change.
- **Ping Pong with 2 people and a CPU:** random teams always put the 2 people on opposite sides. Ping Pong shows on the
  Versus and the Teams tab.
- **Sounds:** a snowball hit on the map gets its own thud. The teams screen plays the park song; the game's song starts
  with the how-to.
- **Curling 2 v 2:** the box at the start of each end says the order ("Red: Bo, then Cher"), and "You're up again!"
  replaces "You're next!" for the same person.
- **"NAME joined!"** shows in the hint line while the game menu is open, instead of covering its top row.
- Small looks: the big "3" no longer covers Ping Pong's pick screen, the news box doesn't cover Volleyball's banner,
  and the Brawl how-to says "Up+B: Fly (once)".
