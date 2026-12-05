// SPDX-License-Identifier: GPL-3.0-or-later
// Host tests: the web interface's routes, JSON answers and query parameters.

// Third-party Headers
#include <gtest/gtest.h>

// Project Headers
#include "patches/patch_key.hpp"
#include "service/web_api.hpp"

using namespace patcher;

static Endpoint route(const char* method, const char* path)
{
    return endpointFor(Request{method, path, {}});
}

TEST(WebApi, Endpoints)
{
    EXPECT_EQ(route("GET", "/"), Endpoint::Page);
    EXPECT_EQ(route("GET", "/api/status"), Endpoint::Status);
    EXPECT_EQ(route("GET", "/api/patches"), Endpoint::Patches);
    EXPECT_EQ(route("POST", "/api/enable"), Endpoint::Enable);
    EXPECT_EQ(route("POST", "/api/apply"), Endpoint::Apply);
    // Calls that change something are POST only, the others GET only.
    EXPECT_EQ(route("GET", "/api/apply"), Endpoint::BadMethod);
    EXPECT_EQ(route("POST", "/api/status"), Endpoint::BadMethod);
    EXPECT_EQ(route("GET", "/api/nothing"), Endpoint::NotFound);
    EXPECT_EQ(route("GET", "/favicon.ico"), Endpoint::NotFound);
}

TEST(WebApi, StatusJson)
{
    Settings s{false, 250};
    EXPECT_EQ(statusJson("v1", s, 3, nullptr, false),
              "{\"version\":\"v1\",\"auto\":false,\"delay\":250,\"patchFiles\":3,\"game\":null}");
    RunningGame g{42, 0x400000, 0x1000, "CUSA00001", "eboot.bin", "01.02"};
    std::string json = statusJson("v1", s, 3, &g, true);
    EXPECT_NE(json.find("\"game\":{\"titleId\":\"CUSA00001\",\"version\":\"01.02\",\"elf\":\"eboot.bin\",\"pid\":42,"
                        "\"patched\":true}"),
              std::string::npos);
}

TEST(WebApi, TitlesJson)
{
    std::string json = titlesJson({{"CUSA00003", "Zeta", "", false, 0},
                                   {"CUSA00002", "Beta", "01.00", true, 2},
                                   {"CUSA00001", "Alpha", "01.00", true, 0}});
    // Installed first, each group by name.
    size_t alpha = json.find("Alpha");
    size_t beta = json.find("Beta");
    size_t zeta = json.find("Zeta");
    EXPECT_TRUE(alpha < beta && beta < zeta && zeta != std::string::npos);
    EXPECT_EQ(titlesJson({}), "{\"titles\":[]}");
}

TEST(WebApi, PatchesJson)
{
    PatchEntry e;
    e.name = "60 FPS";
    e.appVer = "01.02";
    e.appElf = "eboot.bin";
    e.lines.resize(2);
    std::vector<PatchIndex::Entry> entries{{"CUSA00001.xml", e}};
    std::unordered_set<uint64_t> on{patchKey(e)};
    RunningGame g{42, 0x400000, 0x1000, "CUSA00001", "eboot.bin", ""};

    std::string json = patchesJson("CUSA00001", "01.02", &g, entries, on);
    EXPECT_NE(json.find("\"key\":\"" + keyHex(patchKey(e)) + "\""), std::string::npos);
    EXPECT_NE(json.find("\"lines\":2,\"enabled\":true,\"status\":\"applies\""), std::string::npos);
    EXPECT_NE(json.find("\"running\":true"), std::string::npos);
    // The running game is another version.
    EXPECT_NE(patchesJson("CUSA00001", "01.00", &g, entries, on).find("\"status\":\"version\""), std::string::npos);
    // Not running: on or off, or for another version than the installed one.
    EXPECT_NE(patchesJson("CUSA00001", "01.02", nullptr, entries, {}).find("\"status\":\"off\""), std::string::npos);
    EXPECT_NE(patchesJson("CUSA00001", "01.02", nullptr, entries, on).find("\"status\":\"on\""), std::string::npos);
    EXPECT_NE(patchesJson("CUSA00001", "01.00", nullptr, entries, on).find("\"status\":\"version\""),
              std::string::npos);
}

TEST(WebApi, ConfigQuery)
{
    Settings s{true, 5000};
    EXPECT_TRUE(readConfigQuery("auto=0&delay=250", s) == nullptr && !s.autoEnabled && s.delayMs == 250);
    EXPECT_TRUE(readConfigQuery("", s) == nullptr && !s.autoEnabled && s.delayMs == 250); // nothing changes
    EXPECT_TRUE(readConfigQuery("delay=600000", s) == nullptr && s.delayMs == 600000);
    EXPECT_NE(readConfigQuery("auto=yes", s), nullptr);
    EXPECT_NE(readConfigQuery("delay=600001", s), nullptr);
    EXPECT_NE(readConfigQuery("delay=-1", s), nullptr);
    EXPECT_NE(readConfigQuery("delay=12ms", s), nullptr);
    EXPECT_NE(readConfigQuery("delay=99999999999999999999", s), nullptr);
    EXPECT_EQ(s.delayMs, 600000);
}

TEST(WebApi, EnableQuery)
{
    uint64_t key = 0;
    bool on = false;
    EXPECT_TRUE(readEnableQuery("key=00000000000000ff&on=1", key, on) && key == 0xff && on);
    EXPECT_TRUE(readEnableQuery("on=0&key=00000000000000ff", key, on) && !on);
    EXPECT_FALSE(readEnableQuery("key=00000000000000ff", key, on));
    EXPECT_FALSE(readEnableQuery("key=ff&on=1", key, on));
    EXPECT_FALSE(readEnableQuery("key=00000000000000ff&on=2", key, on));
}

TEST(WebApi, ApplyJson)
{
    ApplyResult r;
    r.applied = 2;
    r.complete = false;
    EXPECT_EQ(applyJson(r), "{\"applied\":2,\"complete\":false}");
}
