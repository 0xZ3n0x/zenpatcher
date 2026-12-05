# SPDX-License-Identifier: GPL-3.0-or-later
# src/core builds everywhere. The payload, main.cpp on top of src/ps5, only
# with the SDK's toolchain.

add_subdirectory(core)

if(PS5)
  add_subdirectory(ps5)

  add_executable(ghostpatcher main.cpp)

  set_target_properties(ghostpatcher PROPERTIES OUTPUT_NAME ghostpatcher.elf RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

  target_compile_options(ghostpatcher PRIVATE -Wall -Werror)

  target_compile_definitions(ghostpatcher PRIVATE "VERSION_TAG=\"v${PROJECT_VERSION}\"")

  target_link_libraries(ghostpatcher PRIVATE ghostpatcher_ps5)

  add_custom_command(TARGET ghostpatcher POST_BUILD COMMAND "${CMAKE_STRIP}" --strip-all "$<TARGET_FILE:ghostpatcher>")

  # The file to publish: build/<preset>/release/ghostpatcher.elf, without the
  # compiler note and with the folders of this machine taken out
  # (tools/scrub_paths.py fails the build when one is left), and its SHA-256.
  # Build it from a clean checkout of the tag with the workflow ps5-release.
  set(RELEASE_DIR "${CMAKE_BINARY_DIR}/release")

  add_custom_target(release
    COMMAND ${CMAKE_COMMAND} -E make_directory "${RELEASE_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:ghostpatcher>" "${RELEASE_DIR}/ghostpatcher.elf"
    COMMAND "${PS5_PAYLOAD_SDK}/bin/prospero-objcopy" --remove-section=.comment "${RELEASE_DIR}/ghostpatcher.elf"
    COMMAND python3 "${PROJECT_SOURCE_DIR}/tools/scrub_paths.py" "${RELEASE_DIR}/ghostpatcher.elf"
    COMMAND ${CMAKE_COMMAND} -E chdir "${RELEASE_DIR}" ${CMAKE_COMMAND} -E sha256sum ghostpatcher.elf > "${RELEASE_DIR}/ghostpatcher.elf.sha256"
    DEPENDS ghostpatcher
    VERBATIM
  )

  # Sends the elf to the console's ELF loader at $PS5_HOST, read when the
  # target runs so that no address is kept in the build folder.
  set(PS5_PORT 9021 CACHE STRING "Port of the console's ELF loader")

  add_custom_target(deploy
    COMMAND sh -c "test -n \"$PS5_HOST\" || { echo 'Set PS5_HOST to the console address, e.g. PS5_HOST=192.168.1.20'; exit 1; }; nc --send-only \"$PS5_HOST\" \"$1\" < \"$2\"" sh ${PS5_PORT} "$<TARGET_FILE:ghostpatcher>"
    DEPENDS ghostpatcher
    VERBATIM
  )
endif()
