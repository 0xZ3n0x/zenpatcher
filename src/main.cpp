// SPDX-License-Identifier: GPL-3.0-or-later
// Entry point: everything the payload does at start-up is here, in order.

// Standard Headers
#include <stdint.h>
#include <sys/types.h>
#include <execinfo.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

// Project Headers
#include "patches/enabled_list.hpp"
#include "patches/patch_index.hpp"
#include "ps5/game_memory.hpp"
#include "ps5/http_server.hpp"
#include "ps5/kqueue_watcher.hpp"
#include "ps5/running_game.hpp"
#include "ps5/shortcut.hpp"
#include "ps5/system/jailbreak.h"
#include "ps5/system/notify.h"
#include "ps5/system/process.hpp"
#include "service/config_file.hpp"
#include "service/patch_service.hpp"
#include "service/web_api.hpp"
#include "util/file.hpp"
#include "util/log.hpp"
#include "util/paths.hpp"

// web/index.html, embedded by tools/embed.py
#include "web_page.h"

extern "C"
{
int sceUserServiceInitialize(void*);
void sceUserServiceTerminate(void);
}

using namespace patcher;

// The name other payloads and a second ghostpatcher see in the process list.
static constexpr const char* kProcessName = "ghostpatcher.elf";

// What sceUserServiceInitialize returns when the user service is already
// running: not an error.
static constexpr unsigned kUserServiceAlreadyInitialized = 0x80960003;

static void onFatalSignal(int sig)
{
    void* bt[0x1000];
    notify("%s: %s", kProcessName, strsignal(sig));
    int count = backtrace(bt, static_cast<int>(sizeof(bt) / sizeof(bt[0])));
    backtrace_symbols_fd(bt, count, open("/dev/console", O_WRONLY));
    _exit(EXIT_FAILURE);
}

// Shows a crash on screen and writes a backtrace to the console log.
static void reportCrashes()
{
    const int fatal[] = {SIGSEGV, SIGABRT, SIGFPE, SIGILL, SIGBUS, SIGTRAP, SIGSYS};
    for (int sig : fatal)
    {
        signal(sig, onFatalSignal);
    }
}

// The pid of another process called name, or -1.
static pid_t findOtherProcess(const char* name)
{
    pid_t self = getpid();
    pid_t found = -1;
    forEachProcess([&](const kinfo_proc& ki) {
        if (ki.ki_pid == self || strcmp(ki.ki_comm, name) != 0)
        {
            return true;
        }
        found = ki.ki_pid;
        return false;
    });
    return found;
}

// Ends a ghostpatcher that is already running: two would patch every game
// twice and fight over the web port.
static void endOldInstance()
{
    for (int i = 0; i < 10; i++)
    {
        pid_t old = findOtherProcess(kProcessName);
        if (old <= 0)
        {
            return;
        }
        LOG("GHOSTPATCHER", "main", "killing old instance pid=%d (attempt %d)", old, i + 1);
        if (kill(old, SIGKILL) != 0)
        {
            LOGE("GHOSTPATCHER", "main", "kill old instance");
            kill(old, SIGTERM);
            return;
        }
        sleep(1);
    }
}

// Makes the data folders, open to anyone so patches can be copied in over
// FTP, and writes the default config.ini so there is one to edit.
static void prepareDataFolder()
{
    mkdir(kDataDir, 0755);
    mkdir(kPatchesDir, 0755);
    chmod(kDataDir, 0777);
    chmod(kPatchesDir, 0777);
    struct stat st;
    if (stat(kConfigPath, &st) != 0)
    {
        writeFile(kConfigPath, formatConfig(Settings{}));
    }
}

int main(void)
{
    signal(SIGPIPE, SIG_IGN);
    signal(SIGCHLD, SIG_IGN);
    reportCrashes();
    syscall(SYS_thr_set_name, -1, kProcessName);

    LOG("GHOSTPATCHER", "main", "ghostpatcher " VERSION_TAG " starting");
    // Without root and the system auth ID nothing below works: no data
    // folder, no ptrace, no app installer, no killing the old instance.
    if (escalate(getpid()) != 0)
    {
        notify("ghostpatcher: cannot get the privileges it needs");
        return 1;
    }
    endOldInstance();

    int rc = sceUserServiceInitialize(nullptr);
    if (rc != 0 && static_cast<unsigned>(rc) != kUserServiceAlreadyInitialized)
    {
        LOG("GHOSTPATCHER", "main", "sceUserServiceInitialize failed rc=0x%x", static_cast<unsigned>(rc));
    }
    atexit(sceUserServiceTerminate);

    prepareDataFolder();

    PatchIndex index{kPatchesDir};
    index.refresh(); // read everything now, not at the first game start
    ConfigFile config{kConfigPath};
    EnabledList enabled{kEnabledPath};
    PatchService service{GameAccess{findRunningGame, withStoppedGame}, index, enabled};

    installShortcut();
    LaunchTracker tracker;
    WebApi api{service, tracker, index,
               config,  enabled, {std::string{reinterpret_cast<const char*>(web_page), web_page_len}, VERSION_TAG, ""}};
    startWebServer(api);
    KqueueWatcher{service, config, tracker}.run();

    LOGE("GHOSTPATCHER", "main", "watcher exited, shutting down");
    return 1;
}
