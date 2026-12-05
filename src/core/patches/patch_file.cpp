// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <stdint.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <utility>

// Third-party Headers
#include "yxml.h"

// Project Headers
#include "patches/patch_file.hpp"
#include "util/log.hpp"
#include "util/text.hpp"

namespace patcher
{

// Attributes of one element, in file order.
using Attrs = std::vector<std::pair<std::string, std::string>>;

// Feeds the file to yxml and reports elements: start(parent, name, attrs)
// once a start tag is complete, end(parent, name, text) when the element
// closes, with the character data directly inside it. yxml decodes entities
// and skips comments, CDATA markers and the XML declaration. Returns false
// when the file is not well-formed; the caller then uses nothing from it.
template <typename Start, typename End>
static bool walk(std::string_view xml, Start&& start, End&& end)
{
    yxml_t x;
    char stack[4096]; // open element names plus the current attribute name
    yxml_init(&x, stack, sizeof(stack));

    // Skip the BOM and the <?xml ...?> declaration: nothing in it is used
    // (files are read as UTF-8), and some community files carry an invalid
    // one (version="1.000.004") that would make yxml reject the whole file.
    if (xml.substr(0, 3) == "\xEF\xBB\xBF")
    {
        xml.remove_prefix(3);
    }
    if (xml.substr(0, 5) == "<?xml")
    {
        size_t end = xml.find("?>");
        if (end != std::string_view::npos)
        {
            xml.remove_prefix(end + 2);
        }
    }

    std::vector<std::string> path; // open elements, innermost last
    Attrs attrs;
    std::string text;
    bool startPending = false; // yxml has no token for the end of a start tag

    auto parent = [&]() -> std::string_view { return path.size() >= 2 ? path[path.size() - 2] : std::string_view{}; };
    auto flushStart = [&] {
        if (!startPending)
        {
            return;
        }
        start(parent(), path.back(), attrs);
        attrs.clear();
        startPending = false;
    };

    for (char c : xml)
    {
        yxml_ret_t r = yxml_parse(&x, c);
        if (r < 0)
        {
            LOG("GHOSTPATCHER", "patch_file", "not well-formed (yxml error %d) at line %u col %llu — file ignored",
                static_cast<int>(r), x.line, static_cast<unsigned long long>(x.byte));
            return false;
        }
        switch (r)
        {
        case YXML_ELEMSTART:
            flushStart();
            path.emplace_back(x.elem);
            text.clear();
            startPending = true;
            break;
        case YXML_ATTRSTART:
            attrs.emplace_back(x.attr, std::string{});
            break;
        case YXML_ATTRVAL:
            attrs.back().second += x.data;
            break;
        case YXML_CONTENT:
            flushStart();
            text += x.data;
            break;
        case YXML_ELEMEND:
            flushStart();
            end(parent(), path.back(), text);
            path.pop_back();
            text.clear();
            break;
        default:
            break;
        }
    }
    if (yxml_eof(&x) != YXML_OK)
    {
        LOG("GHOSTPATCHER", "patch_file", "unexpected end of file at line %u — file ignored", x.line);
        return false;
    }
    return true;
}

static std::string_view attr(const Attrs& attrs, const char* name)
{
    for (const auto& [key, value] : attrs)
    {
        if (key == name)
        {
            return value;
        }
    }
    return {};
}

static int hexNibble(char c)
{
    if (c >= '0' && c <= '9')
    {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f')
    {
        return 10 + c - 'a';
    }
    if (c >= 'A' && c <= 'F')
    {
        return 10 + c - 'A';
    }
    return -1;
}

// Separators accepted between hex bytes for readability in patch files.
static bool isSeparator(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '-' || c == ',' || c == ':';
}

// Parses a hex string into bytes; an optional 0x prefix is skipped.
// Returns empty if the input contains an invalid character or has
// an odd number of nibbles.
static std::vector<uint8_t> parseHexBytes(std::string_view s)
{
    if (s.size() >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
    {
        s = s.substr(2);
    }
    std::vector<uint8_t> buf;
    buf.reserve(s.size() / 2 + 1);
    int high = -1; // -1: waiting for the first nibble of a pair
    for (char c : s)
    {
        if (isSeparator(c))
        {
            continue;
        }
        int n = hexNibble(c);
        if (n < 0)
        {
            return {};
        }
        if (high < 0)
        {
            high = n;
        }
        else
        {
            buf.push_back(static_cast<uint8_t>((high << 4) | n));
            high = -1;
        }
    }
    return high >= 0 ? std::vector<uint8_t>{} : buf;
}

// Parses a mask pattern such as "48 8B ?? 05 ? C3": each byte is two hex
// digits, "?" or "??" matches any byte. Spaces between bytes are optional.
static Pattern parsePattern(std::string_view s)
{
    Pattern pattern;
    for (size_t i = 0; i < s.size();)
    {
        if (isSeparator(s[i]))
        {
            i++;
            continue;
        }
        if (s[i] == '?')
        {
            pattern.push_back(-1);
            i += (i + 1 < s.size() && s[i + 1] == '?') ? 2 : 1;
            continue;
        }
        int hi = hexNibble(s[i]);
        int lo = i + 1 < s.size() ? hexNibble(s[i + 1]) : -1;
        if (hi < 0 || lo < 0)
        {
            return {};
        }
        pattern.push_back(static_cast<int16_t>((hi << 4) | lo));
        i += 2;
    }
    return pattern;
}

static std::vector<uint8_t> allocLe(size_t sz, uint64_t n)
{
    std::vector<uint8_t> buf(sz);
    for (size_t i = 0; i < sz; i++)
    {
        buf[i] = static_cast<uint8_t>((n >> (i * 8)) & 0xff);
    }
    return buf;
}

// PS-Game-Patch number rule: hex needs a 0x, # or $ prefix; without one the
// number is decimal. A leading '-' or '+' is allowed in front of either form
// (community patches write offsets as "+6").
static bool parseInteger(std::string_view s, uint64_t& magnitude, bool& negative)
{
    negative = !s.empty() && s[0] == '-';
    if (!s.empty() && (s[0] == '-' || s[0] == '+'))
    {
        s = s.substr(1);
    }
    int base = 10;
    if (s.size() >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
    {
        s = s.substr(2);
        base = 16;
    }
    else if (!s.empty() && (s[0] == '#' || s[0] == '$'))
    {
        s = s.substr(1);
        base = 16;
    }
    // strtoull would also accept a sign or spaces here; only digits may follow.
    if (s.empty() || hexNibble(s[0]) < 0 || (base == 10 && s[0] > '9'))
    {
        return false;
    }

    std::string digits{s};
    char* end = nullptr;
    errno = 0;
    magnitude = strtoull(digits.c_str(), &end, base);
    return *end == '\0' && errno == 0;
}

// Address and ImageBase are hexadecimal, with or without 0x. Anything else is
// refused: read as far as it goes it would name another place in the game.
static bool parseAddress(std::string_view s, uint64_t& address)
{
    s = trim(s);
    if (s.size() >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
    {
        s.remove_prefix(2);
    }
    if (s.empty())
    {
        return false;
    }
    for (char c : s)
    {
        if (hexNibble(c) < 0)
        {
            return false;
        }
    }
    std::string digits{s};
    errno = 0;
    address = strtoull(digits.c_str(), nullptr, 16);
    return errno == 0; // too many digits
}

// Integer value of `width` bytes, little-endian. Negative decimals are
// stored as two's complement; values that do not fit are rejected.
static std::vector<uint8_t> parseIntBytes(std::string_view s, size_t width)
{
    uint64_t magnitude;
    bool negative;
    if (!parseInteger(s, magnitude, negative))
    {
        return {};
    }
    uint64_t bits = width * 8;
    uint64_t limit = negative ? (uint64_t{1} << (bits - 1)) : (bits == 64 ? UINT64_MAX : (uint64_t{1} << bits) - 1);
    if (magnitude > limit)
    {
        return {};
    }
    return allocLe(width, negative ? 0 - magnitude : magnitude);
}

// String escapes used by patch files: \n \t \r \0 \\ and \xNN (one raw
// byte). Any other escaped character stands for itself. Strings are not
// terminated automatically; patch files add \0 where they need one.
static std::string unescape(std::string_view s)
{
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); i++)
    {
        if (s[i] != '\\' || i + 1 >= s.size())
        {
            out += s[i];
            continue;
        }
        char c = s[++i];
        if (c == 'n')
        {
            out += '\n';
        }
        else if (c == 't')
        {
            out += '\t';
        }
        else if (c == 'r')
        {
            out += '\r';
        }
        else if (c == '0')
        {
            out += '\0';
        }
        else if (c == 'x' && i + 2 < s.size() && hexNibble(s[i + 1]) >= 0 && hexNibble(s[i + 2]) >= 0)
        {
            out += static_cast<char>((hexNibble(s[i + 1]) << 4) | hexNibble(s[i + 2]));
            i += 2;
        }
        else
        {
            out += c;
        }
    }
    return out;
}

// UTF-8 to UTF-16LE, with surrogate pairs above U+FFFF. A byte that does not
// start a valid UTF-8 sequence (e.g. from \xNN) becomes the code unit 0x00NN.
static std::vector<uint8_t> toUtf16Le(const std::string& s)
{
    std::vector<uint8_t> out;
    auto put = [&](uint32_t unit) {
        out.push_back(static_cast<uint8_t>(unit & 0xff));
        out.push_back(static_cast<uint8_t>(unit >> 8));
    };
    for (size_t i = 0; i < s.size();)
    {
        uint8_t lead = static_cast<uint8_t>(s[i]);
        size_t len = lead >= 0xF0 && lead < 0xF5 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC2 && lead < 0xE0 ? 2 : 1;
        if (lead >= 0xF5)
        {
            len = 1;
        }
        uint32_t cp = len == 1 ? lead : lead & (0x7F >> len);
        for (size_t k = 1; k < len; k++)
        {
            uint8_t cont = i + k < s.size() ? static_cast<uint8_t>(s[i + k]) : 0;
            if ((cont & 0xC0) != 0x80)
            {
                len = 1;
                cp = lead;
                break;
            }
            cp = (cp << 6) | (cont & 0x3F);
        }
        i += len;
        if (cp >= 0x10000)
        {
            cp -= 0x10000;
            put(0xD800 | (cp >> 10));
            put(0xDC00 | (cp & 0x3FF));
        }
        else
        {
            put(cp);
        }
    }
    return out;
}

static std::vector<uint8_t> parseValue(std::string_view type, std::string_view val)
{
    // Compared in place, without a std::string for every <Line>.
    auto typeIs = [&](const char* s) noexcept {
        return type.size() == strlen(s) && strncasecmp(type.data(), s, type.size()) == 0;
    };

    if (typeIs("bytes"))
    {
        return parseHexBytes(val);
    }

    if (typeIs("byte"))
    {
        return parseIntBytes(val, 1);
    }
    if (typeIs("bytes16"))
    {
        return parseIntBytes(val, 2);
    }
    if (typeIs("bytes32"))
    {
        return parseIntBytes(val, 4);
    }
    if (typeIs("bytes64"))
    {
        return parseIntBytes(val, 8);
    }

    if (typeIs("float32") || typeIs("float64"))
    {
        std::string str{val};
        char* end = nullptr;
        double d = strtod(str.c_str(), &end);
        if (str.empty() || *end != '\0')
        {
            return {};
        }
        if (typeIs("float64"))
        {
            std::vector<uint8_t> buf(sizeof(double));
            memcpy(buf.data(), &d, sizeof(double));
            return buf;
        }
        float f = strtof(str.c_str(), nullptr);
        std::vector<uint8_t> buf(sizeof(float));
        memcpy(buf.data(), &f, sizeof(float));
        return buf;
    }

    if (typeIs("utf8"))
    {
        std::string s = unescape(val);
        return std::vector<uint8_t>{s.begin(), s.end()};
    }
    if (typeIs("utf16"))
    {
        return toUtf16Le(unescape(val));
    }

    return {};
}

// Returns a line with an empty value when the line cannot be used.
static PatchLine parseLine(const Attrs& attrs)
{
    auto type = attr(attrs, "Type");
    auto addr = attr(attrs, "Address");
    auto val = attr(attrs, "Value");

    if (type.empty() || addr.empty() || val.empty())
    {
        return {};
    }

    auto typeIs = [&](const char* s) noexcept {
        return type.size() == strlen(s) && strncasecmp(type.data(), s, type.size()) == 0;
    };
    auto fail = [&](const char* why) {
        LOG("GHOSTPATCHER", "patch_file", "skip line — %s: type=%.*s addr=%.*s val=%.*s", why,
            static_cast<int>(type.size()), type.data(), static_cast<int>(addr.size()), addr.data(),
            static_cast<int>(val.size()), val.data());
        (void)why;
        return PatchLine{};
    };

    PatchLine line;
    if (typeIs("mask") || typeIs("mask_jump32"))
    {
        // For mask types Address holds the pattern to search for, and Offset
        // moves from the start of the match to the bytes to patch.
        line.type = typeIs("mask") ? LineType::Mask : LineType::MaskJump32;
        line.pattern = parsePattern(addr);
        if (line.pattern.empty())
        {
            return fail("bad pattern");
        }

        auto off = attr(attrs, "Offset");
        uint64_t magnitude = 0;
        bool negative = false;
        if (!off.empty() && (!parseInteger(off, magnitude, negative) || magnitude > INT64_MAX))
        {
            return fail("bad Offset");
        }
        line.offset = negative ? -static_cast<int64_t>(magnitude) : static_cast<int64_t>(magnitude);

        if (line.type == LineType::MaskJump32)
        {
            // A rel32 jmp is 5 bytes; Size may be larger to nop out the rest
            // of the instructions it overwrites.
            auto size = attr(attrs, "Size");
            if (!size.empty() && (!parseInteger(size, magnitude, negative) || negative || magnitude < 5))
            {
                return fail("bad Size (must be >= 5)");
            }
            if (!size.empty())
            {
                line.jumpSize = static_cast<size_t>(magnitude);
            }

            line.target = parsePattern(attr(attrs, "Target"));
            if (line.target.empty())
            {
                return fail("bad or missing Target");
            }
        }

        line.value = parseHexBytes(val);
        if (line.value.empty())
        {
            return fail("bad value");
        }
        return line;
    }

    line.value = parseValue(type, val);
    if (line.value.empty())
    {
        return fail("unknown type or bad value");
    }

    if (!parseAddress(addr, line.rawAddr))
    {
        return fail("bad Address");
    }
    return line;
}

static PatchEntry parseEntry(const Attrs& attrs)
{
    auto ib = attr(attrs, "ImageBase");

    PatchEntry entry;
    entry.title = std::string{attr(attrs, "Title")};
    entry.name = std::string{attr(attrs, "Name")};
    entry.note = std::string{attr(attrs, "Note")};
    entry.author = std::string{attr(attrs, "Author")};
    entry.appVer = std::string{attr(attrs, "AppVer")};
    entry.appElf = std::string{attr(attrs, "AppElf")};
    if (!ib.empty() && !parseAddress(ib, entry.imageBase))
    {
        LOG("GHOSTPATCHER", "patch_file", "'%s' — bad ImageBase, its fixed-address lines are skipped",
            entry.name.c_str());
        entry.badImageBase = true;
    }
    return entry;
}

// Adds the text of an <ID> element without surrounding whitespace. Title IDs
// are 9 characters ("CUSA00001"); empty or overlong text is ignored.
static void addTitleId(std::vector<std::string>& ids, std::string_view text)
{
    std::string_view id = trim(text);
    if (!id.empty() && id.size() < 16)
    {
        ids.emplace_back(id);
    }
}

// <Patch> holds <TitleID><ID>…</ID></TitleID> and any number of
// <Metadata …><PatchList><Line …/></PatchList></Metadata>.
GamePatch parsePatchFile(std::string_view xml)
{
    GamePatch patch;
    PatchEntry* entry = nullptr;
    bool ok = walk(
        xml,
        [&](std::string_view parent, std::string_view name, const Attrs& attrs) {
            if (name == "Metadata")
            {
                entry = &patch.entries.emplace_back(parseEntry(attrs));
            }
            else if (name == "Line" && parent == "PatchList" && entry)
            {
                PatchLine line = parseLine(attrs);
                bool usable = !line.value.empty() && !(line.type == LineType::Write && entry->badImageBase);
                if (usable)
                {
                    entry->lines.push_back(std::move(line));
                }
            }
        },
        [&](std::string_view parent, std::string_view name, const std::string& text) {
            if (name == "ID" && parent == "TitleID")
            {
                addTitleId(patch.titleIds, text);
            }
            else if (name == "Metadata")
            {
                entry = nullptr;
            }
        });
    return ok ? patch : GamePatch{};
}

} // namespace patcher
