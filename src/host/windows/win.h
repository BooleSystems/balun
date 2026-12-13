// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/host/windows/win.h - what the files of the Windows host share.
 *
 * Windows has no fork(), and a BooleOS process is still one host process.
 * So every guest process is a new balun.exe, started suspended by another
 * balun process (the supervisor for the first guest, the parent for fork()
 * and exec()), which copies into it, at the same addresses, everything the
 * guest's state is made of before letting it run:
 *
 *   - the guest's own memory (0x00800000 to the stack top), for fork();
 *   - Balun's own globals: the core's and the host's .data and .bss are
 *     renamed .bndata and .bnbss when they are compiled (Makefile), so they
 *     are two sections of their own in balun.exe, apart from the C
 *     runtime's, and are copied whole;
 *   - Balun's heap: malloc and free are wrapped (-Wl,--wrap) into an arena
 *     at a fixed address (fork.c);
 *   - the shared mappings (process table, page table), mapped again at the
 *     same addresses;
 *   - the open files and pipes: every handle Balun makes is inheritable and
 *     the child inherits them all, with the same values.
 *
 * balun.exe is linked at a fixed image base, without ASLR, so every address
 * means the same thing in every process of the session.
 */
#ifndef BALUN_WIN_H
#define BALUN_WIN_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include "../../host.h"
#include "../../core/balun.h"

/* The guest window: reserved in every guest process before it runs, so
   nothing of Windows lands in it. It ends past the stack top (0x02002000),
   on the next 64 KB boundary, as reservations do. */
#define GUEST_WIN_LO   0x00800000u
#define GUEST_WIN_HI   0x02010000u
/* The second guest window, for the mem_reserve() block (BooleOS 0.34),
   reserved the same way. */
#define GUEST_RES_LO   MEM_RESERVE_BASE
#define GUEST_RES_HI   (MEM_RESERVE_BASE + MEM_RESERVE_MAX)
/* Guest code lives below this; balun.exe is linked at 0x20000000, above
   the mem_reserve() window. */
#define GUEST_TRAP_TOP 0x08000000u
/* Windows hands an exception to user mode on the stack that was in use, the
   guest's: about 1.5 KB under its esp. Pages under the 8 KB guest stack are
   committed for that (system.c). */
#define SCRATCH_LEN    0x10000u

/* How a balun.exe starts: as the supervisor (the command run by the user),
   as the first guest, or as the copy fork() made. */
enum { MODE_SUPERVISOR = 0, MODE_SESSION, MODE_FORK };

/* fork.c */
HANDLE win_spawn(int mode, DWORD *pid);       /* a resumed copy, or NULL */
void   win_shared_add(HANDLE h, void *addr, size_t size);
HANDLE win_shared_handle(const void *addr);    /* the mapping behind a host_shared_alloc block */
extern void (*g_win_first)(void *arg);        /* what MODE_SESSION runs */
extern void *g_win_first_arg;
extern HANDLE g_win_job;                       /* supervisor only: every guest is in it */
extern HANDLE g_win_end_event;                 /* set by host_notify_supervisor */

/* cpu.c */
void win_cpu_init(void);                       /* the exception handler, every process */
void win_fork_child(void) __attribute__((noreturn));
void win_split_stack(void);                    /* the guest stack never stays read-only */

#endif
