# SPDX-License-Identifier: Apache-2.0
# Provenance: created by locally executed LLMs, instructed and orchestrated by
# Ulrich Eisenecker.
#
# CMake build — the Windows path (route-3 decision).
#
# The Makefile remains the primary build on Unix (blueprint §1); CMake exists
# because MinGW environments have no `make`. Per the route-3 decision this
# file deliberately stays minimal: the shared core library and the first suite
# tool (`fdf-dupes`). Tests, docs, and the remaining tools follow once the
# Windows toolchain proves itself.
#
# Windows-specific details (compiler locations, import-library layout) belong
# in the untracked platform note, not here; this file must stay generic.

cmake_minimum_required(VERSION 3.20)

project(fdf-suite LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

find_package(OpenSSL REQUIRED)

add_library(fdfcore STATIC
  src/core/classify.cpp
  src/core/digest.cpp
  src/core/funnel.cpp
  src/core/identity.cpp
  src/core/render.cpp
  src/core/scan.cpp
  src/core/walk.cpp)
target_include_directories(fdfcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(fdfcore PUBLIC OpenSSL::Crypto)

if(MSVC)
  target_compile_options(fdfcore PRIVATE /W4)
else()
  target_compile_options(fdfcore PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(fdf-dupes src/fdf_dupes/main.cpp)
target_link_libraries(fdf-dupes PRIVATE fdfcore)

if(MSVC)
  target_compile_options(fdf-dupes PRIVATE /W4)
else()
  target_compile_options(fdf-dupes PRIVATE -Wall -Wextra -Wpedantic)
endif()