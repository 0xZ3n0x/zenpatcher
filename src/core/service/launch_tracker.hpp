// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <sys/types.h>
#include <atomic>
#include <optional>

// Project Headers
#include "service/game_access.hpp"
#include "service/patch_writer.hpp"

namespace patcher
{

// The system reports a game only some time after its executable has been
// started, so look again for a while.
constexpr int kLooks = 50;
constexpr int kLookMs = 100;

// A patch that cannot be written yet (the game is still loading) is tried
// again, waiting twice as long each time up to a limit: about a minute in all.
// Every attempt stops the game and may scan all of its code.
constexpr int kAttempts = 10;
constexpr int kRetryMs = 1500; // the first wait
constexpr int kRetryMaxMs = 8000;

// Follows game launches and decides what to do on each event.
// ps5/kqueue_watcher.cpp turns kqueue events into these calls and does what
// they return; nothing here touches the console.
class LaunchTracker
{
  public:
    // pid exited. No look follows: a game executable that comes next brings
    // its own event, and a look that found it first would find it twice.
    void onExit(pid_t pid);

    // pid started a game executable: what was patched in it, or about to be,
    // is gone. Look for the game next.
    void onGameExec(pid_t pid);

    // The sandbox folder changed (the fallback): look for the game next.
    void onSandboxChange();

    struct Look
    {
        int lookAgainMs = 0; // > 0: look again after this many ms
        int waitMs = -1;     // >= 0: the game is new; patch it after this many ms
    };
    // What a look found: the running game, or none. atStart is the one look
    // made when the watcher starts, for a game that was already open.
    Look onLook(const std::optional<RunningGame>& game, bool atStart, int delayMs);

    // Whether pid is the game waiting to be patched.
    bool isPending(pid_t pid) const
    {
        return pid != 0 && pid == m_pending;
    }
    // Stops waiting for it (auto patching turned off, or the game is gone).
    void dropPending();
    // The lines already written into the pending game.
    WrittenLines& written()
    {
        return m_written;
    }

    struct Retry
    {
        int afterMs = 0;     // > 0: try again after this many ms
        bool gaveUp = false; // something is left, but no attempt remains
    };
    // The pending game was patched with this result.
    Retry onPatched(const ApplyResult& result);

    // The game patched last, 0 when none runs. The web interface asks from
    // its own thread.
    pid_t lastPatched() const
    {
        return m_last.load();
    }

  private:
    pid_t m_pending = 0; // waiting to be patched, or patched in part
    std::atomic<pid_t> m_last{0};
    int m_attemptsLeft = 0;
    int m_retryMs = 0;
    int m_looksLeft = 0;
    WrittenLines m_written; // of the pending game
};

} // namespace patcher
