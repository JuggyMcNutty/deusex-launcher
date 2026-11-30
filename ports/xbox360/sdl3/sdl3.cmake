# Included by SDL3's project() (CMAKE_PROJECT_SDL3_INCLUDE, port.sh): adds
# this port's video driver, SDL_xenonvideo.c, to the static library once
# SDL3's own CMakeLists.txt has made it. SDL_VIDEO_DRIVER_PRIVATE puts the
# driver first in SDL's list (PRIVATE_bootstrap). A deferred call's arguments
# are read as it runs, so the path is kept in a variable of its own.
set(DXL_SDL3_XENONVIDEO "${CMAKE_CURRENT_LIST_DIR}/SDL_xenonvideo.c")
cmake_language(DEFER CALL target_sources SDL3-static PRIVATE "${DXL_SDL3_XENONVIDEO}")

# SDL's Vulkan, and its Vulkan renderer, on vulkan4xenon: SDL's options offer
# Vulkan to the desktop's systems alone, so its build config is given it here
# (port.sh's -DSDL_VIDEO_VULKAN, -DSDL_VIDEO_RENDER_VULKAN), its sources
# being in SDL's own globs. The renderer's shaders are this port's
# (vulkan/SDL_shaders_vulkan.c), SDL's own being DXC's SPIR-V, which xost
# refuses: SDL's file is taken out once its globs have listed it.
set(DXL_SDL3_SHADERS "${CMAKE_CURRENT_LIST_DIR}/vulkan/SDL_shaders_vulkan.c")
set(DXL_SDL3_SHADER_DIR "${CMAKE_CURRENT_LIST_DIR}/vulkan")
function(dxl_sdl3_vulkan_shaders)
    get_target_property(sources SDL3-static SOURCES)
    list(FILTER sources EXCLUDE REGEX "/src/render/vulkan/SDL_shaders_vulkan\\.c$")
    list(APPEND sources "${DXL_SDL3_SHADERS}")
    set_property(TARGET SDL3-static PROPERTY SOURCES "${sources}")
    target_include_directories(SDL3-static PRIVATE "${DXL_SDL3_SHADER_DIR}")
endfunction()
cmake_language(DEFER CALL dxl_sdl3_vulkan_shaders)
