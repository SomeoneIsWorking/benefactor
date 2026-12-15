---
id: 36
title: The update check fails on GitHub's rate limit and the banner hides why
status: resolved
symptom: The user, 2026-12-15 (Mac), a screenshot of the in-game banner: "UPDATE CHECK FAILED: THE RELEASE SERVICE REFUSED THE ..."
tags: update,ui
created: 2026-12-15
updated: 2026-12-15
---

## What is known

- The running build was `build/soak/Benefactor.app` (desktop, libcurl transport).
- `https://api.github.com/repos/SomeoneIsWorking/benefactor/releases/latest` answered 403 to the
  same request from the same Mac: "API rate limit exceeded for <address>", `x-ratelimit-remaining: 0`.
  GitHub allows 60 unauthenticated requests an hour per address, shared by every program on the network.
- `src/platform/curl_update.cpp:run_check` (and `winhttp_update.cpp`) turn any non-200 status into
  "the release service refused the request", dropping the status and GitHub's reason.
- The banner cuts the line at its width, so even that message is lost after "REFUSED THE".

## Cause

`src/platform/curl_update.cpp:run_check`, `winhttp_update.cpp`, `platforms/web/release_check.js`
and `BenefactorActivity.checkForBenefactorUpdates` each turned a non-200 answer into the same
"the release service refused the request", so GitHub's rate limit read as a broken service, and
`src/port/pause_menu_draw.c:draw_update_status` cut the line at the screen's width.

## Fix

- `pc_update_report_refused(status)` in `src/port/update_check.cpp` is the one place a status gets
  its meaning: 403 and 429 read "GitHub's hourly limit for this network is used up, try again
  later", anything else "GitHub answered HTTP n". All four transports hand it the status
  (`benefactor_web_update_refused` for the page, `nativeUpdateRefused` for Android).
- The status line wraps at a word onto a second line; only a reason longer than two lines is cut.
- `tests/test_update_policy.cpp` covers 403, 429 and another status; `tests/web_release_check.test.mjs`
  checks the page hands over the status through an exported function.

Shown 2026-12-15 on the Mac while GitHub was refusing this address: the hidden build's pause
menu (4:3, `/fb.ppm`) read "UPDATE CHECK FAILED: GITHUB'S HOURLY LIMIT FOR THIS / NETWORK IS
USED UP, TRY AGAIN LATER" on two lines. The Android and Windows transports were changed but not
built here.
