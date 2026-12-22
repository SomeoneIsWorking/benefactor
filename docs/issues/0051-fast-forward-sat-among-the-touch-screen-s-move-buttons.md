---
id: 51
title: Fast forward sat among the touch screen's move buttons
status: resolved
symptom: The on-screen fast-forward button was beside fire and Roll, though it is not something the character does. It belongs by the pause button. Reported 2026-12-22 (touch controls, v0.6.1).
state_items: S003, S007
tags: touch,input,layout
created: 2026-12-22
updated: 2026-12-22
---

## Cause

Turbo took the third place around the thumb, from when that place was free.

## Fix

`src/port/touch_controls.cpp` puts it directly under pause (`Placement::shoulder_right`). Seen in a
1280x720 window with the touch controls built in: held it runs 250 game frames a second against 50, and
it still leaves the screen while the pause menu is open.
