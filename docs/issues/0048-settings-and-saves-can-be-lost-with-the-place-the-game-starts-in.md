---
id: 48
title: Settings and progress depend on the folder the game is started from
status: resolved
symptom: Settings and progress are read from the current folder. A packaged game started from another folder, or one it cannot write to (a macOS app starts in `/`), does not keep them. In the browser nothing survives a reload.
state_items: S018
tags: config,profile,packaging,web
created: 2026-12-22
updated: 2026-12-22
---

## Cause

`benefactor.json` and `profile.json` were opened by bare name. In the browser every file was in memory.

## Fix

`pc_user_file` (`src/port/user_files.h`) gives the user-data directory for settings, progress and saved
states. A file already in the current folder is still used there. In the browser that directory is kept in
IndexedDB (`platforms/web/saved_files.js`).

Shown on Linux: started from an empty folder, a changed setting and a saved state land in the user-data
directory and nothing is left in the folder. In the browser: a saved state is there after a reload.
