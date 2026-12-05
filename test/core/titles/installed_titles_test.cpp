// SPDX-License-Identifier: GPL-3.0-or-later
// Host tests: the installed games.

// Third-party Headers
#include <gtest/gtest.h>

// Project Headers
#include "fakes.hpp"
#include "titles/installed_titles.hpp"

using namespace patcher;

TEST(InstalledTitles, Installed)
{
    EXPECT_TRUE(isTitleId("CUSA00001") && isTitleId("PPSA99999"));
    EXPECT_TRUE(!isTitleId("NPXS40000") && !isTitleId("CUSA0001") && !isTitleId("CUSA0000x") && !isTitleId(".."));

    char dir[] = "root.XXXXXX";
    EXPECT_TRUE(mkdtemp(dir));
    const std::string root = dir;
    std::vector<std::string> made;
    auto put = [&](const std::string& path, const std::string& data) {
        for (size_t slash = path.find('/', 1); slash != std::string::npos; slash = path.find('/', slash + 1))
        {
            std::string sub = root + path.substr(0, slash);
            if (mkdir(sub.c_str(), 0755) == 0)
            {
                made.push_back(sub);
            }
        }
        FILE* f = fopen((root + path).c_str(), "w");
        fwrite(data.data(), 1, data.size(), f);
        fclose(f);
        made.push_back(root + path);
    };
    put("/user/app/CUSA00001/app.pkg", "x");
    put("/system_data/priv/appmeta/CUSA00001/param.sfo", makeSfo({{"TITLE", "One"}, {"APP_VER", "01.05"}}));
    put("/mnt/ext1/user/app/PPSA00002/app.pkg", "x"); // on an extra drive
    put("/user/appmeta/PPSA00002/param.json", "{\"contentVersion\":\"01.000.000\"}");
    put("/user/app/PPSA00003/app.pkg", "x"); // an app, not a game
    put("/user/appmeta/PPSA00003/param.json", "{\"applicationCategoryType\":65536}");
    put("/user/app/CUSA00004/app.json", "x"); // a folder left behind
    put("/user/app/NPXS40000/app.pkg", "x");  // not a game's ID

    auto games = installedGames(root);
    EXPECT_EQ(games.size(), 2);
    auto one = installedGame("CUSA00001", root);
    EXPECT_TRUE(one && one->info.name == "One" && one->info.version == "01.05");
    EXPECT_TRUE(installedGame("PPSA00002", root));
    EXPECT_TRUE(!installedGame("PPSA00003", root) && !installedGame("CUSA00004", root) && !installedGame("../x", root));

    for (auto it = made.rbegin(); it != made.rend(); ++it)
    {
        remove(it->c_str());
    }
    rmdir(dir);
}
