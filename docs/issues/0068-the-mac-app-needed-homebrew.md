---
id: 68
title: The Mac app starts only where Homebrew's FreeType is installed
status: resolved
symptom: On a Mac without Homebrew, v0.8.1 ends at once with "Library not loaded: /opt/homebrew/opt/freetype/lib/libfreetype.6.dylib". Found 2026-12-23 by our own check on a Mac; v0.5.3 has the same link.
state_items: S027, S032
tags: packaging,macos
created: 2026-12-23
updated: 2026-12-23
---

## Cause

setup-ui takes the FreeType that CMake finds. The hosted Mac has Homebrew's, so the program was linked to that file by
its full path and the app did not carry it. Nothing looked at what the finished program needs. It was also built for
the build machine's macOS 15, which neither `Info.plist` nor the README said.

## Fix

- The Mac build takes static SDL3 and FreeType from target-platform, built for macOS 13.3, as the Windows and Linux
  packages do.
- `tools/check_macos_app.py` refuses an app with a library outside macOS and the app, writes the oldest macOS the
  program was built for into `Info.plist`, and refuses one newer than `recomplauncher.json` promises. It then starts
  the finished app once.
- With `--hidden` or `--headless` and no disks the game showed its setup window or a message box. It now ends with
  exit code 1 and the reason in the log.
- The setup opens video only when it is about to show something, so the reason stays right without a display.

Fixed in v0.8.2. The published Mac ZIP was checked on 2026-12-23 on an Apple M2 with Homebrew hidden: only macOS
libraries, the reason and exit code 1 without disks, and level 5 played at 50.0 fps in a hidden window. The setup
screen in a visible window has not been looked at on a Mac.
