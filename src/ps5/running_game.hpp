// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <sys/types.h>
#include <optional>

// Project Headers
#include "service/game_access.hpp"

namespace patcher
{

// The system process that starts apps: every game is forked from it.
inline constexpr const char* kLauncherName = "SceSysCore.elf";

// Whether pid belongs to a PS4 or PS5 title.
bool isGameProcess(pid_t pid);

// The game the system runs, found in its process list, with its version.
std::optional<RunningGame> findRunningGame();

} // namespace patcher
