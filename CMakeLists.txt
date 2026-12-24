# merc2 - ReXGlue Recompiled Project
#
# The SDK package provides rexglue_project and the rexglue_setup_* functions.

cmake_minimum_required(VERSION 3.25)
project(merc2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (REXSDK_DIR)
  add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
else ()
  find_package(rexglue 0.15.0 REQUIRED CONFIG)
endif ()
rexglue_project(merc2 OUTPUT_DIR generated/default)

# Host sources. src/main.cpp stays on the executable.
set(MERC2X_HOST_SOURCES src/merc2_hooks.cpp src/merc2_mouse.cpp src/merc2_camera.cpp)

# OBJECT and never STATIC, an archive drops the REX_EXPORT symbols.
add_library(merc2_common OBJECT ${MERC2X_HOST_SOURCES})
rexglue_setup_host_library(merc2_common)

if (WIN32)
  add_executable(merc2 WIN32 src/main.cpp)
else ()
  add_executable(merc2 src/main.cpp)
endif ()

rexglue_setup_target(merc2)
target_link_libraries(merc2 PRIVATE merc2_common dbghelp)
