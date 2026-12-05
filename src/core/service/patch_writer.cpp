// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <algorithm>
#include <string.h>

// Project Headers
#include "patches/matching.hpp"
#include "patches/patch_key.hpp"
#include "service/patch_writer.hpp"
#include "util/log.hpp"

namespace patcher
{

intptr_t runtimeAddress(intptr_t base, uint64_t imageBase, uint64_t rawAddr)
{
    return static_cast<intptr_t>(base + static_cast<intptr_t>(rawAddr - imageBase));
}

std::vector<uint8_t> jmpRel32(intptr_t from, intptr_t to)
{
    int32_t rel = static_cast<int32_t>(to - (from + 5));
    std::vector<uint8_t> jmp(5);
    jmp[0] = 0xE9;
    memcpy(&jmp[1], &rel, sizeof(rel));
    return jmp;
}

ssize_t findPatternIn(const uint8_t* data, size_t size, size_t starts, const Pattern& pattern)
{
    if (pattern.empty())
    {
        return -1;
    }
    for (size_t i = 0; i < starts && i + pattern.size() <= size; i++)
    {
        size_t j = 0;
        while (j < pattern.size() && (pattern[j] < 0 || data[i + j] == pattern[j]))
        {
            j++;
        }
        if (j == pattern.size())
        {
            return static_cast<ssize_t>(i);
        }
    }
    return -1;
}

bool PatchWriter::writeVerified(intptr_t addr, const uint8_t* data, size_t len)
{
    if (!m_memory.write(addr, data, len))
    {
        LOG("GHOSTPATCHER", "patch_writer", "write failed addr=0x%lx len=%zu", static_cast<unsigned long>(addr), len);
        return false;
    }
    uint8_t back[256];
    for (size_t off = 0; off < len; off += sizeof(back))
    {
        size_t chunk = std::min(len - off, sizeof(back));
        if (!m_memory.read(addr + static_cast<intptr_t>(off), back, chunk))
        {
            LOG("GHOSTPATCHER", "patch_writer", "read-back failed addr=0x%lx off=%zu", static_cast<unsigned long>(addr),
                off);
            return false;
        }
        if (memcmp(back, data + off, chunk) != 0)
        {
            LOG("GHOSTPATCHER", "patch_writer", "read-back differs addr=0x%lx len=%zu",
                static_cast<unsigned long>(addr), len);
            return false;
        }
    }
    return true;
}

intptr_t PatchWriter::findPattern(intptr_t start, size_t size, const Pattern& pattern, size_t& unread, size_t chunk)
{
    if (pattern.empty() || pattern.size() > size)
    {
        return 0;
    }
    std::vector<uint8_t> buf(chunk + pattern.size() - 1);
    for (size_t pos = 0; pos + pattern.size() <= size; pos += chunk)
    {
        size_t len = std::min(buf.size(), size - pos);
        intptr_t at = start + static_cast<intptr_t>(pos);
        if (m_memory.read(at, buf.data(), len))
        {
            ssize_t i = findPatternIn(buf.data(), len, chunk, pattern);
            if (i >= 0)
            {
                return at + i;
            }
            continue;
        }
        if (chunk <= kPageSize)
        {
            unread += std::min(chunk, len);
            continue;
        }
        if (intptr_t found = findPattern(at, len, pattern, unread, kPageSize))
        {
            return found;
        }
    }
    return 0;
}

intptr_t PatchWriter::findInGame(const Pattern& pattern, size_t& unread)
{
    return findPattern(m_game.base, m_game.size, pattern, unread);
}

bool PatchWriter::applyLine(const PatchEntry& entry, const PatchLine& line)
{
    if (line.type == LineType::Write)
    {
        intptr_t addr = runtimeAddress(m_game.base, entry.imageBase, line.rawAddr);
        return writeVerified(addr, line.value.data(), line.value.size());
    }

    size_t unread = 0;
    intptr_t found = findInGame(line.pattern, unread);
    if (!found)
    {
        LOG("GHOSTPATCHER", "patch_writer", "'%s' — pattern not found (%zu of %zu bytes unreadable)",
            entry.name.c_str(), unread, m_game.size);
        return false;
    }
    intptr_t addr = found + static_cast<intptr_t>(line.offset);
    if (line.type == LineType::Mask)
    {
        return writeVerified(addr, line.value.data(), line.value.size());
    }

    // mask_jump32: copy the value into the code cave found by Target, jump
    // back from its end to just after the replaced bytes, then replace
    // jumpSize bytes at addr with a jump into the cave plus nop padding.
    intptr_t cave = findInGame(line.target, unread);
    if (!cave)
    {
        LOG("GHOSTPATCHER", "patch_writer", "'%s' — jump target not found", entry.name.c_str());
        return false;
    }
    intptr_t caveEnd = cave + static_cast<intptr_t>(line.value.size());
    std::vector<uint8_t> back = jmpRel32(caveEnd, addr + static_cast<intptr_t>(line.jumpSize));
    std::vector<uint8_t> in = jmpRel32(addr, cave);
    in.resize(line.jumpSize, 0x90);
    return writeVerified(cave, line.value.data(), line.value.size()) &&
           writeVerified(caveEnd, back.data(), back.size()) && writeVerified(addr, in.data(), in.size());
}

bool PatchWriter::shouldApply(const PatchEntry& entry, const std::unordered_set<uint64_t>& enabled)
{
    const std::string& version = m_game.version;
    switch (entryStatus(entry, m_game.elf, version, enabled))
    {
    case EntryStatus::Off:
        return false;
    case EntryStatus::OtherVersion:
        LOG("GHOSTPATCHER", "patch_writer", "skip '%s' — AppVer mismatch xml=%s game=%.*s", entry.name.c_str(),
            entry.appVer.c_str(), static_cast<int>(version.size()), version.data());
        return false;
    case EntryStatus::OtherElf:
        LOG("GHOSTPATCHER", "patch_writer", "skip '%s' — AppElf=%s, running %s", entry.name.c_str(),
            entry.appElf.c_str(), m_game.elf.c_str());
        return false;
    case EntryStatus::Applies:
        break;
    }
    // An unknown version or executable applies anyway rather than skip
    // silently; the warning makes mismatches visible in the log.
    if (version.empty() && !entry.appVer.empty() && !appVerMatches(entry.appVer, ""))
    {
        LOG("GHOSTPATCHER", "patch_writer", "WARNING '%s' — version unknown, applying anyway (AppVer=%s)",
            entry.name.c_str(), entry.appVer.c_str());
    }
    if (!entry.appElf.empty() && m_game.elf.empty())
    {
        LOG("GHOSTPATCHER", "patch_writer", "WARNING '%s' — executable unknown, applying anyway (AppElf=%s)",
            entry.name.c_str(), entry.appElf.c_str());
    }
    return true;
}

ApplyResult PatchWriter::apply(const std::vector<PatchIndex::Entry>& entries,
                               const std::unordered_set<uint64_t>& enabled, WrittenLines& written)
{
    ApplyResult result;
    for (const auto& [file, entry] : entries)
    {
        if (!shouldApply(entry, enabled))
        {
            continue;
        }
        uint64_t content = patchContentId(entry);
        size_t done = 0;
        size_t now = 0;
        for (size_t l = 0; l < entry.lines.size(); l++)
        {
            auto id = std::make_pair(content, l);
            if (written.count(id))
            {
                done++;
                continue;
            }
            if (applyLine(entry, entry.lines[l]))
            {
                written.insert(id);
                done++;
                now++;
            }
        }
        if (done < entry.lines.size())
        {
            result.complete = false;
        }
        else if (now > 0)
        {
            result.applied++;
        }
        if (done < entry.lines.size() || now > 0)
        {
            LOG("GHOSTPATCHER", "patch_writer", "applied '%s' → %zu/%zu lines", entry.name.c_str(), done,
                entry.lines.size());
        }
    }
    return result;
}

} // namespace patcher
