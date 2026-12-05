// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <stdint.h>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

// Project Headers
#include "patches/enabled_list.hpp"
#include "patches/patch_index.hpp"
#include "service/config_file.hpp"
#include "service/game_access.hpp"
#include "service/http.hpp"
#include "service/launch_tracker.hpp"
#include "service/patch_service.hpp"
#include "service/patch_writer.hpp"

namespace patcher
{

// The pages and calls of the web interface.
enum class Endpoint
{
    Page,    // GET /
    Status,  // GET /api/status
    Titles,  // GET /api/titles
    Icon,    // GET /api/icon?title=
    Patches, // GET /api/patches?title=
    Config,  // POST /api/config?auto=&delay=
    Apply,   // POST /api/apply
    Enable,  // POST /api/enable?key=&on=&title=
    BadMethod,
    NotFound,
};

// State-changing calls are POST only, so a link cannot trigger them.
Endpoint endpointFor(const Request& request);

// The running game is null when none runs.
std::string statusJson(std::string_view payloadVersion, const Settings& settings, size_t patchFiles,
                       const RunningGame* game, bool patched);

// A row of /api/titles.
struct TitleRow
{
    std::string id;
    std::string name;
    std::string version;
    bool installed;
    int patches; // of an installed game
};

// Installed games first, then the titles that only have a patch file; each
// group by name, then by ID.
std::string titlesJson(std::vector<TitleRow> rows);

// /api/patches for title. game is the running game when it is this title,
// else nullptr; version is its version, or the installed one's.
std::string patchesJson(std::string_view title, std::string_view version, const RunningGame* game,
                        const std::vector<PatchIndex::Entry>& entries, const std::unordered_set<uint64_t>& enabled);

std::string applyJson(const ApplyResult& result);

// Reads auto=0|1 and delay=<ms> into settings; a value left out keeps its
// setting. Returns the error message, or nullptr when the query is good.
const char* readConfigQuery(std::string_view query, Settings& settings);

// Reads key=<16 hex digits> and on=0|1; false when either is missing or bad.
bool readEnableQuery(std::string_view query, uint64_t& key, bool& on);

// The web interface: the page and the /api calls, from the request line to
// the response. ps5/http_server.cpp serves it on a socket.
class WebApi
{
  public:
    struct Site
    {
        std::string page;           // the HTML of /
        std::string payloadVersion; // shown on the page
        std::string root;           // put before the system's paths: "" on the console
    };

    WebApi(PatchService& service, const LaunchTracker& tracker, PatchIndex& index, ConfigFile& config,
           EnabledList& enabled, Site site)
        : m_service(service), m_tracker(tracker), m_index(index), m_config(config), m_enabled(enabled),
          m_site(std::move(site))
    {
    }

    Response handle(const Request& request);

  private:
    Response status();
    Response titles();
    Response icon(std::string_view query);
    Response patches(std::string_view query);
    Response enable(std::string_view query);
    Response setConfig(std::string_view query);
    Response applyNow();

    PatchService& m_service;
    const LaunchTracker& m_tracker; // knows the game patched last
    PatchIndex& m_index;
    ConfigFile& m_config;
    EnabledList& m_enabled;
    Site m_site;
};

} // namespace patcher
