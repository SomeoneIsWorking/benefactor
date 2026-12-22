---
id: 35
title: The setup screen rejects the TOSEC CLS-cracked ADF set
status: resolved
symptom: The user, 2026-12-15 (Mac), giving the setup a TOSEC zip of the game instead, after asking whether a WHDLoad installer archive could be used directly
tags: setup,disks
created: 2026-12-15
updated: 2026-12-22
---

## What was given

`Benefactor_Amiga_EN.zip`: one zip per disk nested inside, each holding a 901,120-byte
AmigaDOS ADF of the CLS crack: `Benefactor (1994)(Psygnosis)[cr CLS](Disk N of 3)`, plus two
trainer variants of disk 1 (`[t +3 FLT]`, `[t +3 RBS]`) and an alternate disk 3 (`[a]`).
The earlier `Benefactor.lha` was the WHDLoad installer only (slaves, imager, Install
script, source), with no game data.

## Root cause

`src/platform/disk_identity.cpp` accepted only the three images WHDLoad's imager makes. These ADFs hold the same game data
moved to AmigaDOS tracks. An earlier note here said the original could not be rebuilt from them, because it compared
whole disks; the parts the game reads are all there.

## Fix

The setup finds the game's data in the ADFs and writes it where the game reads it (plan 0065).

## Reports

- 2026-12-22, a player on a Mac (GitHub issue 2): five sets of ADF files, renamed to `Disk.1` to `Disk.3`, all refused
  for their size. An ordinary ADF cannot hold the original disks, so these are most likely cracked copies like the one
  above. From v0.8.0 the CLS version is taken; whether the player's five are that version is not known.
