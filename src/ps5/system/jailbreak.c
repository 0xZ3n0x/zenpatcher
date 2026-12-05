// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <stdint.h>
#include <sys/types.h>
#include <string.h>

// Third-party Headers
#include <ps5/kernel.h>

// Project Headers
#include "ps5/system/jailbreak.h"
#include "util/log.hpp"

// "System" auth ID on PS5: grants root filesystem access, ptrace on any
// process, and kernel read/write capability through the SDK helpers.
#define AUTH_ID_SYSTEM 0x4801000000000013ULL

// 0x80 = SCE_UCRED_ATTRS_JAILBROKEN: marks the process as outside the
// sandbox so kernel permission checks treat it as fully trusted. It is the
// low byte of the first 8 of the 32 attribute bytes, which are written as
// the number 0x80; the other 24 are kept.
#define UCRED_ATTRS_JAILBROKEN 0x80

// Logs what failed; returns -1 so a caller can return it at once.
static int fail(const char* what)
{
    LOG("GHOSTPATCHER", "jailbreak", "%s failed", what);
    return -1;
}

int escalate(pid_t pid)
{
    LOG("GHOSTPATCHER", "jailbreak", "escalating privileges for pid=%d", pid);

    if (pid <= 0 || !kernel_get_proc(pid))
    {
        return fail("kernel_get_proc");
    }
    if (kernel_set_ucred_uid(pid, 0) != 0)
    {
        return fail("set uid");
    }
    if (kernel_set_ucred_ruid(pid, 0) != 0)
    {
        return fail("set ruid");
    }
    if (kernel_set_ucred_svuid(pid, 0) != 0)
    {
        return fail("set svuid");
    }
    if (kernel_set_ucred_rgid(pid, 0) != 0)
    {
        return fail("set rgid");
    }
    if (kernel_set_ucred_svgid(pid, 0) != 0)
    {
        return fail("set svgid");
    }

    // The real root of the filesystem as the process's root and jail.
    intptr_t rootvnode = kernel_get_root_vnode();
    if (!rootvnode)
    {
        return fail("kernel_get_root_vnode");
    }
    if (kernel_set_proc_rootdir(pid, rootvnode) != 0)
    {
        return fail("set rootdir");
    }
    if (kernel_set_proc_jaildir(pid, rootvnode) != 0)
    {
        return fail("set jaildir");
    }

    if (kernel_set_ucred_authid(pid, AUTH_ID_SYSTEM) != 0)
    {
        return fail("set authid");
    }
    // All 128 capability bits set: grants every kernel privilege.
    uint8_t caps[16];
    memset(caps, 0xff, sizeof(caps));
    if (kernel_set_ucred_caps(pid, caps) != 0)
    {
        return fail("set caps");
    }
    uint8_t attrs[32];
    if (kernel_get_ucred_attrs(pid, attrs) != 0)
    {
        return fail("get attrs");
    }
    memset(attrs, 0, 8);
    attrs[0] = UCRED_ATTRS_JAILBROKEN;
    if (kernel_set_ucred_attrs(pid, attrs) != 0)
    {
        return fail("set attrs");
    }

    LOG("GHOSTPATCHER", "jailbreak", "privileges escalated pid=%d", pid);
    return 0;
}
