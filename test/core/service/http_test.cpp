// SPDX-License-Identifier: GPL-3.0-or-later
// Host tests: request lines, query strings and responses.

// Third-party Headers
#include <gtest/gtest.h>

// Project Headers
#include "service/http.hpp"

using namespace patcher;

TEST(Http, RequestLine)
{
    Request r;
    EXPECT_TRUE(parseRequestLine("GET /api/patches?title=CUSA00001 HTTP/1.1\r\nHost: x\r\n\r\n", r));
    EXPECT_TRUE(r.method == "GET" && r.path == "/api/patches" && r.query == "title=CUSA00001");
    EXPECT_TRUE(parseRequestLine("POST /api/apply HTTP/1.1\r\n\r\n", r));
    EXPECT_TRUE(r.method == "POST" && r.path == "/api/apply" && r.query.empty());
    EXPECT_FALSE(parseRequestLine("GET /api/status HTTP/1.1", r)); // not complete yet
    EXPECT_FALSE(parseRequestLine("GET\r\n", r));
    EXPECT_FALSE(parseRequestLine("", r));
}

TEST(Http, QueryValue)
{
    EXPECT_EQ(queryValue("key=00ff&on=1", "on"), "1");
    EXPECT_EQ(queryValue("key=00ff&on=1", "key"), "00ff");
    EXPECT_EQ(queryValue("keys=1&key=2", "key"), "2"); // a longer name does not match
    EXPECT_TRUE(queryValue("on=", "on").empty());
    EXPECT_TRUE(queryValue("", "on").empty());
    EXPECT_TRUE(queryValue("title=CUSA00001", "on").empty());
}

TEST(Http, Serialize)
{
    std::string text = serialize(jsonError(409, "no game is running"));
    EXPECT_EQ(text, "HTTP/1.1 409 Conflict\r\nContent-Type: application/json\r\nContent-Length: 30\r\n"
                    "Cache-Control: no-store\r\nConnection: close\r\n\r\n{\"error\":\"no game is running\"}");
    EXPECT_NE(serialize({500, "text/plain", ""}).find("500 Internal Server Error"), std::string::npos);
}
