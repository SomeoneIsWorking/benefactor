---
id: 54
title: Turning in the air with JUMP PHYSICS ended the game
status: resolved
symptom: With JUMP PHYSICS on, steering back the other way in mid-air could close the game, or put the player against a far wall. Found 2026-12-22 by playing with random buttons; v0.6.1 has it too.
state_items: S008
tags: crash,jump,physics,override
created: 2026-12-22
updated: 2026-12-22
---

## Cause

The original takes the direction of every sideways step from the facing bits (`$10AC` bit 0 left, bit 1
right), and its terrain pass (`$57A934`) uses the same bits to pick which way to sweep for walls between the
old and new x. Our air steering moved the player without turning them. The sweep then counted down from a
negative number: up to 65,000 pixels, through whatever lies past the level map, until it met a wall by chance
or an address that does not exist.

## Fix

`step_x` in `src/port/overrides/platformer.c` is the one place that steps the player sideways in the air, and
it turns them to face the way they go. `tools.play_soak --scheme platformer`: 1 of 8 runs lived on v0.6.1,
24 of 24 here.
