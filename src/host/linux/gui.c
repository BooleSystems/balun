// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/host/linux/gui.c - starting the window helper on Linux.
 *
 * The shared block is a memfd mapped MAP_SHARED: the supervisor maps it
 * before it forks the first guest, so every guest inherits the mapping, and
 * the helper maps the same file through the descriptor it inherits. The
 * helper is started with a double fork before the supervisor becomes the
 * guests' subreaper, so it is never one of the processes the session
 * waits for.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../../host.h"
#include "../../core/gui.h"

static int helper_path(char *out, size_t cap) {
    const char *env = getenv("BALUN_GUI");
    if (env && *env) {
        snprintf(out, cap, "%s", env);
        return access(out, X_OK) == 0 ? 0 : -1;
    }
    char self[HOST_PATH_LEN];
    ssize_t n = readlink("/proc/self/exe", self, sizeof(self) - 1);
    if (n <= 0) return -1;
    self[n] = '\0';
    char *slash = strrchr(self, '/');
    if (!slash) return -1;
    *slash = '\0';
    snprintf(out, cap, "%s/balun-gui", self);
    return access(out, X_OK) == 0 ? 0 : -1;
}

void *host_gui_open(size_t size, int force, const char **why) {
    static char path[HOST_PATH_LEN];
    if (helper_path(path, sizeof(path)) < 0) {
        *why = "balun-gui was not found next to balun (or in $BALUN_GUI)";
        return NULL;
    }
    if (!force && !getenv("DISPLAY") && !getenv("WAYLAND_DISPLAY") && !getenv("SDL_VIDEODRIVER")) {
        *why = "no display (DISPLAY and WAYLAND_DISPLAY are not set)";
        return NULL;
    }
    int fd = memfd_create("balun-gui", 0);
    if (fd < 0 || ftruncate(fd, (off_t)size) < 0) {
        *why = "could not make the shared memory";
        if (fd >= 0) close(fd);
        return NULL;
    }
    void *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED) {
        *why = "could not map the shared memory";
        close(fd);
        return NULL;
    }
    char fdarg[16], pidarg[24];
    snprintf(fdarg, sizeof(fdarg), "%d", fd);
    snprintf(pidarg, sizeof(pidarg), "%ld", (long)getpid());

    fflush(stdout);
    fflush(stderr);
    pid_t mid = fork();
    if (mid < 0) { *why = "fork failed"; munmap(p, size); close(fd); return NULL; }
    if (mid == 0) {
        if (fork() == 0) {
            int nul = open("/dev/null", O_RDONLY);   /* the guests own the keyboard */
            if (nul >= 0) { dup2(nul, 0); close(nul); }
            execl(path, path, fdarg, pidarg, (char *)NULL);
            fprintf(stderr, "balun: cannot start %s: %s\n", path, strerror(errno));
            ((gui_shared_t *)p)->helper_state = GUI_HELPER_FAILED;
            _exit(127);
        }
        _exit(0);
    }
    while (waitpid(mid, NULL, 0) < 0 && errno == EINTR) { }
    close(fd);          /* the helper has its own copy; the mapping stays */
    return p;
}
