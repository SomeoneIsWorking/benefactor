---
id: 50
title: Rolling on the touch screen was nearly impossible
status: resolved
symptom: On a phone, the roll needs left or right together with down on the on-screen arrows, which a thumb can hardly do. Reported 2026-12-22 (Android, v0.4.0 to v0.6.0).
state_items: S003
tags: touch,input,android
created: 2026-12-22
updated: 2026-12-22
---

## Cause

Two faults on top of an awkward gesture. The cells between two arrows reported both directions as one
combined value, and Benefactor's `apply_action` knew only single ones, so a press there did nothing. And a
finger kept the arrow it landed on until it lifted, so rocking from right towards down-right changed nothing.
A roll therefore needed two fingers on the arrows.

## Fix

- A Roll button on the touch screen (`PI_ROLL`, `src/port/overrides/player_command.c`). It writes the roll command into
  the game's decoded input (`$F80(a5)` and `d7`, the return of `$57DEAC`), in the direction held or faced. The
  game's own rules still apply: it turns or stands up first, and does not roll while carrying a Merry Man. A tap
  is remembered for half a second. The command is ignored on ladders. ROLL can also be bound to a key or a pad
  button; it has no default there.
- `shared/touch-ui` 879ce8f: actions arrive one at a time, and a thumb slides between directions.

## Checked

In level 1, from the same saved spot, the button and the stick diagonal give the same roll in both directions,
tapped and held. With the touch controls built into the Linux program (`BENEFACTOR_TOUCH_CONTROLS=ON`) and
fingers sent through `/touch`, one tap on Roll rolled 50 pixels, and sliding from right to down-right held
both and rolled.
