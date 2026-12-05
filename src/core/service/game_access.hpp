// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <stdint.h>
#include <sys/types.h>
#include <functional>
#include <optional>
#include <stddef.h>
#include <string>

namespace patcher
{

// The game the system runs, as found in its process list.
struct RunningGame
{
    pid_t pid;
    intptr_t base; // where its main executable is mapped
    size_t size;   // length of that mapping
    std::string titleId;
    std::string elf;     // the main executable's file name, e.g. "eboot.bin"; empty if unknown
    std::string version; // compared with a patch's AppVer; empty if unknown
};

// PS4 and PS5 use 16 KiB pages.
constexpr size_t kPageSize = 0x4000;

// The memory of a stopped game: ptrace and mdbg on the console
// (ps5/game_memory.cpp), a byte array in the tests.
struct Memory
{
    // Reads len bytes at addr; false when they cannot be read.
    std::function<bool(intptr_t addr, uint8_t* buf, size_t len)> read;
    // Writes len bytes at addr; false when the write is refused.
    std::function<bool(intptr_t addr, const uint8_t* data, size_t len)> write;
};

// What the service needs of the console: main fills it in with the calls of
// ps5/running_game.cpp and ps5/game_memory.cpp, the tests with lambdas.
struct GameAccess
{
    // The game the system runs, if any.
    std::function<std::optional<RunningGame>()> findRunningGame;
    // Stops pid, hands its memory to work and lets it run again; false when
    // it cannot be stopped.
    std::function<bool(pid_t pid, const std::function<void(const Memory&)>& work)> withStoppedGame;
};

} // namespace patcher
