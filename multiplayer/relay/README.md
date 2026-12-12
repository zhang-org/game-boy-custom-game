# Room codes for Direct (far away) games and Park server rooms

A small Cloudflare Worker (`worker.js`). It gives a host a 4-digit code and a short-lived password for Cloudflare's TURN relay, and tells joiners where the host is. The game itself doesn't go through it. Why: [decision 0120](../../docs/decisions/0120-multiplayer-other-networks.md).

It runs in Adam's Cloudflare account. `./deploy.sh` puts a new version online; its first lines explain the two key files it needs. Git ignores both. **Never commit them, or the service's address.**

`../park/build.sh` copies `family.secret` into the card folder. Without it everything builds, but Direct and Park server rooms don't work. Pass it on privately, never through GitHub.

## Park server rooms (decision 0147)

The same Worker also hands out rooms on our own Park server (`../server`, on Fly.io in Chicago), which runs the games itself. `POST /server/host` gives a code, a ticket and the server's address; `/server/join` gives a joiner a ticket for that code; `/server/status` says whether the server is on. The server tells the Worker every minute that it is on (`/server/alive`), and the GitHub button says "off" at once (`/server/off`). Tickets are signed with the family key, and the server only lets in people with one. The comments at the top of `worker.js` have the details.

The server's address is the Worker secret `PARK_SERVER`, written like `your-app-name.fly.dev:55446`. Put that line (`PARK_SERVER=...`) in `server.secret` here (git ignores it) and run `./deploy.sh`, or set it by hand; [docs/park-server-setup.md](../../docs/park-server-setup.md) explains every step for a Mac and for Windows. Without it, the Park server tab just says the server is off; Far away (Direct) rooms work as before.

`node test.mjs` tests the Worker on this computer (no Cloudflare account, nothing online). `node test.mjs --serve KEY PORT SERVER` runs it on this computer for `../server/test.sh`'s end-to-end test (a test key only, never the real one).
