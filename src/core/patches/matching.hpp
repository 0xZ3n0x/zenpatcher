// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <stdint.h>
#include <string>
#include <string_view>
#include <unordered_set>

// Project Headers
#include "patches/patch_file.hpp"

namespace patcher
{

// Game versions look like "01.05" (PS4) or "01.005.000" (PS5). Returns
// major << 32 | minor << 16 | patch, or -1 when s is not two or three
// dot-separated numbers. A missing third part counts as 0.
int64_t parseVersion(std::string_view s);

// Returns the higher of two versions; a when either does not parse.
std::string_view higherVersion(std::string_view a, std::string_view b);

// The version patches are compared with, from the parameters a game carries:
// APP_VER is the installed update's, VERSION the base game's, and patches
// name either, so the higher one counts. Native PS5 games carry
// CONTENT_VERSION instead of APP_VER. Empty when none is known.
std::string gameVersion(std::string_view appVer, std::string_view version, std::string_view contentVersion = {});

// AppVer may list several versions ("01.00, 01.02"). True when one of them
// equals gameVersion (compared as numbers, so "1.0" matches "01.00"), or
// when one of them is "mask" (pattern-scan patches meant for any version).
bool appVerMatches(std::string_view appVer, std::string_view gameVersion);

// Whether an entry with this AppVer is meant for the game's version. An
// entry without AppVer fits every version, and an unknown (empty) game
// version skips nothing.
bool appVerFits(std::string_view appVer, std::string_view gameVersion);

// Whether an entry is applied to a game, and if not, why.
enum class EntryStatus
{
    Applies,
    Off,          // not turned on by the user
    OtherVersion, // AppVer does not name the game's version
    OtherElf,     // AppElf names another executable
};

// gameElf is the executable the game runs and version its version; when
// either is unknown (empty) it does not skip an entry. enabled holds the keys
// of the patches turned on.
EntryStatus entryStatus(const PatchEntry& entry, std::string_view gameElf, std::string_view version,
                        const std::unordered_set<uint64_t>& enabled);

} // namespace patcher
