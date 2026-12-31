/* nfs5-rg52: Linux ARM64 entry point, from runtime/win/main_win.c.  After nfsu2-web's
 * tests/boot.c (macOS) and runtime/web/main_web.c (browser):
 * memory, the PE image, TEB/PEB, file roots, dispatch, win32; then the
 * guest's entry point on its own thread.
 *
 *   nfs5.aarch64 <PORSCHE.EXE> [game folder]
 *
 * The EXE is the patched copy gen.sh made; the game folder (default: the
 * EXE's folder) is where the game's files are read from (fileio_set_root).
 * Environment as in nfsu2-web: VERBOSE / TRACE_MAX (import call trace),
 * BT (backtraces), ALARM=<s> (time limit, default 30 s; 0 = none). */
#include "cpu.h"
#include "decls.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/prctl.h>
#include <malloc.h>
void *host_low_stack(uint32_t at, size_t size);
#include <fcntl.h>
#include "host_sdl.h"
volatile int g_guest_done;

extern jmp_buf g_exit_jmp; extern int g_exit_code, g_exit_armed; extern int g_bt_on;
void dispatch_init(void); void dispatch_report(void);
void win32_init(void); void win32_report(void);
void fileio_set_root(const char*);
void fileio_set_write_root(const char*);
void lifecycle_guest_exited(int code); int lifecycle_drain_writes(double max_s);
int win32_freeze_guest(int max_ms);
void guest_lock(CPU*); void guest_unlock(void);
void win32_set_trace_max(uint32_t);
extern uint64_t g_hook_hits, g_gs_fail;
extern uint64_t g_stat_indirect_ok, g_stat_indirect_miss, g_stat_unsupported, g_win32_calls;
extern void (*g_report_fn)(void);

/* PU's entry point: OptionalHeader.AddressOfEntryPoint 0x1A2D1A (the CRT's WinMainCRTStartup) */
#define PU_ENTRY   0x005A2D1Au
#define TEB_BASE   0x00C00000u
#define PEB_BASE   0x00C10000u
#define STACK_LO   0x7F000000u
#define STACK_HI   0x7FF00000u

static CPU cpu; static CPU *const c = &cpu;

static void all_reports(void){
    static int done; if (done) return; done = 1;
    win32_report();
    { void thrash_report(void), com_report(void); thrash_report(); com_report(); }
    dispatch_report();
    fflush(stderr);
}

static void *alarm_thread(void *p){
    sleep((unsigned)(uintptr_t)p);
    fprintf(stderr, "\n*** TIME LIMIT REACHED - the guest is still running\n");
    fprintf(stderr, "    import calls: %llu  indirect: %llu  traps: %llu\n",
            (unsigned long long)g_win32_calls, (unsigned long long)g_stat_indirect_ok,
            (unsigned long long)g_stat_unsupported);
    { extern void guest_backtrace(CPU*, int);
      extern CPU *g_all_cpus[]; extern uint32_t g_all_tids[]; extern int g_all_n;
      fprintf(stderr, "    --- call chains of all guest threads (%d) ---\n", g_all_n);
      for (int i = 0; i < g_all_n; i++){
          if (!g_all_cpus[i]) continue;
          fprintf(stderr, "    [thread %d  tid=%u  esp=0x%08x]\n", i, g_all_tids[i], g_all_cpus[i]->esp);
          guest_backtrace(g_all_cpus[i], 26);
      } }
    all_reports();
    _exit(2);
    return 0;
}

static void *guest_main_thread(void *unused){
    (void)unused;
    mem_altstack_install();
    if (setjmp(g_exit_jmp) == 0){
        g_exit_armed = 1;
        guest_lock(&cpu);
        PUSH32(0xDEADC0DEu);
        sub_005a2d1a(&cpu);
        guest_unlock();
        fprintf(stderr, "\n*** guest entry point returned (eip=0x%08x, eax=0x%08x)\n", cpu.eip, cpu.eax);
    } else {
        fprintf(stderr, "\n*** guest exited with code %d\n", g_exit_code);
        guest_unlock();
    }
    lifecycle_guest_exited(g_exit_code);
    g_guest_done = 1;
    return 0;
}

/* TICKLOG=1: the game's own clocks every 2 s (they are written by the timer callback) */
static void *ticklog_thread(void *u){ (void)u; for (;;){ sleep(2);
    fprintf(stderr, "[ticklog] tick %u  ms %u%c", *(uint32_t*)(g_mem + 0x6b7c7cu), *(uint32_t*)(g_mem + 0x6b7c40u), 10); } }

int main(int argc, char **argv){
    const char *exe = argc > 1 ? argv[1] : "PORSCHE.EXE";
    const char *root = argc > 2 ? argv[2] : exe;
    /* malloc below 4 GB (from the program break): the runtime hands some of it to guest code */
    mallopt(M_ARENA_MAX, 1); mallopt(M_MMAP_MAX, 0);
    setvbuf(stderr, 0, _IONBF, 0);
    prctl(PR_SET_TIMERSLACK, 1000UL, 0, 0, 0);   /* 1 us: the runtime sleeps in 1 ms naps */
    /* the light profile of a small ARM machine; the launcher or the shell may say otherwise */
    { static const char *const d[][2] = { { "CUBE", "0" }, { "PAINT", "0" }, { "HEADLIGHTS", "0" }, { "CARLOD", "0" }, { "DRAW_X", "1" }, { "DRAW_AUTO", "0" }, { "INTERP", "0" }, { "NFSU2_WATCHDOG", "0" } };
      for (size_t i = 0; i < sizeof d / sizeof *d; i++) setenv(d[i][0], d[i][1], 0); }
    mem_init(); mem_fault_handler_install();
    if (getenv("TICKLOG")) { pthread_t t; pthread_create(&t, 0, ticklog_thread, 0); }
    if (mem_load_pe(exe)) return 1;
    mem_commit(TEB_BASE, 0x20000);
    mem_commit(STACK_LO, STACK_HI - STACK_LO);
    fileio_set_root(root);
    { const char *sd = getenv("NFS5_SAVEDIR"); if (sd && *sd) fileio_set_write_root(sd); }
    { void ptbr_init(void); ptbr_init(); }
    dispatch_init(); win32_init();
    if (getenv("BT")) g_bt_on = 1;
    g_report_fn = all_reports;
    if (getenv("TRACE_MAX")) win32_set_trace_max((uint32_t)atoi(getenv("TRACE_MAX")));
    else if (getenv("VERBOSE")) win32_set_trace_max(400u);

    /* TEB (fs:) */
    MR32(TEB_BASE+0x00) = 0xFFFFFFFFu;      /* end of the SEH chain */
    MR32(TEB_BASE+0x04) = STACK_HI;         /* StackBase  */
    MR32(TEB_BASE+0x08) = STACK_LO;         /* StackLimit */
    MR32(TEB_BASE+0x18) = TEB_BASE;         /* Self       */
    MR32(TEB_BASE+0x20) = 100;              /* ProcessId  */
    MR32(TEB_BASE+0x24) = 1;                /* ThreadId   */
    MR32(TEB_BASE+0x2C) = TEB_BASE+0x1000;  /* TLS array  */
    MR32(TEB_BASE+0x30) = PEB_BASE;         /* PEB        */
    mem_commit(PEB_BASE, 0x1000);
    MR32(PEB_BASE+0x08) = 0x00400000u;      /* ImageBaseAddress */
    MR32(PEB_BASE+0xA4) = 5; MR32(PEB_BASE+0xA8) = 1;

    { extern CPU *g_cur_cpu; g_cur_cpu = &cpu; }
    memset(&cpu, 0, sizeof cpu);
    cpu.esp = STACK_HI - 0x1000u;
    cpu.top = 0; cpu.fcw = 0x027f;          /* Windows default: PC=53, RC near, masked */
    cpu.fs_base = TEB_BASE;
    cpu.gs_base = TEB_BASE;

    fprintf(stderr, "\n=== running the entry point: 0x%08x ===\n", PU_ENTRY);
    fprintf(stderr, "    TEB=0x%08x  stack=0x%08x..0x%08x  esp=0x%08x\n\n", TEB_BASE, STACK_LO, STACK_HI, cpu.esp);
    { unsigned a = getenv("ALARM") ? (unsigned)atoi(getenv("ALARM")) : 0u;
      pthread_t t; if (a) pthread_create(&t, 0, alarm_thread, (void *)(uintptr_t)a); }
    net_init();
    {   /* the lifted code carries the guest call chain on the host C stack */
        pthread_attr_t at; pthread_attr_init(&at);
        { void *s = host_low_stack(0x80000000u, 0x04000000u); if (!s) return 1; pthread_attr_setstack(&at, s, 0x04000000u); }
        pthread_t th;
        int pe = pthread_create(&th, &at, guest_main_thread, 0); if (pe != 0){
            fprintf(stderr, "could not start the guest main thread (error %d)\n", pe); return 1; }
        if (video_wanted()) video_run();     /* the window, the picture and the pad belong to this thread */
        pthread_join(th, 0);
    }
    net_bye();
    lifecycle_drain_writes(5.0);
    if (!win32_freeze_guest(2000)) fprintf(stderr, "a guest thread still holds the guest lock\n");
    fprintf(stderr, "\n  hook hits: %llu   /GS failures: %llu\n",
            (unsigned long long)g_hook_hits, (unsigned long long)g_gs_fail);
    all_reports();
    return g_exit_code;
}
