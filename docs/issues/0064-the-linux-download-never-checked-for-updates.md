---
id: 64
title: The Linux download never checked for updates and did not start on older systems
status: resolved
symptom: The published AppImages needed glibc 2.38, and their update check always said it could not run. Found 2026-12-22 in v0.7.2.
state_items: S033, S034
tags: linux,packaging,updates
created: 2026-12-22
updated: 2026-12-22
---

## Root cause

Both came from building on whatever the hosted machine had. Its glibc set the oldest system the program starts on. It
had no libcurl headers, so the build left the update check out and nothing failed.

## Fix

- The AppImage is built against Ubuntu 22.04's libraries with target-platform's `linux-release` toolchain, and
  `tools/build_appimage.py` refuses a program that needs more than glibc 2.35.
- libcurl is loaded from the system when the check runs (`src/platform/curl_update.cpp`), so no build can lack it.
- SDL is packed beside the program, and a program that needs any other library than a basic system has is refused.

## Shown

2026-12-22, the staged package on Ubuntu 22.04: a level's card in a window, and `UP TO DATE` once libcurl is installed;
without libcurl the check says that the system has none.
