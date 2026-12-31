/* The native host, in the browser page's place: takes the runtime's shared blocks (runtime/web/host_abi.h). */
#include <stdio.h>
#include <time.h>
#include "web/host_abi.h"
void *g_host_block[16]; uint32_t g_host_size[16];
int nfsu2_register(int kind, void *ptr, uint32_t size){
    if (kind < 0 || kind >= 16) return 0;
    g_host_size[kind] = size; __atomic_store_n(&g_host_block[kind], ptr, __ATOMIC_RELEASE);
    fprintf(stderr, "[host] block %d, %u bytes\n", kind, size);
    return 1;
}
double nfsu2_now_ms(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
double nfsu2_blocked_ms(void){ return 0; }
void win32_gil_report(void){ }
/* no picture yet (step 2: runtime/web/r_web.c + a GLES replay) */
__attribute__((weak)) long r_frames(void){ long metal_frames(void); return metal_frames(); }
__attribute__((weak)) void r_fx_streaks(const float *s, const uint32_t *c, int n, const float *cam, float w){ (void)s; (void)c; (void)n; (void)cam; (void)w; }
