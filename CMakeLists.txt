# CMakeLists.txt
#
# Stunt Racer 2000: engine reimplementation with an SDL3 host.
#
#   cmake -B build && cmake --build build && ctest --test-dir build
#   cmake --build build --target difftest   (Unix only; needs orig/ and .venv)
#
# vim: sw=2 ts=8 et

cmake_minimum_required(VERSION 3.20)

project(StuntRacer2000 C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# The tests check with assert(), so keep assertions enabled in every config.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
endif()

if(MSVC)
  add_compile_options(/W4 /UNDEBUG)
else()
  add_compile_options(-Wall -Wextra -pedantic -fwrapv -fno-common -UNDEBUG)
  set(CMAKE_C_FLAGS_RELWITHDEBINFO "-O2 -g" CACHE STRING "" FORCE)
endif()

find_library(MATH_LIBRARY m)

# ---- Game library -----------------------------------------------------------

add_library(srobj OBJECT
  src/build_map.c
  src/fixmath.c
  src/mem.c
  src/world.c
  src/car.c
  src/poly.c
  src/model.c
  src/armlet.c
  src/view.c
  src/race.c
  src/hud.c
  src/unpack.c
  src/load.c
  src/sound.c
  src/music.c
  src/game.c
  src/front.c
  src/intro.c
  src/runimage.c)
set_target_properties(srobj PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(sr STATIC $<TARGET_OBJECTS:srobj>)
target_include_directories(sr PUBLIC src)
if(MATH_LIBRARY)
  target_link_libraries(sr PUBLIC ${MATH_LIBRARY})
endif()

# For tools/difftest.py, which loads build/libsr.so with ctypes on Linux.
if(UNIX)
  add_library(srmodule MODULE $<TARGET_OBJECTS:srobj>)
  set_target_properties(srmodule PROPERTIES OUTPUT_NAME sr PREFIX lib SUFFIX .so)
  if(MATH_LIBRARY)
    target_link_libraries(srmodule PRIVATE ${MATH_LIBRARY})
  endif()
endif()

# ---- SDL3 host --------------------------------------------------------------

find_package(SDL3 QUIET)
if(SDL3_FOUND)
  add_executable(sr2000 src/sdl.c)
  target_link_libraries(sr2000 PRIVATE sr SDL3::SDL3)
  if(WIN32)
    add_custom_command(TARGET sr2000 POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
              $<TARGET_FILE:SDL3::SDL3> $<TARGET_FILE_DIR:sr2000>
      VERBATIM)
  endif()
else()
  message(STATUS "SDL3 not found - skipping sr2000")
endif()

# ---- Tests ------------------------------------------------------------------
#
# Run from the source directory: the tests and difftest.py use paths relative
# to it.

enable_testing()

foreach(t unpack sound game mem)
  add_executable(test_${t} tests/test_${t}.c)
  target_link_libraries(test_${t} PRIVATE sr)
  add_test(NAME ${t} COMMAND test_${t} WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endforeach()

add_executable(test_replay EXCLUDE_FROM_ALL tests/test_replay.c)
target_link_libraries(test_replay PRIVATE sr)

if(UNIX)
  set(PY ${CMAKE_SOURCE_DIR}/.venv/bin/python)
  add_custom_target(difftest
    COMMAND ${PY} -I tools/difftest.py orig/dumps/dump01_log.bin
    COMMAND ${PY} -I tools/difftest.py orig/SR2000-1998
            start tracks music fuzz browse map
    COMMAND $<TARGET_FILE:test_replay> orig/SR2000-1998
    DEPENDS srmodule test_replay
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    USES_TERMINAL
    VERBATIM)
else()
  message(STATUS "difftest target is Unix-only; use ctest for the unit tests")
endif()
