# SPDX-License-Identifier: GPL-3.0-or-later
# The host tests, built when ENABLE_TEST is on. They link ghostpatcher_core,
# the library built from src/core.

include(GoogleTest)

# core/ has one folder per folder of src/core; support/ holds what the tests share.
file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*_test.cpp")

add_executable(ghostpatcher_tests ${TEST_SOURCES})

target_include_directories(ghostpatcher_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/support")
target_compile_options(ghostpatcher_tests PRIVATE -Wall -Werror)

target_link_libraries(ghostpatcher_tests PRIVATE ghostpatcher_core GTest::gtest_main)

# Every TEST is its own ctest test. They run in the build folder, where the
# tests write their files.
gtest_discover_tests(ghostpatcher_tests WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}" DISCOVERY_TIMEOUT 60)
