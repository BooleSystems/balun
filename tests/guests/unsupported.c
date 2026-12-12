// SPDX-License-Identifier: GPL-3.0-or-later
/* tests/guests/unsupported.c: makes the pageref call. Run with --deny 34,
 * Balun must stop with the call's number, not crash; run plainly, it gets
 * the page's reference count (1). */
#include "booleos.h"

void _start(void) {
    static int page = 1;
    printf("unsupported: before\n");
    int r = nos_pageref(&page);
    printf("unsupported: pageref returned %d\n", r);
    nos_exit(0);
}
