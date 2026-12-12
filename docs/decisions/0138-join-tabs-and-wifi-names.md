# 0138: Join has Nearby, Home Wi-Fi and Far away tabs; screens show the Wi-Fi's name (Adam, 2026-12-11)

Joining over home Wi-Fi didn't work, and after a Far away game a Nearby search found nothing. Join had one list for Nearby and home Wi-Fi rooms and searched the way of the last game played. Since 0136 a Nearby search leaves the normal Wi-Fi (the Miyoo's Wi-Fi chip, 8188fu, refuses to scan while it is busy on a Wi-Fi), so after a Far away or home Wi-Fi game it searched the wrong way.

- **Join has three tabs**, L/R (or left/right on the room list): **Nearby** (always first when you press Join, searching at once), **Home Wi-Fi** (gets on the normal Wi-Fi and lists the rooms there), **Far away** (the code screen). "Enter a code" is no longer a card in the list. B goes back to the menu.
- **The Wi-Fi's name shows** (long names shortened with "...", letters the font lacks become ? and a curly ' becomes '):
  - the Home Wi-Fi tab: "Looking on Wi-Fi: NAME";
  - the Far away code screen: "On Wi-Fi: NAME";
  - the lobby of a Home Wi-Fi or Far away room, on every Miyoo (its own Wi-Fi), right of "3 of 10".
- **Blocked Wi-Fi hint:** when the Home Wi-Fi tab finds nothing for 10 seconds: "No rooms? Both need this Wi-Fi. Some Wi-Fi blocks it: try Nearby" (school, hotel and campus Wi-Fi often keep devices apart).
- **A host's channel scan is limited to 8 seconds** like the search's: the chip can hang in a scan and the room never opened.
- **Switching tabs is quick** (Adam found it shaky): a Nearby search only disconnects the normal Wi-Fi (`wpa_cli disconnect`) instead of stopping it, and Home Wi-Fi or Far away reconnects (`wpa_cli reconnect`). Back on Wi-Fi in about 2 seconds instead of 6-9 (measured on Miyoo 1). After a Nearby game (hosting or joining) it still restarts the normal Wi-Fi.
- **Far away waits for Wi-Fi:** the numbers can be entered while it connects, but A only joins once it's on Wi-Fi ("Wait for Wi-Fi" in the hint).
- **Pressing quickly through the tabs is safe:** the screen changes at once, but the Wi-Fi only changes after half a second on a tab, so it moves once when you stop. A new Wi-Fi command also stops any scan the cancelled one left running (a leftover scan blocks the next one).
- **Why Nearby leaves the Wi-Fi at all:** the Miyoo has one Wi-Fi radio, on one network at a time. A Nearby room is the host's own little network, on its own channel; finding it means listening on every channel, which this chip refuses while it is connected and busy, and joining it means leaving the normal Wi-Fi anyway.

## Later the same day: the Wi-Fi's small cases, tested on both Miyoos

Adam's playtest: Miyoo 1 was slow back on Wi-Fi after a Nearby try that timed out, and it showed "URHome" yet said "Wait for Wi-Fi". Fixed in `wifi.sh` and the core:

- **"On Wi-Fi" means really on it:** connected, with an address, and wpa_supplicant finished (COMPLETED). The name only shows then, and it is read the moment the Wi-Fi is ready, so it never lags behind.
- **Only the newest Wi-Fi command writes what the screens show:** a replaced one could leave the name behind without the status (the "URHome" with "Wait for Wi-Fi").
- **Reconnect only when it is disconnected:** asking again while it is still connecting starts it over (31 s once).
- **No address yet:** it asks for one every 3 s (udhcpc waits ~20 s by itself), and waits up to 45 s.
- **A closed Nearby room:** joining gives up after 12 s ("Couldn't join that room. It may be closed, or stand closer.") and the room is hidden for a minute (the chip lists closed rooms for a while).
- **After every Nearby game, try or search,** the normal Wi-Fi starts coming back at once.
- **The Home Wi-Fi tab** says "Getting on Wi-Fi... Then it looks for rooms" until it is on it, instead of "Looking for rooms".

`multiplayer/park/device/` has the tools: `drive.sh` opens Christmas Park on a Miyoo the way the GBA game does, with a key script and a timer that closes it (a Nearby room takes it off the normal Wi-Fi, where nothing can reach it), and pulls the pictures it saved of every screen; `scenario.sh` does that on both and measures how long each takes back on Wi-Fi; `deploy.sh` now copies one Miyoo after the other, compressed, and only a complete copy replaces the old one. The pictures and key scripts only work with `PARK_TEST`, which nothing on a gift card sets.

Tested on both Miyoos on UR Home (times on the Miyoos):

| Case | Result |
|---|---|
| Nearby: host, join, play a game, close both | found 5 s after the room opened; both back on the normal Wi-Fi 1-5 s after closing |
| Join a room closed 15 s before | gives up after 14 s with the message; the Wi-Fi is back |
| Fail a Nearby join, then Far away, then Home Wi-Fi | Far away ready 8 s after the tab opened (was 30 s and more); Home Wi-Fi 3 s |
| Press quickly through the tabs (10 presses), then slowly | one Wi-Fi command after the quick ones, one per slow one |
| Open and cancel a Nearby room 5 times, then open it | one start and one stop each; the last room opened in 5 s and was joined |
| Home Wi-Fi on UR Home (a big network) | found in 7 s, joined, the lobby says "URHome"; the host closing it shows "The host closed the room." |
| Far away by code, then both to Nearby | joined 10 s after the code; from Far away to Nearby both ways, found in about 6 s |
| Closed while searching or in the middle of joining | back on the normal Wi-Fi 3-4 s later |
| Leave in the middle of a game, join again | the room found again in 4 s, back in its lobby 22 s after leaving |

Not tested here: a phone's hotspot, a Wi-Fi that keeps devices apart, Far away without internet.
