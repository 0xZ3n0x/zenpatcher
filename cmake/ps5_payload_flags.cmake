# SPDX-License-Identifier: GPL-3.0-or-later
# Flags for every target of the payload build, third_party included: size,
# link-time optimisation and the console's target. Included only with the
# SDK's toolchain.

add_compile_options(-Os -flto)
# __FILE__ and debug info name files from the repository, not this machine.
add_compile_options("-ffile-prefix-map=${PROJECT_SOURCE_DIR}=.")
add_link_options(-flto -Wl,--gc-sections)
# The SDK's compiler wrappers add these themselves; they are repeated so that
# compile_commands.json alone tells an editor how to read the code.
add_compile_options(
  -target x86_64-sie-ps5
  -isysroot "${PS5_PAYLOAD_SDK}"
  "$<$<COMPILE_LANGUAGE:CXX>:-stdlib++-isystem;${PS5_PAYLOAD_SDK}/target/include/c++/v1>"
)
