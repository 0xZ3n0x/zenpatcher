// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <stdint.h>
#include <string>
#include <string_view>
#include <vector>

namespace patcher
{

// A byte pattern for mask scans; -1 matches any byte.
using Pattern = std::vector<int16_t>;

enum class LineType
{
    Write,      // write value at a fixed address
    Mask,       // write value where pattern is found
    MaskJump32, // jump from where pattern is found into a code cave
};

struct PatchLine
{
    LineType type = LineType::Write;
    uint64_t rawAddr = 0;       // Write: address as given in the XML
    Pattern pattern;            // Mask, MaskJump32: code to search for
    int64_t offset = 0;         // Mask, MaskJump32: added to the match address
    Pattern target;             // MaskJump32: start of the code cave
    size_t jumpSize = 5;        // MaskJump32: bytes replaced at the match, nop padded
    std::vector<uint8_t> value; // bytes to write; the cave code for MaskJump32
};

struct PatchEntry
{
    std::string title; // the game's name
    std::string name;
    std::string note; // what the patch does, as its author wrote it
    std::string author;
    std::string appVer;
    std::string appElf; // executable the patch is for, e.g. "eboot.bin"; empty = any
    // Address the patch's addresses are based on; runtime address =
    // module base + (address - imageBase). Without an ImageBase attribute
    // it is 0x400000, the default load address of PS4 and PS5 executables.
    uint64_t imageBase = 0x400000;
    bool badImageBase = false; // ImageBase did not parse: no fixed-address lines
    std::vector<PatchLine> lines;
};

struct GamePatch
{
    std::vector<std::string> titleIds;
    std::vector<PatchEntry> entries;
};

GamePatch parsePatchFile(std::string_view xml);

} // namespace patcher
