---
id: 43
title: Steady motion on any display at exactly the asked-for speed
status: in-progress
created: 2026-12-22
---

## Request

Replace MATCH DISPLAY (issue 0038). Motion is steady on any refresh rate and the game runs at exactly
the speed asked for, with nothing for the player to choose.

## Design

The game's ticks keep their exact schedule: tick N is due at `epoch + N * period`. The picture has its
own schedule, the display's. For each coming flip the presenter asks which moment of the game that flip
should show, and draws that moment.

- **When a tick runs.** A tick runs as soon as the next flip needs it, never on a rounded period. The
  number of ticks run follows the clock, so the speed is exact.
- **What a flip shows.** A flip at time F, with N the newest tick, shows the scene
  `t = (F - due(N)) / period` of the way from tick N-1 to tick N. This costs one tick of delay.
- **How an in-between is drawn.** Our own scene is drawn again with blended positions: camera, objects,
  characters, player, Marry Men, rope ends. Artwork comes from tick N. No pixels are estimated.
- **Identity.** A quad carries the guest address of the record it was drawn from: walker node (`a7+12`
  at `$57D8D0`), character record (`a7+16` at `$57D3F4`, table `$12E6(a5)`, stride `$20`), Marry Man
  placement record, rope record (`a7` at `$57DCD4`, table `$2006(a5)`). Never draw order or nearest match.
- **Cuts.** A level load, a savestate load or a free-camera switch shows tick N as it is.
- **Not touched.** Headless, harness, lockstep and unpaced runs keep today's path.

## Phases

1. Done 2026-12-22: flip clock and blended scene for the Hardware renderer (the default picture).
2. Software and Vanilla, which show one composed picture a tick.
3. Screens that scroll outside gameplay: the intro crawl and the credits. The crawl (copper list `$7BC8`, two
   playfields) moves its stars every tick and its text every second tick: plane 2 swaps between two buffers, whose
   perspective is drawn by the blitter and stretched downward by a modulo per line. An in-between of the text needs
   that drawing understood first (`$3742` calls `$41A4`).
4. Done 2026-12-22: MATCH DISPLAY, `pace_to_display` and the display match in `FramePacer` are gone.
5. Done 2026-12-22: the browser. The page asks for each picture (`hw_show_host_flip`), and a tick runs only when
   the picture needs one, so nothing waits on the page's thread.

## Proof

Ticks per second against the asked-for speed; the movement of one object across consecutive flips; and
the same input run with in-betweens on and off reaching the same guest state.

Phase 1, level 9 on Linux with Vulkan: walking, the camera moves 0.84 pixels every picture at 60 Hz and
0.35 at 144 Hz, with 44 of 44 moving records matched, and a tick takes 20.0 ms. The pacer test holds
every picture to the same step at 50, 60, 75, 120, 144, 165 and 240 Hz and at 100, 120 and 150% speed.
Phase 5, Chrome without a graphics card: every animation frame has its own picture. The intro shows 41 a second where
v0.6.4 showed 22 and held the page for a third of the time. The pacer test holds 30 to 144 Hz to even steps.

A scripted run of level 9 leaves the same player, object and character state in a window at 144 Hz as
headless.
