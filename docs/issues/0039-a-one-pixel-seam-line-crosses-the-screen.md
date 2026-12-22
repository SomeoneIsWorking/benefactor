---
id: 39
title: A one-pixel seam line crosses the screen
status: resolved
symptom: The user, 2026-12-21 (device not stated), a screenshot asking for this seam to be recorded: a thin horizontal line of stray brown and grey pixels running across the whole picture, through the brown rock wall and ladder at the left edge and across the black background beside it.
state_items: S010, S011
tags: render
created: 2026-12-21
updated: 2026-12-22
---

## What is known

- Only the screenshot: the line is one or two pixels tall and spans the full width shown. In the
  wall at the left it reads as a darker row, and in the black area as a broken row of dim brown and
  grey dots.
- 2026-12-22: a second screenshot, level 9 by the torch, with lines exactly 16 game rows apart at a
  scale of 2.5: v0.5.3 on macOS, the user said, so before the fix. That view at that scale (1250x705) on llvmpipe
  has 14 lines before the fix and none after it. v0.5.3 and older, on every platform, still have the
  seam.

## Cause

The Hardware renderer drew every tile and sprite straight to the window at the window's scale. At a
fractional scale a tile's edge can land exactly on a pixel centre. Which tile owns that pixel is then
down to rounding in the driver, and some drivers sample one row past the tile. The atlas packs tiles
edge to edge, so that row belongs to an unrelated tile. Every tile on that edge does it at once, which
gives a line of stray wall-coloured dots across the wall and across the black.

Reproduced in level 9 by comparing the real window with the composed frame:

| SDL driver | Before | After |
|---|---|---|
| OpenGL on llvmpipe | 10-14 lines at 750x423, 1250x705, 1750x987, 2250x1269; 1 at 1234x777 | 0 at 7 sizes |
| SDL software | 7 rows and 14 columns at 1024x768 | 0 at 5 sizes |
| Default and Vulkan on this machine's Radeon | 0 | 0, up to 3840x2160 fullscreen |
| OpenGL, GLES2, GPU on this machine's Radeon | 0 | not rerun |

The composed picture (levels 1-38, widescreen) has no seam in it; the high counts there were real
artwork.

## Fix

`sdl_present_scene` (`src/render/present_sdl.c`) draws the scene into an off-screen canvas at a whole
multiple of the content size, where no tile edge can meet a pixel centre, and scales that one picture
to the window.

`/window.ppm` returns what the window really holds and `/window?w=&h=` resizes it, since `/fb.ppm` is
taken before the window is drawn and never showed the line.

## Seen on the way, not part of this

With the machine at a load of about 40, SDL's Vulkan driver at 3840x2160 in headless gamescope often
blocked the present on an X server reply for over 2 s, and the frame watchdog ended the game. The
composed blit, which does not use the canvas, died the same way, and so did a run with gamescope's
Vulkan layer off. Two runs at a load of 27 passed. Not seen with SDL's default driver.

## Still to see

The fix has not been run on macOS, where SDL draws through Metal. The first look at v0.5.4 there
confirms it or reopens this.
