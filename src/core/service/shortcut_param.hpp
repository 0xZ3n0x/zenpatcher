// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Standard Headers
#include <string>

namespace patcher
{

// param.json of the home screen entry: an "app" named ghostpatcher whose only
// content is a link (deeplinkUri) to the web interface on this port.
std::string shortcutParamJson(const char* titleId, int port);

} // namespace patcher
