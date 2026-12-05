// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <mutex>
#include <string>
#include <string_view>
#include <utility>

namespace patcher
{

// The longest patch_delay, 10 minutes.
constexpr int kMaxDelayMs = 600000;

// The settings in config.ini.
struct Settings
{
    bool autoEnabled = true; // patches_auto: apply patches when a game starts
    int delayMs = 5000;      // patch_delay: ms to wait after the start; 0..kMaxDelayMs
};

// Reads "key=value  # comment" lines into settings. A key the text does not
// hold, or whose value does not parse, keeps its value; unknown keys are
// ignored (and logged).
void parseConfig(std::string_view text, Settings& settings);

// The text of config.ini for these settings, with a comment on each line.
std::string formatConfig(const Settings& settings);

// config.ini. Nothing watches the file: load it before a setting is used.
// The watcher and the web interface both use it, on separate threads.
class ConfigFile
{
  public:
    explicit ConfigFile(std::string path) : m_path(std::move(path))
    {
    }

    // The settings in the file. A value the file does not hold keeps the one
    // read last (at first, the default).
    Settings load();
    // Writes these settings. False when the file cannot be written.
    bool save(const Settings& settings);

  private:
    std::string m_path;
    std::mutex m_mutex;
    Settings m_last;
    std::string m_lastText; // the text m_last was read from
};

} // namespace patcher
