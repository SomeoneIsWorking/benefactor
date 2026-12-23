---
id: 76
title: A release does not run the shared clang-tidy check, which the older C code does not pass
status: open
symptom: tools.release cut tags without re-harness's `tidy_cache.py release`
state_items: [S028]
tags: [release, lint]
created: 2026-12-24
updated: 2026-12-24
---

The shared release rules ask a release built on the maintainer's computers to pass `tidy_cache.py release REPO -p BUILD`
over the sources changed since the last tag, with the static analyzer. `tools.release cut` does not call it.

On the 21 sources changed between v0.8.4 and 2026-12-24 (some of them moved away since), `src/main.c`,
`src/port/game_loop.c`, `src/port/pause_menu.c`, `src/port/level_select_ui.c` and a few C++ files break the rules of
`.clang-tidy`: `atoi`, signed operands of bit operators, `switch` without `default`, declarations twice,
`s_harness_mode` set and never read. The first 30 kinds of finding held none of the static analyzer. A release that
touches such a file would be refused until the whole file is clean.

To do: clean these files, or agree on the rules that apply to the C taken over from the engine; then call the check in
`cut` through `tools/harness_tools.py`.
