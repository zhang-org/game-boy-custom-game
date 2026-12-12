# The Park server

Our own server for "Park server" rooms ([decision 0147](../../docs/decisions/0147-server-rooms.md)). It runs on Fly.io in Chicago (`ord`) only over the holidays; a GitHub button turns it on and off. Setting it up: [docs/park-server-setup.md](../../docs/park-server-setup.md).

It does the host's job for each room: it is `../park/net.c` as the host, with `room.c` and every game, without a screen, sound or a person of its own. Each packet from a Miyoo crosses one home connection, not two, and nobody's Wi-Fi is in the middle.

| File | What |
|---|---|
| `server.c` | The program: one UDP port (55446), many rooms (one `Net` each, one per 4-digit code), 60 frames a second |
| `ticket.c`, `ticket.h` | Checks the tickets from the room code service (HMAC-SHA256 with the family key) |
| `run.sh` | Starts it on Fly.io, and tells the room code service every minute that it's on |
| `Dockerfile`, `fly.toml` | The Linux build and the Fly.io settings. No app name in them on purpose: it gives away the address |
| `button.sh` | What the GitHub button (`.github/workflows/park-server.yml`) does: on, off, status, off-for-the-year |
| `test.sh`, `test.ps1`, `test_client.py`, `ticket_tool.c`, `e2e.c` | Tests on this computer (below). `e2e.c` is a whole Miyoo without a screen |

## How a Miyoo gets in

1. The Miyoo asks the room code service: `POST /server/host` (opening) gives a code, a ticket and the server's address; `POST /server/join code=1234` gives a ticket and the address. `POST /server/status` says "on" or "off" (`../relay/worker.js`; `../park/far.sh server-host`, `server-join`, `server-status`).
2. The Miyoo sends the server a TICKET packet, then plays exactly as with a host Miyoo: net.c's HELLO, INPUT and so on, straight to the server's address (no TURN). It sends the TICKET again every 2 seconds, so the server learns a new address if the phone network changes it.
3. The server answers a TICKET with a WELCOME (ok, bad ticket, no such room, full, busy) and from then on treats that address as one of the room's people. Packets from any other address are dropped without an answer: it never sends anything to an address that hasn't shown a ticket, so nobody can use it to send traffic elsewhere.

The packets are described at the top of `server.c`. A ticket is `CODE.EXP.ROLE.RID.SIG`: `ROLE` is `h` for the one who opened the room (only they can start it on the server) or `j`; `RID` is the room's own number, so an old ticket for a code that is reused later doesn't fit; `SIG` is HMAC-SHA256 with the family key. Tickets last 4 hours, like the codes.

Limits: at most `PARK_MAX_ROOMS` rooms (6), 16 addresses a room (net.c still allows 10 seats), a room closes 60 s after the last packet and after 6 hours at the latest.

## Choices made while building (Claude, 2026-12-12; Adam can change them)

- **The server says it's on, not the button.** `run.sh` tells the room code service every minute (`/server/alive`); the service says "on" for 150 s after the last one. So the tab is right even if Fly.io stops the machine by itself. The button's **off** also tells the service at once (`/server/off`) so the tab doesn't wait those 150 s. Both use the family key, like everything else the service does: someone with a copied card could at worst make the tab say "on" while it's off, or "off" while it's on until the server's next minute message (accepted; a server-only key would fix it, at the cost of one more secret). If the service can't look up the `.fly.dev` name for a moment, it uses the last good address for 10 minutes.
- **The button tests the real thing.** After **on** (and on every **status**) it sends the server a packet that can't be a good ticket, at its own IPv4 address, and waits for the "bad ticket" answer. That is the only check of Fly.io's real UDP path; it also says whether the `.fly.dev` name points to that address (if Fly.io gave it a shared one too, UDP would go nowhere). **On** fails if the server doesn't answer. The first time, still try a real room on two Miyoos before anything goes on the gift cards.
- **The button only runs from `main`,** and uses a pinned version of Fly.io's setup action, because its job holds the Fly.io token and the family key.
- **The address is a name.** The Worker secret `PARK_SERVER` is `APPNAME.fly.dev:55446`, and the Worker looks the name up (Cloudflare's DNS). The address can change (next year's **on** gets a new one) without touching the Worker.
- **A fourth button choice, off-for-the-year,** gives the IPv4 address back too, so nothing costs anything until next year.
- **The logs never show people's addresses, the app's name or the server's address** (the repo and its Actions logs are public).
- Built with `-funsigned-char` (like the Miyoo's ARM compiler) and `-ffp-contract=off`. Checked on 2026-12-12: the Miyoo (ARMv7), Linux x86-64 and the Mac computed the same `version()` for version 24 (881047721: the same `Room` and game sizes). Version 25: Linux x86-64 (Docker, read from the WELCOME) and the Mac both say 3529176775; the Miyoo's number isn't checked yet (it shows up as OLD if it differs).

## Tests

`./test.sh` (Mac or Linux, about 10 seconds; nothing online, never the real keys):
- the room code service with node (`../relay/test.mjs`): every old endpoint as before, and the new ones,
- the service's tickets are accepted by the server's C code, and only with the right key,
- the server, built on this computer, with a pretend Miyoo (`test_client.py`): forged, old and wrong tickets are refused, nothing answers without a ticket, a wrong version hears OLD, the WELCOME carries the same version, the room plays the opener's choice (game 2, not 0, so a server that ignored it and fell back to game 0 would fail), the opener and a joiner get the whole room (STATE, in link.c's pieces) in seats 0 and 1 (the server takes none) and then frames (ROWS),
- the server's log: when a room closes it says how it went (arrivals, copies of the whole game sent, games that differed), and never an address,
- **end to end**: three whole Miyoos without a screen (`e2e.c`, which is `../park/core.c` with its test bot, `link.c`, `net.c`, `room.c` and `far.sh`) and the room code service (`../relay/test.mjs --serve`: the real `worker.js` under node, on this computer). One opens a Park server room, two join with its code, the first one in turns to the game cabinet, fills the room with CPUs and starts Ice Hockey, and everyone plays for about half a minute. Every frame all three wrote down must be the same game, nobody's game may differ, and the server's log must say 3 arrivals and nothing differed. Then "The server is off" (the service says off) and "No room has that code",
- the button with a pretend flyctl: what each choice does, and that it never prints the address, the app's name or `PARK_URL`.

`./test.sh docker` also builds the real Linux server with the Dockerfile and tests it in Docker, also end to end: Miyoos built on this computer play on the Linux server, so both must compute every frame the same. On Windows, `.\test.ps1` does the node and Docker parts, but not the end to end run (it needs the Mac/Linux build of the whole Miyoo); the Mac and CI cover that.

## What is left

The park map PR (#188, merged as #194) gave the old host powers to the picker and the boss, and the room starter only runs the connection. On top of that, the server side and the Miyoo side are done (version 25). Only the tests on real Miyoos are left.

1. ~~**A host with no seat of its own.**~~ Done: `net_host_server()` (`net.c`). The server's own seat is -1. All 10 seats are for people and CPUs, the first person in gets seat 0, and seat 0 is a person like any other: they can be removed, go on a break, drop, or have their place freed after a minute of silence. Nothing in the room is the server's. `Room.server` is 1 in these rooms, so every Miyoo knows (the boss may remove seat 0 there; on a Miyoo host never). The server removes whom the boss removes by itself (`Room.kick`), which a Miyoo host's `core.c` does. Nobody can close a Park server room: everyone has Leave, and the server closes it 60 s after the last packet. `SERVER_CHR` is gone. Version 25, because rooms look different now.
2. ~~**The one who opened the room leads the lobby.**~~ Not needed: since 0145 the picker (whoever reaches the game cabinet first) and the boss have the old host powers, and they send them as commands like any guest. The one who opened the room is just the first one in, in seat 0.
3. ~~**Wait longer for late buttons on the server.**~~ Done: a Park server always waits `LATE_MAX` (0.3 s), however many people. In `check.sh lagtest` the person on a phone's hotspot now loses 0.5% of their presses in a server room, not 3.4%.
4. ~~**`net_version()`.**~~ Done. The WELCOME carries it (now 16 bytes, see below).
5. ~~**The Miyoo side** (`link.c`, `core.c`).~~ Done (version 25):
   - `link.c`: `link_server(ip, port, ticket, ...)` sends the TICKET (92 bytes) at once, every half second until the WELCOME (16 bytes) comes, and every 2 s after that; `link_welcome()` gives its status and the server's `net_version()`. No TURN: straight to the server's address.
   - `core.c`: the fourth way to open a room and the fourth Join tab, "Park server", using `far.sh server-status`, `server-host`, `server-join CODE`. Far away is called **Direct** on screen now, and every tab and way has its one line from 0147. When the server is off: "The server is off. It runs over the holidays. Try Direct." A WELCOME with another version says "The Park server has a different Christmas Park version. Ask Adam or Charly.", before it joins (the version is a check number, so it can't say which side is newer; redeploy the server, the button's **on**, before copying new cards). A failed status check says "Couldn't check the Park server" on the tab. Everyone, also the one who opened the room, joins with `net_join`; the opener's ticket carries its game choice (`PARTY`, like a Miyoo host). In the room, everyone has "Leave the room", and "Remove" may list seat 0. Lost in a room, the Miyoo asks for a new ticket every 7 s (they last 4 hours).
   - `server.c` now takes `PARTY` (and endless choices of a game) from the ticket; before, anything but a plain game fell back to Ping Pong. `PARTY | ENDLESS` (no picker offers it) becomes plain `PARTY`: `room.c`'s `choose()` would read past the game list with it.
6. **Tests.** ~~`check.sh lagtest` with the seatless server~~, ~~`check.sh net` with server rooms~~ and ~~a whole Miyoo end to end on this computer~~ are done (see above and below). Left: on the Miyoos (`../PLAYTEST.md`, "New in version 25"), Miyoo 1 on a phone's hotspot, Miyoo 2 on home Wi-Fi, a long run, and the server's log.
7. ~~**Logging copies.**~~ Done. When a room closes the log says, for example, `[1234] closed: empty after 42 minutes: 5 arrivals, 9 copies of the whole game sent, games that differed: 0`. **"games that differed" should always be 0**: more means the server and a Miyoo computed a frame differently (send Claude the log). Copies are about one per arrival, plus one every 2 s to someone who is silent, so someone who was gone for a while adds some.
8. ~~`make_assets.py` and Homebrew.~~ Done: it finds libxmp in `/usr` or `/usr/local` when there is no Homebrew, and the Dockerfile's pretend `brew` is gone.

### What the server-side tests cover (`../park/check.sh net`, version 25)

Park server rooms (device 0 is the server, the people are devices 1 and up): 3 people get seats 0 to 2 and none goes to the server; seat 0 picks and plays; Play again; a 3 second drop and a minute away from a new address come back to the same seat; seat 0 drops like anyone and the room waits for them; the server's own line drops (everyone waits, no CPUs); the boss removes someone and the server takes them out; a guest boss removes the person in seat 0, who comes back to the park map; seat 0 on a break (a CPU plays for them); everyone leaves and who comes next gets seat 0; seat 0 silent for a minute is freed and joins again; Ping Pong 1 against 1 with 2 people; 10 people and an 11th told the room is full. Every 4th "chaos" round is on a Park server (with `ROUNDS=400`, 100 of them), and four simulated Wi-Fi runs (3, 10 and 4 people, and a hotspot). In all of them every Miyoo's game is the same as the server's, frame by frame.

`../park/check.sh lagtest` measures the server case with the seatless server too, also Ping Pong with 2 people. (Since 0148 the room starter faced down at first, so the lagtest never started a game and printed an empty table; the one who starts now turns to the cabinet first.) With the seatless server and `LATE_MAX`, measured on 2026-12-12:

| Server room | Who | Button delay | Frames replayed, usually (95% at most) | Presses lost |
|---|---|---|---|---|
| Ice Hockey, 4 people, everyone good | everyone | 67 ms | 2.6 (4) | 0% |
| Ice Hockey, 4 people, one on a hotspot | the other three | 100 ms | 6.3 (8) | 0% |
| | that one | 100 ms | 12.3 (15) | 0.5% (was 3.4%) |
| Ice Hockey, 8 people, everyone good | everyone | 67 ms | 3.9 (5) | 0% |
| Ping Pong, 2 people, everyone good | both | 65 ms | 2.5 (4) | 0% |
| Ping Pong, 2 people, one on a hotspot | the other one | 100 ms | 5.8 (8) | 0% |
| | that one | 100 ms | 12.5 (16) | 0% |

For comparison, Ping Pong with 2 people Far away (Direct): everyone good 100 ms and 5.6 frames; the host on a hotspot, the other one replays 16.1 frames.
