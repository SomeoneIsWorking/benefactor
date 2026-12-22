---
id: 56
title: A two-second stall of the computer ends the game
status: open
symptom: The frame watchdog closes the game when one frame takes over two seconds of real time. Seen 2026-12-22 on the development PC with eight copies running at once; a player's machine that stalls that long would lose the game too.
state_items: S005
tags: watchdog,crash
created: 2026-12-22
updated: 2026-12-22
---

## Known

`src/engine/hw_watchdog.c` measures wall time (`alarm`, a timer on Windows) and exits. Android already gets
30 seconds instead of two. The log showed frames still completing when it fired.

## Next

The watchdog is for a guest that never finishes a frame. It should judge by the guest's own progress
(retired instructions without a frame) and not by the clock, or in a player's build only report.
