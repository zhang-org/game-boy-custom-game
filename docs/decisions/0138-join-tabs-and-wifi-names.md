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
