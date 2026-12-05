// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <string>
#include <string_view>
#include <vector>

// Project Headers
#include "patches/enabled_list.hpp"
#include "patches/patch_key.hpp"
#include "util/file.hpp"
#include "util/log.hpp"
#include "util/text.hpp"

namespace patcher
{

// The key of a "key  # comment" line; false for blank and comment lines.
static bool lineKey(std::string_view line, uint64_t& key)
{
    return parseKey(trim(line.substr(0, line.find('#'))), key);
}

std::unordered_set<uint64_t> EnabledList::load()
{
    std::lock_guard<std::mutex> lock{m_mutex};
    std::unordered_set<uint64_t> keys;
    uint64_t key;
    std::string text = File{m_path.c_str()}.readAll();
    for (std::string_view line : splitLines(text))
    {
        if (lineKey(line, key))
        {
            keys.insert(key);
        }
    }
    return keys;
}

bool EnabledList::set(uint64_t key, bool on, const std::string& label)
{
    std::lock_guard<std::mutex> lock{m_mutex};
    // Keep every other line (comments, keys of other games) as it is.
    std::string text = File{m_path.c_str()}.readAll();
    std::vector<std::string_view> lines = splitLines(text);
    std::string out;
    bool present = false;
    uint64_t k;
    for (std::string_view line : lines)
    {
        if (lineKey(line, k) && k == key)
        {
            present = true;
            if (!on)
            {
                continue;
            }
        }
        out.append(line).append("\n");
    }
    if (lines.empty())
    {
        out = "# Patches turned on, one per line (written by the web interface)\n";
    }
    if (on && !present)
    {
        // A newline in the label would end the comment early.
        std::string comment = label;
        for (char& c : comment)
        {
            if (c == '\n' || c == '\r')
            {
                c = ' ';
            }
        }
        out += keyHex(key) + "  # " + comment + "\n";
    }

    if (!writeFile(m_path.c_str(), out))
    {
        LOGE("GHOSTPATCHER", "enabled_list", "cannot write the enabled patches file");
        return false;
    }
    return true;
}

} // namespace patcher
