// SPDX-License-Identifier: GPL-3.0-or-later
// Host tests: config.ini.

// Standard Headers
#include <stdio.h>

// Third-party Headers
#include <gtest/gtest.h>

// Project Headers
#include "service/config_file.hpp"

using namespace patcher;

TEST(ConfigFile, ParseConfig)
{
    Settings s;
    parseConfig("patches_auto=0\npatch_delay=250\n", s);
    EXPECT_TRUE(!s.autoEnabled && s.delayMs == 250);

    // Spaces, comments, Windows line ends and unknown keys.
    s = {};
    parseConfig("# mine\r\n  patches_auto = off   # no\r\nother=1\n\npatch_delay= 900 # ms\r\n", s);
    EXPECT_TRUE(!s.autoEnabled && s.delayMs == 900);

    // A value that does not parse keeps the setting; out of range is held in.
    s = {false, 300};
    parseConfig("patch_delay=soon\npatch_delay=12x\npatch_delay=\n", s);
    EXPECT_TRUE(!s.autoEnabled && s.delayMs == 300);
    parseConfig("patch_delay=-5", s);
    EXPECT_EQ(s.delayMs, 0);
    parseConfig("patch_delay=99999999", s);
    EXPECT_EQ(s.delayMs, 600000);
    parseConfig("patches_auto=yes", s);
    EXPECT_TRUE(s.autoEnabled);
}

TEST(ConfigFile, FormatConfig)
{
    Settings s{false, 1500};
    Settings back{true, 0};
    parseConfig(formatConfig(s), back);
    EXPECT_TRUE(!back.autoEnabled && back.delayMs == 1500);
    EXPECT_EQ(formatConfig(s).rfind("# ghostpatcher settings", 0), 0);
}

TEST(ConfigFile, ConfigFile)
{
    const char* path = "config_test.ini";
    remove(path);
    ConfigFile file{path};
    // No file: the defaults.
    Settings s = file.load();
    EXPECT_TRUE(s.autoEnabled && s.delayMs == 5000);

    EXPECT_TRUE(file.save({false, 250}));
    s = file.load();
    EXPECT_TRUE(!s.autoEnabled && s.delayMs == 250);

    // A key the file no longer holds keeps the value read last.
    FILE* f = fopen(path, "w");
    fputs("patch_delay=900\n", f);
    fclose(f);
    s = file.load();
    EXPECT_TRUE(!s.autoEnabled && s.delayMs == 900);

    // A file that cannot be written.
    ConfigFile nowhere{"no-such-folder/config.ini"};
    EXPECT_FALSE(nowhere.save({}));
    remove(path);
}
