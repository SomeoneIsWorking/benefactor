---
id: 61
title: Started by RecompLauncher, the game showed none of the player's saves
status: resolved
symptom: A player with progress and saved states who starts the game from RecompLauncher finds neither. Found 2026-12-22 by asking for it on Linux, v0.6.8; every platform the launcher runs on.
state_items: S036
tags: launcher,saves
created: 2026-12-22
updated: 2026-12-22
---

## Root cause

The launcher names a folder for everything the game writes (`RECOMPLAUNCHER_DATA`), and the game then read from
there only. The player's own files were untouched, but never looked for.

## Fix

A launcher folder without progress or saved states starts from a copy of the player's (`src/port/save_import.*`). It
takes the first of these that has any: the usual folder, the launcher folder's own top (where 0.6.5 and 0.6.6 wrote),
and for versions up to 0.5.5, which wrote where they were started, the current folder, the program's folder and the
home folder. The settings come along when the launcher has written none. The copy is made aside and only then put in
place, so an interrupted one is finished or started over. Nothing is replaced and the originals are not touched.

From then on the two sets are separate: what is won in the launcher is not seen outside it, and the other way round.

Shown on Linux: a saved state and a completed level made without the launcher are there when the game is started the
way the launcher does it, and v0.6.8 shows neither.
