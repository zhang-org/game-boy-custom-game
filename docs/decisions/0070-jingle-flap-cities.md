# 0070: Jingle Flap: West Lafayette last, all the skylines redrawn

Adam, 2026-12-06: improve the backgrounds, and add West Lafayette, centred on the campus, as the last city of the cycle. The idea of the tour is that it shows where everyone in the family lives.

**Order.** 7 cities. St. Louis first, the middle five (Gainesville, Seattle, Bay Area, Moorestown, Madison) shuffled every lap, West Lafayette always seventh, then round again. Still a new city every 10 gaps, so West Lafayette comes at 60 gaps. Speed, scoring, gaps and hitboxes are unchanged.

**West Lafayette.** The bell tower (brick shaft, stone clock stage, lit open belfry, pointed dark red roof), the fountain with its tall stone fins, the hall with the stone porch, the old hall with the turret and mansard roof, the gateway arch, the power plant's stack and the water tower. Old gold and black: banners on the lamp posts, gold lights on the tower, the gate and the bare trees. On screen it's "West Lafayette". No school name, logo, mascot or lettering anywhere (the repo is public): say "the campus". The stack is hazy blue, not brick, so nobody takes it for a chimney to dodge.

**All skylines** are drawn in three layers with no gaps of sky: far (hazy hills, woods or towers close to the sky's blue), mid (dark, varied buildings), front (the landmarks with a thin dark contour, lit trees, strings of lights, snow). Everything stays darker and calmer than the chimneys, clouds and reindeer. New sights: the courthouse framed by the Arch, a riverboat and the Eads Bridge; the old theatre; the pier's wheel and a ferry; downtown San Francisco and the painted houses; the town hall; a dairy farm.

**Technical** (`gba/tools/art/make_flappy_cities.py`):
- The main landmark is centred on x = 86 and 342, with another sight after each. `CITY_ENTER_X` is now -266 (was -166), so it's on screen as soon as a city fades in.
- A city uses 4 BG palettes (`bpp_4_manual`). The script sorts the tiles into palettes itself: `bpp_4_auto` made 9-11 and crashed the game. The limit is 480 different tiles per city (checked by the script; now 299-407).
- At the darkest moment of the fade the skyline shows the rooftops' tiles for one invisible frame, so two cities are never in video memory together. Peak 704 of 2048 BG tiles (was 576).
- `SBT_FLAP_CITY=<0-6>` starts every round in that city. The dev ROM logs `EV flap city <name>` at each change.
