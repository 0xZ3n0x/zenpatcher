// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <strings.h>

// Project Headers
#include "patches/matching.hpp"
#include "patches/patch_key.hpp"
#include "util/text.hpp"

namespace patcher
{

int64_t parseVersion(std::string_view s)
{
    s = trim(s);
    int64_t parts[3] = {0, 0, 0};
    size_t part = 0;
    bool digit = false; // the current part has at least one digit
    for (char c : s)
    {
        if (c == '.')
        {
            if (!digit || ++part > 2)
            {
                return -1;
            }
            digit = false;
            continue;
        }
        if (c < '0' || c > '9' || parts[part] > 0xffff)
        {
            return -1;
        }
        parts[part] = parts[part] * 10 + (c - '0');
        digit = true;
    }
    if (!digit || part == 0 || parts[0] > 0xffff || parts[1] > 0xffff || parts[2] > 0xffff)
    {
        return -1;
    }
    return parts[0] << 32 | parts[1] << 16 | parts[2];
}

std::string_view higherVersion(std::string_view a, std::string_view b)
{
    int64_t va = parseVersion(a);
    int64_t vb = parseVersion(b);
    if (va < 0 || vb < 0)
    {
        return a;
    }
    return vb > va ? b : a;
}

std::string gameVersion(std::string_view appVer, std::string_view version, std::string_view contentVersion)
{
    if (appVer.empty())
    {
        appVer = contentVersion;
    }
    if (appVer.empty())
    {
        return std::string{version};
    }
    if (version.empty())
    {
        return std::string{appVer};
    }
    return std::string{higherVersion(appVer, version)};
}

bool appVerMatches(std::string_view appVer, std::string_view gameVersion)
{
    int64_t game = parseVersion(gameVersion);
    while (!appVer.empty())
    {
        size_t comma = appVer.find(',');
        std::string_view item = trim(appVer.substr(0, comma));
        appVer = comma == std::string_view::npos ? std::string_view{} : appVer.substr(comma + 1);
        if (item.empty())
        {
            continue;
        }

        if (item.size() == 4 && strncasecmp(item.data(), "mask", 4) == 0)
        {
            return true;
        }
        int64_t v = parseVersion(item);
        if (v >= 0 ? v == game : item == trim(gameVersion))
        {
            return true;
        }
    }
    return false;
}

bool appVerFits(std::string_view appVer, std::string_view gameVersion)
{
    // appVerMatches against no version is true only for "mask".
    return appVer.empty() || gameVersion.empty() || appVerMatches(appVer, "") || appVerMatches(appVer, gameVersion);
}

// Whether path names the file name (without case), whatever its directory.
static bool sameFileName(std::string_view path, std::string_view name)
{
    size_t slash = path.find_last_of('/');
    if (slash != std::string_view::npos)
    {
        path.remove_prefix(slash + 1);
    }
    return path.size() == name.size() && strncasecmp(path.data(), name.data(), name.size()) == 0;
}

EntryStatus entryStatus(const PatchEntry& entry, std::string_view gameElf, std::string_view version,
                        const std::unordered_set<uint64_t>& enabled)
{
    if (!enabled.count(patchKey(entry)))
    {
        return EntryStatus::Off;
    }
    if (!appVerFits(entry.appVer, version))
    {
        return EntryStatus::OtherVersion;
    }
    // AppElf names the executable the patch was made for; a game that
    // starts several executables gets each patch only in its own one.
    if (!entry.appElf.empty() && !gameElf.empty() && !sameFileName(entry.appElf, gameElf))
    {
        return EntryStatus::OtherElf;
    }
    return EntryStatus::Applies;
}

} // namespace patcher
