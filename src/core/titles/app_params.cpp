// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <stdint.h>
#include <string.h>
#include <vector>

// Third-party Headers
#define JSMN_STATIC
#include <jsmn.h>

// Project Headers
#include "patches/matching.hpp"
#include "titles/app_params.hpp"

namespace patcher
{

namespace
{

// All numbers are little-endian, as on the console and the host.
template <typename T>
T readAt(std::string_view data, size_t offset)
{
    T value{};
    if (offset + sizeof(T) <= data.size())
    {
        memcpy(&value, data.data() + offset, sizeof(T));
    }
    return value;
}

// Text from offset up to a NUL or len bytes; empty when out of range.
std::string_view textAt(std::string_view data, size_t offset, size_t len)
{
    if (offset >= data.size())
    {
        return {};
    }
    std::string_view s = data.substr(offset, len);
    return s.substr(0, s.find('\0'));
}

struct Json
{
    std::string_view text;
    std::vector<jsmntok_t> tokens;

    std::string_view raw(int i) const
    {
        return text.substr(tokens[i].start, tokens[i].end - tokens[i].start);
    }

    // The value of key in the object at token obj, or -1.
    int member(int obj, std::string_view key) const
    {
        if (obj < 0 || tokens[obj].type != JSMN_OBJECT)
        {
            return -1;
        }
        int count = static_cast<int>(tokens.size());
        int i = obj + 1;
        while (i + 1 < count && tokens[i].start < tokens[obj].end)
        {
            if (raw(i) == key)
            {
                return i + 1;
            }
            // Skip the value and everything inside it.
            int end = tokens[i + 1].end;
            for (i += 2; i < count && tokens[i].start < end; i++)
            {
            }
        }
        return -1;
    }

    // The string at token i with its escapes resolved; empty for i < 0.
    std::string string(int i) const;
};

void appendUtf8(std::string& out, uint32_t c)
{
    if (c < 0x80)
    {
        out += static_cast<char>(c);
        return;
    }
    int extra = c < 0x800 ? 1 : c < 0x10000 ? 2 : 3;
    out += static_cast<char>((0xff00 >> (extra + 1)) | (c >> (6 * extra)));
    while (extra--)
    {
        out += static_cast<char>(0x80 | ((c >> (6 * extra)) & 0x3f));
    }
}

// Four hex digits (the tokenizer has checked them).
uint32_t hex4(std::string_view s)
{
    uint32_t v = 0;
    for (char c : s.substr(0, 4))
    {
        v = v * 16 + (c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10);
    }
    return v;
}

std::string Json::string(int i) const
{
    if (i < 0 || tokens[i].type != JSMN_STRING)
    {
        return {};
    }
    std::string_view s = raw(i);
    std::string out;
    for (size_t p = 0; p < s.size(); p++)
    {
        if (s[p] != '\\' || p + 1 >= s.size())
        {
            out += s[p];
            continue;
        }
        char e = s[++p];
        if (e == 'n' || e == 't' || e == 'r' || e == 'b' || e == 'f')
        {
            out += ' ';
        }
        else if (e == 'u' && p + 4 < s.size())
        {
            uint32_t c = hex4(s.substr(p + 1));
            p += 4;
            // A character outside the BMP is written as a surrogate pair.
            if (c >= 0xd800 && c < 0xdc00 && p + 6 < s.size() && s[p + 1] == '\\' && s[p + 2] == 'u')
            {
                c = 0x10000 + ((c - 0xd800) << 10) + (hex4(s.substr(p + 3)) - 0xdc00);
                p += 6;
            }
            appendUtf8(out, c);
        }
        else
        {
            out += e; // \" \\ \/
        }
    }
    return out;
}

} // namespace

std::optional<GameInfo> parseParamSfo(std::string_view data)
{
    // Header: magic, version, key table, data table, number of entries.
    if (data.size() < 20 || data.substr(0, 4) != std::string_view{"\0PSF", 4})
    {
        return std::nullopt;
    }
    uint32_t keys = readAt<uint32_t>(data, 8);
    uint32_t values = readAt<uint32_t>(data, 12);
    uint32_t count = readAt<uint32_t>(data, 16);
    if (count > (data.size() - 20) / 16)
    {
        return std::nullopt;
    }

    GameInfo info;
    std::string_view appVer, version, category;
    for (uint32_t i = 0; i < count; i++)
    {
        // Entry: key offset, format, length, room, value offset.
        size_t entry = 20 + 16 * static_cast<size_t>(i);
        std::string_view key = textAt(data, static_cast<size_t>(keys) + readAt<uint16_t>(data, entry), 64);
        std::string_view value = textAt(data, static_cast<size_t>(values) + readAt<uint32_t>(data, entry + 12),
                                        readAt<uint32_t>(data, entry + 4));
        if (key == "TITLE")
        {
            info.name = value;
        }
        else if (key == "APP_VER")
        {
            appVer = value;
        }
        else if (key == "VERSION")
        {
            version = value;
        }
        else if (key == "CATEGORY")
        {
            category = value;
        }
    }
    info.version = gameVersion(appVer, version);
    // "gd" is a game, "gp" a game with an update installed.
    info.isGame = category.empty() || category == "gd" || category == "gp";
    return info;
}

std::optional<GameInfo> parseParamJson(std::string_view data)
{
    if (data.substr(0, 3) == "\xef\xbb\xbf")
    {
        data.remove_prefix(3);
    }

    // Without room for tokens the parser only counts them.
    jsmn_parser parser;
    jsmn_init(&parser);
    int count = jsmn_parse(&parser, data.data(), data.size(), nullptr, 0);
    if (count <= 0)
    {
        return std::nullopt;
    }
    Json json{data, std::vector<jsmntok_t>(count)};
    jsmn_init(&parser);
    if (jsmn_parse(&parser, data.data(), data.size(), json.tokens.data(), count) != count ||
        json.tokens[0].type != JSMN_OBJECT)
    {
        return std::nullopt;
    }

    GameInfo info;
    int localized = json.member(0, "localizedParameters");
    int language = json.member(localized, json.string(json.member(localized, "defaultLanguage")));
    if (language < 0)
    {
        language = json.member(localized, "en-US");
    }
    info.name = json.string(json.member(language, "titleName"));
    info.version = json.string(json.member(0, "contentVersion"));
    // 0 is a game; the media apps have other numbers.
    int category = json.member(0, "applicationCategoryType");
    info.isGame = category < 0 || json.raw(category) == "0";
    return info;
}

} // namespace patcher
