---
id: 40
title: Space does not skip the LEVEL COMPLETE banner
status: resolved
symptom: The user, 2026-12-21 (device not stated), a screenshot of the LEVEL COMPLETE banner (BENEFACTOR plate, thumbs-up badge) over the level: pressing Space does not skip it.
state_items: S001
tags: input,ui
created: 2026-12-21
updated: 2026-12-22
---

## What is wanted

Space dismisses the LEVEL COMPLETE banner and moves on, without waiting for it to finish by itself.

## Root cause

The original game's own behaviour. From `$57725A` the banner loops once a frame until its jingle ends,
then from `$5772CA` until the remaining time (`$1C.w`) is counted into the score, about 400 frames in
all. Neither loop reads the fire button; only the poll at `$5772D6` after them does. A press in the
first eight seconds was lost, whatever key or button made it. The GAME OVER banner's loop (`$578CC2`)
does test fire on every pass.

## Fix

`src/port/overrides/level_complete.c`: a new fire press (any fire key, button or touch) leaves the
jingle loop by its own exit, runs the rest of the count without waiting a frame per step, and passes
the fire poll. Fire still held from the winning move does not count as a press. The ending, which has
no banner (`$3C.b` set), is unchanged.

Shown in the running game with Space on levels 1 to 4: pressed 3, 60 and 200 frames in, the next level
card was up 36 to 39 frames later with the exact full score. `tools/menu_soak.py` repeats the check
every fourth round.
