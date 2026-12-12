// SPDX-License-Identifier: GPL-3.0-or-later
/* tests/guests/unknown.c: a system call number BooleOS does not have.
 * The kernel returns -ENOSYS (-1 before 0.29) and goes on, and so must
 * Balun. */
#include "booleos.h"
#include "nos_arch.h"

void _start(void) {
    uint32_t r = nos_arch_syscall(200, 0, 0, 0);
    printf("unknown: call 200 returned %d\n", (int)r);
    nos_exit(3);
}
