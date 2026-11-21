# Initial cache for the engine on the Xbox 360 (scripts/engine.sh build): by
# xsdk's toolchain (toolchain.cmake), from DXEngine's xbox360 branch
# (DXEngine-xbox360/), into DXEngine.xex, the title, beside DXEngine.pk3.
#
# SDL3's window, pads and audio: SDL-xenon (port.sh builds it into
# deps/prefix/xbox360, static), the engine's sound through it
# (DXE_AUDIO_SDL3), there being no OpenAL there. X11, Wayland and SDL2 are
# not the console's.

# FORCE: this file is the truth, re-applied on every configure (an initial
# cache alone never overrides a value already in an existing build).
set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_LIST_DIR}/toolchain.cmake" CACHE FILEPATH "" FORCE)
set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
set(ENABLE_SDL2    OFF CACHE BOOL "" FORCE)
set(ENABLE_SDL3    ON  CACHE BOOL "" FORCE)
set(ENABLE_X11     OFF CACHE BOOL "" FORCE)
set(ENABLE_WAYLAND OFF CACHE BOOL "" FORCE)
set(DXE_AUDIO_SDL3 ON  CACHE BOOL "" FORCE)
# For editors: DXEngine-xbox360/compile_commands.json can point here.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON CACHE BOOL "" FORCE)
