// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/host/linux/cpu.c - running BooleOS code inside a Linux process.
 *
 * The guest's int 0x80 is a Linux system call instruction too (on i386,
 * int 0x80 is how Linux itself is called). A seccomp filter turns every
 * system call made from below GUEST_TRAP_TOP into SIGSYS; the handler reads
 * the BooleOS call from the registers (eax = number, ebx/ecx/edx =
 * arguments), hands it to the core and puts the result in eax, which is what
 * the kernel's int 0x80 gate does. Balun's own code is linked above
 * GUEST_TRAP_TOP, so its own Linux calls go through untouched.
 *
 * Every handler runs on an alternate stack: the guest stack is 8 KB and
 * belongs to the guest.
 */
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <ucontext.h>
#include <unistd.h>
#include "../../host.h"
#include "../../core/balun.h"

/* Guest programs live below this address (BooleOS user space ends at
   0x02002000); Balun itself is linked at 0x08048000, above it. */
#define GUEST_TRAP_TOP 0x08000000u

static uint8_t g_altstack[256 * 1024];

static void on_sigsys(int sig, siginfo_t *si, void *ctx) {
    (void)sig;
    ucontext_t *uc = ctx;
    greg_t *g = uc->uc_mcontext.gregs;
    uint32_t r = core_syscall((uint32_t)si->si_syscall, (uint32_t)g[REG_EBX],
                              (uint32_t)g[REG_ECX], (uint32_t)g[REG_EDX], ctx);
    g[REG_EAX] = (greg_t)r;
}

void host_guest_resume_at(void *ctx, uint32_t eip, uint32_t esp) {
    ucontext_t *uc = ctx;
    greg_t *g = uc->uc_mcontext.gregs;
    g[REG_EIP] = (greg_t)eip;
    g[REG_ESP] = g[REG_UESP] = (greg_t)esp;
    g[REG_EAX] = g[REG_EBX] = g[REG_ECX] = g[REG_EDX] = g[REG_ESI] = g[REG_EDI] = g[REG_EBP] = 0;
    g[REG_EFL] = 0x202;             /* IF only, DF clear (BooleOS 0.31 start state) */
    /* The floating point state sigreturn restores, as after fninit and
       ldmxcsr 0x1F80. The frame is the kernel's struct _fpstate (32-bit):
       the fsave header (cw, sw, tag first) is converted into the fxsave
       image on restore; mxcsr is at byte 136 of it when magic (byte 110)
       is 0, which means the fxsave image is there. */
    uint8_t *fp = (uint8_t *)uc->uc_mcontext.fpregs;
    if (fp) {
        uint32_t cw = 0xFFFF037Fu, sw = 0xFFFF0000u, tag = 0xFFFFFFFFu;
        memcpy(fp + 0, &cw, 4);
        memcpy(fp + 4, &sw, 4);
        memcpy(fp + 8, &tag, 4);
        uint16_t magic;
        memcpy(&magic, fp + 110, 2);
        if (magic == 0) { uint32_t mx = 0x1F80; memcpy(fp + 136, &mx, 4); }
    }
}

static const char *fault_name(int sig, siginfo_t *si) {
    switch (sig) {
    case SIGSEGV: return si->si_code == SI_KERNEL ? "#GP General Protection" : "#PF Page Fault";
    case SIGFPE:  return "#DE Divide Error";
    case SIGILL:  return "#UD Invalid Opcode";
    case SIGTRAP: return "#BP Breakpoint";
    case SIGBUS:  return "#AC Alignment Check";
    default:      return "fault";
    }
}

static void on_fault(int sig, siginfo_t *si, void *ctx) {
    /* a write to a page fork() shared: the core's copy-on-write accounting */
    if (sig == SIGSEGV && si->si_code == SEGV_ACCERR &&
        core_guest_write_fault((uint32_t)(uintptr_t)si->si_addr))
        return;
    ucontext_t *uc = ctx;
    uint32_t eip = (uint32_t)uc->uc_mcontext.gregs[REG_EIP];
    if (eip >= GUEST_TRAP_TOP) {          /* Balun's own code: a bug in Balun */
        char buf[160];
        int n = snprintf(buf, sizeof(buf), "balun: internal error: signal %d at 0x%08x\n", sig, eip);
        if (write(2, buf, (size_t)n) < 0) { /* nothing more to do */ }
        signal(sig, SIG_DFL);
        raise(sig);
        _exit(BALUN_EXIT_LOAD);
    }
    core_guest_fault(fault_name(sig, si), eip, (uint32_t)(uintptr_t)si->si_addr, 128 + sig);
}

static void install_handlers(void) {
    stack_t ss = { .ss_sp = g_altstack, .ss_size = sizeof(g_altstack), .ss_flags = 0 };
    if (sigaltstack(&ss, NULL) < 0) { perror("balun: sigaltstack"); _exit(BALUN_EXIT_LOAD); }

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    sa.sa_sigaction = on_sigsys;
    sigaction(SIGSYS, &sa, NULL);

    sa.sa_sigaction = on_fault;
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
    sigaction(SIGTRAP, &sa, NULL);

    /* BooleOS reaps its processes itself; no zombies here either. A write
       to a pipe with no reader returns -1 instead of killing the guest. */
    signal(SIGCHLD, SIG_IGN);
    signal(SIGPIPE, SIG_IGN);
}

static void install_filter(void) {
    struct sock_filter f[] = {
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, arch)),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, AUDIT_ARCH_I386, 1, 0),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
        /* low 32 bits of the instruction pointer (little-endian) */
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, instruction_pointer)),
        BPF_JUMP(BPF_JMP | BPF_JGE | BPF_K, GUEST_TRAP_TOP, 0, 1),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_TRAP),
    };
    struct sock_fprog prog = { .len = sizeof(f) / sizeof(f[0]), .filter = f };
    if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) < 0 ||
        prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &prog) < 0) {
        perror("balun: seccomp");
        _exit(BALUN_EXIT_LOAD);
    }
}

/* Read by the jump below by name: non-PIE, so absolute addresses. */
uint32_t balun_jump_entry, balun_jump_esp;

void host_guest_enter(uint32_t entry, uint32_t esp) {
    extern char __executable_start[];
    if ((uintptr_t)__executable_start < GUEST_TRAP_TOP) {
        balun_err("internal error: balun is linked below 0x%08x\n", GUEST_TRAP_TOP);
        _exit(BALUN_EXIT_LOAD);
    }
    install_handlers();
    install_filter();
    balun_jump_entry = entry;
    balun_jump_esp = esp;
    __asm__ volatile(
        "fninit\n\t"
        "pushl $0x1f80\n\t"
        "ldmxcsr (%esp)\n\t"
        "movl $0x202, (%esp)\n\t"
        "popfl\n\t"
        "movl balun_jump_esp, %esp\n\t"
        "cld\n\t"
        "xorl %eax, %eax\n\t"
        "xorl %ebx, %ebx\n\t"
        "xorl %ecx, %ecx\n\t"
        "xorl %edx, %edx\n\t"
        "xorl %esi, %esi\n\t"
        "xorl %edi, %edi\n\t"
        "xorl %ebp, %ebp\n\t"
        "jmp *balun_jump_entry\n\t");
    __builtin_unreachable();
}
