---
id: 75
title: Releases are built on the user's own computers, not by GitHub
status: planned
created: 2026-12-24
---

## What is wanted

Asked on 2026-12-24 why GitHub builds the packages. The shared release rules say since 2026-11-20 that Linux and Windows
packages are built on the user's Linux computers and the macOS app on the user's Mac. Benefactor still builds all of
them in `.github/workflows/release.yml`, and a release waits for that, or fails with it, after it was tagged.

## Design

- Linux, Windows and the browser copy: built by `tools.release` on this PC from a clean checkout of the tagged commit,
  through self-update's `release_signing.py build`, and signed with `--built-here`. The AppImage needs glibc 2.35 or
  older, so it is built in the shared Ubuntu 22.04 image.
- macOS: built on the user's Mac by its session. It has to say how that file is vouched for: the signing tool knows
  files built on this PC and files GitHub attests, not files from another computer.
- Android: the key that signs the published app is known to exist only among the repository's GitHub secrets, which
  cannot be read back. Until the user has a copy of it, GitHub has to sign this package; another key would make
  every installed copy refuse the update.

## Progress

- [x] `cut` builds the Android package as it is released, so that a fault Android's own checks find stops it before
  the tag. Version 0.10.0 was tagged and never published because of one.
- [ ] Linux, Windows and the browser copy.
- [ ] macOS.
- [ ] Android.
