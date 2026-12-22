---
id: 44
title: AUTO aspect cropped the picture in a square or upright window
status: resolved
symptom: Found 2026-12-22 testing the browser package before the v0.5.4 release. The right side of every screen was cut off.
state_items: S011, S030
tags: render,web
created: 2026-12-22
updated: 2026-12-22
---

## Cause

AUTO took the output width from the window's shape with no lower limit but the clamp's 288 pixels,
which is narrower than the game's own picture. The browser page's canvas is square, because the setup
screen wants it tall, and an upright phone is narrower still. It showed once AUTO became the default
(0041).

## Fix

- AUTO never goes below the 4:3 width (`hw_widescreen_refresh`); a narrower window gets bars above
  and below.
- The page gives the game a 16:9 canvas when the game starts (`#canvas.game`, `start_game` in
  `src/platform/web_setup.cpp`), so the browser shows the wide picture.
