---
id: 53
title: Letting go of fire early in a long jump ended the game
status: resolved
symptom: In v0.6.0 and v0.6.1 the game closes the moment fire is released partway through a long jump, on every platform and control scheme. Found 2026-12-22 while testing jump controls.
state_items: S005, S008
tags: crash,jump,override,regression
created: 2026-12-22
updated: 2026-12-22
---

## Cause

A long jump cut short becomes one of six shorter arcs (`$579D00` to `$579D46`, picked at `$579AE0`), which
all branch into one body at `$579D52`. Our hook sat on that body and ran the original with `rt_call`. A body
that was branched to has no return address of its own, and since issue 0047 (v0.6.0) the runtime refuses such
a call, so the game stopped. Before that the call went unnoticed. The checks for v0.6.0 never jumped.

## Fix

`src/port/overrides/platformer.c` hooks the six arcs, which are called as moves, and leaves the shared body
alone. No other gameplay hook sits on an address that is branched to.

`tools/play_soak.py` now plays random levels with random buttons in every control scheme. It fails on the
released v0.6.1 and passes 32 of 32 runs here; run it before a release.
