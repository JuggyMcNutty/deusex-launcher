/* SPDX-License-Identifier: Zlib
 *
 * The Xbox 360's SDL3 video driver, on xsdk, which SDL-xenon has none of.
 * Built into SDL3 as its private driver (sdl3.cmake), so SDL tries it first.
 *
 * One display, the console's 720p frame, 1280x720, which the console scales
 * to its output; every window that size and full screen
 * (VIDEO_DEVICE_CAPS_FULLSCREEN_ONLY).
 *
 * Vulkan is vulkan4xenon's, linked into the title, its entry points renamed
 * v4x_vk* (the port's deps): the driver hands SDL its vkGetInstanceProcAddr,
 * names VK_KHR_surface and VK_KHR_display, and makes a window's surface on the
 * display's first plane in its first mode. A title that links no
 * vulkan4xenon has no Vulkan here: its entry point is a weak symbol.
 *
 * SDL's software renderer draws through the framebuffer functions: each
 * update's surface is copied whole into the next front buffer of xsdk's 720p
 * display, tiled as the display reads it (xsdk's texture rows), its pixels'
 * bytes B, G, R, A. The display and xsdk's GPU layer are opened for that
 * alone, at a window's first framebuffer, and closed with it: a Vulkan device
 * takes the GPU for itself.
 *
 * There is no ShowWindow: SDL_ShowWindow then gives the window the keyboard
 * focus itself, without which SDL drops the pads' events. The pads are
 * SDL-xenon's joystick driver's; this driver reads no input. */
#include "SDL_internal.h"

#ifdef SDL_VIDEO_DRIVER_PRIVATE

#include "video/SDL_sysvideo.h"
#include "SDL_properties_c.h"
#define VK_NO_PROTOTYPES
#include "video/khronos/vulkan/vulkan.h"

#include <xsdk/gpu.h>
#include <xsdk/present.h>
#include <xsdk/texture.h>

#define XENON_WIDTH 1280
#define XENON_HEIGHT 720
#define XENON_SURFACE "SDL.internal.window.surface"
#define XENON_FRAME_TIMEOUT_MS 5000
// A development aid: twice a second the events' pump looks for
// XENON_SHOT_REQUEST beside the title and, when it is there, saves the
// window's framebuffer as last drawn as XENON_SHOT and removes the request
// -- what xsdk's present shows reaching no screenshot of xbdm's (README.md,
// Gotchas), and a page that waits drawing no frame to look in
#define XENON_SHOT_EVERY_MS 500
#define XENON_SHOT_REQUEST "game:/shot.request"
#define XENON_SHOT "game:/shot.bmp"

// vulkan4xenon's, renamed by the port's build; absent from a title that links none
extern VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL v4x_vkGetInstanceProcAddr(VkInstance instance, const char *pName)
    __attribute__((weak));

struct SDL_VideoData
{
    bool presenting;   // xsdk's GPU layer and display open, for the software renderer
    uint32_t width;    // the front buffers' size, which xsdk_present_open gives
    uint32_t height;
    Uint32 *row;       // a row of the surface with its bytes in the display's order
    SDL_Surface *shown; // the window's framebuffer, which a shot saves
    Uint64 looked;     // when the shot's request was last looked for
};

static bool XENON_VideoInit(SDL_VideoDevice *_this)
{
    SDL_DisplayMode mode;

    SDL_zero(mode);
    mode.format = SDL_PIXELFORMAT_XRGB8888;
    mode.w = XENON_WIDTH;
    mode.h = XENON_HEIGHT;
    mode.refresh_rate = 60.0f;
    return SDL_AddBasicVideoDisplay(&mode) != 0;
}

static void XENON_ClosePresent(SDL_VideoData *data)
{
    if (data->presenting) {
        xsdk_present_close();
        xsdk_gpu_close();
        data->presenting = false;
    }
    SDL_free(data->row);
    data->row = NULL;
}

static void XENON_VideoQuit(SDL_VideoDevice *_this)
{
    XENON_ClosePresent(_this->internal);
}

static bool XENON_CreateWindow(SDL_VideoDevice *_this, SDL_Window *window, SDL_PropertiesID create_props)
{
    return true;
}

static void XENON_DestroyWindow(SDL_VideoDevice *_this, SDL_Window *window)
{
}

// ---- the software renderer's path: a surface copied into the next front buffer

static bool XENON_OpenPresent(SDL_VideoData *data)
{
    NTSTATUS status;

    if (data->presenting) {
        return true;
    }
    status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        return SDL_SetError("xenon: xsdk_gpu_open failed: 0x%08X", (unsigned)status);
    }
    status = xsdk_present_open(XSDK_DISPLAY_720P, 2, 1, &data->width, &data->height);
    if (!NT_SUCCESS(status)) {
        xsdk_gpu_close();
        return SDL_SetError("xenon: xsdk_present_open failed: 0x%08X", (unsigned)status);
    }
    data->row = (Uint32 *)SDL_malloc(data->width * sizeof(Uint32));
    if (!data->row) {
        xsdk_present_close();
        xsdk_gpu_close();
        return false;
    }
    data->presenting = true;
    return true;
}

static bool XENON_CreateWindowFramebuffer(SDL_VideoDevice *_this, SDL_Window *window, SDL_PixelFormat *format,
                                          void **pixels, int *pitch)
{
    SDL_Surface *surface;
    int w, h;

    if (!XENON_OpenPresent(_this->internal)) {
        return false;
    }
    SDL_GetWindowSizeInPixels(window, &w, &h);
    surface = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_XRGB8888);
    if (!surface) {
        return false;
    }
    SDL_SetSurfaceProperty(SDL_GetWindowProperties(window), XENON_SURFACE, surface);
    _this->internal->shown = surface;
    *format = SDL_PIXELFORMAT_XRGB8888;
    *pixels = surface->pixels;
    *pitch = surface->pitch;
    return true;
}

// The whole surface each time, every front buffer in turn being written: what
// the display's frame cannot hold is left out (a 640x480 kernel mode, on an
// interlaced output), and a frame that waits too long for a buffer is dropped.
static bool XENON_UpdateWindowFramebuffer(SDL_VideoDevice *_this, SDL_Window *window, const SDL_Rect *rects,
                                          int numrects)
{
    SDL_VideoData *data = _this->internal;
    SDL_Surface *surface = (SDL_Surface *)SDL_GetPointerProperty(SDL_GetWindowProperties(window), XENON_SURFACE, NULL);
    XsdkTexture frame;
    uint32_t address = 0;
    NTSTATUS status;
    int w, h, x, y;

    if (!surface || !data->presenting) {
        return SDL_SetError("xenon: no framebuffer for the window");
    }
    status = xsdk_present_begin(&address, XENON_FRAME_TIMEOUT_MS);
    if (!NT_SUCCESS(status)) {
        return SDL_SetError("xenon: xsdk_present_begin failed: 0x%08X", (unsigned)status);
    }
    status = xsdk_texture_init(&frame, XSDK_FORMAT_A8R8G8B8, data->width, data->height, 1, true);
    if (!NT_SUCCESS(status)) {
        xsdk_present_end();
        return SDL_SetError("xenon: the front buffer's texture: 0x%08X", (unsigned)status);
    }
    xsdk_texture_attach(&frame, xsdk_present_pixels(address));
    w = SDL_min(surface->w, (int)data->width);
    h = SDL_min(surface->h, (int)data->height);
    for (y = 0; y < (int)data->height; y++) {
        if (y < h) {
            const Uint32 *src = (const Uint32 *)((const Uint8 *)surface->pixels + (size_t)y * surface->pitch);
            for (x = 0; x < w; x++) {
                data->row[x] = SDL_Swap32(src[x] | 0xFF000000u); // 0xAARRGGBB as the bytes B, G, R, A
            }
            for (; x < (int)data->width; x++) {
                data->row[x] = 0x000000FFu;
            }
        } else if (y == h) {
            SDL_memset4(data->row, 0x000000FFu, data->width);
        }
        xsdk_texture_upload_rows(&frame, 0, (uint32_t)y, 1, data->row, data->width * sizeof(Uint32));
    }
    xsdk_present_end();
    return true;
}

static void XENON_DestroyWindowFramebuffer(SDL_VideoDevice *_this, SDL_Window *window)
{
    _this->internal->shown = NULL;
    SDL_ClearProperty(SDL_GetWindowProperties(window), XENON_SURFACE);
    XENON_ClosePresent(_this->internal);
}

// ---- Vulkan through vulkan4xenon, its surface on the display's plane

static bool XENON_Vulkan_LoadLibrary(SDL_VideoDevice *_this, const char *path)
{
    if (!v4x_vkGetInstanceProcAddr) {
        return SDL_SetError("xenon: no Vulkan in this title (vulkan4xenon is not linked)");
    }
    _this->vulkan_config.vkGetInstanceProcAddr = (SDL_FunctionPointer)v4x_vkGetInstanceProcAddr;
    _this->vulkan_config.vkEnumerateInstanceExtensionProperties =
        (SDL_FunctionPointer)v4x_vkGetInstanceProcAddr(VK_NULL_HANDLE, "vkEnumerateInstanceExtensionProperties");
    _this->vulkan_config.loader_handle = NULL;
    SDL_strlcpy(_this->vulkan_config.loader_path, "vulkan4xenon", sizeof(_this->vulkan_config.loader_path));
    return true;
}

static void XENON_Vulkan_UnloadLibrary(SDL_VideoDevice *_this)
{
    _this->vulkan_config.vkGetInstanceProcAddr = NULL;
    _this->vulkan_config.vkEnumerateInstanceExtensionProperties = NULL;
}

static char const *const *XENON_Vulkan_GetInstanceExtensions(SDL_VideoDevice *_this, Uint32 *count)
{
    static const char *const extensions[] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_DISPLAY_EXTENSION_NAME };
    if (count) {
        *count = SDL_arraysize(extensions);
    }
    return extensions;
}

static bool XENON_Vulkan_CreateSurface(SDL_VideoDevice *_this, SDL_Window *window, VkInstance instance,
                                       const struct VkAllocationCallbacks *allocator, VkSurfaceKHR *surface)
{
    PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)_this->vulkan_config.vkGetInstanceProcAddr;
    PFN_vkEnumeratePhysicalDevices enumerate;
    PFN_vkGetPhysicalDeviceDisplayPropertiesKHR displays;
    PFN_vkGetDisplayModePropertiesKHR modes;
    PFN_vkCreateDisplayPlaneSurfaceKHR create;
    VkPhysicalDevice gpu = VK_NULL_HANDLE;
    VkDisplayPropertiesKHR display;
    VkDisplayModePropertiesKHR mode;
    VkDisplaySurfaceCreateInfoKHR info;
    VkResult result;
    uint32_t count;

    if (!gipa) {
        return SDL_SetError("xenon: Vulkan is not loaded");
    }
    enumerate = (PFN_vkEnumeratePhysicalDevices)gipa(instance, "vkEnumeratePhysicalDevices");
    displays = (PFN_vkGetPhysicalDeviceDisplayPropertiesKHR)gipa(instance, "vkGetPhysicalDeviceDisplayPropertiesKHR");
    modes = (PFN_vkGetDisplayModePropertiesKHR)gipa(instance, "vkGetDisplayModePropertiesKHR");
    create = (PFN_vkCreateDisplayPlaneSurfaceKHR)gipa(instance, "vkCreateDisplayPlaneSurfaceKHR");
    if (!enumerate || !displays || !modes || !create) {
        return SDL_SetError("xenon: the instance has no VK_KHR_display");
    }
    count = 1;
    result = enumerate(instance, &count, &gpu);
    if ((result != VK_SUCCESS && result != VK_INCOMPLETE) || count == 0) {
        return SDL_SetError("xenon: no Vulkan device (%d)", (int)result);
    }
    count = 1;
    result = displays(gpu, &count, &display);
    if ((result != VK_SUCCESS && result != VK_INCOMPLETE) || count == 0) {
        return SDL_SetError("xenon: no display (%d)", (int)result);
    }
    count = 1;
    result = modes(gpu, display.display, &count, &mode);
    if ((result != VK_SUCCESS && result != VK_INCOMPLETE) || count == 0) {
        return SDL_SetError("xenon: the display has no mode (%d)", (int)result);
    }
    SDL_zero(info);
    info.sType = VK_STRUCTURE_TYPE_DISPLAY_SURFACE_CREATE_INFO_KHR;
    info.displayMode = mode.displayMode;
    info.planeIndex = 0;
    info.planeStackIndex = 0;
    info.transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    info.globalAlpha = 1.0f;
    info.alphaMode = VK_DISPLAY_PLANE_ALPHA_OPAQUE_BIT_KHR;
    info.imageExtent = mode.parameters.visibleRegion;
    result = create(instance, &info, allocator, surface);
    if (result != VK_SUCCESS) {
        return SDL_SetError("xenon: vkCreateDisplayPlaneSurfaceKHR failed (%d)", (int)result);
    }
    return true;
}

static void XENON_Vulkan_DestroySurface(SDL_VideoDevice *_this, VkInstance instance, VkSurfaceKHR surface,
                                        const struct VkAllocationCallbacks *allocator)
{
    PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)_this->vulkan_config.vkGetInstanceProcAddr;
    PFN_vkDestroySurfaceKHR destroy = gipa ? (PFN_vkDestroySurfaceKHR)gipa(instance, "vkDestroySurfaceKHR") : NULL;
    if (destroy) {
        destroy(instance, surface, allocator);
    }
}

static void XENON_PumpEvents(SDL_VideoDevice *_this)
{
    SDL_VideoData *data = _this->internal;
    Uint64 now = SDL_GetTicks();
    if (data->shown && now - data->looked >= XENON_SHOT_EVERY_MS) {
        SDL_PathInfo info;
        data->looked = now;
        if (SDL_GetPathInfo(XENON_SHOT_REQUEST, &info)) {
            SDL_RemovePath(XENON_SHOT_REQUEST);
            SDL_SaveBMP(data->shown, XENON_SHOT);
        }
    }
}

static void XENON_Destroy(SDL_VideoDevice *device)
{
    SDL_free(device->internal);
    SDL_free(device);
}

static SDL_VideoDevice *XENON_Create(void)
{
    SDL_VideoDevice *device = (SDL_VideoDevice *)SDL_calloc(1, sizeof(SDL_VideoDevice));
    SDL_VideoData *data;

    if (!device) {
        return NULL;
    }
    data = (SDL_VideoData *)SDL_calloc(1, sizeof(SDL_VideoData));
    if (!data) {
        SDL_free(device);
        return NULL;
    }
    device->internal = data;
    device->free = XENON_Destroy;
    device->device_caps = VIDEO_DEVICE_CAPS_FULLSCREEN_ONLY;

    device->VideoInit = XENON_VideoInit;
    device->VideoQuit = XENON_VideoQuit;
    device->CreateSDLWindow = XENON_CreateWindow;
    device->DestroyWindow = XENON_DestroyWindow;
    device->CreateWindowFramebuffer = XENON_CreateWindowFramebuffer;
    device->UpdateWindowFramebuffer = XENON_UpdateWindowFramebuffer;
    device->DestroyWindowFramebuffer = XENON_DestroyWindowFramebuffer;
    device->PumpEvents = XENON_PumpEvents;

    device->Vulkan_LoadLibrary = XENON_Vulkan_LoadLibrary;
    device->Vulkan_UnloadLibrary = XENON_Vulkan_UnloadLibrary;
    device->Vulkan_GetInstanceExtensions = XENON_Vulkan_GetInstanceExtensions;
    device->Vulkan_CreateSurface = XENON_Vulkan_CreateSurface;
    device->Vulkan_DestroySurface = XENON_Vulkan_DestroySurface;

    return device;
}

VideoBootStrap PRIVATE_bootstrap = {
    "xenon",
    "The Xbox 360's 720p display, through xsdk and vulkan4xenon",
    XENON_Create,
    NULL, // no ShowMessageBox
    false
};

#endif // SDL_VIDEO_DRIVER_PRIVATE
