#include "common/log.h"
#include "engine/hw_private.h"
#include "port/frame_accounting.h"
#include "runtime/guest_runtime.h"
#include <signal.h>
#include <unistd.h>
#ifdef _WIN32
#include <windows.h>
#endif

volatile uint32_t g_hw_last_read = 0; /* last hw register address read */

/* Beam-boundary accounting, reported by the watchdog. See hw_step_register_beam. */
volatile uint32_t g_hw_beam_crossed = 0;
volatile uint32_t g_hw_beam_taken = 0;
volatile uint32_t g_hw_beam_declined = 0;
volatile uint32_t g_hw_beam_declined_off_flow = 0;

/* Arm before stepping a single frame. A frame that never finishes is an infinite
 * loop (typically an interrupt/beam busy-wait that never gets satisfied), and
 * what shows it is how much the guest ran, not how long it took: a computer that
 * stalls for some seconds must not cost the player the game. The platform timer
 * looks once a second. When the guest has run far more than any frame needs, or
 * nothing at all has finished for `s_wd_seconds`, it reports the guest PC, the
 * loop the interpreter is circling, the last hardware register read, and the
 * recent call targets, then kills the app. */
static volatile const char *s_wd_what = NULL;
static volatile int s_wd_seconds = 0;
static volatile sig_atomic_t s_wd_armed = 0;
static volatile sig_atomic_t s_wd_ticks = 0;
static volatile uint64_t s_wd_start = 0; /* guest instructions when armed */

/* The longest honest frame, a level's load, was measured at 3.4 million. */
#define WD_INSTRUCTIONS_MAX 50000000
#define WD_TICK_SECONDS 1

#define WD_TRACE_DEPTH 64
#define WD_TRACE_PER_LINE 16
#define WD_CALLS_MAX 8

/* Report the retired-instruction ring oldest-first, in bounded chunks that fit
 * the signal-safe line buffer. A frame that never finishes is a loop, and the
 * ordered tail names every address in it — which a summary of distinct
 * addresses cannot, once the loop is longer than the summary. */
static void hw_watchdog_report_trace(void) {
    uint32_t trace[WD_TRACE_DEPTH];
    int traced = rt_insn_ring_snapshot(trace, (int)(sizeof trace / sizeof trace[0]));
    for (int first = 0; first < traced; first += WD_TRACE_PER_LINE) {
        int remaining = traced - first;
        int count = remaining < WD_TRACE_PER_LINE ? remaining : WD_TRACE_PER_LINE;
        benefactor_log_signal_hex("retired", &trace[first], (size_t)count);
    }
}

/* Everything the guest was doing, written with nothing but `write`. Shared with
 * the crash reporter: a frame that never finished and a frame that faulted are
 * answered by the same evidence, and there is no reason for one of them to be
 * told less than the other. */
void hw_report_guest_state(const char *why) {
    uint32_t cop = ((uint32_t)s_regs[0x080 >> 1] << 16) | s_regs[0x082 >> 1];
    const uint32_t values[] = {rt_get_pc(), rt_get_active_call_address(), g_hw_last_read, cop};
    benefactor_log_signal_hex(why ? why : "guest state", NULL, 0);
    benefactor_log_signal_hex("pc / call / last hw read / cop1lc", values,
                              sizeof values / sizeof values[0]);

    const uint32_t beam[] = {g_hw_beam_crossed, g_hw_beam_taken, g_hw_beam_declined,
                             (uint32_t)pc_running_owner()};
    benefactor_log_signal_hex("beam crossed / taken / declined, guest owner (0=flow,3=vbl,6=timer)",
                              beam, sizeof beam / sizeof beam[0]);

    hw_watchdog_report_trace();

    uint32_t calls[WD_CALLS_MAX];
    int call_count = rt_recent_snapshot(calls, (int)(sizeof calls / sizeof calls[0]));
    if (call_count > 0) {
        benefactor_log_signal_hex("recent guest calls", calls, (size_t)call_count);
    }
}

/* On the timer's own thread or in a signal: only reads, `write` and `alarm`. */
static void hw_watchdog_handler(int sig) {
    (void)sig;
    if (!s_wd_armed) {
        return; /* the frame finished while this was on its way */
    }
    const int ticks = s_wd_ticks + 1;
    s_wd_ticks = ticks;
    /* Signed: caught in the middle of a restart, the count can read as less than at the start. */
    const int64_t ran = (int64_t)(rt_get_executed_instructions() - s_wd_start);
    if (ran < WD_INSTRUCTIONS_MAX && ticks * WD_TICK_SECONDS < s_wd_seconds) {
#ifndef _WIN32
        alarm(WD_TICK_SECONDS);
#endif
        return;
    }
    hw_report_guest_state(s_wd_what ? (const char *)s_wd_what
                                    : "frame watchdog: frame never finished");
    _exit(2);
}
#ifdef _WIN32
static HANDLE s_wd_timer = NULL;
static VOID CALLBACK hw_watchdog_timer_callback(PVOID context, BOOLEAN timer_fired) {
    (void)context;
    (void)timer_fired;
    hw_watchdog_handler(0);
}
#endif

void hw_watchdog_arm(const char *what, int seconds) {
    s_wd_what = what;
    s_wd_seconds = seconds;
    s_wd_ticks = 0;
    s_wd_start = rt_get_executed_instructions();
    s_wd_armed = 1;
#ifdef _WIN32
    if (s_wd_timer != NULL) {
        DeleteTimerQueueTimer(NULL, s_wd_timer, INVALID_HANDLE_VALUE);
        s_wd_timer = NULL;
    }
    if (!CreateTimerQueueTimer(&s_wd_timer, NULL, hw_watchdog_timer_callback, NULL,
                               WD_TICK_SECONDS * 1000, WD_TICK_SECONDS * 1000, 0)) {
        s_wd_timer = NULL;
        return;
    }
#else
    static int inited = 0;
    if (!inited) {
        signal(SIGALRM, hw_watchdog_handler);
        inited = 1;
    }
#endif
#ifndef _WIN32
    alarm(WD_TICK_SECONDS);
#endif
}

void hw_watchdog_disarm(void) {
    s_wd_armed = 0;
#ifdef _WIN32
    if (s_wd_timer != NULL) {
        DeleteTimerQueueTimer(NULL, s_wd_timer, INVALID_HANDLE_VALUE);
        s_wd_timer = NULL;
    }
#else
    alarm(0);
#endif
}

/* Re-arm whatever was armed last, for its original budget. The debugger's pause
 * holds the frame open on purpose, and that is the one wait the watchdog must
 * not count: the caller disarms, holds, then re-arms through here so it does
 * not have to know what the frame was armed as. */
void hw_watchdog_rearm(void) {
    if (s_wd_what != NULL) {
        hw_watchdog_arm((const char *)s_wd_what, s_wd_seconds);
    }
}
