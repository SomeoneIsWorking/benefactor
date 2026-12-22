---
id: 66
title: A stall of the computer right after RETRY ended the game
status: resolved
symptom: The game closed with the frame watchdog's report although nothing was stuck. Seen 2026-12-22 on level 37 of the Windows build under Wine on the busy development PC, during the release check of v0.8.0; v0.7.2 has it too.
state_items: S005
tags: watchdog,crash
created: 2026-12-22
updated: 2026-12-22
---

## Root cause

Since issue 0056 the watchdog measures a frame by how many instructions the guest ran in it. A level's restart sets the
processor's own count back to zero in the middle of a frame, so the difference to the frame's start wrapped round to a
huge number. The watchdog looks once a second: when the computer stalled for that long within that frame, it
took the game for stuck. The report's text stood in the middle of the line the game logs right after the restart.

## Fix

`rt_get_executed_instructions` goes on counting over a restart and a loaded state, and the watchdog compares signed, so a
count caught halfway through the change is not taken for a large one.

Shown on Linux: held in a debugger for 1.3 seconds right after RETRY's restart, the build before closes with the
same report, and this one plays on.
