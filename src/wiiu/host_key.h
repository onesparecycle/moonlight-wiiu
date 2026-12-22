// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <string.h>
#include <strings.h>

// DNS identifiers compare case-insensitively with an optional root dot.
// Keep the original spelling on disk, including the wake record key.
static inline bool host_same(const char *a, const char *b)
{
    if (!a || !b) return false;
    size_t x=strlen(a), y=strlen(b);
    if (x && a[x-1]=='.') --x;
    if (y && b[y-1]=='.') --y;
    return x && x==y && !strncasecmp(a,b,x);
}
