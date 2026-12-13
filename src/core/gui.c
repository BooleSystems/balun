// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/core/gui.c - the framebuffer calls, answered with a window.
 *
 * With a window (--gui, see gui.h) Balun is a BooleOS machine with a
 * 1024x768x32 framebuffer, the mode GRUB sets up for BooleOS: SYS_FB_INFO,
 * SYS_FB_TAKE and SYS_FB_BLIT follow kernel/syscall.c and docs/graphics.md,
 * and the window's keys and mouse are a second input device next to the
 * terminal. Without one, Balun is a machine in VGA text mode, as before:
 * fb_info and fb_take fail with -ENODEV.
 *
 * While a program has the screen the window shows its pixels; when the
 * console has it, the window is hidden and the terminal is the screen.
 * What a program writes to the console while it has the screen goes to
 * the serial log only, as on BooleOS.
 */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "balun.h"
#include "gui.h"

#define E(name) NOS_ERR(NOS_##name)

static gui_shared_t *g_gui;     /* NULL: text mode */

_Static_assert(sizeof(gui_event_t) == sizeof(input_event_t), "gui_event_t is input_event_t");
_Static_assert(sizeof(fb_info_t) == 16 && sizeof(fb_rect_t) == 24, "kernel/fb_info.h sizes");
_Static_assert(offsetof(gui_shared_t, ev) == 128, "the shared header is 128 bytes");

int gui_start(int mode, const char *name) {
    if (mode == GUI_OFF) return 0;
    const char *why = NULL;
    gui_shared_t *g = host_gui_open(sizeof(gui_shared_t), mode == GUI_ON, &why);
    if (!g) {
        if (mode == GUI_ON) {
            balun_err("--gui on: no window: %s\n", why ? why : "the window helper did not start");
            return -1;
        }
        serial_log("[GUI] text mode only: %s\n", why ? why : "no window helper");
        return 0;
    }
    g->version = GUI_VERSION;
    g->width = GUI_WIDTH;
    g->height = GUI_HEIGHT;
    g->supervisor_pid = (uint32_t)host_self();
    snprintf(g->app_name, sizeof(g->app_name), "%s", name ? name : "");
    __atomic_store_n(&g->magic, GUI_MAGIC, __ATOMIC_RELEASE);
    /* the helper says whether SDL started, so fb_info never offers a
       screen nobody will show */
    uint32_t st = GUI_HELPER_STARTING;
    for (int i = 0; i < 1000 && st == GUI_HELPER_STARTING; i++) {   /* 10 s at most */
        host_sleep_ms(10);
        st = g->helper_state;
    }
    if (st != GUI_HELPER_READY) {
        why = st == GUI_HELPER_STARTING ? "the window helper did not answer"
                                        : "the window helper could not start SDL";
        g->quit = 1;
        if (mode == GUI_ON) { balun_err("--gui on: no window: %s\n", why); return -1; }
        serial_log("[GUI] text mode only: %s\n", why);
        return 0;
    }
    g_gui = g;
    char driver[sizeof(g->video_driver) + 1];
    memcpy(driver, (const char *)g->video_driver, sizeof(g->video_driver));
    driver[sizeof(g->video_driver)] = '\0';
    serial_log("[GUI] framebuffer %ux%ux%u in a window (%s)\n", GUI_WIDTH, GUI_HEIGHT, GUI_BPP,
               driver[0] ? driver : "?");
    return 0;
}

/* In the supervisor, when the session is over: the helper closes its
   window (and writes its test picture, if asked) before balun exits. */
void gui_stop(void) {
    if (!g_gui) return;
    g_gui->quit = 1;
    for (int i = 0; i < 300; i++) {             /* 3 s at most */
        uint32_t st = g_gui->helper_state;
        if (st == GUI_HELPER_DONE || st == GUI_HELPER_FAILED) break;
        host_sleep_ms(10);
    }
}

int gui_active(void) { return g_gui != NULL; }

static uint32_t my_pid(void) {
    proc_ent_t *me = ptab_self();
    return me ? me->pid : 0;
}

/* An owner that is gone without giving the screen back (killed, or ended
   by the session) loses it, like process_exit() does in the kernel. Called
   with the gui lock held. */
static void drop_dead_owner(void) {
    uint32_t o = g_gui->owner_pid;
    if (o && !ptab_by_pid(o)) {
        g_gui->owner_pid = 0;
        g_gui->owner_seq++;
    }
}

uint32_t gui_owner(void) {
    if (!g_gui) return 0;
    return g_gui->owner_pid;
}

/* This process ends (exit or fault): it gives the screen back if it has it. */
void gui_release_mine(void) {
    if (!g_gui) return;
    uint32_t me = my_pid();
    gui_lock(g_gui);
    if (me && g_gui->owner_pid == me) {
        g_gui->owner_pid = 0;
        g_gui->owner_seq++;
    }
    gui_unlock(g_gui);
}

uint32_t gui_fb_info(uint32_t uinfo) {
    if (!g_gui) return E(ENODEV);
    gui_lock(g_gui);
    drop_dead_owner();
    fb_info_t fi = { GUI_WIDTH, GUI_HEIGHT, GUI_BPP, g_gui->owner_pid };
    gui_unlock(g_gui);
    if (pages_prepare_write(uinfo, sizeof fi) < 0) return E(EFAULT);
    memcpy((void *)(uintptr_t)uinfo, &fi, sizeof fi);
    return 0;
}

uint32_t gui_fb_take(uint32_t on) {
    if (on > 1) return E(EINVAL);
    if (!g_gui) return E(ENODEV);
    uint32_t me = my_pid(), r = 0;
    gui_lock(g_gui);
    drop_dead_owner();
    if (on) {
        if (g_gui->owner_pid && g_gui->owner_pid != me) r = E(EBUSY);
        else if (g_gui->owner_pid != me) {
            snprintf(g_gui->owner_name, sizeof(g_gui->owner_name), "%s", g_self.name);
            g_gui->owner_pid = me;
            g_gui->owner_seq++;
        }
    } else {
        if (g_gui->owner_pid != me) r = E(EPERM);
        else { g_gui->owner_pid = 0; g_gui->owner_seq++; }
    }
    gui_unlock(g_gui);
    return r;
}

/* one row of pixels at (x, y), clipped to the screen */
static void blit_row(int32_t x, int32_t y, const uint32_t *src, uint32_t w) {
    if (y < 0 || y >= (int32_t)GUI_HEIGHT) return;
    int64_t x0 = x, x1 = (int64_t)x + w;
    if (x0 < 0) { src += -x0; x0 = 0; }
    if (x1 > GUI_WIDTH) x1 = GUI_WIDTH;
    if (x1 <= x0) return;
    memcpy(&g_gui->pixels[(uint32_t)y * GUI_WIDTH + (uint32_t)x0], src, (size_t)(x1 - x0) * 4);
}

uint32_t gui_fb_blit(uint32_t urect, uint32_t upixels) {
    if (!g_gui || g_gui->owner_pid != my_pid() || !my_pid()) return E(EPERM);
    fb_rect_t r;
    if (!guest_ptr_valid(urect, sizeof r)) return E(EFAULT);
    memcpy(&r, (const void *)(uintptr_t)urect, sizeof r);
    if (r.reserved != 0) return E(EINVAL);
    if (r.w == 0 || r.h == 0) return 0;
    if (r.w > FB_BLIT_MAX_W || r.h > FB_BLIT_MAX_H || r.pitch > FB_BLIT_MAX_W
        || (r.pitch != 0 && r.pitch < r.w))
        return E(EINVAL);
    if (r.pitch == 0) {                          /* one row, repeated: a fill */
        if (!guest_ptr_valid(upixels, r.w * 4)) return E(EFAULT);
        for (uint32_t row = 0; row < r.h; row++)
            blit_row(r.x, r.y + (int32_t)row, (const uint32_t *)(uintptr_t)upixels, r.w);
    } else {
        for (uint32_t row = 0; row < r.h; row++) {
            uint32_t src = upixels + row * r.pitch * 4;
            if (src < upixels) return E(EFAULT);   /* wrapped */
            if (!guest_ptr_valid(src, r.w * 4)) return E(EFAULT);
            blit_row(r.x, r.y + (int32_t)row, (const uint32_t *)(uintptr_t)src, r.w);
        }
    }
    __atomic_add_fetch(&g_gui->frame_seq, 1u, __ATOMIC_RELEASE);
    return 0;
}

/* The next event from the window: 1 with *ev filled, 0 if there is none.
   Only the screen's owner gets them, the way only Raster's focus group
   gets input while it is open (docs/input.md). */
int gui_pop_event(input_event_t *ev) {
    if (!g_gui || !g_gui->owner_pid || g_gui->owner_pid != my_pid()) return 0;
    int got = 0;
    gui_lock(g_gui);
    if (g_gui->ev_tail != g_gui->ev_head) {
        const gui_event_t *e = &g_gui->ev[g_gui->ev_tail % GUI_RING];
        memcpy(ev, e, sizeof(*ev));
        g_gui->ev_tail++;
        got = 1;
    }
    gui_unlock(g_gui);
    return got;
}

void gui_flush_events(void) {
    if (!g_gui) return;
    gui_lock(g_gui);
    g_gui->ev_tail = g_gui->ev_head;
    gui_unlock(g_gui);
}
