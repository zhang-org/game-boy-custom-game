# 0018: How-to wording, the King of the Pond save slot, and NPC stand-ins

Date: 2026-12-05 · Status: accepted (Adam, stage 3 refining questions) · Claims record slot 33 of [0017](0017-record-slots.md); the rest of 0017 still applies

This is the stage 3 **foundation** decision. Every stage 3 team branched from `adam/stage3-foundation`, which adds the two APIs below. Three parts:

1. How-to wording (every game's picture pages).
2. Record slot 33: the King of the Pond bait and catch count.
3. The NPC stand-in table: who fills each person's place on the town map.

## 1. How-to wording

Adam, 2026-12-05: *"Jingle Flap and Ping Pong, their instructions and wording are perfect, only adjust for the other games!"*

So **Jingle Flap (`flappy.cpp`) and Ping Pong (`pingpong.cpp`) are the model**, and they stay exactly as they are. So does the shared ornament card (`sb_controls.cpp`), since both of them show it. Every other game (Ice Fishing, Show Jumping, the new jumper, Snowball Fight, Sled Dash) trims its pages to match them.

### The rule: as few words as possible, every control still clear

| Part | Rule | From the model pages |
|---|---|---|
| Page header (`controls_page::title`) | 1-2 words: the topic | "Fly", "Serve", "Move", "Smash", "Pause". "Pause and win" is the most. |
| Control row (`controls_label`) | The button, then 1-2 words for what it does. Never a sentence. An optional follow-on row (key 0) of 2-3 words says *how*. | `A  Flap`. `A  Topspin` / `fast and flat`. `B  Backspin` / `slow and curvy`. `+  Aim`. `Start  Pause` / `How to play`. |
| Body (the blue tip) | About 8 words, at most 2 short lines. One rule of the game, not a list. No more than 12 words (Jingle Flap's longest). | "Don't touch the chimneys, the icy clouds or the rooftops!" "Your character automatically returns the ball." "First to 5 points, win by 2." |
| Pages | 2-5. The last page holds Start / Pause plus one rule of the mode. | Jingle Flap 2, Ping Pong 4 |
| Goals | Never in your pages: the ornament card shows them from `GOALS` (`sb_progress.cpp`) by itself. | |

More rules:
- **Hold / tap** goes in the button's red name: `Hold A  higher`, `Tap A  short` (Snowball Fight already does this).
- **No duplicates.** If the control row says it, the tip doesn't say it again.
- **Numbers beat words**: "3 crashes: out", "4 hits break a wall".
- **Mode notes** in the mode menu (`sb::game_mode` third field) stay at 1-4 words: "High score only".
- The layout limits from DEVELOPMENT_NOTES section 12 still apply: a header fits 126 px, at most about 5 label lines and 4 tip lines. Following this rule keeps every page far inside them.

### Before and after (today's pages, 2026-12-05)

These show the style. The teams rewrite their own pages (some of these games change in stage 3, so their final pages will say different things).

**Sled Dash (`sled.cpp`)**

| Page | Before | After |
|---|---|---|
| Steer | `+ Steer` / `You slide a bit:` / `steer early!` · "Ride between the two flags of every gate. Time Trial: a miss adds 2 s." (14 words) | `+ Steer` / `steer early` · "Ride through every gate. A miss: +2 s." |
| Brake | `B Hold: brake` / `and turn sharper` · "Time Trial only. In Endless, B does nothing!" | `Hold B  Brake` / `turn sharper` · "Time Trial only." |
| Jump | `+ Aim for a ramp` / `to fly over` / `the log` · "Trees, rocks, snowmen and logs: crash! You slow right down." | `+ Ramp` / `jump the log` · "Trees, rocks, snowmen: crash!" |
| Endless | `+ Steer` / `B No brake!` · "A new hill every ride, faster and faster. 3 crashes: out! Gates in a row: x2, x3, x4... no limit!" (20 words) | `+ Steer` · "3 crashes: out. Gates in a row: up to x20!" (with stage 3's x20 cap) |

**Snowball Fight (`snowball.cpp`)**

| Page | Before | After |
|---|---|---|
| Walk | `+ Walk` / `Hide behind` / `the snow walls` · "Snowballs stop at walls. A wall breaks after 4 hits!" | `+ Walk` / `hide behind walls` · "4 hits break a wall." |
| Throw | `Tap A short` / `Hold A far, fast` / `+ Turn while` / `you hold A` · "Snowballs fly the way you face. Charge, step round a corner, let go!" (13 words) | With stage 3's controls: `A  Throw` / `Hold B  Charge` / `let go: throw` · "Snowballs fly the way you face." |
| Dodge | `+ Step aside!` / `Arm back means` / `a throw is coming` · "After a hit you blink: you can't be hit, and you can't throw." (13 words) | `+ Dodge` / `arm back: a throw!` · "Blinking: safe, but you can't throw." |
| Royale | `Start Pause` / `How to play` · "You and 5 of the family, 3 lives each. Last one standing wins!" | `Start Pause` / `How to play` · "3 lives each. Last one standing wins!" |

**Ice Fishing (`fishing.cpp`, today's depth version)**

| Page | Before | After |
|---|---|---|
| Way down | `A Drop / stop` / `+ < > Steer` / `_ Sink faster` / `B Reel in` · "Every cast uses 1 bait, and you have 6. Steer through the gaps!" | Header "Down". `A  Drop/stop` / `+  Steer` / `B  Reel in` · "6 bait. Steer through the gaps!" |
| Look out | `Snag: rocks, ice,` / `nets, old line` / `Fish: reel it in!` / `Junk: 0 points` · "A snag or a fish that gets away: that cast brings up nothing." (13 words) | `Snag  lose the cast` / `Fish  reel it in` · "Junk: 0 points." |
| Reel in | `A In the green` / `Miss 3 times:` / `it gets away` · "Deep fish pull harder: a smaller green and a faster marker." | `A  In the green` · "Miss 3: it gets away." |

**Show Jumping (`horse_howto.cpp`, today's speed version)**

| Page | Before | After |
|---|---|---|
| Ride | `+ Speed: hold` / `> faster` / `< slower` · "Slow: a high, short jump. Fast: a long, low one." | `+  Speed` / `< slow  > fast` · "Slow: high jump. Fast: long jump." |
| Jump | `A Take off` · "Tall fences, walls: slow. Oxers, water: fast. Easy only: a pin marks the takeoff." (14 words) | `A  Jump` · "Tall: slow. Wide: fast." (stage 3's auto-run: `A  Jump` / `Hold A  higher`) |
| Faults | `4 Knockdown` / `4 Refusal, run-out` / `4 Foot in water` / `1 Each second over` / `the time allowed` (5 rows) · "Fewest faults wins. No faults: a clear round!" | `4  Knockdown` / `4  Refusal` / `4  Water` · "No faults: a clear round!" |
| Combinations | `5a 5b a double` / `5a 5b 5c a treble` / `1-2 strides apart` · "Set your speed before 5a. A refusal: jump it all again from 5a." | Header "Doubles". `5a 5b  a double` · "A refusal: jump it all again." |

## 2. Record slot 33: King of the Pond (`FISHING_KING`)

Claims slot 33 of [0017](0017-record-slots.md)'s table. Free slots are now **34-39** (`record_slot::FIRST_FREE` = 34). The cartridge memory map ([0007](0007-dev-sram-area.md)) doesn't change.

| Slot | Name in `sb::record_slot` | Bits | What |
|---|---|---|---|
| 33 | `FISHING_KING` | 0 | the player has the King bait (Billy gave it after the fishing Gold) |
| 33 | | 1-8 | times anyone caught the King of the Pond, stopping at 255 |
| 33 | | 9-31 | stay 0 (the dev ROM's progress check flags a stray bit: `CHECK FAIL progress king_record ...`) |

- A bit field like slots 21-23: written with `sb::set_extra_score()`, never `submit_extra`. 0 = no bait, never caught, so **the save version stays `SNOWBRY7`** and older saves need nothing.
- Use the API in `sb_progress.h`, never the slot:
  - `progress::has_king_bait()` / `progress::give_king_bait()`: the map team calls `give_king_bait()` when Billy (or his stand-in) hands it over.
  - `progress::king_caught_count()` / `progress::add_king_caught()`: Ice Fishing calls `add_king_caught()` when the King is landed. The bait is **not** used up, so the King can be caught again. The biggest fish record stays in slot 32 (`FISHING_BIGGEST`).
- **Reset progress** (`sb::save_reset_all()`) clears it with the rest of the save. The dev ROM's `progress::dev_clear()` (Presets > New save etc.) clears it too.
- Dev ROM: `EV king bait` and `EV king caught <n>`. Test switch `-DSB_TEST_KING_BAIT` gives the bait at boot (a new save takes it away), and `progress::dev_set_king_bait()` / `dev_set_king_caught()` for the dev menu.

## 3. NPC stand-ins (`sb_characters.h`)

Every person on the town map fills a **role** (`sb::npc_role`). Each role has a default person and a stand-in.

| Role | Default | Stand-in |
|---|---|---|
| `GUIDE_ADAM` | Adam | none |
| `GUIDE_CHARLY` | Charly | none |
| `IGLOO_FISHER` | Billy | Lillian |
| `CHEN_HOUSE` | Lillian | Alyssa |
| `PENG_HOUSE_A` | Cheng | Bo |
| `PENG_HOUSE_B` | Bo | Cheng |
| `QIU_HOUSE` | Cherry | Aiden |
| `WANG_HOUSE_A` | Aiden | Ella |
| `WANG_HOUSE_B` | Ella | Alyssa |
| `WANG_HOUSE_C` | Alyssa | Ella |

Rules (`sb::npc_role_filler(role, player)`):
- **If the player is the role's default, the stand-in fills it.** If you play as Billy, Lillian runs the igloo.
- **The guides have no stand-in.** Playing as Adam, Charly is the only guide the whole time (`GUIDE_ADAM` gives -1), and the other way round. The guide scenes use one brother.
- **A stand-in leaves their own role empty** (-1) while they stand in: one person can't be in two places. There are 10 people and 10 roles and the player is one of them, so exactly one role is empty for every player.
- Stand-ins are a housemate where the house has one to spare (Chen: Lillian for Billy; Peng: Cheng and Bo for each other), otherwise someone from the Wang house (three people). **No stand-in is a guide or Billy**, so the igloo, which gives the King bait, is never empty.
- `sb::npc_role_stood_in(role, player)` says when the stand-in is there, for lines that fit someone helping out. `sb::npc_role_of(character)` gives a person's own role, and `sb::chr::BILLY` etc. name the character ids.
- The map team wires this into `world_map.cpp` (decision 0022). Ice Fishing's King of the Pond helper is `npc_role_filler(npc_role::IGLOO_FISHER, player_character())`.
- The dev ROM checks the whole table for every player at each boot: `EV npc_roles ok <n>`, or `CHECK FAIL npc_roles <player> <role> <why>`.

## Changing it
Add a new decision file. A new map role is a new `npc_role` entry plus a row here, in a new file that replaces this part. Moving the slot 33 bits means converting old saves in `save_init()`.
