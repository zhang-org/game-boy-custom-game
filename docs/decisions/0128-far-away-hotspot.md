# 0128: Far away over a phone's hotspot

Date: 2026-12-08 · Status: decided by Adam (details by Claude) · Adds to [0125](0125-endless-tabs-connection.md) and [0127](0127-waiting-pausing-records.md).

- **Far away with two people, the host waits 0.3 s for late buttons,** not 0.15 s. A hotspot often freezes for a moment, and a lost press is worse than a small jump. Simulated, with a 0.25 s freeze every 6 seconds: the joiner lost 2.3% of A presses before, none now.
- **A host whose internet address changes gets a new relay address, and the same code leads there.** Cloudflare doesn't answer an address it doesn't know, so the host compares its own address. If nothing answers, it starts over with a new socket. Alone in a room it checks every 15 seconds, so the phone network doesn't forget it.
- **A joiner who lost the host uses the code again** after about 4 seconds of silence, then every 7 (was 17, then every 40).
- **`PARK_VERSION` stays 11:** rules and packets are the same, so this plays with v2.0.0. The first two points only need the host to be updated.
