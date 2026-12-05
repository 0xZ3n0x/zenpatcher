// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <stdint.h>
#include <sys/types.h>
#include <sys/event.h>

// Project Headers
#include "service/config_file.hpp"
#include "service/launch_tracker.hpp"
#include "service/patch_service.hpp"

namespace patcher
{

// Turns kqueue process events and timers into the calls of a LaunchTracker,
// and does what it decides: look for the game, patch it, try again.
class KqueueWatcher
{
  public:
    KqueueWatcher(PatchService& service, ConfigFile& config, LaunchTracker& tracker)
        : m_service(service), m_config(config), m_tracker(tracker)
    {
    }

    // Waits for game launches and patches each game that starts. Returns only
    // when it cannot watch at all.
    void run();

  private:
    void handle(const struct kevent& ev);

    PatchService& m_service;
    ConfigFile& m_config;
    LaunchTracker& m_tracker;
    int m_kq = -1;
};

} // namespace patcher
