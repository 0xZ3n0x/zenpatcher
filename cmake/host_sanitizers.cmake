# SPDX-License-Identifier: GPL-3.0-or-later
# AddressSanitizer and UndefinedBehaviorSanitizer for every target of the host
# build, GoogleTest included. Included when ENABLE_SANITIZE is on.

set(SANITIZE_FLAGS -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer -g)
add_compile_options(${SANITIZE_FLAGS})
add_link_options(${SANITIZE_FLAGS})
