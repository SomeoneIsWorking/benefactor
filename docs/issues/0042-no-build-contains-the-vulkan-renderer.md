---
id: 42
title: No build contains the Vulkan renderer
status: open
symptom: Found 2026-12-22. HARDWARE runs through SDL in every build, and AMBIENT DARKNESS changes nothing on screen although the menu shows it as working. The user, the same day, meant Vulkan when asking for the Hardware renderer by default.
state_items: S010
tags: render,ui,build
created: 2026-12-22
updated: 2026-12-22
---

## Cause

`CMakeLists.txt` has not compiled `src/render/present_vulkan.c` or defined `BENEFACTOR_HAVE_VULKAN`
since `fef0f27`, which rewrote it when the static product was removed. Ambient darkness is drawn only
by that backend; SDL draws the drop shadow as well (0041).

## Before it goes back in

- It draws tiles straight to the window from an atlas packed edge to edge, the pattern behind the
  seam in 0039, so it needs the same whole-multiple canvas.
- It has no hook for the on-screen touch controls (`present_backend_set_frame_overlay`).
