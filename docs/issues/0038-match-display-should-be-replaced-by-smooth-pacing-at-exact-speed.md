---
id: 38
title: MATCH DISPLAY should be replaced by pacing that is smooth at the exact speed
status: open
symptom: The user, 2026-12-21 (device not stated), on the OPTIONS row MATCH DISPLAY (IF FREE): they do not want this setting; none of OFF, IF FREE or ALWAYS is acceptable, and the game should show no wobble and no change of speed at the same time.
tags: pacing,ui,design
created: 2026-12-21
updated: 2026-12-21
---

## What is wanted

- The `MATCH DISPLAY` row and its `pace_to_display` choice go away.
- Motion is steady on any display refresh rate (60, 120, 144 Hz and variable), and the game runs
  at exactly the speed asked for. Neither one is traded for the other, and the player is not asked
  to choose.

## What is known

- `src/port/pause_menu.c` (`k_match_vals`, `match_set`) offers `off` / `free` / `always`. Each one
  either keeps the asked-for speed and shows 50 Hz frames for uneven numbers of refreshes, which
  wobbles, or rounds a frame to whole refreshes and changes the speed (about 4% at 144 Hz, about 20%
  at 60 or 120 Hz).
- AGENTS.md describes the setting under `pace_to_display`.

## Cause

Not yet traced.
