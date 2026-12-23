---
id: 69
title: The game's addresses come from the decomp's symbol map
status: in-progress
created: 2026-12-23
---

Asked for on 2026-12-23: the reverse-engineering work moves into a decomp of its own, and the port stops keeping
hand-written copies of the game's addresses.

## Done

`benefactor-decomp` (public, MIT) is pinned at `vendor/benefactor-decomp`. It holds the images with their SHA-256, a symbol map
for each image, the notes on the gameplay, drawing, sound and copper lists, the RE frontier, the prior art, and a
splitter, because splat has no 68000. The files that were here point to it.

## Next: generated constants

The shared repository `symbol-constants`, made from x86port's generator, turns `config/symbols/<image>.txt` into one C
header for each image under `build/`: `#define GAMEPLAY_player_state 0x0057FD82u`. The image is part of the name, since
the title, the credits and part of the game share addresses. `ram.txt`, for memory outside every image, gets a header
too. It is pinned at `vendor/symbol-constants`.

These hand-written places go, in this order. After each, `tools.verify` passes and the built program is the same, byte
for byte where only a spelling changed:

1. `src/port/overrides/register.c`, with `level_complete.c`, `invincible.c`, `player_command.c`: registrations. **Done**; the built Linux
   program is the same byte for byte. The a5 offsets of the player's fields stay for step 3.
2. `src/port/overrides/pickup.c`: the items and levers.
3. `src/port/overrides/platformer.c`, `rope.c` and `gameplay.c`: player states, queues, a5 offsets.
4. `src/render/native_renderer.c`, `src/port/level_layout.c`: the `WS_` and `EV_` tables.
5. `src/engine/`, `src/port/overrides/boot.c`, `audio.c`, `copper.c`: loader, title, sound.
6. The addresses that `tools/` uses to drive the game.

Until a place is changed, a new address still goes into the symbol map first.
