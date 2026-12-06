# 0078: The order on "Who's playing?"

Date: 2026-12-06 · Status: accepted (Adam)

| Row | Left to right |
|---|---|
| Top | Charly, Adam, Cherry, Billy, Lillian |
| Bottom | Bo, Cheng, Ella, Aiden, Alyssa |

- Only this screen changes (from the title and from Start > Change character): `boxes` in `character_select_scene()` (`gba/src/scenes.cpp`) says who is in which box. The frame starts on whoever played last.
- The `sb::chr` ids stay as they are. Saves, records, hats, presents and sprites use them: never renumber them.
