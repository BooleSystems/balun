// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/host/windows/files.c - files, directories and pipes on Windows.
 *
 * Paths come from the core in UTF-8 with '/' separators, which Windows
 * takes as they are once converted to UTF-16. Every handle is inheritable,
 * so a guest process started for fork() or exec() has the same handles,
 * with the same values, as its parent (fork.c).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "win.h"

static SECURITY_ATTRIBUTES g_inherit = { sizeof(SECURITY_ATTRIBUTES), NULL, TRUE };

static int wide(const char *s, WCHAR *out, int cap) {
    return MultiByteToWideChar(CP_UTF8, 0, s, -1, out, cap) > 0 ? 0 : -1;
}

static int narrow(const WCHAR *s, char *out, int cap) {
    return WideCharToMultiByte(CP_UTF8, 0, s, -1, out, cap, NULL, NULL) > 0 ? 0 : -1;
}

static uint64_t name_hash(const WCHAR *s) {
    uint64_t h = 1469598103934665603ull;
    for (; *s; s++) h = (h ^ (uint64_t)(*s == L'\\' ? L'/' : towlower(*s))) * 1099511628211ull;
    return h;
}

static int fill_stat(const char *path, const char *name, host_stat_t *out) {
    WCHAR w[HOST_PATH_LEN];
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (wide(path, w, HOST_PATH_LEN) < 0 || !GetFileAttributesExW(w, GetFileExInfoStandard, &fa))
        return -1;
    if (fa.dwFileAttributes & FILE_ATTRIBUTE_DEVICE) return -1;
    snprintf(out->name, sizeof(out->name), "%s", name);
    out->is_dir = (fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    out->size = fa.nFileSizeHigh ? 0xFFFFFFFFu : fa.nFileSizeLow;
    if (out->is_dir) out->size = 0;
    out->id[0] = 0;
    out->id[1] = 0;
    HANDLE h = CreateFileW(w, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    BY_HANDLE_FILE_INFORMATION bi;
    if (h != INVALID_HANDLE_VALUE && GetFileInformationByHandle(h, &bi) &&
        (bi.nFileIndexHigh || bi.nFileIndexLow)) {
        out->id[0] = bi.dwVolumeSerialNumber;
        out->id[1] = ((uint64_t)bi.nFileIndexHigh << 32) | bi.nFileIndexLow;
    } else {
        WCHAR full[HOST_PATH_LEN];
        out->id[0] = 1;
        out->id[1] = name_hash(GetFullPathNameW(w, HOST_PATH_LEN, full, NULL) ? full : w);
    }
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    return 0;
}

int host_stat(const char *path, host_stat_t *st) {
    const char *base = path;
    for (const char *p = path; *p; p++) if (*p == '/' || *p == '\\') base = p + 1;
    return fill_stat(path, base, st);
}

int host_dir_each(const char *path, int (*each)(const host_stat_t *e, void *arg), void *arg) {
    char pat[HOST_PATH_LEN];
    WCHAR w[HOST_PATH_LEN];
    snprintf(pat, sizeof(pat), "%s/*", path);
    if (wide(pat, w, HOST_PATH_LEN) < 0) return -1;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(w, &fd);
    if (h == INVALID_HANDLE_VALUE) {
        if (GetLastError() == ERROR_FILE_NOT_FOUND) return 0;   /* an empty drive root */
        return -1;
    }
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        char name[HOST_NAME_LEN], p[HOST_PATH_LEN];
        if (narrow(fd.cFileName, name, sizeof(name)) < 0) continue;
        snprintf(p, sizeof(p), "%s/%s", path, name);
        host_stat_t e;
        if (fill_stat(p, name, &e) < 0) continue;
        if (each(&e, arg)) break;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return 0;
}

int host_dir_absolute(const char *path, char *out, size_t cap) {
    WCHAR w[HOST_PATH_LEN], full[HOST_PATH_LEN];
    if (wide(path, w, HOST_PATH_LEN) < 0) return -1;
    DWORD n = GetFullPathNameW(w, HOST_PATH_LEN, full, NULL);
    if (!n || n >= HOST_PATH_LEN) return -1;
    DWORD a = GetFileAttributesW(full);
    if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) return -1;
    /* no trailing separator, except for a drive root ("C:/") */
    size_t len = wcslen(full);
    while (len > 3 && (full[len - 1] == L'\\' || full[len - 1] == L'/')) full[--len] = 0;
    for (WCHAR *p = full; *p; p++) if (*p == L'\\') *p = L'/';
    if (cap > (size_t)0x7FFFFFFF) cap = 0x7FFFFFFF;
    return narrow(full, out, (int)cap);
}

int host_read_file(const char *path, uint8_t **data, uint32_t *size, uint32_t max) {
    WCHAR w[HOST_PATH_LEN];
    if (wide(path, w, HOST_PATH_LEN) < 0) return -1;
    HANDLE h = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD e = GetLastError();
        return (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND || e == ERROR_INVALID_NAME) ? -1 : -2;
    }
    BY_HANDLE_FILE_INFORMATION bi;
    if (!GetFileInformationByHandle(h, &bi) || (bi.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
        bi.nFileSizeHigh || bi.nFileSizeLow > max) {
        CloseHandle(h);
        return -2;
    }
    uint32_t n = bi.nFileSizeLow;
    uint8_t *buf = malloc(n ? n : 1);
    if (!buf) { CloseHandle(h); return -2; }
    uint32_t got = 0;
    while (got < n) {
        DWORD r = 0;
        if (!ReadFile(h, buf + got, n - got, &r, NULL) || r == 0) { free(buf); CloseHandle(h); return -2; }
        got += r;
    }
    CloseHandle(h);
    *data = buf;
    *size = n;
    return 0;
}

static host_file_t file_open(const WCHAR *w, DWORD access, DWORD how) {
    HANDLE h = CreateFileW(w, access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           &g_inherit, how, FILE_ATTRIBUTE_NORMAL, NULL);
    return h == INVALID_HANDLE_VALUE ? -1 : (host_file_t)h;
}

host_file_t host_file_open(const char *path, int exclusive) {
    WCHAR w[HOST_PATH_LEN];
    if (wide(path, w, HOST_PATH_LEN) < 0) return -1;
    if (exclusive) return file_open(w, GENERIC_READ | GENERIC_WRITE, CREATE_NEW);
    DWORD a = GetFileAttributesW(w);
    if (a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_DIRECTORY)) return -1;
    host_file_t f = file_open(w, GENERIC_READ | GENERIC_WRITE, OPEN_EXISTING);
    if (f < 0) f = file_open(w, GENERIC_READ, OPEN_EXISTING);
    return f;
}

void host_file_close(host_file_t f) { if (f != -1) CloseHandle((HANDLE)f); }

host_file_t host_file_dup(host_file_t f) {
    HANDLE d;
    if (!DuplicateHandle(GetCurrentProcess(), (HANDLE)f, GetCurrentProcess(), &d, 0, TRUE,
                         DUPLICATE_SAME_ACCESS)) return -1;
    return (host_file_t)d;
}

int host_file_read_at(host_file_t f, void *buf, uint32_t len, uint32_t off) {
    uint32_t got = 0;
    while (got < len) {
        OVERLAPPED o;
        memset(&o, 0, sizeof(o));
        o.Offset = off + got;
        DWORD r = 0;
        if (!ReadFile((HANDLE)f, (char *)buf + got, len - got, &r, &o)) {
            if (GetLastError() == ERROR_HANDLE_EOF) break;
            return got ? (int)got : -1;
        }
        if (r == 0) break;
        got += r;
    }
    return (int)got;
}

int host_file_write_at(host_file_t f, const void *buf, uint32_t len, uint32_t off) {
    uint32_t put = 0;
    while (put < len) {
        OVERLAPPED o;
        memset(&o, 0, sizeof(o));
        o.Offset = off + put;
        DWORD w = 0;
        if (!WriteFile((HANDLE)f, (const char *)buf + put, len - put, &w, &o) || w == 0)
            return put ? (int)put : -1;
        put += w;
    }
    return (int)put;
}

int host_file_truncate(host_file_t f, uint32_t size) {
    LARGE_INTEGER at;
    at.QuadPart = size;
    if (!SetFilePointerEx((HANDLE)f, at, NULL, FILE_BEGIN) || !SetEndOfFile((HANDLE)f)) return -1;
    return 0;
}

int host_mkdir(const char *path) {
    WCHAR w[HOST_PATH_LEN];
    return wide(path, w, HOST_PATH_LEN) == 0 && CreateDirectoryW(w, NULL) ? 0 : -1;
}

int host_rmdir(const char *path) {
    WCHAR w[HOST_PATH_LEN];
    return wide(path, w, HOST_PATH_LEN) == 0 && RemoveDirectoryW(w) ? 0 : -1;
}

int host_unlink(const char *path) {
    WCHAR w[HOST_PATH_LEN];
    if (wide(path, w, HOST_PATH_LEN) < 0) return -1;
    DWORD a = GetFileAttributesW(w);
    if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) return -1;
    return DeleteFileW(w) ? 0 : -1;
}

int host_rename(const char *from, const char *to) {
    WCHAR a[HOST_PATH_LEN], b[HOST_PATH_LEN];
    if (wide(from, a, HOST_PATH_LEN) < 0 || wide(to, b, HOST_PATH_LEN) < 0) return -1;
    return MoveFileExW(a, b, 0) ? 0 : -1;
}

int host_home_dir(char *out, size_t cap) {
    const WCHAR *h = _wgetenv(L"USERPROFILE");
    if (!h || !*h || cap > (size_t)0x7FFFFFFF || narrow(h, out, (int)cap) < 0) return -1;
    for (char *p = out; *p; p++) if (*p == '\\') *p = '/';
    return 0;
}

int host_temp_dir(char *out, size_t cap) {
    WCHAR tw[MAX_PATH + 1];
    char t[HOST_PATH_LEN], p[HOST_PATH_LEN];
    DWORD n = GetTempPathW(MAX_PATH + 1, tw);
    if (!n || n > MAX_PATH || narrow(tw, t, sizeof(t)) < 0) return -1;
    for (unsigned i = 0; i < 100; i++) {
        snprintf(p, sizeof(p), "%sbalun-disk-%lu-%u", t,
                 (unsigned long)GetCurrentProcessId(), (unsigned)GetTickCount() + i);
        if (host_mkdir(p) == 0) {
            if (host_dir_absolute(p, out, cap) == 0) return 0;
            host_rmdir(p);
            return -1;
        }
        if (GetLastError() != ERROR_ALREADY_EXISTS) return -1;
    }
    return -1;
}

/* A junction or directory link is removed itself, never entered. */
static int remove_tree_w(const WCHAR *p) {
    DWORD a = GetFileAttributesW(p);
    if (a == INVALID_FILE_ATTRIBUTES) return -1;
    if (!(a & FILE_ATTRIBUTE_DIRECTORY)) {
        if (a & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(p, a & ~FILE_ATTRIBUTE_READONLY);
        return DeleteFileW(p) ? 0 : -1;
    }
    int r = 0;
    if (!(a & FILE_ATTRIBUTE_REPARSE_POINT)) {
        size_t n = wcslen(p);
        WCHAR *c = malloc(HOST_PATH_LEN * sizeof(WCHAR));
        if (!c || n + 3 >= HOST_PATH_LEN) { free(c); return -1; }
        wcscpy(c, p);
        wcscpy(c + n, L"\\*");
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW(c, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
                if (n + 1 + wcslen(fd.cFileName) >= HOST_PATH_LEN) { r = -1; continue; }
                wcscpy(c + n + 1, fd.cFileName);
                if (remove_tree_w(c) < 0) r = -1;
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
        free(c);
    }
    return RemoveDirectoryW(p) && r == 0 ? 0 : -1;
}

int host_remove_tree(const char *path) {
    WCHAR w[HOST_PATH_LEN];
    return wide(path, w, HOST_PATH_LEN) == 0 ? remove_tree_w(w) : -1;
}

int host_pipe(host_file_t fds[2]) {
    HANDLE r, w;
    if (!CreatePipe(&r, &w, &g_inherit, 65536)) return -1;
    fds[0] = (host_file_t)r;
    fds[1] = (host_file_t)w;
    return 0;
}

int host_stream_read(host_file_t f, void *buf, uint32_t len) {
    DWORD r = 0;
    if (!ReadFile((HANDLE)f, buf, len, &r, NULL)) {
        DWORD e = GetLastError();
        return (e == ERROR_BROKEN_PIPE || e == ERROR_HANDLE_EOF) ? 0 : -1;
    }
    return (int)r;
}

int host_stream_write(host_file_t f, const void *buf, uint32_t len) {
    uint32_t put = 0;
    while (put < len) {
        DWORD w = 0;
        if (!WriteFile((HANDLE)f, (const char *)buf + put, len - put, &w, NULL) || w == 0)
            return put ? (int)put : -1;      /* no reader left */
        put += w;
    }
    return (int)put;
}
