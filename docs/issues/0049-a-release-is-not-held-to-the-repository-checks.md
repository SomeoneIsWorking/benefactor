---
id: 49
title: A release is not held to the repository's checks
status: resolved
symptom: The release workflow's step "Verify qualification, inspect assets, and publish release" checks the tag, the commit, the pins and the packages. It never asks whether `tools.verify` passed. The workflow that runs it is started by hand.
state_items: S023
tags: release,tooling
created: 2026-12-22
updated: 2026-12-22
---

## Root cause

Tagging was done by hand, so the checks depended on whoever tagged. The same gap let v0.6.5 be tested against
newer shared code than it was built from: the workflow pinned an older `lucent`, whose folder rule differs, and
the released game ignored the settings RecompLauncher writes (plan 0057).

## Fix

`tools/release.py` makes every release. `cut` refuses unless the checkout is clean and on `origin/main` and the
shared checkouts are at the revisions the workflow pins; it then builds, runs `tools.verify` and a play soak, and
only then tags. `check` tries the finished packages: sums, launcher profile, the launcher's settings file, and a
soak on the AppImage. `web` publishes the browser copy (issue 0033).

`tools.verify` lints a chosen list of files; the wider lint is in `docs/caveats.md`.
