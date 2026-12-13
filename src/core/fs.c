// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/core/fs.c - the ramfs and the FAT16 disk, kept on the host.
 *
 * The ramfs is the flat, read-only file system GRUB loads as a module: here
 * it is either a ramfs.img (tools/make_ramfs.py format) or a host directory
 * whose files become ramfs entries. The disk is a host directory: names are
 * matched the way FAT16 matches them (8.3, case-insensitive), and new files
 * and directories get upper-case 8.3 names, like on the real disk. Names are
 * looked up like vfs_open() does it: the ramfs first by exact name, then the
 * disk relative to the current directory.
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
                    "save goes here. They only see names like NAME.EXT (8.3).\r\n"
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

/* ── FAT16 names (kernel/fs/fat16.c) ──────────────────────────── */
static uint8_t up(uint8_t c) { return (c >= 'a' && c <= 'z') ? (uint8_t)(c - 32) : c; }

static void to_8_3(const char *name, uint8_t out[11]) {
    for (int i = 0; i < 11; i++) out[i] = ' ';
    if (name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'))) {
        out[0] = '.';
        if (name[1] == '.') out[1] = '.';
        return;
    }
    int i = 0;
    while (*name && *name != '.' && i < 8) out[i++] = up((uint8_t)*name++);
    while (*name && *name != '.') name++;
    if (*name == '.') {
        name++;
        int k = 8;
        while (*name && k < 11) out[k++] = up((uint8_t)*name++);
    }
}

/* "NAME.EXT", like the kernel's name83-to-string */
static void name83_str(const uint8_t n[11], char out[13]) {
    int p = 0;
    for (int i = 0; i < 8 && n[i] != ' '; i++) out[p++] = (char)n[i];
    if (n[8] != ' ') {
        out[p++] = '.';
        for (int i = 8; i < 11 && n[i] != ' '; i++) out[p++] = (char)n[i];
    }
    out[p] = '\0';
}

static int is_dot(const uint8_t n[11]) {
    return n[0] == '.' && (n[1] == ' ' || (n[1] == '.' && n[2] == ' '));
}

static void host_path(char *out, size_t cap, const char *rel) {
    if (rel[0]) snprintf(out, cap, "%s/%s", g_disk, rel);
    else snprintf(out, cap, "%s", g_disk);
}

/* A directory on the disk: its path relative to the disk and as the guest
   sees it ("/" or "/A/B"). */
typedef struct { char host[PATH_MAX]; char guest[GETCWD_MAX]; } dirref_t;

static void join(char *out, size_t cap, const char *a, const char *b) {
    if (a[0]) snprintf(out, cap, "%s/%s", a, b);
    else snprintf(out, cap, "%s", b);
}

static void guest_join(char *out, size_t cap, const char *dir, const char *name) {
    if (strcmp(dir, "/") == 0) snprintf(out, cap, "/%s", name);
    else snprintf(out, cap, "%s/%s", dir, name);
}

typedef struct { const uint8_t *want; host_stat_t found; int ok; } lookup_t;

static int lookup_entry(const host_stat_t *de, void *arg) {
    lookup_t *l = arg;
    uint8_t n[11];
    to_8_3(de->name, n);
    if (memcmp(n, l->want, 11) != 0) return 0;
    l->found = *de;
    l->ok = 1;
    return 1;
}

/* Looks name83 up in dir. 1 found (host name and kind filled), 0 not. */
static int dir_lookup(const dirref_t *dir, const uint8_t name83[11],
                      char hostname[NAME_MAX + 1], int *is_dir, host_stat_t *st_out) {
    char hp[PATH_MAX];
    host_path(hp, sizeof(hp), dir->host);
    lookup_t l = { name83, { {0}, 0, 0, {0, 0} }, 0 };
    host_dir_each(hp, lookup_entry, &l);
    if (!l.ok) return 0;
    snprintf(hostname, NAME_MAX + 1, "%s", l.found.name);
    *is_dir = l.found.is_dir;
    if (st_out) *st_out = l.found;
    return 1;
}

/* Steps into a child directory of dir ("." and ".." included). 1 ok, 0 no. */
static int dir_enter(dirref_t *dir, const char *comp) {
    uint8_t n[11];
    to_8_3(comp, n);
    if (is_dot(n)) {
        if (strcmp(dir->guest, "/") == 0) return 0;   /* the root has no dot entries */
        if (n[1] == '.') {
            char *s = strrchr(dir->host, '/');
            if (s) *s = '\0'; else dir->host[0] = '\0';
            char *g = strrchr(dir->guest, '/');
            if (g == dir->guest) g[1] = '\0'; else *g = '\0';
        }
        return 1;
    }
    char hn[NAME_MAX + 1];
    int isdir;
    if (!dir_lookup(dir, n, hn, &isdir, NULL) || !isdir) return 0;
    char nh[PATH_MAX], ng[GETCWD_MAX], disp[13];
    join(nh, sizeof(nh), dir->host, hn);
    name83_str(n, disp);
    guest_join(ng, sizeof(ng), dir->guest, disp);
    snprintf(dir->host, sizeof(dir->host), "%s", nh);
    snprintf(dir->guest, sizeof(dir->guest), "%s", ng);
    return 1;
}

static void cwd_ref(dirref_t *d) {
    snprintf(d->host, sizeof(d->host), "%s", g_cwd_host);
    snprintf(d->guest, sizeof(d->guest), "%s", g_cwd);
}

/* resolve_path(): every component but the last must be a directory. Fills
   the parent directory and the last component's 8.3 name. 1 ok, 0 not. */
static int resolve_path(const char *path, dirref_t *parent, uint8_t name83[11]) {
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
    char comp[64];
    for (;;) {
        size_t n = 0;
        while (*path && *path != '/') {
            if (n < sizeof(comp) - 1) comp[n++] = *path;
            path++;
        }
        comp[n] = '\0';
        while (*path == '/') path++;
        if (!*path) break;
        if (!dir_enter(parent, comp)) return 0;
    }
    to_8_3(comp, name83);
    return 1;
}

/* fat16_resolve_dir(): "", "/" = the root; else the path must name a directory */
static int resolve_dir(const char *path, dirref_t *out) {
    if (!path || !*path || (path[0] == '/' && path[1] == '\0')) {
        out->host[0] = '\0';
        snprintf(out->guest, sizeof(out->guest), "/");
        return 1;
    }
    uint8_t n[11];
    if (!resolve_path(path, out, n)) return 0;
    char comp[13];
    name83_str(n, comp);
    if (is_dot(n)) snprintf(comp, sizeof(comp), "%s", n[1] == '.' ? ".." : ".");
    return dir_enter(out, comp);
}

/* resolve_dir() with the kernel's error: -ENOTDIR when the last component
   is a file, -ENOENT when something is missing (sys_chdir, sys_readdir). */
static int resolve_dir_err(const char *path, dirref_t *out) {
    if (resolve_dir(path, out)) return 0;
    dirref_t parent;
    uint8_t n[11];
    char hn[NAME_MAX + 1];
    int isdir = 0;
    if (resolve_path(path, &parent, n) && !is_dot(n) && dir_lookup(&parent, n, hn, &isdir, NULL) && !isdir)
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
    for (int i = 0; i < FD_PER_PROC; i++) {
        me->open_id[i][0] = g_fds[i].kind == FD_DISK ? g_fds[i].id[0] : 0;
        me->open_id[i][1] = g_fds[i].kind == FD_DISK ? g_fds[i].id[1] : 0;
    }
    snprintf(me->cwd, sizeof(me->cwd), "%s", g_cwd);
}

static int disk_find_file(const char *path, char *hp, size_t cap, host_stat_t *st) {
    if (!g_disk[0]) return 0;
    dirref_t parent;
    uint8_t n[11];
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
    uint8_t n[11];
    if (!resolve_path(name, &parent, n)) return -NOS_ENOENT;
    if (is_dot(n)) return -NOS_EISDIR;
    char hn[NAME_MAX + 1];
    int isdir;
    if (dir_lookup(&parent, n, hn, &isdir, NULL)) return -NOS_EISDIR;   /* a directory */
    char disp[13], rel[PATH_MAX], hp[PATH_MAX];
    name83_str(n, disp);
    join(rel, sizeof(rel), parent.host, disp);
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
        return put < 0 ? -NOS_EIO : put;
    }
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
typedef struct { char name[13]; int is_dir; uint32_t size; } lent_t;

static int cmp_lent(const void *a, const void *b) {
    return strcmp(((const lent_t *)a)->name, ((const lent_t *)b)->name);
}

typedef struct { lent_t *list; int n, cap; } listing_t;

static int list_entry(const host_stat_t *de, void *arg) {
    listing_t *l = arg;
    if (l->n == l->cap) {
        int cap = l->cap ? l->cap * 2 : 32;
        lent_t *nl = realloc(l->list, (size_t)cap * sizeof(*nl));
        if (!nl) return 1;
        l->list = nl;
        l->cap = cap;
    }
    uint8_t n83[11];
    to_8_3(de->name, n83);
    name83_str(n83, l->list[l->n].name);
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
        char hp[PATH_MAX];
        host_path(hp, sizeof(hp), dir.host);
        listing_t l = { NULL, 0, 0 };
        host_dir_each(hp, list_entry, &l);
        lent_t *list = l.list;
        int n = l.n;
        if (n) qsort(list, (size_t)n, sizeof(*list), cmp_lent);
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
    uint8_t n[11];
    if (!resolve_path(path, &parent, n)) return -NOS_ENOENT;
    if (is_dot(n)) return 0;   /* "." and ".." exist and are directories */
    char hn[NAME_MAX + 1];
    int isdir;
    if (dir_lookup(&parent, n, hn, &isdir, NULL)) return isdir ? 0 : -NOS_EEXIST;
    char disp[13], rel[PATH_MAX], hp[PATH_MAX];
    name83_str(n, disp);
    join(rel, sizeof(rel), parent.host, disp);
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
    uint8_t n[11];
    if (!resolve_path(path, &parent, n)) return -NOS_ENOENT;
    if (is_dot(n)) return is_dir ? -NOS_EBUSY : -NOS_EISDIR;
    char hn[NAME_MAX + 1];
    int isdir;
    host_stat_t st;
    if (!dir_lookup(&parent, n, hn, &isdir, &st)) return -NOS_ENOENT;
    if (isdir != is_dir) return is_dir ? -NOS_ENOTDIR : -NOS_EISDIR;
    char disp[13], guest[GETCWD_MAX], rel[PATH_MAX], hp[PATH_MAX];
    name83_str(n, disp);
    guest_join(guest, sizeof(guest), parent.guest, disp);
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
