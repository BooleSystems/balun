// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/host/linux/terminal.c - stdin, stdout and stderr on Linux.
 *
 * On a terminal the line discipline is switched off (no line editing, no
 * echo, Ctrl+C and Ctrl+\ as bytes): BooleOS edits lines and echoes typed
 * characters itself, and the core does that part.
 */
#include <errno.h>
#include <poll.h>
#include <termios.h>
#include <unistd.h>
#include "../../host.h"

static struct termios g_saved;
static int g_saved_ok, g_in_tty;

void host_term_init(int *in_is_tty, int *out_is_tty) {
    g_in_tty = isatty(0);
    *in_is_tty = g_in_tty;
    *out_is_tty = isatty(1);
    if (g_in_tty && tcgetattr(0, &g_saved) == 0) {
        struct termios t = g_saved;
        t.c_lflag &= (tcflag_t)~(ICANON | ECHO | ISIG);
        t.c_cc[VMIN] = 1;
        t.c_cc[VTIME] = 0;
        if (tcsetattr(0, TCSANOW, &t) == 0) g_saved_ok = 1;
    }
}

void host_term_restore(void) {
    if (g_saved_ok) tcsetattr(0, TCSANOW, &g_saved);
}

static void write_all(int fd, const char *s, size_t n) {
    while (n > 0) {
        ssize_t r = write(fd, s, n);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) return;
        s += r;
        n -= (size_t)r;
    }
}

void host_out(const char *buf, size_t len) { write_all(1, buf, len); }
void host_err(const char *buf, size_t len) { write_all(2, buf, len); }

int host_in_byte(int timeout_ms) {
    if (timeout_ms >= 0) {
        struct pollfd p = { .fd = 0, .events = POLLIN };
        int r;
        do { r = poll(&p, 1, timeout_ms); } while (r < 0 && errno == EINTR);
        if (r == 0) return -2;
    }
    unsigned char c;
    for (;;) {
        ssize_t r = read(0, &c, 1);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) return -1;
        return c;
    }
}

void host_in_flush(void) {
    if (g_in_tty) tcflush(0, TCIFLUSH);
}
