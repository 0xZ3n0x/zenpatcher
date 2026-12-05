# SPDX-License-Identifier: GPL-3.0-or-later
# One build for both machines:
#   - with the SDK's toolchain (preset ps5) the payload,
#     build/<preset>/ghostpatcher.elf;
#   - without it (presets debug, release, asan) src/core and its tests, on
#     the host.
# This file holds the options and the folders; each folder decides what an
# option means for its targets.

cmake_minimum_required(VERSION 3.25)

project(ghostpatcher VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")

include(CMakeDependentOption)

# The tests and the sanitizers run on the host only; with the SDK's toolchain
# both are forced off.
cmake_dependent_option(ENABLE_TEST "Build the host tests" ON "NOT PS5" OFF)
cmake_dependent_option(ENABLE_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF "NOT PS5" OFF)

if(PS5)
  include(ps5_payload_flags)
endif()
if(ENABLE_SANITIZE)
  include(host_sanitizers)
endif()

add_subdirectory(third_party)
add_subdirectory(src)

if(ENABLE_TEST)
  enable_testing()
  add_subdirectory(test)
endif()
