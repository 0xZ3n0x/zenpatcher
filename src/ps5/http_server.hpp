// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Project Headers
#include "service/web_api.hpp"

namespace patcher
{

// Fixed, so the home screen entry's link always matches.
inline constexpr int kWebPort = 7744;

// Serves api on its own thread: http://<console-ip>:7744/, and shows the
// address once the port is open. api must outlive the server.
void startWebServer(WebApi& api);

} // namespace patcher
