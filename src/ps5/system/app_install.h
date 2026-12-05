// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#ifdef __cplusplus
extern "C"
{
#endif

// Registers the title directory root/titleId (its sce_sys/param.json and
// icon0.png must already be written) with the system's app installer, so it
// shows on the home screen. Returns a negative value when the installer is
// not available or refuses it; the reason is logged.
int registerAppDir(const char* titleId, const char* root);

#ifdef __cplusplus
}
#endif
