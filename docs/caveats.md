# Caveats

Known limits of what ships.

- 2026-12-22: `tools.verify` runs clang-tidy over a chosen list of files. Over everything changed since v0.5.4,
  re-harness `tidy_cache.py release` passed 15 of 39 units; about 230 of the 330 findings were signed bitwise
  operations, and the three analyzer findings were read and cannot happen. Lifted by deciding the rules per kind
  of file and widening the list.
