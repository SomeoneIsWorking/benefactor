---
id: 41
title: DROP SHADOW did nothing, and the best picture was not the default
status: resolved
symptom: The user, 2026-12-22, asked for the Hardware renderer, widescreen and drop shadows to be on by default. Turning DROP SHADOW on in the GRAPHICS menu changed nothing on screen.
state_items: S010, S011
tags: render,ui,config
created: 2026-12-22
updated: 2026-12-22
---

## Cause

- Only the Vulkan backend applied effects, and no build has compiled it since `fef0f27` rewrote
  CMakeLists. HARDWARE has run through the SDL per-sprite path, which had no effect hook.
- With nothing in the config file the game started as VANILLA, 4:3, no shadow.

## Fix

- The SDL per-sprite path draws the shadow under characters (player, Marry Men, enemies): the
  sprite's silhouette, 45% black, 3 game pixels down and right, as the Vulkan pass specifies.
- `s_player_defaults` in `src/port/config.c` is the built-in layer under the config file: HARDWARE
  renderer, AUTO aspect, shadow on. Only the windowed game uses it. Headless, harness and lockstep
  runs keep the original 352-pixel picture they are compared against.
- A choice already saved in a player's config file still wins.

Shown on an empty config: the window comes up wide with shadows, and turning the shadow off changes
only pixels around the characters. A headless run stays at 352x282.
