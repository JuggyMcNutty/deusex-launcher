/* SPDX-License-Identifier: Zlib
 *
 * SDL's Vulkan renderer's shaders for the Xbox 360, in place of SDL-xenon's
 * src/render/vulkan/SDL_shaders_vulkan.c (sdl3.cmake). SDL's own are DXC's
 * SPIR-V of its HLSL, which vulkan4xenon's compiler, xost, refuses: the
 * vertex shader writes gl_PointSize outside gl_PerVertex, and the advanced
 * pixel shader's HDR, YUV and palette paths have an if/else arm that leaves
 * its output unset. These are the same shaders in GLSL, glslang's SPIR-V
 * (VULKAN_*.vert, VULKAN_*.frag; tools/sdl_vulkan_shaders.sh), the same
 * inputs, outputs and constants, which xost takes. The advanced pixel shader
 * is the plain texture one here: the launcher draws no HDR, YUV or palette
 * texture, and SDL's renderer reports no such texture formats on the console
 * (its YUV needs VK_KHR_sampler_ycbcr_conversion, which vulkan4xenon has
 * not), so a palette or pixel-art texture alone would reach it.
 */
#include "SDL_internal.h"

#ifdef SDL_VIDEO_RENDER_VULKAN

#include "render/vulkan/SDL_shaders_vulkan.h"

#include "xenon_vulkan_shaders.h"

static const struct
{
    const uint32_t *ps;
    size_t ps_size;
    const uint32_t *vs;
    size_t vs_size;
} VULKAN_shaders[NUM_SHADERS] = {
    { XENON_PixelShader_Colors, sizeof(XENON_PixelShader_Colors), XENON_VertexShader, sizeof(XENON_VertexShader) },
    { XENON_PixelShader_Textures, sizeof(XENON_PixelShader_Textures), XENON_VertexShader, sizeof(XENON_VertexShader) },
    { XENON_PixelShader_Textures, sizeof(XENON_PixelShader_Textures), XENON_VertexShader, sizeof(XENON_VertexShader) },
};

void VULKAN_GetVertexShader(VULKAN_Shader shader, const uint32_t **outBytecode, size_t *outSize)
{
    *outBytecode = VULKAN_shaders[shader].vs;
    *outSize = VULKAN_shaders[shader].vs_size;
}

void VULKAN_GetPixelShader(VULKAN_Shader shader, const uint32_t **outBytecode, size_t *outSize)
{
    *outBytecode = VULKAN_shaders[shader].ps;
    *outSize = VULKAN_shaders[shader].ps_size;
}

#endif // SDL_VIDEO_RENDER_VULKAN
