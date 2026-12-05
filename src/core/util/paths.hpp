// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace patcher
{

inline constexpr const char* kDataDir = "/data/ghostpatcher";
inline constexpr const char* kPatchesDir = "/data/ghostpatcher/patches";
inline constexpr const char* kConfigPath = "/data/ghostpatcher/config.ini";
inline constexpr const char* kEnabledPath = "/data/ghostpatcher/enabled.txt";
// One directory per installed title: internal storage and the extra drives.
inline constexpr const char* kAppDirs[] = {"/user/app", "/mnt/ext0/user/app", "/mnt/ext1/user/app"};
// What the system keeps about a title: <dir>/<titleId>/param.sfo (PS4) and
// param.json (PS5); the icon of either is under the PS5 folder.
inline constexpr const char* kPs4MetaDir = "/system_data/priv/appmeta";
inline constexpr const char* kPs5MetaDir = "/user/appmeta";

} // namespace patcher
