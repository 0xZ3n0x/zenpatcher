// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <sys/types.h>
#include <functional>

// Project Headers
#include "service/game_access.hpp"

namespace patcher
{

// Stops pid with ptrace, hands work its memory (mdbg and ptrace) and lets it
// run again; false when it cannot be stopped.
bool withStoppedGame(pid_t pid, const std::function<void(const Memory&)>& work);

} // namespace patcher
