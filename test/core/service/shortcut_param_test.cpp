// SPDX-License-Identifier: GPL-3.0-or-later
// Host tests: the home screen entry's param.json.

// Standard Headers
#include <string>

// Third-party Headers
#include <gtest/gtest.h>

// Project Headers
#include "service/shortcut_param.hpp"

using namespace patcher;

TEST(ShortcutParam, ShortcutParamJson)
{
    std::string json = shortcutParamJson("GHPT00001", 7744);
    EXPECT_NE(json.find("\"titleId\": \"GHPT00001\""), std::string::npos);
    EXPECT_NE(json.find("\"deeplinkUri\": \"http://127.0.0.1:7744/\""), std::string::npos);
    EXPECT_NE(json.find("\"titleName\": \"ghostpatcher\""), std::string::npos);
}
