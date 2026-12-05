// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <stdint.h>
#include <sys/types.h>
#include <string.h>
#include <sys/ptrace.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

// Third-party Headers
#include <ps5/kernel.h>

// Project Headers
#include "ps5/system/ptrace.h"

// The auth ID the kernel asks of a process that calls ptrace.
#define AUTH_ID_DEBUGGER 0x4800000000010003ULL

// PS5 restricts ptrace to processes carrying the debugger auth ID. We swap
// our own auth ID and caps for the call and restore them right after it, so
// the system auth ID is not lost.
static int debuggerPtrace(int request, pid_t pid, caddr_t addr, int data)
{
    pid_t self = getpid();
    uint64_t origAuthId = kernel_get_ucred_authid(self);
    if (!origAuthId)
    {
        return -1;
    }
    uint8_t origCaps[16];
    if (kernel_get_ucred_caps(self, origCaps) != 0)
    {
        return -1;
    }
    if (kernel_set_ucred_authid(self, AUTH_ID_DEBUGGER) != 0)
    {
        return -1;
    }
    uint8_t maxCaps[16];
    memset(maxCaps, 0xff, sizeof(maxCaps));
    if (kernel_set_ucred_caps(self, maxCaps) != 0)
    {
        kernel_set_ucred_authid(self, origAuthId);
        return -1;
    }

    int ret = (int)syscall(SYS_ptrace, request, pid, addr, data);

    // Both are put back even when one fails: returning early would leave us
    // with the debugger's credentials.
    int authRc = kernel_set_ucred_authid(self, origAuthId);
    int capsRc = kernel_set_ucred_caps(self, origCaps);
    if (authRc != 0 || capsRc != 0)
    {
        return -1;
    }
    return ret;
}

int ptAttach(pid_t pid)
{
    if (debuggerPtrace(PT_ATTACH, pid, NULL, 0) == -1)
    {
        return -1;
    }
    return waitpid(pid, NULL, 0) == -1 ? -1 : 0;
}

int ptDetach(pid_t pid, int sig)
{
    return debuggerPtrace(PT_DETACH, pid, NULL, sig) == -1 ? -1 : 0;
}

static int ptIo(pid_t pid, int op, intptr_t addr, void* buf, size_t len)
{
    struct ptrace_io_desc iod = {
        .piod_op = op,
        .piod_offs = (void*)addr,
        .piod_addr = buf,
        .piod_len = len,
    };
    return debuggerPtrace(PT_IO, pid, (caddr_t)&iod, 0);
}

int ptRead(pid_t pid, intptr_t addr, void* buf, size_t len)
{
    return ptIo(pid, PIOD_READ_D, addr, buf, len);
}

int ptWrite(pid_t pid, intptr_t addr, const void* buf, size_t len)
{
    return ptIo(pid, PIOD_WRITE_D, addr, (void*)buf, len);
}
