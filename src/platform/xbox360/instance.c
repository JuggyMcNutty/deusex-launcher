/* The Xbox 360 runs one title at a time: the launcher is the only one there
 * while it runs, and the game runs with no launcher beside it (the engine's
 * own title, platform/xbox360/process.c). The mark is the launcher's alone,
 * no other launcher is ever running, and no second start can hand a command
 * line over: there is no channel.
 */
#include "platform/instance.h"

#include <stdlib.h>

struct dxl_instance {
    int locked;
};

dxl_instance *dxl_instance_acquire(const char *id) {
    (void)id;
    dxl_instance *inst = calloc(1, sizeof *inst);
    if (inst) inst->locked = 1;
    return inst;
}

dxl_instance *dxl_instance_acquire_lock(const char *id) { return dxl_instance_acquire(id); }

void dxl_instance_release(dxl_instance *inst) { free(inst); }

int dxl_instance_other_running(const dxl_instance *inst, const char *id) {
    (void)inst;
    (void)id;
    return 0;
}

int dxl_instance_game_playing(const char *id) {
    (void)id;
    return 0;
}

int dxl_instance_forward(const char *id, const char *message, int timeout_ms, dxl_err *err) {
    (void)id;
    (void)message;
    (void)timeout_ms;
    dxl_err_set(err, "no other launcher runs on the console");
    return -1;
}

int dxl_instance_poll(dxl_instance *inst, char *buf, size_t size) {
    (void)inst;
    (void)buf;
    (void)size;
    return 0;
}

int dxl_instance_listens(const dxl_instance *inst) {
    (void)inst;
    return 0;
}

int dxl_instance_locked(const dxl_instance *inst) { return inst && inst->locked; }
