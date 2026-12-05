# SPDX-License-Identifier: GPL-3.0-or-later
# ghostpatcher_core: util, patches, titles and service, which need no console
# headers. The payload links it, and on the host the tests do. Its headers are
# included by their path from here ("patches/patch_file.hpp"). LOG in
# util/log.hpp writes to klog in the payload; on the host it does nothing.

file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

add_library(ghostpatcher_core STATIC ${CORE_SOURCES})

target_include_directories(ghostpatcher_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

target_compile_options(ghostpatcher_core
  PUBLIC "$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions;-fno-rtti>"
  PRIVATE -Wall -Werror
)

target_compile_definitions(ghostpatcher_core PUBLIC "$<$<BOOL:${PS5}>:LOGGING>")

target_link_libraries(ghostpatcher_core PUBLIC yxml jsmn)
