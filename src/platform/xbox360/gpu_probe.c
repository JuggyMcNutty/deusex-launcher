/* The Xbox 360's GPU, without a probe: one, Xenos, its Vulkan
 * vulkan4xenon's, a Vulkan 1.0 of its own the engine links in; no OpenGL of
 * any kind, and no CPU's drivers. The engine's Vulkan device draws there,
 * its software device the fallback (DXEngine's docs/ENGINE.md).
 */
#include "platform/gpu_probe.h"

#include <stdio.h>
#include <string.h>

int dxl_gpu_probe_run(dxl_gpu_probe *out, int timeout_ms) {
    (void)timeout_ms;
    memset(out, 0, sizeof *out);
    out->probed = 1;
    out->vulkan = 1;
    snprintf(out->vulkan_device, sizeof out->vulkan_device, "Xenos (vulkan4xenon)");
    snprintf(out->vulkan_version, sizeof out->vulkan_version, "1.0");
    dxl_gpu_probe_add_gpu(out, out->vulkan_device);
    return 0;
}
