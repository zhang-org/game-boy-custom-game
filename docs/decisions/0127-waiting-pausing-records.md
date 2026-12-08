# 0127: Multiplayer waits for people, START pauses, and records

Date: 2026-12-08 · Status: decided by Adam unless marked · Replaces the timers and the "Keep playing / Leave" menu in [0119](0119-multiplayer-connection.md), and adds to the high scores in [0125](0125-endless-tabs-connection.md).

- **Nothing ends, serves or plays because people do nothing.** Every game waits, like on a couch. Real clocks, like a round's time limit, stay. Ping Pong has none, so it can wait forever.
- **A lost connection pauses the game for everyone** after 2 seconds: "Waiting for Charly...". After half a second of steady connection comes 3-2-1 and it goes on.
- **Their place stays theirs,** with character, score and team. Their Miyoo keeps trying without a time limit, and gets the same seat back even with a new address or after being switched off. Giving up asks "are you sure". If the host is gone, everyone waits for the host.
- **The third time in one game** there's no pause: a CPU plays for them until they are back, with a message and a small CPU sign on that person. If everyone drops at once it's the host's connection, and that doesn't count (Claude's choice).
- **Leaving on purpose** is not a lost connection: no pause, everyone sees who left.
- **The host can always go on** (START menu, always with "are you sure", starting on No): a CPU plays for someone, play without them, remove them, or back to the lobby. Also for someone who walked away. A CPU gives the place back when they reconnect or press a button. Someone who was removed can join again, but not by itself.
- **START pauses the game for everyone** and says who did it. They or the host continue, with 3-2-1. Someone who only watches until the next game can't pause it; START just opens their menu. Nothing fires by surprise (Claude's choice): in Ping Pong, Ice Hockey and Snow Fort a shot you were charging stays charged until you press and let go again, and A or B pressed during the 3-2-1 doesn't count until you let go. In the other games a button you let go during the pause is let go.
- **The how-to, teams, results (also between the games of Party Mode) and podium have no timers.** They wait for everyone and say for whom. The host can go on without waiting: at the how-to, people who are connected then simply play, and a CPU plays for people who are gone (Claude's choice).
- **Records** (SELECT on the Multi-player menu), from games this Miyoo was in: all endless games with their best score and who played, you in yellow; and wins per person for the versus games. Y opens a top 5 in the game list and the lobby.
- **What counts as a win:** first place, also shared, if someone came lower. For teams, everyone in the team. Not for CPUs, or for someone a CPU played for. Party Mode's games count, its podium doesn't (Claude's choice).
- Still in `who.txt.scores`; old files load. `who.txt` now also has the Miyoo's own random number.
- **Wishes:** guests can look through the games in the lobby (A), each on their own. A on a game means "I want to play this": one wish per person, A again takes it back. Everyone sees the faces on the games, and the lobby shows the top wish that fits the group. The host still chooses, and wishes nothing.
- **A wish is gone** once that game was really played, also inside Party Mode (Claude's choice), or when the person leaves. A lost connection keeps it. The endless version is its own wish.
- **The host holds A for 1.5 seconds** on a screen that waits, once ready themselves. Then comes the same "are you sure", on No.
- **CPUs:** among the characters, R fills the room with as many CPUs as the game allows, L removes all CPUs.
- **After any game** the host's cursor is on Start!, so once more is one press.
- **Present Stack:** holes stay when a row goes (they used to close, which was too easy). Turning can't put off the landing forever. Endless gets faster more slowly. The short Party Mode version needs 12 rows, or 13 with 3 or 4 people.
- **Avalanche Run:** the snow waits for the first button, at the start and after "One more try". So it can wait forever, like Ping Pong.
- **Toy Workshop, endless:** the first minute stays at the starting speed.
- **Snow Fort with two people:** 5 hearts instead of 3.
- **Gift Vault, "Find your color!" with 4 people:** after 45 seconds everyone can stand on every block.
- **Room code:** A goes to the next number and joins on the last. B always goes back.
- **Also:** Party Mode shows everyone's total with up to 10 people, the 3-2-1 says which team you are in, and "Join a game" puts the cursor on the room you just left.
- `PARK_VERSION` is 11.
