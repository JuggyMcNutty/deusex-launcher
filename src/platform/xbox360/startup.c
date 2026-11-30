/* A start on the Xbox 360: nothing ends a title from outside but the
 * console's own (the Guide's dashboard, a reboot), which ends it without a
 * word, so there is nothing to hook; and SDL's driver is the port's own,
 * one window the screen (ports/xbox360/sdl3).
 *
 * The driver reaches vulkan4xenon by a weak symbol, which brings none of
 * the library's objects into the title: SDL's Vulkan renderer, which draws
 * the launcher's pages (port.cmake), would find none and SDL fall back to
 * its software renderer. A strong reference here links it in.
 */
#include "platform/startup.h"

typedef void (*dxl_vk_proc)(void);
extern dxl_vk_proc v4x_vkGetInstanceProcAddr(void *instance, const char *name);
dxl_vk_proc (*volatile dxl_vulkan4xenon)(void *, const char *) = v4x_vkGetInstanceProcAddr;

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
