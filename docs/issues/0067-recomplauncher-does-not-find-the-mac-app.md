---
id: 67
title: RecompLauncher does not find the app in the Mac download
status: resolved
symptom: RecompLauncher's setup check of v0.8.0, 2026-12-23, says Benefactor.app is not in Benefactor-macos-arm64.zip and that it could not start it.
state_items: S032
tags: packaging,macos,launcher
created: 2026-12-23
updated: 2026-12-23
---

## Cause

`package_macos` in `tools/build_desktop.py` wrote only the bundle's files into the ZIP. There was no
entry for the folder `Benefactor.app/` itself, and the profile names that folder as the program. Another port's
Mac ZIP that has the folder entries passes the same check.

## Fix

The ZIP has an entry for every folder of the bundle, and `tools/publish_release.py` refuses one without it. The
executable keeps its mode. RecompLauncher's check passes on the ZIP published with v0.8.1.

The same check then turned down the Linux AppImage. The launcher unpacks an AppImage and starts its `AppRun`, so the
profile now names `AppRun` as well. The profile also asked for glibc 2.38 where the AppImage needs 2.35. Both changes
go out with the next release.
