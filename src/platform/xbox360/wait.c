/* Waiting on the Xbox 360: each wake a flag, set by another thread (no
 * signals reach a title), the wait sleeping on one condition all the wakes
 * share; no instance's line, the console giving no second start a channel
 * (platform/xbox360/instance.c).
 */
#include "platform/wait.h"

#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <time.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;

struct dxl_wake {
    int set;
};

dxl_wake *dxl_wake_new(void) { return calloc(1, sizeof(dxl_wake)); }

void dxl_wake_free(dxl_wake *w) { free(w); }

void dxl_wake_set(dxl_wake *w) {
    if (!w) return;
    pthread_mutex_lock(&lock);
    w->set = 1;
    pthread_cond_broadcast(&changed);
    pthread_mutex_unlock(&lock);
}

void dxl_wake_clear(dxl_wake *w) {
    if (!w) return;
    pthread_mutex_lock(&lock);
    w->set = 0;
    pthread_mutex_unlock(&lock);
}

static int set_bits(dxl_wake *const *wakes, int n) {
    int bits = 0;
    for (int i = 0; i < n; i++)
        if (wakes[i] && wakes[i]->set) bits |= 1 << i;
    return bits;
}

int dxl_wait(dxl_wake *const *wakes, int n, dxl_instance *inst, int ms) {
    (void)inst;
    struct timespec until;
    if (ms >= 0) {
        clock_gettime(CLOCK_REALTIME, &until);
        until.tv_sec += ms / 1000;
        until.tv_nsec += (long)(ms % 1000) * 1000000L;
        if (until.tv_nsec >= 1000000000L) {
            until.tv_sec++;
            until.tv_nsec -= 1000000000L;
        }
    }
    pthread_mutex_lock(&lock);
    int bits = set_bits(wakes, n);
    while (!bits) {
        int rc = ms < 0 ? pthread_cond_wait(&changed, &lock) : pthread_cond_timedwait(&changed, &lock, &until);
        bits = set_bits(wakes, n);
        if (rc == ETIMEDOUT) break;
        if (rc != 0 && !bits) {
            /* It cannot wait (xsdk's condition not made): -1, not a loop
             * that turns for ever */
            pthread_mutex_unlock(&lock);
            return -1;
        }
    }
    pthread_mutex_unlock(&lock);
    return bits;
}
