---
id: 34
title: The macOS disk chooser freezes the setup screen
status: resolved
symptom: On macOS, clicking the setup screen's button to choose the disks freezes the app.
tags: setup,macos,desktop
created: 2026-12-15
updated: 2026-12-15
---

## Report

GitHub issue #1 (RussDCA): v0.5.0 installed through Quiver Launcher on an Apple Silicon
M4 Mac mini; clicking the button to select the disks freezes the app. The user confirmed
it on their Mac on 2026-12-15: it freezes on the click.

## Cause

Two faults stacked:

- `CMakeLists.txt` gave the macOS bundle no `CFBundleIdentifier`. Without one,
  `NSOpenPanel runModal` (what `SDL_ShowOpenFileDialog` runs with no parent window) answers
  "cancelled" in about 200 ms and never shows a panel. A bare SDL probe showed the panel;
  the same probe inside a bundle with the shipped `Info.plist` answered cancelled at once.
- `src/platform/setup_flow.cpp:SetupFlow::step` called the platform picker while holding
  `pending_mutex`, and the chooser's answer goes back through `SetupFlow::deliver`, which takes
  the same mutex on the same thread. A `sample` of the frozen build showed the main thread in
  `request_selection` -> `deliver` -> `std::mutex::lock` under `SetupFlow::step`. The instant
  cancel from the first fault is what turned this into a freeze on the click itself.

## Fix

- The bundle carries `io.github.SomeoneIsWorking.benefactor`, its name and the version.
- `step` marks the picker active under the lock and calls the picker unlocked.
- `desktop_setup.cpp` logs the chooser's answer: the SDL error, or how many files came back.
- `tests/test_setup_flow.cpp` (CTest `benefactor_setup_flow`) drives Browse through the
  shipping flow on an offscreen screen with a picker that answers before returning: it passes
  with the fix and times out without it.

Proved on the user's Mac on 2026-12-15: the picker opened, the user chose the three disks,
"the file chooser returned 3 file(s)", the set was accepted and the game booted ("Works fine now").
