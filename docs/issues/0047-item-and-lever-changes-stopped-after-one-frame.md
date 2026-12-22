---
id: 47
title: Interaction reach and the interact key did nothing for items and levers
status: resolved
symptom: With INTERACT RANGE extended, or modern controls on, items and levers behave as in the original game. Found 2026-12-22 while adding save states, not reported by a player.
state_items: S016
tags: runtime,overrides,interaction
created: 2026-12-22
updated: 2026-12-22
---

## Cause

The game's object walkers jump to a handler rather than call it, and the handler ends by jumping to
the draw of its list. `native_pickup_*` and `native_interact_*` ran the original with a self `rt_call`,
which had no return address to stop at. The rest of the game then ran inside that call. The runtime
switches an override off while its own original runs, so each handler's change worked once per thread
and never again. The same nesting kept a save from being possible in a level.

Measured in level 1 with `interact_extend` 5 and fire held for 60 frames: the changes ran 0 times in
v0.5.5, and on every frame after the fix.

## Fix

`rt_call_until(ctx, image, stop)` runs the original up to a named address. Every handler wrapped here
leaves only through `$57D3F4`, `$57D8D0` or `$57DCD4` (all branches of each followed), so it stops
there, and the input is put back before the draw. Overrides that only pass through now use
`rt_continue_original`. A self `rt_call` from an override the guest jumped to is refused with an error.
