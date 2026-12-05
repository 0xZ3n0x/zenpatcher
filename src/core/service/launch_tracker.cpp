// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <algorithm>

// Project Headers
#include "service/launch_tracker.hpp"
#include "util/log.hpp"

namespace patcher
{

void LaunchTracker::onExit(pid_t pid)
{
    if (pid != m_pending && pid != m_last)
    {
        return;
    }
    LOG("GHOSTPATCHER", "launch_tracker", "game pid=%d exited", static_cast<int>(pid));
    if (pid == m_pending)
    {
        m_pending = 0;
    }
    if (pid == m_last)
    {
        m_last = 0;
    }
}

void LaunchTracker::onGameExec(pid_t pid)
{
    LOG("GHOSTPATCHER", "launch_tracker", "pid=%d started a game executable", static_cast<int>(pid));
    if (pid == m_pending)
    {
        m_pending = 0;
    }
    if (pid == m_last)
    {
        m_last = 0;
    }
    m_looksLeft = kLooks;
}

void LaunchTracker::onSandboxChange()
{
    LOG("GHOSTPATCHER", "launch_tracker", "sandbox changed, checking for new game");
    m_looksLeft = kLooks;
}

LaunchTracker::Look LaunchTracker::onLook(const std::optional<RunningGame>& game, bool atStart, int delayMs)
{
    // Finding no game also forgets the last one, which the sandbox fallback
    // relies on for a process whose exit it does not see.
    if (!game)
    {
        if (m_last != 0 || m_pending != 0)
        {
            LOG("GHOSTPATCHER", "launch_tracker", "no game running, resetting");
        }
        m_last = 0;
        m_pending = 0;
    }
    if (!game || game->pid == m_last || game->pid == m_pending)
    {
        if (m_looksLeft == 0)
        {
            return {};
        }
        m_looksLeft--;
        return {kLookMs, -1};
    }

    LOG("GHOSTPATCHER", "launch_tracker", "new game pid=%d title=%s elf=%s base=0x%lx size=0x%lx, waiting %dms",
        game->pid, game->titleId.c_str(), game->elf.c_str(), static_cast<unsigned long>(game->base),
        static_cast<unsigned long>(game->size), delayMs);
    m_looksLeft = 0;
    m_pending = game->pid;
    // A game that was open before we started may already be patched, and a
    // pattern that has been overwritten is never found: try only once.
    m_attemptsLeft = atStart ? 1 : kAttempts;
    m_retryMs = kRetryMs;
    m_written.clear();
    return {0, delayMs};
}

void LaunchTracker::dropPending()
{
    m_pending = 0;
}

LaunchTracker::Retry LaunchTracker::onPatched(const ApplyResult& result)
{
    if (result.applied > 0)
    {
        m_last = m_pending;
    }
    if (!result.complete && --m_attemptsLeft > 0)
    {
        int wait = m_retryMs;
        m_retryMs = std::min(m_retryMs * 2, kRetryMaxMs);
        LOG("GHOSTPATCHER", "launch_tracker", "trying again in %dms, %d attempt(s) left", wait, m_attemptsLeft);
        return {wait, false};
    }
    if (!result.complete)
    {
        LOG("GHOSTPATCHER", "launch_tracker", "giving up on pid=%d", static_cast<int>(m_pending));
    }
    m_last = m_pending;
    m_pending = 0;
    return {0, !result.complete};
}

} // namespace patcher
