// SPDX-License-Identifier: GPL-3.0-or-later
// Host tests: param.sfo and param.json.

// Third-party Headers
#include <gtest/gtest.h>

// Project Headers
#include "fakes.hpp"
#include "titles/app_params.hpp"

using namespace patcher;

TEST(AppParams, Params)
{
    std::string sfo = makeSfo({{"APP_VER", "01.09"}, {"CATEGORY", "gp"}, {"TITLE", "One"}, {"VERSION", "01.00"}});
    auto info = parseParamSfo(sfo);
    EXPECT_TRUE(info && info->name == "One" && info->version == "01.09" && info->isGame);
    info = parseParamSfo(makeSfo({{"CATEGORY", "gde"}, {"VERSION", "01.02"}}));
    EXPECT_TRUE(info && info->version == "01.02" && !info->isGame);
    EXPECT_FALSE(parseParamSfo("not a table at all, whatever"));
    // Cut anywhere, it must not be read past its end.
    for (size_t n = 0; n < sfo.size(); n++)
    {
        parseParamSfo(std::string_view{sfo}.substr(0, n));
    }

    const char* json = "\xef\xbb\xbf{\"ageLevel\":{\"default\":0,\"list\":[1,{\"titleName\":\"no\"}]},"
                       "\"applicationCategoryType\":0,\"contentVersion\":\"01.002.000\","
                       "\"localizedParameters\":{\"de-DE\":{\"titleName\":\"Zwei\"},\"defaultLanguage\":\"en-US\","
                       "\"en-US\":{\"titleName\":\"Two \\u2122 \\\"x\\\" \\ud83c\\udfae\"}}}";
    info = parseParamJson(json);
    EXPECT_TRUE(info && info->name == "Two \xe2\x84\xa2 \"x\" \xf0\x9f\x8e\xae");
    EXPECT_TRUE(info && info->version == "01.002.000" && info->isGame);
    info = parseParamJson("{\"applicationCategoryType\":65536}");
    EXPECT_TRUE(info && info->name.empty() && !info->isGame);
    EXPECT_TRUE(!parseParamJson("{\"contentVersion\":\"01") && !parseParamJson("[1]") && !parseParamJson(""));
}
