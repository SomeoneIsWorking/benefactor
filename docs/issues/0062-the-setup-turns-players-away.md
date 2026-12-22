---
id: 62
title: The setup turned players away without saying why
status: investigating
symptom: A player on Windows 11 could not set up v0.5.1 with any disk files, renamed or not. Reported 2026-12-22 through Quiver.
state_items: S036
tags: setup,disks,windows
created: 2026-12-22
updated: 2026-12-22
---

## Root causes

1. Up to v0.6.6 the setup screen looked for a font only where Linux and macOS keep theirs, found none on Windows and
   never opened. setup-ui `068d38d` looks in Windows' folder; v0.6.8 is the first release with it.
2. A disk was recognised only under the exact name `Disk.1`, `Disk.2` or `Disk.3`, alone or in a ZIP.
3. A refused file was named in the log and not on the screen. A refused set said "wrong size" or "does not match"
   without saying what the file was or what is needed. After a refused ZIP, single files were refused too.
4. On Windows the program read folder names in the system's code page and took them for UTF-8. With an accent in the
   user's own name it crashed at start ("Cannot convert character sequence", v0.7.1 under Wine with a user named
   René), before any setup screen.

## Fix

- A disk is known by its contents (`identify_disk`), whatever its name, also inside a ZIP with other files.
- The screen says what a refused file is (ADF, IPF, DMS, LHA, 7z, RAR, an altered disk, ...) and what is needed, in red.
- Files dropped on the window are taken like chosen ones (setup-ui `f6d3e6d`).
- The Windows program declares UTF-8 as its code page (`platforms/windows/benefactor.manifest`).
- The screen and the README say what the files are and how to make them.

Only the three known contents are accepted. Other forms of the same disks are a plan of their own.
