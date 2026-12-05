// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <sys/types.h>

#ifdef __cplusplus
extern "C"
{
#endif

// Gives pid root, the system auth ID, every capability and a place outside
// the sandbox. Returns a negative value on failure.
int escalate(pid_t pid);

#ifdef __cplusplus
}
#endif
