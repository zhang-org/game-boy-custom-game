# 0057: Town map round 9: Christmas on every house, driveways and front walks, a shorter Rec Hall, the Peng door centred

Date: 2026-12-06 · Status: accepted (Adam's v0.6 playtest) · **Replaces:** the Rec Hall's depth in [0031](0031-town-map-polish-5.md) (5 cells deep, rows 10-14), the paddle sign's proportions in [0039](0039-living-town.md), the Peng door "over the line between two cells, both count" in [0047](0047-town-map-round-8.md), and the two lamps by the Qiu house's door. Everything else in those decisions still applies.

## The rules
- **Every family house has Christmas decorations, each its own** (`gba/tools/art/make_world.py`): Chen: coloured bulbs along the garage trim and wreaths on the gable windows. Zhang: white icicle lights on both eaves. Peng: coloured bulbs under the eave and a garland with a bow on the porch, wound round its columns. Wang: wreaths on both dormers and an electric candle in every downstairs window. Qiu: a garland with red bows over the garage door (its long part already had lights). The Rec Hall keeps its eave lights. The patterns repeat every 8 or 16 px from the map's left edge, so they cost few tiles.
- **Driveways and front walks:** every garage (Chen, Zhang, Qiu, Peng) has a grey concrete driveway down to the road (`DRIVEWAYS`), and every house door has a stone walk from the lane to the door (`WALKS` for Chen, Zhang and Qiu; the Wang and Peng doors already had a path in `ROADS`). Walks are dead ends at a door, so the 2-cell path rule doesn't apply to them.
- **No lamps by the Qiu house's door.** Lamps now stand only at the plaza's north entrance, the Rec Hall's door and the Stable's door.
- **The Rec Hall is 3 cells deep (rows 12-14)** and its gable is 10 px lower, so it looks like a hall, not a church. The door and doormat stay at (21, 15). The roof-sign paddles have short, real-paddle handles (about half the blade's length).
- **The Peng house is drawn 8 px left of its cells** (`PENG_SHIFT`), so its door is over the middle of cell 26 like every other door, and its front door is one cell, (26, 14). Its path is 1 cell wide under the door (26, 15-16), and the east road runs on to the Peng driveway. The cells at column 24, rows 12-14, are blocked (the wall reaches into them). Cheng's jog loop (19-23, 9-18) is unchanged and runs up column 23, clear of the wall.
- The hidden present that was at (24, 12) is at (24, 11) now (that cell is wall). Saves keep presents by index, so a found one stays found.

## Budget
The map is still 22 of the 22 background blocks it may use (ground ~316 tiles, top layer ~380), the same block count as before. Any more map art needs tiles taken away first.
