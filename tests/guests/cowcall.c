// SPDX-License-Identifier: GPL-3.0-or-later
/* tests/guests/cowcall.c: system calls that write into a page fork() shares
 * (read from a pipe, getcwd) must give the writer its own copy, exactly like
 * a plain write does, and leave the other process's copy and refcount alone. */
#include "booleos.h"

static char g_buf[4096] __attribute__((aligned(4096)));

void _start(void) {
    int p[2], q[2];
    char c;
    g_buf[0] = 'A';
    g_buf[100] = 'A';
    if (nos_pipe(p) < 0 || nos_pipe(q) < 0) { printf("cowcall: pipe failed\n"); nos_exit(1); }
    int pid = nos_fork();
    if (pid == 0) {
        int before = nos_pageref(g_buf);
        nos_read(p[0], g_buf, 1);                 /* the host writes 'Z' here */
        nos_getcwd(g_buf + 100, 64);              /* and "/" here */
        int after = nos_pageref(g_buf);
        char out[3] = { (char)('0' + before), (char)('0' + after), g_buf[0] };
        nos_write(q[1], out, 3);
        nos_exit(0);
    }
    if (pid < 0) { printf("cowcall: fork failed\n"); nos_exit(1); }
    printf("cowcall: parent before: refcount %d\n", nos_pageref(g_buf));
    nos_write(p[1], "Z", 1);
    char out[3];
    int got = 0;
    while (got < 3) { int r = nos_read(q[0], out + got, (unsigned)(3 - got)); if (r <= 0) break; got += r; }
    nos_wait(pid);
    (void)c;
    printf("cowcall: child: refcount %c then %c, read '%c'\n", out[0], out[1], out[2]);
    printf("cowcall: parent after: refcount %d, '%c' '%c'\n", nos_pageref(g_buf), g_buf[0], g_buf[100]);
    nos_exit(0);
}
