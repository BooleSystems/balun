// SPDX-License-Identifier: GPL-3.0-or-later
/* tests/guests/crash.c: a page fault. Balun must report it and stop the
 * session, the way the BooleOS crash screen stops the machine. */
#include "booleos.h"

void _start(void) {
    printf("crash: about to fault\n");
    volatile uint32_t *p = (volatile uint32_t *)0x00400000u;
    *p = 1;
    printf("crash: still here\n");
    nos_exit(0);
}
