---
id: 46
title: Save states and rewind
status: planned
created: 2026-12-22
---

## Request

2026-12-22: the player can save the game's state and come back to it, and can rewind. State items S018
(save slots with names, times and picture previews; each save shows a picture of its moment) and S019 (hold to rewind).

The save and load keys work everywhere, not only in the steady part of a level. The old limit came from
the recompiled game, whose place in the program lived on the host's stack; the game now runs in an
emulated CPU, whose state is data.

## What exists

One development savestate at `logs/savestate.bin`, on hotkeys, allowed only at the steady gameplay point
(`src/port/savestate.c`, `pc_savestate_allowed`).
