// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

// Standard Headers
#include <errno.h>
#include <string.h>

#ifdef LOGGING
// The payload always writes to klog. On the host (the tests) there is no
// klog, so LOGGING is not defined there and LOG does nothing.
#include <ps5/klog.h>

#define LOG(tag, subtag, fmt, ...) klog_printf("[" tag "][" subtag "] " fmt "\n", ##__VA_ARGS__)
#define LOGE(tag, subtag, msg) klog_printf("[" tag "][" subtag "] ERROR: %s: %s\n", (msg), strerror(errno))
#else
#define LOG(tag, subtag, fmt, ...) ((void)0)
#define LOGE(tag, subtag, msg) ((void)0)
#endif
