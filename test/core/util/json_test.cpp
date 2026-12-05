// SPDX-License-Identifier: GPL-3.0-or-later
// Host tests: JSON strings for the web interface.

// Third-party Headers
#include <gtest/gtest.h>

// Project Headers
#include "util/json.hpp"

using namespace patcher;

TEST(Json, Json)
{
    EXPECT_EQ(jsonString("60 FPS"), "\"60 FPS\"");
    EXPECT_EQ(jsonString("a\"b\\c"), "\"a\\\"b\\\\c\"");
    EXPECT_EQ(jsonString("x\ny\t\x01"), "\"x\\ny\\t\\u0001\"");
    EXPECT_EQ(jsonString("Pok\xC3\xA9mon"), "\"Pok\xC3\xA9mon\""); // UTF-8 kept as is
}
