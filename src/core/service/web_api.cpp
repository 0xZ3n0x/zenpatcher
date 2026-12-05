// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <algorithm>
#include <unordered_set>

// Project Headers
#include "patches/matching.hpp"
#include "patches/patch_key.hpp"
#include "service/web_api.hpp"
#include "titles/installed_titles.hpp"
#include "util/file.hpp"
#include "util/json.hpp"

namespace patcher
{

Endpoint endpointFor(const Request& request)
{
    struct Route
    {
        const char* path;
        bool post;
        Endpoint endpoint;
    };
    static const Route kRoutes[] = {
        {"/", false, Endpoint::Page},
        {"/api/status", false, Endpoint::Status},
        {"/api/titles", false, Endpoint::Titles},
        {"/api/icon", false, Endpoint::Icon},
        {"/api/patches", false, Endpoint::Patches},
        {"/api/config", true, Endpoint::Config},
        {"/api/apply", true, Endpoint::Apply},
        {"/api/enable", true, Endpoint::Enable},
    };
    for (const Route& route : kRoutes)
    {
        if (request.path != route.path)
        {
            continue;
        }
        if (request.method != (route.post ? "POST" : "GET"))
        {
            return Endpoint::BadMethod;
        }
        return route.endpoint;
    }
    return Endpoint::NotFound;
}

static const char* boolJson(bool b)
{
    return b ? "true" : "false";
}

std::string statusJson(std::string_view payloadVersion, const Settings& settings, size_t patchFiles,
                       const RunningGame* running, bool patched)
{
    std::string game = "null";
    if (running)
    {
        const RunningGame& g = *running;
        game = "{\"titleId\":" + jsonString(g.titleId) + ",\"version\":" + jsonString(g.version) +
               ",\"elf\":" + jsonString(g.elf) + ",\"pid\":" + std::to_string(g.pid) +
               ",\"patched\":" + boolJson(patched) + "}";
    }
    return "{\"version\":" + jsonString(payloadVersion) + ",\"auto\":" + boolJson(settings.autoEnabled) +
           ",\"delay\":" + std::to_string(settings.delayMs) + ",\"patchFiles\":" + std::to_string(patchFiles) +
           ",\"game\":" + game + "}";
}

std::string titlesJson(std::vector<TitleRow> rows)
{
    std::sort(rows.begin(), rows.end(), [](const TitleRow& a, const TitleRow& b) {
        if (a.installed != b.installed)
        {
            return a.installed;
        }
        if (a.name != b.name)
        {
            return a.name < b.name;
        }
        return a.id < b.id;
    });
    std::string list;
    for (const auto& r : rows)
    {
        if (!list.empty())
        {
            list += ',';
        }
        list += "{\"id\":" + jsonString(r.id) + ",\"name\":" + jsonString(r.name) +
                ",\"version\":" + jsonString(r.version) + ",\"installed\":" + boolJson(r.installed) +
                ",\"patches\":" + std::to_string(r.patches) + "}";
    }
    return "{\"titles\":[" + list + "]}";
}

// The word the web page shows for an entry's state.
static const char* statusName(EntryStatus status)
{
    switch (status)
    {
    case EntryStatus::Applies:
        return "applies";
    case EntryStatus::Off:
        return "off";
    case EntryStatus::OtherVersion:
        return "version";
    case EntryStatus::OtherElf:
        return "elf";
    }
    return "";
}

std::string patchesJson(std::string_view title, std::string_view version, const RunningGame* game,
                        const std::vector<PatchIndex::Entry>& entries, const std::unordered_set<uint64_t>& enabled)
{
    std::string list;
    for (const auto& [file, e] : entries)
    {
        uint64_t key = patchKey(e);
        bool on = enabled.count(key) != 0;
        // For the running game the state says whether the entry matches it;
        // for another game it is on or off, or for another version.
        const char* state = on ? "on" : "off";
        if (game)
        {
            state = statusName(entryStatus(e, game->elf, version, enabled));
        }
        else if (!appVerFits(e.appVer, version))
        {
            state = statusName(EntryStatus::OtherVersion);
        }
        if (!list.empty())
        {
            list += ',';
        }
        list += "{\"key\":\"" + keyHex(key) + "\",\"file\":" + jsonString(file) + ",\"name\":" + jsonString(e.name) +
                ",\"note\":" + jsonString(e.note) + ",\"author\":" + jsonString(e.author) +
                ",\"appVer\":" + jsonString(e.appVer) + ",\"appElf\":" + jsonString(e.appElf) +
                ",\"lines\":" + std::to_string(e.lines.size()) + ",\"enabled\":" + boolJson(on) + ",\"status\":\"" +
                state + "\"}";
    }
    return "{\"titleId\":" + jsonString(title) + ",\"version\":" + jsonString(version) +
           ",\"running\":" + boolJson(game != nullptr) + ",\"entries\":[" + list + "]}";
}

std::string applyJson(const ApplyResult& result)
{
    return "{\"applied\":" + std::to_string(result.applied) + ",\"complete\":" + boolJson(result.complete) + "}";
}

const char* readConfigQuery(std::string_view query, Settings& settings)
{
    std::string_view a = queryValue(query, "auto");
    if (a == "0" || a == "1")
    {
        settings.autoEnabled = a == "1";
    }
    else if (!a.empty())
    {
        return "auto must be 0 or 1";
    }
    std::string_view d = queryValue(query, "delay");
    if (d.empty())
    {
        return nullptr;
    }
    // Digits only, checked after each one so a long number cannot overflow.
    long ms = 0;
    for (char c : d)
    {
        if (c < '0' || c > '9')
        {
            return "delay must be 0..600000 ms";
        }
        ms = ms * 10 + (c - '0');
        if (ms > kMaxDelayMs)
        {
            return "delay must be 0..600000 ms";
        }
    }
    settings.delayMs = static_cast<int>(ms);
    return nullptr;
}

bool readEnableQuery(std::string_view query, uint64_t& key, bool& on)
{
    std::string_view value = queryValue(query, "on");
    if (value != "0" && value != "1")
    {
        return false;
    }
    on = value == "1";
    return parseKey(queryValue(query, "key"), key);
}

static Response json(std::string body)
{
    return {200, "application/json", std::move(body)};
}

Response WebApi::handle(const Request& request)
{
    switch (endpointFor(request))
    {
    case Endpoint::Page:
        return {200, "text/html; charset=utf-8", m_site.page};
    case Endpoint::Status:
        return status();
    case Endpoint::Titles:
        return titles();
    case Endpoint::Icon:
        return icon(request.query);
    case Endpoint::Patches:
        return patches(request.query);
    case Endpoint::Config:
        return setConfig(request.query);
    case Endpoint::Apply:
        return applyNow();
    case Endpoint::Enable:
        return enable(request.query);
    case Endpoint::BadMethod:
        return jsonError(405, "method not allowed");
    case Endpoint::NotFound:
        break;
    }
    return jsonError(404, "not found");
}

Response WebApi::status()
{
    auto game = m_service.findRunningGame();
    bool patched = game && game->pid == m_tracker.lastPatched();
    return json(
        statusJson(m_site.payloadVersion, m_config.load(), m_index.fileCount(), game ? &*game : nullptr, patched));
}

Response WebApi::titles()
{
    std::vector<TitleRow> rows;
    std::unordered_set<std::string> installed;
    for (auto& g : installedGames(m_site.root))
    {
        TitleRow row{g.titleId, g.info.name, g.info.version, true, 0};
        for (const auto& e : m_index.entriesFor(g.titleId))
        {
            row.patches++;
            if (row.name.empty())
            {
                row.name = e.entry.title;
            }
        }
        installed.insert(g.titleId);
        rows.push_back(std::move(row));
    }
    for (auto& t : m_index.titles())
    {
        if (!installed.count(t.id))
        {
            rows.push_back({t.id, t.name, {}, false, 0});
        }
    }
    return json(titlesJson(std::move(rows)));
}

// The title's icon as the system keeps it.
Response WebApi::icon(std::string_view query)
{
    std::string_view title = queryValue(query, "title");
    if (!isTitleId(title))
    {
        return jsonError(400, "need title=<CUSA or PPSA and five digits>");
    }
    std::string png = File{iconPath(title, m_site.root).c_str()}.readAll();
    if (png.empty())
    {
        return jsonError(404, "no icon");
    }
    return {200, "image/png", std::move(png)};
}

// The title's patch entries; without a title, the running game's.
Response WebApi::patches(std::string_view query)
{
    auto game = m_service.findRunningGame();
    std::string title{queryValue(query, "title")};
    if (title.empty() && game)
    {
        title = game->titleId;
    }
    if (title.empty())
    {
        return json("{\"titleId\":null,\"running\":false,\"entries\":[]}");
    }
    bool running = game && game->titleId == title;
    std::string version;
    if (running)
    {
        version = game->version;
    }
    else if (auto installed = installedGame(title, m_site.root))
    {
        version = installed->info.version;
    }
    return json(patchesJson(title, version, running ? &*game : nullptr, m_index.entriesFor(title), m_enabled.load()));
}

// Turns one of the title's patches on or off (without a title, the running
// game's). It takes effect the next time the patches are applied; a patch
// already written stays until the game restarts.
Response WebApi::enable(std::string_view query)
{
    uint64_t key = 0;
    bool on = false;
    if (!readEnableQuery(query, key, on))
    {
        return jsonError(400, "need key=<16 hex digits> and on=0|1");
    }
    std::string title{queryValue(query, "title")};
    if (title.empty())
    {
        auto game = m_service.findRunningGame();
        if (!game)
        {
            return jsonError(409, "no game is running; name one with title=");
        }
        title = game->titleId;
    }
    std::string label;
    for (const auto& e : m_index.entriesFor(title))
    {
        if (patchKey(e.entry) == key)
        {
            label = patchLabel(e.entry);
            break;
        }
    }
    if (label.empty())
    {
        return jsonError(404, "no such patch for this title");
    }
    if (!m_enabled.set(key, on, label))
    {
        return jsonError(500, "cannot write enabled.txt");
    }
    return patches(query);
}

Response WebApi::setConfig(std::string_view query)
{
    Settings settings = m_config.load();
    if (const char* error = readConfigQuery(query, settings))
    {
        return jsonError(400, error);
    }
    if (!m_config.save(settings))
    {
        return jsonError(500, "cannot write config.ini");
    }
    return status(); // reads the file just written
}

Response WebApi::applyNow()
{
    auto result = m_service.patchNow();
    if (!result)
    {
        return jsonError(409, "no game is running");
    }
    return json(applyJson(*result));
}

} // namespace patcher
