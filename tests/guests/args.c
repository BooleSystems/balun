// SPDX-License-Identifier: GPL-3.0-or-later
/* tests/guests/args.c: prints its argument and its BooleOS view of the
 * world (pid, cwd), so the test can check what Balun passes in. */
#include "booleos.h"

void _start(void) {
    char arg[64], cwd[128];
    int n = nos_getarg(arg, sizeof(arg));
    if (n < 0) arg[0] = 0;
    if (nos_getcwd(cwd, sizeof(cwd)) < 0) cwd[0] = 0;
    printf("args: arg=[%s] pid=%u cwd=%s\n", arg, nos_getpid(), cwd);
    nos_exit(0);
}
