// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/gui/balun-gui.c - the window of a Balun session.
 *
 *   balun-gui SHARED SUPERVISOR_PID
 *
 * balun starts this program (src/host/<os>/gui.c); nobody else needs to.
 * SHARED is the shared block of core/gui.h: a file descriptor on Linux, a
 * file-mapping handle on Windows, inherited from balun. The window opens
 * when a BooleOS program takes the screen (SYS_FB_TAKE) and hides when the
 * console has it again; it shows the program's pixels and sends the
 * window's keys and mouse to that program as BooleOS input events
 * (docs/input.md in BooleOS): the keyboard as device 1, like the PS/2
 * keyboard, the mouse as device 2. Closing the window sends Esc, which is
 * how Raster and most programs that draw are left.
 *
 * The helper ends when balun sets quit in the block or balun is gone.
 *
 * For tests, BALUN_GUI_TEST is a list of steps run once the window shows a
 * picture, separated by ';':
 *   shot:FILE    when the picture has not changed for 300 ms, write what
 *                the window shows to FILE (binary PPM)
 *   key:NAME     press and release a key (a, enter, esc, right, f1 ...)
 *   move:X,Y     move the mouse to X,Y
 *   click:X,Y    move there and click the left button
 *   wait:MS      wait
 *   size:W,H     resize the window to W x H, as if dragged
 *   winsize:FILE once the window has its final shape, write "W H" to FILE
 *   cursor:FILE  write "hidden" or "shown": the host's mouse cursor over
 *                the window
 *   title:FILE   write the window's title and its app id (WM_CLASS)
 * The keys and the mouse go through the same SDL events a real window
 * gets. With SDL_VIDEODRIVER=dummy this runs with no display at all.
 */
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/gui.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <signal.h>
#include <sys/mman.h>
#endif

/* BooleOS key codes and event types (kernel/input_event.h) */
enum {
    KEY_A = 1, KEY_0 = 27, KEY_ENTER = 37, KEY_ESC, KEY_BACKSPACE, KEY_TAB, KEY_SPACE,
    KEY_MINUS = 42, KEY_EQUAL, KEY_LEFTBRACKET, KEY_RIGHTBRACKET, KEY_BACKSLASH,
    KEY_SEMICOLON, KEY_APOSTROPHE, KEY_GRAVE, KEY_COMMA, KEY_DOT, KEY_SLASH,
    KEY_CAPSLOCK = 53, KEY_F1 = 54,
    KEY_INSERT = 66, KEY_HOME, KEY_PAGEUP, KEY_DELETE, KEY_END, KEY_PAGEDOWN,
    KEY_RIGHT = 72, KEY_LEFT, KEY_DOWN, KEY_UP,
    KEY_LEFTSHIFT = 76, KEY_RIGHTSHIFT, KEY_LEFTCTRL, KEY_RIGHTCTRL,
    KEY_LEFTALT, KEY_RIGHTALT, KEY_LEFTMETA, KEY_RIGHTMETA, KEY_KPASTERISK
};
enum { EV_KEY_DOWN = 1, EV_KEY_UP, EV_MOVE, EV_BUTTON_DOWN, EV_BUTTON_UP };
#define DEV_KEYBOARD 1u
#define DEV_MOUSE    2u

static gui_shared_t *g;
static unsigned long g_super;

/* ── the shared block and balun ───────────────────────────────── */
static int map_shared(const char *arg) {
#ifdef _WIN32
    HANDLE h = (HANDLE)(uintptr_t)strtoull(arg, NULL, 10);
    g = MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(gui_shared_t));
    return g ? 0 : -1;
#else
    int fd = atoi(arg);
    void *p = mmap(NULL, sizeof(gui_shared_t), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED) return -1;
    g = p;
    return 0;
#endif
}

static int supervisor_alive(void) {
#ifdef _WIN32
    HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)g_super);
    if (!h) return 0;
    int alive = WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
    CloseHandle(h);
    return alive;
#else
    return kill((pid_t)g_super, 0) == 0;
#endif
}

/* ── events to the BooleOS program ────────────────────────────── */
static void push(uint16_t type, uint16_t code, int dx, int dy, uint32_t dev, uint32_t mods) {
    gui_lock(g);
    if (g->ev_head - g->ev_tail < GUI_RING) {     /* full: the new one is dropped */
        gui_event_t *e = &g->ev[g->ev_head % GUI_RING];
        e->type = type;
        e->code = code;
        e->dx = (int16_t)dx;
        e->dy = (int16_t)dy;
        e->device_id = dev;
        e->modifiers = mods;
        g->ev_head++;
    }
    gui_unlock(g);
}

static uint32_t mods_of(Uint16 m) {
    return ((m & KMOD_SHIFT) ? 1u : 0) | ((m & KMOD_CTRL) ? 2u : 0) |
           ((m & KMOD_ALT) ? 4u : 0) | ((m & KMOD_GUI) ? 8u : 0);
}

static int key_of(SDL_Scancode s) {
    if (s >= SDL_SCANCODE_A && s <= SDL_SCANCODE_Z) return KEY_A + (s - SDL_SCANCODE_A);
    if (s >= SDL_SCANCODE_1 && s <= SDL_SCANCODE_9) return KEY_0 + 1 + (s - SDL_SCANCODE_1);
    if (s >= SDL_SCANCODE_F1 && s <= SDL_SCANCODE_F12) return KEY_F1 + (s - SDL_SCANCODE_F1);
    switch (s) {
    case SDL_SCANCODE_0: return KEY_0;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return KEY_ENTER;
    case SDL_SCANCODE_ESCAPE: return KEY_ESC;
    case SDL_SCANCODE_BACKSPACE: return KEY_BACKSPACE;
    case SDL_SCANCODE_TAB: return KEY_TAB;
    case SDL_SCANCODE_SPACE: return KEY_SPACE;
    case SDL_SCANCODE_MINUS: return KEY_MINUS;
    case SDL_SCANCODE_EQUALS: return KEY_EQUAL;
    case SDL_SCANCODE_LEFTBRACKET: return KEY_LEFTBRACKET;
    case SDL_SCANCODE_RIGHTBRACKET: return KEY_RIGHTBRACKET;
    case SDL_SCANCODE_BACKSLASH: return KEY_BACKSLASH;
    case SDL_SCANCODE_SEMICOLON: return KEY_SEMICOLON;
    case SDL_SCANCODE_APOSTROPHE: return KEY_APOSTROPHE;
    case SDL_SCANCODE_GRAVE: return KEY_GRAVE;
    case SDL_SCANCODE_COMMA: return KEY_COMMA;
    case SDL_SCANCODE_PERIOD: return KEY_DOT;
    case SDL_SCANCODE_SLASH: return KEY_SLASH;
    case SDL_SCANCODE_CAPSLOCK: return KEY_CAPSLOCK;
    case SDL_SCANCODE_INSERT: return KEY_INSERT;
    case SDL_SCANCODE_HOME: return KEY_HOME;
    case SDL_SCANCODE_PAGEUP: return KEY_PAGEUP;
    case SDL_SCANCODE_DELETE: return KEY_DELETE;
    case SDL_SCANCODE_END: return KEY_END;
    case SDL_SCANCODE_PAGEDOWN: return KEY_PAGEDOWN;
    case SDL_SCANCODE_RIGHT: return KEY_RIGHT;
    case SDL_SCANCODE_LEFT: return KEY_LEFT;
    case SDL_SCANCODE_DOWN: return KEY_DOWN;
    case SDL_SCANCODE_UP: return KEY_UP;
    case SDL_SCANCODE_LSHIFT: return KEY_LEFTSHIFT;
    case SDL_SCANCODE_RSHIFT: return KEY_RIGHTSHIFT;
    case SDL_SCANCODE_LCTRL: return KEY_LEFTCTRL;
    case SDL_SCANCODE_RCTRL: return KEY_RIGHTCTRL;
    case SDL_SCANCODE_LALT: return KEY_LEFTALT;
    case SDL_SCANCODE_RALT: return KEY_RIGHTALT;
    case SDL_SCANCODE_LGUI: return KEY_LEFTMETA;
    case SDL_SCANCODE_RGUI: return KEY_RIGHTMETA;
    case SDL_SCANCODE_KP_MULTIPLY: return KEY_KPASTERISK;
    default: return 0;
    }
}

/* BooleOS mice are relative. The program keeps its own pointer, clamped to
   the screen like Raster does; Balun keeps the same guess (gx, gy) and
   moves it to where the host pointer is. A move of -4096,-4096 puts the
   program's pointer in the corner, where the guess starts. */
static int gx, gy, g_synced;

static void mouse_to(int x, int y) {
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > (int)GUI_WIDTH - 1) x = GUI_WIDTH - 1;
    if (y > (int)GUI_HEIGHT - 1) y = GUI_HEIGHT - 1;
    if (!g_synced) {
        push(EV_MOVE, 0, -4096, -4096, DEV_MOUSE, 0);
        gx = gy = 0;
        g_synced = 1;
    }
    if (x != gx || y != gy) push(EV_MOVE, 0, x - gx, y - gy, DEV_MOUSE, mods_of(SDL_GetModState()));
    gx = x;
    gy = y;
}

/* ── the test script ──────────────────────────────────────────── */
static const struct { const char *name; SDL_Scancode sc; } g_keys[] = {
    { "enter", SDL_SCANCODE_RETURN }, { "esc", SDL_SCANCODE_ESCAPE },
    { "space", SDL_SCANCODE_SPACE }, { "tab", SDL_SCANCODE_TAB },
    { "backspace", SDL_SCANCODE_BACKSPACE },
    { "right", SDL_SCANCODE_RIGHT }, { "left", SDL_SCANCODE_LEFT },
    { "up", SDL_SCANCODE_UP }, { "down", SDL_SCANCODE_DOWN },
    { "home", SDL_SCANCODE_HOME }, { "end", SDL_SCANCODE_END },
    { "pageup", SDL_SCANCODE_PAGEUP }, { "pagedown", SDL_SCANCODE_PAGEDOWN },
    { "meta", SDL_SCANCODE_LGUI }, { "f1", SDL_SCANCODE_F1 },
};

static SDL_Scancode scancode_named(const char *n) {
    if (n[0] >= 'a' && n[0] <= 'z' && !n[1]) return (SDL_Scancode)(SDL_SCANCODE_A + (n[0] - 'a'));
    for (size_t i = 0; i < sizeof(g_keys) / sizeof(g_keys[0]); i++)
        if (strcmp(g_keys[i].name, n) == 0) return g_keys[i].sc;
    return SDL_SCANCODE_UNKNOWN;
}

static void inject_key(SDL_Scancode sc, int down) {
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    e.key.keysym.scancode = sc;
    e.key.keysym.sym = SDL_GetKeyFromScancode(sc);
    e.key.keysym.mod = (sc == SDL_SCANCODE_LGUI && down) ? KMOD_LGUI : 0;
    SDL_PushEvent(&e);
}

static void inject_mouse(Uint32 type, int x, int y) {
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    e.type = type;
    if (type == SDL_MOUSEMOTION) { e.motion.x = x; e.motion.y = y; }
    else {
        e.button.button = SDL_BUTTON_LEFT;
        e.button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
        e.button.x = x; e.button.y = y;
    }
    SDL_PushEvent(&e);
}

static char *g_script, *g_step;          /* the steps left, NULL when done */
static Uint32 g_wait_until;
static SDL_Window *g_win;

/* ── the window's shape ───────────────────────────────────────── */
/* The window always has the framebuffer's shape (4:3), so the picture fills
   it with no black bars at the sides or at the top. It opens at the
   framebuffer's own size when that fits the screen, otherwise at the
   largest 4:3 size that does. When the window is resized (by hand, or by a
   compositor that makes it fit), it goes back to 4:3 once the resizing
   stops: the side that changed the most decides the other. A maximized or
   fullscreen window keeps the size it is given, with bars. If the window
   manager does not take the size asked for (a tiling one), it is left as it
   is. */
#define SNAP_MS 250
static int g_prev_w, g_prev_h;           /* the last 4:3 size */
static int g_ask_w, g_ask_h;             /* the size asked for, 0 = none */
static int g_refused_w, g_refused_h;     /* a size the window manager kept */
static Uint32 g_snap_at;                 /* when to fix the shape, 0 = nothing to do */

static void shape_of(int w, int h, int *ow, int *oh) {
    int dw = w > g_prev_w ? w - g_prev_w : g_prev_w - w;
    int dh = h > g_prev_h ? h - g_prev_h : g_prev_h - h;
    if (dw * (int)GUI_HEIGHT >= dh * (int)GUI_WIDTH) {   /* the width moved more */
        *ow = w;
        *oh = (w * (int)GUI_HEIGHT + (int)GUI_WIDTH / 2) / (int)GUI_WIDTH;
    } else {
        *oh = h;
        *ow = (h * (int)GUI_WIDTH + (int)GUI_HEIGHT / 2) / (int)GUI_HEIGHT;
    }
    if (*ow < 64) { *ow = 64; *oh = 48; }
}

static int is_shaped(int w, int h) {
    int d = w * (int)GUI_HEIGHT - h * (int)GUI_WIDTH;
    if (d < 0) d = -d;
    return d <= (int)GUI_WIDTH;          /* within a pixel of 4:3 */
}

/* the size to open at: the framebuffer's, or smaller to fit the screen */
static void opening_size(int *w, int *h) {
    *w = (int)GUI_WIDTH;
    *h = (int)GUI_HEIGHT;
    SDL_Rect r;
    const char *drv = SDL_GetCurrentVideoDriver();
    if (drv && strcmp(drv, "dummy") == 0) return;     /* no screen to fit */
    if (SDL_GetDisplayUsableBounds(0, &r) < 0 || r.w <= 0 || r.h <= 0) return;
    int room_w = r.w - 16, room_h = r.h - 48;   /* the window's frame and title */
    if (room_w >= *w && room_h >= *h) return;
    if (room_w * (int)GUI_HEIGHT < room_h * (int)GUI_WIDTH) room_h = room_w * (int)GUI_HEIGHT / (int)GUI_WIDTH;
    if (room_h < 240) room_h = 240;
    *h = room_h;
    *w = room_h * (int)GUI_WIDTH / (int)GUI_HEIGHT;
}

static void size_changed(Uint32 now) {
    g_snap_at = now + SNAP_MS;
    if (!g_snap_at) g_snap_at = 1;
}

static void fix_shape(Uint32 now) {
    if (!g_win || !g_snap_at || now < g_snap_at) return;
    g_snap_at = 0;
    int w, h;
    SDL_GetWindowSize(g_win, &w, &h);
    Uint32 fl = SDL_GetWindowFlags(g_win);
    if (fl & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP)) return;
    if (g_ask_w) {                       /* the answer to our own resize */
        int took = (w == g_ask_w && h == g_ask_h);
        g_ask_w = g_ask_h = 0;
        if (!took && !is_shaped(w, h)) { g_refused_w = w; g_refused_h = h; return; }
    }
    if (is_shaped(w, h)) { g_prev_w = w; g_prev_h = h; return; }
    if (w == g_refused_w && h == g_refused_h) return;
    int nw, nh;
    shape_of(w, h, &nw, &nh);
    g_ask_w = nw;
    g_ask_h = nh;
    SDL_SetWindowSize(g_win, nw, nh);
    size_changed(now);                   /* look again once it has answered */
}

static void write_ppm(const char *file, SDL_Renderer *r) {
    static uint32_t px[GUI_WIDTH * GUI_HEIGHT];
    SDL_Rect all = { 0, 0, (int)GUI_WIDTH, (int)GUI_HEIGHT };
    if (SDL_RenderReadPixels(r, &all, SDL_PIXELFORMAT_ARGB8888, px, (int)GUI_WIDTH * 4) < 0) {
        fprintf(stderr, "balun-gui: cannot read the window: %s\n", SDL_GetError());
        return;
    }
    FILE *f = fopen(file, "wb");
    if (!f) { fprintf(stderr, "balun-gui: cannot write %s\n", file); return; }
    fprintf(f, "P6\n%u %u\n255\n", GUI_WIDTH, GUI_HEIGHT);
    for (uint32_t i = 0; i < GUI_WIDTH * GUI_HEIGHT; i++) {
        unsigned char rgb[3] = { (unsigned char)(px[i] >> 16), (unsigned char)(px[i] >> 8),
                                 (unsigned char)px[i] };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

/* Runs the next step if its time has come; shot_file is set when the
   step is a picture to take at the next drawing. */
static const char *script_step(Uint32 now, Uint32 last_change) {
    if (!g_step || now < g_wait_until) return NULL;
    char *end = strchr(g_step, ';');
    char step[512];
    size_t n = end ? (size_t)(end - g_step) : strlen(g_step);
    if (n >= sizeof(step)) n = sizeof(step) - 1;
    memcpy(step, g_step, n);
    step[n] = '\0';
    int x = 0, y = 0;
    static char shot[512];
    if (strncmp(step, "shot:", 5) == 0) {
        if (now - last_change < 300) return NULL;       /* still drawing */
        snprintf(shot, sizeof(shot), "%s", step + 5);
        g_step = end ? end + 1 : NULL;
        return shot;
    }
    if (strncmp(step, "key:", 4) == 0) {
        SDL_Scancode sc = scancode_named(step + 4);
        if (sc == SDL_SCANCODE_UNKNOWN) fprintf(stderr, "balun-gui: unknown key %s\n", step + 4);
        else { inject_key(sc, 1); inject_key(sc, 0); }
    } else if (sscanf(step, "move:%d,%d", &x, &y) == 2) {
        inject_mouse(SDL_MOUSEMOTION, x, y);
    } else if (sscanf(step, "click:%d,%d", &x, &y) == 2) {
        inject_mouse(SDL_MOUSEMOTION, x, y);
        inject_mouse(SDL_MOUSEBUTTONDOWN, x, y);
        inject_mouse(SDL_MOUSEBUTTONUP, x, y);
    } else if (sscanf(step, "size:%d,%d", &x, &y) == 2) {
        if (g_win) SDL_SetWindowSize(g_win, x, y);
    } else if (strncmp(step, "winsize:", 8) == 0) {
        if (g_snap_at || g_ask_w) return NULL;          /* still taking its shape */
        int w = 0, h = 0;
        if (g_win) SDL_GetWindowSize(g_win, &w, &h);
        FILE *f = fopen(step + 8, "w");
        if (f) { fprintf(f, "%d %d\n", w, h); fclose(f); }
    } else if (strncmp(step, "cursor:", 7) == 0) {
        FILE *f = fopen(step + 7, "w");
        if (f) { fputs(SDL_ShowCursor(SDL_QUERY) == SDL_DISABLE ? "hidden\n" : "shown\n", f); fclose(f); }
    } else if (strncmp(step, "title:", 6) == 0) {
        FILE *f = fopen(step + 6, "w");
        const char *cls = SDL_getenv("SDL_VIDEO_WAYLAND_WMCLASS");
        if (f) { fprintf(f, "%s\n%s\n", g_win ? SDL_GetWindowTitle(g_win) : "", cls ? cls : ""); fclose(f); }
    } else if (sscanf(step, "wait:%d", &x) == 1) {
        g_wait_until = now + (Uint32)x;
    } else if (step[0]) {
        fprintf(stderr, "balun-gui: unknown test step %s\n", step);
    }
    g_step = end ? end + 1 : NULL;
    if (!g_wait_until || g_wait_until <= now) g_wait_until = now + 100;   /* let the program react */
    return NULL;
}

/* ── the window ───────────────────────────────────────────────── */
/* SDL's pkg-config on Windows adds -Dmain=SDL_main for SDL2main, which this
   program does not use (SDL_MAIN_HANDLED): main stays main. */
#undef main

/* On Linux the window goes to Wayland when there is a Wayland session and to
   X11 otherwise (SDL alone would pick X11 first, through XWayland). A video
   driver the user chose with SDL_VIDEODRIVER wins. */
#ifdef _WIN32
#define PREFERRED_DRIVERS NULL
#else
#define PREFERRED_DRIVERS "wayland,x11"
#endif
static const char *const preferred = PREFERRED_DRIVERS;

static int list_drivers(void) {
    printf("compiled:");
    for (int i = 0; i < SDL_GetNumVideoDrivers(); i++) printf(" %s", SDL_GetVideoDriver(i));
    const char *mine = getenv("SDL_VIDEODRIVER");
    printf("\ntried: %s\n", mine && *mine ? mine : preferred ? preferred : "SDL's default");
    return 0;
}

#if SDL_VERSION_ATLEAST(2, 24, 0) || defined(_WIN32)
static int start_video(void) {
    const char *mine = getenv("SDL_VIDEODRIVER");
    int prefer = preferred && !(mine && *mine);
    if (prefer) SDL_SetHint(SDL_HINT_VIDEODRIVER, preferred);
    if (SDL_Init(SDL_INIT_VIDEO) == 0) return 0;
    if (!prefer) return -1;
    SDL_ResetHint(SDL_HINT_VIDEODRIVER);   /* neither: whatever SDL finds */
    return SDL_Init(SDL_INIT_VIDEO);
}
#else
/* SDL before 2.24 (Ubuntu 22.04 has 2.0.20) has no SDL_HINT_VIDEODRIVER or
   SDL_ResetHint, and its SDL_VIDEODRIVER names a single driver: try the
   first preferred one (Wayland), then whatever SDL finds (X11) */
static int start_video(void) {
    const char *mine = getenv("SDL_VIDEODRIVER");
    if (!preferred || (mine && *mine)) return SDL_Init(SDL_INIT_VIDEO);
    char first[32];
    snprintf(first, sizeof(first), "%.*s", (int)strcspn(preferred, ","), preferred);
    setenv("SDL_VIDEODRIVER", first, 1);
    int r = SDL_Init(SDL_INIT_VIDEO);
    unsetenv("SDL_VIDEODRIVER");
    if (r == 0) return 0;
    return SDL_Init(SDL_INIT_VIDEO);
}
#endif

/* A BooleOS program's name as the desktop sees it: "/apps/raster.elf"
   gives "raster" (lower case, letters, digits, - and _ only). */
static void prog_label(const volatile char *src, size_t n, char *out, size_t cap) {
    char name[40];
    size_t len = 0;
    for (size_t i = 0; i < n && src[i] && len < sizeof(name) - 1; i++) name[len++] = src[i];
    name[len] = '\0';
    const char *base = name;
    for (const char *c = name; *c; c++) if (*c == '/' || *c == '\\') base = c + 1;
    size_t o = 0;
    for (const char *c = base; *c && o < cap - 1; c++) {
        char ch = *c;
        if (ch == '.' && SDL_strcasecmp(c, ".elf") == 0) break;
        if (ch >= 'A' && ch <= 'Z') ch = (char)(ch - 'A' + 'a');
        if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_') out[o++] = ch;
    }
    out[o] = '\0';
}

/* The title is the program with the screen ("Raster", "Edit"), or the
   session's first program before any has it. */
static void set_title(void) {
    char t[40];
    gui_lock(g);
    prog_label(g->owner_name, sizeof(g->owner_name), t, sizeof(t));
    if (!t[0]) prog_label(g->app_name, sizeof(g->app_name), t, sizeof(t));
    gui_unlock(g);
    if (!t[0]) SDL_strlcpy(t, "BooleOS", sizeof(t));
    if (t[0] >= 'a' && t[0] <= 'z') t[0] = (char)(t[0] - 'a' + 'A');
    SDL_SetWindowTitle(g_win, t);
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "--video-drivers") == 0) return list_drivers();
    if (argc != 3) {
        fprintf(stderr, "usage: balun-gui SHARED SUPERVISOR_PID (balun starts it)\n");
        return 2;
    }
    if (map_shared(argv[1]) < 0) {
        fprintf(stderr, "balun-gui: cannot map the shared memory\n");
        return 1;
    }
    g_super = strtoul(argv[2], NULL, 10);
    for (int i = 0; i < 500 && __atomic_load_n(&g->magic, __ATOMIC_ACQUIRE) != GUI_MAGIC; i++)
        SDL_Delay(10);
    if (g->magic != GUI_MAGIC || g->version != GUI_VERSION) {
        fprintf(stderr, "balun-gui: not a Balun session it knows\n");
        g->helper_state = GUI_HELPER_FAILED;
        return 1;
    }

    /* The app id (Wayland) and WM_CLASS (X11) are balun-PROGRAM, the name
       of its desktop entry (desktop/balun-raster.desktop), so the taskbar
       shows that entry's name and icon. SDL reads them when video starts. */
    char label[24], app_id[40];
    prog_label(g->app_name, sizeof(g->app_name), label, sizeof(label));
    if (label[0]) {
        SDL_snprintf(app_id, sizeof(app_id), "balun-%s", label);
        SDL_setenv("SDL_VIDEO_WAYLAND_WMCLASS", app_id, 0);
        SDL_setenv("SDL_VIDEO_X11_WMCLASS", app_id, 0);
    }
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
    if (start_video() < 0) {
        fprintf(stderr, "balun-gui: SDL: %s\n", SDL_GetError());
        g->helper_state = GUI_HELPER_FAILED;
        return 1;
    }
    const char *t = getenv("BALUN_GUI_TEST");
    if (t && *t) g_script = g_step = SDL_strdup(t);
    SDL_strlcpy(g->video_driver, SDL_GetCurrentVideoDriver(), sizeof(g->video_driver));
    g->helper_state = GUI_HELPER_READY;

    SDL_Window *win = NULL;
    SDL_Renderer *ren = NULL;
    SDL_Texture *tex = NULL;
    int shown = 0, redraw = 0;
    uint32_t seen_owner_seq = g->owner_seq, seen_frame = g->frame_seq;
    Uint32 last_change = SDL_GetTicks();

    while (!g->quit && supervisor_alive()) {
        uint32_t owner = g->owner_pid;
        if (owner && !win) {
            int ow, oh;
            opening_size(&ow, &oh);
            win = SDL_CreateWindow("BooleOS", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                   ow, oh, SDL_WINDOW_RESIZABLE);
            g_win = win;
            g_prev_w = ow;
            g_prev_h = oh;
            if (win) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
            if (win && !ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
            if (ren) {
                SDL_RenderSetLogicalSize(ren, (int)GUI_WIDTH, (int)GUI_HEIGHT);
                tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                        (int)GUI_WIDTH, (int)GUI_HEIGHT);
            }
            if (!tex) {
                fprintf(stderr, "balun-gui: no window: %s\n", SDL_GetError());
                break;
            }
            /* The program draws its own pointer (Raster does) into the
               framebuffer, so the host's cursor is hidden over the window,
               or there would be two. SDL hides it only inside its own
               window: elsewhere the desktop's cursor stays. */
            SDL_ShowCursor(SDL_DISABLE);
            set_title();
            shown = 1;
            redraw = 1;
        } else if (owner && win && !shown) {
            SDL_ShowWindow(win);
            SDL_RaiseWindow(win);
            shown = 1;
            redraw = 1;
        } else if (!owner && win && shown) {
            SDL_HideWindow(win);
            shown = 0;
        }
        if (g->owner_seq != seen_owner_seq) {   /* a new owner starts with its own pointer */
            seen_owner_seq = g->owner_seq;
            g_synced = 0;
            if (owner && win) set_title();
            if (owner && win) {
                int mx, my;
                if (SDL_GetMouseFocus() == win) {
                    SDL_GetMouseState(&mx, &my);
                    mouse_to(mx, my);
                }
            }
        }

        SDL_Event e;
        int waited = 0;
        while (waited ? SDL_PollEvent(&e) : SDL_WaitEventTimeout(&e, 15)) {
            waited = 1;
            if (!owner) continue;                 /* the console has the screen: the terminal types */
            switch (e.type) {
            case SDL_QUIT:
                push(EV_KEY_DOWN, KEY_ESC, 0, 0, DEV_KEYBOARD, 0);
                push(EV_KEY_UP, KEY_ESC, 0, 0, DEV_KEYBOARD, 0);
                break;
            case SDL_WINDOWEVENT:
                if (e.window.event == SDL_WINDOWEVENT_CLOSE) {
                    push(EV_KEY_DOWN, KEY_ESC, 0, 0, DEV_KEYBOARD, 0);
                    push(EV_KEY_UP, KEY_ESC, 0, 0, DEV_KEYBOARD, 0);
                } else if (e.window.event == SDL_WINDOWEVENT_ENTER) {
                    g_synced = 0;
                } else if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                    size_changed(SDL_GetTicks());
                    redraw = 1;
                } else {
                    redraw = 1;
                }
                break;
            case SDL_KEYDOWN:
            case SDL_KEYUP: {
                int k = key_of(e.key.keysym.scancode);
                if (k) push(e.type == SDL_KEYDOWN ? EV_KEY_DOWN : EV_KEY_UP, (uint16_t)k, 0, 0,
                            DEV_KEYBOARD, mods_of(e.key.keysym.mod));
                break;
            }
            case SDL_MOUSEMOTION:
                mouse_to(e.motion.x, e.motion.y);
                break;
            case SDL_MOUSEBUTTONDOWN:
            case SDL_MOUSEBUTTONUP: {
                uint16_t b = e.button.button == SDL_BUTTON_LEFT ? 1 :
                             e.button.button == SDL_BUTTON_RIGHT ? 2 :
                             e.button.button == SDL_BUTTON_MIDDLE ? 3 : 0;
                if (!b) break;
                mouse_to(e.button.x, e.button.y);
                push(e.type == SDL_MOUSEBUTTONDOWN ? EV_BUTTON_DOWN : EV_BUTTON_UP, b, 0, 0,
                     DEV_MOUSE, mods_of(SDL_GetModState()));
                break;
            }
            default:
                break;
            }
        }

        Uint32 now = SDL_GetTicks();
        fix_shape(now);
        uint32_t f = __atomic_load_n(&g->frame_seq, __ATOMIC_ACQUIRE);
        if (f != seen_frame) { seen_frame = f; redraw = 1; last_change = now; }
        const char *shot = (shown && redraw == 0 && g_step) ? script_step(now, last_change) : NULL;
        if (shown && (redraw || shot)) {
            SDL_UpdateTexture(tex, NULL, g->pixels, (int)GUI_WIDTH * 4);
            SDL_RenderClear(ren);
            SDL_RenderCopy(ren, tex, NULL, NULL);
            if (shot) write_ppm(shot, ren);
            SDL_RenderPresent(ren);
            redraw = 0;
        }
    }

    if (tex) SDL_DestroyTexture(tex);
    if (ren) SDL_DestroyRenderer(ren);
    if (win) SDL_DestroyWindow(win);
    SDL_free(g_script);
    SDL_Quit();
    g->helper_state = GUI_HELPER_DONE;
    return 0;
}
