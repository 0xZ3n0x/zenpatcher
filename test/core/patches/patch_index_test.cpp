// SPDX-License-Identifier: GPL-3.0-or-later
// Host tests: the index of the patches folder.

// Third-party Headers
#include <gtest/gtest.h>

// Project Headers
#include "patches/patch_index.hpp"

using namespace patcher;

static void writeText(const std::string& path, const char* text)
{
    FILE* f = fopen(path.c_str(), "w");
    fputs(text, f);
    fclose(f);
}

TEST(PatchIndex, PatchIndex)
{
    char dir[] = "index.XXXXXX";
    EXPECT_TRUE(mkdtemp(dir));
    const std::string xml = std::string{dir} + "/a.xml";
    const std::string other = std::string{dir} + "/notes.txt";
    PatchIndex index{dir};
    EXPECT_EQ(index.fileCount(), 0);

    // Half of a file, as seen during an upload, then the whole of it.
    writeText(xml, "<Patch><TitleID><ID>CUSA00001</ID></TitleID>");
    writeText(other, "<Patch><TitleID><ID>CUSA00009</ID></TitleID></Patch>");
    EXPECT_EQ(index.fileCount(), 0);
    // The game's name is the first non-empty Title.
    writeText(xml, "<Patch><TitleID><ID>CUSA00001</ID></TitleID><Metadata Name=\"a\"/><Metadata Title=\"One\"/>"
                   "<Metadata Title=\"Other\"/></Patch>");
    EXPECT_TRUE(index.pathsFor("cusa00001") == std::vector<std::string>{xml});
    EXPECT_TRUE(index.titles().size() == 1 && index.titles()[0].name == "One");

    // Edited in place, then removed.
    writeText(xml, "<Patch><TitleID><ID>CUSA00002</ID><ID>CUSA00003</ID></TitleID></Patch>");
    EXPECT_TRUE(index.pathsFor("CUSA00001").empty());
    EXPECT_TRUE(index.titles().size() == 2 && index.fileCount() == 1);
    remove(xml.c_str());
    EXPECT_TRUE(index.fileCount() == 0 && index.titles().empty());

    // The title's own file comes first, the others by name.
    const std::vector<std::string> names = {std::string{dir} + "/CUSA00001.xml", std::string{dir} + "/0.xml", xml};
    for (const auto& name : names)
    {
        writeText(name, "<Patch><TitleID><ID>CUSA00001</ID></TitleID></Patch>");
    }
    EXPECT_EQ(index.pathsFor("CUSA00001"), names);
    for (const auto& name : names)
    {
        remove(name.c_str());
    }
    remove(other.c_str());
    rmdir(dir);
}

TEST(PatchIndex, EntriesFor)
{
    char dir[] = "entries.XXXXXX";
    EXPECT_TRUE(mkdtemp(dir));
    const std::string own = std::string{dir} + "/CUSA00001.xml";
    const std::string copy = std::string{dir} + "/copy.xml";
    const char* entry = "<Metadata Title=\"One\" Name=\"60 FPS\" AppVer=\"01.00\">"
                        "<PatchList><Line Type=\"bytes\" Address=\"0x401000\" Value=\"90\"/></PatchList></Metadata>";
    const std::string head = "<Patch><TitleID><ID>CUSA00001</ID></TitleID>";
    writeText(own, (head + entry + "</Patch>").c_str());
    // The same entry again, and one of its own.
    writeText(copy, (head + entry +
                     "<Metadata Title=\"One\" Name=\"Skip\" AppVer=\"01.00\"><PatchList>"
                     "<Line Type=\"bytes\" Address=\"0x402000\" Value=\"90\"/></PatchList></Metadata></Patch>")
                        .c_str());
    PatchIndex index{dir};
    auto entries = index.entriesFor("CUSA00001");
    EXPECT_EQ(entries.size(), 2);
    EXPECT_TRUE(entries.size() == 2 && entries[0].file == "CUSA00001.xml" && entries[0].entry.name == "60 FPS");
    EXPECT_TRUE(entries.size() == 2 && entries[1].file == "copy.xml" && entries[1].entry.name == "Skip");
    EXPECT_TRUE(index.entriesFor("CUSA00002").empty());
    remove(own.c_str());
    remove(copy.c_str());
    rmdir(dir);
}
