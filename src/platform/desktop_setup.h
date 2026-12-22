#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Resolve the persisted desktop disk set or show the SDL3 native setup flow. With
 * may_ask 0 nothing is shown: a run nobody watches fails with the reason in the log.
 * The returned paths remain valid until the next call in this process. */
int desktop_setup_disks(const char **disks, int capacity, int may_ask);

/* The disks named on the command line (--disk1= to --disk3=), checked and put in
 * order, whichever file was given for which. 0 unless they are the three disks. */
int desktop_named_disks(const char *const *named, const char **disks);

#ifdef __cplusplus
}
#endif
