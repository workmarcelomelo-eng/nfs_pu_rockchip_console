/* The page's side of the game's virtual network (web/src/net/lan.ts) for the native build: one TLS WebSocket to the online server's
 * switch, the mailbox of runtime/web/winsock_web.c on this side; and the part of web/src/online.ts that a private lobby needs (its two
 * letters).  The rest of the overlay is not here: this client never says that it would like to race, so nobody is asked for it.
 *
 * Private lobbies only (the default; NFS5_PUBLIC=1 lifts it): the server opens every room to all and makes it private at its creator's
 * word.  That word leaves here in one piece with the message that makes the room, "private 0" is not sent, a room that the server does
 * not confirm as private is left, and JOIN on an open one is refused (runtime/pu_online.c).
 *
 * NFS5_ONLINE=0 no network; NFS5_SERVER=host[:port]; NFS5_NETLOG=1.  libssl is opened at run time (3 or 1.1). */
#include "web_native.h"
#include "host_sdl.h"
#include "../runtime/web/net_proto.h"
#include <ctype.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/random.h>
#include <sys/socket.h>

#define LAN_PROTO "2"                 /* web/src/net/lan.ts LAN_PROTO: the messages of a race are those of this source */
#define LOG(...) do { fprintf(stderr, "[lan] " __VA_ARGS__); fputc('\n', stderr); } while (0)
enum { ENTRY_CTL = 9443, K_HELLO = 0x40, K_MATCH = 0x50 };
#define SERVER_VIP 0x0A4D0001u
static double now(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
int net_private_only(void){ static int v = -1; if (v < 0){ const char *e = getenv("NFS5_PUBLIC"); v = !(e && *e == '1'); } return v; }

/* ---- OpenSSL ---- */
static struct {
    void *(*TLS_client_method)(void), *(*SSL_CTX_new)(const void *), *(*SSL_new)(void *);
    int (*SSL_CTX_set_default_verify_paths)(void *), (*SSL_CTX_load_verify_locations)(void *, const char *, const char *);
    void (*SSL_CTX_set_verify)(void *, int, void *);
    long (*SSL_ctrl)(void *, int, long, void *);
    int (*SSL_set1_host)(void *, const char *), (*SSL_set_fd)(void *, int), (*SSL_connect)(void *), (*SSL_read)(void *, void *, int), (*SSL_write)(void *, const void *, int),
        (*SSL_get_error)(const void *, int), (*SSL_shutdown)(void *), (*SSL_pending)(const void *);
    long (*SSL_get_verify_result)(const void *);
    void (*SSL_free)(void *);
    void (*ERR_clear_error)(void);
} S;
static void *g_ctx;
static int ssl_load(void){
    if (g_ctx) return 1;
    void *h = dlopen("libssl.so.3", RTLD_NOW | RTLD_GLOBAL); if (!h) h = dlopen("libssl.so.1.1", RTLD_NOW | RTLD_GLOBAL);
    if (!h){ LOG("no libssl: %s", dlerror()); return 0; }
    #define F(n) if (!(*(void **)&S.n = dlsym(h, #n))){ LOG("libssl has no " #n); return 0; }
    F(TLS_client_method) F(SSL_CTX_new) F(SSL_new) F(SSL_CTX_set_default_verify_paths) F(SSL_CTX_load_verify_locations) F(SSL_CTX_set_verify) F(SSL_ctrl) F(SSL_set1_host) F(SSL_set_fd)
    F(SSL_connect) F(SSL_read) F(SSL_write) F(SSL_get_error) F(SSL_shutdown) F(SSL_pending) F(SSL_get_verify_result) F(SSL_free) F(ERR_clear_error)
    void *c = S.SSL_CTX_new(S.TLS_client_method());
    if (!c) return 0;
    S.SSL_CTX_set_default_verify_paths(c);
    if (access("/etc/ssl/certs/ca-certificates.crt", R_OK) == 0) S.SSL_CTX_load_verify_locations(c, "/etc/ssl/certs/ca-certificates.crt", 0);
    S.SSL_CTX_set_verify(c, 1 /* SSL_VERIFY_PEER */, 0);
    g_ctx = c; return 1;
}

/* ---- the connection ---- */
static double g_pinged; static volatile int g_ping = -1;
static int g_fd = -1; static void *g_ssl;
static uint8_t g_in[1 << 17]; static size_t g_inn;
static net_mailbox *M;
static char g_sid[33];
static uint32_t ld(volatile uint32_t *p){ return __atomic_load_n(p, __ATOMIC_ACQUIRE); }
static void st(volatile uint32_t *p, uint32_t v){ __atomic_store_n(p, v, __ATOMIC_RELEASE); }
static int g_online, g_talks, g_hadvip, g_dead, g_log;
static double g_heard, g_started, g_opened, g_retry, g_backoff = 500, g_silent = 4000, g_told;
static double g_asked, g_busy;         /* sent and nothing heard since; the last traffic of the game's */
static uint64_t g_sent, g_recv;

static int wait_io(int r, int ms){       /* 1 again, 0 over */
    const int e = S.SSL_get_error(g_ssl, r);
    if (e != 2 && e != 3) return 0;
    struct pollfd p = { g_fd, e == 2 ? POLLIN : POLLOUT, 0 };
    return poll(&p, 1, ms) > 0;
}
static int put(const void *b, size_t n){
    const uint8_t *p = b; const double end = now() + 5000;
    while (n){ S.ERR_clear_error(); const int r = S.SSL_write(g_ssl, p, (int)n); if (r > 0){ p += r; n -= (size_t)r; continue; } if (now() > end || !wait_io(r, 1000)) return 0; }
    return 1;
}
/* one WebSocket frame, or two in one piece */
static size_t ws_frame(uint8_t *o, int op, const uint8_t *p, size_t n){
    size_t k = 0; uint8_t m[4]; if (getrandom(m, 4, 0) != 4) memset(m, 0x5a, 4);
    o[k++] = (uint8_t)(0x80 | op);
    if (n < 126) o[k++] = (uint8_t)(0x80 | n); else { o[k++] = 0x80 | 126; o[k++] = (uint8_t)(n >> 8); o[k++] = (uint8_t)n; }
    memcpy(o + k, m, 4); k += 4;
    for (size_t i = 0; i < n; i++) o[k + i] = p[i] ^ m[i & 3];
    return k + n;
}
static int ws_send(int op, const uint8_t *p, size_t n){ uint8_t b[2048]; return n <= 1600 && put(b, ws_frame(b, op, p, n)); }
static void drop(void){
    if (g_ssl){ S.SSL_free(g_ssl); g_ssl = 0; }
    if (g_fd >= 0){ close(g_fd); g_fd = -1; }
    g_inn = 0; g_online = 0; g_ping = -1; g_pinged = 0; if (M) st(&M->page_state, NET_PAGE_OFFLINE);
}
static void closed(const char *why){
    const int lived = g_opened && now() - g_opened >= 10000;
    if (g_fd >= 0 || g_opened) LOG("connection closed: %s", why);
    drop();
    if (lived) g_backoff = 500;
    uint8_t r = 128; (void)!getrandom(&r, 1, 0);
    g_retry = now() + (lived ? 30 : g_backoff * (0.75 + r / 510.0));
    g_backoff = g_backoff * 2 > 15000 ? 15000 : g_backoff * 2; g_opened = 0;
}

/* ---- lines to the game's own windows (runtime/pu_online.c's block) ---- */
typedef struct { uint32_t magic, in_n, out_n, line; volatile uint32_t beat, in_head, in_tail, out_head, out_tail; uint32_t pad[7]; char text[]; } Box;
static pthread_mutex_t g_box_mx = PTHREAD_MUTEX_INITIALIZER;
static Box *box(void){ return __atomic_load_n(&g_host_block[8], __ATOMIC_ACQUIRE); }
static void to_game(const char *s){
    Box *b = box(); if (!b) return;
    pthread_mutex_lock(&g_box_mx);
    const uint32_t h = b->in_head;
    if (h - __atomic_load_n(&b->in_tail, __ATOMIC_ACQUIRE) < b->in_n){ snprintf(b->text + (h % b->in_n) * b->line, b->line, "%s", s); __atomic_store_n(&b->in_head, h + 1, __ATOMIC_RELEASE); }
    pthread_mutex_unlock(&g_box_mx);
}
const char *pu_tr(const char *s);     /* linux/ptbr.c */
static void tell(const char *s){ char t[300]; snprintf(t, sizeof t, "msg %s", pu_tr(s)); LOG("%s", s); to_game(t); }

/* ---- the two letters of a private lobby: d-pad, A = in, B = no (input_sdl.c) ---- */
static const char ABC[] = "ABCDEFGHJKLMNPQRSTUVWXYZ";            /* match.mjs LETTERS */
enum { WIN = 7001 };
static volatile int g_code_on; static int g_code_at, g_code[2]; static unsigned g_code_game; static char g_code_name[48];
static volatile int g_code_send;
static void code_text(const char *how, const char *tail){
    char t[400], s[300], l[2][8];
    for (int i = 0; i < 2; i++) snprintf(l[i], sizeof l[i], g_code_at == i ? "[%c]" : " %c ", ABC[g_code[i]]);
    snprintf(s, sizeof s, pu_tr("Private lobby: %s. Its code:  %s %s   (d-pad, lower button = join, right button = back)"), g_code_name, l[0], l[1]);
    snprintf(t, sizeof t, "%s %d\t%s%s", how, WIN, s, tail); to_game(t);
}
int net_code_active(void){ return g_code_on; }
void net_code_key(int dx, int dy){
    if (!g_code_on) return;
    if (dx) g_code_at = dx > 0; if (dy) g_code[g_code_at] = (g_code[g_code_at] - dy + 24) % 24;
    code_text("text", "");
}
void net_code_done(int ok){
    if (!g_code_on) return;
    g_code_on = 0; char t[32]; snprintf(t, sizeof t, "close %d", WIN); to_game(t);
    if (ok) __atomic_store_n(&g_code_send, 1, __ATOMIC_RELEASE);
}
static int g_show;                      /* the room's page came up: its code for the creator (the server's chat line comes before the page) */
static void from_game(void){
    Box *b = box(); if (!b) return;
    uint32_t t = b->out_tail;
    for (; t != __atomic_load_n(&b->out_head, __ATOMIC_ACQUIRE); t++){
        char l[512]; snprintf(l, sizeof l, "%s", b->text + (size_t)b->in_n * b->line + (t % b->out_n) * b->line);
        unsigned id; int k = 0;
        if (sscanf(l, "private %u %n", &id, &k) == 1 && k){
            g_code_game = id; snprintf(g_code_name, sizeof g_code_name, "%s", l + k); g_code[0] = g_code[1] = g_code_at = 0; g_code_on = 1; char b[40]; snprintf(b, sizeof b, "\t%s\t%s", pu_tr("join"), pu_tr("back")); code_text("win", b);
        } else if (!strncmp(l, "win 7001 ", 9)){ if (g_code_on && !strcmp(l + 9, "busy")) g_code_on = 0; else if (g_code_on) net_code_done(!strcmp(l + 9, "yes")); }
        else if (!strncmp(l, "at ", 3)){ static int was; const int in = !strncmp(l, "at room", 7); if (in && !was) g_show = 1; if (strncmp(l, "at other", 8)) was = in; }
        else if (!strncmp(l, "went ", 5) && strcmp(l + 5, "ok")) tell("Could not get into the lobby.");
    }
    __atomic_store_n(&b->out_tail, t, __ATOMIC_RELEASE);
}

/* ---- frames ---- */
static void be32(uint8_t *p, uint32_t v){ p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static uint32_t rd32(const uint8_t *p){ return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static int say(const char *json){
    uint8_t f[600] = { K_MATCH }; const size_t n = strlen(json); if (n > sizeof f - 16) return 0;
    be32(f + 4, ld(&M->vip)); memcpy(f + 16, json, n); return ws_send(2, f, 16 + n);
}
static size_t ctl_frame(uint8_t *f, const char *text){
    memset(f, 0, 16); f[0] = 1; be32(f + 4, ld(&M->vip)); be32(f + 8, SERVER_VIP); f[12] = f[14] = ENTRY_CTL >> 8; f[13] = f[15] = ENTRY_CTL & 255;
    const size_t n = strlen(text); memcpy(f + 16, text, n); return 16 + n;
}
/* the game's reliable frames without an answer, by its port; control lines of a break (lan.ts keep / confirmed) */
typedef struct { uint16_t port, seq, n; uint8_t f[16 + 7 + 256]; } Kept;
static Kept g_kept[128]; static int g_nkept;
static struct { uint16_t n; uint8_t f[16 + 512]; } g_lines[8]; static int g_nlines;
static uint16_t g_logins[16]; static int g_nlogins;
static int later(int a, int b){ return (a - b + 0xfffc) % 0xfffc < 0x7ffe; }
static void unkeep(uint16_t port, int ack){ int k = 0; for (int i = 0; i < g_nkept; i++) if (!(g_kept[i].port == port && (ack < 0 || later(ack, g_kept[i].seq)))){ if (k != i) g_kept[k] = g_kept[i]; k++; } g_nkept = k; }
static void login(uint16_t port, int on){
    int k = 0; for (int i = 0; i < g_nlogins; i++) if (g_logins[i] != port) g_logins[k++] = g_logins[i];
    g_nlogins = k; if (on && k < 16) g_logins[g_nlogins++] = port;
}
static uint8_t g_join[16 + 0x100]; static size_t g_joinn; static int g_again;      /* the login, once more after a connection that said nothing to it (a lost line; not the bad entry address of 2026-12-29, win32_ext.c "Primary Address") */
static void new_sid(void){ uint8_t r[16]; if (getrandom(r, 16, 0) == 16) for (int i = 0; i < 16; i++) sprintf(g_sid + 2 * i, "%02x", r[i]); }
static void keep(const uint8_t *f, size_t n, uint16_t port){
    if (f[0] != 1 || n < 17) return;
    if ((f[14] << 8 | f[15]) == ENTRY_CTL){ if (!g_online && g_nlines < 8 && n <= sizeof g_lines[0].f){ memcpy(g_lines[g_nlines].f, f, n); g_lines[g_nlines++].n = (uint16_t)n; } return; }
    if (f[16] == 0x6a && n <= sizeof g_join){ memcpy(g_join, f, n); g_joinn = n; }
    if (f[16] == 0x6a || f[16] == 0x62){ unkeep(port, -1); login(port, 0); if (!g_nlogins) g_talks = 0; }
    if (f[16] != 0x3d || n < 23) return;
    const int seq = f[19] << 8 | f[20];
    if (seq >= 0xfffc || n > sizeof g_kept[0].f) return;
    for (int i = 0; i < g_nkept; i++) if (g_kept[i].port == port && g_kept[i].seq == seq) return;
    if (g_nkept == 128){ memmove(g_kept, g_kept + 1, 127 * sizeof *g_kept); g_nkept--; }
    Kept *k = &g_kept[g_nkept++]; k->port = port; k->seq = (uint16_t)seq; k->n = (uint16_t)n; memcpy(k->f, f, n);
}

/* ---- our room is a private one ---- */
static int g_host, g_priv, g_tries; static double g_host_at; static char g_room[3];
static int makes_room(const uint8_t *f, size_t n){ return f[0] == 1 && n >= 16 + 7 + 4 + 0x4c && f[16] == 0x3d && (f[19] << 8 | f[20]) < 0xfffc && f[23] == 0xb4; }
static void room_heard(const uint8_t *p, size_t n){                     /* a frame's payload from the server */
    if (n < 11 || p[0] != 0x3d) return;
    if (p[7] == 0xb2 && p[8] == 0xff && p[9] == 0xff){ if (g_host) LOG("out of the room"); g_host = g_priv = 0; }      /* leaveGame: back in the lobby */
    if (p[7] == 0xbb && g_host){ char t[260]; size_t k = 0; for (size_t i = 11; i < n && k < sizeof t - 1 && p[i]; i++) t[k++] = (char)p[i]; t[k] = 0;
        const char *c = strstr(t, "Private lobby: nobody will be asked. Code: ");
        if (c && !g_priv){ g_priv = 1; snprintf(g_room, sizeof g_room, "%.2s", c + 43); LOG("the room is private %.0f ms after it was made; code %.2s", now() - g_host_at, c + 43); } }
}
static void room_watch(void){
    if (g_show && !g_host) g_show = 0;
    if (g_show && g_priv){ g_show = 0; char t[160]; snprintf(t, sizeof t, pu_tr("Private lobby. Your friends join with this code:  %s"), g_room); tell(t); }
    if (!g_host || g_priv || !g_online || !net_private_only()) return;
    const double t = now() - g_host_at;
    if (t > 8000){ LOG("the server does not make the room private: leaving"); uint8_t c[2] = { 1001 >> 8, 1001 & 255 }; ws_send(8, c, 2); drop(); g_dead = 1; g_host = 0;
        tell("The lobby could not be made private: offline."); return; }
    if (t > 2000.0 * (g_tries + 1)){ g_tries++; uint8_t f[64]; ws_send(2, f, ctl_frame(f, "private 1")); }
}

static void dump(const char *w, const uint8_t *f, size_t n){ char t[200]; int k = 0; for (size_t i = 0; i < n && i < 48; i++) k += snprintf(t + k, sizeof t - (size_t)k, "%02x%s", f[i], i == 15 ? " " : ""); LOG("%.0f %s %zu: %s", now(), w, n, t); }
int net_ping_ms(void){ return g_ping; }
int net_playing(void){ return g_nlogins > 0; }
static volatile int g_mute;
static void flush_tx(void){
    if (!g_online && !g_hadvip) return;             /* the first connection is on its way: they wait in the ring */
    if (g_online && ld(&M->tx_head) != M->tx_tail){ g_busy = now(); if (!g_asked) g_asked = g_busy; }
    uint32_t tail = M->tx_tail; const uint32_t head = ld(&M->tx_head);
    for (; tail != head; tail++){
        const net_slot *s = (const net_slot *)((uint8_t *)M + M->tx_off + (tail % M->tx_slots) * NET_SLOT_BYTES);
        const uint32_t n = s->len < NET_MAX_PAYLOAD ? s->len : NET_MAX_PAYLOAD;
        uint8_t f[16 + NET_MAX_PAYLOAD]; memset(f, 0, 16);
        f[0] = (uint8_t)s->kind; be32(f + 4, ld(&M->vip)); be32(f + 8, s->dst_ip);
        f[12] = (uint8_t)(s->src_port >> 8); f[13] = (uint8_t)s->src_port; f[14] = (uint8_t)(s->dst_port >> 8); f[15] = (uint8_t)s->dst_port;
        memcpy(f + 16, s->data, n);
        const int ctl = f[0] == 1 && s->dst_port == ENTRY_CTL;
        if (ctl && net_private_only() && n == 9 && !memcmp(f + 16, "private 0", 9)){ LOG("\"private 0\" not sent"); continue; }
        const int makes = net_private_only() && makes_room(f, 16 + n);
        keep(f, 16 + n, s->src_port);
        if (makes && !g_host){ g_host = 1; g_priv = 0; g_tries = 0; g_host_at = now(); LOG("a room is made, private from the start"); }
        if (makes && !g_priv && !g_online){ uint8_t c[64]; const size_t k = ctl_frame(c, "private 1"); keep(c, k, ENTRY_CTL); }
        if (!g_online){ M->tx_offline_drop++; continue; }
        if (g_mute) continue;
        uint8_t o[2048]; size_t k = ws_frame(o, 2, f, 16 + n);
        if (makes && !g_priv){ uint8_t c[64]; const size_t m = ctl_frame(c, "private 1"); k += ws_frame(o + k, 2, c, m); }
        if (!put(o, k)){ closed("cannot send"); continue; }
        g_sent++; if (g_log > 1) dump("tx", f, 16 + n);
    }
    st(&M->tx_tail, tail);
}
static void receive(const uint8_t *b, size_t len){
    if (len < 16) return;
    if (g_log > 1) dump("rx", b, len);
    const double was = g_heard; g_heard = now(); g_asked = 0;
    if (b[0] == K_HELLO){
        const int same = len > 16 && b[16] == 1;
        if (g_nlogins && g_hadvip && !same) tell("You were away too long, your place in the game is gone. Please go online again.");
        else if (g_told) tell("Connected again.");
        g_told = 0; g_busy = now(); if (!same){ g_nlogins = 0; g_nkept = 0; g_host = g_priv = 0; }
        st(&M->vip, rd32(b + 4)); st(&M->netmask, rd32(b + 8)); st(&M->generation, M->generation + 1);
        g_online = 1; g_hadvip = 1; st(&M->page_state, NET_PAGE_ONLINE);
        LOG("online as %u.%u.%u.%u%s", b[4], b[5], b[6], b[7], same ? " (the place is kept)" : "");
        if (same) for (int i = 0; i < g_nkept; i++) ws_send(2, g_kept[i].f, g_kept[i].n);
        if (same) for (int i = 0; i < g_nlines; i++) ws_send(2, g_lines[i].f, g_lines[i].n);
        g_nlines = 0;
        if (g_again && !same && g_joinn){ LOG("the login again"); be32(g_join + 4, ld(&M->vip)); ws_send(2, g_join, g_joinn); g_asked = now(); }
        g_again = 0; return;
    }
    const uint8_t *p = b + 16; const size_t n = len - 16;
    if (b[0] == K_MATCH){
        char t[601]; const size_t k = n < 600 ? n : 600; memcpy(t, p, k); t[k] = 0;
        if (strstr(t, "\"t\":\"code\"")){
            if (strstr(t, "\"ok\":true")){ char g[40]; snprintf(g, sizeof g, "go %u may", g_code_game); to_game(g); }
            else tell(strstr(t, "\"gone\":true") ? "This lobby is not there any more." : strstr(t, "\"wait\":0") ? "Wrong code." : "Too many wrong codes. Wait a minute.");
        }
        return;
    }
    const uint16_t port = (uint16_t)(b[14] << 8 | b[15]);
    if (b[0] == 1 && n == 1 && p[0] == 0x2a){ g_talks = 1; login(port, 1); if (g_heard - was < 2000) g_silent = 4000; }
    if (b[0] == 1 && n >= 6 && p[0] == 0x3d){ const int ack = p[1] << 8 | p[2]; if (ack < 0xfffc) unkeep(port, ack); room_heard(p, n); }
    if (n > NET_MAX_PAYLOAD) return;
    const uint32_t head = M->rx_head;
    if (head - ld(&M->rx_tail) >= M->rx_slots){ M->rx_full_drop++; return; }
    net_slot *s = (net_slot *)((uint8_t *)M + M->rx_off + (head % M->rx_slots) * NET_SLOT_BYTES);
    s->len = (uint32_t)n; s->kind = b[0]; s->src_ip = rd32(b + 4); s->dst_ip = rd32(b + 8); s->src_port = (uint16_t)(b[12] << 8 | b[13]); s->dst_port = port; s->t_ms = 0;
    memcpy(s->data, p, n);
    st(&M->rx_head, head + 1); __atomic_add_fetch(&M->rx_bell, 1, __ATOMIC_RELEASE); nfs5_notify(&M->rx_bell, ~0u);
    g_recv++;
}
/* the whole frames in the buffer; 0: the connection is over */
static int parse(void){
    size_t o = 0;
    while (g_inn - o >= 2){
        const uint8_t *b = g_in + o; const int op = b[0] & 15; size_t n = b[1] & 127, h = 2;
        if (b[1] & 128 || n == 127){ closed("a frame that is none"); return 0; }
        if (n == 126){ if (g_inn - o < 4) break; n = (size_t)b[2] << 8 | b[3]; h = 4; }
        if (g_inn - o < h + n) break;
        if (op == 2) receive(b + h, n);
        else if (op == 9 && n <= 125){ g_heard = now(); if (!ws_send(10, b + h, n)){ closed("cannot send"); return 0; } }
        else if (op == 10 && n == 8){ double t; memcpy(&t, b + h, 8); const double d = now() - t; if (d >= 0 && d < 60000) g_ping = (int)(d + 0.5); }      /* our own ping's answer */
        else if (op == 8){ LOG("the server says goodbye, code %d", n >= 2 ? b[h] << 8 | b[h + 1] : 0); closed("goodbye"); return 0; }
        o += h + n;
    }
    memmove(g_in, g_in + o, g_inn - o); g_inn -= o; return 1;
}
static int read_some(void){
    for (;;){
        S.ERR_clear_error();
        const int r = S.SSL_read(g_ssl, g_in + g_inn, (int)(sizeof g_in - g_inn));
        if (r <= 0){ const int e = S.SSL_get_error(g_ssl, r); if (e == 2 || e == 3) return 1; closed("by the server or the network"); return 0; }
        g_inn += (size_t)r;
        if (!parse()) return 0;
    }
}
static int tcp(const char *host, const char *port){
    struct addrinfo hint = { .ai_socktype = SOCK_STREAM }, *l = 0; int fd = -1;
    const int e = getaddrinfo(host, port, &hint, &l); if (e){ LOG("%s: %s", host, gai_strerror(e)); return -1; }
    for (struct addrinfo *a = l; a && fd < 0; a = a->ai_next){
        fd = socket(a->ai_family, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0); if (fd < 0) continue;
        int bad = 0; socklen_t bl = sizeof bad; struct pollfd p = { fd, POLLOUT, 0 };
        if (connect(fd, a->ai_addr, a->ai_addrlen) && (errno != EINPROGRESS || poll(&p, 1, 5000) <= 0 || getsockopt(fd, SOL_SOCKET, SO_ERROR, &bad, &bl) || bad)){ close(fd); fd = -1; }
    }
    freeaddrinfo(l); if (fd < 0){ LOG("no way to %s", host); return -1; }
    const int one = 1; setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one); return fd;
}
/* two servers to choose from in the port's menu: ours (NFS5_SERVER) and the project's own, the international one */
#define OFFICIAL "nfs5-reforged.duckdns.org"
static volatile int g_srv_want; static int g_srv;      /* 1: the international one */
int net_server_two(void){ const char *e = getenv("NFS5_SERVER"); return e && *e && strcmp(e, OFFICIAL) && strcmp(e, OFFICIAL ":443"); }
void net_server_set(int official){ g_srv_want = official != 0; }
int net_server_waits(void){ return g_srv_want != __atomic_load_n(&g_srv, __ATOMIC_ACQUIRE) && g_nlogins > 0; }
static void open_ws(void){
    char host[128]; snprintf(host, sizeof host, "%s", net_server_two() && !g_srv ? getenv("NFS5_SERVER") : OFFICIAL);
    const char *port = "443"; char *c = strchr(host, ':'); if (c){ *c = 0; port = c + 1; }
    st(&M->page_state, NET_PAGE_CONNECTING); g_started = now(); g_talks = 0; g_opened = 0;
    if ((g_fd = tcp(host, port)) < 0){ closed("no connection"); return; }
    g_ssl = S.SSL_new(g_ctx); S.SSL_ctrl(g_ssl, 55 /* SET_TLSEXT_HOSTNAME */, 0, host); S.SSL_set1_host(g_ssl, host); S.SSL_set_fd(g_ssl, g_fd);
    int r; const double end = now() + 8000;
    while ((r = S.SSL_connect(g_ssl)) != 1) if (now() > end || !wait_io(r, 3000)){ LOG("TLS with %s failed, certificate check %ld", host, S.SSL_get_verify_result(g_ssl)); closed("no TLS"); return; }
    uint8_t k[16]; if (getrandom(k, 16, 0) != 16){ closed("no random numbers"); return; }
    static const char B[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; char key[25]; int j = 0;
    for (int i = 0; i < 15; i += 3){ const uint32_t v = (uint32_t)k[i] << 16 | (uint32_t)k[i + 1] << 8 | k[i + 2]; for (int s = 18; s >= 0; s -= 6) key[j++] = B[v >> s & 63]; }
    key[j++] = B[k[15] >> 2]; key[j++] = B[(k[15] & 3) << 4]; key[j++] = '='; key[j++] = '='; key[j] = 0;
    char q[700]; const int n = snprintf(q, sizeof q, "GET /lan?p=" LAN_PROTO "&v=rg52-1 HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
        "Sec-WebSocket-Key: %s\r\nSec-WebSocket-Protocol: nfs5, s%s\r\nUser-Agent: nfs5-native\r\n\r\n", host, key, g_sid);
    if (!put(q, (size_t)n)){ closed("cannot send"); return; }
    size_t got = 0; char *body = 0;
    while (!body){
        r = S.SSL_read(g_ssl, g_in + got, (int)(4000 - got));
        if (r <= 0){ if (now() > end || !wait_io(r, 3000)){ closed("no answer"); return; } continue; }
        got += (size_t)r; g_in[got] = 0; body = strstr((char *)g_in, "\r\n\r\n"); if (!body && got >= 3999){ closed("a strange answer"); return; }
    }
    if (strncmp((char *)g_in, "HTTP/1.1 101", 12)){ LOG("refused: %.40s", (char *)g_in); g_backoff = g_backoff < 4000 ? 4000 : g_backoff; closed("refused"); return; }
    const size_t used = (size_t)(body + 4 - (char *)g_in); g_inn = got - used; memmove(g_in, g_in + used, g_inn);
    g_opened = g_heard = now(); LOG("connected to %s, certificate checked", host);
    parse();
}
static volatile int g_bye;               /* 1 wanted, 2 done */
static void *net_thread(void *u){
    (void)u; prctl(PR_SET_NAME, "nfs5-net");
    new_sid();
    const char *e = getenv("NFS5_NETLOG"); g_log = e ? atoi(e) : 0;
    double stat = 0; uint64_t s0 = 0, r0 = 0;
    for (;;){
        if (!M && !(M = __atomic_load_n(&g_host_block[7], __ATOMIC_ACQUIRE))){ usleep(50000); continue; }
        if (g_bye){ if (g_ssl){ const uint8_t c[2] = { 1001 >> 8, 1001 & 255 }; ws_send(8, c, 2); S.SSL_shutdown(g_ssl); drop(); } g_bye = 2; return 0; }
        from_game();
        if (g_srv_want != g_srv && !g_nlogins && !g_again && ld(&M->tx_head) == M->tx_tail && (!g_ssl || now() - g_busy > 2000)){
            /* never under a room or a race: the player has left first. 2 s: on its way out the game logs in and out once more */
            if (g_ssl){ const uint8_t c[2] = { 1001 >> 8, 1001 & 255 }; ws_send(8, c, 2); drop(); }
            __atomic_store_n(&g_srv, g_srv_want, __ATOMIC_RELEASE); new_sid(); g_hadvip = 0; g_opened = 0; g_told = 0; g_nkept = 0; g_nlines = 0; g_joinn = 0; g_host = g_priv = 0; g_dead = 0; g_retry = 0; g_backoff = 500;
            LOG("the server is %s now", g_srv ? "the international one" : "ours");
        }
        if (g_dead || !ld(&M->want)){ M->tx_tail = ld(&M->tx_head); usleep(50000); continue; }
        if (!g_ctx && !ssl_load()){ tell("No online play: libssl is missing."); g_dead = 1; continue; }
        const double t = now();
        /* no line before the player goes online, none while nothing needs it */
        const int needed = g_nlogins || g_again || ld(&M->tx_head) != M->tx_tail;
        if (!g_ssl && !needed){ g_hadvip = 0; g_backoff = 500; usleep(10000); continue; }
        if (g_ssl && g_online && !needed && t - g_busy > 45000){ const uint8_t c[2] = { 1001 >> 8, 1001 & 255 }; ws_send(8, c, 2); drop(); g_hadvip = 0; g_opened = 0; LOG("not needed any more: disconnected"); continue; }
        if (!g_ssl){ if (t >= g_retry) open_ws(); else { flush_tx(); usleep(10000); } continue; }
        struct pollfd p = { g_fd, POLLIN, 0 };
        const int rd = S.SSL_pending(g_ssl) > 0 ? 1 : poll(&p, 1, 3);
        if (rd > 0 && !read_some()) continue;
        flush_tx(); if (!g_ssl) continue;
        if (g_online && now() - g_pinged > 2000){ g_pinged = now(); if (!ws_send(9, (const uint8_t *)&g_pinged, 8)){ closed("cannot send"); continue; } }
        room_watch(); if (!g_ssl) continue;
        if (__atomic_exchange_n(&g_code_send, 0, __ATOMIC_ACQ_REL)){                 /* a page has to say who it is first: not one to be asked */
            char j[120]; say("{\"t\":\"me\",\"yes\":false,\"join\":false,\"ask\":false,\"races\":false,\"where\":\"other\",\"act\":true,\"hid\":false,\"name\":\"\"}");
            snprintf(j, sizeof j, "{\"t\":\"code\",\"game\":%u,\"code\":\"%c%c\"}", g_code_game, ABC[g_code[0]], ABC[g_code[1]]); say(j);
        }
        if (g_nlogins && g_talks && now() - g_heard > 2500 && !g_told){ g_told = now(); tell("Connection lost, reconnecting..."); }
        if (!g_talks && g_asked && now() - g_asked > 6000){ g_asked = 0; if (!g_nlogins){ new_sid(); g_again = 1; } g_mute = 0; closed("no answer to the game"); g_retry = now(); continue; }
        if (g_talks && now() - g_heard > g_silent){ g_silent = g_silent * 2 > 16000 ? 16000 : g_silent * 2; uint8_t c[2] = { 4000 >> 8, 4000 & 255 }; ws_send(8, c, 2); closed("silent"); g_retry = now(); }
        if (g_log && t - stat > 5000){ if (stat) LOG("sent %.0f/s, received %.0f/s, full %u, offline %u, kept %d", (double)(g_sent - s0) * 1e3 / (t - stat), (double)(g_recv - r0) * 1e3 / (t - stat), M->rx_full_drop, M->tx_offline_drop, g_nkept); stat = t; s0 = g_sent; r0 = g_recv; }
    }
    return 0;
}
void net_test_mute(void){ g_mute = 1; }      /* tests: nothing is sent until the line is a new one */
void net_test_drop(void){ if (g_fd >= 0) shutdown(g_fd, SHUT_RDWR); }      /* tests: the line breaks */
static pthread_t g_thread;
void net_init(void){ const char *e = getenv("NFS5_ONLINE"); if (e && *e == '0') return; signal(SIGPIPE, SIG_IGN); pthread_create(&g_thread, 0, net_thread, 0); }
/* the game ends: a goodbye, so that the server does not keep a place for us */
void net_bye(void){ if (!g_thread || !M) return; g_bye = 1; for (int i = 0; i < 60 && g_bye != 2; i++) usleep(10000); }
