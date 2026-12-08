# 0120: Multiplayer on home Wi-Fi and from different houses

Date: 2026-12-08 · Status: proposed (Claude, built overnight; Adam's own choices are marked) · Adds to [0119](0119-multiplayer-connection.md).

- **The host chooses how the others join (Adam):** Nearby (the Miyoos link directly), Home Wi-Fi (same router), or Far away (over the internet). Join shows nearby and home Wi-Fi rooms in one list, plus "enter a code" for far away.
- **Far away uses a 4-letter code.** The letters are consonants only, so a code never spells a word.
- **Far away goes through Cloudflare (Adam),** on the free plan of Adam's account: one TURN relay key, and one small service that hands out codes (`multiplayer/relay`). Only the host uses the relay. Nearby and home Wi-Fi need neither.
- **The repo is public, so the keys and the service's address are never in git.** Cards get a family key, not the Cloudflare key. Someone who copies a card could open rooms on the relay; a new family key stops that, and every card then needs the new one.
- **If Cloudflare ever stops this,** far away rooms don't open. Everything else keeps working.
