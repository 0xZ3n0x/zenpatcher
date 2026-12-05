// SPDX-License-Identifier: GPL-3.0-or-later
// Host tests: patch keys, copies of a patch and labels.

// Third-party Headers
#include <gtest/gtest.h>

// Project Headers
#include "patches/patch_file.hpp"
#include "patches/patch_key.hpp"

using namespace patcher;

TEST(PatchKey, Keys)
{
    uint64_t key = 0;
    EXPECT_TRUE(parseKey("00ff00ff00ff00ff", key) && key == 0x00ff00ff00ff00ffULL);
    EXPECT_TRUE(parseKey("AABBCCDDEEFF0011", key) && key == 0xaabbccddeeff0011ULL);
    EXPECT_EQ(keyHex(0xaabbccddeeff0011ULL), "aabbccddeeff0011");
    EXPECT_EQ(keyHex(1), "0000000000000001");
    // Exactly 16 hex digits: no sign, prefix or spaces.
    EXPECT_FALSE(parseKey("00ff00ff00ff00f", key));
    EXPECT_FALSE(parseKey("00ff00ff00ff00ff0", key));
    EXPECT_FALSE(parseKey("0x00ff00ff00ff00", key));
    EXPECT_FALSE(parseKey("-00ff00ff00ff00f", key));
    EXPECT_FALSE(parseKey(" 0ff00ff00ff00ff", key));
    EXPECT_FALSE(parseKey("00ff00ff00ff00fg", key));
}

TEST(PatchKey, PatchLabel)
{
    PatchEntry e;
    e.name = "60 FPS";
    EXPECT_EQ(patchLabel(e), "60 FPS");
    e.title = "Game";
    e.appVer = "01.00";
    EXPECT_EQ(patchLabel(e), "Game / 60 FPS (01.00)");
}
