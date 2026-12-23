---
id: 70
title: The game stood still for up to a second when a level was won for the first time
status: resolved
symptom: Found by tools/menu_soak.py, 2026-12-23, Linux with a busy, 98 % full disk. The picture stops as a level is won, and a Space pressed meanwhile does not skip the LEVEL COMPLETE banner.
state_items: S001
tags: files,pacing,input
created: 2026-12-23
updated: 2026-12-23
---

## Root cause

`pc_profile_mark_completed` opened and wrote `profile.json` on the game's thread at the first frame of the banner.
Making the file waited in the file system for free space (`handle_reserve_ticket` on btrfs) for 0.4 s to over 1 s. The
game's frames wait for that thread, so everything stood still. A key pressed during it was already down at the
banner's first pass, which counts as still held from the winning move (0040), so it did not skip. Changing a setting
wrote `benefactor.json` the same way.

## Fix

`src/port/file_writer.*` writes both files on a thread of its own, newest content first, into a partial file that then
replaces the old one. Leaving the game writes what is still waiting. In a browser the files are in memory and are
written at once.

The menu driver had the same wait of its own: it gave the game a file on that disk as its output, so a line of the log
held the game up. It now takes the output through a pipe.

Checked with a new profile on level 49, Space pressed 25 frames into the banner: 24 of 24 skipped it and no run stood
still, where the build before missed at least 9 of 24.
