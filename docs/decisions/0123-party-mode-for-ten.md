# 0123: Party Mode holds 10 people

Date: 2026-12-08 · Status: decided by Adam · Replaces the Party Mode limit of 4 in [0118](0118-multiplayer.md) and [0122](0122-multiplayer-games-and-menus.md).

- Party Mode holds up to 10 people (`PARTY_MAX` in `room.h`). It only picks games that fit everyone in the room: 17 games with up to 4 people, 10 with 5 to 8, 7 with 9 or 10. With 10 rounds and 9 or 10 people, some games come back.
- Points stay 5, 3, 2 and 1; everyone from fourth place down gets 1.
- `PARK_VERSION` is now 6. Older builds can't join.
