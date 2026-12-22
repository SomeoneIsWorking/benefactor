---
id: 56
title: A two-second stall of the computer ends the game
status: resolved
symptom: The frame watchdog closes the game when one frame takes over two seconds of real time. Seen 2026-12-22 on the development PC with eight copies running at once; a player's machine that stalls that long would lose the game too.
state_items: S005
tags: watchdog,crash
created: 2026-12-22
updated: 2026-12-22
---

## Root cause

`src/engine/hw_watchdog.c` measured wall time (`alarm`, a timer on Windows) and closed the game after two
seconds. It is there for a guest that never finishes a frame, and a computer that stalls looks the same to a
clock.

## Fix

The timer looks once a second. The frame counts as stuck once the guest has run 50 million instructions without
finishing it (the longest honest frame, a level's load, was measured at 3.4 million), or after 30 seconds when the
guest is not running at all. Android's own longer limit is gone, since every platform now has it.

Shown on Linux: the game stopped for 2.2 seconds thirty times goes on, where the build before it closed at the
first; an endless loop written into the running level is reported and closed after four seconds.
