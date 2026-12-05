// SPDX-License-Identifier: GPL-3.0-or-later
// Host tests: patch file parsing: line types, values, patterns, metadata, addresses and the document.

// Third-party Headers
#include <gtest/gtest.h>

// Project Headers
#include "patches/patch_file.hpp"

using namespace patcher;

using Bytes = std::vector<uint8_t>;

// Wraps lines in a file for CUSA00001 with one entry.
static std::string onePatch(const std::string& lines, const std::string& metadataAttrs = "")
{
    return "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
           "<Patch><TitleID><ID>CUSA00001</ID></TitleID>"
           "<Metadata Name=\"n\" AppVer=\"01.00\"" +
           metadataAttrs + "><PatchList>" + lines + "</PatchList></Metadata></Patch>";
}

// Value of the only line of a one-line patch; {0xEE} when it was skipped.
static Bytes valueOf(const std::string& type, const std::string& value)
{
    GamePatch p =
        parsePatchFile(onePatch("<Line Type=\"" + type + "\" Address=\"0x400000\" Value=\"" + value + "\"/>"));
    if (p.entries.size() != 1 || p.entries[0].lines.size() != 1)
    {
        return {0xEE};
    }
    return p.entries[0].lines[0].value;
}

TEST(PatchFile, IntegerValues)
{
    EXPECT_EQ(valueOf("byte", "0x90"), (Bytes{0x90}));
    EXPECT_EQ(valueOf("byte", "255"), (Bytes{0xff}));
    EXPECT_EQ(valueOf("byte", "256"), (Bytes{0xEE}));
    EXPECT_EQ(valueOf("byte", "-1"), (Bytes{0xff}));
    EXPECT_EQ(valueOf("bytes16", "#1234"), (Bytes{0x34, 0x12}));
    EXPECT_EQ(valueOf("bytes16", "4660"), (Bytes{0x34, 0x12}));
    EXPECT_EQ(valueOf("bytes32", "$DEADBEEF"), (Bytes{0xef, 0xbe, 0xad, 0xde}));
    EXPECT_EQ(valueOf("bytes32", "+1"), (Bytes{1, 0, 0, 0}));
    EXPECT_EQ(valueOf("bytes64", "-2"), (Bytes{0xfe, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff}));
    EXPECT_EQ(valueOf("bytes32", "12ab"), (Bytes{0xEE})); // hex needs a prefix
}

TEST(PatchFile, OtherValues)
{
    EXPECT_EQ(valueOf("bytes", "9090"), (Bytes{0x90, 0x90}));
    EXPECT_EQ(valueOf("bytes", "0x48 8B C3"), (Bytes{0x48, 0x8b, 0xc3}));
    EXPECT_EQ(valueOf("bytes", "909"), (Bytes{0xEE}));
    EXPECT_EQ(valueOf("float32", "1.0"), (Bytes{0x00, 0x00, 0x80, 0x3f}));
    EXPECT_EQ(valueOf("float64", "-2"), (Bytes{0, 0, 0, 0, 0, 0, 0x00, 0xc0}));
    EXPECT_EQ(valueOf("utf8", "A&amp;B\\n\\0"), (Bytes{'A', '&', 'B', '\n', 0}));
    EXPECT_EQ(valueOf("utf8", "&#x41;\\x42"), (Bytes{'A', 'B'}));
    EXPECT_EQ(valueOf("utf16", "A\xF0\x9F\x98\x80"), (Bytes{'A', 0, 0x3d, 0xd8, 0x00, 0xde}));
    EXPECT_EQ(valueOf("nosuchtype", "00"), (Bytes{0xEE}));
}

TEST(PatchFile, PatternLines)
{
    GamePatch p =
        parsePatchFile(onePatch("<Line Type=\"mask\" Address=\"48 8B ?? 05 ? C3\" Offset=\"+6\" Value=\"90\"/>"
                                "<Line Type=\"mask\" Address=\"C3\" Offset=\"-0x4\" Value=\"90\"/>"
                                "<Line Type=\"mask_jump32\" Address=\"F3 0F\" Size=\"6\" "
                                "Target=\"CC CC\" Value=\"90\"/>"
                                "<Line Type=\"mask_jump32\" Address=\"F3 0F\" Size=\"4\" "
                                "Target=\"CC CC\" Value=\"90\"/>"));
    EXPECT_EQ(p.entries.size(), 1);
    if (p.entries.size() != 1)
    {
        return;
    }
    const auto& lines = p.entries[0].lines;
    EXPECT_EQ(lines.size(), 3); // Size below 5 is skipped
    if (lines.size() != 3)
    {
        return;
    }
    EXPECT_EQ(lines[0].type, LineType::Mask);
    EXPECT_EQ(lines[0].pattern, (Pattern{0x48, 0x8b, -1, 0x05, -1, 0xc3}));
    EXPECT_EQ(lines[0].offset, 6);
    EXPECT_EQ(lines[1].offset, -4);
    EXPECT_EQ(lines[2].type, LineType::MaskJump32);
    EXPECT_EQ(lines[2].jumpSize, 6);
    EXPECT_EQ(lines[2].target, (Pattern{0xcc, 0xcc}));
    EXPECT_EQ(lines[2].value, (Bytes{0x90}));
}

TEST(PatchFile, Metadata)
{
    const std::string line = "<Line Type=\"bytes\" Address=\"0x401000\" Value=\"90\"/>";

    GamePatch p = parsePatchFile(onePatch(line));
    EXPECT_TRUE(p.entries.size() == 1 && p.entries[0].imageBase == 0x400000);
    EXPECT_TRUE(p.entries.size() == 1 && p.entries[0].lines[0].rawAddr == 0x401000);

    p = parsePatchFile(onePatch(line, " ImageBase=\"0x0\" Title=\"Some Game\" AppElf=\"big-ps4.elf\""));
    EXPECT_TRUE(p.entries.size() == 1 && p.entries[0].imageBase == 0 && p.entries[0].title == "Some Game");
    EXPECT_TRUE(p.entries.size() == 1 && p.entries[0].appElf == "big-ps4.elf");

    p = parsePatchFile(onePatch(line, " Note=\"Faster &amp; smoother\" Author=\"someone\""));
    EXPECT_TRUE(p.entries.size() == 1 && p.entries[0].note == "Faster & smoother" && p.entries[0].author == "someone");

    p = parsePatchFile(onePatch(line, " ImageBase=\"0x01000000\""));
    EXPECT_TRUE(p.entries.size() == 1 && p.entries[0].imageBase == 0x1000000);
}

TEST(PatchFile, Addresses)
{
    auto lines = [](const std::string& address, const std::string& metadataAttrs = "") {
        return parsePatchFile(
                   onePatch("<Line Type=\"bytes\" Address=\"" + address + "\" Value=\"90\"/>", metadataAttrs))
            .entries.at(0)
            .lines;
    };
    EXPECT_EQ(lines("0x01000000").at(0).rawAddr, 0x01000000);
    EXPECT_EQ(lines("1000abCD").at(0).rawAddr, 0x1000abcd); // the prefix is optional
    EXPECT_EQ(lines(" 0X10 ").at(0).rawAddr, 0x10);
    EXPECT_EQ(lines("0xffffffffffffffff").size(), 1);
    EXPECT_TRUE(lines("xyz").empty());
    EXPECT_TRUE(lines("0x1000zz").empty()); // not read as far as it goes
    EXPECT_TRUE(lines("0x").empty());
    EXPECT_TRUE(lines("-0x10").empty());
    EXPECT_TRUE(lines("0x10000000000000000").empty()); // too large
    EXPECT_EQ(lines("0x1000", " ImageBase=\"0x800000\"").size(), 1);
    EXPECT_TRUE(lines("0x1000", " ImageBase=\"base\"").empty());

    // A pattern line does not use ImageBase.
    GamePatch p =
        parsePatchFile(onePatch("<Line Type=\"mask\" Address=\"48 8B\" Value=\"90\"/>", " ImageBase=\"base\""));
    EXPECT_EQ(p.entries.at(0).lines.size(), 1);
}

TEST(PatchFile, Document)
{
    std::string ok = onePatch("<Line Type=\"bytes\" Address=\"0x401000\" Value=\"90\"/>"
                              "<!-- <Line Type=\"bytes\" Address=\"0x401000\" Value=\"90\"/> -->");
    GamePatch p = parsePatchFile(ok);
    EXPECT_TRUE(p.entries.size() == 1 && p.entries[0].lines.size() == 1);
    EXPECT_TRUE(p.titleIds == std::vector<std::string>{"CUSA00001"});

    // A <Line> outside <PatchList> is not applied.
    p = parsePatchFile("<Patch><TitleID><ID>CUSA00001</ID></TitleID><Metadata Name=\"n\">"
                       "<Line Type=\"bytes\" Address=\"0x401000\" Value=\"90\"/></Metadata></Patch>");
    EXPECT_TRUE(p.entries.size() == 1 && p.entries[0].lines.empty());

    // IDs are trimmed; several are allowed.
    EXPECT_EQ(parsePatchFile("<Patch><TitleID><ID> CUSA00001\n</ID><ID>CUSA00002</ID></TitleID></Patch>").titleIds,
              (std::vector<std::string>{"CUSA00001", "CUSA00002"}));

    // A BOM and an invalid declaration (seen in the community database) are
    // skipped instead of failing the file.
    std::string bad = ok;
    bad.replace(bad.find("1.0"), 3, "1.000.004");
    EXPECT_EQ(parsePatchFile("\xEF\xBB\xBF" + bad).entries.size(), 1);

    // A file that is not well-formed is ignored as a whole.
    EXPECT_TRUE(parsePatchFile(onePatch("<Line Type=\"utf8\" Address=\"0x401000\" Value=\"A & B\"/>")).entries.empty());
    EXPECT_TRUE(parsePatchFile(ok.substr(0, ok.size() - 3)).entries.empty());
    EXPECT_TRUE(parsePatchFile("<Patch><TitleID><ID>CUSA00001</ID></TitleID>").titleIds.empty());
}
