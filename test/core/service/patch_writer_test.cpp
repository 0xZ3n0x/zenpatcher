// SPDX-License-Identifier: GPL-3.0-or-later
// Host tests: addresses, jumps, pattern matching, which entries apply, and
// writing patch lines into a fake game's memory.

// Standard Headers
#include <string.h>

// Third-party Headers
#include <gtest/gtest.h>

// Project Headers
#include "fakes.hpp"
#include "patches/patch_key.hpp"
#include "service/patch_writer.hpp"

using namespace patcher;

TEST(PatchWriter, RuntimeAddress)
{
    EXPECT_EQ(runtimeAddress(0x400000, 0x400000, 0x401234), 0x401234);
    EXPECT_EQ(runtimeAddress(0x7f0000000, 0x400000, 0x401234), 0x7f0001234); // mapped elsewhere
    EXPECT_EQ(runtimeAddress(0x500000, 0, 0x1234), 0x501234);                // ImageBase 0
}

TEST(PatchWriter, JmpRel32)
{
    EXPECT_EQ(jmpRel32(0x1000, 0x1005), (Bytes{0xE9, 0, 0, 0, 0}));
    EXPECT_EQ(jmpRel32(0x1000, 0x2000), (Bytes{0xE9, 0xFB, 0x0F, 0, 0}));
    EXPECT_EQ(jmpRel32(0x2000, 0x1000), (Bytes{0xE9, 0xFB, 0xEF, 0xFF, 0xFF})); // backwards
}

TEST(PatchWriter, FindPatternIn)
{
    const uint8_t data[] = {0x00, 0x48, 0x8B, 0x05, 0xC3, 0x48, 0x8B, 0x07};
    EXPECT_EQ(findPatternIn(data, sizeof(data), sizeof(data), Pattern{0x48, 0x8B}), 1);
    EXPECT_EQ(findPatternIn(data, sizeof(data), sizeof(data), Pattern{0x48, -1, 0x07}), 5);
    EXPECT_EQ(findPatternIn(data, sizeof(data), sizeof(data), Pattern{0x48, 0x8B, 0x09}), -1);
    EXPECT_EQ(findPatternIn(data, sizeof(data), sizeof(data), Pattern{}), -1);
    // Only matches that start before `starts` count; the bytes after it are
    // the overlap with the next chunk.
    EXPECT_EQ(findPatternIn(data, sizeof(data), 5, Pattern{0x48, -1, 0x07}), -1);
    EXPECT_EQ(findPatternIn(data, sizeof(data), 6, Pattern{0x48, -1, 0x07}), 5);
    // A match may not run past the data.
    EXPECT_EQ(findPatternIn(data, sizeof(data), sizeof(data), Pattern{0x8B, 0x07, 0x00}), -1);
}

// A game's memory: bytes at base, some pages unreadable, some addresses
// where a write is refused or does not stick.

constexpr intptr_t kBase = 0x400000;

static RunningGame game(size_t size)
{
    return RunningGame{100, kBase, size, "CUSA00001", "eboot.bin", "01.00"};
}

static PatchLine writeLine(uint64_t addr, Bytes value)
{
    PatchLine line;
    line.type = LineType::Write;
    line.rawAddr = addr;
    line.value = std::move(value);
    return line;
}

static PatchLine maskLine(Pattern pattern, int offset, Bytes value)
{
    PatchLine line;
    line.type = LineType::Mask;
    line.pattern = std::move(pattern);
    line.offset = offset;
    line.value = std::move(value);
    return line;
}

static PatchIndex::Entry entryOf(const char* name, std::vector<PatchLine> lines)
{
    PatchEntry e;
    e.name = name;
    e.lines = std::move(lines);
    return {"CUSA00001.xml", e};
}

TEST(PatchWriter, WriteVerified)
{
    FakeMemory mem{kBase, kPageSize};
    RunningGame g = game(kPageSize);
    PatchWriter patcher{mem.memory(), g};
    const Bytes nops{0x90, 0x90};
    EXPECT_TRUE(patcher.writeVerified(kBase + 0x10, nops.data(), nops.size()));
    EXPECT_EQ(mem.at(kBase + 0x10, 2), nops);
    mem.refuseAt = kBase + 0x20;
    EXPECT_FALSE(patcher.writeVerified(kBase + 0x20, nops.data(), nops.size()));
    // Reported written, but the bytes did not change: the read-back says so.
    mem.ignoreAt = kBase + 0x30;
    EXPECT_FALSE(patcher.writeVerified(kBase + 0x30, nops.data(), nops.size()));
    // Longer than the read-back buffer.
    Bytes big(1000, 0xCC);
    EXPECT_TRUE(patcher.writeVerified(kBase + 0x100, big.data(), big.size()));
}

TEST(PatchWriter, FindPattern)
{
    const size_t size = 4 * kPageSize;
    FakeMemory mem{kBase, size};
    RunningGame g = game(size);
    PatchWriter patcher{mem.memory(), g};
    size_t unread = 0;
    mem.put(kBase + 0x2000, {0x48, 0x8B, 0x05});
    EXPECT_EQ(patcher.findPattern(kBase, size, Pattern{0x48, -1, 0x05}, unread), kBase + 0x2000);
    EXPECT_EQ(patcher.findPattern(kBase, size, Pattern{0x48, 0x8B, 0x06}, unread), 0);
    EXPECT_EQ(patcher.findPattern(kBase, size, Pattern{}, unread), 0);

    // A match across two chunks of the scan.
    const intptr_t across = kBase + static_cast<intptr_t>(kPageSize) - 1;
    mem.put(across, {0xDE, 0xAD, 0xBE});
    EXPECT_EQ(patcher.findPattern(kBase, size, Pattern{0xDE, 0xAD, 0xBE}, unread, kPageSize), across);

    // An unreadable page is skipped and counted; the rest is still searched.
    mem.unreadablePages = {kBase};
    mem.put(kBase + 3 * static_cast<intptr_t>(kPageSize), {0x11, 0x22});
    unread = 0;
    EXPECT_TRUE(patcher.findPattern(kBase, size, Pattern{0x11, 0x22}, unread) ==
                kBase + 3 * static_cast<intptr_t>(kPageSize));
    EXPECT_EQ(unread, kPageSize);
}

TEST(PatchWriter, ApplyLine)
{
    const size_t size = 2 * kPageSize;
    FakeMemory mem{kBase, size};
    RunningGame g = game(size);
    PatchWriter patcher{mem.memory(), g};
    PatchEntry e;
    e.name = "test";

    // Fixed address, based on ImageBase 0x400000.
    EXPECT_TRUE(patcher.applyLine(e, writeLine(0x400100, {0x90})));
    EXPECT_EQ(mem.at(kBase + 0x100, 1), Bytes{0x90});

    // Pattern plus offset.
    mem.put(kBase + 0x200, {0x48, 0x8B, 0x05, 0xC3});
    EXPECT_TRUE(patcher.applyLine(e, maskLine(Pattern{0x48, 0x8B, -1, 0xC3}, 3, {0xCC})));
    EXPECT_EQ(mem.at(kBase + 0x203, 1), Bytes{0xCC});
    EXPECT_FALSE(patcher.applyLine(e, maskLine(Pattern{0x01, 0x02, 0x03}, 0, {0xCC})));

    // mask_jump32: the value goes into the cave, a jump back after it, and a
    // jump into the cave plus nops at the patched place.
    PatchLine jump = maskLine(Pattern{0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF}, 0, {0x01, 0x02});
    jump.type = LineType::MaskJump32;
    jump.target = Pattern{0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC};
    jump.jumpSize = 6;
    mem.put(kBase + 0x1000, {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF});
    mem.put(kBase + 0x1800, Bytes(8, 0xCC));
    EXPECT_TRUE(patcher.applyLine(e, jump));
    EXPECT_EQ(mem.at(kBase + 0x1800, 2), (Bytes{0x01, 0x02}));
    EXPECT_EQ(mem.at(kBase + 0x1802, 5), jmpRel32(kBase + 0x1802, kBase + 0x1006));
    Bytes in = jmpRel32(kBase + 0x1000, kBase + 0x1800);
    in.push_back(0x90);
    EXPECT_EQ(mem.at(kBase + 0x1000, 6), in);
}

TEST(PatchWriter, ApplyEntries)
{
    const size_t size = kPageSize;
    FakeMemory mem{kBase, size};
    RunningGame g = game(size);
    PatchWriter patcher{mem.memory(), g};
    auto one = entryOf("one", {writeLine(0x400010, {0x01}), writeLine(0x400020, {0x02})});
    auto off = entryOf("off", {writeLine(0x400030, {0x03})});
    std::unordered_set<uint64_t> enabled{patchKey(one.entry)};
    WrittenLines written;

    // Only turned-on entries are written, and an entry counts once complete.
    mem.refuseAt = kBase + 0x20;
    ApplyResult r = patcher.apply({one, off}, enabled, written);
    EXPECT_TRUE(r.applied == 0 && !r.complete);
    EXPECT_TRUE(mem.at(kBase + 0x10, 1) == Bytes{0x01} && mem.at(kBase + 0x30, 1) == Bytes{0x00});
    EXPECT_EQ(written.size(), 1);

    // The retry writes only the missing line.
    mem.refuseAt = -1;
    mem.put(kBase + 0x10, {0x00}); // the game changed it back
    r = patcher.apply({one, off}, enabled, written);
    EXPECT_TRUE(r.applied == 1 && r.complete);
    EXPECT_TRUE(mem.at(kBase + 0x10, 1) == Bytes{0x00} && mem.at(kBase + 0x20, 1) == Bytes{0x02});

    // Everything written: nothing to do.
    r = patcher.apply({one, off}, enabled, written);
    EXPECT_TRUE(r.applied == 0 && r.complete);
}
