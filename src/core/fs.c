// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/core/fs.c - the ramfs and the FAT16 disk, kept on the host.
 *
 * The ramfs is the flat, read-only file system GRUB loads as a module: here
 * it is either a ramfs.img (tools/make_ramfs.py format) or a host directory
 * whose files become ramfs entries. The disk is a host directory with the
 * rules of BooleOS 1.0's long names (docs/filesystem.md): 1 to 255 printable
 * ASCII characters, matched without regard to case and kept as written. A host
 * file whose name a FAT disk could not hold is not there for programs. The
 * 8.3 aliases of long names (BASE~1.EXT) do not exist here. Names are looked
 * up like vfs_open() does it: the ramfs first by exact name, then the disk
 * relative to the current directory.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "balun.h"

#undef PATH_MAX
#undef NAME_MAX
#define PATH_MAX HOST_PATH_LEN
#define NAME_MAX (HOST_NAME_LEN - 1)

gfd_t g_fds[FD_PER_PROC];
char  g_cwd[GETCWD_MAX] = "/";             /* as getcwd() shows it */
static char g_cwd_host[PATH_MAX] = "";     /* the same directory, relative to the disk */
static char g_disk[PATH_MAX];              /* absolute path of the disk, "" = no disk */
static int  g_disk_temp;                   /* g_disk is a --temp-disk: delete it at the end */
static host_pid_t g_disk_owner;            /* the supervisor, the only one that deletes it */

/* ── ramfs ────────────────────────────────────────────────────── */
#define RAMFS_MAX 128
typedef struct { char name[32]; uint8_t *data; uint32_t size; } rentry_t;
static rentry_t g_ram[RAMFS_MAX];
static int g_nram;
static uint8_t *g_img;          /* the ramfs as an image (SYS_BOOT_IMAGE), NULL until needed */
static uint32_t g_img_size;

static int cmp_rentry(const void *a, const void *b) {
    return strcmp(((const rentry_t *)a)->name, ((const rentry_t *)b)->name);
}

static int ramfs_dir_entry(const host_stat_t *de, void *arg) {
    const char *src = arg;
    if (de->is_dir || de->name[0] == '.' || strlen(de->name) >= 32) return 0;
    if (g_nram >= RAMFS_MAX) return 1;
    char p[PATH_MAX];
    snprintf(p, sizeof(p), "%s/%s", src, de->name);
    rentry_t *e = &g_ram[g_nram];
    if (host_read_file(p, &e->data, &e->size, EXEC_MAX_FILE_SIZE) < 0) return 0;
    snprintf(e->name, sizeof(e->name), "%s", de->name);
    g_nram++;
    return 0;
}

static void ramfs_load(const char *src) {
    host_stat_t st;
    if (host_stat(src, &st) < 0) {
        balun_err("--ramfs %s: no such file or directory\n", src);
        exit(BALUN_EXIT_LOAD);
    }
    if (st.is_dir) {
        host_dir_each(src, ramfs_dir_entry, (void *)src);
        qsort(g_ram, (size_t)g_nram, sizeof(g_ram[0]), cmp_rentry);
        return;
    }
    uint8_t *img;
    uint32_t size;
    if (host_read_file(src, &img, &size, 64u << 20) < 0 || size < 4) {
        balun_err("--ramfs %s: cannot read it\n", src);
        exit(BALUN_EXIT_LOAD);
    }
    uint32_t n;
    memcpy(&n, img, 4);
    if ((uint64_t)n * 40 + 4 > size) {
        balun_err("--ramfs %s: not a ramfs image\n", src);
        exit(BALUN_EXIT_LOAD);
    }
    g_img = img;
    g_img_size = size;
    for (uint32_t i = 0; i < n && g_nram < RAMFS_MAX; i++) {
        const uint8_t *ent = img + 4 + i * 40;
        uint32_t off, sz;
        memcpy(&off, ent + 32, 4);
        memcpy(&sz, ent + 36, 4);
        if ((uint64_t)off + sz > size) continue;
        rentry_t *e = &g_ram[g_nram++];
        memcpy(e->name, ent, 31);
        e->name[31] = '\0';
        e->data = img + off;
        e->size = sz;
    }
}

static rentry_t *ramfs_find(const char *name) {
    for (int i = 0; i < g_nram; i++)
        if (strcmp(g_ram[i].name, name) == 0) return &g_ram[i];
    return NULL;
}

const char *fs_ramfs_name(int i, uint32_t *size) {
    if (i < 0 || i >= g_nram) return NULL;
    if (size) *size = g_ram[i].size;
    return g_ram[i].name;
}

/* SYS_BOOT_IMAGE (BooleOS 0.32): the bytes of the ramfs image the system
   booted with. A --ramfs image is given as it is; a --ramfs directory is
   packed the way tools/make_ramfs.py does it (a count, 40-byte entries,
   then the files) the first time a program asks. */
int fs_boot_image(uint32_t off, void *dst, uint32_t len) {
    if (!g_opts.ramfs) return -NOS_ENOENT;
    if (!g_img) {
        uint64_t size = 4 + (uint64_t)g_nram * 40;
        for (int i = 0; i < g_nram; i++) size += g_ram[i].size;
        if (size > 0xFFFFFFFFu || !(g_img = calloc(1, (size_t)size))) return -NOS_ENOMEM;
        uint32_t n = (uint32_t)g_nram, at = 4 + n * 40;
        memcpy(g_img, &n, 4);
        for (uint32_t i = 0; i < n; i++) {
            uint8_t *ent = g_img + 4 + i * 40;
            memcpy(ent, g_ram[i].name, 32);
            memcpy(ent + 32, &at, 4);
            memcpy(ent + 36, &g_ram[i].size, 4);
            memcpy(g_img + at, g_ram[i].data, g_ram[i].size);
            at += g_ram[i].size;
        }
        g_img_size = (uint32_t)size;
    }
    if (off >= g_img_size) return 0;
    if (len > g_img_size - off) len = g_img_size - off;
    if (len > 65536u) len = 65536u;
    memcpy(dst, g_img + off, len);
    return (int)len;
}

int fs_has_disk(void) { return g_disk[0] != '\0'; }

/* The default disk: $BALUN_DISK, else the BooleOS folder in the home
   folder, made the first time with a README.TXT that says what it is.
   Not the home folder itself: programs make and delete files on the disk
   (the selftest does), and only 8.3 names exist there. */
static void home_disk(void) {
    char want[PATH_MAX];
    const char *env = getenv("BALUN_DISK");
    if (env && *env) {
        snprintf(want, sizeof(want), "%s", env);
    } else {
        char home[PATH_MAX];
        if (host_home_dir(home, sizeof(home)) < 0) {
            balun_err("no home folder, so no disk (--disk DIR gives one)\n");
            return;
        }
        snprintf(want, sizeof(want), "%s/BooleOS", home);
    }
    host_stat_t st;
    if (host_stat(want, &st) < 0) {
        if (host_mkdir(want) == 0) {
            char p[PATH_MAX];
            snprintf(p, sizeof(p), "%s/README.TXT", want);
            host_file_t f = host_file_open(p, 1);
            if (f != -1) {
                static const char text[] =
                    "This folder is the BooleOS disk of Balun: what BooleOS programs\r\n"
                    "save goes here. Names are printable ASCII, case does not matter.\r\n"
                    "balun --disk DIR uses another folder, --temp-disk a temporary one.\r\n";
                host_file_write_at(f, text, sizeof(text) - 1, 0);
                host_file_close(f);
            }
        }
    }
    if (host_dir_absolute(want, g_disk, sizeof(g_disk)) < 0) {
        balun_err("%s: not a folder, so no disk (--disk DIR gives one)\n", want);
        g_disk[0] = '\0';
        return;
    }
    balun_err("disk: %s\n", g_disk);
}

void fs_done(void) {
    if (g_disk_temp && host_self() == g_disk_owner) {
        g_disk_temp = 0;
        host_remove_tree(g_disk);
    }
}

void fs_init(void) {
    if (g_opts.ramfs) ramfs_load(g_opts.ramfs);
    switch (g_opts.disk_mode) {
    case DISK_DIR:
        if (host_dir_absolute(g_opts.disk_dir, g_disk, sizeof(g_disk)) < 0) {
            balun_err("--disk %s: not a directory\n", g_opts.disk_dir);
            exit(BALUN_EXIT_LOAD);
        }
        break;
    case DISK_TEMP:
        if (host_temp_dir(g_disk, sizeof(g_disk)) < 0) {
            balun_err("--temp-disk: cannot make a folder for it\n");
            exit(BALUN_EXIT_LOAD);
        }
        g_disk_temp = 1;
        g_disk_owner = host_self();
        atexit(fs_done);
        balun_err("disk: %s (a temporary one, deleted at the end)\n", g_disk);
        break;
    case DISK_HOME:
        home_disk();
        break;
    default:
        break;
    }
    for (int i = 0; i < FD_PER_PROC; i++) g_fds[i].kind = FD_FREE;
}

/* ── FAT names (kernel/fs/fat16.c) ────────────────────────────── */
static int is_dot(const char *n) {
    return n[0] == '.' && (n[1] == '\0' || (n[1] == '.' && n[2] == '\0'));
}

/* a name a FAT disk can hold (long_name_ok) */
static int name_valid(const char *n) {
    size_t i;
    for (i = 0; n[i]; i++) {
        unsigned char c = (unsigned char)n[i];
        if (c < 0x20 || c > 0x7E || strchr("\\/:*?\"<>|", c)) return 0;
    }
    return i >= 1 && i <= FAT_PATH_MAX && n[i - 1] != '.' && n[i - 1] != ' ';
}

static int same_name(const char *a, const char *b) {
    for (; *a && *b; a++, b++) {
        int x = *a, y = *b;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
    }
    return *a == *b;
}

static void host_path(char *out, size_t cap, const char *rel) {
    if (rel[0]) snprintf(out, cap, "%s/%s", g_disk, rel);
    else snprintf(out, cap, "%s", g_disk);
}

/* A directory on the disk: its path relative to the disk and as the guest
   sees it ("/" or "/A/b"). */
typedef struct { char host[PATH_MAX]; char guest[GETCWD_MAX]; } dirref_t;

static void join(char *out, size_t cap, const char *a, const char *b) {
    if (a[0]) snprintf(out, cap, "%s/%s", a, b);
    else snprintf(out, cap, "%s", b);
}

static int guest_join(char out[GETCWD_MAX], const char *dir, const char *name) {
    int n = snprintf(out, GETCWD_MAX, "%s/%s", strcmp(dir, "/") == 0 ? "" : dir, name);
    return n < GETCWD_MAX;
}

typedef struct { const char *want; host_stat_t found; int ok; } lookup_t;

static int lookup_entry(const host_stat_t *de, void *arg) {
    lookup_t *l = arg;
    if (!name_valid(de->name) || !same_name(de->name, l->want)) return 0;
    int exact = strcmp(de->name, l->want) == 0;
    /* two host names differing only in case: the exact one, else the first */
    if (!l->ok || exact || strcmp(de->name, l->found.name) < 0) l->found = *de;
    l->ok = 1;
    return exact;
}

/* Looks name up in dir. 1 found (host name and kind filled), 0 not. */
static int dir_lookup(const dirref_t *dir, const char *name,
                      char hostname[NAME_MAX + 1], int *is_dir, host_stat_t *st_out) {
    char hp[PATH_MAX];
    host_path(hp, sizeof(hp), dir->host);
    lookup_t l = { name, { {0}, 0, 0, {0, 0} }, 0 };
    host_dir_each(hp, lookup_entry, &l);
    if (!l.ok) return 0;
    snprintf(hostname, NAME_MAX + 1, "%s", l.found.name);
    *is_dir = l.found.is_dir;
    if (st_out) *st_out = l.found;
    return 1;
}

/* Steps into a child directory of dir ("." and ".." included). 1 ok, 0 no. */
static int dir_enter(dirref_t *dir, const char *comp) {
    if (is_dot(comp)) {
        if (strcmp(dir->guest, "/") == 0) return 0;   /* the root has no dot entries */
        if (comp[1] == '.') {
            char *s = strrchr(dir->host, '/');
            if (s) *s = '\0'; else dir->host[0] = '\0';
            char *g = strrchr(dir->guest, '/');
            if (g == dir->guest) g[1] = '\0'; else *g = '\0';
        }
        return 1;
    }
    char hn[NAME_MAX + 1];
    int isdir;
    if (!dir_lookup(dir, comp, hn, &isdir, NULL) || !isdir) return 0;
    char nh[PATH_MAX], ng[GETCWD_MAX];
    join(nh, sizeof(nh), dir->host, hn);
    if (!guest_join(ng, dir->guest, hn)) return 0;
    snprintf(dir->host, sizeof(dir->host), "%s", nh);
    snprintf(dir->guest, sizeof(dir->guest), "%s", ng);
    return 1;
}

/* 1 with out changed if out is dir or inside it: dir becomes to */
static int move_prefix(char *out, size_t cap, const char *dir, const char *to) {
    size_t n = strlen(dir);
    if (strncmp(out, dir, n) != 0 || (out[n] != '\0' && out[n] != '/')) return 0;
    char tmp[PATH_MAX];
    snprintf(tmp, sizeof(tmp), "%s%s", to, out + n);
    snprintf(out, cap, "%s", tmp);
    return 1;
}

static uint32_t g_renames_seen;   /* how much of the rename log this cwd has followed */

void fs_sync_cwd(void) {
    if (!g_ptab || g_renames_seen == g_ptab->nrenamed) return;
    ptab_lock();
    if (g_ptab->nrenamed - g_renames_seen > RENAME_LOG)
        g_renames_seen = g_ptab->nrenamed - RENAME_LOG;
    for (; g_renames_seen != g_ptab->nrenamed; g_renames_seen++) {
        const renamed_t *r = &g_ptab->renamed[g_renames_seen % RENAME_LOG];
        if (move_prefix(g_cwd, sizeof(g_cwd), r->old_guest, r->new_guest))
            move_prefix(g_cwd_host, sizeof(g_cwd_host), r->old_host, r->new_host);
    }
    ptab_unlock();
}

static void cwd_ref(dirref_t *d) {
    fs_sync_cwd();
    snprintf(d->host, sizeof(d->host), "%s", g_cwd_host);
    snprintf(d->guest, sizeof(d->guest), "%s", g_cwd);
}

/* resolve_path(): every component but the last must be a directory. Fills
   the parent directory and the last component. 1 ok, 0 not. */
static int resolve_path(const char *path, dirref_t *parent, char last[NAME_MAX + 1]) {
    if (!path) return 0;
    if (*path == '/') {
        parent->host[0] = '\0';
        snprintf(parent->guest, sizeof(parent->guest), "/");
        path++;
    } else {
        cwd_ref(parent);
    }
    while (*path == '/') path++;
    if (!*path) return 0;
    for (;;) {
        size_t n = 0;
        while (*path && *path != '/') {
            if (n >= NAME_MAX) return 0;
            last[n++] = *path++;
        }
        last[n] = '\0';
        while (*path == '/') path++;
        if (!*path) break;
        if (!dir_enter(parent, last)) return 0;
    }
    return 1;
}

/* fat16_resolve_dir(): "", "/" = the root; else the path must name a directory */
static int resolve_dir(const char *path, dirref_t *out) {
    if (!path || !*path || (path[0] == '/' && path[1] == '\0')) {
        out->host[0] = '\0';
        snprintf(out->guest, sizeof(out->guest), "/");
        return 1;
    }
    char last[NAME_MAX + 1];
    if (!resolve_path(path, out, last)) return 0;
    return dir_enter(out, last);
}

/* resolve_dir() with the kernel's error: -ENOTDIR when the last component
   is a file, -ENOENT when something is missing (sys_chdir, sys_readdir). */
static int resolve_dir_err(const char *path, dirref_t *out) {
    if (resolve_dir(path, out)) return 0;
    dirref_t parent;
    char last[NAME_MAX + 1], hn[NAME_MAX + 1];
    int isdir = 0;
    if (resolve_path(path, &parent, last) && !is_dot(last) &&
        dir_lookup(&parent, last, hn, &isdir, NULL) && !isdir)
        return -NOS_ENOTDIR;
    return -NOS_ENOENT;
}

/* ── open files ───────────────────────────────────────────────── */
int fs_alloc(void) {
    for (int i = 0; i < FD_PER_PROC; i++) if (g_fds[i].kind == FD_FREE) return i;
    return -NOS_EMFILE;
}

gfd_t *fs_get(uint32_t gfd) {
    if (gfd < FD_BASE || gfd - FD_BASE >= FD_PER_PROC) return NULL;
    gfd_t *f = &g_fds[gfd - FD_BASE];
    return f->kind == FD_FREE ? NULL : f;
}

void fs_register_open(void) {
    proc_ent_t *me = ptab_self();
    if (!me) return;
    fs_sync_cwd();
    for (int i = 0; i < FD_PER_PROC; i++) {
        me->open_id[i][0] = g_fds[i].kind == FD_DISK ? g_fds[i].id[0] : 0;
        me->open_id[i][1] = g_fds[i].kind == FD_DISK ? g_fds[i].id[1] : 0;
    }
    snprintf(me->cwd, sizeof(me->cwd), "%s", g_cwd);
}

static int disk_find_file(const char *path, char *hp, size_t cap, host_stat_t *st) {
    if (!g_disk[0]) return 0;
    dirref_t parent;
    char n[NAME_MAX + 1];
    if (!resolve_path(path, &parent, n) || is_dot(n)) return 0;
    char hn[NAME_MAX + 1];
    int isdir;
    if (!dir_lookup(&parent, n, hn, &isdir, st) || isdir) return 0;
    char rel[PATH_MAX];
    join(rel, sizeof(rel), parent.host, hn);
    host_path(hp, cap, rel);
    return 1;
}

static int open_existing(const char *name, gfd_t *f) {
    rentry_t *r = ramfs_find(name);
    if (r) {
        memset(f, 0, sizeof(*f));
        f->kind = FD_RAMFS;
        f->hf = -1;
        f->data = r->data;
        f->size = r->size;
        return 0;
    }
    char hp[PATH_MAX];
    host_stat_t st;
    if (!disk_find_file(name, hp, sizeof(hp), &st)) return -NOS_ENOENT;
    host_file_t hf = host_file_open(hp, 0);
    if (hf < 0) return -NOS_EIO;
    memset(f, 0, sizeof(*f));
    f->kind = FD_DISK;
    f->hf = hf;
    f->size = st.size;
    f->id[0] = st.id[0];
    f->id[1] = st.id[1];
    return 0;
}

/* The functions below return what kernel/fs/vfs.c and fat16.c return in
   BooleOS 0.29: 0 or a result, or minus a NOS_E* code (abi.h). */
int fs_open(const char *name) {
    int j = fs_alloc();
    if (j < 0) return j;
    int r = open_existing(name, &g_fds[j]);
    if (r < 0) { g_fds[j].kind = FD_FREE; return r; }
    fs_register_open();
    return FD_BASE + j;
}

int fs_create(const char *name) {
    int j = fs_alloc();
    if (j < 0) return j;
    if (open_existing(name, &g_fds[j]) == 0) { fs_register_open(); return FD_BASE + j; }
    g_fds[j].kind = FD_FREE;
    if (!g_disk[0]) return -NOS_ENODEV;
    dirref_t parent;
    char n[NAME_MAX + 1];
    if (!resolve_path(name, &parent, n)) return -NOS_ENOENT;
    if (is_dot(n)) return -NOS_EISDIR;
    char hn[NAME_MAX + 1];
    int isdir;
    if (dir_lookup(&parent, n, hn, &isdir, NULL)) return -NOS_EISDIR;   /* a directory */
    if (!name_valid(n)) return -NOS_EINVAL;
    char rel[PATH_MAX], hp[PATH_MAX];
    join(rel, sizeof(rel), parent.host, n);
    host_path(hp, sizeof(hp), rel);
    host_file_t hf = host_file_open(hp, 1);
    if (hf < 0) return -NOS_EIO;
    host_file_close(hf);
    return fs_open(name);
}

static void close_slot(gfd_t *f) {
    if (f->kind == FD_DISK || f->kind == FD_PIPE_R || f->kind == FD_PIPE_W)
        host_file_close(f->hf);
    memset(f, 0, sizeof(*f));
    f->kind = FD_FREE;
}

int fs_close(int gfd) {
    gfd_t *f = fs_get((uint32_t)gfd);
    if (!f) return -NOS_EBADF;
    close_slot(f);
    fs_register_open();
    return 0;
}

void fs_close_all(void) {
    for (int i = 0; i < FD_PER_PROC; i++) if (g_fds[i].kind != FD_FREE) close_slot(&g_fds[i]);
    fs_register_open();
}

int fs_read(gfd_t *f, void *buf, uint32_t len) {
    if (f->kind == FD_RAMFS) {
        uint32_t avail = f->size - f->pos;
        if (len > avail) len = avail;
        memcpy(buf, f->data + f->pos, len);
        f->pos += len;
        return (int)len;
    }
    if (f->kind == FD_DISK) {
        int got = host_file_read_at(f->hf, buf, len, f->pos);
        if (got > 0) f->pos += (uint32_t)got;
        return got < 0 ? -NOS_EIO : got;
    }
    if (f->kind == FD_PIPE_R) {
        int got = host_stream_read(f->hf, buf, len);
        return got < 0 ? -NOS_EIO : got;
    }
    return -NOS_EBADF;   /* the write end of a pipe */
}

int fs_write(gfd_t *f, const void *buf, uint32_t len) {
    if (f->kind == FD_DISK) {
        int put = host_file_write_at(f->hf, buf, len, f->pos);
        if (put > 0) f->pos += (uint32_t)put;
        if (f->pos > f->size) f->size = f->pos;   /* SEEK_END sees what was written */
        return put < 0 ? -NOS_EIO : put;
    }
    if (f->kind == FD_PIPE_W) {
        int put = host_stream_write(f->hf, buf, len);   /* -1: no reader left */
        return put < 0 ? -NOS_EPIPE : put;
    }
    if (f->kind == FD_PIPE_R) return -NOS_EBADF;   /* the read end of a pipe */
    return -NOS_EIO;   /* the ramfs is read-only: vfs_write() -1, which sys_write() reports as EIO */
}

int fs_write_all(gfd_t *f, const void *buf, uint32_t len) {
    if (f->kind != FD_DISK) return -NOS_EBADF;
    if (host_file_truncate(f->hf, 0) < 0) return -NOS_EIO;
    f->size = 0;
    if (host_file_write_at(f->hf, buf, len, 0) != (int)len) return -NOS_EIO;
    f->size = len;
    return 0;
}

int fs_pipe(int fds[2]) {
    int rj = fs_alloc();
    if (rj < 0) return rj;
    g_fds[rj].kind = FD_PIPE_R;            /* hold the slot while looking for the next */
    int wj = fs_alloc();
    g_fds[rj].kind = FD_FREE;
    if (wj < 0) return wj;
    host_file_t p[2];
    if (host_pipe(p) < 0) return -NOS_ENOMEM;   /* pipe_create(): every pipe in use */
    memset(&g_fds[rj], 0, sizeof(gfd_t));
    memset(&g_fds[wj], 0, sizeof(gfd_t));
    g_fds[rj].kind = FD_PIPE_R; g_fds[rj].hf = p[0];
    g_fds[wj].kind = FD_PIPE_W; g_fds[wj].hf = p[1];
    fds[0] = FD_BASE + rj;
    fds[1] = FD_BASE + wj;
    return 0;
}

int fs_read_whole(const char *name, uint8_t **data, uint32_t *size) {
    rentry_t *r = ramfs_find(name);
    if (r) {
        if (r->size == 0 || r->size > EXEC_MAX_FILE_SIZE) return -NOS_ENOEXEC;
        uint8_t *copy = malloc(r->size);
        if (!copy) return -NOS_ENOMEM;
        memcpy(copy, r->data, r->size);
        *data = copy;
        *size = r->size;
        return 0;
    }
    char hp[PATH_MAX];
    host_stat_t st;
    if (!disk_find_file(name, hp, sizeof(hp), &st)) return -NOS_ENOENT;
    if (st.size == 0 || st.size > EXEC_MAX_FILE_SIZE) return -NOS_ENOEXEC;
    int rr = host_read_file(hp, data, size, EXEC_MAX_FILE_SIZE);
    return rr == 0 ? 0 : rr == -1 ? -NOS_EIO : -NOS_ENOEXEC;
}

/* ── directories ──────────────────────────────────────────────── */
typedef struct { char name[NAME_MAX + 1]; int is_dir; uint32_t size; } lent_t;

static int cmp_lent(const void *a, const void *b) {
    return strcmp(((const lent_t *)a)->name, ((const lent_t *)b)->name);
}

typedef struct { lent_t *list; int n, cap; } listing_t;

static int list_entry(const host_stat_t *de, void *arg) {
    listing_t *l = arg;
    if (!name_valid(de->name)) return 0;
    if (l->n == l->cap) {
        int cap = l->cap ? l->cap * 2 : 32;
        lent_t *nl = realloc(l->list, (size_t)cap * sizeof(*nl));
        if (!nl) return 1;
        l->list = nl;
        l->cap = cap;
    }
    snprintf(l->list[l->n].name, sizeof(l->list[l->n].name), "%s", de->name);
    l->list[l->n].is_dir = de->is_dir;
    l->list[l->n].size = de->size;
    l->n++;
    return 0;
}

static void puts_padded(const char *s, int width) {
    int n = (int)strlen(s);
    con_puts(s);
    while (n++ < width) con_puts(" ");
}

/* a directory's entries, sorted; the caller frees the list */
static listing_t list_dir(const dirref_t *dir) {
    char hp[PATH_MAX];
    host_path(hp, sizeof(hp), dir->host);
    listing_t l = { NULL, 0, 0 };
    host_dir_each(hp, list_entry, &l);
    if (l.n) qsort(l.list, (size_t)l.n, sizeof(*l.list), cmp_lent);
    return l;
}

int fs_readdir(const char *path) {
    dirref_t dir;
    cwd_ref(&dir);
    if (path && path[0]) {
        if (!g_disk[0]) return -NOS_ENODEV;
        int r = resolve_dir_err(path, &dir);
        if (r < 0) {
            con_puts("ls: no such directory: ");
            con_puts(path);
            con_puts("\n");
            return r;
        }
    }
    int any = 0;
    if (strcmp(dir.guest, "/") == 0 && g_nram > 0) {
        con_puts("ramfs:\n");
        for (int i = 0; i < g_nram; i++) {
            con_puts("  ");
            puts_padded(g_ram[i].name, 20);
            con_put_dec(g_ram[i].size);
            con_puts(" B\n");
        }
        any = 1;
    }
    if (g_disk[0]) {
        con_puts("fat16:\n");
        listing_t l = list_dir(&dir);
        lent_t *list = l.list;
        int n = l.n;
        for (int i = 0; i < n; i++) {
            con_puts("  ");
            puts_padded(list[i].name, 20);
            if (list[i].is_dir) con_puts("<DIR>\n");
            else { con_put_dec(list[i].size); con_puts(" B\n"); }
            any = 1;
        }
        free(list);
    }
    if (!any) con_puts("(no files)\n");
    return 0;
}

int fs_chdir(const char *path) {
    if (!g_disk[0]) return -NOS_ENODEV;
    dirref_t d;
    int r = resolve_dir_err(path, &d);
    if (r < 0) return r;
    snprintf(g_cwd_host, sizeof(g_cwd_host), "%s", d.host);
    snprintf(g_cwd, sizeof(g_cwd), "%s", d.guest);
    fs_register_open();
    return 0;
}

int fs_mkdir(const char *path) {
    if (!g_disk[0]) return -NOS_ENODEV;
    dirref_t parent;
    char n[NAME_MAX + 1];
    if (!resolve_path(path, &parent, n)) return -NOS_ENOENT;
    if (is_dot(n)) return 0;   /* "." and ".." exist and are directories */
    char hn[NAME_MAX + 1];
    int isdir;
    if (dir_lookup(&parent, n, hn, &isdir, NULL)) return isdir ? 0 : -NOS_EEXIST;
    if (!name_valid(n)) return -NOS_EINVAL;
    char rel[PATH_MAX], hp[PATH_MAX], ng[GETCWD_MAX];
    if (!guest_join(ng, parent.guest, n)) return -NOS_ENAMETOOLONG;
    join(rel, sizeof(rel), parent.host, n);
    host_path(hp, sizeof(hp), rel);
    return host_mkdir(hp) < 0 ? -NOS_EIO : 0;
}

/* fat16_entry_busy(): a file open in a live process, or a directory that
   is a live process's cwd, cannot be removed */
static int entry_busy(const host_stat_t *st, const char *guest_dir, int is_dir) {
    int busy = 0;
    ptab_lock();
    for (int i = 0; i < PROCESS_MAX && !busy; i++) {
        proc_ent_t *e = &g_ptab->p[i];
        if (!e->used || !ptab_alive(e)) continue;
        if (is_dir) {
            if (strcmp(e->cwd, guest_dir) == 0) busy = 1;
            continue;
        }
        for (int j = 0; j < FD_PER_PROC; j++)
            if ((e->open_id[j][0] || e->open_id[j][1]) &&
                e->open_id[j][0] == st->id[0] && e->open_id[j][1] == st->id[1])
                busy = 1;
    }
    ptab_unlock();
    return busy;
}

static int count_entry(const host_stat_t *de, void *arg) {
    (void)de;
    (*(int *)arg)++;
    return 1;   /* one is enough */
}

int fs_unlink(const char *path, int is_dir) {
    if (!g_disk[0]) return -NOS_ENODEV;
    dirref_t parent;
    char n[NAME_MAX + 1];
    if (!resolve_path(path, &parent, n)) return -NOS_ENOENT;
    if (is_dot(n)) return is_dir ? -NOS_EBUSY : -NOS_EISDIR;
    char hn[NAME_MAX + 1];
    int isdir;
    host_stat_t st;
    if (!dir_lookup(&parent, n, hn, &isdir, &st)) return -NOS_ENOENT;
    if (isdir != is_dir) return is_dir ? -NOS_ENOTDIR : -NOS_EISDIR;
    char guest[GETCWD_MAX], rel[PATH_MAX], hp[PATH_MAX];
    guest_join(guest, parent.guest, hn);
    if (entry_busy(&st, guest, is_dir)) return -NOS_EBUSY;
    join(rel, sizeof(rel), parent.host, hn);
    host_path(hp, sizeof(hp), rel);
    if (is_dir) {
        int entries = 0;
        host_dir_each(hp, count_entry, &entries);
        if (entries) return -NOS_ENOTEMPTY;
        return host_rmdir(hp) < 0 ? -NOS_EIO : 0;
    }
    return host_unlink(hp) < 0 ? -NOS_EIO : 0;
}

/* SYS_STAT: the boot image first, then the disk, directories included */
int fs_stat(const char *path, nos_stat_t *st) {
    if (!path[0]) return -NOS_ENOENT;
    rentry_t *r = ramfs_find(path);
    if (r) {
        st->type = NOS_FILE_REGULAR;
        st->flags = NOS_FILE_BOOT;
        st->bytes = r->size;
        return 0;
    }
    if (!g_disk[0]) return -NOS_ENOENT;
    char hp[PATH_MAX];
    host_stat_t hs;
    dirref_t dir;
    if (disk_find_file(path, hp, sizeof(hp), &hs)) {
        st->type = NOS_FILE_REGULAR;
        st->bytes = hs.size;
    } else if (resolve_dir(path, &dir)) {
        st->type = NOS_FILE_DIR;
    } else {
        return -NOS_ENOENT;
    }
    return 0;
}

int fs_dir_read(const char *path, uint32_t index, nos_dirent_t *ent) {
    dirref_t dir;
    cwd_ref(&dir);
    if (path[0]) {
        if (!g_disk[0]) {
            if (strcmp(path, "/") != 0) return -NOS_ENOENT;
        } else {
            int r = resolve_dir_err(path, &dir);
            if (r < 0) return r;
        }
    }
    uint32_t boot = strcmp(dir.guest, "/") == 0 ? (uint32_t)g_nram : 0;
    if (index < boot) {
        ent->type = NOS_FILE_REGULAR;
        ent->flags = NOS_FILE_BOOT;
        ent->bytes = g_ram[index].size;
        snprintf(ent->name, sizeof(ent->name), "%s", g_ram[index].name);
        return 1;
    }
    if (!g_disk[0]) return 0;
    listing_t l = list_dir(&dir);
    uint32_t i = index - boot;
    int found = i < (uint32_t)l.n;
    if (found) {
        ent->type = l.list[i].is_dir ? NOS_FILE_DIR : NOS_FILE_REGULAR;
        ent->bytes = l.list[i].is_dir ? 0 : l.list[i].size;
        snprintf(ent->name, sizeof(ent->name), "%s", l.list[i].name);
    }
    free(l.list);
    return found;
}

/* SYS_RENAME (fat16_rename): nothing is ever replaced, except the same
   entry under another case. The checks run in the kernel's order. */
int fs_rename(const char *old_path, const char *new_path) {
    if (!g_disk[0]) return -NOS_ENODEV;
    dirref_t from, to;
    char on[NAME_MAX + 1], nn[NAME_MAX + 1], ohn[NAME_MAX + 1], thn[NAME_MAX + 1];
    int isdir, tdir;
    host_stat_t st;
    if (!resolve_path(old_path, &from, on) || is_dot(on) ||
        !dir_lookup(&from, on, ohn, &isdir, &st)) return -NOS_ENOENT;
    if (!resolve_path(new_path, &to, nn)) return -NOS_ENOENT;
    if (is_dot(nn) || !name_valid(nn)) return -NOS_EINVAL;
    char og[GETCWD_MAX], ng[GETCWD_MAX], orel[PATH_MAX], nrel[PATH_MAX];
    if (!guest_join(og, from.guest, ohn) || !guest_join(ng, to.guest, nn)) return -NOS_ENAMETOOLONG;
    size_t ol = strlen(og);
    if (isdir && strncmp(to.guest, og, ol) == 0 && (to.guest[ol] == '\0' || to.guest[ol] == '/'))
        return -NOS_EINVAL;   /* into itself */
    if (!isdir && entry_busy(&st, og, 0)) return -NOS_EBUSY;
    join(orel, sizeof(orel), from.host, ohn);
    join(nrel, sizeof(nrel), to.host, nn);
    if (dir_lookup(&to, nn, thn, &tdir, NULL)) {
        char trel[PATH_MAX];
        join(trel, sizeof(trel), to.host, thn);
        if (strcmp(trel, orel) != 0) return -NOS_EEXIST;
    }
    if (strcmp(orel, nrel) == 0) return 0;
    char ohp[PATH_MAX], nhp[PATH_MAX];
    host_path(ohp, sizeof(ohp), orel);
    host_path(nhp, sizeof(nhp), nrel);
    if (host_rename(ohp, nhp) < 0) return -NOS_EIO;
    if (isdir) {
        fs_sync_cwd();
        ptab_lock();
        renamed_t *r = &g_ptab->renamed[g_ptab->nrenamed % RENAME_LOG];
        snprintf(r->old_guest, sizeof(r->old_guest), "%s", og);
        snprintf(r->new_guest, sizeof(r->new_guest), "%s", ng);
        snprintf(r->old_host, sizeof(r->old_host), "%s", orel);
        snprintf(r->new_host, sizeof(r->new_host), "%s", nrel);
        g_ptab->nrenamed++;
        for (int i = 0; i < PROCESS_MAX; i++)
            if (g_ptab->p[i].used)
                move_prefix(g_ptab->p[i].cwd, sizeof(g_ptab->p[i].cwd), og, ng);
        ptab_unlock();
        fs_register_open();
    }
    return 0;
}
