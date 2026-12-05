// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <stdint.h>
#include <sys/types.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

// ptrace calls used to patch a game: stop it, read and write its memory,
// and let it run again. All return a negative value on failure.

// Attaches to pid and waits until it has stopped.
int ptAttach(pid_t pid);
// Detaches and resumes pid, delivering sig (0 for none).
int ptDetach(pid_t pid, int sig);
// Reads len bytes at addr in pid into buf (pid must be attached).
int ptRead(pid_t pid, intptr_t addr, void* buf, size_t len);
// Writes len bytes from buf to addr in pid (pid must be attached).
int ptWrite(pid_t pid, intptr_t addr, const void* buf, size_t len);

#ifdef __cplusplus
}
#endif
