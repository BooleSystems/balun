// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/core/gui.h - the memory Balun shares with its window helper.
 *
 * BooleOS programs that draw (Raster, through SYS_FB_INFO, SYS_FB_TAKE and
 * SYS_FB_BLIT) get a window: a second program, balun-gui (src/gui/), shows
 * the framebuffer with SDL2 and sends the window's keys and mouse back as
 * BooleOS input events. balun itself never links SDL: it is a 32-bit
 * program that guest code runs inside, and the helper is an ordinary
 * program of the host's own kind.
 *
 * The two share this block: guests write the pixels and the screen's owner,
 * the helper writes input events. Every field is a 32-bit integer (or an
 * array of them), so the layout is the same in a 32-bit and a 64-bit
 * program. The lock is a spinlock on `lock`, taken with an atomic exchange;
 * it guards the event ring and the owner.
 *
 * Nothing here depends on the host or on SDL: the helper includes this file
 * on its own.
 */
#ifndef BALUN_GUI_H
#define BALUN_GUI_H

#include <stdint.h>

#define GUI_MAGIC    0x49554742u        /* "BGUI" */
#define GUI_VERSION  2u
#define GUI_WIDTH    1024u              /* what GRUB sets up for BooleOS */
#define GUI_HEIGHT   768u
#define GUI_BPP      32u
#define GUI_RING     256u               /* input events, like a Deflection queue */

/* helper_state */
#define GUI_HELPER_STARTING 0u
#define GUI_HELPER_READY    1u          /* SDL is up; a window opens on the first fb_take */
#define GUI_HELPER_FAILED   2u          /* SDL could not start: no window will come */
#define GUI_HELPER_DONE     3u          /* it has finished (after quit) */

/* the same 16 bytes as input_event_t (abi.h) */
typedef struct {
    uint16_t type, code;
    int16_t  dx, dy;
    uint32_t device_id;
    uint32_t modifiers;
} gui_event_t;

typedef struct {
    uint32_t magic, version;
    uint32_t width, height;
    volatile uint32_t lock;
    volatile uint32_t owner_pid;        /* BooleOS pid with the screen, 0 = the console */
    volatile uint32_t owner_seq;        /* +1 at every change of owner */
    volatile uint32_t frame_seq;        /* +1 at every fb_blit */
    volatile uint32_t ev_head;          /* written by the helper */
    volatile uint32_t ev_tail;          /* written by guests */
    volatile uint32_t quit;             /* set by balun when the session ends */
    volatile uint32_t helper_state;     /* GUI_HELPER_* */
    volatile uint32_t supervisor_pid;   /* the helper ends if this process is gone */
    char video_driver[16];              /* SDL's video driver, set by the helper when READY */
    char app_name[24];                  /* the session's first program: the window's app id */
    char owner_name[32];                /* the program with the screen: the window's title */
    uint32_t reserved[1];               /* the header is 128 bytes */
    gui_event_t ev[GUI_RING];
    uint32_t pixels[GUI_WIDTH * GUI_HEIGHT];   /* 0x00RRGGBB */
} gui_shared_t;

static inline void gui_lock(gui_shared_t *g) {
    while (__atomic_exchange_n(&g->lock, 1u, __ATOMIC_ACQUIRE)) {
        for (int i = 0; i < 64 && g->lock; i++) __asm__ volatile("pause");
    }
}

static inline void gui_unlock(gui_shared_t *g) {
    __atomic_store_n(&g->lock, 0u, __ATOMIC_RELEASE);
}

#endif
