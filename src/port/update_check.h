/* update_check.h — "is there a newer release than this build?" for a host that can
 * only ask, which today is Android.
 *
 * The host fetches the latest release and reports its tag; this decides what the
 * answer means and is the update.h the menus see. Nothing here blocks or performs
 * I/O. A check that could not run never looks like "up to date". */
#pragma once

#include "port/update.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The host's request is in flight. With `quiet` a failure is only logged: the
 * player did not ask. */
void pc_update_begin_checking(int quiet);

/* A host fetch finished. `tag` is the release tag when it succeeded (NULL on
 * failure), `error` is a short reason otherwise (NULL on success). An unparsable
 * tag is a failure, not an update. May be called from any thread: it stores the
 * result for pc_update_tick(). */
void pc_update_report(const char *tag, const char *error);

/* The release service answered with HTTP `status` instead of the release. The
 * one place a status gets its meaning: 403 and 429 are GitHub's per-address
 * limit on unauthenticated requests, which clears within the hour. Any thread. */
void pc_update_report_refused(int status);

/* The address to ask. */
const char *pc_update_release_url(void);

#ifdef __cplusplus
}
#endif
