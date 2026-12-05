// SPDX-License-Identifier: GPL-3.0-or-later
// Host tests: game versions and the AppVer rules.

// Third-party Headers
#include <gtest/gtest.h>

// Project Headers
#include "patches/matching.hpp"
#include "patches/patch_key.hpp"
#include <unordered_set>

using namespace patcher;

TEST(Matching, Versions)
{
    EXPECT_EQ(parseVersion("01.05"), (int64_t{1} << 32 | 5 << 16));
    EXPECT_EQ(parseVersion("01.004.002"), (int64_t{1} << 32 | 4 << 16 | 2));
    EXPECT_EQ(parseVersion(" 1.0 "), parseVersion("01.00"));
    EXPECT_EQ(parseVersion("1"), -1);
    EXPECT_EQ(parseVersion("1.2.3.4"), -1);
    EXPECT_EQ(parseVersion("1..2"), -1);
    EXPECT_EQ(parseVersion(".1"), -1);
    EXPECT_EQ(parseVersion("01."), -1);
    EXPECT_EQ(parseVersion("beta"), -1);
    EXPECT_EQ(parseVersion(""), -1);

    EXPECT_EQ(higherVersion("01.004.000", "01.000.000"), "01.004.000");
    EXPECT_EQ(higherVersion("01.00", "01.10"), "01.10");

    EXPECT_TRUE(appVerMatches("01.00", "01.00"));
    EXPECT_FALSE(appVerMatches("01.00", "01.01"));
    EXPECT_TRUE(appVerMatches("01.00, 01.01", "01.01"));
    EXPECT_TRUE(appVerMatches("1.0", "01.00"));
    EXPECT_TRUE(appVerMatches("01.000.000", "01.00"));
    EXPECT_TRUE(appVerMatches("01.011.001", "1.11.1"));
    EXPECT_FALSE(appVerMatches("01.004.000", "01.004.001"));
    EXPECT_TRUE(appVerMatches("mask", "09.99"));
    EXPECT_TRUE(appVerMatches("MASK", ""));
    EXPECT_FALSE(appVerMatches("01.00", ""));
    EXPECT_FALSE(appVerMatches("01.00,,", ""));
    EXPECT_TRUE(appVerMatches("beta", "beta")); // no number: compared as text
}

TEST(Matching, VersionFits)
{
    EXPECT_TRUE(appVerFits("", "01.05") && appVerFits("mask", "01.05") && appVerFits("01.00", ""));
    EXPECT_TRUE(appVerFits("01.00, 01.05", "01.05") && !appVerFits("01.00", "01.05"));
}

TEST(Matching, GameVersion)
{
    EXPECT_EQ(gameVersion("01.09", "01.00"), "01.09"); // the update's
    EXPECT_EQ(gameVersion("01.00", "01.02"), "01.02"); // the higher one
    EXPECT_EQ(gameVersion("", "01.00"), "01.00");
    EXPECT_EQ(gameVersion("01.05", ""), "01.05");
    EXPECT_EQ(gameVersion("", "01.000.000", "01.004.000"), "01.004.000"); // a PS5 game
    EXPECT_EQ(gameVersion("", "", ""), "");
}

TEST(Matching, EntryStatus)
{
    PatchEntry e;
    e.name = "60 FPS";
    e.appVer = "01.02";
    e.appElf = "ScimitarAC2.elf";
    std::unordered_set<uint64_t> on{patchKey(e)};

    EXPECT_EQ(entryStatus(e, "ScimitarAC2.elf", "01.02", {}), EntryStatus::Off);
    EXPECT_EQ(entryStatus(e, "ScimitarAC2.elf", "01.02", on), EntryStatus::Applies);
    EXPECT_EQ(entryStatus(e, "ScimitarAC2.elf", "01.00", on), EntryStatus::OtherVersion);
    EXPECT_EQ(entryStatus(e, "eboot.bin", "01.02", on), EntryStatus::OtherElf);
    EXPECT_EQ(entryStatus(e, "ScimitarACB.elf", "01.02", on), EntryStatus::OtherElf);
    // AppElf is compared by file name, without case and without its folder.
    EXPECT_EQ(entryStatus(e, "SCIMITARAC2.ELF", "01.02", on), EntryStatus::Applies);
    PatchEntry inFolder = e;
    inFolder.appElf = "/app0/ScimitarAC2.elf";
    EXPECT_EQ(entryStatus(inFolder, "ScimitarAC2.elf", "01.02", {patchKey(inFolder)}), EntryStatus::Applies);
    // What is not known does not skip an entry.
    EXPECT_EQ(entryStatus(e, "", "", on), EntryStatus::Applies);
    e.appElf.clear(); // no AppElf: any executable
    EXPECT_EQ(entryStatus(e, "eboot.bin", "01.02", {patchKey(e)}), EntryStatus::Applies);
}
