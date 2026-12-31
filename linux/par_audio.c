/* The game's sound thread mixes its voices in 00598940 (~20 % of a core on a Cortex-A53). Under the guest lock the race stood still
 * meanwhile (9 ms of a 40 ms frame). On Windows the two threads ran side by side, with the sound library's own mutex around what they
 * share (0058F8F0 takes it before it comes here), and the mixing calls no import: so it runs without the guest lock, on a core of its own.
 * NFS5_PARAUDIO=0: under the lock, as in the browser. */
#include <stdlib.h>
#include "cpu.h"
void guest_wait_begin(void); void guest_wait_end(void); void guest_noyield(int d);
void sub_00598940_orig(CPU *c);
_Thread_local int tl_par;
void par_begin(void){ guest_noyield(1); guest_wait_begin(); __atomic_store_n(&tl_par, 1, __ATOMIC_RELAXED); }
void par_end(void){ tl_par = 0; guest_wait_end(); guest_noyield(-1); }
void sub_00598940(CPU *c){
    static int on = -1; if (on < 0){ const char *e = getenv("NFS5_PARAUDIO"); on = !(e && *e == '0'); }
    if (!on || tl_par){ sub_00598940_orig(c); return; }
    par_begin(); sub_00598940_orig(c); par_end();
}
