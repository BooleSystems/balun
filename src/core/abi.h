// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/core/abi.h - the BooleOS user ABI as Balun sees it.
 *
 * Copied by hand from the BooleOS tree (kernel/syscall.h, kernel/abi_note.h,
 * kernel/input_event.h, kernel/nos_errno.h, kernel/clock_ping.h,
 * kernel/exec.c, kernel/elf.h, kernel/syscall.c, kernel/disk_api.h,
 * kernel/wait_status.h, kernel/file_info.h, kernel/spawn.h, kernel/sysinfo.h)
 * at BooleOS 1.0.0-rc.1 (ABI 1.0, the frozen one).
 * tools/check-abi.sh compares the syscall numbers, the error codes and the
 * ABI version with a BooleOS checkout, and CI runs it, so a renumbered or
 * new call shows up as a failed check instead of a silent difference.
 */
#ifndef BALUN_ABI_H
#define BALUN_ABI_H

#include <stdint.h>

/* The BooleOS syscall ABI this Balun implements (kernel/abi_note.h). */
#define BALUN_ABI_MAJOR 1
#define BALUN_ABI_MINOR 0
/* The oldest ABI a program may be built for (kernel/abi_note.h): the freeze
   refuses every program from before 1.0, and one without the note. */
#define BALUN_ABI_OLDEST_MAJOR 1
#define BALUN_ABI_OLDEST_MINOR 0

/* System call numbers (kernel/syscall.h). MinGW's stdio.h has a SYS_OPEN
   of its own; BooleOS's wins here. */
#undef SYS_OPEN
#define SYS_WRITE          1
#define SYS_EXIT           2
#define SYS_YIELD          3
#define SYS_GETPID         4
#define SYS_READ           5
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
#define SYS_USB_LIST      38
#define SYS_INPUT_EVENT   39
#define SYS_FB_INFO       40
#define SYS_FB_TAKE       41
#define SYS_FB_BLIT       42
#define SYS_CLOCK         43
#define SYS_ICMP_ECHO     44
#define SYS_SEEK          45
#define SYS_DISK_INFO     46
#define SYS_DISK_IO       47
#define SYS_DISK_FORMAT   48
#define SYS_BOOT_IMAGE    49
#define SYS_MEM_RESERVE   50
#define SYS_SLEEP         51
#define SYS_WAIT_STATUS   52
#define SYS_STAT          53
#define SYS_DIR_READ      54
#define SYS_SPAWN         55
#define SYS_SYSINFO       56
#define SYS_RENAME        57
#define SYS_COUNT         58   /* one past the highest number */

/* Error codes (kernel/nos_errno.h, ABI 1.0). A call that fails returns
   minus one of these; the numbers are Linux's for the same meaning. */
#define NOS_EPERM          1
#define NOS_ENOENT         2
#define NOS_ESRCH          3
#define NOS_EIO            5
#define NOS_E2BIG          7
#define NOS_ENOEXEC        8
#define NOS_EBADF          9
#define NOS_EAGAIN        11
#define NOS_ENOMEM        12
#define NOS_EFAULT        14
#define NOS_EBUSY         16
#define NOS_EEXIST        17
#define NOS_ENODEV        19
#define NOS_ENOTDIR       20
#define NOS_EISDIR        21
#define NOS_EINVAL        22
#define NOS_EMFILE        24
#define NOS_ENOSPC        28
#define NOS_ESPIPE        29
#define NOS_EPIPE         32
#define NOS_ERANGE        34
#define NOS_ENAMETOOLONG  36
#define NOS_ENOSYS        38
#define NOS_ENOTEMPTY     39
#define NOS_ETIMEDOUT    110
#define NOS_EHOSTUNREACH 113

/* The 32-bit value a call returns for error e. */
#define NOS_ERR(e)   ((uint32_t)-(int32_t)(e))

/* SYS_CLOCK and SYS_ICMP_ECHO (kernel/clock_ping.h). */
#define NOS_CLOCK_MONOTONIC 0
#define NOS_CLOCK_REALTIME  1

/* SYS_SEEK (kernel/file_seek.h). */
#define NOS_SEEK_SET 0
#define NOS_SEEK_CUR 1
#define NOS_SEEK_END 2

typedef struct {
    uint32_t size;        /* sizeof(nos_echo_t) */
    uint32_t ip;
    uint32_t seq;         /* 0..65535 */
    uint32_t timeout_ms;
    uint64_t rtt_ns;      /* out */
} nos_echo_t;
_Static_assert(sizeof(nos_echo_t) == 24, "nos_echo_t is 24 bytes in the ABI");

/* SYS_WAIT_STATUS (kernel/wait_status.h). */
#define NOS_END_EXIT    1
#define NOS_END_KILLED  2
#define NOS_END_FAULT   3
#define NOS_WAIT_NOHANG 1u
#define NOS_WAIT_CTRL_C 2u
typedef struct {
    uint32_t size;
    uint32_t pid;
    uint32_t how;            /* NOS_END_* */
    int32_t  code;
} nos_wait_status_t;
_Static_assert(sizeof(nos_wait_status_t) == 16, "nos_wait_status_t is 16 bytes in the ABI");

/* SYS_STAT and SYS_DIR_READ (kernel/file_info.h). */
#define NOS_FILE_REGULAR 1
#define NOS_FILE_DIR     2
#define NOS_FILE_BOOT    1u
#define NOS_NAME_MAX     255
typedef struct {
    uint32_t size;
    uint32_t type;           /* NOS_FILE_REGULAR or NOS_FILE_DIR */
    uint32_t flags;          /* NOS_FILE_BOOT or 0 */
    uint32_t reserved;
    uint64_t bytes;
} nos_stat_t;
_Static_assert(sizeof(nos_stat_t) == 24, "nos_stat_t is 24 bytes in the ABI");
typedef struct {
    uint32_t size;
    uint32_t type;
    uint32_t flags;
    uint32_t reserved;
    uint64_t bytes;
    char     name[NOS_NAME_MAX + 1];
} nos_dirent_t;
_Static_assert(sizeof(nos_dirent_t) == 280, "nos_dirent_t is 280 bytes in the ABI");

/* SYS_SPAWN (kernel/spawn.h). */
typedef struct {
    uint32_t size;
    uint32_t flags;          /* must be 0 */
    uint64_t name;
    uint64_t arg;            /* 0 for none */
    int32_t  stdin_fd;       /* -1: the keyboard */
    int32_t  stdout_fd;      /* -1: the screen */
    int32_t  stderr_fd;      /* -1, or the same as stdout_fd */
    uint32_t reserved;       /* must be 0 */
} nos_spawn_t;
_Static_assert(sizeof(nos_spawn_t) == 40, "nos_spawn_t is 40 bytes in the ABI");

/* SYS_SYSINFO (kernel/sysinfo.h). */
typedef struct {
    uint32_t size;
    uint32_t procs;
    uint32_t procs_max;
    uint32_t page_size;
    uint64_t mem_total;
    uint64_t mem_free;
    uint64_t kheap_free;
} nos_sysinfo_t;
_Static_assert(sizeof(nos_sysinfo_t) == 40, "nos_sysinfo_t is 40 bytes in the ABI");

/* The installer's disk calls (kernel/disk_api.h, ABI 0.32). */
#define NOS_DISK_PRESENT  0x1u
#define NOS_DISK_MOUNTED  0x2u
#define NOS_DISK_READ     0u
#define NOS_DISK_WRITE    1u
#define NOS_DISK_IO_MAX   64u

typedef struct {
    uint32_t size;
    uint32_t flags;          /* NOS_DISK_* */
    uint64_t sectors;
    uint64_t volume_start;
    uint32_t fat_type;       /* 16 or 32 while mounted, else 0 */
    char     backend[8];     /* "ATA", "AHCI" or "none" */
    uint32_t reserved;
} nos_disk_info_t;
_Static_assert(sizeof(nos_disk_info_t) == 40, "nos_disk_info_t is 40 bytes in the ABI");

typedef struct {
    uint32_t size;
    uint32_t op;             /* NOS_DISK_READ or NOS_DISK_WRITE */
    uint64_t lba;
    uint64_t buf;
    uint32_t count;          /* 1..NOS_DISK_IO_MAX */
    uint32_t reserved;
} nos_disk_io_t;
_Static_assert(sizeof(nos_disk_io_t) == 32, "nos_disk_io_t is 32 bytes in the ABI");

typedef struct {
    uint32_t size;
    uint32_t flags;          /* must be 0 */
    uint64_t start;
    uint64_t sectors;
    char     label[12];
    uint32_t reserved;
} nos_disk_format_t;
_Static_assert(sizeof(nos_disk_format_t) == 40, "nos_disk_format_t is 40 bytes in the ABI");

/* Address space (kernel/elf.h, kernel/exec.c). Programs are linked at
   0x01000000 (user/link.ld); every PT_LOAD segment must lie in
   [ELF_USER_MIN, ELF_USER_LIMIT), and the 8 KB user stack sits right at
   ELF_USER_LIMIT. */
#define ELF_USER_MIN      0x00800000u
#define ELF_USER_LIMIT    0x02000000u
#define USER_STACK_VIRT   0x02000000u
#define USER_STACK_SIZE   0x2000u
#define EXEC_MAX_FILE_SIZE 0x01000000u
/* mem_reserve() (kernel/mem_reserve.h, kernel/syscall.c, ABI 0.34): one
   block of zeroed memory per program, at a fixed address far above the
   program and its stack. */
#define MEM_RESERVE_BASE  0x10000000u
#define MEM_RESERVE_MAX   (64u * 1024u * 1024u)
#define ELF_MAX_PHNUM     64

/* Kernel limits that programs can see (kernel/process.h, kernel/syscall.c). */
#define PROCESS_MAX       16
#define PROCESS_NAME_MAX  24
#define FD_PER_PROC       8
#define FD_BASE           3
#define FAT_PATH_MAX      255   /* bytes of a path or a name (kernel/fs/fat16.h) */
#define USER_STR_MAX      256   /* a user string: 255 bytes and the NUL, else -ENAMETOOLONG */
#define EXEC_ARG_MAX      256   /* the exec() argument and its NUL */
#define GETCWD_MAX        256
#define EXIT_LOG          64    /* how the last 64 processes ended, for wait_status() */
#define APP_ARCH_FILE     "I686.BAPP"   /* what NAME.APP runs (arch_cpu.h) */
#define WRITE_FILE_MAX    (64u * 1024u)

/* ABI note (kernel/abi_note.h). */
#define NT_BOOLEOS_ABI    1   /* 0.28 to 0.34: two 32-bit numbers */
#define NT_BOOLEOS_APP    2   /* 1.0 on: key/value entries */
#define BOOLEOS_NOTE_NAME "BooleOS"
#define NOS_NOTE_ABI      1
#define NOS_NOTE_NAME     2
#define NOS_NOTE_VERSION  3
#define NOS_NOTE_REQUIRES 4
#define NOS_REQ_SCREEN    (1u << 0)
#define NOS_REQ_SSE2      (1u << 1)
#define NOS_REQ_KNOWN     (NOS_REQ_SCREEN | NOS_REQ_SSE2)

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
#define INPUT_EV_MOVE        3
#define INPUT_EV_BUTTON_DOWN 4
#define INPUT_EV_BUTTON_UP   5
#define INPUT_EV_BLOCK       1u
#define INPUT_EV_FLUSH       2u
#define INPUT_MOD_SHIFT      0x01u
#define INPUT_MOD_CTRL       0x02u
#define INPUT_MOD_ALT        0x04u
#define INPUT_MOD_META       0x08u
#define BTN_LEFT             1
#define BTN_RIGHT            2
#define BTN_MIDDLE           3

enum {
    KEY_NONE = 0,
    KEY_A = 1,
    KEY_0 = 27,
    KEY_ENTER = 37, KEY_ESC, KEY_BACKSPACE, KEY_TAB, KEY_SPACE,
    KEY_MINUS = 42, KEY_EQUAL, KEY_LEFTBRACKET, KEY_RIGHTBRACKET, KEY_BACKSLASH,
    KEY_SEMICOLON, KEY_APOSTROPHE, KEY_GRAVE, KEY_COMMA, KEY_DOT, KEY_SLASH,
    KEY_INSERT = 66, KEY_HOME, KEY_PAGEUP, KEY_DELETE, KEY_END, KEY_PAGEDOWN,
    KEY_RIGHT = 72, KEY_LEFT, KEY_DOWN, KEY_UP,
    KEY_LEFTSHIFT = 76, KEY_RIGHTSHIFT, KEY_LEFTCTRL, KEY_RIGHTCTRL,
    KEY_LEFTALT, KEY_RIGHTALT, KEY_LEFTMETA, KEY_RIGHTMETA,
    KEY_KPASTERISK = 84,
    KEY_COUNT = 85
};

/* The framebuffer (kernel/fb_info.h). */
typedef struct {
    uint32_t width, height;
    uint32_t bpp;
    uint32_t owner_pid;      /* pid that has the screen, 0 = the console */
} fb_info_t;

typedef struct {
    int32_t  x, y;
    uint32_t w, h;
    uint32_t pitch;          /* in pixels, 0 = every row is the first row */
    uint32_t reserved;       /* must be 0 */
} fb_rect_t;

#define FB_BLIT_MAX_W 4096
#define FB_BLIT_MAX_H 4096

#endif
