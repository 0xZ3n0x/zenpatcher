// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <string_view>
#include <strings.h>
#include <vector>

// Project Headers
#include "patches/matching.hpp"
#include "patches/patch_key.hpp"
#include "util/file.hpp"
#include "util/log.hpp"
#include "util/text.hpp"

namespace patcher
{

namespace
{

// 64-bit FNV-1a, continued from h.
uint64_t hashBytes(uint64_t h, const void* data, size_t size)
{
    const unsigned char* bytes = static_cast<const unsigned char*>(data);
    for (size_t i = 0; i < size; i++)
    {
        h = (h ^ bytes[i]) * 0x100000001b3ull;
    }
    return h;
}

uint64_t hashNumber(uint64_t h, uint64_t n)
{
    return hashBytes(h, &n, sizeof(n));
}

// The size goes in first, so that neighbouring lists cannot run together.
template <typename List>
uint64_t hashList(uint64_t h, const List& list)
{
    h = hashNumber(h, list.size());
    return hashBytes(h, list.data(), list.size() * sizeof(list[0]));
}

} // namespace

uint64_t patchKey(const PatchEntry& entry)
{
    // Over the fields, each followed by a 0 byte so that ("ab", "c") and
    // ("a", "bc") differ.
    uint64_t h = 0xcbf29ce484222325ull;
    for (const std::string* field : {&entry.title, &entry.name, &entry.appVer, &entry.appElf})
    {
        h = hashBytes(h, field->c_str(), field->size() + 1);
    }
    return h;
}

uint64_t patchContentId(const PatchEntry& entry)
{
    uint64_t h = hashNumber(patchKey(entry), entry.imageBase);
    for (const PatchLine& line : entry.lines)
    {
        h = hashNumber(h, static_cast<uint64_t>(line.type));
        h = hashNumber(h, line.rawAddr);
        h = hashList(h, line.pattern);
        h = hashNumber(h, static_cast<uint64_t>(line.offset));
        h = hashList(h, line.target);
        h = hashNumber(h, line.jumpSize);
        h = hashList(h, line.value);
    }
    return h;
}

std::string keyHex(uint64_t key)
{
    char hex[17];
    snprintf(hex, sizeof(hex), "%016llx", static_cast<unsigned long long>(key));
    return hex;
}

bool parseKey(std::string_view text, uint64_t& key)
{
    if (text.size() != 16)
    {
        return false;
    }
    key = 0;
    for (char c : text)
    {
        int digit = c >= '0' && c <= '9'   ? c - '0'
                    : c >= 'a' && c <= 'f' ? c - 'a' + 10
                    : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                           : -1;
        if (digit < 0)
        {
            return false;
        }
        key = key << 4 | static_cast<uint64_t>(digit);
    }
    return true;
}

std::string patchLabel(const PatchEntry& entry)
{
    std::string label = entry.title.empty() ? entry.name : entry.title + " / " + entry.name;
    if (!entry.appVer.empty())
    {
        label += " (" + entry.appVer + ")";
    }
    return label;
}

} // namespace patcher
