# SPDX-License-Identifier: GPL-3.0-or-later
# ghostpatcher_ps5: the code that needs the console, on top of
# ghostpatcher_core, and the web page and the icon as C arrays. main.cpp in
# src/ links it into the payload.

set(GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/gen")

foreach(pair "web/index.html:web_page" "assets/icon0.png:icon_png")
  string(REPLACE ":" ";" pair "${pair}")

  list(GET pair 0 input)

  list(GET pair 1 name)

  add_custom_command(
    OUTPUT "${GEN_DIR}/${name}.h"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${GEN_DIR}"
    COMMAND python3 "${PROJECT_SOURCE_DIR}/tools/embed.py" "${PROJECT_SOURCE_DIR}/${input}" ${name} > "${GEN_DIR}/${name}.h"
    DEPENDS "${PROJECT_SOURCE_DIR}/${input}" "${PROJECT_SOURCE_DIR}/tools/embed.py"
    VERBATIM
  )
endforeach()

file(GLOB PS5_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/system/*.c"
)

add_library(ghostpatcher_ps5 STATIC ${PS5_SOURCES} "${GEN_DIR}/web_page.h" "${GEN_DIR}/icon_png.h")

# Console headers are included by their path from src/ ("ps5/system/notify.h").
target_include_directories(ghostpatcher_ps5 PUBLIC "${PROJECT_SOURCE_DIR}/src" "${GEN_DIR}")

target_compile_options(ghostpatcher_ps5 PRIVATE -Wall -Werror)

target_link_libraries(ghostpatcher_ps5 PUBLIC ghostpatcher_core kernel_sys SceSystemService SceUserService)
