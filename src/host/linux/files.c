// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/host/linux/files.c - files, directories and pipes on Linux. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../../host.h"

static int fill_stat(const char *path, const char *name, host_stat_t *out) {
    struct stat st;
    if (stat(path, &st) < 0 || !(S_ISDIR(st.st_mode) || S_ISREG(st.st_mode))) return -1;
    snprintf(out->name, sizeof(out->name), "%s", name);
    out->is_dir = S_ISDIR(st.st_mode);
    out->size = (uint64_t)st.st_size > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)st.st_size;
    out->id[0] = (uint64_t)st.st_dev;
    out->id[1] = (uint64_t)st.st_ino;
    return 0;
}

int host_stat(const char *path, host_stat_t *st) {
    const char *base = strrchr(path, '/');
    return fill_stat(path, base ? base + 1 : path, st);
}

int host_dir_each(const char *path, int (*each)(const host_stat_t *e, void *arg), void *arg) {
    DIR *d = opendir(path);
    if (!d) return -1;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) continue;
        char p[HOST_PATH_LEN];
        snprintf(p, sizeof(p), "%s/%s", path, de->d_name);
        host_stat_t e;
        if (fill_stat(p, de->d_name, &e) < 0) continue;
        if (each(&e, arg)) break;
    }
    closedir(d);
    return 0;
}

int host_dir_absolute(const char *path, char *out, size_t cap) {
    char buf[PATH_MAX];
    if (!realpath(path, buf)) return -1;
    struct stat st;
    if (stat(buf, &st) < 0 || !S_ISDIR(st.st_mode)) return -1;
    if (strlen(buf) >= cap) return -1;
    memcpy(out, buf, strlen(buf) + 1);
    return 0;
}

int host_read_file(const char *path, uint8_t **data, uint32_t *size, uint32_t max) {
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return -1;
    struct stat st;
    if (fstat(fd, &st) < 0 || !S_ISREG(st.st_mode) || (uint64_t)st.st_size > max) {
        close(fd);
        return -2;
    }
    uint32_t n = (uint32_t)st.st_size;
    uint8_t *buf = malloc(n ? n : 1);
    if (!buf) { close(fd); return -2; }
    uint32_t got = 0;
    while (got < n) {
        ssize_t r = read(fd, buf + got, n - got);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) { free(buf); close(fd); return -2; }
        got += (uint32_t)r;
    }
    close(fd);
    *data = buf;
    *size = n;
    return 0;
}

host_file_t host_file_open(const char *path, int exclusive) {
    int fd;
    if (exclusive) {
        fd = open(path, O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
    } else {
        fd = open(path, O_RDWR | O_CLOEXEC);
        if (fd < 0) fd = open(path, O_RDONLY | O_CLOEXEC);
    }
    return fd < 0 ? -1 : (host_file_t)fd;
}

void host_file_close(host_file_t f) { if (f >= 0) close((int)f); }

host_file_t host_file_dup(host_file_t f) {
    int d = fcntl((int)f, F_DUPFD_CLOEXEC, 0);
    return d < 0 ? -1 : (host_file_t)d;
}

int host_file_read_at(host_file_t f, void *buf, uint32_t len, uint32_t off) {
    uint32_t got = 0;
    while (got < len) {
        ssize_t r = pread((int)f, (char *)buf + got, len - got, (off_t)off + got);
        if (r < 0 && errno == EINTR) continue;
        if (r < 0) return got ? (int)got : -1;
        if (r == 0) break;
        got += (uint32_t)r;
    }
    return (int)got;
}

int host_file_write_at(host_file_t f, const void *buf, uint32_t len, uint32_t off) {
    uint32_t put = 0;
    while (put < len) {
        ssize_t r = pwrite((int)f, (const char *)buf + put, len - put, (off_t)off + put);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) return put ? (int)put : -1;
        put += (uint32_t)r;
    }
    return (int)put;
}

int host_file_truncate(host_file_t f, uint32_t size) {
    return ftruncate((int)f, (off_t)size) < 0 ? -1 : 0;
}

int host_mkdir(const char *path)  { return mkdir(path, 0755) == 0 ? 0 : -1; }
int host_rmdir(const char *path)  { return rmdir(path) == 0 ? 0 : -1; }
int host_unlink(const char *path) { return unlink(path) == 0 ? 0 : -1; }
int host_rename(const char *from, const char *to) { return rename(from, to) == 0 ? 0 : -1; }

int host_home_dir(char *out, size_t cap) {
    const char *h = getenv("HOME");
    if (!h || !*h || strlen(h) >= cap) return -1;
    memcpy(out, h, strlen(h) + 1);
    return 0;
}

int host_temp_dir(char *out, size_t cap) {
    const char *t = getenv("TMPDIR");
    char p[PATH_MAX];
    snprintf(p, sizeof(p), "%s/balun-disk.XXXXXX", t && *t ? t : "/tmp");
    if (!mkdtemp(p)) return -1;
    if (host_dir_absolute(p, out, cap) < 0) { rmdir(p); return -1; }
    return 0;
}

static int remove_one(const char *p, const struct stat *st, int type, struct FTW *f) {
    (void)st; (void)f;
    return (type == FTW_DP ? rmdir(p) : unlink(p)) == 0 ? 0 : -1;
}

/* FTW_PHYS: a link is deleted, not followed */
int host_remove_tree(const char *path) {
    return nftw(path, remove_one, 16, FTW_DEPTH | FTW_PHYS) == 0 ? 0 : -1;
}

int host_pipe(host_file_t fds[2]) {
    int p[2];
    if (pipe2(p, O_CLOEXEC) < 0) return -1;
    fds[0] = p[0];
    fds[1] = p[1];
    return 0;
}

int host_stream_read(host_file_t f, void *buf, uint32_t len) {
    for (;;) {
        ssize_t r = read((int)f, buf, len);
        if (r < 0 && errno == EINTR) continue;
        return r < 0 ? -1 : (int)r;
    }
}

int host_stream_write(host_file_t f, const void *buf, uint32_t len) {
    uint32_t put = 0;
    while (put < len) {
        ssize_t r = write((int)f, (const char *)buf + put, len - put);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) return put ? (int)put : -1;   /* no reader left (SIGPIPE is ignored) */
        put += (uint32_t)r;
    }
    return (int)put;
}
