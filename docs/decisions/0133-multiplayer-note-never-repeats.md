# 0133: The Multi-player note never repeats (Adam, 2026-12-10)

Replaces the note format in 0125. Everything else in 0125 stays.

**Problem:** sometimes Settings > Multi-player in the GBA game waited 20 seconds and said "Multi-player didn't open", and the next try worked. The game wrote "SBMULTI" plus the letter after the one in its SRAM. `park.sh` acts only when the note on the card changes. After a save state, the emulator's SRAM can be older than the save file on the card, so the "next" letter could be the one already on the card, and nothing changed.

**Decision:**
- The GBA game writes "SB" and 6 random letters (from its random generator, which moves every frame), new for every request, at the same place (byte 27648).
- `park.sh` keeps every note it has acted on in `Saves/CurrentProfile/saves/mGBA/christmas_park.notes`. It opens Multi-player only for a note that changed while the game ran and was never seen before. So an older save coming back can't block Multi-player, and can't open it either. Old "SBMULTIx" notes still match, once each.
- The message after 20 seconds now ends "Please try once more." instead of "It needs a Christmas Park Miyoo."
