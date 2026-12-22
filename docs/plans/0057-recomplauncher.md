---
id: 57
title: Benefactor in RecompLauncher
status: in-progress
created: 2026-12-22
---

## Request

2026-12-22: list Benefactor on RecompLauncher and make it fit the launcher. The website listing is handled
outside this repository; this plan is the game's part.

## Design

- `packaging/recomplauncher.json` is the profile: the three disks as inputs, the game's options, where saves
  are. The packagers put it at the top of the Windows and macOS zips and at the AppImage's root, and the
  publisher refuses a zip without it. Setting ids and the order of `saves` never change once released.
- The CRC32 values of the disks were taken from files that match this project's SHA-256 identities
  (`src/platform/disk_identity.cpp`).
- `--disk1=` to `--disk3=` name the disks. They are checked and may come in any order; wrong ones end the game
  with exit code 3, which the profile explains.
- `src/port/launcher_host.*` reads what the launcher says: its folder takes everything the game writes, no
  update check runs, and its full-screen view starts the game full screen.
- The packages install the game's own component, so the libraries' headers and archives stay out.

## Shown

On Linux, from an unpacked folder through `AppRun` with `APPIMAGE` unset: mixed-up disks play, two of the same
are refused, settings written beforehand are read, and settings, saved state and crash log land in the
launcher's folder with nothing of ours in the home directory. Without the launcher nothing changed. The profile
passes the launcher's schema.

The v0.6.5 packages carry the profile, but that build used the launcher's folder itself where the profile says
its `benefactor` subfolder, so it ignored the launcher's settings: it was built with an older `lucent` than the one
tested here. Fixed in v0.6.8 (v0.6.7 was tagged but its Windows build failed, so it was never published), and `tools.release check` now tries it on every release.

## Left

- Not tried in RecompLauncher itself, nor on Windows or a Mac.
- A tarball beside the AppImage, and a build for glibc 2.35 (now 2.38), would reach older systems.
