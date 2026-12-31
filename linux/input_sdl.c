/* The controls: a pad (SDL) into runtime/web/input_web.c's mailbox, as web/src/input.ts does in the browser.
 * Menus: the left stick moves the cursor, the d-pad jumps from control to control (web/src/focus-page.ts: the game's own widgets are read),
 *   the lower button clicks, the right one goes back. A click on a text field or Select + R3 opens the keyboard (portmenu.c).
 *   Start on a race's set-up page begins the race, elsewhere it is Esc.
 * Race: R2 / L2 gas and brake, left stick or d-pad steers, lower button hand brake, right one camera, Y look back, X lights, L1 / R1 gears, L3 horn, R3 HUD,
 *   Select (let go) resets the car, Start pauses. Select + Start leaves the game, Select + X opens the port's menu (portmenu.c).
 * The lower button chooses and the right one goes back; NFS5_BUTTONS=nintendo: the other way round.
 * NFS5_INPUTPIPE=<fifo>: tests ("<button> <ms>", "at x y", "shot"). */
#define _GNU_SOURCE
#include <SDL2/SDL.h>
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "pu_controls.h"
#include "host_sdl.h"

typedef struct { uint32_t m, w, l; } Msg;
typedef struct { uint32_t ofs, data, ts, seq; } Key;
typedef struct {
    uint32_t magic; volatile int32_t msg_head, msg_tail, key_head, key_tail, mx, my;
    Msg msgs[256]; Key keys[256]; uint8_t dik[256], vk[256];
    volatile int32_t ctl_on; volatile uint32_t ctl_act; volatile float ctl_steer, ctl_gas, ctl_brake;
    volatile int32_t pad_mode, rumble_seq; volatile float rumble_low, rumble_high; volatile int32_t rumble_ms;
    volatile uint32_t key_box; volatile float ctl_clutch; volatile int32_t ctl_gear, ctl_digital;
} Mail;
static Mail *M;
static double g_now;
int lifecycle_drain_writes(double max_s);

/* ---- messages, some of them later ---- */
static float g_cx = 0.5f, g_cy = 0.5f;           /* the cursor, 0..1 of the picture */
static double g_moved = -1e9;
static void msg(uint32_t m, uint32_t w, uint32_t l){
    const int32_t t = M->msg_tail; if (t - __atomic_load_n(&M->msg_head, __ATOMIC_ACQUIRE) >= 256) return;
    M->msgs[t & 255] = (Msg){ m, w, l }; __atomic_store_n(&M->msg_tail, t + 1, __ATOMIC_RELEASE);
}
static uint32_t cpos(void){ return (uint32_t)(g_cx * 65535.0f) | (uint32_t)(g_cy * 65535.0f) << 16; }
static int g_btn;
static void move_to(float x, float y){
    g_cx = x < 0 ? 0 : x > 0.9999f ? 0.9999f : x; g_cy = y < 0 ? 0 : y > 0.9999f ? 0.9999f : y; g_moved = g_now;
    M->mx = (int)(g_cx * 65535.0f); M->my = (int)(g_cy * 65535.0f); msg(0x200, g_btn ? 1 : 0, cpos());
}
static void mouse(int down){ if (down == g_btn) return; g_btn = down; msg(down ? 0x201 : 0x202, down ? 1 : 0, cpos()); }
static const struct { const char *n; uint8_t dik, vk; char ch; } K[] = { { "esc", 0x01, 0x1B, 27 }, { "enter", 0x1C, 0x0D, 13 }, { "space", 0x39, 0x20, ' ' }, { "back", 0x0E, 0x08, 8 },
    { "up", 0xC8, 0x26, 0 }, { "down", 0xD0, 0x28, 0 }, { "left", 0xCB, 0x25, 0 }, { "right", 0xCD, 0x27, 0 } };
enum { K_ESC, K_ENTER, K_SPACE, K_BACK, K_UP, K_DOWN, K_LEFT, K_RIGHT };
static void key(int k, int down){
    static uint32_t seq; const uint8_t sc = K[k].dik, v = K[k].vk;
    if ((M->dik[sc] != 0) == down) return;
    const int32_t t = M->key_tail;
    if (t - __atomic_load_n(&M->key_head, __ATOMIC_ACQUIRE) < 256){ M->keys[t & 255] = (Key){ sc, down ? 0x80u : 0u, (uint32_t)g_now, ++seq }; __atomic_store_n(&M->key_tail, t + 1, __ATOMIC_RELEASE); }
    M->dik[sc] = down ? 0x80 : 0; M->vk[v] = down ? 1 : 0;
    const uint32_t l = 1u | (uint32_t)(sc & 0x7F) << 16 | (sc & 0x80 ? 1u << 24 : 0) | (down ? 0 : 3u << 30);
    msg(down ? 0x100 : 0x101, v, l); if (down && K[k].ch) msg(0x102, (uint8_t)K[k].ch, l);
}
/* what happens a little later: clicks must be held as long as a hand would */
enum { L_MOVE, L_DOWN, L_UP, L_KEYDOWN, L_KEYUP };
static struct { double at; int what; float x, y; } g_later[32]; static int g_nlater;
static void later(double ms, int what, float x, float y){ if (g_nlater < 32) g_later[g_nlater++] = (typeof(g_later[0])){ g_now + ms, what, x, y }; }
static void run_later(void){
    while (g_nlater && g_now >= g_later[0].at){
        const typeof(g_later[0]) e = g_later[0]; memmove(g_later, g_later + 1, (size_t)--g_nlater * sizeof g_later[0]);
        switch (e.what){ case L_MOVE: move_to(e.x, e.y); break; case L_DOWN: mouse(1); break; case L_UP: mouse(0); break; case L_KEYDOWN: key((int)e.x, 1); break; case L_KEYUP: key((int)e.x, 0); break; }
    }
}
static void click(float x, float y){ move_to(x, y); later(80, L_DOWN, 0, 0); later(200, L_UP, 0, 0); }
static void tap_key(int k){ later(0, L_KEYDOWN, (float)k, 0); later(150, L_KEYUP, (float)k, 0); }

/* ---- the game's widgets (web/src/focus-page.ts) ----
 * Read through the kernel: a list may change under us, and a stale pointer must answer 0, not fault. */
static int g_memfd = -1; static off_t g_memoff;      /* NFS5_MEMOFF: a test under qemu, whose guest addresses are not the process's */
static int rd(uint32_t a, void *o, size_t n){ if (a >= 0x10000u && a < 0x80000000u && pread(g_memfd, o, n, (off_t)a + g_memoff) == (ssize_t)n) return 1; memset(o, 0, n); return 0; }
static uint32_t u4(uint32_t a){ uint32_t v; rd(a, &v, 4); return v; }
static int32_t i4(uint32_t a){ return (int32_t)u4(a); }
static uint8_t u1(uint32_t a){ uint8_t v; rd(a, &v, 1); return v; }
static float f4(uint32_t a){ float v; rd(a, &v, 4); return v; }
enum { W_BUTTON, W_CONTROL, W_TAB, W_INPUT, W_PORTRAIT, W_COMBO, W_COLOR, W_LIST, W_SLIDER, W_BINDING };
typedef struct { uint32_t id; int kind; float x, y, w, h, vx; char cmd[32]; int expanded, own_key, count, value; float thumb; } Item;
typedef struct { uint32_t window; int n, space, is_race; Item it[160]; } Page;
static Page P;
static const struct { uint32_t vt; int kind; } KINDS[] = { { 0x5b5d10, W_BUTTON }, { 0x5b60ac, W_INPUT }, { 0x5b64b0, W_PORTRAIT }, { 0x5b5c24, W_COMBO }, { 0x5b5ba8, W_COLOR }, { 0x5b611c, W_LIST },
    { 0x5b5d80, W_BUTTON }, { 0x5b59e4, W_INPUT }, { 0x5b5ac8, W_INPUT }, { 0x5b5b38, W_CONTROL }, { 0x5b5ed0, W_TAB }, { 0x5b667c, W_CONTROL }, { 0x5b5798, W_CONTROL }, { 0x5b5808, W_BUTTON },
    { 0x5b5970, W_CONTROL }, { 0x5b5e60, W_SLIDER }, { 0x5bac84, W_BINDING }, { 0x5b5fc4, W_SLIDER }, { 0x5b8ce4, W_BUTTON }, { 0x5b6278, W_BUTTON }, { 0x5b7e0c, W_CONTROL } };
static Item *add(uint32_t id, int kind, float x, float y, float w, float h){
    if (P.n >= 160 || !(w > 0 && h > 0) || x < 0 || y < 0 || x + w > 640.5f || y + h > 480.5f) return NULL;
    Item *t = &P.it[P.n++]; memset(t, 0, sizeof *t); t->id = id; t->kind = kind; t->x = x; t->y = y; t->w = w; t->h = h; t->vx = -1; t->thumb = -1; return t;
}
static int read_dialog(void){
    const uint32_t list = u4(0x0069a05c), b0 = u4(list), e0 = u4(list + 4);
    if (!list || e0 <= b0 || e0 - b0 > 256) return 0;
    for (uint32_t e = e0 - 4; e >= b0; e -= 4){
        const uint32_t d = u4(e); if (!u1(d + 0xd8) || u4(d + 0xdc) != 0xff) continue;
        const uint32_t v = u4(d + 0xd4), cb = u4(v), ce = u4(v + 4); if (ce < cb || ce - cb > 64) return 0;
        int neg = -1, last = -1, nb = 0; P.window = d;
        for (uint32_t c = cb; c < ce; c += 4){
            const uint32_t b = u4(c); if (u4(b) != 0x005ba108u) continue;
            if (!add(b, W_BUTTON, (float)(i4(b + 0xdc) + i4(b + 0xd4)), (float)(i4(b + 0xe0) + i4(b + 0xd8)), f4(b + 0xe4), f4(b + 0xe8))) continue;
            last = P.n - 1; nb++; const int32_t tx = i4(b + 0xf0); if (tx == 0x2bf || tx == 0x2bd || tx == 30142) neg = last;
        }
        if (neg < 0 && nb >= 1 && nb <= 2) neg = last;
        if (neg >= 0) strcpy(P.it[neg].cmd, "GOBACK");
        return 1;
    }
    return 0;
}
static void collect(uint32_t owner, int px, int py, int depth){
    const uint32_t v = u4(owner + 0x10c), b = u4(v), e = u4(v + 4), org = u4(owner + 0xe0);
    if (depth > 8 || !v || e < b || e - b > 4096 || !org) return;
    const int ox = px + i4(org + 0x38), oy = py + i4(org + 0x3c);
    for (uint32_t p = b; p < e; p += 4){
        const uint32_t o = u4(p); uint32_t w[0x114 / 4]; if (!rd(o, w, sizeof w)) continue;
        const uint32_t vt = w[0], fl = w[0x10c / 4], pos = w[0xe0 / 4]; if (fl & 0x30 || !pos) continue;
        const int bx = ox + i4(pos + 0x38), by = oy + i4(pos + 0x3c);
        if (vt == 0x005b6358u || vt == 0x005b6600u){ collect(u4(o + 0x14c), bx, by, depth + 1); continue; }
        int kind = -1; for (size_t i = 0; i < sizeof KINDS / sizeof *KINDS; i++) if (KINDS[i].vt == vt) kind = KINDS[i].kind;
        if (kind < 0) continue;
        int count = 0, value = 0; float thumb = -1;
        if (vt == 0x005b5fc4u){ const uint32_t m = u4(o + 0x144), ac = u4(m + 0xd8), th = u4(m + 0xec); if (u4(m) != 0x005b6764u || u4(ac) != 0x005b502cu) continue; count = i4(ac + 0x14); value = i4(ac + 0x18); thumb = (float)i4(th + 0x38); }
        else if (kind == W_SLIDER){ const uint32_t ac = u4(o + 0x154); if (!u4(o + 0x150) || u4(ac) != 0x005b502cu || u1(ac + 0x1d)) continue; count = i4(ac + 0x14); value = i4(ac + 0x18); }
        if (kind == W_SLIDER && (count < 2 || value < 0 || value >= count)) continue;
        const int f8 = (int)w[0xf8 / 4], fc = (int)w[0xfc / 4];
        Item *t = add(o, kind, (float)(bx + f8), (float)(by + fc), (float)((int)w[0x100 / 4] - f8), (float)((int)w[0x104 / 4] - fc)); if (!t) continue;
        t->count = count; t->value = value; if (thumb >= 0) t->thumb = t->x + thumb;
        if (kind == W_BUTTON && vt != 0x5b8ce4 && vt != 0x5b6278 && vt != 0x5b5808){ const uint32_t at = u4(o + 0x148), s = u4(at + 0x3c), z = u4(at + 0x40); if (z > s && z - s < 32) rd(s, t->cmd, z - s); }
        if (kind == W_COMBO){ const int lb = i4(o + 0x1f0); if (lb > 0 && lb < t->w - 4) t->vx = t->x + (float)lb; }
        t->expanded = (kind == W_COMBO || kind == W_COLOR) && (fl & 0x40);
    }
}
static int read_front(void){
    if (read_dialog()) return 1;
    const uint32_t fe = u4(0x0065b928u), ly = u4(fe + 0xd8), a = u4(ly), b = u4(ly + 4);
    if (!fe || !ly || b <= a || b - a > 32) return 0;
    const uint32_t l = u4(b - 4), w = u4(l); if (!w || u4(l + 4)) return 0;
    P.window = w; collect(w, 0, 0, 0); if (b - a == 4) collect(u4(fe + 0xdc), 0, 0, 0);
    return 1;
}
static int read_race(void){
    const uint32_t W = u4(0x00619784u), H = u4(0x00619788u), v = u4(0x0060c9c4u), rp = u4(0x0060ca58u); if (W < 320 || W > 8192 || H < 240 || H > 8192) return 0;
    const uint32_t b = u4(v), e = u4(v + 4); uint32_t pg = 0; if (v && e > b && e - b <= 64) pg = u4(b); if (pg && !u4(pg + 0xc)) pg = 0;
    const int over = i4(0x00657424u) == 2 && rp; if (!pg && !over) return 0;
    const uint32_t vw = u4(0x006c1f00u), vh = u4(0x006c1f04u); const float hw = vw >= 320 && vw <= W ? vw : W, hh = vh >= 240 && vh <= H ? vh : H, sc = H / hh;
    #define PLACE(x, y, w, h, id, kd) ({ const float c_ = ((x) + (w) / 2.f) / hw, sd = c_ < 1 / 3.f ? 0 : c_ > 2 / 3.f ? 1 : 0.5f; add(id, kd, ((x) * sc + (W - hw * sc) * sd) * 640 / W, (y) * sc * 480 / H, (w) * sc * 640 / W, (h) * sc * 480 / H); })
    P.window = pg ? pg : rp; P.is_race = 1; const uint32_t vt = pg ? u4(pg) : 0;
    static const uint32_t sp[] = { 0x5b2a40, 0x5b2e60, 0x5b32b0, 0x5b3210, 0x5b2bfc, 0x5b2c88 }; for (int i = 0; i < 6; i++) if (vt == sp[i]) P.space = 1;
    if (pg) for (uint32_t o = 0x10; o < 0x200; o += 4){
        const uint32_t q = u4(pg + o); if (!q || u4(q) != 0x005b2904u || !u1(q + 0x103)) continue;
        int dup = 0; for (int i = 0; i < P.n; i++) dup |= P.it[i].id == q; if (dup) continue;
        Item *t = PLACE(i4(q + 4), i4(q + 8), i4(q + 12), i4(q + 16), q, W_BUTTON); if (!t) continue;
        if ((vt == 0x5b2d54 && o == 0x120) || (vt == 0x5b3554 && o == 0x12c) || ((vt == 0x5b2b0c || vt == 0x5b2f8c) && o == 0x128)) strcpy(t->cmd, "GOBACK");
    }
    if (over && (!pg || P.space)){ const int sw = i4(0x005b2ef0u), sh = i4(0x005b2ef4u);
        for (uint32_t o = 0x12c; o <= 0x15c; o += 8){ const int x = i4(rp + o), y = i4(rp + o + 4); if (x > 0 && y > 0 && sw > 0 && sh > 0) PLACE(x, y, sw, sh, rp + o, W_BUTTON); } }
    return 1;
}
static int page_read(int mode){ memset(&P, 0, offsetof(Page, it)); return mode == 0 ? read_front() : mode == 1 ? read_race() : 0; }
static int under(void){      /* the item under the cursor; a tab covers the ones after it */
    const float x = g_cx * 640, y = g_cy * 480; int best = -1; float area = 1e9f;
    for (int i = 0; i < P.n; i++){ const Item *t = &P.it[i]; if (x >= t->x && x < t->x + t->w && y >= t->y && y < t->y + t->h && t->w * t->h < area){ area = t->w * t->h; best = i; } }
    return best;
}
static void point_of(const Item *t, float *x, float *y){
    *x = t->vx > 0 ? (t->vx + t->x + t->w) / 2 : t->x + t->w / 2; *y = t->y + t->h / 2;
    if (t->kind != W_TAB) return;
    float best = 1e9f, cx = *x;
    for (int n = 1; n < 20; n++){ const float px = t->x + t->w * n / 20; int cov = 0;
        for (const Item *q = P.it; q < t; q++) if (q->kind == W_TAB && px >= q->x && px < q->x + q->w && *y >= q->y && *y < q->y + q->h) cov = 1;
        if (!cov && fabsf(px - cx) < best){ best = fabsf(px - cx); *x = px; } }
}
static int next_item(int cur, int dx, int dy){
    float sx, sy, sw = 0, sh = 0, x0 = g_cx * 640, y0 = g_cy * 480; if (cur >= 0){ const Item *s = &P.it[cur]; x0 = s->x; y0 = s->y; sw = s->w; sh = s->h; } sx = x0 + sw / 2; sy = y0 + sh / 2;
    int best = -1; float bs = 1e9f;
    for (int i = 0; i < P.n; i++){ if (i == cur) continue; const Item *t = &P.it[i];
        const float ex = t->x + t->w / 2 - sx, ey = t->y + t->h / 2 - sy, fw = dx ? ex * dx : ey * dy, side = fabsf(dx ? ey : ex); if (fw <= 0.5f) continue;
        const float a0 = dx ? y0 : x0, a1 = a0 + (dx ? sh : sw), b0 = dx ? t->y : t->x, b1 = b0 + (dx ? t->h : t->w), gap = fmaxf(0, fmaxf(a0, b0) - fminf(a1, b1)), sc = fw + side * 0.5f + gap * 2;
        if (sc < bs){ bs = sc; best = i; } }
    return best;
}
/* the rows of an open combo or a list box: 1 = the step was one in the list */
static int row_step(const Item *t, int dy){
    const uint32_t o = t->id, ac = u4(o + 0x144), avt = u4(ac), code = u4(avt + 0x68); const int list = t->kind == W_LIST;
    const float top = list ? t->y : t->y + t->h, h = list ? t->h : (float)i4(o + 0x1c4); if (h <= 0 || h > 480) return 0;
    float rh = u1(code) == 0xb8 ? (float)i4(code + 1) : 14; if (!(rh > 0 && rh < 64)) rh = 14;
    const float x = t->vx > 0 ? (t->vx + t->x + t->w) / 2 : t->x + t->w * 0.4f, y = g_cy * 480;
    const uint32_t sa = u4(o + 0x1bc); const int first = u4(u4(sa) + 0x28) == 0x004bc4b0u ? i4(sa + 0x18) : 0, sel = u4(avt + 0x28) == 0x004bc4b0u ? i4(ac + 0x18) : -1;
    const int count = u4(avt + 0x24) == 0x004bc4a0u ? i4(ac + 0x14) : -1;
    if (fabsf(g_cx * 640 - x) > 1.5f || y < top || y >= top + h){ const int at = sel >= first && sel < first + (int)(h / rh) ? sel - first : 0; move_to(x / 640, (top + (at + 0.5f) * rh) / 480); return 1; }
    const float ny = y + dy * rh;
    if (ny >= top && ny < top + h){ const int row = first + (int)((ny - top) / rh); if (count >= 0 && row >= count) return !list; move_to(x / 640, ny / 480); return 1; }
    if (u1(o + 0x1dc)){                                   /* its scroll bar's arrow, then back to the row */
        const uint32_t s = u4(o + 0x1b8), a = dy > 0 ? 0x11c : 0x12c; const float ax = (float)i4(s + a), ay = (float)i4(s + a + 4), aw = (float)i4(s + a + 8), ah = (float)i4(s + a + 12);
        const int more = dy > 0 ? count < 0 || first + (int)(h / rh) < count : first > 0;
        if (more && aw > 0 && aw < 64 && ah > 0 && ah < 64){ click((ax + aw / 2) / 640, (ay + ah / 2) / 480); later(260, L_MOVE, x / 640, y / 480); return 1; }
    }
    return !list;
}
static void slider_step(const Item *t, int d){
    const int want = t->value + d; if (want < 0 || want >= t->count) return;
    const float y = (t->y + t->h / 2) / 480;
    if (t->thumb < 0){ click((t->x + (want + 0.5f) * t->w / t->count) / 640, y); return; }
    const float of = t->thumb - t->x, tw = t->value > 0 ? fmaxf(4, t->w - of * (t->count - 1) / t->value) : t->w * 0.155f, cell = fmaxf(1, (t->w - tw) / (t->count - 1)), x0 = t->thumb + fminf(4, tw / 2);
    move_to(x0 / 640, y); later(60, L_DOWN, 0, 0); later(120, L_MOVE, (x0 + d * 1.5f * cell) / 640, y); later(180, L_UP, 0, 0);
}
static void menu_dir(int mode, int dx, int dy){
    if (g_nlater) return;
    if (!page_read(mode)){ const int k = dx < 0 ? K_LEFT : dx > 0 ? K_RIGHT : dy < 0 ? K_UP : K_DOWN; tap_key(k); return; }
    for (int i = 0; i < P.n; i++) if (P.it[i].expanded && !u1(0x0065b710u)){ if (dy) row_step(&P.it[i], dy); return; }
    const int c = under();
    if (c >= 0 && P.it[c].kind == W_SLIDER && dx){ slider_step(&P.it[c], dx); return; }
    if (c >= 0 && P.it[c].kind == W_LIST && dy && row_step(&P.it[c], dy)) return;
    int n = next_item(c, dx, dy);
    if (n < 0 && c < 0){ float bd = 1e9f; for (int i = 0; i < P.n; i++){ const float d = hypotf(P.it[i].x + P.it[i].w / 2 - g_cx * 640, P.it[i].y + P.it[i].h / 2 - g_cy * 480); if (d < bd){ bd = d; n = i; } } }   /* off every control: onto the nearest */
    if (n < 0) return;
    if (P.it[n].kind == W_LIST){ row_step(&P.it[n], 1); return; }
    float x, y; point_of(&P.it[n], &x, &y); move_to(x / 640, y / 480);
}
static double g_down_at; static int g_a_space;
static void menu_a(int mode, int down){
    if (!down){ if (g_a_space){ g_a_space = 0; key(K_SPACE, 0); return; } if (!g_btn) return; const double held = g_now - g_down_at; if (held < 120) later(120 - held, L_UP, 0, 0); else mouse(0); return; }
    if (g_nlater) return;
    const int ok = page_read(mode), c = ok ? under() : -1;
    if (ok && P.space && c < 0){ g_a_space = 1; key(K_SPACE, 1); return; }
    if (!ok && mode == 0 && !u4(0x0065b928u)){ tap_key(K_ENTER); }
    g_down_at = g_now; mouse(1);
    if (c >= 0 && P.it[c].kind == W_INPUT) kb_show(1, P.it[c].y > 230);
}
/* Select + R3: the keyboard for the page's text field, wherever the cursor is */
static void keyboard_toggle(int mode){
    if (kb_open()){ kb_show(0, 0); return; }
    if (g_nlater || !page_read(mode)) return;
    int c = under(); if (c < 0 || P.it[c].kind != W_INPUT) for (c = 0; c < P.n && P.it[c].kind != W_INPUT; c++) ;
    if (c >= P.n) return;                          /* nothing to write in here */
    float x, y; point_of(&P.it[c], &x, &y); click(x / 640, y / 480); kb_show(1, P.it[c].y > 230);
}
static void menu_b(int mode, int raw){
    if (g_nlater) return;
    if (raw && mode == 0 && page_read(0)) for (int i = 0; i < P.n; i++) if (!strcmp(P.it[i].cmd, "PLAYGAME")){ click((P.it[i].x + P.it[i].w / 2) / 640, (P.it[i].y + P.it[i].h / 2) / 480); return; }
    if (!raw && page_read(mode)){
        for (int i = 0; i < P.n; i++) if (P.it[i].expanded && !u1(0x0065b710u)){ float x, y; point_of(&P.it[i], &x, &y); click(x / 640, y / 480); return; }
        const Item *b = NULL; for (int i = 0; i < P.n && !b; i++) if (!strncmp(P.it[i].cmd, "GOBACK", 6) || !strcmp(P.it[i].cmd, "CANCELCREATEPLAYER")) b = &P.it[i];
        for (int i = 0; i < P.n && !b; i++) if (!strcmp(P.it[i].cmd, "SETNAMETHENBACK")) b = &P.it[i];
        if (!b && P.n == 1 && P.it[0].kind == W_BUTTON && mode == 0) b = &P.it[0];
        if (b){ float x, y; point_of(b, &x, &y); click(x / 640, y / 480); return; }
        if (P.is_race && u4(P.window) == 0x005b2bfcu){ tap_key(K_SPACE); return; }
    }
    tap_key(K_ESC);
}

/* ---- the pad ---- */
enum { B_A, B_B, B_X, B_Y, B_L1, B_R1, B_L3, B_R3, B_SELECT, B_START, B_UP, B_DOWN, B_LEFT, B_RIGHT, B_L2, B_R2, B_N };
static const char *BN[B_N] = { "a", "b", "x", "y", "l1", "r1", "l3", "r3", "select", "start", "up", "down", "left", "right", "l2", "r2" };
static SDL_GameController *g_pad; static int g_nintendo, g_pipe = -1; static double g_fake[B_N], g_fakestick[2], g_fakestick_till;
static void pad_open(void){
    if (g_pad) return;
    for (int i = 0; i < SDL_NumJoysticks(); i++) if (SDL_IsGameController(i) && (g_pad = SDL_GameControllerOpen(i))){ fprintf(stderr, "[input] pad: %s\n", SDL_GameControllerName(g_pad)); return; }
}
void input_init(void){
    const char *e = getenv("NFS5_BUTTONS"); g_nintendo = e && !strcmp(e, "nintendo");
    g_memfd = open("/proc/self/mem", O_RDONLY | O_CLOEXEC); { const char *mo = getenv("NFS5_MEMOFF"); if (mo) g_memoff = (off_t)strtoull(mo, NULL, 0); }
    e = getenv("NFS5_INPUTPIPE"); if (e && *e){ mkfifo(e, 0600); g_pipe = open(e, O_RDWR | O_NONBLOCK | O_CLOEXEC); }
    pad_open(); if (!g_pad) fprintf(stderr, "[input] no pad yet\n");
}
static void pipe_read(void){
    static char l[128]; static int n; char c; char w[32]; float a, b;
    while (g_pipe >= 0 && read(g_pipe, &c, 1) == 1){
        if (c != '\n'){ if (n < 126) l[n++] = c; continue; }
        l[n] = 0; n = 0;
        if (sscanf(l, "at %f %f", &a, &b) == 2) move_to(a / 640, b / 480);
        else if (!strncmp(l, "shot", 4)) raise(SIGUSR1);
        else if (!strncmp(l, "screen", 6)){ extern volatile int g_screen_shot; g_screen_shot = 1; }
        else if (!strncmp(l, "netdrop", 7)) net_test_drop();
        else if (!strncmp(l, "netmute", 7)) net_test_mute();
        else if (!strncmp(l, "page", 4)){ const int ok = page_read(M->pad_mode); fprintf(stderr, "[page] mode %d ok %d window %08x (%08x), %d items, cursor %.0f %.0f\n", M->pad_mode, ok, P.window, u4(P.window), P.n, g_cx * 640, g_cy * 480);
            for (int i = 0; i < P.n; i++) fprintf(stderr, "  %d kind %d  %.0f,%.0f %.0fx%.0f %s%s\n", i, P.it[i].kind, P.it[i].x, P.it[i].y, P.it[i].w, P.it[i].h, P.it[i].cmd, P.it[i].expanded ? " open" : ""); }
        else if (sscanf(l, "stick %f %f", &a, &b) == 2){ g_fakestick[0] = a; g_fakestick_till = g_now + b; }
        else if (sscanf(l, "%31s %f", w, &a) == 2) for (int i = 0; i < B_N; i++) if (!strcmp(w, BN[i])) g_fake[i] = g_now + a;
    }
}
static int g_deaf;                                 /* the port's menu has the pad: the game sees one that nobody touches */
static float axis(SDL_GameControllerAxis a){ return g_pad ? SDL_GameControllerGetAxis(g_pad, a) / 32767.0f : 0; }
static float ax(SDL_GameControllerAxis a){ return g_pad && !g_deaf ? SDL_GameControllerGetAxis(g_pad, a) / 32767.0f : 0; }
static void stick(float *x, float *y, float dead){ const float m = hypotf(*x, *y); if (m <= dead){ *x = *y = 0; return; } const float k = fminf(1, (m - dead) / (1 - dead)) / m; *x *= k; *y *= k; }
static int g_mode = -1;
void input_overlay(int *show, float *x, float *y){ *show = M && g_mode != 2 && g_mode >= 0 && g_now - g_moved < 20000; *x = g_cx; *y = g_cy; }
static void leave(void){ fprintf(stderr, "[input] leaving\n"); pm_save(); net_bye(); lifecycle_drain_writes(3.0); _exit(0); }
/* the port's menu: the pad's real buttons in, what the game may see of them out */
static uint32_t port_menu(uint32_t bits, uint32_t *latched, int mode){
    static uint32_t prev; static double rep; static int paused; static float sy;
    const uint32_t press = bits & ~prev; prev = bits; const int was = pm_open();
    if (bits >> B_SELECT & 1 && press >> B_X & 1) pm_toggle();
    else if (was){
        const float y = axis(SDL_CONTROLLER_AXIS_LEFTY), h = fabsf(sy) > 0.4f ? 0.4f : 0.6f; const int now_y = y > h ? 1 : y < -h ? -1 : 0, old_y = sy > 0.4f ? 1 : sy < -0.4f ? -1 : 0; sy = now_y ? y : 0;
        int dy = (int)(press >> B_DOWN & 1) - (int)(press >> B_UP & 1), dx = (int)(press >> B_RIGHT & 1) - (int)(press >> B_LEFT & 1);
        if (now_y && now_y != old_y) dy = now_y;
        if (dy) rep = g_now + 400; else if (g_now >= rep && (bits >> B_DOWN & 1 || bits >> B_UP & 1 || now_y)){ rep = g_now + 150; dy = bits >> B_DOWN & 1 || now_y > 0 ? 1 : -1; }
        if (pm_key(dx, dy, press >> B_A & 1, press >> B_B & 1)) leave();
    }
    /* the race's clock (runtime/pu_interp.c SIM_STEP_COUNT) moves: while a track loads, the pause key gives the race up */
    static uint32_t clock_was; static double clock_at; const uint32_t clock_now = *(volatile uint32_t *)(uintptr_t)0x00606AC4u;
    if (clock_now != clock_was){ clock_was = clock_now; clock_at = clock_now ? g_now : 0; }
    if (pm_open() && !was){ paused = mode == 2 && !net_playing() && clock_at > 0 && g_now - clock_at < 300; if (paused) tap_key(K_ESC); }          /* a race alone waits; one with others goes on */
    if (!pm_open() && was){ if (paused && mode == 1) menu_b(mode, 0); paused = 0; *latched |= bits; }
    g_deaf = pm_open(); return g_deaf ? 0 : bits;
}
void input_tick(double now){
    static uint32_t prev, latched; static double last, rep[4]; static int quit; static int rumble; static float wheel;
    SDL_Event ev;
    while (SDL_PollEvent(&ev)){
        if (ev.type == SDL_CONTROLLERDEVICEADDED) pad_open();
        else if (ev.type == SDL_CONTROLLERDEVICEREMOVED && g_pad && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(g_pad)) == ev.cdevice.which){ SDL_GameControllerClose(g_pad); g_pad = NULL; pad_open(); }
        else if (ev.type == SDL_QUIT) quit = 1;
    }
    const double dt = fmin(0.1, (now - last) / 1000); last = g_now = now;
    M = __atomic_load_n(&g_host_block[3], __ATOMIC_ACQUIRE);
    uint32_t bits = 0;
    if (g_pad){
        static const int sb[14] = { SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
            SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK, SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT };
        for (int i = 0; i < 14; i++) if (SDL_GameControllerGetButton(g_pad, sb[g_nintendo && i < 2 ? 1 - i : i])) bits |= 1u << i;
    }
    if (g_pipe >= 0 && M) pipe_read();
    float l2 = fmaxf(0, ax(SDL_CONTROLLER_AXIS_TRIGGERLEFT)), r2 = fmaxf(0, ax(SDL_CONTROLLER_AXIS_TRIGGERRIGHT));
    for (int i = 0; i < B_N; i++) if (now < g_fake[i]) bits |= 1u << i;
    if (bits >> B_L2 & 1) l2 = 1; if (bits >> B_R2 & 1) r2 = 1;
    #define ON(b) (bits >> (b) & 1)
    /* out of the game: Select + Start, at any time */
    if (quit || (ON(B_SELECT) && ON(B_START))) leave();
    if (!M) return;
    const int mode = M->pad_mode == 2 ? 2 : M->pad_mode == 1 ? 1 : 0;
    if (mode != g_mode){ g_mode = mode; latched = bits; kb_show(0, 0); g_nlater = 0; mouse(0); for (int k = 0; k < 8; k++) key(k, 0); g_a_space = 0; if (mode != 2) move_to(g_cx, g_cy); }   /* the A of a menu is not the camera of the race */
    const uint32_t raw = bits; latched &= bits; bits &= ~latched;
    bits = port_menu(raw, &latched, mode) & ~latched;
    if (g_deaf) l2 = r2 = 0;
    /* Select alone counts when it is let go: with X or Start it was not meant for the car */
    static int sel; static double reset_till;
    static uint32_t kb_was; const uint32_t kb_new = raw & ~kb_was; kb_was = raw;
    if (raw >> B_SELECT & 1){ if (!sel) sel = 1; if (raw & (1u << B_X | 1u << B_START) || g_deaf) sel = 2; bits &= ~(1u << B_X); if (raw >> B_X & 1) latched |= 1u << B_X; }
    else { if (sel == 1 && mode == 2) reset_till = now + 150; sel = 0; }
    if (raw >> B_SELECT & 1 && kb_new >> B_R3 & 1 && !g_deaf && mode != 2 && !net_code_active()){ keyboard_toggle(mode); latched |= 1u << B_R3; bits &= ~(1u << B_R3); }
    const uint32_t press = bits & ~prev, up = prev & ~bits; prev = bits;
    run_later();
    float lx = ax(SDL_CONTROLLER_AXIS_LEFTX), ly = ax(SDL_CONTROLLER_AXIS_LEFTY); if (now < g_fakestick_till) lx = (float)g_fakestick[0];
    if (mode == 2){
        float s = 0; const float al = fabsf(lx), dead = 0.10f; if (al > dead) s = copysignf(fminf(1, (al - dead) / (1 - dead)), lx);
        int digital = 0; if (ON(B_LEFT) != ON(B_RIGHT) && al < 0.5f){ s = ON(B_LEFT) ? -1 : 1; digital = 1; }
        uint32_t a = 0; const float rx = ax(SDL_CONTROLLER_AXIS_RIGHTX);
        #define ACT(b, n) if (ON(b)) a |= 1u << (n)
        ACT(g_nintendo ? B_B : B_A, ACT_HAND); ACT(g_nintendo ? B_A : B_B, ACT_CAMERA);      /* the lower button and the right one, whichever chooses in the menus */
        ACT(B_Y, ACT_BACK); ACT(B_X, ACT_LIGHTS); ACT(B_L1, ACT_DOWN); ACT(B_R1, ACT_UP); ACT(B_L3, ACT_HORN); ACT(B_R3, ACT_HUD); ACT(B_UP, ACT_MAP); ACT(B_DOWN, ACT_MIRROR);
        if (rx < -0.5f) a |= 1u << ACT_LEFT; if (rx > 0.5f) a |= 1u << ACT_RIGHT;
        if (now < reset_till) a |= 1u << ACT_RESET;
        M->ctl_act = a; M->ctl_steer = s; M->ctl_gas = r2 <= 0.05f ? 0 : (r2 - 0.05f) / 0.95f; M->ctl_brake = l2 <= 0.05f ? 0 : (l2 - 0.05f) / 0.95f;
        M->ctl_clutch = 0; M->ctl_gear = -1; M->ctl_digital = digital; __atomic_store_n(&M->ctl_on, 1, __ATOMIC_RELEASE);
        if (press >> B_START & 1 && !ON(B_SELECT)) tap_key(K_ESC);
    } else {
        M->ctl_act = 0; M->ctl_steer = M->ctl_gas = M->ctl_brake = 0; M->ctl_gear = -1;
        /* the first page: what we said of the cursor before the game listened is lost, so it starts on the button that goes on */
        static int placed, was_y; static double look;
        if (!placed && mode == 0 && now >= look && !g_nlater){
            look = now + 150; int c = -1;
            if (page_read(0)){ for (int i = 0; i < P.n; i++) if (!strcmp(P.it[i].cmd, "SETNAMETHENBACK")) c = i; for (int i = 0; i < P.n && c < 0; i++) if (!strcmp(P.it[i].cmd, "CREATEPLAYERENTER")) c = i; }
            const int y = c < 0 ? 0 : (int)P.it[c].y + 1; if (y && y == was_y){ float x, yy; point_of(&P.it[c], &x, &yy); move_to(x / 640, yy / 480); placed = 1; } was_y = y;
        }
        if (net_code_active()){                                        /* a private lobby's two letters */
            const int dx = (press >> B_RIGHT & 1) - (int)(press >> B_LEFT & 1), dy = (press >> B_DOWN & 1) - (int)(press >> B_UP & 1);
            if (dx || dy) net_code_key(dx, dy);
            if (press >> B_A & 1) net_code_done(1); else if (press >> B_B & 1) net_code_done(0);
            return;
        }
        if (kb_open()){                                                /* the field behind it gets what is chosen */
            static double krep; static int kx, ky;
            int dx = (int)(ON(B_RIGHT)) - (int)(ON(B_LEFT)), dy = (int)(ON(B_DOWN)) - (int)(ON(B_UP));
            if (!dx && !dy){ dx = lx > 0.6f ? 1 : lx < -0.6f ? -1 : 0; dy = ly > 0.6f ? 1 : ly < -0.6f ? -1 : 0; if (dx && dy){ if (fabsf(lx) > fabsf(ly)) dy = 0; else dx = 0; } }
            const int fresh = dx != kx || dy != ky; kx = dx; ky = dy;
            if (fresh) krep = now + 400; else if (now >= krep) krep = now + 120; else dx = dy = 0;
            if (up >> B_A & 1) menu_a(mode, 0);                        /* the click that opened it is let go */
            if (g_nlater || g_btn) return;
            const int k = kb_key(dx, dy, press >> B_A & 1, press >> B_B & 1, press >> B_Y & 1, press >> B_L1 & 1);
            if (k == 8){ key(K_BACK, 1); key(K_BACK, 0); } else if (k > 8) msg(0x102, (uint32_t)k, 1);
            if (k == 1 || (press >> B_START & 1 && !ON(B_SELECT))) kb_show(0, 0);
            return;
        }
        static const int dir[4][3] = { { B_UP, 0, -1 }, { B_DOWN, 0, 1 }, { B_LEFT, -1, 0 }, { B_RIGHT, 1, 0 } };
        for (int i = 0; i < 4; i++) if (ON(dir[i][0]) && (press >> dir[i][0] & 1 || now >= rep[i])){ rep[i] = now + (press >> dir[i][0] & 1 ? 400 : 110); menu_dir(mode, dir[i][1], dir[i][2]); }
        if (press >> B_A & 1) menu_a(mode, 1); if (up >> B_A & 1) menu_a(mode, 0);
        if (press >> B_B & 1) menu_b(mode, 0); if (press >> B_START & 1 && !ON(B_SELECT)) menu_b(mode, 1);
        stick(&lx, &ly, 0.12f);
        if ((lx || ly) && !g_nlater){ const float m = hypotf(lx, ly), sp = 1.2f * powf(m, 1.8f) * (float)dt / m; move_to(g_cx + lx * sp * 0.75f, g_cy + ly * sp); }
        float rx = 0, ry = ax(SDL_CONTROLLER_AXIS_RIGHTY); stick(&rx, &ry, 0.15f); wheel -= ry * 8 * (float)dt;
        const int n = (int)wheel; if (n){ wheel -= n; msg(0x20A, (uint32_t)(n * 120) << 16, cpos()); }
    }
    if (M->rumble_seq != rumble){ rumble = M->rumble_seq; if (g_pad) SDL_GameControllerRumble(g_pad, (Uint16)(fminf(1, M->rumble_low) * 65535), (Uint16)(fminf(1, M->rumble_high) * 65535), (Uint32)M->rumble_ms); }
}
