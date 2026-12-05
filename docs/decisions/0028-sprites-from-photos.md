# 0028: The family sprites redrawn from family photos (Adam's hair, Charly unchanged)

Date: 2026-12-05 · Status: accepted (Adam, stage 4 plan, "4. Sprites from photos") · Replaces the per-person looks in `CHARACTERS` of `make_characters.py` from earlier stages (the sheet layout, frame order and palette layouts are unchanged).

## What changed

Each person's face, hair, skin tone, glasses and build were redrawn to look like them, from family photos. There were few winter photos, so everyone got a best-guess winter outfit that suits them. The photos themselves are not in the repo, the game, or anywhere public.

| Person | Look now |
|---|---|
| Adam | **Only the hair changed** ("the outfit is fine"): thick black hair with volume on top and a clear middle part (a notch at the crown and a parting line down to the forehead), the fringe swept back to each side so it doesn't hang over the face, short sides over the tops of the ears. Same blue windbreaker, gold badge, white sneakers. |
| Charly | **Not changed at all** ("Charly's sprite is perfect"). His sheets are byte-identical. |
| Billy | A fisherman: thick, wavy black hair to the chin with lots of volume, a fringe down to the glasses (parted a little) and the ends flicking out at the jaw, **no hat**; thin silver glasses; a khaki fishing vest with pocket flaps over a red check flannel shirt (the sleeves are the shirt's), olive waders and tall dark-green rubber boots. |
| Bo | Neat short black hair swept to one side, ears showing; rust-red quilted puffer with charcoal shoulders, black trousers, grey sneakers. (Was a blonde bowl cut.) |
| Cherry | Straight dark brown hair just past the shoulders, parted near the middle, with wispy curtain bangs either side of the forehead framing the face and the ends flicking out a little; thin gold glasses; black wool coat, red scarf, grey trousers, dark shoes. (No more bow.) |
| Lillian | Very long straight black hair with a middle part and no fringe, no glasses; cream fleece zipped up with a stand-up collar, taupe trousers. |
| Cheng | Short black hair with a full fringe under his red Santa hat (back by request); a black-and-white Christmas jumper (black, with a white zigzag band, snowflake dots, ribbed white hem and cuffs), light grey joggers, white sneakers. |
| Ella | Straight black hair worn **down** past the shoulders (middle part, no fringe, cut straight across; clearly shorter than Lillian's), thin rose-gold glasses; a green Christmas jumper with the same white zigzag band and snowflakes, taupe riding breeches, tall black riding boots. (No more earmuffs or ponytail.) |
| Aiden | A boy, a pixel shorter: black hair buzzed short; a clearly dark navy jacket with a lighter navy stand-up collar, grey joggers, grey sneakers. |
| Alyssa | A girl, a pixel shorter: long black hair with a fringe; black jacket, pink scarf, cream trousers, pink sneakers. |

## Round 5 tweaks (Adam's playtest of Preview 4)

Adam asked for: Billy more like a fisherman; Adam's hair shorter, off his face, with the middle part showing; Cheng's Santa hat back and a black-and-white Christmas sweater; Ella in a green Christmas sweater; Aiden in a dark navy jacket. The table above is the result. Calls made without asking:

- **Billy's shirt uses the red accent** (his round 5 cap shared it; the cap is gone in round 6).
- **One jumper design for both** Cheng and Ella (white pattern), so the two read as a matching family Christmas look; only the body colour differs. Red-on-green was tried for Ella and looked like dots at this size.
- **Adam's hair stays inside x3..12 below row 10**, so his cheer pose's raised arms show in full, and his mini hair now starts on row 1 inside x3..12, so his knocked-out mini lies on the same row as everyone else and keeps its outline at the frame edge.
- **Minis keep the fixed palette layout.** A jumper's neckline and Billy's vest shoulders are the 14-15 "collar" pair, so Snowball team colours still work; the jumper check is drawn in white (Cheng, Ella) using the existing white index.

## Round 6 tweaks (Adam's playtest of the sprites ROM)

Adam kept Adam, Charly, Bo, Lillian, Cheng, Aiden, Alyssa and Billy's fisherman outfit as they were, and asked for:

- **Billy:** the hat looked odd, and the hair was too straight and too long. He wears no hat in his photos, so the watch cap is gone; the hair is now chin length (it ended two rows lower before), with more volume, wavy edges and the ends flicking out.
- **Cherry:** the hair didn't match her photos. It's now straight, dark brown and just past the shoulders, parted near the middle, with wispy curtain bangs. Before, it was a helmet-like bob with a heavy side-swept fringe.
- **Ella:** a bit longer, straight and worn down. The ponytail is gone, and the hair now falls past the shoulders. It ends three rows above Lillian's and is narrower at the bottom, cut straight across.
- **Glasses (Ella, Cherry, and Billy, who uses the same `frames:` code):** the old 4-pixel boxes sat off-centre on the eyes, with a doubled bar in the middle. Every frame now draws a small round lens centred on each eye: rims above and below, an edge on each side, and skin showing either side of the eye. The two lenses meet at the bridge. From the side it is the same lens around the eye, plus an arm back to the ear that is drawn only over skin, never over hair. On the 16x16 minis, each eye has a little ring around it: one pixel above, one below and one on each side. Cherry's and Ella's rings use the extra colour (13), which nothing else on their minis uses. On those two the extra colour is now their frame colour, so their dizzy stars match it. Billy's extra colour is his shirt, so his rings use the hair light (8), which is close to his grey frames. The palette layout is unchanged.

## Where it shows

- **16x32 map sprites** (`graphics/characters/chr_<name>.bmp`, all 12 frames: walk in 3 directions, sit, side sit, cheer). These are also the character select, the riders, the sled, and every NPC on the map.
- **16x16 Snowball minis** (`chr_<name>_mini.bmp`, all 18 frames), the same look.
- **Ping Pong spectators** (`graphics/crowd/`), regenerated with `make_crowd.py`. They share two 15-colour palettes, so Charly's spectator copy got slightly different nearest colours (his real sprite is unchanged).
- The ending and the title draw no family art of their own, so they needed nothing.

## How (for whoever edits a look next)

- Edit the person's line in `CHARACTERS` in `gba/tools/art/make_characters.py`, then run `make_characters.py`, `make_characters_mini.py` and `make_crowd.py`. `character_sheet.py OUT.png` makes a before/after sheet.
- New hair styles: `shaggy` (Billy), `neat`, `curtain` (Cherry), `longpart`, `buzz`, `straight` (Ella: worn down, shorter than `longpart`), plus a new `parted` for Adam. Round 6 removed `bob` and `sleek` (nobody used them any more). Big ones in `HAIR_MASKS`, minis in `HAIR` in the mini script.
- Round 5 extras: `vest` (a sleeveless fishing vest in the coat colour over a check shirt in the accent colour; the sleeves show the shirt), `sweater:#rrggbb` (a Christmas jumper in the coat colour with its pattern in that colour; a white pattern uses the minis' white index, any other the extra index).
- New extras: `frames:#rrggbb` (thin metal glasses: a round lens centred on each eye; on the minis a ring round each eye in the extra colour, or the hair light when the extra colour is taken), `boots:#rrggbb`, `tall_boots` (riding boots), `collar:#rrggbb` (a windbreaker's collar colour), `puffer` (with `windbreaker`: quilting and accent-coloured shoulders) and `kid` (head and coat a pixel lower, so the child stands a pixel shorter; the minis are all the same height).
- Budgets are unchanged: every big sheet stays at 15 colours or fewer (the script checks), and every mini keeps the fixed 15-role palette layout, so Snowball's team colours still swap indices 14-15 (the scarf, or the collar for people in a windbreaker or open jacket).
- No game code changed.
