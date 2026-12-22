---
id: 46
title: Save states and rewind
status: in-progress
created: 2026-12-22
---

## Request

2026-12-22: the player can save the game's state and come back to it, and can rewind. State items S018
(save slots with names, times and picture previews; each save shows a picture of its moment) and S019 (hold to rewind).

The save and load keys work everywhere, not only in the steady part of a level. The old limit came from
the recompiled game, whose place in the program lived on the host's stack; the game now runs in an
emulated CPU, whose state is data.

## What a state is

Guest memory, the CPU, `g_state`, and the statics that native owners keep between frames, which each
owner names once (`src/common/state_parts.h`). It is taken while the game thread is parked at a frame wait
and restored by starting a fresh thread at that wait. No native stack is stored.

A frame wait is not a complete state while a native override is waiting for a guest call to come back.
The runtime counts those (`rt_host_calls_waiting`); a save asked for then waits for the next frame. A
level's end cuts the guest's stack back past such calls, so the runtime tells an abandoned call from a
waiting one, and the thread is started again outside it.

## Player's side

- S saves and D loads the quick slot, Backspace or the left trigger rewinds while held; all can be rebound.
- SAVE STATE and LOAD STATE in the pause menu, and in OPTIONS outside a level: nine slots with a picture,
  the level's name and the time. Saving over a filled slot takes a second press.
- Rewind goes back two frames for each one shown, silently, through a history bounded at 64 MB (24 MB on
  Android and in the browser). It survives loading a state.
- Files are in the user-data directory, `states/`. A file from a build whose state has another shape is shown and refused.

## Shown

- Save, load, run on: identical to the uninterrupted run, on the intro, title, main menu, level picker,
  level loading, level card, level, level complete, next card, death and the card after it.
- Rewinding to a frame that was also saved gives that frame.
- The keys save, load and rewind on every one of those screens; in the browser, on the intro.
- The touch button under the camera rewinds while held, in a level and on its card (a desktop build with the touch controls on).
- `menu_soak --rounds 12 --headless` passes: retry, exit to menu, win and death.

## Left

- The credits screen, a controller's trigger, and the touch button on a device have not been tried.
- On the touch screen the slots are reached through the menu.
