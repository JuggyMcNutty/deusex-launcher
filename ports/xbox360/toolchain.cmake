# The Xbox 360: xsdk's own toolchain file (cmake/xsdk.cmake), at the commit
# port.sh pins, with the toolchain its tools/toolchain/build.sh built, both
# in deps/ (port_deps writes paths.cmake, which names them), and what
# port_deps builds for the console -- SDL-xenon, vulkan4xenon -- found in
# deps/prefix/xbox360. The engine's build takes it (engine.cmake), and
# SDL-xenon's.
set(_x360_paths "${CMAKE_CURRENT_LIST_DIR}/../../deps/prefix/xbox360/paths.cmake")
if(NOT EXISTS "${_x360_paths}")
    message(FATAL_ERROR "no ${_x360_paths}: scripts/dx.sh deps xbox360 first")
endif()
include("${_x360_paths}")
include("${XSDK_DIR}/cmake/xsdk.cmake")
# xsdk's file roots every search in the toolchain's own folders alone.
list(APPEND CMAKE_FIND_ROOT_PATH "${X360_PREFIX}")
