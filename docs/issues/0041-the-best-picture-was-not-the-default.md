---
id: 41
title: The best picture was not the default
status: resolved
symptom: The user, 2026-12-22, asked for the Hardware renderer, widescreen and drop shadows to be on by default. With nothing in the config file the game started as VANILLA, 4:3, no shadow.
state_items: S010, S011
tags: render,ui,config
created: 2026-12-22
updated: 2026-12-22
---

## Fix

- `s_player_defaults` in `src/port/config.c` is the built-in layer under the config file: HARDWARE
  renderer, AUTO aspect, shadow on. Only the windowed game uses it. Headless, harness and lockstep
  runs keep the original 352-pixel picture they are compared against.
- A choice already saved in a player's config file still wins.

Shown on an empty config: the window comes up wide through the per-sprite path, and a headless run
stays at 352x282.

## Shadows are Vulkan's

Only the Vulkan renderer draws shadows; the user confirmed on 2026-12-22 that this is intended. An
SDL version landed in `b021e15` and was taken out the same day, before any release. No build has
the Vulkan backend at present (0042), so the shadow default shows nothing until one does.
