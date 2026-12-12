// SPDX-License-Identifier: GPL-3.0-or-later
/* tests/guests/unsupported.c: makes a call Balun does not implement
 * (pageref). Balun must stop with the call's number, not crash. */
#include "booleos.h"

void _start(void) {
    static int page = 1;
    printf("unsupported: before\n");
    int r = nos_pageref(&page);
    printf("unsupported: pageref returned %d\n", r);
    nos_exit(0);
}
