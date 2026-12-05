// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <stdio.h>
#include <string>
#include <string_view>

namespace patcher
{

// s as a quoted JSON string. Quotes, backslashes and control characters are
// escaped; other bytes (UTF-8 text from patch files) are copied as they are.
inline std::string jsonString(std::string_view s)
{
    std::string out = "\"";
    for (char c : s)
    {
        switch (c)
        {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if (static_cast<unsigned char>(c) < 0x20)
            {
                char esc[8];
                snprintf(esc, sizeof(esc), "\\u%04x", static_cast<unsigned char>(c));
                out += esc;
            }
            else
            {
                out += c;
            }
        }
    }
    return out + "\"";
}

} // namespace patcher
