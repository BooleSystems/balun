// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/core/abi.h - the BooleOS user ABI as Balun sees it.
 *
 * Copied by hand from the BooleOS tree (kernel/syscall.h, kernel/abi_note.h,
 * kernel/input_event.h, kernel/exec.c, kernel/elf.h, kernel/syscall.c) at
 * BooleOS 0.28.0-nightly. tools/check-abi.sh compares the syscall numbers
 * with a BooleOS checkout, and CI runs it, so a renumbered or new call shows
 * up as a failed check instead of a silent difference.
 */
#ifndef BALUN_ABI_H
#define BALUN_ABI_H

#include <stdint.h>

/* The BooleOS syscall ABI this Balun implements (kernel/abi_note.h). */
#define BALUN_ABI_MAJOR 0
#define BALUN_ABI_MINOR 28

/* System call numbers (kernel/syscall.h). */
#define SYS_WRITE          1
#define SYS_EXIT           2
#define SYS_YIELD          3
#define SYS_GETPID         4
#define SYS_READ           5
#define SYS_UPTIME         6
#define SYS_MEMINFO        7
#define SYS_PS             8
#define SYS_KILL           9
#define SYS_EXEC          10
#define SYS_OPEN          11
#define SYS_CLOSE         12
#define SYS_READ_RAW      13
#define SYS_GOTOXY        14
#define SYS_CLEAR         15
#define SYS_GETARG        16
#define SYS_KBD_FLUSH     17
#define SYS_SETCOLOR      18
#define SYS_SET_RAW_MODE  19
#define SYS_WAIT          20
#define SYS_READDIR       21
#define SYS_WRITE_FILE    22
#define SYS_CREATE        23
#define SYS_PCI_LIST      24
#define SYS_FORK          25
#define SYS_CHDIR         26
#define SYS_MKDIR         27
#define SYS_PIPE          28
#define SYS_EXEC_PIPE     29
#define SYS_GETCWD        30
#define SYS_REBOOT        31
#define SYS_SHUTDOWN      32
#define SYS_PCI_FIND      33
#define SYS_PAGEREF       34
#define SYS_UNLINK        35
#define SYS_RMDIR         36
#define SYS_PING          37
#define SYS_USB_LIST      38
#define SYS_INPUT_EVENT   39
#define SYS_FB_INFO       40
#define SYS_FB_TAKE       41
#define SYS_FB_BLIT       42
#define SYS_COUNT         43   /* one past the highest number */

/* Address space (kernel/elf.h, kernel/exec.c). Programs are linked at
   0x01000000 (user/link.ld); every PT_LOAD segment must lie in
   [ELF_USER_MIN, ELF_USER_LIMIT), and the 8 KB user stack sits right at
   ELF_USER_LIMIT. */
#define ELF_USER_MIN      0x00800000u
#define ELF_USER_LIMIT    0x02000000u
#define USER_STACK_VIRT   0x02000000u
#define USER_STACK_SIZE   0x2000u
#define EXEC_MAX_FILE_SIZE 0x01000000u
#define ELF_MAX_PHNUM     64

/* Kernel limits that programs can see (kernel/process.h, kernel/syscall.c). */
#define PROCESS_MAX       16
#define PROCESS_NAME_MAX  24
#define FD_PER_PROC       8
#define FD_BASE           3
#define USER_STR_MAX      64    /* copy_user_str(): 63 characters and the NUL */
#define EXEC_ARG_MAX      64
#define GETCWD_MAX        128
#define WRITE_FILE_MAX    (64u * 1024u)

/* ABI note (kernel/abi_note.h). */
#define NT_BOOLEOS_ABI    1
#define BOOLEOS_NOTE_NAME "BooleOS"

/* Deflection input event (kernel/input_event.h). */
typedef struct {
    uint16_t type;
    uint16_t code;
    int16_t  dx;
    int16_t  dy;
    uint32_t device_id;
    uint32_t modifiers;
} input_event_t;

#define INPUT_EV_KEY_DOWN    1
#define INPUT_EV_KEY_UP      2
#define INPUT_EV_BLOCK       1u
#define INPUT_EV_FLUSH       2u
#define INPUT_MOD_SHIFT      0x01u
#define INPUT_MOD_CTRL       0x02u

enum {
    KEY_NONE = 0,
    KEY_A = 1,
    KEY_0 = 27,
    KEY_ENTER = 37, KEY_ESC, KEY_BACKSPACE, KEY_TAB, KEY_SPACE,
    KEY_MINUS = 42, KEY_EQUAL, KEY_LEFTBRACKET, KEY_RIGHTBRACKET, KEY_BACKSLASH,
    KEY_SEMICOLON, KEY_APOSTROPHE, KEY_GRAVE, KEY_COMMA, KEY_DOT, KEY_SLASH,
    KEY_INSERT = 66, KEY_HOME, KEY_PAGEUP, KEY_DELETE, KEY_END, KEY_PAGEDOWN,
    KEY_RIGHT = 72, KEY_LEFT, KEY_DOWN, KEY_UP
};

#endif
