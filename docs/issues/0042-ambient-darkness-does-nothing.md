---
id: 42
title: AMBIENT DARKNESS does nothing
status: open
symptom: Found 2026-12-22 while fixing 0041. Turning AMBIENT DARKNESS on in the GRAPHICS menu changes nothing on screen.
state_items: S010
tags: render,ui
created: 2026-12-22
updated: 2026-12-22
---

## Cause

Only the Vulkan backend draws it (`src/render/shaders/fx.frag`), and no build compiles that backend.
The SDL per-sprite path, which is what HARDWARE runs, has no such pass.
