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
| `test.sh`, `test.ps1`, `test_client.py`, `ticket_tool.c` | Tests on this computer (below) |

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
- Built with `-funsigned-char` (like the Miyoo's ARM compiler) and `-ffp-contract=off`. Checked on 2026-12-12: the Miyoo (ARMv7), Linux x86-64 and the Mac compute the same `version()` (881047721: the same `Room` and game sizes).

## Tests

`./test.sh` (Mac or Linux, about 10 seconds; nothing online, never the real keys):
- the room code service with node (`../relay/test.mjs`): every old endpoint as before, and the new ones,
- the service's tickets are accepted by the server's C code, and only with the right key,
- the server, built on this computer, with a pretend Miyoo (`test_client.py`): forged, old and wrong tickets are refused, nothing answers without a ticket, a wrong version hears OLD, the opener and a joiner get the whole room (STATE, in link.c's pieces) in the right seats and then frames (ROWS),
- the button with a pretend flyctl: what each choice does, and that it never prints the address, the app's name or `PARK_URL`.

`./test.sh docker` also builds the real Linux server with the Dockerfile and tests it in Docker. On Windows, `.\test.ps1` does the node and Docker parts.

## What is left, after the park map PR (#188) lands

These need changes in files #188 is rewriting (`net.c`, `room.c`, `link.c`, `core.c`), so they wait. Until then the server works at the packet level (tested above), but it is not playable from a Miyoo.

1. **A host with no seat of its own** (`net.c`). Today the host is always seat 0 and a player: the server sits there as character 0 (`SERVER_CHR` in `server.c`), takes a character and a place in the lobby (a 2-person game like Ping Pong is full with one Miyoo), and stands still in games. Wanted: e.g. `net_host_server()`, where seat 0 is never present (no `own_buttons`, no character on frame 0, not counted in `count` in `host_receive`).
2. **The one who opened the room leads the lobby** (`room.c`, `net.c`). Everything the host does in the lobby (focus, start, CPUs, Party Mode settings, teams, Play again, removing someone, holding A to go on) reads seat 0's buttons today. Wanted: a `lead` seat in `Room`, set by the host with a new order (e.g. `ORDER_LEAD | seat`), passed on to the next person when the lead leaves. The server knows who opened it (the `h` ticket's device number) and gives the order once net.c gives them a seat. Removing someone is a net.c order: room.c should note "the lead wants seat N out", and the server calls `net_order(ORDER_REMOVE | N)` after `net_tick`.
3. **Wait longer for late buttons on the server** (`net.c`). 0147 says: on the server, wait as long as Far away with two people (`LATE_MAX`), whatever the number of people. Today `patient` only counts with one guest. `server.c` already sets `patient = 1`.
4. **`net_version()`** (`net.c`): so the WELCOME can carry the version and a Miyoo can say "update" before HELLO. Optional; OLD already works.
5. **The Miyoo side** (`link.c`, `core.c`):
   - `link.c`: send the TICKET packet (92 bytes: magic `0x54504358`, kind 1, chr, game, pad, the device's number, the ticket text in 80 bytes) before the first HELLO and every 2 s; read the WELCOME (12 bytes, magic `0x57504358`, status 0 ok, 1 bad ticket, 2 no such room, 3 full, 4 busy) for the messages. Talk to the server with `link_host_is(ip, port)` and no TURN, which already works: the server's packets are net.c's own, cut into link.c's pieces.
   - The opener is a *joiner* as far as net.c is concerned (`net_join`); it sends its game choice in the TICKET's `game`.
   - `core.c`: the fourth Join tab "Park server" and the fourth way to open a room, using `far.sh server-status`, `server-host`, `server-join CODE` (already there; `farstatus` says `off` or `none`). The "off" message from 0147: "The server is off. It runs over the holidays. Try Direct." Rename Far away to Direct, with the one-line explanations under each tab (0147).
6. **Tests after that:** `check.sh lagtest` with the server case using the seatless host (today the referee takes a seat, so Ping Pong can't be measured); `check.sh net` with a server room; then on the Miyoos: Miyoo 1 on a phone's hotspot, Miyoo 2 on home Wi-Fi, a long run, and watch the server's log for rooms that keep sending whole copies (a sign the server and the Miyoos compute something differently).
7. **Logging copies:** have the server count the STATE copies it sends per room and print them when the room closes, to spot (6) on the real server.
8. `make_assets.py` asks Homebrew for libxmp; the Dockerfile fakes `brew` on Linux. If #188 or later work touches `make_assets.py`, it could look for libxmp in `/usr` by itself, and the fake can go.
