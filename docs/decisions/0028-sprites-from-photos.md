# 0028: The family sprites redrawn from family photos (Adam's hair, Charly unchanged)

Date: 2026-12-05 · Status: accepted (Adam, stage 4 plan, "4. Sprites from photos") · Replaces the per-person looks in `CHARACTERS` of `make_characters.py` from earlier stages (the sheet layout, frame order and palette layouts are unchanged).

## What changed

Each person's face, hair, skin tone, glasses and build were redrawn to look like them, from family photos. There were few winter photos, so everyone got a best-guess winter outfit that suits them. The photos themselves are not in the repo, the game, or anywhere public.

| Person | Look now |
|---|---|
| Adam | **Only the hair changed** ("the outfit is fine"): thick black hair with volume on top and a clear middle part (a notch at the crown and a parting line down to the forehead), the fringe swept back to each side so it doesn't hang over the face, short sides over the tops of the ears. Same blue windbreaker, gold badge, white sneakers. |
| Charly | **Not changed at all** ("Charly's sprite is perfect"). His sheets are byte-identical. |
| Billy | A fisherman: shaggy black hair down to the shoulders under a red knit watch cap (ribbed cuff), thin silver glasses; a khaki fishing vest with pocket flaps over a red check flannel shirt (the sleeves are the shirt's), olive waders and tall dark-green rubber boots. |
| Bo | Neat short black hair swept to one side, ears showing; rust-red quilted puffer with charcoal shoulders, black trousers, grey sneakers. (Was a blonde bowl cut.) |
| Cherry | Dark brown shoulder-length bob with a side part, thin gold glasses; black wool coat, red scarf, grey trousers, dark shoes. (No more bow.) |
| Lillian | Very long straight black hair with a middle part and no fringe, no glasses; cream fleece zipped up with a stand-up collar, taupe trousers. |
| Cheng | Short black hair with a full fringe under his red Santa hat (back by request); a black-and-white Christmas jumper (black, with a white zigzag band, snowflake dots, ribbed white hem and cuffs), light grey joggers, white sneakers. |
| Ella | Black hair pulled back with a middle part into a ponytail (red hair tie), thin rose-gold glasses; a green Christmas jumper with the same white zigzag band and snowflakes, taupe riding breeches, tall black riding boots. (No more earmuffs.) |
| Aiden | A boy, a pixel shorter: black hair buzzed short; a clearly dark navy jacket with a lighter navy stand-up collar, grey joggers, grey sneakers. |
| Alyssa | A girl, a pixel shorter: long black hair with a fringe; black jacket, pink scarf, cream trousers, pink sneakers. |

## Round 5 tweaks (Adam's playtest of Preview 4)

Adam asked for: Billy more like a fisherman; Adam's hair shorter, off his face, with the middle part showing; Cheng's Santa hat back and a black-and-white Christmas sweater; Ella in a green Christmas sweater; Aiden in a dark navy jacket. The table above is the result. Calls made without asking:

- **Billy's cap and shirt share the red accent** (one colour pair for both), so his sheet stays at 13 colours; his mini's shirt and cap are the same red too.
- **One jumper design for both** Cheng and Ella (white pattern), so the two read as a matching family Christmas look; only the body colour differs. Red-on-green was tried for Ella and looked like dots at this size.
- **Adam's hair stays inside x3..12 below row 10**, so his cheer pose's raised arms show in full, and his mini hair now starts on row 1 inside x3..12, so his knocked-out mini lies on the same row as everyone else and keeps its outline at the frame edge.
- **Minis keep the fixed palette layout.** A jumper's neckline and Billy's vest shoulders are the 14-15 "collar" pair, so Snowball team colours still work; the jumper check is drawn in white (Cheng, Ella) using the existing white index.

## Where it shows

- **16x32 map sprites** (`graphics/characters/chr_<name>.bmp`, all 12 frames: walk in 3 directions, sit, side sit, cheer). These are also the character select, the riders, the sled, and every NPC on the map.
- **16x16 Snowball minis** (`chr_<name>_mini.bmp`, all 18 frames), the same look.
- **Ping Pong spectators** (`graphics/crowd/`), regenerated with `make_crowd.py`. They share two 15-colour palettes, so Charly's spectator copy got slightly different nearest colours (his real sprite is unchanged).
- The ending and the title draw no family art of their own, so they needed nothing.

## How (for whoever edits a look next)

- Edit the person's line in `CHARACTERS` in `gba/tools/art/make_characters.py`, then run `make_characters.py`, `make_characters_mini.py` and `make_crowd.py`. `character_sheet.py OUT.png` makes a before/after sheet.
- New hair styles: `shaggy`, `neat`, `bob`, `longpart`, `buzz`, `sleek` (pulled back with a ponytail), plus a new `parted` for Adam. Big ones in `HAIR_MASKS`, minis in `HAIR` in the mini script.
- Round 5 extras: `vest` (a sleeveless fishing vest in the coat colour over a check shirt in the accent colour; the sleeves show the shirt), `watchcap` (a hat: a knit fisherman's cap in the accent colour) and `sweater:#rrggbb` (a Christmas jumper in the coat colour with its pattern in that colour; a white pattern uses the minis' white index, any other the extra index).
- New extras: `frames:#rrggbb` (thin metal glasses, the eye shows through; minis draw them as thin dark frames), `boots:#rrggbb`, `tall_boots` (riding boots), `collar:#rrggbb` (a windbreaker's collar colour), `puffer` (with `windbreaker`: quilting and accent-coloured shoulders) and `kid` (head and coat a pixel lower, so the child stands a pixel shorter; the minis are all the same height).
- Budgets are unchanged: every big sheet stays at 15 colours or fewer (the script checks), and every mini keeps the fixed 15-role palette layout, so Snowball's team colours still swap indices 14-15 (the scarf, or the collar for people in a windbreaker or open jacket).
- No game code changed.
