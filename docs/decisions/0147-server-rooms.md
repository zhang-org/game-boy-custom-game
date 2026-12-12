# 0147: Server rooms, a fourth way to play far away

Date: 2026-12-12 · Status: **proposed, for Adam to choose** (measured and written by Claude) · Adds to [0120](0120-multiplayer-other-networks.md) and [0128](0128-far-away-hotspot.md).

Adam's complaint: Far away feels laggy, and it depends a lot on the host's Wi-Fi. His idea (2026-12-11): a paid server that we run only over the holidays. Someone opens a room on the server and the others join it there. Nearby, Home Wi-Fi and Far away stay as they are, so the server doesn't always have to be on.

## Why the host's Wi-Fi matters today

In every room, the host's Miyoo is the referee. Everyone sends their buttons to the host. The host decides what counts in each frame and sends that to everyone. Far away, each packet goes from one Miyoo to Cloudflare's relay and on to the other Miyoo. So every packet crosses **two** home connections, and one of them is always the host's.

Two settings decide how it feels:

- **The button delay.** Your press counts a few frames later, for everyone the same. The host picks it from the slowest person, up to 6 frames (0.1 s).
- **Corrections.** Your Miyoo doesn't wait for the others' buttons. It guesses that they keep holding what they held. When the real buttons arrive and the guess was wrong, it replays those frames at once. The others' skaters or the ball jump. The more frames it replays, the bigger the jump.

### Measured

`multiplayer/park/check.sh lagtest` (new) simulates Far away with a connection of its own for each Miyoo. A "good" connection is 40 ms each way to Cloudflare, plus up to 10 ms, with 0.5% of packets lost. The "hotspot" is a phone's hotspot: 120 ms, plus up to 60 ms, 3% lost, and about every 5 seconds a freeze of up to 0.4 s. The players press like people: a direction for 0.2 to 0.8 s, a tap of A about every second, B now and then. Each line is three runs of 90 seconds. Frames are 1/60 s.

**Ice Hockey, 4 people:**

| Case | Who | Button delay | Corrections a second | Frames replayed, usually (95% at most) | Buttons too late (frames) | Presses lost |
|---|---|---|---|---|---|---|
| a) Far away, everyone good | everyone | 100 ms (6) | 5.8 | 4.9 (6) | 0% | 0% |
| a) same, but 20 ms to Cloudflare | everyone | 56 ms (3.4) | 6.0 | 2.4 (3) | 0% | 0% |
| b) **the host on a hotspot** | the other three | 100 ms | 9.8 | **17.1 (19)**, once 36 | 0.5% | 0% |
| | the host | 100 ms | 11.6 | 6.0 (7) | 0% | 0% |
| c) a guest on a hotspot | the other three | 100 ms | 6.8 | 9.0 (12) | 0% | 0% |
| | that guest | 100 ms | 10.2 | 16.4 (19) | 3.0% | 1.0% |
| d) **server**, everyone good | everyone | 84 ms (5) | 10.3 | **2.8 (4)** | 0% | 0% |
| d) server, one on a hotspot | the other three | 100 ms | 10.1 | 7.0 (10) | 0% | 0% |
| | that one | 100 ms | 9.7 | 13.5 (17) | 3.2% | 3.4% |
| e) like c, each their own delay | the other three | **60 ms** (3.6) | 12.2 | 9.3 (13) | 0% | 0% |
| | that guest | 100 ms | 12.5 | 16.5 (19) | 1.3% | 0% |
| e) like b, each their own delay | the other three | 100 ms | 12.2 | 17.2 (19) | 0% | 0% |

**Ice Hockey, 8 people:** everyone good: 100 ms, 6.1 frames replayed. Host on a hotspot: the others replay 19.3 frames (once 38). A guest on a hotspot: the others 10.9, that guest 17.5. Server, everyone good: **67 ms and 3.9 frames**. Server, one on a hotspot: the others 7.3, that one 13.4.

**Ping Pong, 2 people** (the server can't be measured here: in the test the referee takes a seat, and Ping Pong has two): everyone good: 100 ms, 4.7 frames. Whoever isn't on the hotspot is fine; the one on the other end replays about 16 frames.

Snow Volleyball gave the same numbers as Ice Hockey. The game hardly matters; the connections do.

What it means:

- **Far away already uses the longest delay when everyone is good.** Two home connections of 40 ms each make 6 frames. That is part of why it always feels a bit slow.
- **A host on a bad connection hurts everyone else most.** The three others see jumps of about 17 frames, 0.3 s of the game redrawn at once. The host on the hotspot feels it least, because the host is the referee. This is Adam's "depends on the host's Wi-Fi".
- **A guest on a bad connection mostly hurts that guest** (16 frames). The others see 9.
- **With a server, nobody's Wi-Fi is the middle any more.** Each packet crosses one home connection, not two. When everyone is good, the delay drops from 100 ms to 67-84 ms and the jumps halve (5 to 3 frames). The case "the host is on a hotspot" can't happen. One bad connection still hurts its owner, and the others a bit (7 frames instead of 9 or 17).
- With a server, the person on the hotspot lost more presses (3.4% instead of 1%). The referee hears them sooner, so it waits less for late buttons, and a 0.4 s freeze is longer than that wait. Easy to fix: on the server, wait as long as Far away with two people does (0128). The numbers here are small (about 300 presses each), so treat them as a rough guide.
- Corrections come more often with a server or with a shorter delay (10 instead of 6 a second), but they are much smaller. Small, frequent ones are hard to see. Big ones look like teleporting.
- **No room ever paused or stalled** in these runs. The 0.4 s freezes are short enough.

### What the simulation can't show

- **The Miyoo's own Wi-Fi chip (8188fu).** It is weak, and it sometimes stops for a moment on its own. The simulation only knows the numbers above. The real "good" connection may be worse.
- **Real TURN.** Cloudflare's relay is modelled as "your leg plus their leg". The real path between two homes far apart, and how Cloudflare handles it, is unknown.
- **The 40 ms.** Nobody measured it on the Miyoos. With 20 ms instead, Far away is already much better (56 ms, 2.4 frames). Measuring it is the first step either way.
- **The server's place.** The test assumes the server is 8 ms from Cloudflare's door, near the family. A server far from some of them adds their distance.
- **How it looks.** The test counts frames. Whether a 7-frame jump in Ice Hockey bothers anyone only a playtest shows.

## The proposal: Server

### What people see

- **Join gets a fourth tab: Server.** It asks for a 4-digit code, like Far away.
- **Opening a room gets a fourth choice: Server.** The Miyoo gets a code from the server and shows it, like Far away.
- **Nearby, Home Wi-Fi and Far away don't change.**
- **When the server is off,** the tab says so: "The server is off. It runs over the holidays. Try Far away." Nothing else changes.

### What runs on the server

A small program that does the host's job: it hears everyone's buttons, decides what counts in each frame, and sends that to everyone. It doesn't draw anything and plays no sound. It works over UDP, like the Miyoos.

Someone who joins late, or whose game went wrong, needs a copy of the whole game (the "State"). Two ways to get it:

1. **Ask a player's Miyoo for it.** The server stays a pure messenger and knows nothing about the games. But the copy then travels over someone's home Wi-Fi again, the server has to trust that copy, and the host's code in `net.c` uses the game today (who is in the lobby, which game, is it running) to make its choices. All of that would need rewriting.
2. **Run the games on the server too.** It's all C, and `check.sh` already runs the room and the games on the Mac without a screen. The server would be `net.c` as the host, with `room.c` and the games, built for Linux. It has the copy itself, notices when someone's game differs, and needs almost no new rules. Running the game for 10 people at 60 frames a second is nothing for a server.

**Claude recommends 2.** It reuses what already works and is tested. The one thing to add: today the host is always seat 0 and a player. On a server, seat 0 would be nobody, and the person who opened the room leads the lobby instead (starts the game, adds CPUs, removes someone). Its buttons for those choices reach the server like everyone's.

One server program can hold many rooms at once.

Rough size of the traffic: about 30 kB a second for each person, each way. Eight people for an hour is about 1 GB. Every plan below includes far more.

### Finding rooms

- The code works like Far away: the Miyoo asks the room code service (the Cloudflare Worker) for a code.
- The Worker says where the server is, so the server's address never sits on the card, and it can change without new cards.
- The Worker knows whether the server is on (the server tells it every minute). That is how the tab knows to say "off".
- The server only accepts rooms the Worker opened: the Worker gives each room a ticket signed with a key that only it and the server know.

### Where and how much

Prices checked on 2026-12-12:

| Where | Smallest plan | Price | Notes |
|---|---|---|---|
| DigitalOcean | Basic Droplet, 1 CPU, 512 MB | $4 a month at most | paid by the second, so 3 weeks is about $3. Data centres in the US, Europe and Asia |
| Fly.io | shared-cpu-1x, 256 MB | $2.19 a month + $2 for its own address | UDP needs its own IPv4 address. Paid by the second. Can be stopped and started with one command |
| Hetzner | Regular Performance | from €5.49 a month (before tax) | Germany, Finland, Singapore, and two in the US (Oregon and Virginia) |
| Vultr | smallest plan | about $2.50-5 a month (not confirmed on their own page) | many places |

Any of them is enough. The server should be in the data centre closest to the middle of the family (Claude doesn't know where everyone lives). For the holidays only (about 3 weeks), any choice costs **less than $5 in total**.

On and off: a script turns the server on before the holidays and off after. Turned off, a Server room can't open, and the other three ways work as always.

### Safety

- **The family key**, like `relay/family.secret` today. The server talks only to Miyoos that have it. Someone who copies a card could use it; a new key stops that (0120).
- **It is not an open relay.** It never forwards packets to an address someone names. It only answers players who joined a room with a valid ticket, with its own packets. That way nobody can use it to send traffic elsewhere.
- Limits: at most a few rooms and 10 people each; anything else is dropped.
- Login to the server only with a key, never a password. The server's address and keys stay out of git, like the Worker's (the repo is public).

### The work

- **A server program** (`multiplayer/server/`): `net.c` as host, `room.c` and the games, a UDP loop at 60 frames a second, many rooms, no seat for itself.
- **`net.c` and `room.c`:** a host that isn't a player; who leads the lobby; a longer wait for late buttons on the server.
- **`link.c`:** talk to the server's address directly, no TURN.
- **The Worker:** hand out server rooms and tickets, know whether the server is on.
- **`core.c`:** the fourth tab on Join and the fourth way to open a room, the "off" message, the help text.
- **Deploying:** a way to put the program on the server and turn it on and off. Adam is on a Mac and Charly on Windows, so either one script for each (`.sh` and `.ps1`, doing the same) or, simpler, a GitHub Action that either brother starts with a button ("server on", "server off"). That works the same on both computers.
- **Tests:** `check.sh` gets a server case (the referee without a seat). Then on the Miyoos: Miyoo 1 and 2 on different connections (one on a phone's hotspot), measuring like 0138.

Claude's guess: one long day of building and one of testing on the Miyoos.

## The cheaper fix, without a server: each person their own delay

Today one delay counts for everyone, set by the slowest. Instead, each person's buttons could wait only as long as their own connection needs.

Measured in case e (above):

- **A guest on a hotspot:** the other three's delay drops from 100 ms to 60 ms (with 8 people, to 85 ms). The jumps they see stay the same size (9 frames) but come twice as often. The guest on the hotspot loses fewer presses.
- **The host on a hotspot: no help at all.** The host's connection is in the middle of everyone's path, so everyone still needs the long delay.
- With 2 people, the one on the good side gets no delay at all.

It changes `net.c` only (a delay per seat in each frame, so the games' "late" correction is right for each person), no server, no cost. But it doesn't fix the thing Adam complained about. A server does.

A free middle step: show who has the best connection in the lobby, and suggest that person opens the room. That avoids case b without any new code in the connection.

## Choices for Adam

1. **Server or not?** Or first the cheaper per-person delay, and the server later?
2. **Where?** DigitalOcean, Fly.io or Hetzner, and which city (where does most of the family live?).
3. **The server runs the games itself** (Claude's pick), or asks a player's Miyoo for the copy?
4. **Who leads a Server room's lobby?** The person who opened it (Claude's pick).
5. **Turning it on and off:** by hand, or a GitHub button for both brothers?
6. **The tab's name:** "Server", or something friendlier ("Park server", "Big room")?
7. **Measure first?** Before building, Claude can measure the real time from the Miyoos to Cloudflare (the 40 ms above), so we know how much there is to gain.

## Real measurement (2026-12-12, from Adam's Mac on the home internet, wired)

- **To Cloudflare's relay (the Far away path): 3.7 ms there and back** (UDP, 200 tries, none lost, 95% under 4.2 ms). The
  nearest Cloudflare site is Indianapolis. The 40 ms guessed above is ten times too much: the internet part of Far away
  is almost free for people near here.
- **To rented servers:** Hetzner Ashburn (Virginia) 26 ms, Vultr New Jersey 25 ms, Hetzner Oregon 64 ms. A server
  adds about 25 ms there and back compared with Cloudflare, unless it is in Chicago (Fly.io's "ord" region is the
  closest offered).
- **Not measured yet: the Miyoos' own Wi-Fi.** Both Miyoos were off. Their 8188fu chip and a phone hotspot are now the
  most likely cause of the lag, which is what a server helps with only on the host's side.

## Measured on Miyoo 1 over Adam's iPhone hotspot (2026-12-12, 30 pings each)

| From Miyoo 1 to | average | best | worst |
|---|---|---|---|
| the phone (only the Miyoo's Wi-Fi radio) | 9 ms | 3 ms | 64 ms |
| Cloudflare's relay | 80 ms | 46 ms | 208 ms |
| a server in Chicago | 127 ms | 104 ms | 166 ms |

From the home internet (wired Mac): Cloudflare 3.7 ms, Chicago 12 ms.

- On a hotspot the phone network is the slow part, not the Miyoo's radio (9 ms, with a spike now and then).
- The phone network reaches Cloudflare sooner than Chicago (80 vs 127 ms), so for someone on a hotspot a Park server
  room is a bit slower on their own leg. What they win: nobody else's hotspot sits on their path any more, and a host
  on a hotspot no longer slows down everyone.
- Adam's playtests: Nearby was often worse than Far away, even in the same room, because the Miyoo's radio is weak as
  a hotspot; Far away over strong Wi-Fi (URHome) was better.

## Adam's choices (2026-12-12): ACCEPTED

- **Build it.** The family plays from different houses, sometimes many in one house and a few farther away.
- **Where:** Chicago (Fly.io's "ord" region).
- **The server runs the games itself,** so it can give a joiner the game as it is now.
- **Turned on and off with a GitHub button** that Adam or Charly can press (a GitHub Action), only for the holidays.
- **Its name: "Park server".**
- **"Far away" is renamed or explained,** because people don't see that it is a direct connection to the host's
  Miyoo. *(agent's call, Adam can change it)* The Join tabs become: Nearby, Home Wi-Fi, Direct, Park server, each with
  one line under the tab name: Nearby "Miyoos talk to each other, no internet"; Home Wi-Fi "Everyone on the same
  Wi-Fi"; Direct "By code, straight to the host's Miyoo: the host needs good internet"; Park server "By code, through
  our server: best when people are in different places".
