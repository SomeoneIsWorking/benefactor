---
id: 48
title: Settings and progress depend on the folder the game is started from
status: open
symptom: Settings and progress are read from the current folder. A packaged game started from another folder, or one it cannot write to (a macOS app starts in `/`), does not keep them. In the browser nothing survives a reload.
state_items: S018
tags: config,profile,packaging,web
created: 2026-12-22
updated: 2026-12-22
---

Found by reading, not yet reproduced in a package. `src/port/config.c` opens `benefactor.json` and
`src/port/profile.c` its profile by bare name. Save states already use the user-data directory. In the
browser every file is in memory; persistent storage (IDBFS or OPFS) is not set up.

Existing files next to the disks must keep working.
