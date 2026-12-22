---
id: 42
title: No build contains the Vulkan renderer
status: resolved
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

## Fix

The old backend stays out and is deleted, shaders and self-test included. SDL has its own Vulkan
driver, so the one presenter (`src/render/present_sdl.c`) asks for that first on a desktop and takes
SDL's own choice where Vulkan cannot start. `SDL_RENDER_DRIVER` still names one by hand. Phones and
the browser keep SDL's choice; so does macOS in practice, where SDL uses Metal unless a Vulkan
library is installed. No package gains a dependency.

Ambient darkness is now `src/render/vignette.c`, with the old shader's shape: one brightness texture
multiplied over the play area, before the banner. It works on every driver.

## Shown

Level 9 on Linux, SDL reporting `vulkan`: AMBIENT DARKNESS darkens the edges of the play area and
leaves the panel and the banner bright. OpenGL gives the same picture. At 3840x2160 the game holds
50 frames a second with no seam line (0039). With Vulkan hidden from the game it starts on OpenGL.
`menu_soak`, four rounds, passes. Not run on Windows or macOS yet.
