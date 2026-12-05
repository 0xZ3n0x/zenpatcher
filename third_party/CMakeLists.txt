# SPDX-License-Identifier: GPL-3.0-or-later
# yxml is built as it comes, without -Werror, so a newer compiler's warnings
# in code we do not maintain cannot break the build; jsmn is header only.

# Without the submodules CMake would only say that a source file is missing.
foreach(file yxml/yxml.c jsmn/jsmn.h)
  if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${file}")
    message(FATAL_ERROR "third_party/${file} is missing: run git submodule update --init")
  endif()
endforeach()

add_library(yxml STATIC yxml/yxml.c)
target_include_directories(yxml SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/yxml")
target_compile_options(yxml PRIVATE -Wall)

add_library(jsmn INTERFACE)
target_include_directories(jsmn SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/jsmn")

# GoogleTest, for the host tests only.
if(ENABLE_TEST)
  if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/googletest/CMakeLists.txt")
    message(FATAL_ERROR "third_party/googletest is missing: run git submodule update --init")
  endif()
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
  add_subdirectory(googletest EXCLUDE_FROM_ALL)
endif()
