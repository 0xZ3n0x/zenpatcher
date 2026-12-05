// SPDX-License-Identifier: GPL-3.0-or-later
// Host tests: the patch service and the web interface over a fake game.

// Standard Headers
#include <stdio.h>
#include <stdlib.h>
#include <string>

// Third-party Headers
#include <gtest/gtest.h>

// Project Headers
#include "fakes.hpp"
#include "patches/enabled_list.hpp"
#include "patches/patch_index.hpp"
#include "patches/patch_key.hpp"
#include "service/config_file.hpp"
#include "service/patch_service.hpp"
#include "service/web_api.hpp"

using namespace patcher;

namespace
{

constexpr intptr_t kBase = 0x10000000;

// A folder with one patch file for CUSA00001 that writes 0x90 at 0x400010,
// a config.ini and an enabled.txt.
struct ServiceFolder
{
    ServiceFolder() : memory{kBase, 0x1000}, fake{memory}
    {
        EXPECT_TRUE(mkdtemp(dir));
        std::string xml = std::string{dir} + "/CUSA00001.xml";
        FILE* f = fopen(xml.c_str(), "w");
        fputs("<Patch><TitleID><ID>CUSA00001</ID></TitleID>"
              "<Metadata Title=\"Game\" Name=\"nop\" AppVer=\"01.00\"><PatchList>"
              "<Line Type=\"bytes\" Address=\"0x400010\" Value=\"90\"/>"
              "</PatchList></Metadata></Patch>",
              f);
        fclose(f);
    }

    // Only .xml files are patch files, so the others can share the folder.
    std::string path(const char* name) const
    {
        return std::string{dir} + "/" + name;
    }

    char dir[32] = "service.XXXXXX";
    FakeMemory memory;
    FakeGame fake;
};

RunningGame game(pid_t pid)
{
    return RunningGame{pid, kBase, 0x1000, "CUSA00001", "eboot.bin", "01.00"};
}

uint64_t onlyKey(PatchIndex& index)
{
    return patchKey(index.entriesFor("CUSA00001").at(0).entry);
}

Response call(WebApi& api, const char* method, const char* path, const char* query = "")
{
    return api.handle(Request{method, path, query});
}

} // namespace

TEST(PatchService, PatchService)
{
    ServiceFolder s;
    PatchIndex index{s.dir};
    EnabledList enabled{s.path("enabled.txt")};
    PatchService service{s.fake.access(), index, enabled};
    WrittenLines written;

    // No game: nothing to patch, and nothing is stopped.
    EXPECT_FALSE(service.patchNow());
    EXPECT_FALSE(service.patch(42, written));
    EXPECT_EQ(s.fake.stops, 0);

    // A game, but the patch is off: stopped, nothing written, running again.
    s.fake.game = game(42);
    auto result = service.patch(42, written);
    EXPECT_TRUE(result && result->applied == 0 && result->complete);
    EXPECT_TRUE(s.fake.stops == 1 && s.fake.resumes == 1);
    EXPECT_EQ(s.memory.at(kBase + 0x10, 1), Bytes{0x00});

    // Turned on: written, and the game runs again.
    EXPECT_TRUE(enabled.set(onlyKey(index), true, "nop"));
    result = service.patch(42, written);
    EXPECT_TRUE(result && result->applied == 1 && result->complete);
    EXPECT_EQ(s.memory.at(kBase + 0x10, 1), Bytes{0x90});
    EXPECT_EQ(s.fake.resumes, s.fake.stops);

    // The game asked for is not the one that runs.
    EXPECT_FALSE(service.patch(43, written));

    // The game cannot be stopped: something is left to try again.
    s.fake.refuseStop = true;
    WrittenLines fresh;
    result = service.patch(42, fresh);
    EXPECT_TRUE(result && !result->complete);
}

TEST(PatchService, WebApi)
{
    ServiceFolder s;
    PatchIndex index{s.dir};
    EnabledList enabled{s.path("enabled.txt")};
    ConfigFile config{s.path("config.ini")};
    PatchService service{s.fake.access(), index, enabled};
    LaunchTracker tracker;
    WebApi api{service, tracker, index, config, enabled, {"<html></html>", "v9", "no-such-root"}};

    Response page = call(api, "GET", "/");
    EXPECT_TRUE(page.code == 200 && page.body == "<html></html>" && page.type.find("text/html") == 0);
    EXPECT_EQ(call(api, "GET", "/api/nothing").code, 404);
    EXPECT_EQ(call(api, "GET", "/api/apply").code, 405);

    // No game runs.
    Response status = call(api, "GET", "/api/status");
    EXPECT_TRUE(status.code == 200 && status.body.find("\"version\":\"v9\"") != std::string::npos &&
                status.body.find("\"patchFiles\":1") != std::string::npos &&
                status.body.find("\"game\":null") != std::string::npos);
    EXPECT_EQ(call(api, "POST", "/api/apply").code, 409);
    EXPECT_NE(call(api, "GET", "/api/patches").body.find("\"titleId\":null"), std::string::npos);

    // The title has a patch file but is not installed.
    Response titles = call(api, "GET", "/api/titles");
    EXPECT_NE(titles.body.find("\"CUSA00001\""), std::string::npos);
    EXPECT_EQ(call(api, "GET", "/api/icon", "title=bad").code, 400);
    EXPECT_EQ(call(api, "GET", "/api/icon", "title=CUSA00001").code, 404);

    // Turning a patch on needs a known key; without a title, a running game.
    std::string key = keyHex(onlyKey(index));
    EXPECT_EQ(call(api, "POST", "/api/enable", "key=12&on=1").code, 400);
    EXPECT_EQ(call(api, "POST", "/api/enable", ("key=" + key + "&on=1").c_str()).code, 409);
    EXPECT_EQ(call(api, "POST", "/api/enable", "key=0000000000000001&on=1&title=CUSA00001").code, 404);
    std::string query = "key=" + key + "&on=1&title=CUSA00001";
    EXPECT_EQ(call(api, "POST", "/api/enable", query.c_str()).code, 200);
    EXPECT_TRUE(enabled.load().count(onlyKey(index)));

    // With the game running, apply writes the patch.
    s.fake.game = game(42);
    Response applied = call(api, "POST", "/api/apply");
    EXPECT_TRUE(applied.code == 200 && s.memory.at(kBase + 0x10, 1) == Bytes{0x90});
    status = call(api, "GET", "/api/status");
    EXPECT_TRUE(status.body.find("\"titleId\":\"CUSA00001\"") != std::string::npos &&
                status.body.find("\"patched\":false") != std::string::npos);

    // Settings are written to config.ini; a bad one is refused.
    EXPECT_NE(call(api, "POST", "/api/config", "auto=0&delay=100").body.find("\"auto\":false"), std::string::npos);
    EXPECT_EQ(config.load().delayMs, 100);
    EXPECT_EQ(call(api, "POST", "/api/config", "delay=x").code, 400);
}
