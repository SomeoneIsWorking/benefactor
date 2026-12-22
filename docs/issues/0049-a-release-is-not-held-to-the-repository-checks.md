---
id: 49
title: A release is not held to the repository's checks
status: open
symptom: The release workflow's step "Verify qualification, inspect assets, and publish release" checks the tag, the commit, the pins and the packages. It never asks whether `tools.verify` passed. The workflow that runs it is started by hand.
state_items: S023
tags: release,tooling
created: 2026-12-22
updated: 2026-12-22
---

Tagging is done by hand, so running `tools.verify` first depends on whoever tags. v0.6.0 was tagged on a
commit where it had passed.

`tidy_cache.py release` (re-harness, `release` skill), run over everything changed since v0.5.4, passes 15 of 39
units. `tools.verify` lints a short list of files, so most of the rest are style findings in files never
linted before: 230 of about 330 are signed bitwise operations. The three analyzer findings were read and
cannot happen: a status line on a screen under 16 pixels wide, a false alarm on `isdigit`, and guest memory
that is always allocated.

To do before the next release: a tool that runs both checks and only then tags, the findings fixed or the
rule set decided per file kind, and the workflow step named for what it does.
