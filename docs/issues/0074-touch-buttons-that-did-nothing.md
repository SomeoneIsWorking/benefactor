---
id: 74
title: Touch buttons were shown on screens where they do nothing
status: resolved
symptom: Reported on 2026-12-23 on a phone. The camera and roll buttons stay on screen in the main menu, where pressing them does nothing.
state_items: S003
tags: touch,input
created: 2026-12-23
updated: 2026-12-24
---

## Root cause

`touch_controls_present` in `src/port/touch_controls.cpp` withdrew controls only while the pause menu was open. Every
other screen showed all of them.

## Fix

`controls_without_effect()` names, per screen, what does nothing there:

| Screen | Not shown |
|---|---|
| Intro, title, credits | directions, camera, roll, interact |
| Main menu, level select | camera, roll, interact, turbo |
| Level card | camera, roll, interact |
| Level | interact with classic controls; camera with the Vanilla renderer, which cannot pan |
| Free camera | fire, roll, interact |
| Pause menu | camera, roll, interact, turbo, rewind |

The directions stay on the level card: one held there moves the player as play begins. For that, `shared/touch-ui`
now lets go only of the controls that are withdrawn; it used to let go of every finger whenever the set changed.

## Shown

Pictures of each screen from the desktop build with touch controls. A direction pressed on the level card was still held
in the level and was let go only when the finger lifted. The touch-ui tests cover the finger that keeps its hold.
