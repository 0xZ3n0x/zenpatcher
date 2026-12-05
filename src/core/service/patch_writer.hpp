// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <stdint.h>
#include <sys/types.h>
#include <functional>
#include <set>
#include <stddef.h>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

// Project Headers
#include "patches/patch_file.hpp"
#include "patches/patch_index.hpp"
#include "service/game_access.hpp"

namespace patcher
{

// Patch addresses are virtual addresses as if the executable were loaded at
// imageBase (0x400000 unless the entry says otherwise); the module is
// actually mapped at base.
intptr_t runtimeAddress(intptr_t base, uint64_t imageBase, uint64_t rawAddr);

// x86 "jmp rel32" placed at from, jumping to to.
std::vector<uint8_t> jmpRel32(intptr_t from, intptr_t to);

// Offset of the first match of pattern that begins before offset starts, or
// -1. data holds size bytes; it may run up to pattern.size() - 1 bytes past
// starts, so that a match across two chunks of a scan is found.
ssize_t findPatternIn(const uint8_t* data, size_t size, size_t starts, const Pattern& pattern);

// Every read swaps our credentials twice, so a scan reads large chunks; a
// 64 MiB module takes 64 reads.
constexpr size_t kScanChunk = 0x100000;

// Patch lines already in a game's memory: the entry (patchContentId) and the
// line number. A retry skips them; a pattern that has been overwritten is not
// found again.
using WrittenLines = std::set<std::pair<uint64_t, size_t>>;

struct ApplyResult
{
    int applied = 0;      // entries whose last missing line was written now
    bool complete = true; // false when something is left to try again
};

// Writes patch lines into one game through its memory.
class PatchWriter
{
  public:
    PatchWriter(Memory memory, const RunningGame& game) : m_memory(std::move(memory)), m_game(game)
    {
    }

    // Writes every line of the entries that apply to the game (see
    // entryStatus) that is not in written yet, and adds the lines it wrote.
    ApplyResult apply(const std::vector<PatchIndex::Entry>& entries, const std::unordered_set<uint64_t>& enabled,
                      WrittenLines& written);

    // Writes one line of an entry; false when it could not be.
    bool applyLine(const PatchEntry& entry, const PatchLine& line);

    // Writes data at addr and reads it back: a write can report success on a
    // range that is not mapped, so the read-back is the only proof.
    bool writeVerified(intptr_t addr, const uint8_t* data, size_t len);

    // The address of the first match of pattern in [start, start + size), or
    // 0. The range is read in chunks that overlap by pattern.size() - 1 bytes,
    // so a match across two chunks is found. A chunk that cannot be read (it
    // covers a gap in the mapping) is scanned again page by page, so only the
    // unreadable pages are skipped; their size is added to unread.
    intptr_t findPattern(intptr_t start, size_t size, const Pattern& pattern, size_t& unread,
                         size_t chunk = kScanChunk);

  private:
    // findPattern over the game's main executable.
    intptr_t findInGame(const Pattern& pattern, size_t& unread);
    // Logs why an entry is skipped, or that it is applied with something
    // unknown; true when it applies.
    bool shouldApply(const PatchEntry& entry, const std::unordered_set<uint64_t>& enabled);

    Memory m_memory;
    const RunningGame& m_game;
};

} // namespace patcher
