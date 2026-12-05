// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <stdint.h>
#include <sys/types.h>
#include <sys/mman.h>
#include <vector>

// Third-party Headers
extern "C"
{
#include <ps5/kernel.h>
#include <ps5/mdbg.h>
}

// Project Headers
#include "ps5/game_memory.hpp"
#include "ps5/system/ptrace.h"
#include "util/log.hpp"

namespace patcher
{

namespace
{

constexpr uintptr_t roundPgDown(uintptr_t x) noexcept
{
    return x & ~(kPageSize - 1);
}

constexpr uintptr_t roundPgUp(uintptr_t x) noexcept
{
    return (x + kPageSize - 1) & ~(kPageSize - 1);
}

// RAII guard that adds protection bits to the pages of a range on construction
// and puts the old protection back on destruction, so patched data stays
// writable and patched code executable. The target process is already stopped
// via PT_ATTACH for the lifetime of this guard, so there is no race with
// execution.
//
// kernel_mprotect rewrites the protection of every map entry the range
// touches, as a whole, so the old value is read and restored page by page:
// a range over two entries gets each one's own protection back. A page that
// already has the bits, or whose protection cannot be read, is left alone.
class MprotectGuard
{
  public:
    MprotectGuard(pid_t pid, intptr_t addr, size_t len, int add)
        : m_pid(pid), m_page(static_cast<intptr_t>(roundPgDown(static_cast<uintptr_t>(addr)))), m_add(add)
    {
        intptr_t end = static_cast<intptr_t>(roundPgUp(static_cast<uintptr_t>(addr) + len));
        // Read everything first: changing one page changes its whole entry.
        for (intptr_t page = m_page; page < end; page += kPageSize)
        {
            m_old.push_back(kernel_get_vmem_protection(pid, page, kPageSize));
        }
        for (size_t i = 0; i < m_old.size(); i++)
        {
            if (needsChange(m_old[i]))
            {
                kernel_mprotect(pid, pageAt(i), kPageSize, m_old[i] | m_add);
            }
        }
    }
    ~MprotectGuard()
    {
        for (size_t i = 0; i < m_old.size(); i++)
        {
            if (needsChange(m_old[i]))
            {
                kernel_mprotect(m_pid, pageAt(i), kPageSize, m_old[i]);
            }
        }
    }
    MprotectGuard(const MprotectGuard&) = delete;
    MprotectGuard& operator=(const MprotectGuard&) = delete;

  private:
    bool needsChange(int old) const
    {
        return old >= 0 && (old & m_add) != m_add;
    }
    intptr_t pageAt(size_t i) const
    {
        return m_page + static_cast<intptr_t>(i * kPageSize);
    }

    pid_t m_pid;
    intptr_t m_page;
    int m_add;
    std::vector<int> m_old; // one per page
};

// The code of PS5 games is mapped execute-only, which ptrace cannot see
// through; the debugger call mdbg reads it. Should mdbg fail, ptrace is tried,
// then ptrace with read permission added.
bool readGame(pid_t pid, intptr_t addr, uint8_t* buf, size_t len)
{
    if (mdbg_copyout(pid, addr, buf, len) == 0)
    {
        return true;
    }
    if (ptRead(pid, addr, buf, len) >= 0)
    {
        return true;
    }
    MprotectGuard guard(pid, addr, len, PROT_READ);
    if (ptRead(pid, addr, buf, len) < 0)
    {
        return false;
    }
    LOG("GHOSTPATCHER", "game_memory", "read needed PROT_READ added addr=0x%lx len=%zu",
        static_cast<unsigned long>(addr), len);
    return true;
}

bool writeGame(pid_t pid, intptr_t addr, const uint8_t* data, size_t len)
{
    MprotectGuard guard(pid, addr, len, PROT_READ | PROT_WRITE);
    return ptWrite(pid, addr, data, len) >= 0;
}

} // namespace

bool withStoppedGame(pid_t pid, const std::function<void(const Memory&)>& work)
{
    if (ptAttach(pid) < 0)
    {
        return false;
    }
    Memory memory{[pid](intptr_t addr, uint8_t* buf, size_t len) { return readGame(pid, addr, buf, len); },
                  [pid](intptr_t addr, const uint8_t* data, size_t len) { return writeGame(pid, addr, data, len); }};
    work(memory);
    ptDetach(pid, 0);
    return true;
}

} // namespace patcher
