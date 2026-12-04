/* xsdk's xam.h as src/platform/xbox360/process.c uses it, for its host
 * test (test_xbox360.c): the launch data's limit and the two calls, which
 * the test defines -- a launch recorded, not made, and launch data it gives.
 * The real one is xsdk's include/xsdk/xam.h. */
#ifndef DXL_TEST_XSDK_XAM_H
#define DXL_TEST_XSDK_XAM_H

#include <stddef.h>

enum {
    XSDK_LAUNCH_DATA_MAX_BYTES = 1020,
};

int    xsdk_launch(const char *path, const void *data, size_t size_bytes);
size_t xsdk_launch_data(void *buffer, size_t size_bytes);

#endif
