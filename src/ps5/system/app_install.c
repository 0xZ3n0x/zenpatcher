// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <stdint.h>
#include <sys/types.h>

// Third-party Headers
#include <ps5/kernel.h>

// Project Headers
#include "ps5/system/app_install.h"
#include "util/log.hpp"

int sceKernelLoadStartModule(const char* path, int argc, const char* argv, int flags, int* unk, int* unk2);

// sceAppInstUtilAppInstallTitleDir is not exported by name, only by this NID.
#define NID_APP_INSTALL_TITLE_DIR "Wudg3Xe3heE"

typedef int (*NoArgFn)(void);
typedef int (*InstallTitleDirFn)(const char* titleId, const char* root, void* unused);
typedef int (*InstallAllFn)(void* unused);

int registerAppDir(const char* titleId, const char* root)
{
    // libSceAppInstUtil is loaded at run time and its functions looked up by
    // name: with its stub library in the link the payload does not start.
    int unused = 0;
    sceKernelLoadStartModule("/system/common/lib/libSceAppInstUtil.sprx", 0, NULL, 0, NULL, &unused);
    uint32_t handle = 0;
    if (kernel_dynlib_handle(-1, "libSceAppInstUtil.sprx", &handle) != 0)
    {
        LOG("GHOSTPATCHER", "app_install", "libSceAppInstUtil cannot be loaded");
        return -1;
    }
    NoArgFn initialize = (NoArgFn)kernel_dynlib_dlsym(-1, handle, "sceAppInstUtilInitialize");
    NoArgFn terminate = (NoArgFn)kernel_dynlib_dlsym(-1, handle, "sceAppInstUtilTerminate");
    // Where InstallTitleDir is missing, InstallAll registers every new title
    // directory under /user/app instead.
    InstallTitleDirFn installTitleDir = (InstallTitleDirFn)kernel_dynlib_resolve(-1, handle, NID_APP_INSTALL_TITLE_DIR);
    InstallAllFn installAll = (InstallAllFn)kernel_dynlib_dlsym(-1, handle, "sceAppInstUtilAppInstallAll");
    if (!initialize || !terminate || (!installTitleDir && !installAll))
    {
        LOG("GHOSTPATCHER", "app_install", "app installer functions missing");
        return -1;
    }

    int status = initialize();
    if (status != 0)
    {
        LOG("GHOSTPATCHER", "app_install", "app installer unavailable (%#x)", status);
        return -1;
    }
    status = installTitleDir ? installTitleDir(titleId, root, NULL) : installAll(NULL);
    terminate();
    if (status != 0)
    {
        LOG("GHOSTPATCHER", "app_install", "install failed (%#x)", status);
        return -1;
    }
    return 0;
}
