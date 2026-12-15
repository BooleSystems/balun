// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/core/main.c - the balun command.
 *
 * balun [options] PROGRAM [ARG] runs one BooleOS program on the host. The
 * process that starts is the supervisor: it never runs guest code. The host
 * layer (host_run_session) starts the first guest, waits for every guest
 * process and returns the first guest's exit code. A crash, shutdown or
 * reboot in any guest, an unsupported call or --timeout ends the whole
 * session, the way a halt ends a BooleOS machine.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "balun.h"

balun_opts_t g_opts = { .ansi = -1, .echo = -1 };

static void usage(FILE *f) {
    fprintf(f,
        "usage: balun [options] PROGRAM [ARG...]\n"
        "       balun --info PROGRAM\n"
        "\n"
        "Runs a BooleOS i686 program on this computer. PROGRAM is a file on this computer,\n"
        "or a name looked up like BooleOS does it: the ramfs, then the disk.\n"
        "ARG is what the program gets from nos_getarg().\n"
        "\n"
        "options:\n"
        "  --disk DIR        a directory that stands in for the FAT16 disk (default:\n"
        "                    $BALUN_DISK, else BooleOS in your home folder, made if\n"
        "                    missing)\n"
        "  --temp-disk       a new empty disk, deleted when the session ends\n"
        "  --no-disk         no disk at all\n"
        "  --ramfs PATH      the ramfs: a ramfs.img, or a directory of files\n"
        "  --timeout SECS    end the session after SECS seconds (exit code 124)\n"
        "  --lenient         an unsupported call returns -1 instead of stopping\n"
        "  --deny NUM        treat system call NUM as unsupported (to see whether a\n"
        "                    program needs it); may be given more than once\n"
        "  --ansi, --no-ansi colours and cursor moves on/off (default: on if stdout\n"
        "                    is a terminal)\n"
        "  --echo, --no-echo echo what the program reads from the keyboard (default:\n"
        "                    on if stdin is a terminal; --echo makes a transcript)\n"
        "  --gui MODE        auto, on or off: a window for programs that draw (Raster),\n"
        "                    shown by balun-gui. auto (the default) opens it when\n"
        "                    balun-gui is there and a display is; off is a text-mode\n"
        "                    machine (fb_info fails); on fails if no window can come\n"
        "  -v, --verbose     the BooleOS serial log on stderr\n"
        "  --info            show the BooleOS ABI a program was built for, and stop\n"
        "  --version         Balun's version and the BooleOS ABI it implements\n");
}

/* the last part of a host path ('\\' separates them too on Windows) */
static const char *base_name(const char *p) {
    const char *b = p;
    for (const char *s = p; *s; s++)
        if (*s == '/' || *s == '\\') b = s + 1;
    return b;
}

static int read_file(const char *path, uint8_t **data, uint32_t *size) {
    int r = host_read_file(path, data, size, EXEC_MAX_FILE_SIZE);
    if (r == -1) return -NOS_ENOENT;
    if (r < 0) return -NOS_ENOEXEC;
    if (*size == 0) { free(*data); return -NOS_ENOEXEC; }
    return 0;
}

static int show_info(const char *path) {
    uint8_t *data;
    uint32_t size;
    if (read_file(path, &data, &size) < 0) {
        balun_err("%s: cannot read it\n", path);
        return BALUN_EXIT_NOT_FOUND;
    }
    uint32_t maj = 0, min = 0;
    int abi = elf_abi(data, size, &maj, &min);
    elf_info_t info;
    int ok = elf_parse(data, size, &info) == 0;
    printf("%s: ", path);
    switch (abi) {
    case ABI_OK:       printf("BooleOS ABI %u.%u", maj, min); break;
    case ABI_OK_OLDER: printf("BooleOS ABI %u.%u (older than this Balun's %u.%u)", maj, min,
                              BALUN_ABI_MAJOR, BALUN_ABI_MINOR); break;
    case ABI_TOO_OLD:  printf("BooleOS ABI %u.%u (from before 1.0: recompile it)", maj, min); break;
    case ABI_MISSING:  printf("no BooleOS ABI note (from before 1.0: recompile it)"); break;
    case ABI_TOO_NEW:  printf("BooleOS ABI %u.%u (newer than this Balun's %u.%u)", maj, min,
                              BALUN_ABI_MAJOR, BALUN_ABI_MINOR); break;
    default:           printf("damaged BooleOS ABI note"); break;
    }
    if (ok) printf(", entry 0x%08X\n", info.entry);
    else printf(", not a loadable BooleOS program\n");
    free(data);
    return (ok && abi >= 0) ? 0 : BALUN_EXIT_LOAD;
}

/* what the first guest process runs */
typedef struct {
    proc_ent_t *ent;
    const char *name;
    uint8_t *data;
    uint32_t size;
    elf_info_t elf;
} first_t;

static void first_guest(void *arg) {
    first_t *f = arg;
    f->ent->host_pid = host_self();
    pages_set_slot((int)(f->ent - g_ptab->p));
    snprintf(g_self.name, sizeof(g_self.name), "%s", f->name);
    g_self.stdin_redirect = g_self.stdout_redirect = -1;
    fs_register_open();
    guest_start(f->data, f->size, &f->elf);
}

int main(int argc, char **argv) {
    const char *prog = NULL, *arg = NULL;
    static char argbuf[EXEC_ARG_MAX];
    int info = 0;
    unsigned timeout = 0;

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (prog) {                       /* after PROGRAM: its argument */
            /* BooleOS passes a program one argument string (the rest of the
               shell's command line), so the words are joined by spaces */
            size_t l = strlen(argbuf);
            if (l + (l ? 1 : 0) + strlen(a) >= sizeof(argbuf)) {
                balun_err("the argument is longer than BooleOS allows (%d characters)\n", EXEC_ARG_MAX - 1);
                return 2;
            }
            if (l) strcat(argbuf, " ");
            strcat(argbuf, a);
            arg = argbuf;
            continue;
        }
        if (strcmp(a, "--disk") == 0 && i + 1 < argc) { g_opts.disk_dir = argv[++i]; g_opts.disk_mode = DISK_DIR; }
        else if (strcmp(a, "--temp-disk") == 0) g_opts.disk_mode = DISK_TEMP;
        else if (strcmp(a, "--no-disk") == 0) g_opts.disk_mode = DISK_NONE;
        else if (strcmp(a, "--ramfs") == 0 && i + 1 < argc) g_opts.ramfs = argv[++i];
        else if (strcmp(a, "--timeout") == 0 && i + 1 < argc) timeout = (unsigned)strtoul(argv[++i], NULL, 10);
        else if (strcmp(a, "--lenient") == 0) g_opts.lenient = 1;
        else if (strcmp(a, "--deny") == 0 && i + 1 < argc) {
            char *end;
            unsigned long n = strtoul(argv[++i], &end, 10);
            if (*end || n >= SYS_COUNT) { balun_err("--deny: not a system call number: %s\n", argv[i]); return 2; }
            g_opts.deny |= 1ull << n;
        }
        else if (strcmp(a, "--ansi") == 0) g_opts.ansi = 1;
        else if (strcmp(a, "--no-ansi") == 0) g_opts.ansi = 0;
        else if (strcmp(a, "--echo") == 0) g_opts.echo = 1;
        else if (strcmp(a, "--no-echo") == 0) g_opts.echo = 0;
        else if (strcmp(a, "--gui") == 0 || strncmp(a, "--gui=", 6) == 0) {
            const char *m = a[5] == '=' ? a + 6 : (i + 1 < argc ? argv[++i] : "");
            if (strcmp(m, "auto") == 0) g_opts.gui = GUI_AUTO;
            else if (strcmp(m, "on") == 0) g_opts.gui = GUI_ON;
            else if (strcmp(m, "off") == 0) g_opts.gui = GUI_OFF;
            else { balun_err("--gui: auto, on or off, not '%s'\n", m); return 2; }
        }
        else if (strcmp(a, "-v") == 0 || strcmp(a, "--verbose") == 0) g_opts.verbose = 1;
        else if (strcmp(a, "--info") == 0) info = 1;
        else if (strcmp(a, "--version") == 0) {
            printf("balun %s, BooleOS ABI %u.%u\n", BALUN_VERSION, BALUN_ABI_MAJOR, BALUN_ABI_MINOR);
            return 0;
        } else if (strcmp(a, "-h") == 0 || strcmp(a, "--help") == 0) { usage(stdout); return 0; }
        else if (a[0] == '-' && a[1]) { balun_err("unknown option %s\n", a); usage(stderr); return 2; }
        else prog = a;
    }
    if (!prog) { usage(stderr); return 2; }
    if (info) return show_info(prog);

    ptab_init();
    pages_init();
    fs_init();
    snprintf(g_self.arg, sizeof(g_self.arg), "%s", arg ? arg : "");

    /* PROGRAM: a file here, else a BooleOS name */
    uint8_t *data = NULL;
    uint32_t size = 0;
    const char *name = prog;
    host_stat_t st;
    int r;
    if (strchr(prog, '/') || strchr(prog, '\\') || host_stat(prog, &st) == 0) {
        r = read_file(prog, &data, &size);
        /* the name BooleOS would show: the file name without ".elf" */
        static char nm[PROCESS_NAME_MAX];
        snprintf(nm, sizeof(nm), "%s", base_name(prog));
        size_t l = strlen(nm);
        if (l > 5 && strcmp(nm + l - 5, ".bapp") == 0) nm[l - 5] = 0;
        else if (l > 4 && strcmp(nm + l - 4, ".elf") == 0) nm[l - 4] = 0;
        name = nm;
    } else {
        r = fs_read_whole(prog, &data, &size);
    }
    if (r == -NOS_ENOENT) { balun_err("%s: not found\n", prog); return BALUN_EXIT_NOT_FOUND; }
    if (r < 0)            { balun_err("%s: empty, too large or unreadable\n", prog); return BALUN_EXIT_LOAD; }

    uint32_t maj = 0, min = 0, req = 0;
    int abi = elf_abi_req(data, size, &maj, &min, &req);
    if (abi == ABI_TOO_OLD || abi == ABI_MISSING) {
        balun_err("%s is from an old version of BooleOS (before 1.0): recompile it\n", name);
        return BALUN_EXIT_LOAD;
    } else if (abi == ABI_OK_OLDER)
        balun_err("warning: %s was built for an older BooleOS ABI (%u.%u)\n", name, maj, min);
    else if (abi == ABI_TOO_NEW) {
        balun_err("%s needs BooleOS ABI %u.%u; this Balun implements %u.%u\n",
                  name, maj, min, BALUN_ABI_MAJOR, BALUN_ABI_MINOR);
        return BALUN_EXIT_LOAD;
    } else if (abi != ABI_OK) {
        balun_err("%s: the BooleOS ABI note is damaged\n", name);
        return BALUN_EXIT_LOAD;
    }
    elf_info_t elf;
    if (elf_parse(data, size, &elf) < 0) {
        balun_err("%s: not a loadable BooleOS program\n", name);
        return BALUN_EXIT_LOAD;
    }

    /* the window helper, before the session: it must not be one of the
       session's processes (host.h, host_gui_open) */
    if (gui_start(g_opts.gui, name) < 0) return BALUN_EXIT_LOAD;
    const char *why;
    if (exec_missing(req, &why)) {
        balun_err("%s%s\n", why + strlen("[EXEC] "), name);
        gui_stop();
        return BALUN_EXIT_LOAD;
    }

    fflush(stdout);
    con_init();

    /* static: a host without fork() (Windows) copies Balun's own data into
       the first guest's process, and not the supervisor's stack */
    static first_t f;
    f = (first_t){ ptab_reserve(name), name, data, size, elf };
    int code = host_run_session(first_guest, &f, &f.ent->host_pid, timeout);
    fs_done();
    free(data);
    gui_stop();
    con_restore();
    return code;
}
