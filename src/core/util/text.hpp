// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <string_view>
#include <vector>

namespace patcher
{

// s without the spaces, tabs and line ends around it.
inline std::string_view trim(std::string_view s)
{
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string_view::npos)
    {
        return {};
    }
    return s.substr(start, s.find_last_not_of(" \t\r\n") - start + 1);
}

// The lines of text, without their '\n'; a last line without one counts too.
inline std::vector<std::string_view> splitLines(std::string_view text)
{
    std::vector<std::string_view> lines;
    while (!text.empty())
    {
        size_t eol = text.find('\n');
        lines.push_back(text.substr(0, eol));
        text = eol == std::string_view::npos ? std::string_view{} : text.substr(eol + 1);
    }
    return lines;
}

} // namespace patcher
