# SPDX-License-Identifier: Apache-2.0
# Provenance: created by locally executed LLMs, instructed and orchestrated by
# Ulrich Eisenecker.
#
# CMake build — the Windows path (route-3 decision).
#
# The Makefile remains the primary build on Unix (blueprint §1); CMake exists
# because MinGW environments have no `make`. Per the route-3 decision this
# file stays generic: every machine-specific path (compiler locations, import
# libraries, tool locations) arrives through the command line or an initial
# cache file, never from this file.
#
# What is built here, mirroring the Makefile's targets:
#   fdfcore        the suite's shared core library (spec §2)
#   fdf-dupes      the first suite tool
#   fdf-shared     the second suite tool
#   fdf-diff       the third suite tool
#   fp             the released single-file digest CLI, plus fp_core: its
#                  library half (every source except main.cpp), which is what
#                  the Makefile links into the test binary as well
#   fp_tests       the released CLI's Catch2 suite (tests/*.cpp)
#   fdf_tests      the suite's Catch2 tests (tests/fdf/*.cpp)
#
# `fp` and both test binaries are opt-in with -DFINGERPRINT_BUILD_FULL=ON:
# they are the released CLI and its tests, not part of the suite's minimal
# route-3 surface, and the Catch2 package is a Windows-side dependency that a
# plain suite build should not be forced to find. The suite's tests and tools
# are always built, because the owner's standing instruction is that the suite
# tests run on every build here.
#
# The tests are wired into CTest: `ctest` from the build directory runs them.
# The CLI integration tests drive the executables as subprocesses through a
# shell and locate them by environment override (FDF_DUPES_BIN and friends),
# so the CTest registration sets those to the binaries this build produced.
# On Unix, `make test` remains the canonical way to run the same tests.

cmake_minimum_required(VERSION 3.20)

project(fdf-suite LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(FINGERPRINT_BUILD_FULL
  "Also build the released fp CLI and both Catch2 test binaries" OFF)

find_package(OpenSSL REQUIRED)

# Warnings stay on for every target; -Werror is the caller's choice (the
# Makefile takes it through EXTRA_CXXFLAGS, CI passes it explicitly).
if(MSVC)
  add_compile_options(/W4)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# --- the suite's shared core (spec §2) -------------------------------------

add_library(fdfcore STATIC
  src/core/classify.cpp
  src/core/digest.cpp
  src/core/funnel.cpp
  src/core/identity.cpp
  src/core/render.cpp
  src/core/roots.cpp
  src/core/scan.cpp
  src/core/walk.cpp)
target_include_directories(fdfcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(fdfcore PUBLIC OpenSSL::Crypto)

# --- the three suite tools (spec §2) ---------------------------------------

add_executable(fdf-dupes src/fdf_dupes/main.cpp)
target_link_libraries(fdf-dupes PRIVATE fdfcore)

add_executable(fdf-shared src/fdf_shared/main.cpp)
target_link_libraries(fdf-shared PRIVATE fdfcore)

add_executable(fdf-diff src/fdf_diff/main.cpp)
target_link_libraries(fdf-diff PRIVATE fdfcore)

# --- the released CLI, opt-in ------------------------------------------------
# Its sources are the fp program itself: errors, crypto, io, cli and main.
# The test binary links the library half only — the Makefile's design keeps
# main.o out of it, and the CLI integration cases drive the executable as a
# subprocess anyway.

if(FINGERPRINT_BUILD_FULL)
  # The fp program's library half: every source except main.cpp. The Makefile
  # links the same set (LIB_OBJS without main.o) into both the executable and
  # the test binary — the tests call the library functions directly, while the
  # CLI integration cases additionally drive the executable as a subprocess.
  # A static library is the CMake shape of that object list.
  add_library(fp_core STATIC
    src/errors.cpp
    src/crypto.cpp
    src/io.cpp
    src/cli.cpp)
  target_include_directories(fp_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(fp_core PUBLIC OpenSSL::Crypto)

  add_executable(fp src/main.cpp)
  target_link_libraries(fp PRIVATE fp_core)

  # --- Catch2, opt-in with the test binaries --------------------------------
  # The package must be findable: on this machine it ships as a CMake package
  # whose location reaches CMake through CMAKE_PREFIX_PATH or the -C
  # initial-cache file; on Unix the Makefile path (pkg-config / Homebrew)
  # remains canonical and CMake is not involved.

  find_package(Catch2 3 REQUIRED)

  enable_testing()

  # The released CLI's tests. They link the library half (the unit cases call
  # it directly) and drive the executable as a subprocess (the integration
  # cases, located through FINGERPRINT_BIN below). The working directory is
  # the source root, where the harness's relative defaults resolve.
  file(GLOB FINGERPRINT_TEST_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp)
  add_executable(fp_tests ${FINGERPRINT_TEST_SOURCES})
  target_include_directories(fp_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/tests)
  target_link_libraries(fp_tests PRIVATE
    fp_core Catch2::Catch2WithMain)
  add_test(NAME fp_tests
    COMMAND fp_tests
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
  set_tests_properties(fp_tests PROPERTIES
    ENVIRONMENT "FINGERPRINT_BIN=$<TARGET_FILE:fp>")

  # The suite's tests. Unit cases link the core alone; the CLI cases drive the
  # three tools as subprocesses and locate them through the same environment
  # overrides, so every tool path is set here.
  file(GLOB FDF_TEST_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/fdf/*.cpp)
  add_executable(fdf_tests ${FDF_TEST_SOURCES})
  target_include_directories(fdf_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/fdf)
  target_link_libraries(fdf_tests PRIVATE
    fdfcore
    OpenSSL::Crypto
    Catch2::Catch2WithMain)
  add_test(NAME fdf_tests
    COMMAND fdf_tests
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
  set_tests_properties(fdf_tests PROPERTIES
    ENVIRONMENT
      "FDF_DUPES_BIN=$<TARGET_FILE:fdf-dupes>;FDF_SHARED_BIN=$<TARGET_FILE:fdf-shared>;FDF_DIFF_BIN=$<TARGET_FILE:fdf-diff>")
endif()