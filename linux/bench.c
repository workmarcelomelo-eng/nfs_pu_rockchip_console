/* Step 1: CPU cost of a frame without a picture. Called at every page flip on the game's main thread: every 5 s the frames,
 * this thread's own CPU time per frame (average, worst) and the whole process's CPU per second. */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include "cpu.h"
static double now(clockid_t c){ struct timespec t; clock_gettime(c, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
void metal_game_size(unsigned *w, unsigned *h);
void host_frame_mark(void){
    static double t0, th0, pr0, last, worst; static int n; static unsigned tick0;
    const double t = now(CLOCK_MONOTONIC), th = now(CLOCK_THREAD_CPUTIME_ID);
    if (!t0){ t0 = t; th0 = last = th; pr0 = now(CLOCK_PROCESS_CPUTIME_ID); return; }
    n++; if (th - last > worst) worst = th - last;
    last = th;
    if (t - t0 < 5000) return;
    const double pr = now(CLOCK_PROCESS_CPUTIME_ID); unsigned w, h; metal_game_size(&w, &h);
    const unsigned tick = MR32(0x6b7c7cu);
    fprintf(stderr, "[bench] %s %ux%u: %.1f fps | main thread %.2f ms/frame (worst %.1f) | process %.0f ms CPU/s | ticks/s %.1f\n",
            w > 640 ? "RACE" : "menu", w, h, n * 1e3 / (t - t0), (th - th0) / n, worst, (pr - pr0) * 1e3 / (t - t0), (tick - tick0) * 1e3 / (t - t0));
    t0 = t; th0 = th; pr0 = pr; n = 0; worst = 0; tick0 = tick;
}
