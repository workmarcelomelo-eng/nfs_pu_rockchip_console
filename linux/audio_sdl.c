/* The sound: SDL's audio thread takes the game's mixer (pu_com.c pu_audio_render), as runtime/win/audio_wasapi.c does. NFS5_NOAUDIO=1: off. */
#include <SDL2/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
void pu_audio_render(float *out, int frames, int rate, int64_t t_ahead_us);
static SDL_AudioSpec g_got; static SDL_AudioDeviceID g_dev;
static void SDLCALL cb(void *u, Uint8 *out, int bytes){ (void)u;
    const int n = bytes / (int)(2 * sizeof(float)); float *o = (float *)out;
    for (int i = 0; i < n; i += 480){ const int k = n - i < 480 ? n - i : 480; pu_audio_render(o + 2 * i, k, g_got.freq, 0); } }
void audio_host_start(void){
    static int started; if (started) return; started = 1;
    const char *e = getenv("NFS5_NOAUDIO"); if (e && *e && *e != '0') return;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0){ fprintf(stderr, "[audio] %s\n", SDL_GetError()); return; }
    SDL_AudioSpec w = { 0 }; w.freq = 48000; w.format = AUDIO_F32SYS; w.channels = 2; w.samples = 1024; w.callback = cb;
    g_dev = SDL_OpenAudioDevice(NULL, 0, &w, &g_got, 0);
    if (!g_dev){ fprintf(stderr, "[audio] %s\n", SDL_GetError()); return; }
    fprintf(stderr, "[audio] %s, %d Hz, %d frames a block\n", SDL_GetCurrentAudioDriver(), g_got.freq, g_got.samples);
    SDL_PauseAudioDevice(g_dev, 0);
}
