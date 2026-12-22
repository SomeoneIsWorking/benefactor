---
id: 60
title: One place for the cheats, with an immortality among them
status: done
created: 2026-12-22
---

## Request

2026-12-22: gather what makes the game easier under one heading, the level skip included (issue 0059), and add a way
not to die, or something close to it.

## Design

OPTIONS has a CHEATS page: SKIP LEVEL, INVINCIBLE, FALL DAMAGE, UNLOCK ALL LEVELS (`src/port/cheats.c`). All are off
until asked for. RecompLauncher shows the last three under the same heading.

INVINCIBLE uses what the game does itself in the moments after a hit: it puts the lost energy back
(`src/port/overrides/invincible.c`, `$57AF74`).

- Covered: enemies, traps and falls, everything that takes energy, and the hidden traps of levels 57 and 58.
- Not covered: water, pits and falling out of the level. In all 60 levels the map's bottom row is of that kind, and
  nothing leads out of it, so a player who could not die there would be stuck.
- FALL DAMAGE is dim and says NONE while INVINCIBLE is on; the player's own choice comes back with it off.
- Merry Men can still die, which can make a level impossible to win. RETRY, rewind and SKIP LEVEL are all in reach.

`tools/ending_check.py` checks all of this in the running game before each release.
