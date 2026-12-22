---
id: 65
title: Take the ordinary ADF files most players have
status: done
created: 2026-12-22
---

The user, 2026-12-22, after a Mac player's five refused sets (GitHub issue 2, issue 0035): saying that ADF is not
supported is not good enough, because it is the most common form.

An ordinary ADF cannot hold the original disks, so these are copies whose data somebody moved to AmigaDOS tracks. The
game reads its data as a list of blocks (disk, offset, length), most of them packed. If a copy holds the same blocks,
the setup can put them where the game expects them, and no second program has to be supported.

## Order

1. List every block the game reads from the three disks, with the sum of its unpacked contents.
2. Look for each block in the copies the user provides, packed as on the original or in another way.
3. If all are there: a converter on the setup screen, which accepts a copy only when every block matches.
4. If code was changed by the crack: name what differs, and decide from that.

## What the CLS version is

The user's TOSEC set (issue 0035) was compared with the original disks block by block:

- The game reads 45 different blocks. 43 are in the ADFs byte for byte, 1,024 bytes further on, or on another disk:
  four blocks of world 5 moved from disk 2 to disk 3, where the ending's program moved too.
- The other two, the first program and the level code, unpack to their original lengths. They differ only in the
  routines that read the drive, the texts that ask for a disk, and nothing else (`$6D738`-`$6DF48` and
  `$577996`-`$578161`). This port replaces the callers of those routines, so none of that code runs.
- The two trainer versions of disk 1 hold the same blocks. The alternate disk 3 is damaged in one block.
- TOSEC's names for disks 2 and 3 are swapped in this set, so names say nothing here either.

## What was built

`src/platform/adf_disks.cpp` lists the blocks by place, length and sum, finds them wherever they are, and writes an image
with the original's layout, empty where the game reads nothing. The three images are known by their own sums, so a set
with one wrong byte is refused. ADFs are taken loose, in one ZIP, in a ZIP each, in a ZIP of ZIPs, and beside original
disks. The project https://github.com/salmon85/benefactor_recomp, a fork of this one that runs on the same ADFs, pointed
to the moved blocks; its loader maps the reads instead.

## How it was shown

Each of the 60 levels was started from both sets, with the same buttons on the same frames, and the game's memory
compared after 1,300 frames: the same in every byte outside the two places above. Some levels needed
several runs, because the music follows the clock on a busy computer and then writes its own bytes a frame apart. The set was chosen on the setup screen
as the user's own ZIP and as three ZIPs, and the game started.

A copy by another group is refused until its two changed blocks are looked at in the same way.
