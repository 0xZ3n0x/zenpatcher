// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <algorithm>
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include <unordered_map>
#include <unordered_set>

// Project Headers
#include "patches/patch_file.hpp"
#include "patches/patch_index.hpp"
#include "patches/patch_key.hpp"
#include "util/file.hpp"
#include "util/log.hpp"

namespace patcher
{

void PatchIndex::update()
{
    std::unordered_map<std::string, PatchFile*> known;
    for (auto& f : m_files)
    {
        known.emplace(f.path, &f);
    }

    std::vector<PatchFile> files;
    size_t read = 0;
    if (DIR* d = opendir(m_dir.c_str()))
    {
        struct dirent* ent;
        while ((ent = readdir(d)))
        {
            std::string_view name = ent->d_name;
            if (name.size() <= 4 || name.substr(name.size() - 4) != ".xml")
            {
                continue;
            }
            std::string path = m_dir + "/" + std::string{name};
            struct stat st;
            if (stat(path.c_str(), &st) != 0)
            {
                continue;
            }
            auto old = known.find(path);
            if (old != known.end() && old->second->inode == st.st_ino && old->second->size == st.st_size &&
                old->second->modified.tv_sec == st.st_mtim.tv_sec &&
                old->second->modified.tv_nsec == st.st_mtim.tv_nsec)
            {
                files.push_back(std::move(*old->second));
                continue;
            }
            // The size and time are those from before the read: a file that
            // is written to meanwhile is read again at the next look.
            PatchFile file{path, st.st_ino, st.st_size, st.st_mtim, parsePatchFile(File{path.c_str()}.readAll())};
            files.push_back(std::move(file));
            read++;
        }
        closedir(d);
    }
    if (read > 0 || files.size() != m_files.size())
    {
        LOG("GHOSTPATCHER", "patch_index", "%zu patch file(s), %zu read", files.size(), read);
    }
    m_files.swap(files);
}

void PatchIndex::refresh()
{
    std::lock_guard<std::mutex> lock{m_mutex};
    update();
}

std::vector<const PatchIndex::PatchFile*> PatchIndex::filesFor(std::string_view titleId) const
{
    std::vector<const PatchFile*> found;
    for (const auto& f : m_files)
    {
        for (const auto& id : f.patch.titleIds)
        {
            if (id.size() == titleId.size() && strncasecmp(id.data(), titleId.data(), titleId.size()) == 0)
            {
                found.push_back(&f);
                break;
            }
        }
    }
    // Of copies of a patch the first one is listed, so keep the order fixed.
    std::string own = m_dir + "/" + std::string{titleId} + ".xml";
    std::sort(found.begin(), found.end(), [&own](const PatchFile* a, const PatchFile* b) {
        bool aOwn = strcasecmp(a->path.c_str(), own.c_str()) == 0;
        bool bOwn = strcasecmp(b->path.c_str(), own.c_str()) == 0;
        return aOwn != bOwn ? aOwn : a->path < b->path;
    });
    return found;
}

std::vector<std::string> PatchIndex::pathsFor(std::string_view titleId)
{
    std::lock_guard<std::mutex> lock{m_mutex};
    update();
    std::vector<std::string> paths;
    for (const PatchFile* f : filesFor(titleId))
    {
        paths.push_back(f->path);
    }
    return paths;
}

// The game's name: the first Title an entry gives.
static const std::string& gameName(const GamePatch& patch)
{
    static const std::string kNone;
    for (const auto& entry : patch.entries)
    {
        if (!entry.title.empty())
        {
            return entry.title;
        }
    }
    return kNone;
}

std::vector<PatchIndex::Title> PatchIndex::titles()
{
    std::lock_guard<std::mutex> lock{m_mutex};
    update();
    std::vector<Title> titles;
    std::unordered_map<std::string, size_t> seen; // id -> index in titles
    for (const auto& f : m_files)
    {
        for (const auto& id : f.patch.titleIds)
        {
            auto [it, added] = seen.emplace(id, titles.size());
            if (added)
            {
                titles.push_back({id, gameName(f.patch)});
            }
            else if (titles[it->second].name.empty())
            {
                titles[it->second].name = gameName(f.patch);
            }
        }
    }
    return titles;
}

size_t PatchIndex::fileCount()
{
    std::lock_guard<std::mutex> lock{m_mutex};
    update();
    size_t count = 0;
    for (const auto& f : m_files)
    {
        if (!f.patch.titleIds.empty())
        {
            count++;
        }
    }
    return count;
}

std::vector<PatchIndex::Entry> PatchIndex::entriesFor(std::string_view titleId)
{
    std::lock_guard<std::mutex> lock{m_mutex};
    update();
    std::vector<Entry> entries;
    std::unordered_set<uint64_t> seen;
    for (const PatchFile* f : filesFor(titleId))
    {
        std::string file = f->path.substr(f->path.find_last_of('/') + 1);
        for (const auto& entry : f->patch.entries)
        {
            if (seen.insert(patchContentId(entry)).second)
            {
                entries.push_back({file, entry});
            }
        }
    }
    return entries;
}

} // namespace patcher
