// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/core/balun.h - the BooleOS side of Balun: shared declarations.
 * Nothing here depends on the host; the host's half is ../host.h. */
#ifndef BALUN_H
#define BALUN_H

#include <stdint.h>
#include <stddef.h>
#include "abi.h"
#include "../host.h"

#define BALUN_VERSION "0.7.0"

/* Exit codes of the balun command itself (not of the guest). */
#define BALUN_EXIT_UNSUPPORTED 125  /* the guest made a call Balun does not implement */
#define BALUN_EXIT_LOAD        126  /* the program could not be loaded */
#define BALUN_EXIT_NOT_FOUND   127  /* the program was not found */
#define BALUN_EXIT_TIMEOUT     124  /* --timeout expired */

/* ── options (main.c) ─────────────────────────────────────────── */
typedef struct {
    const char *disk_dir;    /* host directory standing in for the FAT16 disk (--disk) */
    int  disk_mode;          /* DISK_HOME, DISK_DIR, DISK_TEMP or DISK_NONE */
    const char *ramfs;       /* ramfs: a ramfs.img file or a directory; NULL = none */
    int  verbose;            /* the serial log (and Balun's notes) on stderr */
    int  lenient;            /* an unsupported call returns -1 instead of stopping */
    uint64_t deny;           /* --deny: calls treated as unsupported (bit = number) */
    int  ansi;               /* console escapes: 1 on, 0 off */
    int  echo;               /* echo typed input: 1 on, 0 off (default: on if stdin is a terminal) */
    int  gui;                /* GUI_AUTO, GUI_ON or GUI_OFF (--gui) */
} balun_opts_t;
enum { GUI_AUTO = 0, GUI_ON, GUI_OFF };
/* DISK_HOME, the default: $BALUN_DISK, else the BooleOS folder in the
   user's home (~/BooleOS, %USERPROFILE%\BooleOS), made when missing */
enum { DISK_HOME = 0, DISK_DIR, DISK_TEMP, DISK_NONE };
extern balun_opts_t g_opts;

/* ── ELF (elf.c) ──────────────────────────────────────────────── */
#define ABI_OK        0
#define ABI_OK_OLDER  1
#define ABI_TOO_NEW  -1
#define ABI_TOO_OLD  -2
#define ABI_MISSING  -3
#define ABI_BAD      -4

typedef struct {
    uint32_t vaddr, memsz, filesz, offset;
} seg_t;

typedef struct {
    uint32_t entry;
    int      nseg;
    seg_t    seg[ELF_MAX_PHNUM];
    int      abi;                /* ABI_* */
    uint32_t abi_major, abi_minor;
} elf_info_t;

/* Checks an image the way the BooleOS loader does (elf_load + elf_abi_check).
   0 on success with *info filled, -1 if it is not a loadable program. */
int  elf_parse(const uint8_t *data, uint32_t size, elf_info_t *info);
int  elf_abi(const uint8_t *data, uint32_t size, uint32_t *maj, uint32_t *min);
/* The same, also giving the note's NOS_REQ_* bits (0 without any). */
int  elf_abi_req(const uint8_t *data, uint32_t size, uint32_t *maj, uint32_t *min,
                 uint32_t *requires);

/* ── guest memory (guest.c) ───────────────────────────────────── */
/* 1 if every byte of [addr, addr+len) is mapped guest memory, like the
   kernel's user_ptr_valid(); len 0 is not valid. */
int  guest_ptr_valid(uint32_t addr, uint32_t len);
/* Copies a NUL-terminated guest string, at most max-1 characters, like the
   kernel's copy_user_str(). -1 if a byte is not mapped, -2 if there is no
   NUL within max bytes (buf is then empty). */
int  guest_str(uint32_t addr, char *buf, uint32_t max);

/* ── copy-on-write accounting (pages.c) ───────────────────────── */
void pages_init(void);                       /* in the supervisor, before the first guest */
void pages_set_slot(int slot);               /* this process's process-table slot */
void pages_loaded(uint32_t start, uint32_t end);   /* fresh pages mapped: one frame each */
void pages_unloaded(void);                   /* this process's program is going away */
void pages_drop_slot(int slot);              /* a process is gone: its frames lose a holder */
int  pages_fork(int child_slot);             /* before host_fork(): share every frame */
/* Before the host writes into guest memory for a call (read, getcwd ...):
   checks the range like guest_ptr_valid() and gives this process its own
   copy of any page still shared by fork(). 0 ok, -1 not valid. */
int  pages_prepare_write(uint32_t addr, uint32_t len);
uint32_t pages_refcount(uint32_t addr);      /* pageref(): holders, or -1 */

/* ── processes (proc.c) ───────────────────────────────────────── */
typedef struct {
    int      used;
    host_pid_t host_pid;                /* 0 while it is being started */
    uint32_t pid;                       /* the pid the guest sees */
    char     name[PROCESS_NAME_MAX];
    char     cwd[GETCWD_MAX];           /* for rmdir's "some process's cwd" check */
    uint64_t open_id[FD_PER_PROC][2];   /* disk files open in it (host ids), for unlink */
    uint32_t runs;                      /* calls made, shown by ps */
    int      waiting;                   /* in wait/read: shown as blocked */
    uint32_t pages;                     /* 4 KB pages its program and stack use, for meminfo */
    uint32_t end_how;                   /* NOS_END_*, set just before it ends; 0 = killed */
    int32_t  end_code;
    uint64_t input_ns;                  /* when it last read the keyboard, 0 = never */
} proc_ent_t;

/* a directory renamed during the session: a process whose cwd was inside it
   follows, as on BooleOS, where a cwd is a cluster (fs.c) */
#define RENAME_LOG 8
typedef struct {
    char old_host[GETCWD_MAX], new_host[GETCWD_MAX];
    char old_guest[GETCWD_MAX], new_guest[GETCWD_MAX];
} renamed_t;

#define TYPEAHEAD_MAX 256

typedef struct {
    volatile int lock;
    host_pid_t supervisor;
    uint32_t next_pid;
    int      end_code;                  /* exit code asked for by shutdown / a crash */
    int      ending;
    uint64_t start_ns;                  /* uptime() counts from here */
    int      raw_mode_pid;              /* likewise: -1 = nobody */
    struct { uint32_t pid, how; int32_t code; } exits[EXIT_LOG];
    uint32_t exit_next;
    renamed_t renamed[RENAME_LOG];
    uint32_t nrenamed;                  /* directory renames so far */
    /* keys read while looking for a Ctrl+C (wait_status), still to be read */
    uint8_t  typed[TYPEAHEAD_MAX];
    uint32_t typed_head, typed_tail;
    proc_ent_t p[PROCESS_MAX];
} proc_table_t;
extern proc_table_t *g_ptab;

void      ptab_init(void);
void      ptab_lock(void);
void      ptab_unlock(void);
proc_ent_t *ptab_self(void);
proc_ent_t *ptab_by_pid(uint32_t pid);   /* only a live one */
int       ptab_alive(proc_ent_t *e);
/* Reserves an entry for a new process (fork/exec) before the host fork, so a
   full table fails the call cleanly. Returns the entry, or NULL. */
proc_ent_t *ptab_reserve(const char *name);
void      ptab_release(proc_ent_t *e);
/* Frees an entry (its frames too); called with the lock held. */
void      ptab_clear(proc_ent_t *e);
int       ptab_count(void);
void      ptab_sweep(void);              /* drops dead entries; lock held */
/* How process pid ended: 1 with *how and *code, 0 if unknown. Lock held. */
int       ptab_exit_record(uint32_t pid, uint32_t *how, int32_t *code);
/* Ends the whole session (shutdown, reboot, a crash): every guest is killed
   and balun exits with code. Does not return. */
void      session_end(int code) __attribute__((noreturn));

/* ── per-process guest state (guest.c / sys.c) ────────────────── */
typedef struct {
    char     name[PROCESS_NAME_MAX];
    char     arg[EXEC_ARG_MAX];  /* what SYS_GETARG returns: per process since BooleOS 0.31 */
    int      stdin_redirect;     /* guest fd, or -1 */
    int      stdout_redirect;
} gproc_t;
extern gproc_t g_self;

/* The start stack (BooleOS 0.31, kernel/exec.c): argc, argv and envp built
   into the stack's top page; returns the program's first esp. */
uint32_t start_stack_build(uint8_t page[4096], const char *name, const char *arg);
void     start_stack_place(const uint8_t page[4096]);

/* Loads a program into this (fresh or forked) process and returns its entry
   point; the caller jumps to it. -1 on failure (already reported). */
int  guest_load(const uint8_t *data, uint32_t size, const elf_info_t *info, uint32_t *entry);
/* The first guest: called in the child of the supervisor, does not return. */
void guest_start(const uint8_t *data, uint32_t size, const elf_info_t *info) __attribute__((noreturn));
/* Drops the current program's memory (exec in a forked child). */
void guest_unmap_all(void);
uint32_t guest_mem_reserve(uint32_t bytes);
/* Leaves the guest process with code; the supervisor reaps it. */
void guest_exit(int code) __attribute__((noreturn));

/* ── system calls (sys.c) ─────────────────────────────────────── */
/* core_syscall() (host.h) handles one call */
const char *sys_name(uint32_t num);

/* ── filesystem (fs.c) ────────────────────────────────────────── */
enum { FD_FREE = 0, FD_RAMFS, FD_DISK, FD_PIPE_R, FD_PIPE_W };
typedef struct {
    int      kind;
    host_file_t hf;              /* disk file or pipe end */
    uint32_t pos;
    const uint8_t *data;         /* ramfs file */
    uint32_t size;
    uint64_t id[2];              /* disk file: host identity */
} gfd_t;
extern gfd_t g_fds[FD_PER_PROC];

void fs_init(void);              /* loads the ramfs, finds or makes the disk */
void fs_done(void);              /* deletes a --temp-disk (the supervisor, at the end) */
extern char g_cwd[GETCWD_MAX];   /* guest path, "/" or "/Foo/bar", names as they are listed */
/* Finds a program or file the way vfs_open() does: ramfs first (exact name),
   then the disk relative to the cwd. Reads it whole into a malloc'd buffer.
   0 ok, -NOS_ENOENT not found, -NOS_ENOEXEC empty / too large / unreadable. */
int  fs_read_whole(const char *name, uint8_t **data, uint32_t *size);
int  fs_open(const char *name);              /* guest fd, or -NOS_E* (all fs_ calls) */
int  fs_create(const char *name);
int  fs_close(int gfd);
void fs_close_all(void);
int  fs_read(gfd_t *f, void *buf, uint32_t len);
int  fs_write(gfd_t *f, const void *buf, uint32_t len);
int  fs_write_all(gfd_t *f, const void *buf, uint32_t len);
gfd_t *fs_get(uint32_t gfd);                 /* NULL if not open */
int  fs_alloc(void);                         /* a free table index, or -NOS_EMFILE */
int  fs_readdir(const char *path);
int  fs_mkdir(const char *path);
int  fs_unlink(const char *path, int is_dir);
int  fs_chdir(const char *path);
int  fs_pipe(int fds[2]);
void fs_register_open(void);                 /* refreshes this process's open-file list */
const char *fs_ramfs_name(int i, uint32_t *size);   /* i-th ramfs entry, NULL past the end */
int  fs_boot_image(uint32_t off, void *dst, uint32_t len);  /* bytes copied, or -NOS_E* */
int  fs_has_disk(void);                      /* 1 unless --no-disk */
void fs_sync_cwd(void);                      /* follows directory renames */
int  fs_stat(const char *path, nos_stat_t *st);                 /* 0 or -NOS_E* */
/* entry number index of the directory path ("" = cwd): 1 filled, 0 past the
   last one, or -NOS_E* */
int  fs_dir_read(const char *path, uint32_t index, nos_dirent_t *ent);
int  fs_rename(const char *old_path, const char *new_path);     /* 0 or -NOS_E* */

/* ── console (console.c) ──────────────────────────────────────── */
void con_init(void);
void con_restore(void);
void con_write(const char *buf, uint32_t len);
void con_puts(const char *s);
void con_put_dec(uint32_t v);
void con_put_hex(uint32_t v);
void con_color(unsigned fg, unsigned bg);
void con_gotoxy(unsigned col, unsigned row);
void con_clear(void);
/* fd 0 keyboard read, BooleOS rules: echo (unless raw), backspace, stops
   after '\n'. Returns bytes, 0 when the host input has ended. */
int  con_read_line(char *buf, uint32_t len, int raw);
uint32_t con_read_raw(void);                 /* scancode|ctrl<<8|shift<<9 */
/* One Deflection event from the terminal: 1 with *ev filled, 0 if none came
   within timeout_ms (-1 waits). At the end of the input: eof_ends says
   whether that ends the session the BooleOS way (see console.c); if not,
   returns -1. */
int  con_input_event(input_event_t *ev, int timeout_ms, int eof_ends);
void con_flush_input(void);
int  con_take_ctrl_c(void);                  /* 1 if a Ctrl+C was typed (terminal only) */

/* ── the window (gui.c, the layout in gui.h) ──────────────────── */
/* In the supervisor: start the window helper (--gui). -1 only when --gui on
   was asked for and no window can come. */
int  gui_start(int mode, const char *name);
void gui_stop(void);                         /* the session is over */
int  gui_active(void);                       /* a framebuffer exists */
uint32_t gui_owner(void);                    /* pid with the screen, 0 = the console */
void gui_release_mine(void);                 /* this process ends */
uint32_t gui_fb_info(uint32_t uinfo);
uint32_t gui_fb_take(uint32_t on);
uint32_t gui_fb_blit(uint32_t urect, uint32_t upixels);
int  gui_pop_event(input_event_t *ev);       /* 1 = an event from the window */
void gui_flush_events(void);

/* kernel/exec.c: 1 with *why set when the machine lacks something a
   program's note requires (sys.c) */
int exec_missing(uint32_t requires, const char **why);

/* serial log: stderr, only with -v */
void serial_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
/* Balun's own errors: always on stderr */
void balun_err(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#endif
