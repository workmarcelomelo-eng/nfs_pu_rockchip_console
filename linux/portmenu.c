/* The port's own menu (Select + X) and the counters over the picture: frames a second and the way to the server.
 * Everything here runs on the main thread. input_sdl.c gives it the buttons, video_gles.c the screen.
 * The choices are kept in $NFS5_SAVEDIR/port.cfg (fps=, gfx=, showfps=, showping=, server=). */
#define _GNU_SOURCE
#include <GLES3/gl3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host_sdl.h"
#include "font_menu.h"

/* ---- the choices ---- */
static const int FPS[3] = { 30, 40, 60 };
static const char *const GFX[3] = { "Baixo", "Médio", "Alto" };
static struct { int fps, gfx, showfps, showping, server; } S = { 2, 1, 0, 0, 0 };      /* server 1: the international one */
static int g_open, g_at, g_sure, g_dirty;
volatile float g_port_draw = 1.0f;              /* runtime/pu_ext.c draw_x: how far the race is drawn, 1 = the game's own */
static const struct { int height, aniso; float draw; } LEVEL[3] = { { 480, 1, 0.75f }, { 720, 2, 1.0f }, { 720, 8, 1.5f } };
int pm_open(void){ return g_open; }
int pm_fps(void){ return FPS[S.fps]; }
void pm_level(int *height, int *aniso){ *height = LEVEL[S.gfx].height; *aniso = LEVEL[S.gfx].aniso; }
static const char *file(char *b, size_t n, const char *tail){ const char *d = getenv("NFS5_SAVEDIR"); snprintf(b, n, "%s/port.cfg%s", d && *d ? d : ".", tail); return b; }
void pm_load(void){
    char p[600], l[80]; FILE *f = fopen(file(p, sizeof p, ""), "r"); int v;
    while (f && fgets(l, sizeof l, f)){
        if (sscanf(l, "fps=%d", &v) == 1){ for (int i = 0; i < 3; i++) if (FPS[i] == v) S.fps = i; }
        else if (sscanf(l, "gfx=%d", &v) == 1 && v >= 0 && v < 3) S.gfx = v;
        else if (sscanf(l, "showfps=%d", &v) == 1) S.showfps = v == 1;
        else if (sscanf(l, "showping=%d", &v) == 1) S.showping = v == 1;
        else if (sscanf(l, "server=%d", &v) == 1) S.server = v == 1;
    }
    if (f) fclose(f); g_port_draw = LEVEL[S.gfx].draw;
    net_server_set(S.server);
    fprintf(stderr, "[menu] limit %d fps, graphics %d, counters %d %d\n", FPS[S.fps], S.gfx, S.showfps, S.showping);
}
void pm_save(void){
    if (!g_dirty) return;
    char p[600], q[600]; FILE *f = fopen(file(q, sizeof q, ".tmp"), "w"); if (!f) return;
    const int ok = fprintf(f, "fps=%d\ngfx=%d\nshowfps=%d\nshowping=%d\nserver=%d\n", FPS[S.fps], S.gfx, S.showfps, S.showping, S.server) > 0;
    if (fclose(f) == 0 && ok && rename(q, file(p, sizeof p, "")) == 0) g_dirty = 0;
}

/* ---- the buttons ---- */
enum { I_FPS, I_GFX, I_SHOWFPS, I_SHOWPING, I_SERVER, I_BACK, I_QUIT, I_N };
void pm_toggle(void){ g_open = !g_open; g_at = g_sure = 0; if (!g_open) pm_save(); }
static void change(int d, int wrap){
    if (g_at == I_SERVER){ if (net_server_two()){ S.server = !S.server; g_dirty = 1; net_server_set(S.server); } return; }
    int *v = g_at == I_FPS ? &S.fps : g_at == I_GFX ? &S.gfx : g_at == I_SHOWFPS ? &S.showfps : &S.showping; const int n = g_at <= I_GFX ? 3 : 2;
    int w = *v + d; if (w < 0 || w >= n){ if (!wrap && n > 2) return; w = (w + n) % n; }
    *v = w; g_dirty = 1; g_port_draw = LEVEL[S.gfx].draw;
}
/* 1: leave the game */
int pm_key(int dx, int dy, int a, int b){
    if (dy){ g_at = (g_at + dy + I_N) % I_N; g_sure = 0; }
    if (dx && g_at <= I_SERVER) change(dx, 0);
    if (b){ if (g_sure) g_sure = 0; else pm_toggle(); return 0; }
    if (!a) return 0;
    if (g_at <= I_SERVER) change(1, 1);
    else if (g_at == I_BACK) pm_toggle();
    else if (!g_sure) g_sure = 1;
    else return 1;
    return 0;
}

/* ---- the keyboard ---- */
static const char *const KB[2][4] = { { "1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm_.!" }, { "1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM_.!" } };
enum { KB_SHIFT, KB_SPACE, KB_RUB, KB_DONE };
static int k_open, k_top, k_x, k_y, k_big;              /* the last row has four wide keys: k_x / 3, 0..9 */
int kb_open(void){ return k_open; }
void kb_show(int on, int top){ if (on && !k_open){ k_x = 0; k_y = 1; k_big = 1; } k_open = on; k_top = top; }
static int wide(int x){ return x < 2 ? KB_SHIFT : x < 5 ? KB_SPACE : x < 8 ? KB_RUB : KB_DONE; }
int kb_key(int dx, int dy, int ok, int rub, int space, int shift){
    if (dy) k_y = (k_y + dy + 5) % 5;
    if (dx && k_y < 4) k_x = (k_x + dx + 10) % 10;
    else if (dx){ static const int at[4] = { 0, 3, 6, 9 }; k_x = at[(wide(k_x) + dx + 4) % 4]; }
    if (shift) k_big = !k_big;
    if (rub) return 8;
    if (space) return ' ';
    if (!ok) return 0;
    if (k_y < 4) return KB[k_big][k_y][k_x];
    switch (wide(k_x)){ case KB_SHIFT: k_big = !k_big; return 0; case KB_SPACE: return ' '; case KB_RUB: return 8; default: return 1; }
}

/* ---- drawing: rectangles and letters in one go, on a screen 720 high ---- */
typedef struct { float x, y, u, v; uint32_t c; } V;
static V g_v[6 * 700]; static int g_n, g_rot; static float g_w;       /* the screen's width when it is 720 high */
static GLuint g_prog, g_tex, g_vao, g_vbo;
#define RGBA(r, g, b, a) ((uint32_t)(r) | (uint32_t)(g) << 8 | (uint32_t)(b) << 16 | (uint32_t)(a) << 24)
static void quad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, uint32_t c){
    if (g_n + 6 > (int)(sizeof g_v / sizeof *g_v)) return;
    const float X[4] = { x0, x1, x0, x1 }, Y[4] = { y0, y0, y1, y1 }, U[4] = { u0, u1, u0, u1 }, W[4] = { v0, v0, v1, v1 }; static const int k[6] = { 0, 1, 2, 2, 1, 3 };
    for (int i = 0; i < 6; i++){
        const float x = X[k[i]] / g_w * 2 - 1, y = 1 - Y[k[i]] / 720 * 2;
        g_v[g_n++] = (V){ g_rot == 90 ? y : g_rot == 270 ? -y : x, g_rot == 90 ? -x : g_rot == 270 ? x : y, U[k[i]] / FONT_W, W[k[i]] / FONT_H, c };
    }
}
static void box(float x, float y, float w, float h, uint32_t c){ quad(x, y, x + w, y + h, FONT_W - 1.5f, FONT_H - 0.5f, FONT_W - 1.5f, FONT_H - 0.5f, c); }      /* the corner is white: gl_make */
static int glyph(const char **s){
    const unsigned char *p = (const unsigned char *)*s; unsigned cp = *p++;
    if (cp >= 0xE0){ cp = (cp & 15) << 12 | (p[0] & 63u) << 6 | (p[1] & 63u); p += 2; } else if (cp >= 0xC0){ cp = (cp & 31) << 6 | (p[0] & 63u); p++; }
    *s = (const char *)p; for (int i = 0; i < FONT_N; i++) if (FONT_CH[i].cp == cp) return i;
    return 0;
}
static float width(const char *s, float px){ float w = 0; while (*s) w += FONT_CH[glyph(&s)].adv; return w * px / FONT_SIZE; }
/* at: 0 x is the left end, 1 the middle, 2 the right end; y the line's top */
static void text(float x, float y, float px, int at, uint32_t c, const char *s){
    const float k = px / FONT_SIZE; if (at) x -= width(s, px) * (at == 1 ? 0.5f : 1);
    while (*s){ const int i = glyph(&s); const float X = FONT_CH[i].x, Y = FONT_CH[i].y, W = FONT_CH[i].w;
        if (FONT_CH[i].cp != ' ') quad(x - 2 * k, y, x + (W - 2) * k, y + FONT_LINE * k, X, Y, X + W, Y + FONT_LINE, c);
        x += FONT_CH[i].adv * k; }
}
static void gl_make(void){
    static const char *const src[2] = {
        "#version 300 es\nlayout(location=0) in vec2 p; layout(location=1) in vec2 t; layout(location=2) in vec4 c; out vec2 uv; out mediump vec4 col; void main(){ uv = t; col = c; gl_Position = vec4(p, 0.0, 1.0); }\n",
        "#version 300 es\nprecision mediump float; uniform sampler2D tx; in highp vec2 uv; in vec4 col; out vec4 o; void main(){ o = vec4(col.rgb, col.a * texture(tx, uv).r); }\n" };
    g_prog = glCreateProgram();
    for (int i = 0; i < 2; i++){ const GLuint h = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER); glShaderSource(h, 1, &src[i], 0); glCompileShader(h); glAttachShader(g_prog, h); glDeleteShader(h); }
    glLinkProgram(g_prog); GLint ok; glGetProgramiv(g_prog, GL_LINK_STATUS, &ok); if (!ok) fprintf(stderr, "[menu] no program\n");
    uint8_t *px = calloc(FONT_W, FONT_H); size_t o = 0;
    #define PUT(v) do { const unsigned v_ = (v); if (o + 1 < (size_t)FONT_W * FONT_H){ px[o] = (uint8_t)((v_ & 15) * 17); px[o + 1] = (uint8_t)((v_ >> 4) * 17); } o += 2; } while (0)
    for (size_t i = 0; i < sizeof FONT_RLE; i++){ if (FONT_RLE[i]) PUT(FONT_RLE[i]); else { i++; o += 2u * FONT_RLE[i]; } }
    for (int y = FONT_H - 3; y < FONT_H; y++) for (int x = FONT_W - 4; x < FONT_W; x++) px[y * FONT_W + x] = 255;
    glGenTextures(1, &g_tex); glBindTexture(GL_TEXTURE_2D, g_tex); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, FONT_W, FONT_H, 0, GL_RED, GL_UNSIGNED_BYTE, px); glPixelStorei(GL_UNPACK_ALIGNMENT, 4); free(px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenVertexArrays(1, &g_vao); glGenBuffers(1, &g_vbo); glBindVertexArray(g_vao); glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, 0, sizeof(V), (void *)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, 0, sizeof(V), (void *)8);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, 1, sizeof(V), (void *)16);
}
#define WHITE RGBA(255, 255, 255, 255)
#define GREY RGBA(170, 176, 186, 255)
#define GOLD RGBA(255, 196, 40, 255)
static void counters(int narrow, int fps){
    char a[24] = "", b[32] = ""; const int ping = net_ping_ms();
    if (S.showfps) snprintf(a, sizeof a, "FPS %d", fps);
    if (S.showping){ if (ping < 0) snprintf(b, sizeof b, "PING --"); else snprintf(b, sizeof b, "PING %d ms", ping); }
    const uint32_t pc = ping < 0 ? GREY : ping < 100 ? RGBA(110, 230, 120, 255) : ping < 200 ? GOLD : RGBA(255, 110, 90, 255);
    if (!*a && !*b) return;
    if (narrow){ float y = 10; if (*a){ text(12, y, 22, 0, WHITE, a); y += 28; } if (*b) text(12, y, 22, 0, pc, b); return; }     /* the menus: the black bar at the side */
    const float wa = *a ? width("FPS 00", 22) : 0, wb = *b ? width(ping < 0 ? "PING --" : "PING 000 ms", 22) : 0, gap = *a && *b ? 22 : 0, w = wa + gap + wb, x = (g_w - w) / 2;
    box(x - 12, 684, w + 24, 32, RGBA(0, 0, 0, 140)); if (*a) text(x, 687, 22, 0, WHITE, a); if (*b) text(x + wa + gap, 687, 22, 0, pc, b);
}
static void menu(void){
    static const char *const NAME[I_N] = { "Limite de FPS", "Gráficos", "Mostrar FPS", "Mostrar ping do servidor", "Servidor online", "Voltar ao jogo", "Fechar o jogo" };
    const float w = 800, h = 620, x = (g_w - w) / 2, y = (720 - h) / 2; char v[40];
    box(0, 0, g_w, 720, RGBA(0, 0, 0, 120)); box(x, y, w, h, RGBA(18, 21, 28, 240)); box(x, y, w, 6, RGBA(200, 24, 32, 255));
    text(x + 36, y + 26, 38, 0, WHITE, "Menu do port"); text(x + w - 36, y + 38, 20, 2, GREY, "Select + X abre e fecha");
    for (int i = 0; i < I_N; i++){
        const float ry = y + 96 + i * 60; const int on = i == g_at; const uint32_t c = on ? WHITE : RGBA(214, 218, 226, 255);
        if (on) box(x + 16, ry, w - 32, 54, RGBA(200, 24, 32, 255));
        text(x + 36, ry + 10, 28, 0, c, i == I_QUIT && g_sure ? "Confirme de novo para fechar" : NAME[i]);
        if (i == I_QUIT){ text(x + w - 36, ry + 15, 20, 2, on ? WHITE : GREY, "Select + Start"); continue; }
        if (i == I_BACK) continue;
        const int two = i != I_SERVER || net_server_two();
        if (i == I_SERVER) snprintf(v, sizeof v, "%s", two && !S.server ? "BR" : "Internacional");
        else if (i == I_FPS) snprintf(v, sizeof v, "%d", FPS[S.fps]); else snprintf(v, sizeof v, "%s", i == I_GFX ? GFX[S.gfx] : (i == I_SHOWFPS ? S.showfps : S.showping) ? "Ligado" : "Desligado");
        { const float px = width(v, 28) > 146 ? 28 * 146 / width(v, 28) : 28; text(x + w - 145, ry + 10 + (28 - px) * 0.6f, px, 1, on ? WHITE : GOLD, v); }
        if (on && two){ const int cur = i == I_FPS ? S.fps : i == I_GFX ? S.gfx : 1; if (i > I_GFX || cur > 0) text(x + w - 236, ry + 14, 22, 1, WHITE, "◀"); if (i > I_GFX || cur < 2) text(x + w - 54, ry + 14, 22, 1, WHITE, "▶"); }
    }
    box(x + 36, y + h - 82, w - 72, 2, RGBA(70, 76, 90, 255));
    if (g_at == I_SERVER && net_server_waits()) text(x + 36, y + h - 72, 20, 0, GOLD, "A troca vale quando você sair do modo online");
    else if (g_at == I_SERVER && !net_server_two()) text(x + 36, y + h - 72, 20, 0, GREY, "Para usar outro servidor, preencha NFS5_SERVER em nfs5.cfg");
    else text(x + 36, y + h - 72, 20, 0, GREY, "◀ ▶ muda    Botão de baixo escolhe    Botão da direita volta");
    text(x + w / 2, y + h - 38, 20, 1, GOLD, "BY workmarcelomelo-eng");
}
static void keyboard(void){
    const float w = 860, h = 344, x = (g_w - w) / 2, y = k_top ? 8 : 720 - h - 8, kw = 82, kh = 54; char s[2] = "";
    box(x, y, w, h, RGBA(18, 21, 28, 244)); box(x, y, w, 4, RGBA(200, 24, 32, 255));
    for (int r = 0; r < 4; r++) for (int c = 0; c < 10; c++){
        const float kx = x + 20 + c * kw, ky = y + 14 + r * (kh + 4); const int on = r == k_y && c == k_x;
        box(kx + 2, ky, kw - 4, kh, on ? RGBA(200, 24, 32, 255) : RGBA(44, 50, 62, 255)); s[0] = KB[k_big][r][c]; text(kx + kw / 2, ky + 9, 30, 1, WHITE, s);
    }
    static const char *const N[4] = { "Maiúsc.", "Espaço", "Apagar", "Pronto" }; static const int at[5] = { 0, 2, 5, 8, 10 };
    for (int i = 0; i < 4; i++){
        const float kx = x + 20 + at[i] * kw, ky = y + 14 + 4 * (kh + 4), W = (at[i + 1] - at[i]) * kw; const int on = k_y == 4 && wide(k_x) == i;
        box(kx + 2, ky, W - 4, kh, on ? RGBA(200, 24, 32, 255) : RGBA(44, 50, 62, 255)); text(kx + W / 2, ky + 12, 25, 1, i == KB_SHIFT && k_big ? GOLD : WHITE, N[i]);
    }
    text(x + w / 2, y + h - 32, 18, 1, GREY, "Botão de baixo digita   direita apaga   Y espaço   L1 maiúsculas   Start pronto");
}
/* over the finished screen; the caller puts its own program and arrays back */
void pm_draw(int sw, int sh, int rot, int narrow, int fps){
    if (!g_open && !k_open && !S.showfps && !S.showping) return;
    if (!g_prog) gl_make();
    g_n = 0; g_rot = rot; g_w = 720.0f * sw / sh;
    if (S.showfps || S.showping) counters(narrow, fps);
    if (k_open) keyboard();
    if (g_open) menu();
    if (!g_n) return;
    glUseProgram(g_prog); glActiveTexture(GL_TEXTURE0); glBindSampler(0, 0); glBindTexture(GL_TEXTURE_2D, g_tex);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(g_vao); glBindBuffer(GL_ARRAY_BUFFER, g_vbo); glBufferData(GL_ARRAY_BUFFER, g_n * (GLsizeiptr)sizeof(V), g_v, GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, g_n);
}
