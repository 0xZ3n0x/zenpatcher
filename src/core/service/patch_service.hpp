// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <sys/types.h>
#include <mutex>
#include <optional>
#include <string>
#include <utility>

// Project Headers
#include "patches/enabled_list.hpp"
#include "patches/patch_index.hpp"
#include "service/game_access.hpp"
#include "service/patch_writer.hpp"

namespace patcher
{

// Patches the running game with the entries turned on. The watcher and the web
// interface share it from separate threads: it looks at or writes into a game
// one call at a time.
class PatchService
{
  public:
    PatchService(GameAccess access, PatchIndex& index, EnabledList& enabled)
        : m_access(std::move(access)), m_index(index), m_enabled(enabled)
    {
    }

    // The running game, if any.
    std::optional<RunningGame> findRunningGame();

    // Patches the running game when it is pid: lines in written are skipped,
    // the ones written now are added. nullopt when pid no longer runs.
    std::optional<ApplyResult> patch(pid_t pid, WrittenLines& written);

    // Patches the running game once, every line: nullopt when none runs.
    std::optional<ApplyResult> patchNow();

  private:
    ApplyResult apply(const RunningGame& game, WrittenLines& written); // m_mutex held

    GameAccess m_access;
    PatchIndex& m_index;
    EnabledList& m_enabled;
    // The SDK's kernel memory access and the auth ID swap of ptrace are not
    // known to be safe from two threads at once.
    std::mutex m_mutex;
};

} // namespace patcher
