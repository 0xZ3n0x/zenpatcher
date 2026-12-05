// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <stdint.h>
#include <mutex>
#include <string>
#include <unordered_set>
#include <utility>

namespace patcher
{

// enabled.txt: the patches the user turned on. As in ps-patch-system, a patch
// file's own Enabled / isEnabled attributes are not used: a patch is applied
// only once it is turned on, and every patch starts off. The file holds one
// key per line (16 hex digits), a '#' comment after it naming the patch. It is
// read on every use, so an edit over FTP counts at once. The watcher and the
// web interface both use it, on separate threads.
class EnabledList
{
  public:
    explicit EnabledList(std::string path) : m_path(std::move(path))
    {
    }

    // The keys in the file; empty when it does not exist.
    std::unordered_set<uint64_t> load();
    // Turns key on or off; label is written as the line's comment. Every
    // other line is kept as it is. False when the file cannot be written.
    bool set(uint64_t key, bool on, const std::string& label);

  private:
    std::string m_path;
    std::mutex m_mutex;
};

} // namespace patcher
