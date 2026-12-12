// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/host/windows/gui.c - starting the window helper on Windows.
 *
 * The shared block is an ordinary shared mapping from host_shared_alloc, so
 * every guest maps it again at the same address (fork.c), as it does the
 * process table. Its handle is inheritable: balun-gui.exe is started with
 * bInheritHandles and gets the handle's value on its command line, with the
 * supervisor's process id, and maps the same block. The helper is not put in
 * the guests' job object; it ends by itself when the supervisor sets quit or
 * is gone.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "win.h"
#include "../../core/gui.h"

static int helper_path(WCHAR *out, DWORD cap) {
    const char *env = getenv("BALUN_GUI");
    if (env && *env) {
        if (!MultiByteToWideChar(CP_UTF8, 0, env, -1, out, (int)cap)) return -1;
    } else {
        DWORD n = GetModuleFileNameW(NULL, out, cap);
        if (n == 0 || n >= cap) return -1;
        WCHAR *slash = wcsrchr(out, L'\\');
        if (!slash) slash = wcsrchr(out, L'/');
        if (!slash || (size_t)(slash - out) + 16 >= cap) return -1;
        wcscpy(slash + 1, L"balun-gui.exe");
    }
    DWORD attr = GetFileAttributesW(out);
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY) ? 0 : -1;
}

void *host_gui_open(size_t size, int force, const char **why) {
    (void)force;   /* Windows always has a desktop to put a window on */
    static WCHAR path[MAX_PATH * 4];
    if (helper_path(path, sizeof(path) / sizeof(path[0])) < 0) {
        *why = "balun-gui.exe was not found next to balun.exe (or in %BALUN_GUI%)";
        return NULL;
    }
    void *p = host_shared_alloc(size);
    HANDLE h = p ? win_shared_handle(p) : NULL;
    if (!h) {
        *why = "could not make the shared memory";
        return NULL;
    }

    WCHAR cmd[96];
    swprintf(cmd, sizeof(cmd) / sizeof(cmd[0]), L"balun-gui %lu %lu",
             (unsigned long)(uintptr_t)h, (unsigned long)GetCurrentProcessId());
    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                             OPEN_EXISTING, 0, NULL);   /* the guests own the keyboard */
    STARTUPINFOW si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = nul != INVALID_HANDLE_VALUE ? nul : NULL;
    si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION pi;
    fflush(stdout);
    fflush(stderr);
    BOOL started = CreateProcessW(path, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
    if (!started) {
        *why = "could not start balun-gui.exe";
        ((gui_shared_t *)p)->helper_state = GUI_HELPER_FAILED;
        return NULL;   /* the block stays mapped; it is small next to a session */
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return p;
}
