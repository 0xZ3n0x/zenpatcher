// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <optional>
#include <string>
#include <string_view>

namespace patcher
{

// What the system keeps about an installed title.
struct GameInfo
{
    std::string name;    // may be empty
    std::string version; // as patches name it; may be empty
    bool isGame = true;  // false for an app (a media player, say)
};

// param.sfo, the binary parameter table of a PS4 title. The version is the
// higher of APP_VER and VERSION, as for a running game. nullopt when data
// is not such a table.
std::optional<GameInfo> parseParamSfo(std::string_view data);

// param.json of a PS5 title. The name is the one of the default language.
// nullopt when data is not a JSON object.
std::optional<GameInfo> parseParamJson(std::string_view data);

} // namespace patcher
