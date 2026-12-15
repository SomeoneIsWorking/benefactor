---
id: 36
title: The update check fails on GitHub's rate limit and the banner hides why
status: investigating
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
