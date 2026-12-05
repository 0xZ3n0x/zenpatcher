// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <string>
#include <string_view>

namespace patcher
{

// The parts of an HTTP request the web interface uses; views into the request.
struct Request
{
    std::string_view method;
    std::string_view path;
    std::string_view query; // after '?', without it
};

// Reads the request line ("GET /api/patches?title=CUSA00001 HTTP/1.1") at
// the start of request. False when there is no complete one.
bool parseRequestLine(std::string_view request, Request& out);

// Value of key in a query string ("a=1&b=2"); values are numbers and title
// IDs, so no percent-decoding is needed. Empty when the key is missing.
std::string_view queryValue(std::string_view query, std::string_view key);

struct Response
{
    int code = 200;
    std::string type = "application/json";
    std::string body;
};

// {"error": message} with the given status code.
Response jsonError(int code, const char* message);

// The response as sent: status line, headers and body. Every connection is
// closed after one response, and nothing is cached.
std::string serialize(const Response& response);

} // namespace patcher
