// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <stdint.h>
#include <sys/types.h>
#include <arpa/inet.h>
#include <atomic>
#include <functional>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <string.h>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <sys/time.h>
#include <thread>
#include <unistd.h>

// Project Headers
#include "ps5/http_server.hpp"
#include "ps5/system/notify.h"
#include "service/web_api.hpp"
#include "util/log.hpp"

namespace patcher
{

namespace
{

constexpr int kMaxClients = 8;

void sendAll(int fd, const std::string& data)
{
    size_t sent = 0;
    while (sent < data.size())
    {
        ssize_t n = send(fd, data.data() + sent, data.size() - sent, 0);
        if (n <= 0)
        {
            return;
        }
        sent += static_cast<size_t>(n);
    }
}

void serve(int fd, WebApi& api)
{
    // Only the request line is used; the header block ends with an empty line.
    std::string request;
    char buf[1024];
    while (request.find("\r\n\r\n") == std::string::npos && request.size() < 8192)
    {
        ssize_t n = recv(fd, buf, sizeof(buf), 0);
        if (n <= 0)
        {
            return;
        }
        request.append(buf, static_cast<size_t>(n));
    }
    Request req;
    if (!parseRequestLine(request, req))
    {
        return;
    }
    sendAll(fd, serialize(api.handle(req)));
}

// The console's LAN address for the start-up notification; empty without one.
std::string lanAddress()
{
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) != 0)
    {
        return {};
    }
    std::string found;
    for (ifaddrs* e = list; e && found.empty(); e = e->ifa_next)
    {
        if (!e->ifa_addr || e->ifa_addr->sa_family != AF_INET || !(e->ifa_flags & IFF_UP) ||
            (e->ifa_flags & IFF_LOOPBACK))
        {
            continue;
        }
        char text[INET_ADDRSTRLEN];
        if (inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(e->ifa_addr)->sin_addr, text, sizeof(text)))
        {
            found = text;
        }
    }
    freeifaddrs(list);
    return found;
}

int listenSocket()
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
    {
        return -1;
    }
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(kWebPort);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 || listen(fd, 8) != 0)
    {
        close(fd);
        return -1;
    }
    return fd;
}

void serverLoop(WebApi& api)
{
    // The port may be taken for a moment (a previous instance closing) or
    // the network not up yet: keep trying.
    int listenFd;
    while ((listenFd = listenSocket()) < 0)
    {
        LOGE("GHOSTPATCHER", "http_server", "cannot listen, retrying in 2 s");
        sleep(2);
    }
    LOG("GHOSTPATCHER", "http_server", "listening on port %d", kWebPort);
    // The address is shown on screen only, not logged.
    std::string ip = lanAddress();
    if (ip.empty())
    {
        notify("ghostpatcher ready: open it from the home screen");
    }
    else
    {
        notify("ghostpatcher ready: http://%s:%d", ip.c_str(), kWebPort);
    }

    // One short-lived thread per connection: browsers keep spare connections
    // open without sending anything, which must not hold up the others.
    static std::atomic<int> active{0};
    while (true)
    {
        int fd = accept(listenFd, nullptr, nullptr);
        if (fd < 0)
        {
            continue;
        }
        if (active.load() >= kMaxClients)
        {
            close(fd);
            continue;
        }
        timeval tv{5, 0};
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
        active++;
        std::thread([fd, &api] {
            serve(fd, api);
            close(fd);
            active--;
        }).detach();
    }
}

} // namespace

void startWebServer(WebApi& api)
{
    std::thread(serverLoop, std::ref(api)).detach();
}

} // namespace patcher
