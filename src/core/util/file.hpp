// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <sys/types.h>
#include <fcntl.h>
#include <stdio.h>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>

namespace patcher
{

class File
{
  public:
    explicit File(int fd = -1) : m_fd(fd)
    {
    }

    explicit File(const char* path, int flags = O_RDONLY) : m_fd(open(path, flags))
    {
    }

    ~File()
    {
        if (m_fd >= 0)
        {
            close(m_fd);
        }
    }

    File(const File&) = delete;
    File& operator=(const File&) = delete;

    File(File&& o) noexcept : m_fd(o.m_fd)
    {
        o.m_fd = -1;
    }

    File& operator=(File&& o) noexcept
    {
        if (m_fd >= 0)
        {
            close(m_fd);
        }
        m_fd = o.m_fd;
        o.m_fd = -1;
        return *this;
    }

    explicit operator bool() const
    {
        return m_fd >= 0;
    }
    operator int() const
    {
        return m_fd;
    }

    // The whole file; empty when it cannot be read or is over kMaxBytes.
    std::string readAll() const
    {
        if (!*this)
        {
            return {};
        }
        struct stat st;
        if (fstat(m_fd, &st) != 0 || st.st_size <= 0 || static_cast<size_t>(st.st_size) > kMaxBytes)
        {
            return {};
        }
        std::string buf(static_cast<size_t>(st.st_size), '\0');
        if (read(m_fd, buf.data(), st.st_size) != st.st_size)
        {
            return {};
        }
        return buf;
    }

  private:
    static constexpr size_t kMaxBytes = 4u * 1024u * 1024u;
    int m_fd;
};

// Replaces the file at path with data. False when it cannot be written.
inline bool writeFile(const char* path, std::string_view data)
{
    FILE* f = fopen(path, "wb");
    if (!f)
    {
        return false;
    }
    bool written = fwrite(data.data(), 1, data.size(), f) == data.size();
    // fclose flushes, so it can fail too.
    return fclose(f) == 0 && written;
}

} // namespace patcher
