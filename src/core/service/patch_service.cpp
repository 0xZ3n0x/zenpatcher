// SPDX-License-Identifier: GPL-3.0-or-later
// Project Headers
#include "service/patch_service.hpp"
#include "util/log.hpp"

namespace patcher
{

std::optional<RunningGame> PatchService::findRunningGame()
{
    std::lock_guard<std::mutex> lock{m_mutex};
    return m_access.findRunningGame();
}

std::optional<ApplyResult> PatchService::patch(pid_t pid, WrittenLines& written)
{
    std::lock_guard<std::mutex> lock{m_mutex};
    // The game may have exited while the caller waited.
    auto game = m_access.findRunningGame();
    if (!game || game->pid != pid)
    {
        LOG("GHOSTPATCHER", "patch_service", "game pid=%d is gone, not patching", static_cast<int>(pid));
        return std::nullopt;
    }
    return apply(*game, written);
}

std::optional<ApplyResult> PatchService::patchNow()
{
    std::lock_guard<std::mutex> lock{m_mutex};
    auto game = m_access.findRunningGame();
    if (!game)
    {
        return std::nullopt;
    }
    WrittenLines written;
    return apply(*game, written);
}

ApplyResult PatchService::apply(const RunningGame& game, WrittenLines& written)
{
    LOG("GHOSTPATCHER", "patch_service", "applying — title=%s pid=%d base=0x%lx ver=%s", game.titleId.c_str(), game.pid,
        static_cast<unsigned long>(game.base), game.version.empty() ? "unknown" : game.version.c_str());

    auto entries = m_index.entriesFor(game.titleId);
    if (entries.empty())
    {
        LOG("GHOSTPATCHER", "patch_service", "no patch entries for %s", game.titleId.c_str());
        return {};
    }
    ApplyResult result;
    auto enabled = m_enabled.load();
    if (!m_access.withStoppedGame(game.pid, [&](const Memory& memory) {
            result = PatchWriter{memory, game}.apply(entries, enabled, written);
        }))
    {
        LOG("GHOSTPATCHER", "patch_service", "cannot attach to pid=%d", game.pid);
        result.complete = false;
        return result;
    }
    LOG("GHOSTPATCHER", "patch_service", "done pid=%d entries=%d%s", game.pid, result.applied,
        result.complete ? "" : ", some left");
    return result;
}

} // namespace patcher
