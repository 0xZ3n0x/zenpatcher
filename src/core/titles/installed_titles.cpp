// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <dirent.h>
#include <sys/stat.h>
#include <unordered_set>

// Project Headers
#include "titles/installed_titles.hpp"
#include "util/file.hpp"
#include "util/paths.hpp"

namespace patcher
{

namespace
{

// A title is installed when one of these holds <titleId>/app.pkg.
bool hasPackage(std::string_view titleId, const std::string& root)
{
    for (const char* dir : kAppDirs)
    {
        struct stat st;
        if (stat((root + dir + "/" + std::string{titleId} + "/app.pkg").c_str(), &st) == 0)
        {
            return true;
        }
    }
    return false;
}

GameInfo readInfo(std::string_view titleId, const std::string& root)
{
    std::optional<GameInfo> info;
    std::string id{titleId};
    if (titleId.substr(0, 4) == "CUSA")
    {
        info = parseParamSfo(File{(root + kPs4MetaDir + "/" + id + "/param.sfo").c_str()}.readAll());
    }
    else
    {
        info = parseParamJson(File{(root + kPs5MetaDir + "/" + id + "/param.json").c_str()}.readAll());
    }
    return info ? *info : GameInfo{};
}

} // namespace

bool isTitleId(std::string_view s)
{
    if (s.size() != 9 || (s.substr(0, 4) != "CUSA" && s.substr(0, 4) != "PPSA"))
    {
        return false;
    }
    return s.substr(4).find_first_not_of("0123456789") == std::string_view::npos;
}

std::optional<InstalledGame> installedGame(std::string_view titleId, const std::string& root)
{
    if (!isTitleId(titleId) || !hasPackage(titleId, root))
    {
        return std::nullopt;
    }
    InstalledGame game{std::string{titleId}, readInfo(titleId, root)};
    if (!game.info.isGame)
    {
        return std::nullopt;
    }
    return game;
}

std::vector<InstalledGame> installedGames(const std::string& root)
{
    std::vector<InstalledGame> games;
    std::unordered_set<std::string> seen;
    for (const char* dir : kAppDirs)
    {
        DIR* d = opendir((root + dir).c_str());
        if (!d)
        {
            continue;
        }
        struct dirent* ent;
        while ((ent = readdir(d)))
        {
            if (!isTitleId(ent->d_name) || !seen.insert(ent->d_name).second)
            {
                continue;
            }
            if (auto game = installedGame(ent->d_name, root))
            {
                games.push_back(std::move(*game));
            }
        }
        closedir(d);
    }
    return games;
}

std::string iconPath(std::string_view titleId, const std::string& root)
{
    return root + kPs5MetaDir + "/" + std::string{titleId} + "/icon0.png";
}

} // namespace patcher
