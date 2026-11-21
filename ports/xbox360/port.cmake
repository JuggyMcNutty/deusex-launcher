# The Xbox 360: DXLauncher a title of its own, DXLauncher.xex, cross built
# by xsdk's toolchain (toolchain.cmake, the xbox360 preset's) and packed by
# its elf2xex, beside the engine's DXEngine.xex, which it hands the game to
# with launch data and which hands back (src/platform/xbox360/process.c).
# The platform's code is the console's (src/platform/xbox360), its finder's
# places the console's drives (src/core/finder_places_xbox360.c).
set(DXL_OS xbox360)
set(DXL_PLACES src/core/finder_places_xbox360.c)
set(DXL_PORT_TITLE DXLauncher)
set(DXL_PORT_XEX_ARGS --title-id 0x44584C4E --title-name DXLauncher)

# SDL3 is SDL-xenon with the port's own video driver (sdl3/), which port.sh's
# port_deps builds into deps/prefix/xbox360; FreeType, SDL3_ttf and
# libxmp-lite are built here from cmake/deps.lock's sources, with the
# toolchain's flags and, as the engine is, no access wider than the
# alignment the compiler can prove (DXEngine's docs/ENGINE.md).
set(DXL_PORT_DEPS_DEFAULT vendored)
set(DXL_PORT_SDL3_PREFIX "${X360_PREFIX}")
set(DXL_PORT_DEPS_C_FLAGS "-mcpu=cell -fno-pic -mstrict-align")
add_compile_options(-mstrict-align)
# Threads, sockets and the C library's calls are xsdk's, which its toolchain
# links into every title, and newlib's maths: no vulkan4xenon, which
# SDL-xenon's driver reaches only where a title links it (the engine).
set(DXL_PORT_SYSTEM_LIBS m)
# SQLite reads only Lutris' games database, which the console has none of:
# no operating-system layer (cmake/sqlite.cmake).
set(DXL_PORT_SQLITE_NO_OS ON)
# newlib names no PATH_MAX: the longest path the launcher keeps there
add_compile_definitions(PATH_MAX=1024)
