// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <sys/types.h>
#include <mutex>
#include <string>
#include <string_view>
#include <time.h>
#include <vector>

// Project Headers
#include "patches/patch_file.hpp"

namespace patcher
{

// The patch files in a folder, parsed. Nothing watches the folder: every
// question first looks at it again and parses only the files that are new or
// have changed since the last look (by inode, size and time).
class PatchIndex
{
  public:
    explicit PatchIndex(const char* dir) : m_dir(dir)
    {
    }

    // Looks at the folder now; the questions below do this themselves.
    void refresh();

    // The files that name the title: <title ID>.xml first, then by name.
    std::vector<std::string> pathsFor(std::string_view titleId);

    struct Title
    {
        std::string id;
        std::string name; // the game's name from the patch file; may be empty
    };
    // Every title ID that has a patch file, once.
    std::vector<Title> titles();

    // How many files name a title.
    size_t fileCount();

    struct Entry
    {
        std::string file; // its name, without the folder
        PatchEntry entry;
    };
    // The entries of the title's files, in the order of pathsFor. Of
    // entries that are copies of each other (patchContentId) only the first.
    std::vector<Entry> entriesFor(std::string_view titleId);

  private:
    // An .xml file as last parsed. One that could not be parsed (still being
    // uploaded, say) has no title IDs and is parsed again once it changes.
    struct PatchFile
    {
        std::string path;
        ino_t inode;
        off_t size;
        struct timespec modified;
        GamePatch patch;
    };

    // The rest hold m_mutex.
    void update();
    std::vector<const PatchFile*> filesFor(std::string_view titleId) const;

    std::string m_dir;
    std::mutex m_mutex; // the watcher and the web interface both ask
    std::vector<PatchFile> m_files;
};

} // namespace patcher
