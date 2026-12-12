// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/host/windows/cpu.c - running BooleOS code inside a Windows process.
 *
 * On Windows, int 0x80 from user mode is a general protection fault (the
 * gate is not open to ring 3), which reaches the process as an access
 * violation at the int instruction. A vectored exception handler sees it
 * first: when the faulting instruction is int 0x80 (CD 80) in guest code,
 * it reads the BooleOS call from the registers (eax = number, ebx/ecx/edx =
 * arguments), hands it to the core, puts the result in eax and resumes the
 * guest after the instruction, which is what the kernel's int 0x80 gate
 * does. Any other fault in guest code is a BooleOS CPU exception.
 *
 * Windows dispatches the exception on the guest's own 8 KB stack, so the
 * handler moves to a stack of its own (g_hstack) before calling the core.
 * That stack is in Balun's globals, which a fork() copies, so the child of
 * a fork() can resume inside the fork() call (host_fork, fork.c) and go
 * straight back to the guest from there.
 */
#include <stdio.h>
#include <string.h>
#include "win.h"

/* the guest's registers while the core handles a call */
typedef struct {
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax, eip, efl;
} gregs_t;

static gregs_t g_regs;
static uint8_t g_fx[512] __attribute__((aligned(16)));   /* FPU/SSE state, fxsave format */
static int g_fpu;            /* on a direct entry: 0 keep, 1 fninit, 2 fxrstor g_fx */
static int g_direct;         /* the child of a fork(): enter the guest from the handler */

/* this thread's TIB (fs:0x18 points at it); NtCurrentTeb() reads the same
   but trips GCC's bounds warnings */
static inline NT_TIB *cur_tib(void) {
    NT_TIB *t;
    __asm__ volatile("movl %%fs:0x18, %0" : "=r"(t));
    return t;
}

#define HOST_STACK_SIZE (256u * 1024u)
static uint8_t g_hstack[HOST_STACK_SIZE] __attribute__((aligned(16)));

void win_call_on_stack(void (*fn)(void *), void *arg, void *top) __asm__("balun_call_on_stack");
void win_enter_regs(gregs_t *r, int fpu, void *fx) __asm__("balun_enter_regs") __attribute__((noreturn));

__asm__(
    ".text\n"
    /* balun_call_on_stack(fn, arg, top): calls fn(arg) with esp at top */
    ".globl balun_call_on_stack\n"
    "balun_call_on_stack:\n"
    "    pushl %ebp\n"
    "    movl  %esp, %ebp\n"
    "    movl  8(%ebp), %ecx\n"
    "    movl  12(%ebp), %edx\n"
    "    movl  16(%ebp), %esp\n"
    "    andl  $-16, %esp\n"
    "    subl  $12, %esp\n"
    "    pushl %edx\n"
    "    call  *%ecx\n"
    "    movl  %ebp, %esp\n"
    "    popl  %ebp\n"
    "    ret\n"
    /* balun_enter_regs(regs, fpu, fx): loads the guest's registers and
       jumps to its eip; eip and eflags go through the guest stack, just
       under its esp, which is free by the i386 ABI */
    ".globl balun_enter_regs\n"
    "balun_enter_regs:\n"
    "    movl  4(%esp), %eax\n"
    "    movl  8(%esp), %ecx\n"
    "    movl  12(%esp), %edx\n"
    "    cmpl  $1, %ecx\n"
    "    jne   1f\n"
    "    fninit\n"
    "    pushl $0x1f80\n"
    "    ldmxcsr (%esp)\n"
    "    addl  $4, %esp\n"
    "    jmp   2f\n"
    "1:  cmpl  $2, %ecx\n"
    "    jne   2f\n"
    "    fxrstor (%edx)\n"
    "2:  cld\n"
    "    movl  12(%eax), %ecx\n"     /* esp */
    "    subl  $8, %ecx\n"
    "    movl  32(%eax), %edx\n"     /* eip */
    "    movl  %edx, 4(%ecx)\n"
    "    movl  36(%eax), %edx\n"     /* eflags */
    "    movl  %edx, (%ecx)\n"
    "    movl  %ecx, %esp\n"
    "    movl  0(%eax), %edi\n"
    "    movl  4(%eax), %esi\n"
    "    movl  8(%eax), %ebp\n"
    "    movl  16(%eax), %ebx\n"
    "    movl  20(%eax), %edx\n"
    "    movl  24(%eax), %ecx\n"
    "    movl  28(%eax), %eax\n"
    "    popfl\n"
    "    ret\n");

/* ── the host stack ───────────────────────────────────────────── */
static int on_host_stack(void) {
    uintptr_t sp = (uintptr_t)__builtin_frame_address(0);
    return sp >= (uintptr_t)g_hstack && sp < (uintptr_t)g_hstack + HOST_STACK_SIZE;
}

/* Runs fn(arg) on the host stack (already there: a fault in host code). The
   thread's stack bounds follow, for anything in Windows that looks at them. */
static void run_on_host(void (*fn)(void *), void *arg) {
    if (on_host_stack()) { fn(arg); return; }
    NT_TIB *tib = cur_tib();
    void *base = tib->StackBase, *limit = tib->StackLimit;
    tib->StackBase = g_hstack + HOST_STACK_SIZE;
    tib->StackLimit = g_hstack;
    win_call_on_stack(fn, arg, g_hstack + HOST_STACK_SIZE);
    tib->StackBase = base;
    tib->StackLimit = limit;
}

/* ── test hook: int 0x80 as ud2 ───────────────────────────────── */
/* Under Wine, int 0x80 is a real Linux system call and never reaches the
   handler. A build with -DBALUN_UD2_TRAP (never a release) rewrites every
   CD 80 in the program's pages to 0F 0B (ud2) when it starts, so most of
   the Windows host can be tried under Wine. */
#ifdef BALUN_UD2_TRAP
static void ud2_patch(void) {
    uint32_t a = GUEST_WIN_LO;
    while (a < USER_STACK_VIRT) {
        MEMORY_BASIC_INFORMATION mi;
        if (!VirtualQuery((void *)(uintptr_t)a, &mi, sizeof(mi))) break;
        uint32_t end = (uint32_t)(uintptr_t)mi.BaseAddress + (uint32_t)mi.RegionSize;
        if (end > USER_STACK_VIRT) end = USER_STACK_VIRT;
        if (mi.State == MEM_COMMIT) {
            uint8_t *p = (uint8_t *)(uintptr_t)a;
            for (uint32_t i = 0; a + i + 1 < end; i++)
                if (p[i] == 0xCD && p[i + 1] == 0x80) { p[i] = 0x0F; p[i + 1] = 0x0B; }
        }
        a = end;
    }
}
#define TRAP_B1 0x0F
#define TRAP_B2 0x0B
#else
#define TRAP_B1 0xCD
#define TRAP_B2 0x80
#endif

/* ── system calls ─────────────────────────────────────────────── */
void win_split_stack(void) {
    /* A fork() made every guest page read-only for the copy-on-write
       accounting. Windows needs the guest stack writable to deliver the
       next exception at all, so its pages are given their own copy now,
       as the guest's first push would do anyway. */
    for (uint32_t a = USER_STACK_VIRT; a < USER_STACK_VIRT + USER_STACK_SIZE; a += 0x1000u)
        core_guest_write_fault(a);
}

/* Back into the guest from the handler, with g_regs (the child of a fork,
   or the new program of an exec). */
static void reenter(void) __attribute__((noreturn));
static void reenter(void) {
    win_split_stack();
#ifdef BALUN_UD2_TRAP
    if (g_fpu == 1) ud2_patch();
#endif
    win_enter_regs(&g_regs, g_fpu, g_fx);
}

static void syscall_body(void *arg) {
    (void)arg;
    uint32_t r = core_syscall(g_regs.eax, g_regs.ebx, g_regs.ecx, g_regs.edx, &g_regs);
    g_regs.eax = r;
    if (g_direct) {
        g_direct = 0;
        reenter();
    }
}

void host_guest_resume_at(void *ctx, uint32_t eip, uint32_t esp) {
    gregs_t *r = ctx;
    memset(r, 0, sizeof(*r));
    r->eip = eip;
    r->esp = esp;
    r->efl = 0x202;          /* IF, DF clear */
    g_fpu = 1;
}

static void ctx_to_regs(const CONTEXT *c, uint32_t eip) {
    g_regs.edi = c->Edi; g_regs.esi = c->Esi; g_regs.ebp = c->Ebp; g_regs.esp = c->Esp;
    g_regs.ebx = c->Ebx; g_regs.edx = c->Edx; g_regs.ecx = c->Ecx; g_regs.eax = c->Eax;
    g_regs.eip = eip;
    g_regs.efl = c->EFlags;
    if ((c->ContextFlags & CONTEXT_EXTENDED_REGISTERS) == CONTEXT_EXTENDED_REGISTERS) {
        memcpy(g_fx, c->ExtendedRegisters, sizeof(g_fx));
        g_fpu = 2;
    } else {
        g_fpu = 0;
    }
}

static void regs_to_ctx(CONTEXT *c) {
    c->Edi = g_regs.edi; c->Esi = g_regs.esi; c->Ebp = g_regs.ebp; c->Esp = g_regs.esp;
    c->Ebx = g_regs.ebx; c->Edx = g_regs.edx; c->Ecx = g_regs.ecx; c->Eax = g_regs.eax;
    c->Eip = g_regs.eip;
    c->EFlags = g_regs.efl;
}

/* ── faults ───────────────────────────────────────────────────── */
typedef struct { uint32_t addr; int ok; } wfault_t;

static void write_fault_body(void *arg) {
    wfault_t *w = arg;
    w->ok = core_guest_write_fault(w->addr);
}

typedef struct { const char *what; uint32_t eip, addr; int code; } gfault_t;

static void guest_fault_body(void *arg) {
    gfault_t *f = arg;
    core_guest_fault(f->what, f->eip, f->addr, f->code);
}

/* the BooleOS exception and the exit code a Linux host would give it
   (128 + the signal) */
static int fault_kind(DWORD code, const EXCEPTION_RECORD *er, gfault_t *f) {
    f->addr = 0;
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION:
    case EXCEPTION_IN_PAGE_ERROR:
        if (er->NumberParameters >= 2 && er->ExceptionInformation[1] == (ULONG_PTR)-1) {
            f->what = "#GP General Protection"; f->code = 139;   /* no address */
        } else {
            f->what = "#PF Page Fault"; f->code = 139;
            if (er->NumberParameters >= 2) f->addr = (uint32_t)er->ExceptionInformation[1];
        }
        return 1;
    case EXCEPTION_PRIV_INSTRUCTION:
        f->what = "#GP General Protection"; f->code = 139; return 1;
    case EXCEPTION_STACK_OVERFLOW:
        f->what = "#PF Page Fault"; f->code = 139; return 1;
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
    case EXCEPTION_INT_OVERFLOW:
    case EXCEPTION_FLT_DIVIDE_BY_ZERO:
    case EXCEPTION_FLT_INVALID_OPERATION:
    case EXCEPTION_FLT_OVERFLOW:
    case EXCEPTION_FLT_UNDERFLOW:
    case EXCEPTION_FLT_INEXACT_RESULT:
    case EXCEPTION_FLT_DENORMAL_OPERAND:
    case EXCEPTION_FLT_STACK_CHECK:
        f->what = "#DE Divide Error"; f->code = 136; return 1;
    case EXCEPTION_ILLEGAL_INSTRUCTION:
        f->what = "#UD Invalid Opcode"; f->code = 132; return 1;
    case EXCEPTION_BREAKPOINT:
    case EXCEPTION_SINGLE_STEP:
        f->what = "#BP Breakpoint"; f->code = 133; return 1;
    case EXCEPTION_DATATYPE_MISALIGNMENT:
        f->what = "#AC Alignment Check"; f->code = 135; return 1;
    default:
        return 0;
    }
}

static int is_trap_at(uint32_t eip) {
    if (!guest_ptr_valid(eip, 2)) return 0;
    const uint8_t *p = (const uint8_t *)(uintptr_t)eip;
    return p[0] == TRAP_B1 && p[1] == TRAP_B2;
}

static LONG CALLBACK on_exception(EXCEPTION_POINTERS *ep) {
    EXCEPTION_RECORD *er = ep->ExceptionRecord;
    CONTEXT *c = ep->ContextRecord;
    DWORD code = er->ExceptionCode;
    uint32_t eip = (uint32_t)c->Eip;
    gfault_t f;
    if (!fault_kind(code, er, &f)) return EXCEPTION_CONTINUE_SEARCH;

    /* a BooleOS system call */
    if (eip < GUEST_TRAP_TOP && code != EXCEPTION_STACK_OVERFLOW && is_trap_at(eip)) {
        ctx_to_regs(c, eip + 2);
        run_on_host(syscall_body, NULL);
        regs_to_ctx(c);
        return EXCEPTION_CONTINUE_EXECUTION;
    }

    /* a write to a page fork() shared: the core's copy-on-write accounting
       (also for writes by Balun's own code into guest memory) */
    if (code == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2 &&
        er->ExceptionInformation[0] == 1) {
        wfault_t w = { (uint32_t)er->ExceptionInformation[1], 0 };
        run_on_host(write_fault_body, &w);
        if (w.ok) return EXCEPTION_CONTINUE_EXECUTION;
    }

    /* Balun's own code, or Windows': not ours to handle (Windows code may
       catch its own faults); an unhandled one ends in on_unhandled */
    if (eip >= GUEST_TRAP_TOP) return EXCEPTION_CONTINUE_SEARCH;

    f.eip = eip;
    run_on_host(guest_fault_body, &f);
    return EXCEPTION_CONTINUE_SEARCH;   /* not reached */
}

static LONG WINAPI on_unhandled(EXCEPTION_POINTERS *ep) {
    char buf[160];
    int n = snprintf(buf, sizeof(buf), "balun: internal error: exception 0x%08lx at 0x%08lx\n",
                     (unsigned long)ep->ExceptionRecord->ExceptionCode,
                     (unsigned long)ep->ContextRecord->Eip);
    host_err(buf, (size_t)n);
    TerminateProcess(GetCurrentProcess(), BALUN_EXIT_LOAD);
    return EXCEPTION_EXECUTE_HANDLER;
}

void win_cpu_init(void) {
    SetUnhandledExceptionFilter(on_unhandled);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    AddVectoredExceptionHandler(1, on_exception);
}

/* ── starting guest code ──────────────────────────────────────── */
void host_guest_enter(uint32_t entry, uint32_t esp) {
    extern char __ImageBase[];
    if ((uintptr_t)__ImageBase < GUEST_TRAP_TOP) {
        balun_err("internal error: balun is linked below 0x%08x\n", GUEST_TRAP_TOP);
        host_exit(BALUN_EXIT_LOAD);
    }
#ifdef BALUN_UD2_TRAP
    ud2_patch();
#endif
    host_guest_resume_at(&g_regs, entry, esp);
    win_enter_regs(&g_regs, 1, g_fx);
}

/* The child of a fork(), at its start: the parent copied Balun's globals,
   the host stack included, so jumping back into host_fork() (fork.c) lets
   it return 0 there, and the system call then ends with a direct entry
   into the guest. */
extern uint32_t g_win_fork_jb[6];
void win_longjmp(uint32_t jb[6], int v) __asm__("balun_longjmp") __attribute__((noreturn));

void win_fork_child(void) {
    NT_TIB *tib = cur_tib();
    tib->StackBase = g_hstack + HOST_STACK_SIZE;
    tib->StackLimit = g_hstack;
    g_direct = 1;
    win_longjmp(g_win_fork_jb, 1);
}
