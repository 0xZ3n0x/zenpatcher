// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// What the host tests stand in for the console: a game's memory as a byte
// array, one game or none, and a param.sfo.

// Standard Headers
#include <stdint.h>
#include <functional>
#include <optional>
#include <string.h>
#include <string>
#include <utility>
#include <vector>

// Project Headers
#include "service/game_access.hpp"
#include "service/patch_writer.hpp"

namespace patcher
{

using Bytes = std::vector<uint8_t>;

class FakeMemory
{
  public:
    FakeMemory(intptr_t base, size_t size) : base(base), bytes(size, 0)
    {
    }

    bool read(intptr_t addr, uint8_t* buf, size_t len)
    {
        reads++;
        if (!inside(addr, len))
        {
            return false;
        }
        for (intptr_t page : unreadablePages)
        {
            if (addr < page + static_cast<intptr_t>(kPageSize) && page < addr + static_cast<intptr_t>(len))
            {
                return false;
            }
        }
        memcpy(buf, &bytes[addr - base], len);
        return true;
    }

    bool write(intptr_t addr, const uint8_t* data, size_t len)
    {
        if (!inside(addr, len) || addr == refuseAt)
        {
            return false;
        }
        if (addr != ignoreAt)
        {
            memcpy(&bytes[addr - base], data, len);
        }
        return true;
    }

    // The Memory a PatchWriter uses: these bytes.
    Memory memory()
    {
        return {[this](intptr_t addr, uint8_t* buf, size_t len) { return read(addr, buf, len); },
                [this](intptr_t addr, const uint8_t* data, size_t len) { return write(addr, data, len); }};
    }

    void put(intptr_t addr, const Bytes& data)
    {
        memcpy(&bytes[addr - base], data.data(), data.size());
    }

    Bytes at(intptr_t addr, size_t len) const
    {
        return Bytes(bytes.begin() + (addr - base), bytes.begin() + (addr - base) + len);
    }

    intptr_t base;
    Bytes bytes;
    std::vector<intptr_t> unreadablePages;
    intptr_t refuseAt = -1; // the write fails
    intptr_t ignoreAt = -1; // the write reports success but changes nothing
    int reads = 0;

  private:
    bool inside(intptr_t addr, size_t len) const
    {
        return addr >= base && addr + static_cast<intptr_t>(len) <= base + static_cast<intptr_t>(bytes.size());
    }
};

// One game, or none, whose memory is a FakeMemory.
struct FakeGame
{
    explicit FakeGame(FakeMemory& memory) : memory(memory)
    {
    }

    GameAccess access()
    {
        return {[this] { return game; },
                [this](pid_t, const std::function<void(const Memory&)>& work) {
                    if (refuseStop)
                    {
                        return false;
                    }
                    stops++;
                    work(memory.memory());
                    resumes++;
                    return true;
                }};
    }

    FakeMemory& memory;
    std::optional<RunningGame> game;
    bool refuseStop = false;
    int stops = 0;
    int resumes = 0;
};

// A param.sfo holding these text parameters.
inline std::string makeSfo(const std::vector<std::pair<std::string, std::string>>& params)
{
    auto le = [](uint32_t v, int bytes) {
        std::string s;
        for (int i = 0; i < bytes; i++)
        {
            s += static_cast<char>(v >> (8 * i));
        }
        return s;
    };
    std::string entries, keys, values;
    for (const auto& [key, value] : params)
    {
        entries += le(keys.size(), 2) + le(0x204, 2) + le(value.size() + 1, 4) + le(value.size() + 1, 4) +
                   le(values.size(), 4);
        keys += key + '\0';
        values += value + '\0';
    }
    uint32_t keyTable = 20 + entries.size();
    return std::string{"\0PSF", 4} + le(0x101, 4) + le(keyTable, 4) + le(keyTable + keys.size(), 4) +
           le(params.size(), 4) + entries + keys + values;
}

} // namespace patcher
