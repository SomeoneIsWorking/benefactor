---
id: 72
title: One picture of garbage at the start with SKIP INTRO on
status: resolved
symptom: Found while filming the trailer, 2026-12-23, v0.8.3. With SKIP INTRO on, the first picture shown is grey stripes and dots, for a sixtieth of a second, before the poster fades in.
state_items: S001
tags: rendering,startup
created: 2026-12-23
updated: 2026-12-23
---

## Root cause

The first picture is drawn before the game has given the display hardware a copper list. `walk_copper` in
`src/render/native_renderer.c` then used a fixed address instead, `$7BC8`, where the intro keeps its list. SKIP INTRO
loads the title over the intro, so that address holds other data, and it was drawn as a picture.

## Fix

Without a list there is nothing to walk, and the whole picture is border: black, as on the machine. The fixed address
is gone.

## Shown

Filmed with `tools/trailer.py`'s recorder: the first picture of the `poster` take is black. 1200 pictures of the start
with the intro and 700 of level 3 are identical to v0.8.3's, pixel for pixel.
