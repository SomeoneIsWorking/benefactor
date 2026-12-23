---
id: 69
title: The game's addresses come from the decomp's symbol map
status: done
created: 2026-12-23
---

Asked for on 2026-12-23: the reverse-engineering work moves into a decomp of its own, and the port stops keeping
hand-written copies of the game's addresses.

## Done

`benefactor-decomp` (public, MIT) is pinned at `vendor/benefactor-decomp`. It holds the images with their SHA-256, a symbol map
for each image, the notes on the gameplay, drawing, sound and copper lists, the RE frontier, the prior art, and a
splitter, because splat has no 68000. The files that were here point to it.

## Generated constants

The shared repository `symbol-constants`, made from x86port's generator, turns `config/symbols/<image>.txt` into one C
header for each image under `build/`: `#define GAMEPLAY_player_state 0x0057FD82u`. The image is part of the name, since
the title, the credits and part of the game share addresses. `ram.txt`, for memory outside every image, gets a header
too. It is pinned at `vendor/symbol-constants`. It works for every platform the game is built for; the Mac was built from
a fresh clone.

Everything the product compiles takes its addresses from there: the overrides, the renderer, the loader, the title, the
sound and the launcher. `tools/game_symbols.py` gives the same names to the tools that drive the game. Forty names
were added to the decomp for this.

How it was checked:

- The built Linux program is the same byte for byte wherever only a spelling changed.
- Offsets from a5 became absolute names. The program is the same as one with a5 written out as its fixed value, and a
  temporary probe saw that value (`$57EE12`, `$511E` or `$531C`) at every override that used an offset. Only `$59C5B0`,
  reached from the music interrupt, runs with another a5, and it never used one.

A new address goes into the symbol map first; `docs/codemap.md` names the headers.

Left as numbers: the a5 each image starts with (`src/port/game_loop.c`), the copper lists that tell screens apart, and
`src/harness/harness_*.c`, which nothing builds at present.
