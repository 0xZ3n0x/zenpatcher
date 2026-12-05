// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <stdint.h>
#include <sys/types.h>
#include <functional>
#include <string.h>
#include <sys/mman.h>
#include <vector>

// Third-party Headers
extern "C"
{
#include <ps5/kernel.h>
#include <ps5/mdbg.h>
}

// Project Headers
#include "patches/matching.hpp"
#include "ps5/running_game.hpp"
#include "ps5/system/process.hpp"
#include "ps5/system/ptrace.h"
#include "titles/installed_titles.hpp"
#include "util/log.hpp"

// Partial layout of the struct returned by sceKernelGetAppInfo.
// Only the fields used here are named; the rest is padding.
struct app_info_t
{
    uint32_t app_id;
    uint64_t unknown1;
    char title_id[14]; // e.g. "CUSAxxxxx\0"
    char unknown2[0x3c];
};

extern "C"
{
int sceKernelGetAppInfo(pid_t pid, app_info_t* info);
// The running game's app ID (0 or negative when none runs) and an app's
// title ID. In libSceSystemService; not in the SDK headers.
int sceSystemServiceGetAppIdOfRunningBigApp(void);
int sceSystemServiceGetAppTitleId(int appId, char* titleId);
// Reads a parameter the app was launched with (its param.sfo / param.json
// values, e.g. "APP_VER"). In libSceSystemService; not in the SDK headers.
int sceShellCoreUtilGetAppLaunchedParamString(uint32_t appId, const char* key, char* out, size_t size);
// Copies the kernel's 0x180-byte record of a loaded module. The SDK's
// crt1.o exports it, but its headers do not declare it.
int kernel_dynlib_obj(pid_t pid, uint32_t handle, void* obj);
// Copies the file path of a loaded module (at most size bytes, NUL
// terminated); also in crt1.o without a declaration.
int kernel_dynlib_path(pid_t pid, uint32_t handle, char* path, size_t size);
}

namespace patcher
{

namespace
{

// The title ID of the app as the system reports it, or an empty string if it
// is not a PS4 or PS5 title: the big app may be something else, and only game
// processes are patched.
std::string gameTitleId(int appId)
{
    char titleId[32] = {};
    if (sceSystemServiceGetAppTitleId(appId, titleId) != 0)
    {
        return {};
    }
    std::string id{titleId, strnlen(titleId, sizeof(titleId) - 1)};
    if (!isTitleId(id))
    {
        return {};
    }
    return id;
}

// Empty when the parameter is missing or the call fails.
std::string launchedParam(uint32_t appId, const char* key)
{
    char value[32] = {};
    if (sceShellCoreUtilGetAppLaunchedParamString(appId, key, value, sizeof(value) - 1) < 0)
    {
        return {};
    }
    return value;
}

std::optional<RunningGame> tryMakeGame(pid_t pid, uint32_t appId, const std::string& titleId)
{
    // Module handle 0 is the main executable: eboot.bin, or another one the
    // game has started.
    // mapbase (+0x30) is where the ELF was actually mapped; the SDK's
    // kernel_dynlib_mapbase_addr reads the same field. mapsize (+0x38) is
    // the length of that mapping, which mask patches scan.
    uint8_t obj[0x180];
    if (kernel_dynlib_obj(pid, 0, obj) != 0)
    {
        LOG("GHOSTPATCHER", "running_game", "kernel_dynlib_obj failed pid=%d title=%s", pid, titleId.c_str());
        return std::nullopt;
    }
    intptr_t base;
    uint64_t size;
    memcpy(&base, obj + 0x30, sizeof(base));
    memcpy(&size, obj + 0x38, sizeof(size));
    if (!base)
    {
        LOG("GHOSTPATCHER", "running_game", "module has no mapbase pid=%d title=%s", pid, titleId.c_str());
        return std::nullopt;
    }
    // File name of the main executable, matched against a patch's AppElf.
    // Usually "eboot.bin"; a game may also start other executables.
    char path[256] = {};
    const char* elf = "";
    if (kernel_dynlib_path(pid, 0, path, sizeof(path)) == 0)
    {
        const char* slash = strrchr(path, '/');
        elf = slash ? slash + 1 : path;
    }
    std::string version = gameVersion(launchedParam(appId, "APP_VER"), launchedParam(appId, "VERSION"),
                                      launchedParam(appId, "CONTENT_VERSION"));
    return RunningGame{pid, base, static_cast<size_t>(size), titleId, elf, std::move(version)};
}

} // namespace

bool isGameProcess(pid_t pid)
{
    app_info_t info{};
    if (sceKernelGetAppInfo(pid, &info) != 0)
    {
        return false;
    }
    return isTitleId({info.title_id, strnlen(info.title_id, sizeof(info.title_id))});
}

std::optional<RunningGame> findRunningGame()
{
    // A game is the system's "big app"; ask for it rather than guessing.
    int appId = sceSystemServiceGetAppIdOfRunningBigApp();
    if (appId <= 0)
    {
        return std::nullopt;
    }
    std::string titleId = gameTitleId(appId);
    if (titleId.empty())
    {
        return std::nullopt;
    }

    // The process of that app which has a main executable mapped.
    std::optional<RunningGame> found;
    forEachProcess([&](const kinfo_proc& ki) {
        // A process the system has just forked for the app still runs the
        // launcher's image: a system program, which is not to be touched.
        if (strcmp(ki.ki_comm, kLauncherName) == 0)
        {
            return true;
        }
        app_info_t info{};
        if (sceKernelGetAppInfo(ki.ki_pid, &info) != 0 || info.app_id != static_cast<uint32_t>(appId))
        {
            return true;
        }
        found = tryMakeGame(ki.ki_pid, info.app_id, titleId);
        return !found;
    });
    return found;
}

} // namespace patcher
