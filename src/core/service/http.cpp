// SPDX-License-Identifier: GPL-3.0-or-later
// Project Headers
#include "service/http.hpp"
#include "util/json.hpp"

namespace patcher
{

bool parseRequestLine(std::string_view request, Request& out)
{
    size_t eol = request.find("\r\n");
    if (eol == std::string_view::npos)
    {
        return false;
    }
    std::string_view line = request.substr(0, eol);
    size_t sp1 = line.find(' ');
    size_t sp2 = sp1 == std::string_view::npos ? sp1 : line.find(' ', sp1 + 1);
    if (sp2 == std::string_view::npos)
    {
        return false;
    }
    std::string_view target = line.substr(sp1 + 1, sp2 - sp1 - 1);
    size_t q = target.find('?');
    out.method = line.substr(0, sp1);
    out.path = target.substr(0, q);
    out.query = q == std::string_view::npos ? std::string_view{} : target.substr(q + 1);
    return true;
}

std::string_view queryValue(std::string_view query, std::string_view key)
{
    while (!query.empty())
    {
        size_t amp = query.find('&');
        std::string_view pair = query.substr(0, amp);
        if (pair.size() > key.size() && pair.substr(0, key.size()) == key && pair[key.size()] == '=')
        {
            return pair.substr(key.size() + 1);
        }
        if (amp == std::string_view::npos)
        {
            break;
        }
        query.remove_prefix(amp + 1);
    }
    return {};
}

Response jsonError(int code, const char* message)
{
    return {code, "application/json", "{\"error\":" + jsonString(message) + "}"};
}

static const char* reason(int code)
{
    switch (code)
    {
    case 200:
        return "OK";
    case 400:
        return "Bad Request";
    case 404:
        return "Not Found";
    case 405:
        return "Method Not Allowed";
    case 409:
        return "Conflict";
    default:
        return "Internal Server Error";
    }
}

std::string serialize(const Response& response)
{
    return "HTTP/1.1 " + std::to_string(response.code) + " " + reason(response.code) +
           "\r\nContent-Type: " + response.type + "\r\nContent-Length: " + std::to_string(response.body.size()) +
           "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n" + response.body;
}

} // namespace patcher
