---
id: 58
title: Finishing the last level closed the game
status: resolved
symptom: Winning level 60 stopped the picture and the game closed instead of showing the ending. Found by the port's own test on 2026-12-22, Linux; every platform since the interpreter replaced the generated code.
state_items: S001
tags: ending,credits,crash
created: 2026-12-22
updated: 2026-12-22
---

## Root cause

The last win jumps to the game's disk loader at `$150` (`$5773B0`, d0=3 for the ending). The native loader was
registered for the title program only, so the gameplay program ran the original floppy code, which waits for a drive
that is not there until the watchdog closes the game. The ending's own way out, d0=2 for the title, was not handled
either.

## Fix

- The native loader is registered for gameplay too, and the ending's waits are native like the other programs'.
- d0=2 starts the title again (`pc_request_title`, taken by the main thread).
- The forced win used by tests sets `$3C` on level 60 as that level's exit does (`$5799DE`).
- The ending showed an orange dashed line at the foot of the sky: the game changes all colours late in that line,
  meant for the next, and the renderer gave them to the whole line (`walk_copper`).

Shown on Linux: level 60 is won, the ending plays, saves, loads and rewinds, runs to its last text and returns to the
title.
