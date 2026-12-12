// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/host/windows/terminal.c - stdin, stdout and stderr on Windows.
 *
 * In a console, line input, echo and Ctrl+C processing are switched off and
 * virtual terminal input and output switched on: keys then arrive as the VT
 * escapes BooleOS's console code already reads on Linux, and its ANSI
 * output is drawn. Text goes both ways in UTF-8.
 */
#include <string.h>
#include "win.h"

static DWORD g_in_mode, g_out_mode;
static UINT g_out_cp;
static int g_in_saved, g_out_saved, g_in_console;
static uint8_t g_pend[4];
static int g_npend, g_ipend;

#ifndef ENABLE_VIRTUAL_TERMINAL_INPUT
#define ENABLE_VIRTUAL_TERMINAL_INPUT 0x0200
#endif
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

void host_term_init(int *in_is_tty, int *out_is_tty) {
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE), out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD m;
    g_in_console = GetFileType(in) == FILE_TYPE_CHAR && GetConsoleMode(in, &m);
    *in_is_tty = g_in_console;
    *out_is_tty = GetFileType(out) == FILE_TYPE_CHAR && GetConsoleMode(out, &m);
    if (g_in_console && GetConsoleMode(in, &g_in_mode)) {
        DWORD nm = g_in_mode & ~(DWORD)(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT);
        if (SetConsoleMode(in, nm | ENABLE_VIRTUAL_TERMINAL_INPUT) || SetConsoleMode(in, nm)) g_in_saved = 1;
    }
    if (*out_is_tty && GetConsoleMode(out, &g_out_mode)) {
        SetConsoleMode(out, g_out_mode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
        g_out_cp = GetConsoleOutputCP();
        SetConsoleOutputCP(CP_UTF8);
        g_out_saved = 1;
    }
}

void host_term_restore(void) {
    if (g_in_saved) SetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), g_in_mode);
    if (g_out_saved) {
        SetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), g_out_mode);
        SetConsoleOutputCP(g_out_cp);
    }
}

static void write_all(DWORD which, const char *s, size_t n) {
    HANDLE h = GetStdHandle(which);
    while (n > 0) {
        DWORD w = 0;
        if (!WriteFile(h, s, n > 0x10000 ? 0x10000 : (DWORD)n, &w, NULL) || w == 0) return;
        s += w;
        n -= w;
    }
}

void host_out(const char *buf, size_t len) { write_all(STD_OUTPUT_HANDLE, buf, len); }
void host_err(const char *buf, size_t len) { write_all(STD_ERROR_HANDLE, buf, len); }

/* the next typed character from the console, as UTF-8 into g_pend; 0 if
   nothing came within timeout_ms, -1 if the console is gone */
static int console_char(HANDLE in, int timeout_ms) {
    uint64_t end = timeout_ms >= 0 ? host_now_ns() + (uint64_t)timeout_ms * 1000000ull : 0;
    static WCHAR high;                    /* the first half of a surrogate pair */
    for (;;) {
        DWORD wait = INFINITE;
        if (timeout_ms >= 0) {
            uint64_t now = host_now_ns();
            wait = now >= end ? 0 : (DWORD)((end - now) / 1000000ull);
        }
        DWORD r = WaitForSingleObject(in, wait);
        if (r == WAIT_TIMEOUT) return 0;
        if (r != WAIT_OBJECT_0) return -1;
        INPUT_RECORD ev;
        DWORD n = 0;
        if (!ReadConsoleInputW(in, &ev, 1, &n)) return -1;
        if (n == 0 || ev.EventType != KEY_EVENT || !ev.Event.KeyEvent.bKeyDown) continue;
        WCHAR c = ev.Event.KeyEvent.uChar.UnicodeChar;
        if (c == 0) continue;
        WCHAR pair[2];
        int len = 1;
        if (c >= 0xD800 && c < 0xDC00) { high = c; continue; }
        if (c >= 0xDC00 && c < 0xE000) {
            if (!high) continue;
            pair[0] = high; pair[1] = c; len = 2; high = 0;
        } else {
            pair[0] = c;
        }
        int b = WideCharToMultiByte(CP_UTF8, 0, pair, len, (char *)g_pend, sizeof(g_pend), NULL, NULL);
        if (b <= 0) continue;
        g_npend = b;
        g_ipend = 0;
        return 1;
    }
}

int host_in_byte(int timeout_ms) {
    if (g_ipend < g_npend) return g_pend[g_ipend++];
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    if (g_in_console) {
        int r = console_char(in, timeout_ms);
        if (r == 0) return -2;
        if (r < 0) return -1;
        return g_pend[g_ipend++];
    }
    if (timeout_ms >= 0 && GetFileType(in) == FILE_TYPE_PIPE) {
        uint64_t end = host_now_ns() + (uint64_t)timeout_ms * 1000000ull;
        for (;;) {
            DWORD avail = 0;
            if (!PeekNamedPipe(in, NULL, 0, NULL, &avail, NULL) || avail > 0) break;  /* data, or the end */
            if (host_now_ns() >= end) return -2;
            Sleep(1);
        }
    }
    unsigned char c;
    DWORD n = 0;
    if (!ReadFile(in, &c, 1, &n, NULL) || n == 0) return -1;
    return c;
}

void host_in_flush(void) {
    g_npend = g_ipend = 0;
    if (g_in_console) FlushConsoleInputBuffer(GetStdHandle(STD_INPUT_HANDLE));
}
