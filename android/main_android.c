/* Clockwise & family - Android version.
 *
 * The same engine as the other versions (core.h). This file is only the "platform": every pet and speech bubble is its
 * own small overlay window (cropped to what can be seen, so touches round it reach the app underneath), and ropes,
 * lasers, dust and blood are drawn on one see-through layer that lets touches through. The Java side is in
 * android/src/mod/clockwise.
 *
 * Differences from the desktop versions: a finger is not a mouse pointer (pets only grab at it while it touches the
 * screen, and cannot carry it away), there are no windows to stand on (the screen edges and each other only), and
 * custom images are left out.
 */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <jni.h>
typedef unsigned long Window;
#define CW_CURSOR_GRAB 1
#define CW_TILT 1
#define CW_NO_CARRY 1
#define CW_ROPE 1
#define CW_AI 1
#define CW_MODS 1
#define CW_KEYBOARD 1                    /* they type on the one on the screen: keyboard.h */
#define CW_ASSET "Clockwise-android.apk"
static int g_draw = 1;
#define CW_DRAW_NOW g_draw
#include "core.h"
#include "ui.h"

/* ------------------------------------------------------------------ calls into Java (Overlay.java) */
static JNIEnv *g_env; static jclass g_cls;
static jmethodID m_under, m_tap, m_present, m_move, m_gone, m_bubble, m_bubbleAt, m_bubbleHide, m_windows, m_rope, m_blood, m_bloodClear,
                 m_store, m_load, m_soundLoad, m_soundPlay, m_menu, m_quit, m_side, m_tilt,
                 m_http, m_caps, m_look, m_shot, m_save, m_click, m_pen, m_type, m_keys, m_flash, m_key, m_front, m_talk, m_confirm, m_hideBox, m_settings, m_open, m_update, m_notice, m_modNotice;
#define CALL(m, ...) (*g_env)->CallStaticVoidMethod(g_env, g_cls, m, ##__VA_ARGS__)

static jintArray to_jints(const uint32_t *bits, int stride, int w, int h)   /* 0xAARRGGBB -> the byte order an Android bitmap wants, still premultiplied */
{
    jintArray a = (*g_env)->NewIntArray(g_env, w * h);
    if (!a) return NULL;
    jint *d = (*g_env)->GetIntArrayElements(g_env, a, NULL);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        uint32_t q = bits[(size_t)y * stride + x];
        d[(size_t)y * w + x] = (jint)((q & 0xFF00FF00u) | ((q >> 16) & 255) | ((q & 255) << 16));
    }
    (*g_env)->ReleaseIntArrayElements(g_env, a, d, 0);
    return a;
}
static void plat_rope(int id, const int *xy, int n)
{
    if (id >= WHO_COUNT) id += 1000 - WHO_COUNT;
    if (id < 0) return;
    jintArray a = NULL;
    if (n > 0 && xy) { a = (*g_env)->NewIntArray(g_env, n * 2); (*g_env)->SetIntArrayRegion(g_env, a, 0, n * 2, (const jint *)xy); }
    CALL(m_rope, id, a);
    if (a) (*g_env)->DeleteLocalRef(g_env, a);
}
static void sound_send(int kind, const unsigned char *wav, int len)
{
    jbyteArray a = (*g_env)->NewByteArray(g_env, len);
    (*g_env)->SetByteArrayRegion(g_env, a, 0, len, (const jbyte *)wav);
    CALL(m_soundLoad, kind, a);
    (*g_env)->DeleteLocalRef(g_env, a);
}
static void plat_evil_sound(int which)
{
    static int up[EVIL_SOUNDS];
    if (!up[which]) { sound_send(GUN_COUNT + which, EVIL_WAV(which), (int)EVIL_LEN(which)); up[which] = 1; }
    CALL(m_soundPlay, GUN_COUNT + which);
}

/* ------------------------------------------------------------------ text */
static void wc2u8(const wchar_t *w, char *o, int cap)
{
    int n = 0;
    for (; *w && n < cap - 5; w++) {
        unsigned c = (unsigned)*w;
        if (c < 0x80) o[n++] = (char)c;
        else if (c < 0x800) { o[n++] = (char)(0xC0 | (c >> 6)); o[n++] = (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) { o[n++] = (char)(0xE0 | (c >> 12)); o[n++] = (char)(0x80 | ((c >> 6) & 63)); o[n++] = (char)(0x80 | (c & 63)); }
        else { o[n++] = (char)(0xF0 | (c >> 18)); o[n++] = (char)(0x80 | ((c >> 12) & 63)); o[n++] = (char)(0x80 | ((c >> 6) & 63)); o[n++] = (char)(0x80 | (c & 63)); }
    }
    o[n] = 0;
}

/* ------------------------------------------------------------------ settings: key=value lines kept in the page's localStorage */
#define KV 1024
static struct { char k[96]; char v[300]; } g_kv[KV]; static int g_nkv;
static void kv_key(const wchar_t *sec, const wchar_t *key, char *o)
{
    char a[64], b[64]; wc2u8(sec, a, 64); wc2u8(key, b, 64); snprintf(o, 96, "%s.%s", a, b);
}
static void ini_save(void)
{
    static char buf[KV * 400];
    int n = 0;
    for (int i = 0; i < g_nkv && n < (int)sizeof(buf) - 420; i++) n += snprintf(buf + n, sizeof(buf) - n, "%s=%s\n", g_kv[i].k, g_kv[i].v);
    jbyteArray a = (*g_env)->NewByteArray(g_env, n);
    (*g_env)->SetByteArrayRegion(g_env, a, 0, n, (const jbyte *)buf);
    CALL(m_store, a);
    (*g_env)->DeleteLocalRef(g_env, a);
}
static char g_dir[512];
static int plat_custom_file(int slot, char *path, int cap)
{
    if (!g_dir[0]) return 0;
    snprintf(path, (size_t)cap, "%s/custom%d.cwc", g_dir, slot);
    return 1;
}
static void ini_load(void)
{
    static char buf[KV * 400];
    jbyteArray a = (jbyteArray)(*g_env)->CallStaticObjectMethod(g_env, g_cls, m_load);
    if (!a) return;
    int n = (*g_env)->GetArrayLength(g_env, a);
    if (n > (int)sizeof(buf) - 1) n = (int)sizeof(buf) - 1;
    (*g_env)->GetByteArrayRegion(g_env, a, 0, n, (jbyte *)buf);
    (*g_env)->DeleteLocalRef(g_env, a);
    buf[n] = 0;
    g_nkv = 0;
    for (char *line = strtok(buf, "\n"); line && g_nkv < KV; line = strtok(NULL, "\n")) {
        char *eq = strchr(line, '='); if (!eq) continue;
        *eq = 0;
        snprintf(g_kv[g_nkv].k, 96, "%s", line); snprintf(g_kv[g_nkv].v, 300, "%s", eq + 1); g_nkv++;
    }
}
static const char *kv_find(const char *k) { for (int i = 0; i < g_nkv; i++) if (!strcmp(g_kv[i].k, k)) return g_kv[i].v; return NULL; }
static void kv_set(const char *k, const char *v)
{
    for (int i = 0; i < g_nkv; i++) if (!strcmp(g_kv[i].k, k)) { snprintf(g_kv[i].v, 300, "%s", v); ini_save(); return; }
    if (g_nkv < KV) { snprintf(g_kv[g_nkv].k, 96, "%s", k); snprintf(g_kv[g_nkv].v, 300, "%s", v); g_nkv++; ini_save(); }
}
static int ini_get(const wchar_t *sec, const wchar_t *key, int def)
{
    char k[96]; kv_key(sec, key, k); const char *v = kv_find(k); return v ? atoi(v) : def;
}
static void ini_put(const wchar_t *sec, const wchar_t *key, int v)
{
    char k[96], b[32]; kv_key(sec, key, k); snprintf(b, sizeof b, "%d", v); kv_set(k, b);
}
static void ini_gets(const wchar_t *sec, const wchar_t *key, wchar_t *out, int cap)
{
    char k[96]; kv_key(sec, key, k); const char *v = kv_find(k); int n = 0;
    if (v) for (; v[n] && n < cap - 1; n++) out[n] = (unsigned char)v[n];
    out[n] = 0;
}
static void ini_puts(const wchar_t *sec, const wchar_t *key, const wchar_t *val)
{
    char k[96], b[300]; kv_key(sec, key, k); wc2u8(val, b, 300); kv_set(k, b);
}
/* ------------------------------------------------------------------ the screen, the finger, the pets */
static int g_vw = 1080, g_vh = 2000;          /* usable screen, pixels */
static double g_dpr = 2;                      /* pet scale for this screen */
static int g_px = -100000, g_py = -100000, g_pdown, g_off;
static int g_firing, g_fire_t, g_fire_who = -1;
static int g_quit;

typedef struct { uint32_t *bits; int w, h, x, y; int cx, cy, cw, ch; int bw, bh, bvis; uint32_t *crop; int crop_cap; } PetWin;   /* c*: the visible part */
#define PW(p) ((PetWin *)(p)->pdat)

static void plat_present(Pet *p, const uint32_t *bits, int W, int H, int x, int y, int alpha)
{
    PetWin *w = PW(p);
    if (!w || W <= 0 || H <= 0) return;
    if (W != w->w || H != w->h) w->bits = (uint32_t *)realloc(w->bits, (size_t)W * H * 4);
    if (!w->bits) return;
    memcpy(w->bits, bits, (size_t)W * H * 4);
    w->w = W; w->h = H; w->x = x; w->y = y;
    int x0 = W, y0 = H, x1 = 0, y1 = 0;
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++)
        if ((bits[(size_t)j * W + i] >> 24) > 8) { if (i < x0) x0 = i; if (i >= x1) x1 = i + 1; if (j < y0) y0 = j; y1 = j + 1; }
    if (x1 <= x0) { x0 = 0; y0 = 0; x1 = 1; y1 = 1; }
    /* windows are expensive to resize: keep a size in steps of 32 and only shrink when it is far too big */
    int nw = (x1 - x0 + 31) & ~31, nh = (y1 - y0 + 31) & ~31;
    if (nw < w->cw && nw > w->cw - 96) nw = w->cw;
    if (nh < w->ch && nh > w->ch - 96) nh = w->ch;
    x0 -= (nw - (x1 - x0)) / 2; if (x0 < 0) x0 = 0;
    w->cx = x0; w->cy = y0; w->cw = nw; w->ch = nh;
    if (nw * nh > w->crop_cap) { w->crop_cap = nw * nh; w->crop = (uint32_t *)realloc(w->crop, (size_t)w->crop_cap * 4); }
    if (!w->crop) { w->crop_cap = 0; return; }
    memset(w->crop, 0, (size_t)nw * nh * 4);
    for (int j = 0; j < nh && y0 + j < H; j++) memcpy(w->crop + (size_t)j * nw, bits + (size_t)(y0 + j) * W + x0, (size_t)(x0 + nw > W ? W - x0 : nw) * 4);
    jintArray a = to_jints(w->crop, nw, nw, nh);
    if (a) { CALL(m_present, p->who, a, w->cw, w->ch, x + x0, y + y0, alpha); (*g_env)->DeleteLocalRef(g_env, a); }
}
static void plat_move(Pet *p, int x, int y)
{
    PetWin *w = PW(p);
    if (!w) return;
    w->x = x; w->y = y;
    CALL(m_move, p->who, x + w->cx, y + w->cy, p->alpha);
}
static void plat_bubble_place(Pet *p)
{
    PetWin *w = PW(p);
    if (!w || p->b_life <= 0 || !w->bvis) return;
    double hx, hy; head_center(p, &hx, &hy);
    hy -= FS(p)->head_top10 * 0.1 * p->s + bubble_lift(p);
    int x = (int)lround(hx - p->b_w / 2.0), y = (int)lround(hy - p->b_h - 2 * p->s);
    if (x < p->work_l) x = p->work_l;
    if (x + p->b_w > p->work_r) x = p->work_r - p->b_w;
    if (y < p->work_t) y = p->work_t;
    CALL(m_bubbleAt, p->who, x, y, p->alpha);
}
static void plat_bubble_hide(Pet *p) { PetWin *w = PW(p); if (w && w->bvis) { w->bvis = 0; CALL(m_bubbleHide, p->who); } }
static jstring jstr(const wchar_t *w)
{
    jchar u[600]; int n = 0;
    for (; *w && n < 598; w++) {
        unsigned c = (unsigned)*w;
        if (c < 0x10000) u[n++] = (jchar)c;
        else { c -= 0x10000; u[n++] = (jchar)(0xD800 | (c >> 10)); u[n++] = (jchar)(0xDC00 | (c & 1023)); }
    }
    return (*g_env)->NewString(g_env, u, n);
}
static void plat_say(Pet *p, const wchar_t *text, int ticks)
{
    PetWin *w = PW(p);
    if (!w) return;
    jstring s = jstr(text);
    int wh = (*g_env)->CallStaticIntMethod(g_env, g_cls, m_bubble, p->who, s);
    (*g_env)->DeleteLocalRef(g_env, s);
    p->b_w = wh & 0xFFFF; p->b_h = (wh >> 16) & 0xFFFF;
    p->b_life = ticks * 3;
    w->bvis = 1;
    plat_bubble_place(p);
}
static void plat_pet_create(Pet *p)
{
    p->pdat = calloc(1, sizeof(PetWin));
    p->wnd = (Window)(0x7000 + p->who); p->bub = (Window)(0x7100 + p->who);
}
static int plat_button(void) { return g_pdown; }
static void plat_ghost_top(Pet *p) { (void)p; }      /* (taking the view out and in again would end the touch) */
static void plat_ghost_under(Pet *p) { if (g_env) CALL(m_under, p->who); }
static void plat_ghost_touch(Pet *p, int on) { if (g_env) CALL(m_tap, p->who, (jboolean)(on != 0)); }
static void plat_pet_destroy(Pet *p)
{
    PetWin *w = PW(p);
    if (!w) return;
    if (g_fire_who == p->who) { g_firing = 0; g_fire_who = -1; }
    CALL(m_gone, p->who);
    free(w->bits); free(w->crop); free(w); p->pdat = NULL;
}
static void plat_quit(void) { if (!g_quit) { g_quit = 1; CALL(m_quit); } }
static int plat_mon_at(double x, double y, int work[4], int mon[4]) { (void)x; (void)y; (void)work; (void)mon; return 0; }       /* there is one screen */
static void plat_pet_monitor(Pet *p)
{
    p->dpi_k = g_dpr;
    p->work_l = 0; p->work_t = 0; p->work_r = g_vw; p->work_b = g_vh;
    p->mon_l = 0; p->mon_t = 0; p->mon_r = g_vw; p->mon_b = g_vh;
}

/* there are no other windows to stand on */
/* The other apps' windows (split screen, pop-up windows, DeX), known only with the accessibility permission. front to back: */
#define AWINS 24
static struct { Window id; int x0, yt, x1, yb; } g_awin[AWINS]; static int g_nawin, g_await;
static int win_rect(Window w, int *x0, int *yt, int *x1, int *yb)
{
    for (int i = 0; i < g_nawin; i++) if (g_awin[i].id == w) { *x0 = g_awin[i].x0; *yt = g_awin[i].yt; *x1 = g_awin[i].x1; *yb = g_awin[i].yb; return 1; }
    return 0;
}
static void plat_win_nudge(Window w, int dx, int dy, int dw, int dh) { (void)w; (void)dx; (void)dy; (void)dw; (void)dh; }
static int g_bl_w;
static void plat_side(int side, int w, int h) { g_vw = w; g_vh = h; g_bl_w = 0; CALL(m_side, side); }      /* (g_bl_w: the blood is wiped) */
static void plat_tilt(int on) { CALL(m_tilt, (jboolean)on); }
static void read_windows(void)
{
    g_nawin = 0;
    if (!m_windows) return;
    jintArray a = (jintArray)(*g_env)->CallStaticObjectMethod(g_env, g_cls, m_windows);
    if (!a) return;
    int n = (*g_env)->GetArrayLength(g_env, a) / 5;
    for (int i = 0; i < n && g_nawin < AWINS; i++) {
        jint v[5]; (*g_env)->GetIntArrayRegion(g_env, a, i * 5, 5, v);
        if (v[3] - v[1] < 40 || v[4] - v[2] < 30) continue;
        g_awin[g_nawin].id = (Window)v[0] + 1; g_awin[g_nawin].x0 = v[1]; g_awin[g_nawin].yt = v[2]; g_awin[g_nawin].x1 = v[3]; g_awin[g_nawin].yb = v[4]; g_nawin++;
    }
    (*g_env)->DeleteLocalRef(g_env, a);
}
static void refresh_plats(void)
{
    plats_begin(); work_l = 0; work_t = 0; work_r = g_vw; work_b = g_vh;
    if (--g_await < 0) { g_await = 3; read_windows(); }        /* asking costs a little: not every time */
    for (int i = 0; i < g_nawin; i++) {
        int x0 = g_awin[i].x0, yt = g_awin[i].yt, x1 = g_awin[i].x1, yb = g_awin[i].yb;
        if (x1 - x0 >= g_vw - 2 && yb - yt >= g_vh * 9 / 10) break;      /* a full-screen app: nothing behind it shows */
        plats_window(g_awin[i].id, x0, yt, x1, yb, x1 - x0 >= 120 && yb - yt >= 80 && x0 < g_vw && x1 > 0 && yt > 0 && yt < g_vh);
    }
}

static double g_ex = -100000, g_ey = -100000;
static void pointer_pos(int *x, int *y) { *x = (int)lround(g_ex); *y = (int)lround(g_ey); }
static void cursor_warp(int x, int y) { (void)x; (void)y; }
static int mouse_buttons(void) { return g_pdown; }

static int pet_opaque_at(Pet *p, int x, int y)
{
    PetWin *w = PW(p);
    if (!w || !w->bits) return 0;
    int ix = x - w->x, iy = y - w->y;
    if (ix < 0 || iy < 0 || ix >= w->w || iy >= w->h) return 0;
    return (w->bits[(size_t)iy * w->w + ix] >> 24) > 60;
}
static Pet *pet_at(int x, int y)
{
    for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive && pet_opaque_at(&g_pets[i], x, y)) return &g_pets[i];
    return NULL;
}

/* ------------------------------------------------------------------ blood: one see-through layer over the screen */
static Blood *g_bl; static uint32_t *g_blbits;
static int g_bl_h, g_bl_idle;
static Blood *plat_blood(Pet *p, float *ox, float *oy)
{
    (void)p;
    if (g_bl && (g_bl_w != g_vw || g_bl_h != g_vh)) { free(g_bl); free(g_blbits); g_bl = NULL; g_blbits = NULL; CALL(m_bloodClear); }
    if (!g_bl) {
        g_blbits = (uint32_t *)calloc((size_t)g_vw * g_vh, 4);
        g_bl = (Blood *)malloc(sizeof(Blood));
        if (!g_blbits || !g_bl) { free(g_blbits); free(g_bl); g_blbits = NULL; g_bl = NULL; return NULL; }
        bl_init(g_bl, g_vw, g_vh, (float)p->s);
        g_bl->dirty = 0; g_bl_w = g_vw; g_bl_h = g_vh;
    }
    g_bl_idle = 0;
    *ox = 0; *oy = 0;
    return g_bl;
}
static void plat_blood_release(Pet *p) { if (g_bl) bl_release(g_bl, p); }
static void plat_blood_clear(void) { if (g_bl) bl_clear(g_bl); CALL(m_bloodClear); }
static void gore_track(void)        /* stains on an element move with it and go when it scrolls away */
{
    Blood *b = g_bl;
    void *done[48]; int nd = 0;
    for (int i = 0; i < BL_MAXS; i++) {
        BSplat *sp = &b->sp[i];
        if (!sp->used || !sp->tag) continue;
        void *tag = sp->tag;
        int seen = 0;
        for (int k = 0; k < nd; k++) if (done[k] == tag) seen = 1;
        if (seen) continue;
        if (nd < 48) done[nd++] = tag;
        int x0, yt, x1, yb;
        if (!win_rect((Window)tag, &x0, &yt, &x1, &yb)) { bl_drop_tag(b, tag); continue; }
        float cx = (float)x0, cy = (float)yt, dx = 0, dy = 0;
        int have = 0;
        for (int k = 0; k < BL_MAXS && !have; k++)
            if (b->sp[k].used && b->sp[k].tag == tag && !isnan(b->sp[k].refx)) { dx = cx - b->sp[k].refx; dy = cy - b->sp[k].refy; have = 1; }
        if (have && (fabsf(dx) > 0.5f || fabsf(dy) > 0.5f)) bl_move_tag(b, tag, dx, dy);
        for (int k = 0; k < BL_MAXS; k++) {
            BSplat *q = &b->sp[k];
            if (!q->used || q->tag != tag) continue;
            if (isnan(q->refx)) { q->refx = cx; q->refy = cy; }
            int on = 0;
            for (int j = 0; j < g_nplats && !on; j++)
                if (g_plats[j].win == (Window)tag && g_plats[j].x0 - 2 <= q->x && q->x <= g_plats[j].x1 + 2 && fabsf((float)g_plats[j].y - q->y) < 3) on = 1;
            if (!on) bl_kill_splat(b, q);
        }
    }
}
static void gore_tick(int refreshed)
{
    static RPlat rp[MAX_PLATS];
    if (!g_bl) return;
    int n = 0;
    for (int k = 0; k < g_nplats; k++) {
        Plat *q = &g_plats[k];
        if (q->y <= 2 || q->y >= g_vh - 2) continue;
        rp[n].x0 = (float)q->x0; rp[n].x1 = (float)q->x1; rp[n].y = (float)q->y; rp[n].tag = (void *)q->win;
        n++;
    }
    bl_step(g_bl, rp, n);
    if (refreshed) gore_track();
    int r[4];
    if (bl_draw(g_bl, g_blbits, r)) {
        int x0 = r[0] < 0 ? 0 : r[0], y0 = r[1] < 0 ? 0 : r[1], x1 = r[2] > g_vw ? g_vw : r[2], y1 = r[3] > g_vh ? g_vh : r[3];
        if (x1 > x0 && y1 > y0) {
            size_t need = (size_t)(x1 - x0) * (y1 - y0);
            uint32_t *tmp = (uint32_t *)malloc(need * 4);
            if (tmp) {
                for (int y = y0; y < y1; y++) memcpy(tmp + (size_t)(y - y0) * (x1 - x0), g_blbits + (size_t)y * g_vw + x0, (size_t)(x1 - x0) * 4);
                jintArray ja = to_jints(tmp, x1 - x0, x1 - x0, y1 - y0);
                if (ja) { CALL(m_blood, ja, x0, y0, x1 - x0, y1 - y0); (*g_env)->DeleteLocalRef(g_env, ja); }
                free(tmp);
            }
        }
    }
    if (bl_busy(g_bl)) g_bl_idle = 0;
    else if (++g_bl_idle > 400) { free(g_bl); free(g_blbits); g_bl = NULL; g_blbits = NULL; CALL(m_bloodClear); }
}


/* ------------------------------------------------------------------ gunshots: the same made-up sounds as the other versions */
static void put16(unsigned char *b, int v) { b[0] = (unsigned char)v; b[1] = (unsigned char)(v >> 8); }
static void put32(unsigned char *b, uint32_t v) { b[0] = (unsigned char)v; b[1] = (unsigned char)(v >> 8); b[2] = (unsigned char)(v >> 16); b[3] = (unsigned char)(v >> 24); }
static void sound_init(void)
{
    const int sr = 22050;
    for (int kind = 0; kind < GUN_COUNT; kind++) {
        float dur = kind == GUN_SHOTGUN ? 0.6f : kind == GUN_MACHINE ? 0.12f : 0.36f;
        float body = kind == GUN_SHOTGUN ? 7.5f : kind == GUN_MACHINE ? 34.0f : 13.0f;
        int n = (int)(sr * dur);
        unsigned char *buf = (unsigned char *)malloc(44 + (size_t)n * 2);
        if (!buf) continue;
        memcpy(buf, "RIFF", 4); put32(buf + 4, 36 + n * 2); memcpy(buf + 8, "WAVEfmt ", 8);
        put32(buf + 16, 16); put16(buf + 20, 1); put16(buf + 22, 1); put32(buf + 24, sr); put32(buf + 28, sr * 2);
        put16(buf + 32, 2); put16(buf + 34, 16); memcpy(buf + 36, "data", 4); put32(buf + 40, n * 2);
        uint32_t seed = 12345u + kind * 777u;
        float lp = 0, lp2 = 0;
        for (int i = 0; i < n; i++) {
            float t = i / (float)sr;
            seed = seed * 1664525u + 1013904223u;
            float nz = (float)((seed >> 9) & 0xFFFF) / 32768.0f - 1.0f;
            lp += (nz - lp) * 0.12f; lp2 += (lp - lp2) * 0.05f;
            float crack = nz * expf(-t * 140.0f);
            float boom = lp * expf(-t * body) * 1.6f + lp2 * expf(-t * body * 0.6f) * 3.0f;
            float thump = sinf(6.2832f * 58.0f * t) * expf(-t * 22.0f) * (kind == GUN_SHOTGUN ? 0.9f : 0.6f);
            float v = tanhf((0.7f * crack + boom + thump) * 1.4f) * 0.8f;
        if (kind == GUN_KNIFE) v = knife_sample(t, nz, lp);
            if (i < 22) v *= i / 22.0f;
            if (i > n - 200) v *= (n - i) / 200.0f;
            put16(buf + 44 + i * 2, (int)(v * 32000));
        }
        sound_send(kind, buf, 44 + n * 2);
        free(buf);
    }
}
#ifdef CW_MODS
static void plat_mod_sound(int slot, const unsigned char *wav, size_t n) { static char up[MOD_SOUNDS]; if (!wav) { up[slot] = 0; return; } if (!up[slot]) { sound_send(GUN_COUNT + 10 + slot, wav, (int)n); up[slot] = 1; } CALL(m_soundPlay, GUN_COUNT + 10 + slot); }
#endif
static void plat_shot_sound(int weapon) { if (g_gun_sound && weapon >= 0 && weapon < GUN_COUNT) CALL(m_soundPlay, weapon); }

/* ------------------------------------------------------------------ the right-click menu (built here, shown by the page as HTML) */
typedef struct Menu Menu;
typedef struct { wchar_t t[96]; int cmd, chk, kind; Menu *sub; } MItem;     /* kind: 0 item, 1 label, 2 separator, 3 submenu */
struct Menu { MItem it[96]; int n; };
static Menu g_mpool[32]; static int g_mn;
#define IDM_BRING_ALL 700
static Menu *mnew(void) { if (g_mn >= 32) g_mn = 31; Menu *m = &g_mpool[g_mn++]; m->n = 0; return m; }
static void madd(Menu *m, int kind, const wchar_t *t, int cmd, int chk, Menu *sub)
{
    if (m->n >= 96) return;
    MItem *i = &m->it[m->n++];
    i->kind = kind; i->cmd = cmd; i->chk = chk; i->sub = sub;
    wcsncpy(i->t, t ? t : L"", 95); i->t[95] = 0;
}
#define ITEM(m, t, c, k) madd(m, 0, t, c, k, NULL)
#define LABEL(m, t) madd(m, 1, t, 0, 0, NULL)
#define SEP(m) madd(m, 2, NULL, 0, 0, NULL)
#define SUB(m, t, s) madd(m, 3, t, 0, 0, s)

static Menu *gun_menu(void)
{
    Menu *g = mnew();
    ITEM(g, L"Gun mode (click them to shoot)", IDM_GUN, g_gun);
    SEP(g);
    for (int w = 0; w < GUN_COUNT; w++) ITEM(g, w == GUN_MACHINE ? L"Machine gun (hold the button)" : WEAPONS[w].name, IDM_WEAPON + w, g_weapon == w);
    SEP(g);
    ITEM(g, L"Gunshot sound", IDM_GUNSND, g_gun_sound);
    ITEM(g, L"Clean up the blood", IDM_CLEAN, 0);
    ITEM(g, L"Revive and patch up everyone", IDM_REVIVE_ALL, 0);
    return g;
}
static Menu *physics_menu(void)
{
    Menu *m = mnew();
    for (int g = 0; g < 5; g++) {
        Menu *s = mnew();
        for (int o = 0; o < 5 && SET_OPT[g][o]; o++) ITEM(s, SET_OPT[g][o], IDM_SET + g * 10 + o, o == g_set_sel[g]);
        SUB(m, SET_NAME[g], s);
    }
    return m;
}
static Menu *accessories_menu(Pet *p)
{
    Menu *am = mnew();
    const wchar_t *slot_title[] = { L"Head", L"Face", L"Neck", L"Back" };
    for (int sl = 0; sl < SLOT_COUNT; sl++) {
        if (sl) SEP(am);
        LABEL(am, slot_title[sl]);
        for (int i = 0; i < ACC_COUNT; i++)
            if (cw_acc[i].slot == sl) ITEM(am, cw_acc[i].name, IDM_ACC + i, p->acc[sl] == i);
    }
    SEP(am);
    ITEM(am, L"Evil Gotham", IDM_EVIL, p->evil);
    ITEM(am, L"Basic Bee (pet)", IDM_BEE, p->bee);
    ITEM(am, L"Basic Cat (pet)", IDM_CAT, p->cat);
    ITEM(am, L"Take everything off", IDM_ACC_CLEAR, 0);
    return am;
}
static Menu *build_menu(Pet *p)
{
    g_mn = 0;
    Menu *m = mnew(), *sz = mnew(), *fr = mnew();
    wchar_t buf[128];
    if (p && p->dead) {
        swprintf(buf, 128, L"%ls (down)", CHARS[p->who].name); LABEL(m, buf);
        SEP(m);
        swprintf(buf, 128, L"Revive %ls", CHARS[p->who].name); ITEM(m, buf, IDM_REVIVE, 0);
        SUB(m, L"Accessories", accessories_menu(p));
    } else if (p) {
        LABEL(m, CHARS[p->who].name);
        SEP(m);
        if (p->nwounds) { swprintf(buf, 128, L"Patch up %ls", CHARS[p->who].name); ITEM(m, buf, IDM_PATCH, 0); }
        swprintf(buf, 128, L"Talk to %ls...", CHARS[p->who].name); ITEM(m, buf, IDM_TALKTO, 0); ITEM(m, L"Talk to everyone...", IDM_TALKALL, 0); ITEM(m, L"Edit personality...", IDM_PERSONA, 0);
        if (p->who == WHO_VERITY) ITEM(m, L"Say his voice line", IDM_HELLO, 0);
        if (can_rampage(p)) ITEM(m, L"Go on a rampage (cheese pull)", IDM_RAMPAGE, 0);
        if (alter_item(p)) ITEM(m, alter_item(p), IDM_ZANDRO, 0);
        if (round_one(p)) ITEM(m, L"Roll super fast", IDM_ROLL, 0);
        if (round_one(p)) ITEM(m, L"Bounce all over the screen", IDM_BOUNCE, 0);
        if (g_zap && p->who == WHO_BREAD) ITEM(m, L"Zap somebody (toaster)", IDM_ZAPNOW, 0);
        if (p->who == WHO_SUNDS) ITEM(m, L"Throw bones at somebody", IDM_BONES, 0);
        if (p->who == WHO_SUNDS) ITEM(m, L"Gaster blasters (with green hats)", IDM_GASTER, 0);
        if (g_kill && p->who == WHO_CLOCKWISE) ITEM(m, L"Kill somebody (for real)", IDM_KILLNOW, 0);
        if (ai_busy()) ITEM(m, L"Stop what you're doing", IDM_AISTOP, 0);
        for (int i = 0, n = mod_menu_build(p); i < n; ) { int g = g_mline[i].g; Menu *to = g ? mnew() : m; for (; i < n && g_mline[i].g == g; i++) ITEM(to, g_mline[i].t, g_mline[i].cmd, g_mline[i].on); if (g) SUB(m, g_mline_g[g], to); }
        ITEM(m, L"Say something", IDM_SAY, 0);
        ITEM(m, L"Wave", IDM_WAVE, 0);
        ITEM(m, L"Sit down", IDM_SIT, 0);
        if (p->who == WHO_CLOCKWISE) ITEM(m, p->set == SET_CLOCK ? L"Switch to teen head" : L"Switch to clock head", IDM_HEAD, 0);
        Menu *hm = mnew();
        int anyone = 0;
        for (int i = 0; i < WHO_COUNT; i++) {
            if (i == p->who || !g_pets[i].alive) continue;
            ITEM(hm, CHARS[i].name, IDM_WITH + i, 0);
            anyone = 1;
        }
        if (!anyone) LABEL(hm, L"Nobody else is here (Bring a friend)");
        SEP(hm);
        ITEM(hm, L"With 2 people", IDM_WITH_N + 2, 0); ITEM(hm, L"With 3 people", IDM_WITH_N + 3, 0);
        ITEM(hm, L"With 4 people", IDM_WITH_N + 4, 0); ITEM(hm, L"With a lot of people", IDM_WITH_N, 0);
        SUB(m, L"Hang out with", hm);
        SUB(m, L"Accessories", accessories_menu(p));
    }
    SUB(m, L"Gun", gun_menu());
    SUB(m, L"Physics toys", physics_menu());
    int any = 0;
    for (int k = 0, i; k < WHO_COUNT; k++) if (i = who_nth(k), !g_pets[i].alive && who_exists(i)) { ITEM(fr, CHARS[i].name, IDM_BRING + i, 0); any = 1; }
    if (!any) LABEL(fr, L"Everyone's here");
    else { Menu *all = mnew(); LABEL(all, L"You will probably lag really bad!"); ITEM(all, L"Bring just half instead", IDM_BRING_HALF, 0); ITEM(all, L"Bring them all anyway", IDM_BRING_ALL, 0); SEP(fr); SUB(fr, L"Bring all friends", all); }
    SUB(m, L"Bring a friend", fr);
    ITEM(sz, L"Tiny", IDM_TINY, g_size == SIZE_TINY);
    ITEM(sz, L"Medium", IDM_MEDIUM, g_size == SIZE_MEDIUM);
    ITEM(sz, L"Big", IDM_BIG, g_size == SIZE_BIG);
    SUB(m, L"Size", sz);
    SEP(m);
    if (p) { swprintf(buf, 128, L"Bye %ls", CHARS[p->who].name); ITEM(m, buf, IDM_BYE_ONE, 0); }
    if (p) ITEM(m, L"Starts with app", IDM_MAKE_DEFAULT, is_starter(p->who));
    if (p) { swprintf(buf, 128, L"Bye friends (everyone but %ls)", CHARS[p->who].name); ITEM(m, buf, IDM_BYE_OTHERS, 0); }
    ITEM(m, L"Settings and character creator...", IDM_STUDIO, 0);
    ITEM(m, L"Bye everyone", IDM_BYE_ALL, 0);
    ITEM(m, L"Quit Clockwise", IDM_QUIT, 0);
    return m;
}

#define MH 24
#define SH 9

static void json_str(char **o, char *end, const char *s)
{
    char *q = *o;
    if (q < end) *q++ = '"';
    for (; *s && q < end - 8; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { *q++ = '\\'; *q++ = (char)c; }
        else if (c < 0x20) { q += snprintf(q, (size_t)(end - q), "\\u%04x", c); }
        else *q++ = (char)c;
    }
    if (q < end) *q++ = '"';
    *o = q;
}
static void menu_json(Menu *m, char **o, char *end)
{
    char *q = *o;
    if (q < end) *q++ = '[';
    for (int i = 0; i < m->n && q < end - 200; i++) {
        MItem *it = &m->it[i];
        char u8[400]; wc2u8(it->t, u8, sizeof u8);
        q += snprintf(q, (size_t)(end - q), "%s{\"y\":%d,\"c\":%d,\"k\":%d,\"t\":", i ? "," : "", it->kind, it->cmd, it->chk);
        json_str(&q, end, u8);
        if (it->kind == 3 && it->sub) { q += snprintf(q, (size_t)(end - q), ",\"s\":"); menu_json(it->sub, &q, end); }
        if (q < end) *q++ = '}';
    }
    if (q < end) *q++ = ']';
    *q = 0;
    *o = q;
}
static void show_menu(Pet *p, int x, int y)
{
    if (g_gun && p) return;          /* gun mode: no pet menu, use the app */
    static char json[96 * 1024];
    Menu *m = build_menu(p);
    char *q = json;
    menu_json(m, &q, json + sizeof(json) - 8);
    (void)x; (void)y;
    jbyteArray a = (*g_env)->NewByteArray(g_env, (jsize)(q - json));
    (*g_env)->SetByteArrayRegion(g_env, a, 0, (jsize)(q - json), (const jbyte *)json);
    CALL(m_menu, a, p ? p->who : -1);
    (*g_env)->DeleteLocalRef(g_env, a);
}
static uint32_t *plat_load_image(const wchar_t *path, int *w, int *h) { (void)path; (void)w; (void)h; return NULL; }

/* ------------------------------------------------------------------ Pet AI: all of it is done in Java (Overlay.java, SmoothService.java) */
static jbyteArray jbytes(const char *s)
{
    jsize n = (jsize)strlen(s); jbyteArray a = (*g_env)->NewByteArray(g_env, n);
    (*g_env)->SetByteArrayRegion(g_env, a, 0, n, (const jbyte *)s);
    return a;
}
static char *cbytes(JNIEnv *env, jbyteArray a)
{
    jsize n = (*env)->GetArrayLength(env, a); char *s = (char *)calloc((size_t)n + 1, 1);
    (*env)->GetByteArrayRegion(env, a, 0, n, (jbyte *)s);
    return s;
}
#define DROP(a) do { if (a) (*g_env)->DeleteLocalRef(g_env, a); } while (0)
static void plat_http(int tag, const char *url, const char *key, const char *body)
{
    jbyteArray u = jbytes(url), k = jbytes(key ? key : ""), b = body ? jbytes(body) : NULL;
    CALL(m_http, tag, u, k, b); DROP(u); DROP(k); DROP(b);
}
static int plat_ai_caps(void) { return (*g_env)->CallStaticIntMethod(g_env, g_cls, m_caps); }
static void plat_ai_look(int content) { CALL(m_look, (jboolean)(content != 0), (jint)(!(g_ai.sw & AI_ACT) || g_ai.chatter || g_ai.notes == 1 ? 0 : g_ai.leave ? 2 : 1)); }
static void plat_ai_shot(void) { CALL(m_shot); }
static int plat_ai_save(const unsigned char *png, size_t n, const char *name, char *where, size_t cap)
{
    jbyteArray d = (*g_env)->NewByteArray(g_env, (jsize)n); if (!d) { (*g_env)->ExceptionClear(g_env); return 0; }
    (*g_env)->SetByteArrayRegion(g_env, d, 0, (jsize)n, (const jbyte *)png);
    jbyteArray a = jbytes(name); int ok = (*g_env)->CallStaticBooleanMethod(g_env, g_cls, m_save, d, a); DROP(a); DROP(d);
    snprintf(where, cap, "Pictures/Clockwise"); return ok;
}
static void plat_ai_click(int i, int x, int y) { CALL(m_click, g_ai_right ? -7 : i, x, y); }        /* -7: a long press, which is the right button here */
static int plat_ai_pen(int how, int x, int y) { return (*g_env)->CallStaticBooleanMethod(g_env, g_cls, m_pen, how, x, y); }
static void plat_ai_type(const char *t)
{
    jbyteArray a = jbytes(t); jboolean ok = (*g_env)->CallStaticBooleanMethod(g_env, g_cls, m_type, a); DROP(a);
    if (!ok) { snprintf(g_ai.note, sizeof g_ai.note, "Stopped typing: there was nowhere to type."); Pet *p = ai_pet(); ai_end(); if (p) ai_say(p, "i can't type in this one, sorry"); }
}
static void plat_ai_keys(void) { CALL(m_keys); }
static void plat_key_flash(int x, int y, int w, int h) { CALL(m_flash, x, y, w, h); }
static void plat_ai_front(int i, const char *name) { jbyteArray a = jbytes(name); CALL(m_front, i, a); DROP(a); }
static int plat_ai_hold(const char *k, int down) { (void)down; return !k; }
static void plat_ai_key(const char *k) { jbyteArray a = jbytes(k); CALL(m_key, a); DROP(a); }
static void plat_ai_talk(Pet *p) { char n[200]; box_hint(p, n, sizeof n); jbyteArray a = jbytes(n); CALL(m_talk, p->who, a); DROP(a); }
static int g_asking;
static void plat_ai_confirm(const char *plan)
{
    Pet *p = ai_pet(); if (!p) return;
    char n[80]; wc2u8(CHARS[p->who].name, n, sizeof n); jbyteArray a = jbytes(n), b = jbytes(plan);
    CALL(m_confirm, a, b); DROP(a); DROP(b); g_asking = 1;
}
static void plat_ai_settings(void) { CALL(m_settings); }
static void plat_open_url(const char *url) { jbyteArray a = jbytes(url); CALL(m_open, a); DROP(a); }
static void plat_notify(const char *t, const char *x) { jbyteArray a = jbytes(t), b = jbytes(x); CALL(m_notice, a, b); DROP(a); DROP(b); g_ui_goto = "updates"; }
static void plat_mod_notice(const char *t, const char *x, const char *id) { jbyteArray a = jbytes(t), b = jbytes(x), c = jbytes(id); CALL(m_modNotice, a, b, c); DROP(a); DROP(b); DROP(c); }
static void plat_mod_page(void) { }                                /* (the notification opens the app itself) */
static int plat_update(const char *url) { jbyteArray a = jbytes(url ? url : ""); CALL(m_update, a); DROP(a); if (!url) { if (g_up.size < 1) g_up.size = 1; g_up.got = g_up.size; } return 1; }       /* Updater.java; it says when Android has asked */

/* ------------------------------------------------------------------ input and timing */
static int g_bq[WHO_COUNT], g_bq_n, g_bq_t;
static void fire(void)
{
    plat_shot_sound(g_weapon);
    Pet *p = pet_at(g_px, g_py);
    if (p) shoot_pet(p, g_px, g_py);
}
static void stop_firing(void) { g_firing = 0; g_fire_who = -1; }
static void pet_mouse_up(Pet *p)
{
    if (p->dragging) end_drag(p);
    else if (p->pressed) poke(p);
    p->pressed = 0;
}
static int g_slop = 24;                       /* how far a finger moves before it counts as a drag */
static void poll_pointer(void)
{
    static int lx, ly;
    int x = g_px, y = g_py, down = g_pdown;
    if (!down) {
        if (g_firing) stop_firing();
        for (int i = 0; i < WHO_COUNT; i++)
            if (g_pets[i].alive && (g_pets[i].pressed || (g_pets[i].dragging && g_pets[i].cg != 1 && !g_pets[i].rope))) pet_mouse_up(&g_pets[i]);
        if (g_off && --g_off == 0) { g_px = g_py = -100000; g_ex = g_ey = -100000; }   /* the finger has left: no pointer */
    } else {
        for (int i = 0; i < WHO_COUNT; i++) {
            Pet *p = &g_pets[i];
            if (p->alive && p->pressed && !p->dragging && abs(x - p->down_x) + abs(y - p->down_y) > g_slop) begin_drag(p);
        }
    }
    Pet *over = pet_at(x, y);
    if (over && down && !over->pressed && !over->dragging && (x != lx || y != ly)) rub(over, x, y);
    lx = x; ly = y;
}
static double g_next, g_acc_tick;
static void frame(double now)
{
    if (g_quit) return;
    if (g_bq_n && ++g_bq_t >= 8) {
        g_bq_t = 0;
        int who = g_bq[0]; memmove(g_bq, g_bq + 1, (size_t)(--g_bq_n) * sizeof(int));
        if (!g_pets[who].alive) spawn(who, NULL);
    }
    poll_pointer();
    int guard = 0, nst = 0, si = 0; double tn = g_next;
    while (now >= tn && nst < 4) { tn += FRAME_REAL; nst++; }
    double sx0 = g_ex, sy0 = g_ey;
    if (fabs(g_px - sx0) > 600 || fabs(g_py - sy0) > 600 || sx0 < -50000 || g_px < -50000) { sx0 = g_px; sy0 = g_py; g_ex = g_px; g_ey = g_py; }
    while (now >= g_next && guard++ < catch_up() && !g_quit) {
        si++; g_ex = sx0 + (g_px - sx0) * si / (double)nst; g_ey = sy0 + (g_py - sy0) * si / (double)nst;
        g_next += FRAME_REAL;
        g_acc_tick += FRAME_DT * 1000.0;
        int legacy = 0, refreshed = 0;
        if (g_acc_tick >= TICK_MS) { g_acc_tick -= TICK_MS; legacy = 1; }
        if (legacy) { refreshed = (++g_tick % 2) == 0; if (refreshed) refresh_plats(); }
        /* draw only the newest step (catching up must not cost more drawing), and at half rate when it is crowded */
        static unsigned drawn;
        g_draw = si == nst && (alive_count() <= 4 || (++drawn & 1));
        core_frame(legacy, refreshed);
        if (legacy) {
            gore_tick(refreshed);
            if (g_firing) {
                if (!g_gun) stop_firing();
                else if (WEAPONS[g_weapon].rate && ++g_fire_t % WEAPONS[g_weapon].rate == 0) fire();
            }
        }
    }
    g_ex = g_px; g_ey = g_py;
    if (g_asking && g_ai.phase != AP_CONFIRM) { g_asking = 0; CALL(m_hideBox); }      /* answered in the settings */
    if (now >= g_next) g_next = now + FRAME_REAL;
}

#define JNI(ret, name) JNIEXPORT ret JNICALL Java_mod_clockwise_Overlay_##name
JNI(void, boot)(JNIEnv *env, jclass cls, jint w, jint h, jfloat scale, jint slop, jint rot, jdouble now)
{
    g_env = env;
    if (!g_cls) g_cls = (jclass)(*env)->NewGlobalRef(env, cls);
#define M(var, name, sig) var = (*env)->GetStaticMethodID(env, g_cls, name, sig)
    M(m_present, "present", "(I[IIIIII)V"); M(m_move, "move", "(IIII)V"); M(m_gone, "petGone", "(I)V"); M(m_tap, "tap", "(IZ)V"); M(m_under, "under", "(I)V");
    M(m_bubble, "bubble", "(ILjava/lang/String;)I"); M(m_bubbleAt, "bubbleAt", "(IIII)V"); M(m_bubbleHide, "bubbleHide", "(I)V");
    M(m_rope, "rope", "(I[I)V"); M(m_blood, "blood", "([IIIII)V"); M(m_bloodClear, "bloodClear", "()V");
    M(m_store, "store", "([B)V"); M(m_load, "load", "()[B"); M(m_soundLoad, "soundLoad", "(I[B)V"); M(m_soundPlay, "soundPlay", "(I)V");
    M(m_http, "http", "(I[B[B[B)V"); M(m_caps, "caps", "()I"); M(m_look, "look", "(ZI)V"); M(m_shot, "shot", "()V"); M(m_save, "savePicture", "([B[B)Z"); M(m_click, "click", "(III)V"); M(m_pen, "pen", "(III)Z"); M(m_type, "type", "([B)Z"); M(m_keys, "keys", "()V"); M(m_flash, "flash", "(IIII)V"); M(m_key, "key", "([B)V"); M(m_front, "front", "(I[B)V");
    M(m_talk, "talk", "(I[B)V"); M(m_confirm, "confirm", "([B[B)V"); M(m_hideBox, "hideBox", "()V"); M(m_settings, "settings", "()V"); M(m_open, "open", "([B)V"); M(m_update, "update", "([B)V"); M(m_notice, "notice", "([B[B)V"); M(m_modNotice, "modNotice", "([B[B[B)V");
    M(m_windows, "windows", "()[I");
    M(m_menu, "menu", "([BI)V"); M(m_quit, "quit", "()V"); M(m_side, "side", "(I)V"); M(m_tilt, "tilt", "(Z)V");
    g_vw = w; g_vh = h; g_dpr = scale; g_slop = slop; g_quit = 0; g_bq_n = 0;
    g_px = g_py = -100000; g_pdown = 0; g_ex = g_ey = -100000;
    srand((unsigned)(now * 1000));
    bl_seed_state ^= (uint32_t)(now * 1000) * 2654435761u;
    ini_load();
    core_init();
    sound_init();
    if (ini_get(L"General", L"size", -1) < 0) g_size = SIZE_MEDIUM;
    tilt_screen(w, h, rot);
    if (ini_get(L"General", L"tilt", 0)) tilt_set(1);
    refresh_plats();
    spawn_starters();
    g_next = now;
}
JNI(void, dir)(JNIEnv *env, jclass cls, jbyteArray path)      /* where the user's characters are kept; before boot */
{
    (void)cls;
    jsize n = (*env)->GetArrayLength(env, path);
    if (n >= (jsize)sizeof g_dir) return;
    (*env)->GetByteArrayRegion(env, path, 0, n, (jbyte *)g_dir);
    g_dir[n] = 0;
}
JNI(jbyteArray, ui)(JNIEnv *env, jclass cls, jbyteArray req)  /* the settings screen; UTF-8 both ways */
{
    (void)cls; g_env = env;
    jsize n = (*env)->GetArrayLength(env, req);
    char *in = (char *)calloc((size_t)n + 1, 1);
    (*env)->GetByteArrayRegion(env, req, 0, n, (jbyte *)in);
    char *out = cw_ui_call(in);
    free(in);
    jbyteArray a = (*env)->NewByteArray(env, (jsize)strlen(out));
    (*env)->SetByteArrayRegion(env, a, 0, (jsize)strlen(out), (const jbyte *)out);
    free(out);
    return a;
}
/* sent home while the accessibility service keeps the process alive, and out again */
JNI(void, home)(JNIEnv *env, jclass cls)
{
    (void)cls; g_env = env; g_quit = 1; g_pdown = 0;
    ai_end();
    for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
}
JNI(void, again)(JNIEnv *env, jclass cls, jint w, jint h, jint rot, jdouble now)
{
    (void)cls; g_env = env; g_quit = 0; g_px = g_py = -100000; g_ex = g_ey = -100000;
    tilt_screen(w, h, rot); refresh_plats(); spawn_starters(); g_next = now;
}
JNI(void, frame)(JNIEnv *env, jclass cls, jdouble now) { (void)cls; g_env = env; frame(now); }
JNI(void, resize)(JNIEnv *env, jclass cls, jint w, jint h, jint rot) { (void)cls; g_env = env; tilt_screen(w, h, rot); }
JNI(void, sense)(JNIEnv *env, jclass cls, jfloat x, jfloat y, jdouble t) { (void)cls; g_env = env; tilt_sense(x, y, t); }
JNI(jboolean, down)(JNIEnv *env, jclass cls, jint who, jint x, jint y, jboolean dbl)
{
    (void)cls; g_env = env;
    if (who >= GHOST0) { int d = thing_drags(who); if (d) { g_px = x; g_py = y; g_pdown = 1; g_ex = x; g_ey = y; g_off = 0; } thing_click(who, x, y, 1); return !d; }
    if (who < 0 || who >= WHO_COUNT) return 0;
    g_px = x; g_py = y; g_pdown = 1; g_ex = x; g_ey = y; g_off = 0;
    Pet *p = &g_pets[who];
    if (!p->alive || p->st == ST_BYE) return 0;
    if (g_gun) { g_firing = 1; g_fire_t = 0; g_fire_who = who; fire(); return 0; }
    if (dbl) {                                        /* double tap: his menu */
        if (p->dragging) end_drag(p);
        p->pressed = 0; g_pdown = 0; g_off = 1;
        show_menu(p, 0, 0);
        return 1;
    }
    p->pressed = 1; p->down_x = x; p->down_y = y;
    if (p->rb_on && (p->st == ST_FALL || p->st == ST_RAGDOLL || p->st == ST_WHANG || p->st == ST_EDGE)) begin_drag(p);
    return 0;
}
JNI(void, pointer)(JNIEnv *env, jclass cls, jint x, jint y, jboolean down)
{
    (void)cls; g_env = env;
    g_px = x; g_py = y; g_pdown = down;
    if (!down) g_off = 8;
}
JNI(void, menu)(JNIEnv *env, jclass cls, jint who)     /* long press */
{
    (void)cls; g_env = env;
    if (who < 0) { g_env = env; show_menu(NULL, 0, 0); return; }     /* the app's settings button */
    if (g_gun || who >= WHO_COUNT || !g_pets[who].alive) return;
    Pet *p = &g_pets[who];
    if (p->dragging) end_drag(p);
    p->pressed = 0; g_pdown = 0; g_off = 1;
    stop_firing();
    if (p->st != ST_BYE) show_menu(p, 0, 0);
}
JNI(void, updateAt)(JNIEnv *env, jclass cls, jint st, jlong got, jlong size) { (void)cls; g_env = env; if (st) g_up.st = st == 2 ? UP_NEW : st > 0 ? UP_READY : UP_FAILED; else { g_up.got = got; if (size > 0) g_up.size = size; } }
JNI(void, httpDone)(JNIEnv *env, jclass cls, jint tag, jint status, jbyteArray text) { (void)cls; g_env = env; char *t = cbytes(env, text); cw_http_done(tag, status, t); free(t); }
JNI(void, aiKeys)(JNIEnv *env, jclass cls, jbyteArray lines) { (void)cls; g_env = env; char *t = cbytes(env, lines); ai_keys(t); free(t); }
JNI(void, aiSeen)(JNIEnv *env, jclass cls, jbyteArray lines) { (void)cls; g_env = env; char *t = cbytes(env, lines); ai_seen(t); free(t); }
JNI(void, aiShot)(JNIEnv *env, jclass cls, jintArray px, jint w, jint h, jint x, jint y, jint sw, jint sh)
{
    (void)cls; g_env = env; jint *a = px && (*env)->GetArrayLength(env, px) >= w * h ? (*env)->GetIntArrayElements(env, px, NULL) : NULL;
    ai_shot((const uint32_t *)a, w, h, x, y, sw, sh);
    if (a) (*env)->ReleaseIntArrayElements(env, px, a, JNI_ABORT);
}
JNI(void, aiTalk)(JNIEnv *env, jclass cls, jint who, jbyteArray text) { (void)cls; g_env = env; char *t = cbytes(env, text); ai_talk(who, t); free(t); }
JNI(void, aiConfirm)(JNIEnv *env, jclass cls, jboolean yes) { (void)cls; g_env = env; ai_confirm(yes); }
JNI(void, command)(JNIEnv *env, jclass cls, jint who, jint cmd)
{
    (void)cls; g_env = env;
    Pet *p = who >= 0 && who < WHO_COUNT ? &g_pets[who] : NULL;
    if (!cmd || (p && !p->alive)) return;
    if (cmd == IDM_BYE_ALL || cmd == IDM_BYE_OTHERS) g_bq_n = 0;          /* whoever was still on the way stays away */
    if (cmd == IDM_BRING_ALL || cmd == IDM_BRING_HALF) {
        g_bq_n = 0;
        for (int i = 0, n = 0; i < WHO_COUNT; i++) if (!g_pets[i].alive && who_exists(i) && (cmd == IDM_BRING_ALL || !(n++ & 1))) g_bq[g_bq_n++] = i;
        return;
    }
    if (cmd == IDM_TALKTO) { if (p) ai_menu_talk(p); return; }
    if (cmd == IDM_AISTOP) { ai_request("aistop", ""); return; }
    if (cmd == IDM_STUDIO) { CALL(m_settings); return; }
    handle_cmd(p, cmd);
}
