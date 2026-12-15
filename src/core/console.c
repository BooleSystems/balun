// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/core/console.c - the BooleOS console and keyboard on a terminal.
 *
 * Output goes to Balun's stdout. Colours, the cursor position and clearing
 * become ANSI escapes when stdout is a terminal (or with --ansi); otherwise
 * they are dropped, so piped output is plain text a test can compare.
 *
 * Input comes from Balun's stdin, one byte at a time (several guests may
 * read it, so nothing is read ahead). On a terminal the line discipline is
 * switched off: BooleOS echoes typed characters itself, and so does Balun.
 * Ctrl+C reaches the program as 0x03 like on BooleOS; Ctrl+\ ends the
 * session. Keys become BooleOS characters (SYS_READ), set-1 scancodes
 * (SYS_READ_RAW) or Deflection events (SYS_INPUT_EVENT).
 *
 * When stdin ends, a read returns what it has (0 if nothing); the same
 * process reading again after that ends the session, because no key can
 * ever arrive.
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "balun.h"

static int g_tty_in;

void con_init(void) {
    int out_tty;
    host_term_init(&g_tty_in, &out_tty);
    if (g_opts.ansi < 0) g_opts.ansi = out_tty;
    if (g_opts.echo < 0) g_opts.echo = g_tty_in;
}

void con_restore(void) {
    host_term_restore();
    if (g_opts.ansi > 0) host_out("\x1b[0m", 4);
}

/* ── output ───────────────────────────────────────────────────── */
static void out(const char *s, size_t n) { host_out(s, n); }

void con_write(const char *buf, uint32_t len) {
    if (g_opts.ansi <= 0) { out(buf, len); return; }
    uint32_t start = 0;
    for (uint32_t i = 0; i < len; i++) {
        if (buf[i] == '\b') {            /* VGA: back one cell and blank it */
            out(buf + start, i - start);
            out("\b \b", 3);
            start = i + 1;
        }
    }
    out(buf + start, len - start);
}

void con_puts(const char *s) { con_write(s, (uint32_t)strlen(s)); }

void con_put_dec(uint32_t v) {
    char b[12];
    snprintf(b, sizeof(b), "%u", v);
    con_puts(b);
}

void con_put_hex(uint32_t v) {
    char b[12];
    snprintf(b, sizeof(b), "0x%08X", v);
    con_puts(b);
}

/* VGA colour (0-15) to an ANSI colour index */
static const int vga_ansi[8] = { 0, 4, 2, 6, 1, 5, 3, 7 };

void con_color(unsigned fg, unsigned bg) {
    if (g_opts.ansi <= 0) return;
    char b[32];
    fg &= 15; bg &= 15;
    int f = (fg & 8 ? 90 : 30) + vga_ansi[fg & 7];
    int k = (bg & 8 ? 100 : 40) + vga_ansi[bg & 7];
    int n = snprintf(b, sizeof(b), "\x1b[%d;%dm", f, k);
    out(b, (size_t)n);
}

void con_gotoxy(unsigned col, unsigned row) {
    if (g_opts.ansi <= 0) return;
    char b[32];
    int n = snprintf(b, sizeof(b), "\x1b[%u;%uH", row + 1, col + 1);
    out(b, (size_t)n);
}

void con_clear(void) {
    if (g_opts.ansi <= 0) return;
    out("\x1b[2J\x1b[H", 7);
}

/* ── keys ─────────────────────────────────────────────────────── */
typedef struct {
    int key;        /* KEY_*, 0 = none */
    int ch;         /* the BooleOS character, -1 = none */
    int shift, ctrl;
} keyin_t;

/* set-1 make code of each KEY_* */
static const uint8_t key_sc[KEY_UP + 1] = {
    [KEY_A + 0] = 0x1E, [KEY_A + 1] = 0x30, [KEY_A + 2] = 0x2E, [KEY_A + 3] = 0x20,
    [KEY_A + 4] = 0x12, [KEY_A + 5] = 0x21, [KEY_A + 6] = 0x22, [KEY_A + 7] = 0x23,
    [KEY_A + 8] = 0x17, [KEY_A + 9] = 0x24, [KEY_A + 10] = 0x25, [KEY_A + 11] = 0x26,
    [KEY_A + 12] = 0x32, [KEY_A + 13] = 0x31, [KEY_A + 14] = 0x18, [KEY_A + 15] = 0x19,
    [KEY_A + 16] = 0x10, [KEY_A + 17] = 0x13, [KEY_A + 18] = 0x1F, [KEY_A + 19] = 0x14,
    [KEY_A + 20] = 0x16, [KEY_A + 21] = 0x2F, [KEY_A + 22] = 0x11, [KEY_A + 23] = 0x2D,
    [KEY_A + 24] = 0x15, [KEY_A + 25] = 0x2C,
    [KEY_0] = 0x0B, [KEY_0 + 1] = 0x02, [KEY_0 + 2] = 0x03, [KEY_0 + 3] = 0x04,
    [KEY_0 + 4] = 0x05, [KEY_0 + 5] = 0x06, [KEY_0 + 6] = 0x07, [KEY_0 + 7] = 0x08,
    [KEY_0 + 8] = 0x09, [KEY_0 + 9] = 0x0A,
    [KEY_ENTER] = 0x1C, [KEY_ESC] = 0x01, [KEY_BACKSPACE] = 0x0E, [KEY_TAB] = 0x0F,
    [KEY_SPACE] = 0x39, [KEY_MINUS] = 0x0C, [KEY_EQUAL] = 0x0D,
    [KEY_LEFTBRACKET] = 0x1A, [KEY_RIGHTBRACKET] = 0x1B, [KEY_BACKSLASH] = 0x2B,
    [KEY_SEMICOLON] = 0x27, [KEY_APOSTROPHE] = 0x28, [KEY_GRAVE] = 0x29,
    [KEY_COMMA] = 0x33, [KEY_DOT] = 0x34, [KEY_SLASH] = 0x35,
    [54] = 0x3B, [55] = 0x3C, [56] = 0x3D, [57] = 0x3E, [58] = 0x3F, [59] = 0x40,
    [60] = 0x41, [61] = 0x42, [62] = 0x43, [63] = 0x44, [64] = 0x57, [65] = 0x58,
    [KEY_INSERT] = 0x52, [KEY_HOME] = 0x47, [KEY_PAGEUP] = 0x49, [KEY_DELETE] = 0x53,
    [KEY_END] = 0x4F, [KEY_PAGEDOWN] = 0x51,
    [KEY_RIGHT] = 0x4D, [KEY_LEFT] = 0x4B, [KEY_DOWN] = 0x50, [KEY_UP] = 0x48,
};

/* printable ASCII to a key, with the shift it needs (US layout) */
static void ascii_key(int c, keyin_t *k) {
    static const char plain[] = "-=[]\\;',./`";
    static const char shifted[] = "_+{}|:\"<>?~";
    static const int plain_key[] = { KEY_MINUS, KEY_EQUAL, KEY_LEFTBRACKET, KEY_RIGHTBRACKET,
        KEY_BACKSLASH, KEY_SEMICOLON, KEY_APOSTROPHE, KEY_COMMA, KEY_DOT, KEY_SLASH, KEY_GRAVE };
    static const char digit_shift[] = ")!@#$%^&*(";
    k->ch = c;
    if (c >= 'a' && c <= 'z') { k->key = KEY_A + (c - 'a'); return; }
    if (c >= 'A' && c <= 'Z') { k->key = KEY_A + (c - 'A'); k->shift = 1; return; }
    if (c >= '0' && c <= '9') { k->key = KEY_0 + (c - '0'); return; }
    if (c == ' ') { k->key = KEY_SPACE; return; }
    const char *p;
    if ((p = strchr(digit_shift, c)) != NULL) { k->key = KEY_0 + (int)(p - digit_shift); k->shift = 1; return; }
    if ((p = strchr(plain, c)) != NULL) { k->key = plain_key[p - plain]; return; }
    if ((p = strchr(shifted, c)) != NULL) { k->key = plain_key[p - shifted]; k->shift = 1; return; }
    k->key = 0;
}

static int g_eof_seen;   /* this process already got an end-of-input read */

/* The next input byte: first what con_take_ctrl_c() read ahead. */
static int in_byte(int timeout_ms) {
    int c = -2;
    ptab_lock();
    if (g_ptab->typed_tail != g_ptab->typed_head)
        c = g_ptab->typed[g_ptab->typed_tail++ % TYPEAHEAD_MAX];
    ptab_unlock();
    return c >= 0 ? c : host_in_byte(timeout_ms);
}

/* wait_status(NOS_WAIT_CTRL_C): looks for a Ctrl+C among the keys typed so
   far and drops them all if there is one, as BooleOS does. The others stay
   for the next read. Only on a terminal: a script piped into Balun is not
   typed while a program runs, and must reach the reads that follow. */
int con_take_ctrl_c(void) {
    int found = 0;
    if (!g_tty_in) return 0;
    ptab_lock();
    while (g_ptab->typed_head - g_ptab->typed_tail < TYPEAHEAD_MAX) {
        int c = host_in_byte(0);
        if (c < 0) break;
        g_ptab->typed[g_ptab->typed_head++ % TYPEAHEAD_MAX] = (uint8_t)c;
    }
    for (uint32_t i = g_ptab->typed_tail; i != g_ptab->typed_head; i++)
        if (g_ptab->typed[i % TYPEAHEAD_MAX] == 0x03) { found = 1; break; }
    if (found) g_ptab->typed_tail = g_ptab->typed_head;
    ptab_unlock();
    return found;
}

static void end_of_input(void) {
    if (g_eof_seen) session_end(0);
    g_eof_seen = 1;
}

static int tilde_key(int n) {
    switch (n) {
    case 1: case 7: return KEY_HOME;
    case 2: return KEY_INSERT;
    case 3: return KEY_DELETE;
    case 4: case 8: return KEY_END;
    case 5: return KEY_PAGEUP;
    case 6: return KEY_PAGEDOWN;
    case 11: case 12: case 13: case 14: case 15: return 54 + (n - 11);
    case 17: case 18: case 19: case 20: case 21: return 59 + (n - 17);
    case 23: return 64;
    case 24: return 65;
    default: return 0;
    }
}

/* after an ESC: a terminal key sequence, or the Esc key itself */
static void escape_key(keyin_t *k) {
    int c = in_byte(50);
    if (c < 0) { k->key = KEY_ESC; k->ch = 0x1B; return; }
    if (c != '[' && c != 'O') {          /* Alt+key: take the key */
        ascii_key(c, k);
        return;
    }
    int intro = c, params[4] = { 0, 0, 0, 0 }, np = 0;
    for (;;) {
        c = in_byte(50);
        if (c < 0) return;               /* cut short: drop it */
        if (c >= '0' && c <= '9') { if (np == 0) np = 1; params[np - 1] = params[np - 1] * 10 + (c - '0'); continue; }
        if (c == ';') { if (np == 0) np = 1; if (np < 4) np++; continue; }
        break;
    }
    int mod = np >= 2 ? params[1] - 1 : 0;
    if (mod > 0) { k->shift = (mod & 1) != 0; k->ctrl = (mod & 4) != 0; }
    switch (c) {
    case 'A': k->key = KEY_UP; break;
    case 'B': k->key = KEY_DOWN; break;
    case 'C': k->key = KEY_RIGHT; break;
    case 'D': k->key = KEY_LEFT; break;
    case 'H': k->key = KEY_HOME; break;
    case 'F': k->key = KEY_END; break;
    case 'P': case 'Q': case 'R': case 'S': if (intro == 'O' || np) k->key = 54 + (c - 'P'); break;
    case '~': k->key = tilde_key(params[0]); break;
    default: break;
    }
}

/* Waits for the next key. Returns 1 with *k filled, 0 if nothing came within
   timeout_ms, -1 at the end of input. */
static int next_key(keyin_t *k, int timeout_ms) {
    for (;;) {
        memset(k, 0, sizeof(*k));
        k->ch = -1;
        int c = in_byte(timeout_ms);
        if (c == -2) return 0;
        if (c == -1) return -1;
        if (c == 0x1C && g_tty_in) {     /* Ctrl+\: leave Balun */
            balun_err("session ended with Ctrl+\\\n");
            session_end(130);
        }
        if (c == 0x1B) { escape_key(k); if (k->key) return 1; continue; }
        if (c == 0x7F || c == 0x08) { k->key = KEY_BACKSPACE; k->ch = '\b'; return 1; }
        if (c == '\t') { k->key = KEY_TAB; k->ch = '\t'; return 1; }
        if (c == '\n' || c == '\r') {
            if (c == '\r' && !g_tty_in) continue;   /* CR LF files: one Enter */
            k->key = KEY_ENTER; k->ch = '\n';
            return 1;
        }
        if (c >= 1 && c <= 26) {         /* Ctrl+letter */
            k->key = KEY_A + (c - 1);
            k->ctrl = 1;
            k->ch = c;
            return 1;
        }
        if (c >= 0x20 && c < 0x7F) {
            ascii_key(c, k);
            if (k->key) return 1;
        }
        /* anything else (bytes of UTF-8 text, NUL) has no BooleOS key */
    }
}

int con_read_line(char *buf, uint32_t len, int raw) {
    uint32_t n = 0;
    while (n < len) {
        keyin_t k;
        int r = next_key(&k, -1);
        if (r < 0) {                      /* end of input */
            if (n == 0) end_of_input();
            return (int)n;
        }
        if (k.ch < 0 || k.ch == 0x1B) continue;
        int c = k.ch;
        if (c == 0x03) {
            con_puts("^C\n");
            buf[0] = 0x03;
            return 1;
        }
        if (g_opts.echo && !raw && !(c == '\b' && n == 0)) {
            char e = (char)c;
            con_write(&e, 1);
        }
        if (c == '\b') {
            if (n > 0) n--;
            continue;
        }
        buf[n++] = (char)c;
        if (c == '\n') break;
    }
    return (int)n;
}

uint32_t con_read_raw(void) {
    for (;;) {
        keyin_t k;
        int r = next_key(&k, -1);
        if (r < 0) { end_of_input(); return 0; }
        if (k.key <= 0 || k.key > KEY_UP || !key_sc[k.key]) continue;
        return (uint32_t)key_sc[k.key] | (k.ctrl ? 0x100u : 0) | (k.shift ? 0x200u : 0);
    }
}

static input_event_t g_pending;     /* the KEY_UP that follows a KEY_DOWN */
static int g_have_pending;

int con_input_event(input_event_t *ev, int timeout_ms, int eof_ends) {
    if (g_have_pending) {
        *ev = g_pending;
        g_have_pending = 0;
        return 1;
    }
    keyin_t k;
    int r = next_key(&k, timeout_ms);
    if (r == 0) return 0;
    if (r < 0) {
        if (!eof_ends) return -1;
        end_of_input();
        return 0;
    }
    memset(ev, 0, sizeof(*ev));
    ev->type = INPUT_EV_KEY_DOWN;
    ev->code = (uint16_t)k.key;
    ev->device_id = 1;                  /* the PS/2 keyboard */
    ev->modifiers = (k.shift ? INPUT_MOD_SHIFT : 0) | (k.ctrl ? INPUT_MOD_CTRL : 0);
    g_pending = *ev;
    g_pending.type = INPUT_EV_KEY_UP;
    g_have_pending = 1;
    return 1;
}

void con_flush_input(void) {
    g_have_pending = 0;
    ptab_lock();
    g_ptab->typed_tail = g_ptab->typed_head;
    ptab_unlock();
    host_in_flush();
}

/* ── logs ─────────────────────────────────────────────────────── */
void serial_log(const char *fmt, ...) {
    if (!g_opts.verbose) return;
    char b[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    if (n > (int)sizeof(b) - 1) n = (int)sizeof(b) - 1;
    if (n > 0) host_err(b, (size_t)n);
}

void balun_err(const char *fmt, ...) {
    char b[512];
    int p = snprintf(b, sizeof(b), "balun: ");
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(b + p, sizeof(b) - (size_t)p, fmt, ap);
    va_end(ap);
    n += p;
    if (n > (int)sizeof(b) - 1) n = (int)sizeof(b) - 1;
    if (n > 0) host_err(b, (size_t)n);
}
