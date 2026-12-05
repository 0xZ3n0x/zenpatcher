// SPDX-License-Identifier: GPL-3.0-or-later
// Standard Headers
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

// Project Headers
#include "ps5/system/notify.h"

// The system's notification request: fields we leave at zero (a plain text
// notification), then the text.
struct NotifyRequest
{
    char pad[45];
    char msg[3075];
};

int sceKernelSendNotificationRequest(int, struct NotifyRequest*, size_t, int);

void notify(const char* fmt, ...)
{
    struct NotifyRequest req;
    memset(&req, 0, sizeof(req));
    va_list args;
    va_start(args, fmt);
    vsnprintf(req.msg, sizeof(req.msg), fmt, args);
    va_end(args);
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
}
