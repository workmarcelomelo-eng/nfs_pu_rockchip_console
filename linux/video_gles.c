/* The picture: replays runtime/web/r_web.c's command ring with OpenGL ES 3 (in the browser: web/src/gpu/renderer.ts, WebGPU).
 * Runs on the process's main thread; the game's thread only records, so the driver's work is on another core.
 * What is left out of the browser's renderer: the cube, the car paint / glass / wheel shaders, bloom, MSAA (their switches are off: main_linux.c).
 *   NFS5_RES=WxH     the race's picture (default: the screen's, at most 1280x720)
 *   NFS5_ROTATE=0|90|270   the panel is mounted turned (default: 90 when it is portrait)
 *   The frame limit and the graphics level (height, anisotropy, distance) are the port menu's: portmenu.c.
 *   NFS5_VSYNC=0, NFS5_VIDEOLOG=1;  SIGUSR1 writes the picture to NFS5_SHOT (default /tmp/nfs5.ppm) */
#define _GNU_SOURCE
#include <GLES3/gl3.h>
#include <SDL2/SDL.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "web_native.h"
#include "host_sdl.h"
#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif

/* r_web.c's side of the ring */
enum { C_VIDEO = 1, C_TEX_CREATE, C_TEX_DESTROY, C_TEX_WRITE, C_TEX_GENMIPS, C_SCISSOR, C_PIPE, C_BIND, C_UNIFORM, C_DRAW, C_PRESENT, C_READRECT, C_TARGET, C_CUBE_MIPS, C_PAINT, C_HEADBOX, C_BOTLAMP };
typedef struct { volatile int32_t ready; uint32_t cmd_words, vtx_bytes, up_bytes, has_present, cmd, vtx, up; } Seg;
typedef struct {
    uint32_t magic, seg_count;
    volatile int32_t published, consumed, presents_pub, presents_done;
    Seg seg[3];
    volatile int32_t win_w, win_h;
    volatile uint32_t perf_frames, perf_work_us, perf_flags; char perf_track[16];
    volatile int32_t display_us; uint32_t look;
} Ring;
typedef struct { float x, y, z, w, u, v; uint32_t color, spec; float rect[4]; } DV;
#define PTR(a) ((void *)(uintptr_t)(a))

static SDL_Window *g_win; static SDL_GLContext g_ctx;
static int g_dw, g_dh, g_rot, g_vlog, g_cursor, g_aniso = 2;
static double now_ms(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static double cpu_ms(void){ struct timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
int video_wanted(void){ const char *e = getenv("NFS5_HEADLESS"); return !(e && *e && *e != '0'); }

/* ---- the draw's programs: one per set of features, so a plain wall pays for none of them ---- */
enum { V_ATEST = 1, V_HARD = 2, V_FOG = 4, V_LIGHT = 8, V_RECT = 16, V_OLDHEAD = 32, V_MAP2 = 64, V_ALL = 128 };
typedef struct { GLuint p; GLint u; uint32_t serial; int tried; } Prog;
static Prog g_prog[V_ALL];
static const char *VS =
"precision highp float; precision highp int;\n"
"uniform vec4 u[16];\n"
"layout(location=0) in vec4 pos; layout(location=1) in vec2 uv; layout(location=2) in vec4 col; layout(location=4) in vec4 rect;\n"
"out highp vec3 uvq; out mediump vec4 color;\n"
"#ifdef RECT\nflat out highp vec4 vrect;\n#endif\n"
"#ifdef OLDHEAD\nout highp float head;\n"
"float nz(float x){ return abs(x) > 1e-6 ? x : 1.0; }\n"
"float oldHead(vec3 P){ vec3 d = P - u[12].xyz; float x = abs(dot(d, u[14].xyz)), y = abs(dot(d, u[15].xyz)), z = dot(d, vec3(u[12].w, u[13].w, u[14].w));\n"
"  float e = (z - 47.2) / 13.8; float m = min(min(0.09 * z - 0.03, 0.036 * (99.8 - z)), (18.4 - e * e - x) / 9.1);\n"
"  return max(clamp(m, 0.0, 1.0) - 0.125 * y, 0.0) * 0.5 * u[15].w; }\n#endif\n"
"void main(){\n"
"  float z = clamp(pos.z + u[0].w * (1.0 - pos.z), 0.0, 1.0);\n"
"  gl_Position = vec4(pos.x / u[0].x * 2.0 - 1.0, 1.0 - pos.y / u[0].y * 2.0, z * 2.0 - 1.0, 1.0); gl_PointSize = 1.0;\n"
"  float q = (pos.w > 0.0 && pos.w < 1e30) ? pos.w : 1.0;\n"
"  uvq = vec3(uv * q, q); color = col.bgra;\n"
"#ifdef RECT\n  vrect = rect.w == 7.0 ? vec4(0.0) : rect;\n#endif\n"
"#ifdef OLDHEAD\n"
"  vec4 vp = u[8], pr = u[7]; float su = (pos.x - vp.x) / nz(vp.z), sv = (pos.y - vp.y) / nz(vp.w);\n"
"  vec3 ray = vec3((su - pr.z) / nz(pr.x), -(sv - pr.w) / nz(pr.y), -1.0);\n"
"  head = q == 1.0 ? 0.0 : oldHead(ray / q) * q;\n#endif\n"
"}\n";
static const char *FS =
"precision highp float; precision highp int; precision mediump sampler2D;\n"
"uniform vec4 u[16]; uniform sampler2D tx; uniform sampler2D tx2; uniform highp float ANISO;\n"
"in highp vec3 uvq; in mediump vec4 color; out mediump vec4 o;\n"
"#ifdef RECT\nflat in highp vec4 vrect;\n#endif\n"
"#ifdef OLDHEAD\nin highp float head;\n#endif\n"
"void main(){\n"
"  vec2 uv = uvq.xy / uvq.z;\n"
"#if defined RECT || defined HARD\n  vec2 dim = vec2(textureSize(tx, 0));\n#endif\n"
"#ifdef HARD\n  vec2 g = uv * dim; float lx = length(dFdx(g)), ly = length(dFdy(g));\n"
"  float lvl = max(log2(max(max(min(lx, ly), max(lx, ly) / ANISO), 1e-6)) + u[2].w, 0.0);\n#endif\n"
"#ifdef RECT\n  bool rc = vrect.z > vrect.x;\n"
"  if (rc && vrect.w > vrect.y){ vec2 h = 0.5 / dim; vec2 lo = vrect.xy + h, hi = vrect.zw - h;\n"
"    uv = (lo.x <= hi.x && lo.y <= hi.y) ? clamp(uv, lo, hi) : 0.5 * (vrect.xy + vrect.zw); }\n"
"#else\n  const bool rc = false;\n#endif\n"
"#ifdef HARD\n  if (!rc){ vec2 h = 1.5 / dim; uv = clamp(uv, h, vec2(1.0) - h); }\n#endif\n"
"  mediump vec4 t = texture(tx, uv, u[2].w);\n"
"#ifdef MAP2\n  mediump vec4 m = texture(tx2, uv, u[2].w); t.rgb = mix(t.rgb, m.rgb, u[10].w);\n#endif\n"
"  mediump vec4 r = t * color;\n"
"  mediump vec3 dayl = vec3(1.0);\n"
"#ifdef LIGHT\n  dayl = u[11].xyz; r.rgb *= dayl; r.a = min(r.a * u[11].w, 1.0);\n#endif\n"
"#ifdef OLDHEAD\n  r.rgb = min(r.rgb + t.rgb * (head / uvq.z), max(r.rgb, t.rgb));\n#endif\n"
"#ifdef MAP2\n  r.rgb = mix(r.rgb, m.rgb * u[10].z, m.a * u[10].y);\n#endif\n"
"#ifdef HARD\n  r.a *= 1.0 + 0.25 * lvl;\n#endif\n"
"#ifdef ATEST\n  if (r.a < u[0].z) discard;\n#endif\n"
"#ifdef HARD\n  r.a = 1.0;\n#endif\n"
"#ifdef FOG\n  float w = 1.0 / max(uvq.z, 1e-6); float f = clamp((1.0 - exp(-u[2].x * w)) * u[2].y, 0.0, 1.0); r.rgb = mix(r.rgb, u[1].rgb * dayl, f);\n#endif\n"
"  o = r;\n"
"}\n";
static GLuint shader(GLenum kind, const char *defs, const char *src){
    const char *s[3] = { "#version 300 es\n", defs, src };
    GLuint h = glCreateShader(kind); glShaderSource(h, 3, s, 0); glCompileShader(h);
    GLint ok; glGetShaderiv(h, GL_COMPILE_STATUS, &ok);
    if (!ok){ char log[2048]; glGetShaderInfoLog(h, sizeof log, 0, log); fprintf(stderr, "[video] shader:\n%s%s\n", defs, log); }
    return h;
}
static GLuint program(const char *defs, const char *vs, const char *fs){
    GLuint p = glCreateProgram(), a = shader(GL_VERTEX_SHADER, defs, vs), b = shader(GL_FRAGMENT_SHADER, defs, fs);
    glAttachShader(p, a); glAttachShader(p, b); glLinkProgram(p); glDeleteShader(a); glDeleteShader(b);
    GLint ok; glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok){ char log[2048]; glGetProgramInfoLog(p, sizeof log, 0, log); fprintf(stderr, "[video] link:\n%s%s\n", defs, log); }
    return p;
}
static Prog *prog_get(int v){
    Prog *p = &g_prog[v];
    if (!p->tried){
        p->tried = 1;
        static const char *nm[7] = { "ATEST", "HARD", "FOG", "LIGHT", "RECT", "OLDHEAD", "MAP2" };
        char d[256]; int n = 0; d[0] = 0;
        for (int i = 0; i < 7; i++) if (v >> i & 1) n += snprintf(d + n, sizeof d - (size_t)n, "#define %s\n", nm[i]);
        const double t = now_ms();
        p->p = program(d, VS, FS); p->u = glGetUniformLocation(p->p, "u");
        glUseProgram(p->p);
        glUniform1i(glGetUniformLocation(p->p, "tx"), 0); glUniform1i(glGetUniformLocation(p->p, "tx2"), 1); if (v & V_HARD) glUniform1f(glGetUniformLocation(p->p, "ANISO"), (float)g_aniso);
        if (g_vlog) fprintf(stderr, "[video] program %02x in %.1f ms\n", v, now_ms() - t);
    }
    return p;
}

/* ---- the picture's target ---- */
static GLuint g_fbo, g_ctex, g_dbuf, g_white; static int g_tw, g_th, g_gw = 640, g_gh = 480, g_race_w, g_race_h;
static void target(int w, int h){
    if (w == g_tw && h == g_th) return;
    if (!g_fbo) glGenFramebuffers(1, &g_fbo);
    if (g_ctex){ glDeleteTextures(1, &g_ctex); glDeleteRenderbuffers(1, &g_dbuf); }
    glGenTextures(1, &g_ctex); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, g_ctex);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, w, h);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenRenderbuffers(1, &g_dbuf); glBindRenderbuffer(GL_RENDERBUFFER, g_dbuf);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
    glBindFramebuffer(GL_FRAMEBUFFER, g_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_ctex, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, g_dbuf);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) fprintf(stderr, "[video] target %dx%d incomplete\n", w, h);
    glViewport(0, 0, w, h); glDisable(GL_SCISSOR_TEST); glDepthMask(1); glColorMask(1, 1, 1, 1);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    g_tw = w; g_th = h;
}
static void aniso_set(int n);
static void video_mode(int w, int h){
    if (w <= 0 || h <= 0) return;
    if (w != g_gw || h != g_gh) fprintf(stderr, "[video] mode %dx%d\n", w, h);
    g_gw = w; g_gh = h;
    int lh, la; pm_level(&lh, &la); if (la != g_aniso) aniso_set(la);
    if (lh > g_race_h) lh = g_race_h;                                      /* the level's height, never more than the screen's picture */
    if (w <= 640){ const int th = g_race_h; target((th * 4 / 3 + 1) & ~1, th); }     /* the menus: 640x480, drawn finer */
    else if (lh >= h) target(w, h);
    else target((int)lroundf((float)w * lh / h) + 1 & ~1, lh);
}

/* ---- textures ---- */
#define MAX_TEX 8200
typedef struct { GLuint t; int w, h, levels; } Tex;
static Tex g_tx[MAX_TEX]; static long g_tex_bytes;
static GLuint g_sampler[64];
static GLuint sampler_get(uint32_t k){
    k &= 63;
    if (!g_sampler[k]){
        static const GLenum ad[4] = { GL_CLAMP_TO_EDGE, GL_REPEAT, GL_MIRRORED_REPEAT, GL_CLAMP_TO_EDGE };
        const int lin = k & 1, mips = k >> 5 & 1; GLuint s; glGenSamplers(1, &s); g_sampler[k] = s;
        glSamplerParameteri(s, GL_TEXTURE_MAG_FILTER, lin ? GL_LINEAR : GL_NEAREST);
        glSamplerParameteri(s, GL_TEXTURE_MIN_FILTER, mips ? (lin ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_NEAREST) : lin ? GL_LINEAR : GL_NEAREST);
        glSamplerParameteri(s, GL_TEXTURE_WRAP_S, (GLint)ad[k >> 1 & 3]); glSamplerParameteri(s, GL_TEXTURE_WRAP_T, (GLint)ad[k >> 3 & 3]);
        if (lin && mips && g_aniso > 1) glSamplerParameterf(s, GL_TEXTURE_MAX_ANISOTROPY_EXT, (float)g_aniso);
    }
    return g_sampler[k];
}

/* the graphics level was changed: the samplers and the programs that are there already */
static void aniso_set(int n){
    g_aniso = n;
    for (int k = 0; k < 64; k++) if (g_sampler[k] && k & 1 && k >> 5 & 1) glSamplerParameterf(g_sampler[k], GL_TEXTURE_MAX_ANISOTROPY_EXT, (float)n);
    GLint keep; glGetIntegerv(GL_CURRENT_PROGRAM, &keep);
    for (int v = 0; v < V_ALL; v++) if (g_prog[v].p && v & V_HARD){ glUseProgram(g_prog[v].p); glUniform1f(glGetUniformLocation(g_prog[v].p, "ANISO"), (float)n); }
    glUseProgram((GLuint)keep);
}

/* ---- one segment ---- */
static GLuint g_vao[4], g_vbo[4]; static int g_vbi;
static struct { int x, y, w, h; uint16_t *px; volatile int32_t *done; int32_t seq; GLuint pbo; GLsync f; int cap; } g_rd;
static void read_finish(int block){
    if (!g_rd.f) return;
    const GLenum r = glClientWaitSync(g_rd.f, GL_SYNC_FLUSH_COMMANDS_BIT, block ? 200000000ull : 0);
    if (r == GL_TIMEOUT_EXPIRED && !block) return;
    glDeleteSync(g_rd.f); g_rd.f = 0;
    glBindBuffer(GL_PIXEL_PACK_BUFFER, g_rd.pbo);
    const uint8_t *p = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, g_rd.w * g_rd.h * 4, GL_MAP_READ_BIT);
    for (int i = 0; p && i < g_rd.w * g_rd.h; i++){
        const int y = g_rd.h - 1 - i / g_rd.w, x = i % g_rd.w; const uint8_t *c = p + 4 * (y * g_rd.w + x);
        g_rd.px[i] = (uint16_t)((c[0] >> 3) << 11 | (c[1] >> 2) << 5 | c[2] >> 3);
    }
    glUnmapBuffer(GL_PIXEL_PACK_BUFFER); glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    __atomic_store_n(g_rd.done, g_rd.seq, __ATOMIC_RELEASE); nfs5_notify(g_rd.done, ~0u);
}
static uint32_t g_ndraw, g_nclear;
static void blend_set(int b){
    if (b == 4){ glDisable(GL_BLEND); return; }
    static const GLenum s[4] = { GL_SRC_ALPHA, GL_SRC_ALPHA, GL_ZERO, GL_DST_COLOR }, d[4] = { GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO };
    glEnable(GL_BLEND); glBlendFuncSeparate(s[b & 3], d[b & 3], GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
}
static void present(int again);
static void run_segment(const Seg *s){
    const uint32_t *c = PTR(s->cmd), *const end = c + s->cmd_words;
    const uint8_t *const up = PTR(s->up); const DV *const vtx = PTR(s->vtx);
    static float U[64]; static uint32_t userial = 1;
    uint32_t key = ~0u, applied = ~0u, tex = ~0u, sam = 0, pmap = 0; int skip = 0, sc[4] = { 0, 0, g_gw, g_gh }, binddirty = 1, scdirty = 1;
    userial++;
    if (s->vtx_bytes){
        g_vbi = (g_vbi + 1) & 3;
        glBindBuffer(GL_ARRAY_BUFFER, g_vbo[g_vbi]);
        glBufferData(GL_ARRAY_BUFFER, s->vtx_bytes, vtx, GL_STREAM_DRAW);
        glBindVertexArray(g_vao[g_vbi]);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, g_fbo); glViewport(0, 0, g_tw, g_th); glEnable(GL_SCISSOR_TEST);
    while (c < end){
        switch (*c++){
        case C_VIDEO: video_mode((int)c[0], (int)c[1]); glEnable(GL_SCISSOR_TEST); applied = ~0u; binddirty = scdirty = 1; c += 2; break;
        case C_TEX_CREATE: {
            const uint32_t id = c[0]; const int w = (int)c[1], h = (int)c[2], lv = (int)c[3]; c += 4;
            if (id >= MAX_TEX) break;
            Tex *t = &g_tx[id]; if (t->t) glDeleteTextures(1, &t->t);
            glGenTextures(1, &t->t); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, t->t);
            glTexStorage2D(GL_TEXTURE_2D, lv > 0 ? lv : 1, GL_RGBA8, w, h); t->w = w; t->h = h; t->levels = lv;
            g_tex_bytes += (long)w * h * 4 * (lv > 1 ? 4 : 3) / 3; binddirty = 1; break; }
        case C_TEX_DESTROY: { const uint32_t id = *c++; if (id < MAX_TEX && g_tx[id].t){ Tex *t = &g_tx[id]; glDeleteTextures(1, &t->t); g_tex_bytes -= (long)t->w * t->h * 4 * (t->levels > 1 ? 4 : 3) / 3; t->t = 0; binddirty = 1; } break; }
        case C_TEX_WRITE:
            if (c[0] < MAX_TEX && g_tx[c[0]].t){
                glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, g_tx[c[0]].t);
                glTexSubImage2D(GL_TEXTURE_2D, (GLint)c[1], (GLint)c[2], (GLint)c[3], (GLsizei)c[4], (GLsizei)c[5], GL_RGBA, GL_UNSIGNED_BYTE, up + c[6]); binddirty = 1; }
            c += 7; break;
        case C_TEX_GENMIPS: { const uint32_t id = *c++; if (id < MAX_TEX && g_tx[id].t){ glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, g_tx[id].t); glGenerateMipmap(GL_TEXTURE_2D); binddirty = 1; } break; }
        case C_SCISSOR: for (int i = 0; i < 4; i++) sc[i] = (int)c[i]; scdirty = 1; c += 4; break;
        case C_PIPE: key = *c++; break;
        case C_BIND: tex = c[0]; sam = c[1]; pmap = c[2]; binddirty = 1; c += 3; break;
        case C_UNIFORM: memcpy(U, c, sizeof U); userial++; c += 64; break;
        case C_DRAW: {
            const uint32_t first = c[0], count = c[1]; c += 2;
            if (skip || key == ~0u || key >> 12 & 1) break;
            if (scdirty){
                scdirty = 0;
                const float kx = (float)g_tw / g_gw, ky = (float)g_th / g_gh;
                int x0 = (int)lroundf(sc[0] * kx), y0 = (int)lroundf(sc[1] * ky), x1 = (int)lroundf(sc[2] * kx), y1 = (int)lroundf(sc[3] * ky);
                if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > g_tw) x1 = g_tw; if (y1 > g_th) y1 = g_th;
                if (x1 < x0) x1 = x0; if (y1 < y0) y1 = y0;
                glScissor(x0, g_th - y1, x1 - x0, y1 - y0);
            }
            if (key != applied){
                static const GLenum df[8] = { GL_NEVER, GL_LESS, GL_EQUAL, GL_LEQUAL, GL_GREATER, GL_NOTEQUAL, GL_GEQUAL, GL_ALWAYS };
                blend_set(key & 7); glEnable(GL_DEPTH_TEST); glDepthFunc(df[key >> 3 & 7]); glDepthMask(key >> 6 & 1);
                const int cull = (key >> 9 & 3) == 0 ? key >> 7 & 3 : 0;
                if (cull){ glEnable(GL_CULL_FACE); glCullFace(cull == 1 ? GL_BACK : GL_FRONT); } else glDisable(GL_CULL_FACE);
                const GLboolean cw = key >> 11 & 1; glColorMask(cw, cw, cw, cw);
                applied = key;
            }
            /* the game's clear is a quad at the far plane: a real clear, which a tiled GPU has for nothing */
            if (count == 6 && tex == 0 && (key & 7) == 4 && (key >> 3 & 7) == 7 && (key >> 9 & 3) == 0){
                const DV *v = vtx + first;
                if (v[0].x <= 0 && v[0].y <= 0 && v[2].x >= g_gw && v[2].y >= g_gh && v[0].z == 1.0f && v[2].z == 1.0f && v[0].color == v[2].color){
                    const uint32_t k = v[0].color;
                    glClearColor((k >> 16 & 255) / 255.f, (k >> 8 & 255) / 255.f, (k & 255) / 255.f, (k >> 24) / 255.f);
                    glClear((key >> 11 & 1 ? GL_COLOR_BUFFER_BIT : 0) | (key >> 6 & 1 ? GL_DEPTH_BUFFER_BIT : 0)); g_nclear++;
                    break;
                }
            }
            int v = 0;
            if (U[2] > 0) v |= V_ATEST;
            if (U[10] > 0.5f) v |= V_HARD;
            if (U[7] > 0) v |= V_FOG;
            if (U[47] > 0) v |= V_LIGHT;
            if (g_gw <= 640 || (v & V_HARD)) v |= V_RECT;
            if (U[63] > 0 && U[52] * U[52] + U[53] * U[53] + U[54] * U[54] < 0.5f) v |= V_OLDHEAD;
            if (U[43] > 0 || U[41] > 0) v |= V_MAP2;
            static Prog *cur; Prog *p = prog_get(v);
            if (p != cur){ glUseProgram(p->p); cur = p; }
            if (p->serial != userial){ glUniform4fv(p->u, v & (V_OLDHEAD | V_LIGHT | V_MAP2) ? 16 : 3, U); p->serial = userial; }
            if (binddirty){
                binddirty = 0;
                glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, pmap & 0x40000000u && g_tx[(pmap & 0x3fffffffu) % MAX_TEX].t ? g_tx[(pmap & 0x3fffffffu) % MAX_TEX].t : g_white); glBindSampler(1, sampler_get(sam));
                glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex && tex < MAX_TEX && g_tx[tex].t ? g_tx[tex].t : g_white); glBindSampler(0, sampler_get(sam));
            }
            static const GLenum tp[4] = { GL_TRIANGLES, GL_LINES, GL_POINTS, GL_TRIANGLES };
            glDrawArrays(tp[key >> 9 & 3], (GLint)first, (GLsizei)count); g_ndraw++;
            break; }
        case C_PRESENT: present(0); video_mode(g_gw, g_gh); applied = ~0u; binddirty = scdirty = 1; glBindFramebuffer(GL_FRAMEBUFFER, g_fbo); glViewport(0, 0, g_tw, g_th); glEnable(GL_SCISSOR_TEST); break;
        case C_READRECT: {
            read_finish(1);
            const float kx = (float)g_tw / g_gw, ky = (float)g_th / g_gh;
            g_rd.seq = (int32_t)c[0]; g_rd.w = (int)c[3]; g_rd.h = (int)c[4]; g_rd.px = PTR(c[5]); g_rd.done = PTR(c[6]);
            g_rd.x = (int)((int)c[1] * kx); g_rd.y = g_th - (int)((int)c[2] * ky) - g_rd.h; c += 7;
            if (!g_rd.pbo) glGenBuffers(1, &g_rd.pbo);
            glBindBuffer(GL_PIXEL_PACK_BUFFER, g_rd.pbo); glBufferData(GL_PIXEL_PACK_BUFFER, g_rd.w * g_rd.h * 4, 0, GL_STREAM_READ);
            glReadPixels(g_rd.x, g_rd.y, g_rd.w, g_rd.h, GL_RGBA, GL_UNSIGNED_BYTE, 0); glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
            g_rd.f = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0); glFlush(); break; }
        case C_TARGET: skip = (int32_t)*c++ >= 0; break;
        case C_CUBE_MIPS: c++; break;
        case C_PAINT: c += 4; break;
        case C_HEADBOX: c += 4 + 16 * 12; break;
        case C_BOTLAMP: c += 4 + 6 * 12; break;
        default: fprintf(stderr, "[video] unknown command %u at %ld of %u\n", c[-1], (long)(c - 1 - (const uint32_t *)PTR(s->cmd)), s->cmd_words); return;
        }
    }
}

/* ---- the screen ---- */
static GLuint g_blit, g_curs, g_curtex; static GLint g_blit_m, g_blit_r;
static volatile sig_atomic_t g_shot;
static void on_shot(int s){ (void)s; g_shot = 1; }
static void write_shot(void){
    const char *f = getenv("NFS5_SHOT"); if (!f || !*f) f = "/tmp/nfs5.ppm";
    uint8_t *p = malloc((size_t)g_tw * g_th * 4); FILE *o = fopen(f, "wb"); if (!p || !o){ free(p); if (o) fclose(o); return; }
    glReadPixels(0, 0, g_tw, g_th, GL_RGBA, GL_UNSIGNED_BYTE, p);
    fprintf(o, "P6 %d %d 255\n", g_tw, g_th);
    for (int y = g_th - 1; y >= 0; y--) for (int x = 0; x < g_tw; x++) fwrite(p + 4 * (y * g_tw + x), 1, 3, o);
    fclose(o); free(p); fprintf(stderr, "[video] %s written, %dx%d\n", f, g_tw, g_th);
}
/* a rectangle of the upright screen (0..1, y down) with a texture whose first row is at the bottom (flip 0) or at the top (1) */
static void screen_quad(float x0, float y0, float x1, float y1, int flip){
    glUniform4f(g_blit_r, x0 * 2 - 1, 1 - y1 * 2, x1 * 2 - 1, 1 - y0 * 2);
    glUniform3f(g_blit_m, g_rot == 90 ? 1 : g_rot == 270 ? -1 : 0, g_rot ? 0 : 1, (float)flip);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
static double g_swap_ms, g_shown_at; static int g_fps;
/* the limit: a frame waits for its time, a little before the screen's next beat; the pad is still read meanwhile */
static void limit(int again){
    static double due; static int n; static double since;
    double t = now_ms(); const int f = pm_fps();
    if (!again){ n++; if (t - since >= 1000){ g_fps = since > 0 ? (int)lround(n * 1000.0 / (t - since)) : 0; n = 0; since = t; } }
    if (f >= 60 || again){ due = 0; return; }
    const double per = 1000.0 / f; if (due < t - per) due = t;
    while ((t = now_ms()) < due - 6){ const double w = due - 6 - t; usleep((useconds_t)((w > 4 ? 4 : w) * 1000)); input_tick(now_ms()); }
    due += per;
}
/* what stands on the screen, turned upright (tests: "screen") */
static void screen_shot(void){
    uint8_t *p = malloc((size_t)g_dw * g_dh * 4); FILE *o = fopen("/tmp/nfs5-screen.ppm", "wb"); if (!p || !o){ free(p); if (o) fclose(o); return; }
    glReadPixels(0, 0, g_dw, g_dh, GL_RGBA, GL_UNSIGNED_BYTE, p);
    const int w = g_rot ? g_dh : g_dw, h = g_rot ? g_dw : g_dh; fprintf(o, "P6 %d %d 255\n", w, h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++){ const int X = g_rot == 90 ? w > 0 ? h - 1 - y : 0 : g_rot == 270 ? y : x, Y = g_rot == 90 ? h > 0 ? w - 1 - x : 0 : g_rot == 270 ? x : h - 1 - y; fwrite(p + 4 * (Y * g_dw + X), 1, 3, o); }
    fclose(o); free(p); fprintf(stderr, "[video] screen written\n");
}
volatile int g_screen_shot;
static void present(int again){       /* again: the same picture once more, the game's next one is not ready */
    if (g_shot){ g_shot = 0; write_shot(); }
    static const GLenum dep = GL_DEPTH_ATTACHMENT; if (!again) glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &dep);
    const int sw = g_rot ? g_dh : g_dw, sh = g_rot ? g_dw : g_dh;
    float hw = 1, hh = 1; const float a = (float)g_tw / g_th, b = (float)sw / sh;
    if (fabsf(a - b) > 0.02f){ if (a < b) hw = a / b; else hh = b / a; }
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, g_dw, g_dh); glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glColorMask(1, 1, 1, 1);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    GLint keep; glGetIntegerv(GL_CURRENT_PROGRAM, &keep);
    glUseProgram(g_blit); glBindVertexArray(0); glActiveTexture(GL_TEXTURE0); glBindSampler(0, 0); glBindTexture(GL_TEXTURE_2D, g_ctex);
    screen_quad(0.5f - hw / 2, 0.5f - hh / 2, 0.5f + hw / 2, 0.5f + hh / 2, 0);
    int show = 0; float cx = 0, cy = 0; if (g_cursor) input_overlay(&show, &cx, &cy);
    if (show){
        const float x = 0.5f - hw / 2 + cx * hw, y = 0.5f - hh / 2 + cy * hh, k = 32.0f;
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glBindTexture(GL_TEXTURE_2D, g_curtex);
        screen_quad(x, y, x + k / sw, y + k / sh, 1);
    }
    pm_draw(sw, sh, g_rot, hw < 0.95f, g_fps);
    if (g_screen_shot){ g_screen_shot = 0; screen_shot(); }
    const double t = now_ms(); limit(again); SDL_GL_SwapWindow(g_win); g_swap_ms += (g_shown_at = now_ms()) - t;
    glUseProgram((GLuint)keep); glBindVertexArray(g_vao[g_vbi]);
}
static void cursor_texture(void){
    uint32_t px[32 * 32]; memset(px, 0, sizeof px);
    for (int y = 0; y < 24; y++) for (int x = 0; x < 24; x++){    /* an arrow, white with a dark edge */
        const int in = x <= y * 0.72f && y + x * 0.62f < 23, core = x >= 2 && x <= y * 0.72f - 2 && y + x * 0.62f < 20.5f;
        if (in) px[y * 32 + x] = core ? 0xFFFFFFFFu : 0xFF101010u; }
    glGenTextures(1, &g_curtex); glBindTexture(GL_TEXTURE_2D, g_curtex);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, 32, 32); glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 32, 32, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}
static int open_window(void){
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) < 0){ fprintf(stderr, "[video] SDL: %s\n", SDL_GetError()); return 0; }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8); SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8); SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0); SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0); SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0); SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_DisplayMode m = { 0 }; SDL_GetDesktopDisplayMode(0, &m); if (m.w <= 0){ m.w = 1280; m.h = 720; }
    g_win = SDL_CreateWindow("Need for Speed: Porsche Unleashed", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, m.w, m.h, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_SHOWN);
    if (!g_win || !(g_ctx = SDL_GL_CreateContext(g_win))){ fprintf(stderr, "[video] window: %s\n", SDL_GetError()); return 0; }
    const char *e = getenv("NFS5_VSYNC"); SDL_GL_SetSwapInterval(e && *e == '0' ? 0 : 1); SDL_ShowCursor(SDL_DISABLE);
    SDL_GL_GetDrawableSize(g_win, &g_dw, &g_dh);
    e = getenv("NFS5_ROTATE"); g_rot = e && *e ? atoi(e) : g_dh > g_dw ? 90 : 0; if (g_rot != 90 && g_rot != 270) g_rot = 0;
    const int sw = g_rot ? g_dh : g_dw, sh = g_rot ? g_dw : g_dh;
    e = getenv("NFS5_RES"); if (!e || sscanf(e, "%dx%d", &g_race_w, &g_race_h) != 2){ g_race_h = sh > 720 ? 720 : sh; g_race_w = (int)lroundf((float)g_race_h * sw / sh); }
    g_race_w = (g_race_w + 4) & ~7; if (g_race_w < 648) g_race_w = 648; if (g_race_h < 482) g_race_h = 482;
    fprintf(stderr, "[video] %s, %s, screen %dx%d turned %d, race %dx%d, driver %s\n", glGetString(GL_RENDERER), glGetString(GL_VERSION), g_dw, g_dh, g_rot, g_race_w, g_race_h, SDL_GetCurrentVideoDriver());
    pm_load(); { int h; pm_level(&h, &g_aniso); }
    e = getenv("NFS5_CURSOR"); g_cursor = e && *e == '1';      /* the game draws its own */
    e = getenv("NFS5_VIDEOLOG"); g_vlog = e && *e && *e != '0';
    return 1;
}
static void gl_init(void){
    g_blit = program("", "uniform vec4 r; uniform vec3 m; out vec2 uv;\n"
        "void main(){ vec2 k = vec2(gl_VertexID & 1, gl_VertexID >> 1); uv = m.z > 0.5 ? vec2(k.x, 1.0 - k.y) : k; vec2 p = mix(r.xy, r.zw, k);\n"
        "  gl_Position = vec4(m.y > 0.5 ? p : m.x * vec2(p.y, -p.x), 0.0, 1.0); }\n",
        "precision mediump float; uniform sampler2D tx; in highp vec2 uv; out vec4 o; void main(){ o = texture(tx, uv); }\n");
    g_blit_m = glGetUniformLocation(g_blit, "m"); g_blit_r = glGetUniformLocation(g_blit, "r");
    glGenBuffers(4, g_vbo); glGenVertexArrays(4, g_vao);
    for (int i = 0; i < 4; i++){
        glBindVertexArray(g_vao[i]); glBindBuffer(GL_ARRAY_BUFFER, g_vbo[i]);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 4, GL_FLOAT, 0, sizeof(DV), (void *)0);
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, 0, sizeof(DV), (void *)16);
        glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, 1, sizeof(DV), (void *)24);
        glEnableVertexAttribArray(4); glVertexAttribPointer(4, 4, GL_FLOAT, 0, sizeof(DV), (void *)32);
    }
    const uint32_t w = 0xFFFFFFFFu; glGenTextures(1, &g_white); glBindTexture(GL_TEXTURE_2D, g_white); glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, 1, 1); glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &w);
    cursor_texture(); glFrontFace(GL_CW); glPixelStorei(GL_UNPACK_ALIGNMENT, 4); glPixelStorei(GL_PACK_ALIGNMENT, 4);
    video_mode(640, 480);
    /* the sets of features seen in play, before they are needed (a compile in a race is a hitch) */
    static const uint8_t pre[] = { 0, 1, 16, 17, 4, 5, 3 | 16, 7 | 16, 8, 9, 12, 13, 11 | 16, 15 | 16, 32, 36, 40, 44, 1 | 32, 5 | 32, 9 | 32, 13 | 32, 3 | 48, 7 | 48, 11 | 48, 15 | 48 };
    const double t = now_ms(); for (size_t i = 0; i < sizeof pre; i++) prog_get(pre[i]);
    fprintf(stderr, "[video] %zu programs in %.0f ms\n", sizeof pre, now_ms() - t);
}
void video_run(void){
    if (!open_window()){ fprintf(stderr, "[video] no screen: leaving\n"); _exit(3); }      /* never a game nobody can see */
    gl_init(); input_init();
    struct sigaction sa = { .sa_handler = on_shot }; sigaction(SIGUSR1, &sa, 0);
    { SDL_DisplayMode m; if (SDL_GetCurrentDisplayMode(0, &m) == 0 && m.refresh_rate > 0) fprintf(stderr, "[video] display %d Hz\n", m.refresh_rate); }
    const int nodraw = getenv("NFS5_NODRAW") != NULL;          /* a test of the menus under an emulator: no picture */
    int next = 0, frames = 0; double t0 = now_ms(), c0 = cpu_ms(), tick = 0, busy = 0;
    while (!g_guest_done){
        double t = now_ms();
        if (t - tick >= 4){ tick = t; input_tick(t); }
        Ring *r = __atomic_load_n(&g_host_block[1], __ATOMIC_ACQUIRE);
        if (!r){ usleep(4000); continue; }
        if (!r->win_w){ r->display_us = 16667; __atomic_store_n(&r->win_h, g_race_h, __ATOMIC_RELEASE); __atomic_store_n(&r->win_w, g_race_w, __ATOMIC_RELEASE); }
        read_finish(0);
        if (pm_open() && t - g_shown_at > 120) present(1);                                  /* the menu stays alive while the game loads */
        const int32_t pub = __atomic_load_n(&r->published, __ATOMIC_ACQUIRE);
        Seg *s = &r->seg[next];
        if (!__atomic_load_n(&s->ready, __ATOMIC_ACQUIRE)){
            if (g_rd.f) read_finish(1);
            else nfs5_wait32(&r->published, pub, 4000000LL);
            continue;
        }
        const double b0 = now_ms(); if (nodraw){ if (s->has_present) usleep(25000); } else run_segment(s); busy += now_ms() - b0;
        const int pr = (int)s->has_present;
        __atomic_store_n(&s->ready, 0, __ATOMIC_RELEASE); nfs5_notify(&s->ready, ~0u);
        __atomic_add_fetch(&r->consumed, 1, __ATOMIC_ACQ_REL);
        if (pr){ __atomic_add_fetch(&r->presents_done, 1, __ATOMIC_ACQ_REL); nfs5_notify(&r->presents_done, ~0u); frames++; }
        next = (next + 1) % 3;
        t = now_ms();
        if (t - t0 >= 5000 && frames){
            fprintf(stderr, "[video] %dx%d %.1f fps, per frame: replay %.2f ms (cpu %.2f), swap %.2f ms, %u draws, %u clears; textures %ld MB\n", g_tw, g_th, frames * 1e3 / (t - t0),
                    (busy - g_swap_ms) / frames, (cpu_ms() - c0) / frames, g_swap_ms / frames, g_ndraw / frames, g_nclear / frames, g_tex_bytes >> 20);
            GLenum er; while ((er = glGetError())) fprintf(stderr, "[video] GL error %04x\n", er);
            t0 = t; c0 = cpu_ms(); frames = 0; busy = g_swap_ms = 0; g_ndraw = g_nclear = 0;
        }
    }
    SDL_GL_DeleteContext(g_ctx); SDL_DestroyWindow(g_win); SDL_Quit();
}
