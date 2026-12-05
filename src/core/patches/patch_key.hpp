// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <stdint.h>
#include <string>
#include <string_view>

// Project Headers
#include "patches/patch_file.hpp"

namespace patcher
{

// Identifies an entry by Title, Name, AppVer and AppElf, so it stays the
// same when the file is moved, renamed or reordered.
uint64_t patchKey(const PatchEntry& entry);

// Identifies what an entry does: the fields of patchKey plus ImageBase and
// every line. Entries that share it are copies of one patch (the same file
// kept under several names, say) and count once.
uint64_t patchContentId(const PatchEntry& entry);

// A key as written in the file and the web interface: 16 lower-case hex digits.
std::string keyHex(uint64_t key);
// Reads exactly 16 hex digits, nothing else.
bool parseKey(std::string_view text, uint64_t& key);

// How a patch is named in the file's comments: "Title / Name (AppVer)".
std::string patchLabel(const PatchEntry& entry);

} // namespace patcher
