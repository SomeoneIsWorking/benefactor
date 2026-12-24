---
id: 73
title: The game installs its own new versions
status: in-progress
created: 2026-12-23
---

## What is wanted

Asked on 2026-12-23: the menu said that a new version existed, and could do nothing about it. The player presses once,
and the game downloads the new version, checks it, replaces itself and starts again. Never while a level is running,
never without that press, and saves, settings and the game's disks stay as they are.

## Design

The work is done by the shared [self-update](https://github.com/SomeoneIsWorking/self-update) module; its plan 0001 says
how a copy is replaced, what is signed, and what that does not protect against. Here:

- `src/platform/game_update.cpp` gives it Benefactor's names and keys; `port/update.h` is what the menus see.
- OPTIONS has an UPDATES page: the notes in short, one row that acts (check, update, restart), and whether to look once
  a day. The row waits while a level is running. The main menu says in one line that a version is out.
- When the player stays on the page, the game restarts by itself once the new version is ready. Whoever leaves the page
  meanwhile finds RESTART there.
- A check that fails at the start is only logged.
- Only packages built with `--release` replace themselves. Copies that a launcher, Quiver, Flatpak or Snap looks after,
  a folder that cannot be written and a developer build say why they do not.
- The release page's packages are signed by `tools.release check` on the maintainer's computer, after GitHub's
  attestation confirms that the tag's run built them.
- The browser build always is the newest, so it has none of this.

## Progress

- [x] Linux and Windows, updated by `tools/update_check.py` with real packages (Windows under Wine).
- [x] The first release with it: 0.9.0, signed after the attestation check. A Linux and a Windows package marked 0.8.9
  with the real keys updated themselves to it from the release page (2026-12-23, Windows under Wine).
- [x] macOS: the game's own app went from a test version to the next one on a Mac, with `tools/update_check.py`.
- [x] Android, through the system's installer. On an Android 17 phone the test copy downloaded and checked the newer
  one and replaced itself with it on 2026-12-24; settings and disks were unchanged. Saying no, to the system or to
  Google Play Protect, left the game running with TRY AGAIN. Play Protect asks about an app it has not seen; its
  "Install without scanning" takes no tap sent over adb, so this step needs a finger on the phone.
- [x] The test channel no longer answers while the game is taken down, which crashed the old version as it closed. Only
  runs with the channel on were touched by it.
- [x] 0.10.1 is the first release with it on macOS and Android. The public 0.9.0 packages for Linux and Windows (Wine) replaced themselves with it from
  the release page.
- [x] Looking for a newer version takes none of the 60 requests an hour that GitHub's API gives a whole network, as
  long as nothing is newer (self-update 9bb7015): the signed list on the release page is read first. Three checks by
  0.10.1's version number against the public page used none, one by 0.9.0's used one (2026-12-24). It reaches players
  with the release after 0.10.1.
- [ ] A Mac app and an Android app that update themselves from the release page: possible from the release after 0.10.1.
