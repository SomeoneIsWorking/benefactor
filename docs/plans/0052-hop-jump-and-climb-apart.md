---
id: 52
title: Hop, jump and climb are separate with modern controls
status: done
created: 2026-12-22
---

## Request

2026-12-22: modern controls did not yet tell hopping, jumping and climbing apart. The worry was hopping by
accident on an analog stick, where a push to the side easily counts as up as well.

## Design

With modern controls (each device decides for itself; the original scheme is unchanged):

| Input | What happens |
| --- | --- |
| Up | climbs, enters doors, places a carried Merry Man; never hops |
| Up with a direction | walks |
| Jump button | hops, also at the foot of a ladder |
| Jump button with a direction | long jump, as before |
| Jump button with Up and a direction | the diagonal hop |
| Jump button with Up | climbs if there is a ladder, otherwise hops |

The game itself tests ladders and doors first and hops only when there is none, so nothing is suppressed:
`src/port/overrides/player_command.c` sends the jump button to the game's own hop decision (`$57E4EE`), and
sends a modern Up that found nothing to climb to what an untouched stick does. On a ladder, and while any
move is under way, the stick reaches the game as it is.

## Shown

Level 1, both schemes side by side, each row above by the player's move state and height, with and without
JUMP PHYSICS (a held jump button gives the full height there). On a ladder, a leaning stick climbs the same
distance as in the original. Items, the key in a door, lifting, carrying and setting down a Merry Man all
work with Interact. `tools.play_soak` over all schemes.
