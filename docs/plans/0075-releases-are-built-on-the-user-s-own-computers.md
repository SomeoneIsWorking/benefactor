---
id: 75
title: Releases are built on the user's own computers, not by GitHub
status: in-progress
created: 2026-12-24
---

## What is wanted

Asked on 2026-12-24 why GitHub builds the packages. The shared release rules say since 2026-11-20 that Linux and Windows
packages are built on the user's Linux computers and the macOS app on the user's Mac. Benefactor still builds all of
them in `.github/workflows/release.yml`, and a release waits for that, or fails with it, after it was tagged.

## Design

- Linux, Windows and the browser copy: `tools.release cut` commits the version, clones that commit with the shared code
  at its pins, and builds there through self-update's `release_signing.py build`, which records what it made. It does so
  on this PC, or on another of the maintainer's Linux computers (`--builder`), from where the files come with their
  records over ssh. The two packages are played here, and only then is the commit pushed and tagged; when anything fails
  before that, the version's commit is taken back. `check` signs exactly these files with `--built-here`.
- The AppImage needs no container for its glibc: target-platform's compiler builds against Ubuntu 22.04's libraries.
- The record finds mistakes. It protects nobody from someone who controls one of these computers.
- macOS: built on the user's Mac from a clone of the tag (`tools.release_build --macos-key`). This PC cannot reach the
  Mac, so the Mac signs the build's record with an SSH key made for this alone and sends both; `check` takes them only with a signature
  by the one public key kept here for it (`~/.config/port-signing/mac.builder`). When the Mac is not to be had,
  `check --macos-from github` runs the workflow for that package, and GitHub's attestation vouches for it.
- Android: built and signed where `cut` runs. The key of the published app was only among the repository's GitHub
  secrets until 2026-12-24, when the user agreed to have it copied to this PC: a one-time job encrypted it to a key made
  here, and its run, file and branch were deleted. Its certificate is the published app's. It lies outside every
  repository, readable by the user's account alone.
- A tag starts nothing on GitHub. The workflow stays for a macOS package without the Mac, and as the list of pins.

## Progress

- [x] The Android package is built as it is released before the tag, so that a fault Android's own checks find stops the
  release. Version 0.10.0 was tagged and never published because of one.
- [x] Linux, Windows and the browser copy are built this way; the workflow no longer makes them. On 2026-12-24 a second
  Linux computer built all three. The AppImage and, under Wine, the Windows package played 12 levels and the ending; the
  browser copy reached the first level in Chrome with the disks. The files were signed with a throwaway key.
- [ ] A release made this way.
- [x] macOS: built on the Mac from a clone of `a2c8ca6` on 2026-12-24 and sent here with its record, signed by a key that
  the Mac holds for this alone. This PC took it and signed it with a throwaway key. It has the same files as 0.10.1's.
- [ ] `check --macos-from github`, for when the Mac is off, has not been run.
- [x] Android: built here on 2026-12-24 with the copied key. The package has the published app's signer and the same files
  as 0.10.1's; it was not installed on a phone.
