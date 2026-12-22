---
id: 62
title: On Windows no release got as far as the game, and the setup did not say why it refused files
status: resolved
symptom: A player on Windows 11 could not set up v0.5.1 with any disk files, renamed or not. Reported 2026-12-22 through Quiver.
state_items: S036
tags: setup,disks,windows
created: 2026-12-22
updated: 2026-12-22
---

## Root causes

1. **Every Windows release from v0.5.1 to v0.7.1 stopped right after starting**. Tried
   under Wine: v0.5.1, v0.6.4, v0.6.8 and v0.7.1. Each said "guest jumped into
   the exception vector table (pc=$000000)" at the first `jsr 0(a5)`. The 68000's registers are a thread-local
   struct (`extern _Thread_local struct regstruct regs`). In the code MSYS2's GCC 16.2.0-7 makes, a pointer into
   such an array that is then indexed, `(regs.regs + 8)[n]`, points into the program's blank template
   (`.refptr.regs`) and not the thread's copy, so every address register taken by number reads as 0
   (reduced to one line in target-platform's README, `b3c505c`). The same source built with
   llvm-mingw runs. Fedora's MinGW GCC 15.2.1 and 16.2.1 builds run too, but they keep thread-locals in another way
   (emulated TLS), so they do not tell whether the fault is GCC's own or MSYS2's. Only v0.5.1
   had been started under Wine when it came out, and no check looked for the game itself.
2. Up to v0.6.6 the setup screen looked for a font only where Linux and macOS keep theirs, found none on Windows and
   never opened. setup-ui `068d38d` looks in Windows' folder; v0.6.8 is the first release with it.
3. A disk was recognised only under the exact name `Disk.1`, `Disk.2` or `Disk.3`, alone or in a ZIP.
4. A refused file was named in the log and not on the screen. A refused set said "wrong size" or "does not match"
   without saying what the file was or what is needed. After a refused ZIP, single files were refused too.
5. On Windows the program read folder names in the system's code page and took them for UTF-8. With an accent in the
   user's own name it crashed at start ("Cannot convert character sequence", v0.7.1 under Wine with a user named
   René), before any setup screen.

## Fix

- The Windows package is built on Linux with target-platform's llvm-mingw, in CI and here (`tools/build_desktop.py`).
- No release is tagged, and none is called checked, until the Windows package has played twelve levels, the ending
  and a start by users named René and Łukasz with their disks in folders of those names (`tools/release.py`).
  This runs under Wine. Nothing has been run on Windows itself.
- A window or a renderer that cannot be opened is said in the log as an error. When the setup screen cannot open,
  a message box says why; the program closed silently before.
- A disk is known by its contents (`identify_disk`), whatever its name, also inside a ZIP with other files.
- The screen says what a refused file is (ADF, IPF, DMS, LHA, 7z, RAR, an altered disk, ...) and what is needed, in red.
- Files dropped on the window are taken like chosen ones (setup-ui `f6d3e6d`).
- The Windows program declares UTF-8 as its code page (`platforms/windows/benefactor.manifest`).
- The screen and the README say what the files are and how to make them, with each disk's CRC. A disk of the right
  size and other contents is refused with its own CRC.

Only the three known contents are accepted. Other forms of the same disks are a plan of their own.

## Shown

Under Wine 2026-12-22, as a user named Łukasz: three renamed disk files in a folder of that name, taken through the
Windows file chooser, are accepted and the game starts. Twelve levels and the ending play. v0.7.1 fails the same check.
