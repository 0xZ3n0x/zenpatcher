// SPDX-License-Identifier: GPL-3.0-or-later
// Host tests: enabled.txt.

// Third-party Headers
#include <gtest/gtest.h>

// Project Headers
#include "patches/enabled_list.hpp"
#include "patches/patch_file.hpp"
#include "patches/patch_key.hpp"

using namespace patcher;

static std::string readText(const char* path)
{
    std::string text;
    FILE* f = fopen(path, "r");
    if (!f)
    {
        return text;
    }
    char buf[256];
    while (fgets(buf, sizeof(buf), f))
    {
        text += buf;
    }
    fclose(f);
    return text;
}

TEST(EnabledList, EnabledList)
{
    PatchEntry a;
    a.title = "Game";
    a.name = "60 FPS";
    a.appVer = "01.00";
    a.appElf = "eboot.bin";
    PatchEntry b = a;
    EXPECT_EQ(patchKey(a), patchKey(b));
    b.name = "60 FPS ";
    EXPECT_NE(patchKey(a), patchKey(b));
    b = a;
    b.appVer = "01.01";
    EXPECT_NE(patchKey(a), patchKey(b));
    b = a;
    b.title = "Gam";
    b.name = "e60 FPS"; // field boundaries count
    EXPECT_NE(patchKey(a), patchKey(b));
    b = a;
    b.lines.push_back({}); // only the four fields count
    EXPECT_EQ(patchKey(a), patchKey(b));

    // Copies share the content ID; the note does not count, the lines do.
    b = a;
    b.note = "other words";
    EXPECT_EQ(patchContentId(a), patchContentId(b));
    PatchLine line;
    line.rawAddr = 0x401000;
    line.value = {1, 2};
    a.lines = {line};
    b.lines = {line};
    EXPECT_EQ(patchContentId(a), patchContentId(b));
    b.lines[0].value = {1, 3};
    EXPECT_NE(patchContentId(a), patchContentId(b));
    b.lines = {line};
    b.lines[0].rawAddr++;
    EXPECT_NE(patchContentId(a), patchContentId(b));
    b.lines = {line};
    b.imageBase = 0;
    EXPECT_NE(patchContentId(a), patchContentId(b));
    b = a;
    b.lines.push_back(line);
    EXPECT_NE(patchContentId(a), patchContentId(b));
    a.lines[0].pattern = {0x31, -1};
    a.lines[0].target = {};
    b = a;
    b.lines[0].target = b.lines[0].pattern;
    b.lines[0].pattern = {};
    EXPECT_NE(patchContentId(a), patchContentId(b));

    const char* path = "enabled_test.txt";
    remove(path);
    EnabledList list{path};
    EXPECT_TRUE(list.load().empty());
    EXPECT_TRUE(list.set(0x1122334455667788ull, true, "Game / 60 FPS (01.00)"));
    EXPECT_TRUE(list.set(0xaabbccddeeff0011ull, true, "line\nbreak"));
    EXPECT_TRUE(list.set(0x1122334455667788ull, true, "again")); // already on: no second line
    EXPECT_EQ(readText(path), "# Patches turned on, one per line (written by the web interface)\n"
                              "1122334455667788  # Game / 60 FPS (01.00)\n"
                              "aabbccddeeff0011  # line break\n");
    auto keys = list.load();
    EXPECT_TRUE(keys.size() == 2 && keys.count(0x1122334455667788ull) && keys.count(0xaabbccddeeff0011ull));
    EXPECT_TRUE(list.set(0x1122334455667788ull, false, ""));
    keys = list.load();
    EXPECT_TRUE(keys.size() == 1 && keys.count(0xaabbccddeeff0011ull));

    // Lines written by hand: comments, spacing and short keys.
    FILE* f = fopen(path, "w");
    fputs("# mine\n  AABBCCDDEEFF0011   # upper case\n1234 # too short\n\n0011223344556677\n", f);
    fclose(f);
    keys = list.load();
    EXPECT_TRUE(keys.size() == 2 && keys.count(0xaabbccddeeff0011ull) && keys.count(0x0011223344556677ull));
    EXPECT_TRUE(list.set(0x0011223344556677ull, false, ""));
    EXPECT_EQ(readText(path), "# mine\n  AABBCCDDEEFF0011   # upper case\n1234 # too short\n\n");
    remove(path);
}
