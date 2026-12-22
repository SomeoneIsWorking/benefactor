---
id: 45
title: Pausing on the title crawl repeated the last second of music
status: resolved
symptom: Reported 2026-12-22. With the pause menu open on the title crawl, the last second or so of the tune plays over and over.
state_items: S001
tags: audio,pause
created: 2026-12-22
updated: 2026-12-22
---

## Cause

A pause freezes the game but is meant to leave the music running. The intro's player is ticked by the
level-6 chain (`$3160` to `$55A0`, then `$58C2`), and only `coro_deliver_timer_irq` delivered it, as
part of the game's own frame. The paused loop kept rendering sound without that tick, so Paula looped
the samples it already held. The menu, level and credits screens use another player, ticked from the
audio frame itself, and were never affected.

## Fix

`coro_deliver_intro_music` owns the chain and the paused loop calls it once per audio frame
(`pc_paused_audio_frame` in `src/port/game_loop.c`). The disassembly of `$55A0`, `$5EB0`, `$5812` and
`$58C2` shows a music player and nothing else (tempo, pattern and song position); the old comment
saying it also drives animation and auto-advance counters was wrong and is gone.

## Shown

The crawl paused at frame 735 for eight seconds, then resumed. The sound of the whole run is sample for
sample that of a run never paused. The old build differs from the pause on. The crawl's text stays
frozen while paused and scrolls on afterwards.
