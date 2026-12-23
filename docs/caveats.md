# Caveats

Known limits of what ships.

- 2026-12-22: `tools.verify` runs clang-tidy over a chosen list of files. Over everything changed since v0.5.4,
  re-harness `tidy_cache.py release` passed 15 of 39 units; about 230 of the 330 findings were signed bitwise
  operations, and the three analyzer findings were read and cannot happen. Lifted by deciding the rules per kind
  of file and widening the list.
- 2026-12-23: saving a state writes its file on the game's own thread, so on a slow or nearly full disk the game can
  stand still for a moment at the save key. Settings and progress no longer do (0070). Lifted by handing the finished
  bytes to `FileWriter` and showing STATE SAVED when it reports.
