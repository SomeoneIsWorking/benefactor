---
id: 59
title: The level skip was nowhere to be seen
status: resolved
symptom: The game could skip a level, but nothing in it said so. Reported 2026-12-22; every platform.
state_items: S015
tags: cheats,menu,input
created: 2026-12-22
updated: 2026-12-22
---

## Root cause

It was a test key, L, that worked in every build and was written down nowhere. A second one, O, ended the level as
lost at a touch. Neither could be bound elsewhere, so a player who moved with those keys would have met them.

## Fix

SKIP LEVEL is in the pause menu, under RETRY, and on the CHEATS page of the options (plan 0060), so a controller and
the touch screen reach it too. The key is now an ordinary binding (L unless another action uses it), listed with the
others. O is gone.

A skip wins the level as its exit does: the banner comes, the level counts as completed and the next one is open in
LEVEL SELECT. Passwords do not exist in this port. On the level card, where there is nothing to win yet, the row is
dim. Skipping level 60 leads to the ending. The last level was never marked completed, because that hung on a banner
it does not show; it is now marked at the win (`$577212`).
