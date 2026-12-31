/* force-included for the runtime/web files that the native build takes over as they are (input_web.c, winsock_web.c):
 * wasm's atomic wait/notify on Linux futexes; "the page" is linux/host.c */
#ifndef NFS5_WEB_NATIVE_H
#define NFS5_WEB_NATIVE_H
#include <errno.h>
#include <linux/futex.h>
#include <stdint.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
static inline int nfs5_wait32(volatile void *p, int v, long long ns){   /* 0 woken, 1 not equal, 2 timed out */
    struct timespec t = { ns / 1000000000LL, ns % 1000000000LL };
    if (syscall(SYS_futex, p, FUTEX_WAIT_PRIVATE, v, ns < 0 ? 0 : &t, 0, 0) == 0) return 0;
    return errno == ETIMEDOUT ? 2 : 1;
}
static inline int nfs5_notify(volatile void *p, unsigned n){ return (int)syscall(SYS_futex, p, FUTEX_WAKE_PRIVATE, n > 0x7fffffffu ? 0x7fffffff : (int)n, 0, 0, 0); }
#define __builtin_wasm_memory_atomic_wait32(p, v, ns) nfs5_wait32((p), (int)(v), (ns))
#define __builtin_wasm_memory_atomic_notify(p, n) nfs5_notify((p), (n))
#endif
