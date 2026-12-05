// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <stdio.h>
#include <stdlib.h>

// Project Headers
#include "service/config_file.hpp"
#include "util/file.hpp"
#include "util/log.hpp"
#include "util/text.hpp"

namespace patcher
{

static bool parseBool(std::string_view v, bool dflt)
{
    if (v == "1" || v == "true" || v == "on" || v == "yes")
    {
        return true;
    }
    if (v == "0" || v == "false" || v == "off" || v == "no")
    {
        return false;
    }
    return dflt;
}

void parseConfig(std::string_view text, Settings& settings)
{
    for (std::string_view line : splitLines(text))
    {
        line = trim(line.substr(0, line.find('#')));
        size_t eq = line.find('=');
        if (eq == std::string_view::npos)
        {
            continue;
        }
        std::string_view key = trim(line.substr(0, eq));
        std::string_view val = trim(line.substr(eq + 1));

        if (key == "patches_auto")
        {
            settings.autoEnabled = parseBool(val, true);
        }
        else if (key == "patch_delay")
        {
            std::string digits{val};
            char* end = nullptr;
            long ms = strtol(digits.c_str(), &end, 10);
            if (digits.empty() || *end != '\0')
            {
                LOG("GHOSTPATCHER", "config_file", "invalid patch_delay value '%.*s', ignored",
                    static_cast<int>(val.size()), val.data());
            }
            else
            {
                settings.delayMs = ms < 0 ? 0 : ms > kMaxDelayMs ? kMaxDelayMs : static_cast<int>(ms);
            }
        }
        else
        {
            LOG("GHOSTPATCHER", "config_file", "unknown key '%.*s' ignored", static_cast<int>(key.size()), key.data());
        }
    }
}

std::string formatConfig(const Settings& settings)
{
    char text[256];
    snprintf(text, sizeof(text),
             "# ghostpatcher settings, also changed from the web interface\n"
             "patches_auto=%d    # 1 = apply patches when a game starts, 0 = off\n"
             "patch_delay=%d  # ms to wait after the game starts before patching\n",
             settings.autoEnabled ? 1 : 0, settings.delayMs);
    return text;
}

Settings ConfigFile::load()
{
    std::string text = File{m_path.c_str()}.readAll();
    std::lock_guard<std::mutex> lock{m_mutex};
    // The web page asks every few seconds: a bad line is logged once, when
    // the text changes, not on every look.
    if (text.empty() || text == m_lastText)
    {
        return m_last;
    }
    m_lastText = text;
    Settings settings = m_last;
    parseConfig(text, settings);
    if (settings.autoEnabled != m_last.autoEnabled)
    {
        LOG("GHOSTPATCHER", "config_file", "patches_auto=%d", static_cast<int>(settings.autoEnabled));
    }
    if (settings.delayMs != m_last.delayMs)
    {
        LOG("GHOSTPATCHER", "config_file", "patch_delay=%dms", settings.delayMs);
    }
    m_last = settings;
    return settings;
}

bool ConfigFile::save(const Settings& settings)
{
    if (!writeFile(m_path.c_str(), formatConfig(settings)))
    {
        LOGE("GHOSTPATCHER", "config_file", "cannot write config.ini");
        return false;
    }
    return true;
}

} // namespace patcher
