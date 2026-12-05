// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <stdint.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <vector>

namespace patcher
{

// Calls cb with the kinfo_proc of every process (kern.proc.proc); cb returns
// false to stop early. Entries are walked by ki_structsize, so only the
// fields read have to match the console's layout.
template <typename Fn>
void forEachProcess(Fn&& cb)
{
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t bufSize = 0;
    if (sysctl(mib, 4, nullptr, &bufSize, nullptr, 0) != 0)
    {
        return;
    }
    std::vector<uint8_t> buf(bufSize);
    if (sysctl(mib, 4, buf.data(), &bufSize, nullptr, 0) != 0)
    {
        return;
    }

    for (uint8_t* ptr = buf.data(); ptr < buf.data() + bufSize;)
    {
        const auto* ki = reinterpret_cast<const kinfo_proc*>(ptr);
        if (ki->ki_structsize <= 0)
        {
            break;
        }
        ptr += ki->ki_structsize;
        if (!cb(*ki))
        {
            break;
        }
    }
}

} // namespace patcher
