/* A start on the Xbox 360: nothing ends a title from outside but the
 * console's own (the Guide's dashboard, a reboot), which ends it without a
 * word, so there is nothing to hook; and SDL's driver is the port's own,
 * one window the screen (ports/xbox360/sdl3).
 */
#include "platform/startup.h"

void dxl_startup(atomic_int *stop, void (*wake)(void)) {
    (void)stop;
    (void)wake;
}

void dxl_startup_ended(void) {}

int dxl_startup_x11_first(const char *libdecor, int (*decorates)(void)) {
    (void)libdecor;
    (void)decorates;
    return 0;
}
