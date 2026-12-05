// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Project Headers
#include "titles/app_params.hpp"

namespace patcher
{

// The installed titles, found in the folders the system keeps them in.
// Everything is read on each call; there are few games and the files are
// small. root is put before every path: "" on the console.

struct InstalledGame
{
    std::string titleId;
    GameInfo info; // name and version empty when its parameters cannot be read
};

// True for a PS4 or PS5 title ID: CUSA or PPSA and five digits.
bool isTitleId(std::string_view s);

// The games (not the apps) installed internally or on an extra drive.
std::vector<InstalledGame> installedGames(const std::string& root = {});

// One of them, or nullopt when titleId is not an installed game.
std::optional<InstalledGame> installedGame(std::string_view titleId, const std::string& root = {});

// Where the system keeps a title's icon (a PNG); titleId must be a title ID.
std::string iconPath(std::string_view titleId, const std::string& root = {});

} // namespace patcher
