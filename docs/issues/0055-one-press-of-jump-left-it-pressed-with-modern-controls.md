---
id: 55
title: One press of jump left it pressed with modern controls
status: resolved
symptom: With modern controls, after one press of the jump button on its own, every later step left or right became a long jump, until the mouse was clicked. Found 2026-12-22 while separating hop from Up; v0.6.3 and older have it.
state_items: S003
tags: input,modern-controls,jump
created: 2026-12-22
updated: 2026-12-22
---

## Cause

The game lifts a Merry Man on fire alone, which modern controls leave to Interact, so a bare press was hidden
by clearing the host's fire and mouse-button state around the stick decode and putting it back. What was
put back into the mouse button was the merged value, true while fire was held. From then on the mouse button
counted as held, and the game reads it as fire. The same scheme could also lose a release that arrived in
between.

## Fix

`src/port/overrides/player_command.c` leaves the host's input alone. It lets the game decode the stick and
then corrects the one command word the decode produced.
