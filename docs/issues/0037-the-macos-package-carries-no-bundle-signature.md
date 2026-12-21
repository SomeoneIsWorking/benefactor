---
id: 37
title: The macOS package carries no bundle signature
status: resolved
symptom: Found 2026-12-21 (Mac) while installing v0.5.2: `codesign -v` on the released Benefactor.app says "code has no resources but signature indicates they must be present"
tags: release,macos
created: 2026-12-21
updated: 2026-12-21
---

## What is known

- `Benefactor-macos-arm64.zip` from v0.5.2 (and every earlier release) holds an app whose only
  signature is the linker's ad-hoc one on `Contents/MacOS/Benefactor`: `Sealed Resources=none`,
  `Info.plist=not bound`.
- A bundle whose signature fails verification is reported by Gatekeeper as damaged when it was
  downloaded through a browser (quarantined), with no Open Anyway path, instead of the
  unidentified-developer prompt an intact ad-hoc signature gets.
- A copy installed without quarantine still runs.

## Cause

`tools/build_desktop.py:package_macos` zipped the bundle CMake installed without signing it, so
nothing sealed the resources or bound the Info.plist.

## Fix

`sign_macos_bundle` in `tools/build_desktop.py` ad-hoc signs the whole bundle and checks it with
`codesign --verify --strict` before the zip is written; packaging stops if the check fails.

Shown 2026-12-21 on the Mac: the v0.5.2 app put through `package_macos` gives a zip whose
extracted app passes `codesign --verify --strict --deep`, with `Sealed Resources version=2` and
`Info.plist entries=14`.
