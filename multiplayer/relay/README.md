# Room codes for far away games

A small Cloudflare Worker (`worker.js`). It gives a host a 4-letter code and a short-lived password for Cloudflare's TURN relay, and tells joiners where the host is. The game itself doesn't go through it. Why: [decision 0120](../../docs/decisions/0120-multiplayer-other-networks.md).

It runs in Adam's Cloudflare account. `./deploy.sh` puts a new version online; its first lines explain the two key files it needs. Git ignores both. **Never commit them, or the service's address.**

`../park/build.sh` copies `family.secret` into the card folder. Without it everything builds, but far away rooms don't work. Pass it on privately, never through GitHub.
