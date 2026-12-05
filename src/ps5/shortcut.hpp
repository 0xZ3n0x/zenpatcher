// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace patcher
{

// Makes sure the home screen has a "ghostpatcher" entry that opens the web
// interface in the console's browser. Nothing is done when it is already
// installed with the same files; a failure is only logged.
void installShortcut();

} // namespace patcher
