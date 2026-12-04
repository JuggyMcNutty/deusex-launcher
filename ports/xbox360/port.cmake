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
# links into every title, and newlib's maths; and vulkan4xenon, which SDL's
# Vulkan renderer draws the launcher's pages with on the GPU, SDL's first
# choice (port.sh's SDL, sdl3/; the strong reference in
# src/platform/xbox360/startup.c links it in): some 16 ms a frame where SDL's
# software renderer took 200 to 300 (bugs.md LUI.24). The software renderer
# is SDL's fallback, and launcher.ini's [Launcher] RenderDriver=software
# asks for it.
set(DXL_PORT_SYSTEM_LIBS "${X360_PREFIX}/lib/libvulkan4xenon.a" m)
# The menu art by its nearest texel: SDL's pixel-art scale mode is a path of
# its Vulkan renderer's shaders the port's own leave out (sdl3/vulkan), which
# would draw it by linear sampling, blurred (src/ui/art.c)
add_compile_definitions(DXL_ART_NEAREST)
# The Controller page's pad held still at rest, so the page is drawn again
# only as something moves (src/screens/controller.c; bugs.md LUI.23)
add_compile_definitions(DXL_PAD_STILL)
# SQLite reads only Lutris' games database, which the console has none of:
# no operating-system layer (cmake/sqlite.cmake).
set(DXL_PORT_SQLITE_NO_OS ON)
# newlib names no PATH_MAX: the longest path the launcher keeps there
add_compile_definitions(PATH_MAX=1024)
# FATX takes names of 42 characters at most (README, Gotchas): a profile's id,
# which names its folders, is held to them (src/core/profile.h, bugs.md LPORT.27)
add_compile_definitions(DXL_NAME_MAX=42)
# The game a title of its own, which the launcher's ends to start: the run's
# end is the next start's, by the note written as the game is handed over and
# the hand-back the engine's title gives (src/app/run.c, DXL_HANDBACK).
add_compile_definitions(DXL_HANDBACK="game:/DXLauncher/state/handover.ini")
# The pad mappings the launcher gives the engine, a line each, which no word of
# a title's launch data can carry: a file beside the hand-back, named to the
# engine's SDL by SDL_GAMECONTROLLERCONFIG_FILE (src/platform/xbox360/process.c)
add_compile_definitions(DXL_ENGINE_PADS="game:/DXLauncher/state/engine-pads.txt")
# The engine's log, its title's own beside it (xsdk's log), kept where the
# launcher keeps a game's once the game is over.
add_compile_definitions(DXL_GAME_LOG="game:/DXEngine.log")
# A line of text cut to fit by snprintf, as the launcher fits a path into a
# label, is meant: GCC 15 (the toolchain's) warns of it where the desktop's does not.
add_compile_options(-Wno-format-truncation)
# A title starts with no command line: the launcher's words from
# DXLauncher.args beside it, one a line, as the engine's from DXEngine.args
# (src/main.c).
add_compile_definitions(DXL_ARGS_FILE="game:/DXLauncher.args")
# A program there is a title, its file named .xex: the engine's DXEngine.xex.
add_compile_definitions(DXL_EXE_SUFFIX=".xex")
# The console's places are fixed: the game in the Game folder beside the
# titles, where Port Ex Machina's deploy copies it, its profile made from
# there at the first start with no first run's screens, and no other game
# or engine to choose; the mods in the Mods folder beside them, each one a
# toggle on Mods (src/app/run.c, src/screens/{firstrun,home,mods}.c).
add_compile_definitions(DXL_GAME_FOLDER="game:/Game" DXL_MODS_FOLDER="game:/Mods")
# No multisampling: vulkan4xenon samples one sample alone, so the engine
# draws every choice as Off (bugs.md LPORT.28). The Anti-aliasing row shows
# Off alone, and a preset or a new profile writes Off (src/core/settings.h).
add_compile_definitions(DXL_NO_MSAA)
# DXController always on, with no option: the pad is the console's only way
# in, and the mod makes every menu of the game's the pad's
# (src/core/dxcontroller.c, src/screens/controller.c).
add_compile_definitions(DXL_DXC_ALWAYS)
