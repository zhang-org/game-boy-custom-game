# 0073: Easton the cat lives in town

Date: 2026-12-06 · Status: accepted (Adam described him, his habits and who he likes) · Adds to [0039](0039-living-town.md) (Pepper and Begonia) and [0072](0072-town-reacts.md) (the town reacts)

## Who he is
Adam's old cat, who now belongs to Ella, Aiden and Alyssa. Sleek and all black, pale green eyes, a white spot on his chest, a white patch on his belly, a long tail. Our own pixel art (13 poses in `world_cats`, in the shared world palette: no new palette).

## Where he is
- **Playing as Aiden:** he follows you, like Pepper and Begonia follow Lillian. Stand still and he bumps you, flops over, stares at nothing or naps.
- **Everyone else:** his home is the 3x3 patch of snow above Aiden and his snowman, between the Wang house, its front path and the Stable (`EASTON_PATCH` in `make_world.py`). His **pot of cat grass** stands in its top right corner, a blocked cell nobody needs to pass. He eats it often, flops on his back, stares at something nobody else can see, naps in a ball, and goes down to headbutt Aiden now and then, then comes back. He doesn't rest right above the snowman or Aiden, where he'd be hidden.
- Like the other cats he's never in the way: he blocks no cell, hops aside if you walk onto him, and never stands on a doormat, a present or the ice.

## Talking to him (A)
| You are | Easton |
|---|---|
| Aiden, Ella, Alyssa | headbutts you at once |
| Bo, Lillian, Cherry | the first time he backs up a step, then comes and sniffs your hand. After that he headbutts you (saved per character) |
| Adam, Charly | a big headbutt and hearts: he remembers you. He also runs over to greet you the first time you come near after power-on (once each, only while you walk about) |
| Billy | hisses and hops back, then "Give him a fish?" Yes / No. One fish and he likes Billy for good (saved). From then on he headbutts Billy for more, and Billy can give him one every time |
| Cheng | Cheng is allergic, to **all three cats**: he sneezes himself back a step and the cat comes after him |

Aiden talks about Easton when his snowman is dressed (two of his three closing lines, only said by Aiden himself, never by his stand-in).

## Save
Record slot **41** (`record_slot::EASTON`): bit c = character c has met him, bit 10 = Billy's fish. Use `progress::easton_met()` and friends. Reset story clears it. Slot 40 is reserved for Big Hill round 3 (0069), so `FIRST_FREE` is 42. The save version stays 8.

## Limits
- Sprites: Easton is one more, so the tree's sparkle no longer has its own: it borrows the spare `effect` sprite (carrot, hearts, fish, sneeze), and skips a turn while that's in use. Net cost: 0.
- The grass is on the top layer and a mirror image, so it costs 2 tiles (382 of the 383 that fit there; no extra block). The next thing on the map has to save tiles first.
