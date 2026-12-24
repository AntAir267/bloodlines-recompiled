/* vampire.exe is a compressed starter program: its code unpacks itself when run, which a static
   recompiler cannot translate. All it does that the game needs is load launcher.dll and call
   LauncherMain, so the port does that in its place (as Bloodlines-MacOS-Metal's tests/boot.c
   does). Hooked at the program's entry (builds/mkconfig.py HOOKS). */
#define _GNU_SOURCE
#include <execinfo.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/syscall.h>
#include <unistd.h>
#include "runtime.h"
#include "funcs.h"
#include "edition.h"

static uint32_t api(CPU *c, void (*fn)(CPU *), const char *name, uint32_t a, uint32_t b, int n)
{
    return guest_call(c, thunk_addr(fn, name), n, a, b);
}

static int launcher(CPU *c)
{
    uint32_t mod = api(c, w_KERNEL32_LoadLibraryA, "LoadLibraryA", gstrdup("launcher.dll"), 0, 1);
    uint32_t start = mod ? api(c, w_KERNEL32_GetProcAddress, "GetProcAddress", mod, gstrdup("LauncherMain"), 2) : 0;
    if (!start) {
        LOG(LOG_ALWAYS, "launcher.dll or its LauncherMain did not load");
        game_exit(3);
    }
    uint32_t ret = guest_call(c, start, 4, 0x400000u, 0u, gstrdup(edition_args()), 1u);
    LOG(LOG_ALWAYS, "LauncherMain returned %u", ret);
    game_exit((int)ret);
    return 1;
}

void videomem_install(void);
void settings_defaults(void);
void zlib_install(void);
void packfind_install(void);
void ui_install(void);
void python_install(void);
void panels_install(void);
void ao_install(void);
void menus_install(void);

/* VTMB_STACKS=N (test runs): where the game's thread is, every N seconds of real time, on
   stderr, by a signal of its own (--test's watchdog has SIGUSR2) (the first backtrace loads the unwinder, so it is made at the start) */
static void show_stack(int sig)
{
    void *bt[32];
    int n = backtrace(bt, 32);
    (void)sig;
    /* (nothing that allocates or locks: the signal lands anywhere, inside malloc too) */
    (void)!write(2, "stack:\n", 7);
    backtrace_symbols_fd(bt + 2, n - 2, 2);
}

static void *stack_clock(void *arg)
{
    for (;;) {
        sleep((unsigned)(uintptr_t)arg);
        syscall(SYS_tgkill, getpid(), getpid(), SIGRTMIN);      /* the process's first thread is the game's */
    }
    return NULL;
}

void port_runtime_ready(void)
{
    const char *e = port_getenv("STACKS");
    if (e && atoi(e) > 0) {
        pthread_t t;
        struct sigaction sa = {.sa_handler = show_stack, .sa_flags = SA_RESTART};
        sigaction(SIGRTMIN, &sa, NULL);
        void *warm[2];
        backtrace(warm, 2);
        pthread_create(&t, NULL, stack_clock, (void *)(uintptr_t)atoi(e));
    }
    edition_install();                  /* (first: the rest asks which) */
    hook_launcher = launcher;
    videomem_install();
    zlib_install();
    packfind_install();
    ui_install();
    python_install();
    panels_install();
    ao_install();
    menus_install();
    settings_defaults();
}
