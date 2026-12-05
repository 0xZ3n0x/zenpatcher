// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <stdint.h>
#include <sys/types.h>
#include <string.h>
#include <sys/event.h>
#include <sys/stat.h>
#include <unistd.h>

// Project Headers
#include "ps5/kqueue_watcher.hpp"
#include "ps5/running_game.hpp"
#include "ps5/system/notify.h"
#include "ps5/system/process.hpp"
#include "service/config_file.hpp"
#include "service/launch_tracker.hpp"
#include "util/file.hpp"
#include "util/log.hpp"

namespace patcher
{

// kevent udata values that tell the events apart.
static constexpr uintptr_t kUdataProcess = 1; // a watched process: ident is the pid
static constexpr uintptr_t kUdataDelay = 2;   // time to apply or retry; ident is the pid
static constexpr uintptr_t kUdataLook = 3;    // time to look for a game again
static constexpr uintptr_t kUdataStart = 4;   // the look for a game already running at start
static constexpr uintptr_t kUdataSandbox = 5; // the sandbox folder changed (fallback)

static constexpr uintptr_t kLookIdent = 0; // no game has pid 0; the first look uses it too

// Starts a one-shot timer; one with the same ident is replaced. A timer left
// over from a game that has since exited is ignored when it fires.
static bool startTimer(int kq, uintptr_t ident, uintptr_t udata, int ms)
{
    struct kevent ch;
    EV_SET(&ch, ident, EVFILT_TIMER, EV_ADD | EV_ONESHOT, 0, ms > 0 ? ms : 1, reinterpret_cast<void*>(udata));
    return kevent(kq, &ch, 1, nullptr, 0, nullptr) == 0;
}

// Asks for the events of a process and of every process it forks from now on.
static bool watchProcess(int kq, pid_t pid)
{
    struct kevent ch;
    EV_SET(&ch, pid, EVFILT_PROC, EV_ADD | EV_CLEAR, NOTE_FORK | NOTE_EXEC | NOTE_EXIT | NOTE_TRACK, 0,
           reinterpret_cast<void*>(kUdataProcess));
    return kevent(kq, &ch, 1, nullptr, 0, nullptr) == 0;
}

// Watches the system's app launcher, so that its children (the games) are
// watched from their first moment. Nothing is written into it.
static bool watchLauncher(int kq)
{
    pid_t launcher = 0;
    forEachProcess([&](const kinfo_proc& ki) {
        if (strcmp(ki.ki_comm, kLauncherName) != 0 || ki.ki_ppid != 1)
        {
            return true;
        }
        launcher = ki.ki_pid;
        return false;
    });
    return launcher > 0 && watchProcess(kq, launcher);
}

// The fallback where the launcher cannot be watched: the sandbox folder
// changes when a game starts or exits. It tells of a start later, and not of
// a game that starts another executable.
static bool watchSandbox(int kq, int fd)
{
    struct kevent ch;
    EV_SET(&ch, fd, EVFILT_VNODE, EV_ADD | EV_CLEAR, NOTE_WRITE, 0, reinterpret_cast<void*>(kUdataSandbox));
    return fd >= 0 && kevent(kq, &ch, 1, nullptr, 0, nullptr) == 0;
}

void KqueueWatcher::handle(const struct kevent& ev)
{
    uintptr_t udata = reinterpret_cast<uintptr_t>(ev.udata);
    pid_t pid = static_cast<pid_t>(ev.ident);
    switch (udata)
    {
    case kUdataDelay: {
        if (!m_tracker.isPending(pid))
        {
            return;
        }
        if (!m_config.load().autoEnabled)
        {
            m_tracker.dropPending();
            return;
        }
        auto result = m_service.patch(pid, m_tracker.written());
        if (!result)
        {
            m_tracker.dropPending();
            return;
        }
        if (result->applied > 0)
        {
            notify("ghostpatcher: %d patch(es) applied", result->applied);
        }
        LaunchTracker::Retry retry = m_tracker.onPatched(*result);
        if (retry.afterMs > 0)
        {
            startTimer(m_kq, ev.ident, kUdataDelay, retry.afterMs);
        }
        if (retry.gaveUp)
        {
            notify("ghostpatcher: some patches could not be applied");
        }
        return;
    }
    case kUdataProcess:
        if (ev.fflags & NOTE_TRACKERR)
        {
            LOG("GHOSTPATCHER", "kqueue_watcher", "cannot follow a child of pid=%d", static_cast<int>(pid));
        }
        if (ev.fflags & NOTE_EXIT)
        {
            m_tracker.onExit(pid);
            return;
        }
        if (!(ev.fflags & NOTE_EXEC) || !isGameProcess(pid))
        {
            return;
        }
        m_tracker.onGameExec(pid);
        break;
    case kUdataSandbox:
        m_tracker.onSandboxChange();
        break;
    case kUdataLook:
    case kUdataStart:
        break;
    default:
        return;
    }

    // Look for a game that has started or exited.
    Settings settings = m_config.load();
    if (!settings.autoEnabled)
    {
        return;
    }
    auto game = m_service.findRunningGame();
    LaunchTracker::Look look = m_tracker.onLook(game, udata == kUdataStart, settings.delayMs);
    if (look.lookAgainMs > 0)
    {
        startTimer(m_kq, kLookIdent, kUdataLook, look.lookAgainMs);
    }
    if (look.waitMs < 0)
    {
        return;
    }
    // Wait for the delay in the event loop, not by sleeping, so a game that
    // exits meanwhile is noticed.
    if (!startTimer(m_kq, static_cast<uintptr_t>(game->pid), kUdataDelay, look.waitMs))
    {
        LOGE("GHOSTPATCHER", "kqueue_watcher", "cannot start the delay timer");
        m_tracker.dropPending();
        return;
    }
    // A game found at start was forked before we watched the launcher.
    if (!watchProcess(m_kq, game->pid))
    {
        LOGE("GHOSTPATCHER", "kqueue_watcher", "cannot watch the game");
    }
}

void KqueueWatcher::run()
{
    LOG("GHOSTPATCHER", "kqueue_watcher", "watcher starting");

    File kq{kqueue()};
    if (!kq)
    {
        LOGE("GHOSTPATCHER", "kqueue_watcher", "kqueue failed");
        return;
    }
    m_kq = kq;

    File sandbox; // open only when it is what we watch
    if (!watchLauncher(kq))
    {
        LOGE("GHOSTPATCHER", "kqueue_watcher", "cannot watch the app launcher, watching the sandbox folder");
        sandbox = File{"/mnt/sandbox"};
        if (!watchSandbox(kq, sandbox))
        {
            LOGE("GHOSTPATCHER", "kqueue_watcher", "cannot watch the sandbox folder, aborting watcher");
            notify("ghostpatcher: cannot watch for games");
            return;
        }
    }
    LOG("GHOSTPATCHER", "kqueue_watcher", "kqueue ready");

    // A game that is already open brings no event: look once.
    if (!startTimer(m_kq, kLookIdent, kUdataStart, 1))
    {
        LOGE("GHOSTPATCHER", "kqueue_watcher", "cannot look for a running game");
    }

    while (true)
    {
        struct kevent ev;
        if (kevent(kq, nullptr, 0, &ev, 1, nullptr) <= 0)
        {
            continue;
        }
        handle(ev);
    }
}

} // namespace patcher
