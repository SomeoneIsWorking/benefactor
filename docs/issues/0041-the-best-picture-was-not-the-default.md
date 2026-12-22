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

## Shadows

No build has the Vulkan backend (0042), and only it drew shadows, so the default would have shown
nothing. The SDL per-sprite path now draws them too: the character's silhouette, 45% black, 3 game
pixels down and right, as the Vulkan pass specifies. The user agreed to this on 2026-12-22 provided it
is cheap. Level 9 at 1920x1080, millions of instructions a frame, two samples each:

| Driver | Shadow on | Shadow off |
|---|---|---|
| This machine's Radeon | 30.8, 38.0 | 32.5, 37.4 |
| llvmpipe (all on the CPU) | 225.5, 223.8 | 223.8, 217.0 |
