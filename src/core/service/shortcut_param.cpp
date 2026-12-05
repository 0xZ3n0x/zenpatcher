// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <stdio.h>

// Project Headers
#include "service/shortcut_param.hpp"

namespace patcher
{

std::string shortcutParamJson(const char* titleId, int port)
{
    char text[512];
    snprintf(text, sizeof(text),
             "{\n"
             "    \"titleId\": \"%s\",\n"
             "    \"applicationCategoryType\": 65536,\n"
             "    \"deeplinkUri\": \"http://127.0.0.1:%d/\",\n"
             "    \"localizedParameters\": {\n"
             "        \"defaultLanguage\": \"en-US\",\n"
             "        \"en-US\": {\n"
             "            \"titleName\": \"ghostpatcher\"\n"
             "        }\n"
             "    }\n"
             "}\n",
             titleId, port);
    return text;
}

} // namespace patcher
