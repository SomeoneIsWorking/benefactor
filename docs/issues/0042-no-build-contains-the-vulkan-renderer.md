---
id: 42
title: No build contains the Vulkan renderer, so the effects never show
status: open
symptom: Found 2026-12-22. HARDWARE runs through SDL in every build, and DROP SHADOW and AMBIENT DARKNESS change nothing on screen although the menu shows them as working.
state_items: S010
tags: render,ui,build
created: 2026-12-22
updated: 2026-12-22
---

## Cause

`CMakeLists.txt` has not compiled `src/render/present_vulkan.c` or defined `BENEFACTOR_HAVE_VULKAN`
since `fef0f27`, which rewrote it when the static product was removed. Effects are drawn only by that
backend, by design.

## Before it goes back in

- It draws tiles straight to the window from an atlas packed edge to edge, the pattern behind the
  seam in 0039, so it needs the same whole-multiple canvas.
- It has no hook for the on-screen touch controls (`present_backend_set_frame_overlay`).
