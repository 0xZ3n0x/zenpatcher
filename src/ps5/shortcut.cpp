// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <stdio.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

// Project Headers
#include "ps5/http_server.hpp"
#include "ps5/shortcut.hpp"
#include "ps5/system/app_install.h"
#include "ps5/system/notify.h"
#include "service/shortcut_param.hpp"
#include "util/file.hpp"
#include "util/log.hpp"

// icon0.png, embedded by tools/embed.py
#include "icon_png.h"

namespace patcher
{

// The entry is an "app" whose only content is a param.json that sends the
// browser to the web interface, plus an icon; the same thing payload managers
// install.
static constexpr const char* kTitleId = "GHPT00001";
static constexpr const char* kAppRoot = "/user/app/";

void installShortcut()
{
    const std::string base = std::string{kAppRoot} + kTitleId;
    const std::string sceSys = base + "/sce_sys";
    const std::string paramPath = sceSys + "/param.json";
    const std::string iconPath = sceSys + "/icon0.png";
    // Written once the installer accepted the directory, so files that are
    // right but were never registered are tried again.
    const std::string marker = base + "/.registered";
    const std::string param = shortcutParamJson(kTitleId, kWebPort);
    const std::string icon{reinterpret_cast<const char*>(icon_png), icon_png_len};

    struct stat st;
    if (stat(marker.c_str(), &st) == 0 && File{paramPath.c_str()}.readAll() == param &&
        File{iconPath.c_str()}.readAll() == icon)
    {
        return;
    }
    unlink(marker.c_str());

    LOG("GHOSTPATCHER", "shortcut", "installing the home screen entry %s", kTitleId);
    mkdir(base.c_str(), 0755);
    mkdir(sceSys.c_str(), 0755);
    if (!writeFile(paramPath.c_str(), param) || !writeFile(iconPath.c_str(), icon))
    {
        LOGE("GHOSTPATCHER", "shortcut", "cannot write the entry's files");
        return;
    }
    if (registerAppDir(kTitleId, kAppRoot) != 0)
    {
        return;
    }
    writeFile(marker.c_str(), "registered\n");
    LOG("GHOSTPATCHER", "shortcut", "the home screen entry opens http://127.0.0.1:%d/", kWebPort);
    notify("ghostpatcher: home screen entry ready");
}

} // namespace patcher
