---
id: 35
title: The setup screen rejects the TOSEC CLS-cracked ADF set
status: open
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

## Why it can't be accepted as it is

`src/platform/disk_identity.cpp` accepts one set: three 1,003,520-byte images in the game's
own track format (the WHDLoad imager's `Disk.1`-`Disk.3`), checked by SHA-256. The crack
rewrote the disks into standard AmigaDOS sectors. Of disk 1's non-empty 64-byte blocks, 84%
also occur somewhere in the accepted set (disk 2 about 80% and disk 3 96% at 256-byte
blocks); the rest is the crack's own loader and the removed protection, so the original
images can't be rebuilt from it.

## What it would take

Either the port runs the cracked release as a second image set (its own loader, its own
code addresses for every image-aware override), or the setup converts the ADFs into the
retail layout, which needs the original bytes the crack removed. Neither is started.

## Reports

- 2026-12-22, a player on a Mac (GitHub issue 2): five sets of ADF files, renamed to `Disk.1` to `Disk.3`, all refused
  for their size. An ordinary ADF cannot hold the original disks, so these are most likely cracked copies like the one
  above. From v0.7.2 the screen says so instead of "wrong size"; the files still do not work.
