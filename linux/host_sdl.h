/* shared by the native host's SDL parts: video_gles.c (window, GL, loop), input_sdl.c, audio_sdl.c */
#ifndef NFS5_HOST_SDL_H
#define NFS5_HOST_SDL_H
#include <stdint.h>
extern void *g_host_block[16];
extern volatile int g_guest_done;           /* main_linux.c: the game's thread has ended */
int  video_wanted(void);                    /* 0: NFS5_HEADLESS */
void video_run(void);                       /* the main thread's loop until the game ends */
void net_bye(void); void net_test_drop(void); void net_test_mute(void);
void net_init(void);                        /* net_native.c: the online server */
int  net_code_active(void); void net_code_key(int dx, int dy); void net_code_done(int ok);   /* a private lobby's letters */
void input_init(void);
void input_tick(double now_ms);             /* pads, events; about every 4 ms */
void input_overlay(int *show, float *x, float *y);   /* the cursor on the 640x480 picture, 0..1 */
/* portmenu.c: the port's menu (Select + X) and the counters */
int  pm_open(void); int pm_fps(void); void pm_level(int *height, int *aniso); void pm_load(void); void pm_save(void); void pm_toggle(void); int pm_key(int dx, int dy, int a, int b);
/* its keyboard, for the text fields: top = 1 leaves the lower half free. kb_key: 0 nothing, 8 rub out, 1 done, else the letter */
int  kb_open(void); void kb_show(int on, int top); int kb_key(int dx, int dy, int ok, int rub, int space, int shift);
void pm_draw(int sw, int sh, int rot, int narrow, int fps);
int  net_server_two(void); void net_server_set(int official); int net_server_waits(void);      /* ours or the international one; the change waits for the player to leave */
int  net_ping_ms(void); int net_playing(void);                      /* the way to the server and back, -1 = no line; logged in there */
#endif
