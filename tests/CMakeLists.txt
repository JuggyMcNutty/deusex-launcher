# Host-only. Nothing here needs a display but test_ui_scripts, which runs
# on the desktop's and is skipped without one: the UI's other tests draw
# with SDL's software renderer on a surface.
set(DXL_FIXTURES "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

function(dxl_test name)
    add_executable(${name} ${name}.c)
    target_link_libraries(${name} PRIVATE dxl_core)
    target_include_directories(${name} PRIVATE "${CMAKE_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(${name} PRIVATE DXL_FIXTURES="${DXL_FIXTURES}")
    add_test(NAME ${name} COMMAND ${name})
endfunction()

dxl_test(test_ini)
dxl_test(test_cmdline)
dxl_test(test_policy)
dxl_test(test_argv)
dxl_test(test_config)
dxl_test(test_runtime)
dxl_test(test_json)
dxl_test(test_engine_settings)
dxl_test(test_renderers)
dxl_test(test_bindings)
dxl_test(test_xdg)
dxl_test(test_gamedb)
dxl_test(test_install)
dxl_test(test_profile)
target_link_libraries(test_profile PRIVATE dxl_app)
dxl_test(test_engine_args)
dxl_test(test_lastrun)
dxl_test(test_vdf)
dxl_test(test_gamespy)
dxl_test(test_servers)
dxl_test(test_finder)
dxl_test(test_mods)
dxl_test(test_advice)
dxl_test(test_keys)
dxl_test(test_engine_sections)
dxl_test(test_settings)
dxl_test(test_padcurve)
dxl_test(test_padmap)
target_link_libraries(test_padmap PRIVATE dxl_ui)
dxl_test(test_shell_pick)
target_link_libraries(test_shell_pick PRIVATE dxl_screens)
dxl_test(test_shell_choose)
target_link_libraries(test_shell_choose PRIVATE dxl_screens)
target_compile_definitions(test_shell_choose PRIVATE DXL_STUB_ENGINE="$<TARGET_FILE:stub_engine>")
add_dependencies(test_shell_choose stub_engine)
dxl_test(test_shell_mods)
target_link_libraries(test_shell_mods PRIVATE dxl_screens)
target_compile_definitions(test_shell_mods PRIVATE DXL_STUB_ENGINE="$<TARGET_FILE:stub_engine>")
add_dependencies(test_shell_mods stub_engine)
dxl_test(test_shell_browse)
target_link_libraries(test_shell_browse PRIVATE dxl_screens)
dxl_test(test_shell_cuts)
target_link_libraries(test_shell_cuts PRIVATE dxl_screens)
dxl_test(test_shell_folders)
target_link_libraries(test_shell_folders PRIVATE dxl_screens)
dxl_test(test_shell_make)
target_link_libraries(test_shell_make PRIVATE dxl_screens)
dxl_test(test_shell_profiles)
target_link_libraries(test_shell_profiles PRIVATE dxl_screens)
dxl_test(test_upkg)
dxl_test(test_saves)
target_compile_definitions(test_settings PRIVATE DXL_ES_DEFAULTS="${DXL_ROOT}/data/engine-settings.json.default")
# DXController's option and start, and the patches, on made-up files.
dxl_test(test_dxcontroller)
target_compile_definitions(test_dxcontroller PRIVATE DXL_ES_DEFAULTS="${DXL_ROOT}/data/engine-settings.json.default")
target_compile_definitions(test_renderers PRIVATE DXL_RENDERERS="${DXL_ROOT}/data/renderers.ini")

dxl_test(test_delete)
target_link_libraries(test_delete PRIVATE dxl_app)
dxl_test(test_startup)
target_link_libraries(test_startup PRIVATE dxl_platform)
# The GPU probe on this machine's own drivers: skipped with no GPU's of
# Mesa's, whose versions it lowers.
dxl_test(test_gpu_probe)
target_link_libraries(test_gpu_probe PRIVATE dxl_platform)
# A Vulkan driver that crashes as it loads, for a probe that loses Vulkan's
# answers alone.
add_library(crash_icd MODULE crash_icd.c)
target_compile_definitions(test_gpu_probe PRIVATE DXL_CRASH_ICD="$<TARGET_FILE:crash_icd>")
add_dependencies(test_gpu_probe crash_icd)
# Its own OpenGL ES context, the EGL headers the probe's.
if(DXL_PORT_INCLUDE_DIRS)
    target_include_directories(test_gpu_probe PRIVATE ${DXL_PORT_INCLUDE_DIRS})
endif()
set_tests_properties(test_gpu_probe PROPERTIES SKIP_RETURN_CODE 77)
# The server browser against a master and servers of its own on 127.0.0.1.
find_package(Threads REQUIRED)
dxl_test(test_browser)
target_link_libraries(test_browser PRIVATE dxl_app Threads::Threads)
# dxl-cli's listing of them, src/cli_main.c built in.
dxl_test(test_cli)
target_link_libraries(test_cli PRIVATE dxl_app Threads::Threads)

# The UI kit: focus and navigation, text, input from the keyboard, the
# mouse and virtual pads.
foreach(name test_ui_focus test_ui_text test_ui_input test_ui_controls)
    dxl_test(${name})
    target_link_libraries(${name} PRIVATE dxl_ui)
    target_compile_definitions(${name} PRIVATE DXL_FONTS="${DXL_ROOT}/data/fonts")
endforeach()
# The window's sound, on SDL's dummy output; the install's title music when
# gamefiles/ has one.
dxl_test(test_ui_audio)
target_link_libraries(test_ui_audio PRIVATE dxl_ui)
dxl_test(test_ui_thumbs)
target_link_libraries(test_ui_thumbs PRIVATE dxl_ui)
target_compile_definitions(test_ui_audio PRIVATE DXL_GAMEFILES="${DXL_ROOT}/gamefiles/System")

# Every page with every device, without a diagnostic (tools/shots.c), at
# the console's one size: the TV's 1280x720, on the big screen.
add_test(NAME test_ui_shots_1280x720big COMMAND dxl-shots --only=1280x720big)

# The processes the launcher starts and the game's run, with a stand-in for
# the engine (stub_engine.c) in its place.
add_executable(stub_engine stub_engine.c)
foreach(name test_process test_play)
    dxl_test(${name})
    target_link_libraries(${name} PRIVATE dxl_app Threads::Threads)
    target_compile_definitions(${name} PRIVATE DXL_STUB_ENGINE="$<TARGET_FILE:stub_engine>")
    add_dependencies(${name} stub_engine)
endforeach()

# The same checks against the real game files, which this repository does not
# carry: skipped unless gamefiles/ holds an install.
dxl_test(test_gamefiles)
target_link_libraries(test_gamefiles PRIVATE dxl_app)
target_compile_definitions(test_gamefiles PRIVATE DXL_GAMEFILES="${DXL_ROOT}/gamefiles/System"
                           DXL_STUB_ENGINE="$<TARGET_FILE:stub_engine>"
                           DXL_DXC_PATCH_FILE="${DXL_ROOT}/data/dxcontroller/DeusEx-v1.6.1.dxlpatch")
add_dependencies(test_gamefiles stub_engine)
set_tests_properties(test_gamefiles PROPERTIES SKIP_RETURN_CODE 77)
# The install's own saves, a test of their own: skipped where it has none.
add_test(NAME test_gamefiles_saves COMMAND test_gamefiles --saves)
set_tests_properties(test_gamefiles_saves PROPERTIES SKIP_RETURN_CODE 77)

# The window through its own loop, scripts of input (tests/ui/) driving it,
# the stub engine in the engine's place: on the desktop's display, skipped
# without one or without an install in gamefiles/.
dxl_test(test_ui_scripts)
target_compile_definitions(test_ui_scripts PRIVATE
    DXL_LAUNCHER="$<TARGET_FILE:deusex-launcher>" DXL_CLI="$<TARGET_FILE:dxl-cli>"
    DXL_STUB_ENGINE="$<TARGET_FILE:stub_engine>" DXL_DATA="${DXL_ROOT}/data"
    DXL_UI_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}/ui" DXL_GAME="${DXL_ROOT}/gamefiles")
target_link_libraries(test_ui_scripts PRIVATE Threads::Threads)
add_dependencies(test_ui_scripts deusex-launcher dxl-cli stub_engine)
# Its scripts' waits alone some 200 s of its some 250: room for more, and
# for a loaded machine.
set_tests_properties(test_ui_scripts PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)

# The Xbox 360's code paths, on the host (test_xbox360.c): the core, the
# platform but its processes, and the app built again with the console's
# macros (ports/xbox360/port.cmake's), each path one in this build's folder;
# the console's processes (src/platform/xbox360/process.c) and GPU probe
# with them, xsdk's launch calls the test's own.
set(X360_DIR "${CMAKE_CURRENT_BINARY_DIR}/x360")
get_target_property(dxl_x360_core dxl_core SOURCES)
list(REMOVE_ITEM dxl_x360_core ${DXL_PLACES})
set(dxl_x360_sources)
foreach(f ${dxl_x360_core} src/core/finder_places.c ${DXL_PLATFORM_startup} ${DXL_PLATFORM_delete}
        ${DXL_PLATFORM_net} src/platform/xbox360/gpu_probe.c src/app/session.c src/app/play.c src/app/browser.c)
    list(APPEND dxl_x360_sources "${DXL_ROOT}/${f}")
endforeach()
add_library(dxl_x360 STATIC ${dxl_x360_sources})
target_include_directories(dxl_x360 PUBLIC "${DXL_ROOT}/src" "${CMAKE_CURRENT_SOURCE_DIR}/xbox360")
target_link_libraries(dxl_x360 PUBLIC m dxl_sqlite ${CMAKE_DL_LIBS} Threads::Threads)
target_compile_definitions(dxl_x360 PUBLIC
    X360_DIR="${X360_DIR}"
    DXL_NAME_MAX=42
    DXL_HANDBACK="${X360_DIR}/DXLauncher/state/handover.ini"
    DXL_ENGINE_PADS="${X360_DIR}/DXLauncher/state/engine-pads.txt"
    DXL_GAME_LOG="${X360_DIR}/DXEngine.log"
    DXL_ARGS_FILE="${X360_DIR}/DXLauncher.args"
    DXL_GAME_FOLDER="${X360_DIR}/Game" DXL_MODS_FOLDER="${X360_DIR}/Mods"
    DXL_DXC_ALWAYS DXL_NO_MSAA)
add_executable(test_xbox360 test_xbox360.c)
target_link_libraries(test_xbox360 PRIVATE dxl_x360)
target_include_directories(test_xbox360 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
add_test(NAME test_xbox360 COMMAND test_xbox360)
