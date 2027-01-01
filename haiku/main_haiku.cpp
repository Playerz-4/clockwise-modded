/*
 * Clockwise & family -- desktop pets for Haiku.
 *
 * This file is only the Haiku side: windows (BWindow / BView / BBitmap), drawing,
 * speech bubbles, pop-up menus (BPopUpMenu), the picture picker (BFilePanel / BPath),
 * the screen, input, timing and the blood layer.  Everything the pets DO lives in
 * src/core.h, shared with the Windows, Linux, macOS, Android and Web builds.
 *
 * Uses the Haiku Interface Kit and Storage Kit and plain POSIX APIs.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <fcntl.h>

/* Haiku kits */
#include <Application.h>
#include <AppDefs.h>
#include <Message.h>
#include <MessageRunner.h>
#include <Messenger.h>
#include <Window.h>
#include <View.h>
#include <Bitmap.h>
#include <Screen.h>
#include <PopUpMenu.h>
#include <Menu.h>
#include <MenuItem.h>
#include <InterfaceDefs.h>
#include <GraphicsDefs.h>
#include <FilePanel.h>
#include <Path.h>
#include <Entry.h>
#include <Directory.h>
#include <FindDirectory.h>
#include <OS.h>
#include <private/interface/WindowInfo.h>

typedef void *Window;
#define CW_CURSOR_GRAB 1
#define CW_ROPE 1
#define CW_ROPE_RASTER 1
#define CW_QUIT_WHEN_EMPTY 1
#include "core.h"

#ifndef IDM_BRING_ALL
#define IDM_BRING_ALL 700
#endif

/* ------------------------------------------------------------------ globals */
static int g_quit;
static int g_fire_t;
static int g_firing, g_fire_who = -1;
static double g_next, g_acc_tick;
static int g_wa[4];

/* ------------------------------------------------------------------ window types */
class CwWindow;

static CwWindow *g_allwins[160];
static int g_nallwins;

class CwView : public BView {
public:
    BBitmap *bmp;
    CwView(BRect frame);
    virtual ~CwView();
    virtual void Draw(BRect updateRect);
    virtual void MessageReceived(BMessage *message);
};

class CwWindow : public BWindow {
public:
    CwView *view;
    int kind;                 /* 0 pet, 1 bubble, 2 blood, 3 rope */
    int who;
    int bw, bh;
    int fw, fh;               /* presented bitmap size; fw > 0 means the window is shown */
    int fx, fy;               /* presented frame position */
    uint32_t *last_src;       /* last sprite pixels, to redraw after a new background snapshot */
    int lw, lh, lx, ly;

    CwWindow(BRect frame, int k, int w);
    virtual ~CwWindow();
    virtual void MessageReceived(BMessage *message);
    virtual bool QuitRequested() { return true; }
    void present_bits(const uint32_t *src, int W, int H, int x, int y, int alpha);
    void present_region(const uint32_t *src, int W, int H, int x, int y, int rx, int ry, int rw, int rh);
    void compose_locked(void);
    void hide_window(void);
};

static void cw_register(CwWindow *w)
{
    if (g_nallwins < 160) g_allwins[g_nallwins++] = w;
}

static void cw_unregister(CwWindow *w)
{
    for (int i = 0; i < g_nallwins; i++)
        if (g_allwins[i] == w) { g_allwins[i] = g_allwins[--g_nallwins]; return; }
}

static CwWindow *cw_lookup(Window h)
{
    if (!h) return NULL;
    for (int i = 0; i < g_nallwins; i++)
        if ((Window)g_allwins[i] == h) return g_allwins[i];
    return NULL;
}

/* ------------------------------------------------------------------ desktop background snapshot
 * Haiku's app server does not composite windows: a top-level window with a transparent view
 * leaves the old back-buffer pixels (black / stale) where nothing is drawn instead of the
 * desktop behind it.  So every Clockwise window is opaque: its view draws one bitmap made of
 * the desktop background with the sprite composited over it.
 *
 * g_bg is a full-screen snapshot of the desktop with no Clockwise windows in it.  It is
 * refreshed from the screen (BScreen::ReadBitmap) a few times a second, updating only the
 * pixels that are not covered by one of our windows and not part of a rectangle a window
 * has just left (the desktop may not have repainted there yet).  So the wallpaper, other
 * apps' windows, the Deskbar clock and menus stay live around the sprites, without ever
 * hiding our windows (which caused flashing).  The small patch directly behind a window
 * keeps the background from when the sprite arrived there; when the sprite moves away, the
 * patch it leaves is uncovered and picked up by the next refresh. */

static uint32_t *g_bg;
static int g_bgw, g_bgh, g_bgx, g_bgy, g_bg_ok;
static bigtime_t g_bg_time;

typedef struct { int x, y, w, h; bigtime_t until; } DirtyRect;
static DirtyRect g_dirty[128];
static int g_ndirty;

static void mark_dirty(int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0) return;
    bigtime_t until = system_time() + 250000;
    for (int i = 0; i < g_ndirty; i++) {
        DirtyRect *d = &g_dirty[i];
        if (d->x == x && d->y == y && d->w == w && d->h == h) {
            if (d->until < until) d->until = until;
            return;
        }
    }
    if (g_ndirty >= 128) {
        int oi = 0;
        for (int i = 1; i < 128; i++) if (g_dirty[i].until < g_dirty[oi].until) oi = i;
        g_dirty[oi].x = x; g_dirty[oi].y = y; g_dirty[oi].w = w; g_dirty[oi].h = h; g_dirty[oi].until = until;
        return;
    }
    DirtyRect *d = &g_dirty[g_ndirty++];
    d->x = x; d->y = y; d->w = w; d->h = h; d->until = until;
}

/* Windows briefly hidden for a targeted background recapture, and the rectangles being
   recaptured (their own window rects).  bg_protected ignores the hidden windows and lets
   the forced rectangles through (still protecting any other visible Clockwise window that
   happens to overlap them). */
static CwWindow *g_cap_hidden[160];
static int g_ncap_hidden;
static int g_force[160][4];
static int g_nforce;

static int bg_protected(int sx, int sy, bigtime_t now)
{
    for (int i = 0; i < g_nallwins; i++) {
        CwWindow *cw = g_allwins[i];
        if (cw->fw <= 0) continue;
        int capturing = 0;
        for (int j = 0; j < g_ncap_hidden; j++) if (g_cap_hidden[j] == cw) { capturing = 1; break; }
        if (capturing) continue;
        if (sx >= cw->fx && sx < cw->fx + cw->fw
            && sy >= cw->fy && sy < cw->fy + cw->fh) return 1;
    }
    for (int i = 0; i < g_nforce; i++) {
        if (sx >= g_force[i][0] && sx < g_force[i][2]
            && sy >= g_force[i][1] && sy < g_force[i][3]) return 0;
    }
    for (int i = 0; i < g_ndirty; i++) {
        DirtyRect *d = &g_dirty[i];
        if (d->until > now && sx >= d->x && sx < d->x + d->w
            && sy >= d->y && sy < d->y + d->h) return 1;
    }
    return 0;
}

static inline uint32_t bg_at(int x, int y)
{
    if (g_bg_ok) {
        int ix = x - g_bgx, iy = y - g_bgy;
        if (ix >= 0 && iy >= 0 && ix < g_bgw && iy < g_bgh) return g_bg[(size_t)iy * g_bgw + ix];
    }
    return 0xFF3B6EA5u;      /* desktop blue fallback */
}

static inline uint32_t comp_over_bg(uint32_t sp, uint32_t bp)
{
    unsigned a = sp >> 24;
    if (a == 0) return 0xFF000000u | (bp & 0x00FFFFFFu);
    if (a == 255) return 0xFF000000u | (sp & 0x00FFFFFFu);
    unsigned ia = 255 - a;
    unsigned r = ((sp >> 16) & 255u) + ((bp >> 16) & 255u) * ia / 255u;
    unsigned g = ((sp >> 8) & 255u) + ((bp >> 8) & 255u) * ia / 255u;
    unsigned b = (sp & 255u) + (bp & 255u) * ia / 255u;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

/* Read the screen into a new pixel buffer (caller frees it). */
static uint32_t *bg_read(int *ow, int *oh, int *ox, int *oy)
{
    *ow = *oh = 0;
    BScreen screen;
    if (!screen.IsValid()) return NULL;
    BRect frame = screen.Frame();
    int W = (int)frame.Width() + 1, H = (int)frame.Height() + 1;
    if (W <= 0 || H <= 0) return NULL;
    BBitmap *bmp = new BBitmap(BRect(0, 0, W - 1, H - 1), B_RGB32);
    if (!bmp || bmp->InitCheck() != B_OK) { delete bmp; return NULL; }
    if (screen.ReadBitmap(bmp, false) != B_OK) { delete bmp; return NULL; }
    int32_t bpr = bmp->BytesPerRow();
    const uint8_t *bits = (const uint8_t *)bmp->Bits();
    uint32_t *nb = bits ? (uint32_t *)malloc((size_t)W * H * 4) : NULL;
    if (nb) {
        for (int y = 0; y < H; y++)
            memcpy((uint8_t *)nb + (size_t)y * W * 4, bits + (size_t)y * bpr, (size_t)W * 4);
        *ow = W; *oh = H; *ox = (int)frame.left; *oy = (int)frame.top;
    }
    delete bmp;
    return nb;
}

/* Reject an obviously bogus screen read (all black): app_server can return an unpainted
   black frame before the desktop has drawn, and baking that into g_bg left permanent
   black patches behind our windows (they protect their rect from later refreshes). */
static int bg_sane(const uint32_t *px, int W, int H)
{
    long total = 0, black = 0;
    long step = (long)W * H / 4000 + 1;
    for (long i = 0; i < (long)W * H; i += step) {
        total++;
        if ((px[i] & 0x00FFFFFFu) == 0) black++;
    }
    return total == 0 || black * 10 < total * 9;     /* accept unless >90% pure black */
}

/* Update the background snapshot from the current screen, leaving alone the pixels
   our own windows cover and the rectangles they just left. */
static void bg_refresh(void)
{
    bigtime_t now = system_time();
    int w = 0;
    for (int i = 0; i < g_ndirty; i++) if (g_dirty[i].until > now) g_dirty[w++] = g_dirty[i];
    g_ndirty = w;

    int W, H, ox, oy;
    uint32_t *nb = bg_read(&W, &H, &ox, &oy);
    if (!nb) return;
    if (!bg_sane(nb, W, H)) { free(nb); g_bg_time = now; return; }
    g_bg_time = now;
    if (!g_bg || g_bgw != W || g_bgh != H || g_bgx != ox || g_bgy != oy) {
        free(g_bg);
        g_bg = nb; g_bgw = W; g_bgh = H; g_bgx = ox; g_bgy = oy; g_bg_ok = 1;
        return;
    }
    for (int y = 0; y < H; y++) {
        int sy = y + oy;
        uint32_t *dst = g_bg + (size_t)y * W;
        const uint32_t *src = nb + (size_t)y * W;
        for (int x = 0; x < W; x++) {
            if (src[x] == dst[x]) continue;
            if (bg_protected(x + ox, sy, now)) continue;
            dst[x] = src[x];
        }
    }
    free(nb);
}

/* ------------------------------------------------------------------ text helpers */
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

static void u82wc(const char *s, wchar_t *out, int cap)
{
    int n = 0;
    const unsigned char *c = (const unsigned char *)s;
    while (*c && n < cap - 1) {
        unsigned u = *c++;
        if (u >= 0xF0 && c[0] && c[1] && c[2]) { u = ((u & 7) << 18) | ((c[0] & 63) << 12) | ((c[1] & 63) << 6) | (c[2] & 63); c += 3; }
        else if (u >= 0xE0 && c[0] && c[1]) { u = ((u & 15) << 12) | ((c[0] & 63) << 6) | (c[1] & 63); c += 2; }
        else if (u >= 0xC0 && c[0]) { u = ((u & 31) << 6) | (c[0] & 63); c += 1; }
        out[n++] = (wchar_t)u;
    }
    out[n] = 0;
}

/* ------------------------------------------------------------------ settings (key=value file, in B_USER_CONFIG_DIRECTORY/clockwise-family) */
static char g_ini_path[512];
static struct { char k[96]; char v[300]; } g_kv[96];
static int g_nkv;

static void kv_key(const wchar_t *sec, const wchar_t *key, char *o)
{
    char a[64], b[64];
    wc2u8(sec, a, 64);
    wc2u8(key, b, 64);
    snprintf(o, 96, "%s.%s", a, b);
}

static void ini_save(void)
{
    if (!g_ini_path[0]) return;
    FILE *f = fopen(g_ini_path, "w"); if (!f) return;
    for (int i = 0; i < g_nkv; i++) fprintf(f, "%s=%s\n", g_kv[i].k, g_kv[i].v);
    fclose(f);
}

static void ini_load(void)
{
    BPath dir;
    if (find_directory(B_USER_CONFIG_DIRECTORY, &dir, true) != B_OK) return;
    dir.Append("clockwise-family");
    create_directory(dir.Path(), 0755);
    BPath file(dir);
    file.Append("settings.ini");
    if (file.InitCheck() != B_OK) return;
    snprintf(g_ini_path, sizeof g_ini_path, "%s", file.Path());
    FILE *f = fopen(g_ini_path, "r"); if (!f) return;
    char line[420];
    while (fgets(line, sizeof line, f) && g_nkv < 96) {
        char *eq = strchr(line, '='); if (!eq) continue;
        *eq = 0; char *v = eq + 1; v[strcspn(v, "\r\n")] = 0;
        snprintf(g_kv[g_nkv].k, 96, "%s", line);
        snprintf(g_kv[g_nkv].v, 300, "%s", v);
        g_nkv++;
    }
    fclose(f);
}

static const char *kv_find(const char *k)
{
    for (int i = 0; i < g_nkv; i++) if (!strcmp(g_kv[i].k, k)) return g_kv[i].v;
    return NULL;
}

static void kv_set(const char *k, const char *v)
{
    for (int i = 0; i < g_nkv; i++)
        if (!strcmp(g_kv[i].k, k)) { snprintf(g_kv[i].v, 300, "%s", v); ini_save(); return; }
    if (g_nkv < 96) {
        snprintf(g_kv[g_nkv].k, 96, "%s", k);
        snprintf(g_kv[g_nkv].v, 300, "%s", v);
        g_nkv++; ini_save();
    }
}

static int ini_get(const wchar_t *sec, const wchar_t *key, int def)
{
    char k[96]; kv_key(sec, key, k);
    const char *v = kv_find(k);
    return v ? atoi(v) : def;
}

static void ini_put(const wchar_t *sec, const wchar_t *key, int v)
{
    char k[96], b[32]; kv_key(sec, key, k);
    snprintf(b, sizeof b, "%d", v);
    kv_set(k, b);
}

static void ini_gets(const wchar_t *sec, const wchar_t *key, wchar_t *out, int cap)
{
    char k[96]; kv_key(sec, key, k);
    const char *v = kv_find(k);
    if (v) u82wc(v, out, cap);
    else if (cap > 0) out[0] = 0;
}

static void ini_puts(const wchar_t *sec, const wchar_t *key, const wchar_t *val)
{
    char k[96], b[300]; kv_key(sec, key, k);
    wc2u8(val, b, 300);
    kv_set(k, b);
}

static int plat_custom_file(int slot, char *path, int cap)
{
    if (!g_ini_path[0]) return 0;
    const char *cut = strrchr(g_ini_path, '/');
    if (!cut) return 0;
    snprintf(path, (size_t)cap, "%.*s/custom%d.cwc", (int)(cut - g_ini_path), g_ini_path, slot);
    return 1;
}

/* ------------------------------------------------------------------ sounds (silent on Haiku for now) */
static void sound_init(void) { }
static void sound_cleanup(void) { }
static void plat_shot_sound(int weapon) { (void)weapon; }
static void plat_evil_sound(int which) { (void)which; }

/* ------------------------------------------------------------------ pet windows */
typedef struct {
    Window wnd, bub;
    uint32_t *bits; int w, h, x, y; int mapped, opa;
    uint32_t *bbits; int bw, bh, bmapped, bopa;
    int bl_valid, bl_x, bl_y, bl_w, bl_h;
    unsigned bl_gen, bl_shown_gen;
} PetWin;
#define PW(p) ((PetWin *)(p)->pdat)

static Window make_pet_win(int kind, int who)
{
    CwWindow *w = new CwWindow(BRect(0, 0, 0, 0), kind, who);
    return (Window)w;
}

static void cw_move_window(Window h, int x, int y)
{
    CwWindow *w = cw_lookup(h);
    if (!w) return;
    if (w->last_src && w->fw > 0) {
        /* Re-compose at the new place so the window shows the background that is really
           behind the new position rather than carrying the old patch along. */
        w->present_bits(w->last_src, w->lw, w->lh, x, y, 255);
        return;
    }
    if (!w->Lock()) return;
    if (w->fw > 0) mark_dirty(w->fx, w->fy, w->fw, w->fh);
    w->MoveTo(x, y);
    w->fx = x; w->fy = y;
    w->Unlock();
}

static void plat_present(Pet *p, const uint32_t *bits, int W, int H, int x, int y, int alpha)
{
    PetWin *w = PW(p);
    if (!w || W <= 0 || H <= 0) return;
    if (W != w->w || H != w->h) w->bits = (uint32_t *)realloc(w->bits, (size_t)W * H * 4);
    if (!w->bits) return;
    memcpy(w->bits, bits, (size_t)W * H * 4);
    w->w = W; w->h = H; w->x = x; w->y = y;
    CwWindow *ww = cw_lookup(w->wnd);
    if (ww) ww->present_bits(w->bits, W, H, x, y, alpha);
    w->mapped = 1; w->opa = alpha;
}

static void plat_move(Pet *p, int x, int y)
{
    PetWin *w = PW(p);
    if (!w) return;
    w->x = x; w->y = y;
    cw_move_window(w->wnd, x, y);
    if (w->bmapped) plat_bubble_place(p);
}

/* ------------------------------------------------------------------ speech bubbles (drawn with BView on a BBitmap) */
static void plat_bubble_place(Pet *p)
{
    PetWin *w = PW(p);
    if (!w || p->b_life <= 0 || !w->bbits) return;
    double hx, hy; head_center(p, &hx, &hy);
    hy -= FS(p)->head_top10 * 0.1 * p->s + bubble_lift(p);
    int x = (int)lround(hx - p->b_w / 2.0), y = (int)lround(hy - p->b_h - 2 * p->s);
    if (x < p->work_l) x = p->work_l;
    if (x + p->b_w > p->work_r) x = p->work_r - p->b_w;
    if (y < p->work_t) y = p->work_t;
    /* Core calls this every tick; only touch the window when the bubble really changed,
       so a pet that stands still does not re-hide and re-show its bubble 30 times a second. */
    if (w->bl_valid && w->bl_x == x && w->bl_y == y && w->bl_w == w->bw && w->bl_h == w->bh && w->bl_shown_gen == w->bl_gen) return;
    if (w->bl_valid && w->bl_w == w->bw && w->bl_h == w->bh && w->bl_shown_gen == w->bl_gen) {
        /* same bubble, new place: plain window move, the app server carries the pixels along */
        cw_move_window(w->bub, x, y);
        w->bl_x = x; w->bl_y = y;
        w->bmapped = 1;
        return;
    }
    CwWindow *bw = cw_lookup(w->bub);
    if (bw) bw->present_bits(w->bbits, w->bw, w->bh, x, y, p->alpha);
    w->bl_valid = 1; w->bl_x = x; w->bl_y = y; w->bl_w = w->bw; w->bl_h = w->bh; w->bl_shown_gen = w->bl_gen;
    w->bmapped = 1;
}

static void plat_bubble_hide(Pet *p)
{
    PetWin *w = PW(p);
    if (!w || !w->bmapped) return;
    CwWindow *bw = cw_lookup(w->bub);
    if (bw) bw->hide_window();
    w->bmapped = 0; w->bl_valid = 0;
}

static void plat_say(Pet *p, const wchar_t *text, int ticks)
{
    PetWin *w = PW(p);
    if (!w) return;
    char u8[600];
    wc2u8(text, u8, sizeof u8);
    double fs = g_size < 0.9 ? 0.9 : (g_size > 1.2 ? 1.2 : g_size), k = 1.0;
    int px = (int)lround(13.0 * fs * k); if (px < 9) px = 9;

    /* measure word wrap with a scratch bitmap + view */
    BBitmap *mb = new BBitmap(BRect(0, 0, 1, 1), B_RGBA32, true);
    if (!mb->Lock()) { delete mb; return; }
    BView *mv = new BView(BRect(0, 0, 1, 1), "measure", B_FOLLOW_NONE, B_WILL_DRAW);
    mb->AddChild(mv);
    mv->SetFontSize((float)px);

    char lines[16][240]; int nl = 0, lw[16], maxlw = 0;
    char cur[240] = ""; int have = 0;
    char *dup = strdup(u8), *save = NULL;
    for (char *tok = strtok_r(dup, " ", &save); tok && nl < 15; tok = strtok_r(NULL, " ", &save)) {
        char trial[480]; snprintf(trial, sizeof trial, "%s%s%s", cur, have ? " " : "", tok);
        if (have && mv->StringWidth(trial) > 190.0f * k) {
            snprintf(lines[nl], 240, "%s", cur);
            lw[nl] = (int)mv->StringWidth(cur); nl++;
            snprintf(cur, sizeof cur, "%s", tok);
        } else snprintf(cur, sizeof cur, "%s", trial);
        have = 1;
    }
    free(dup);
    snprintf(lines[nl], 240, "%s", cur);
    lw[nl] = (int)mv->StringWidth(cur); nl++;
    for (int i = 0; i < nl; i++) if (lw[i] > maxlw) maxlw = lw[i];

    int fh = px + 4;
    int padx = (int)lround(10 * k), pady = (int)lround(5 * k), tail = (int)lround(9 * k), m = 2;
    int bw = maxlw + 2 * padx, bh = nl * fh + 2 * pady;
    if (bw < (int)(34 * k)) bw = (int)(34 * k);
    int W = bw + 2 * m, H = bh + tail + 2 * m;

    mb->RemoveChild(mv); delete mv; mb->Unlock(); delete mb;

    /* draw the real bubble */
    BBitmap *bmp = new BBitmap(BRect(0, 0, W - 1, H - 1), B_RGBA32, true);
    if (!bmp->Lock()) { delete bmp; return; }
    BView *view = new BView(BRect(0, 0, W - 1, H - 1), "bubble", B_FOLLOW_NONE, B_WILL_DRAW);
    bmp->AddChild(view);
    view->SetDrawingMode(B_OP_COPY);
    view->SetHighColor(255, 255, 255, 255);
    view->FillRect(BRect(0, 0, W - 1, H - 1));
    view->SetHighColor(0x22, 0x1e, 0x2a, 255);
    view->SetFontSize((float)px);
    for (int i = 0; i < nl; i++)
        view->DrawString(lines[i], BPoint(m + padx + (bw - 2 * padx - lw[i]) / 2, m + pady + px - 2 + i * fh));
    view->Sync();
    uint32_t *src = (uint32_t *)bmp->Bits();
    int32_t bpr = bmp->BytesPerRow();
    uint32_t *bits = (uint32_t *)malloc((size_t)W * H * 4);
    if (bits) {
        for (int yy = 0; yy < H; yy++)
            memcpy(bits + (size_t)yy * W, (uint8_t *)src + (size_t)yy * bpr, (size_t)W * 4);
        for (int i = 0; i < W * H; i++) bits[i] |= 0xFF000000u;
        free(w->bbits);
        w->bbits = bits;
        bubble_shape(w->bbits, W, H, m, bw, bh, k);
        w->bw = W; w->bh = H;
        w->bl_gen++; w->bl_valid = 0;
        p->b_w = W; p->b_h = H; p->b_life = ticks * 3;
        plat_bubble_place(p);
    }
    bmp->RemoveChild(view); delete view; bmp->Unlock(); delete bmp;
}

static void plat_pet_create(Pet *p)
{
    PetWin *w = (PetWin *)calloc(1, sizeof(PetWin));
    p->pdat = w;
    w->wnd = make_pet_win(0, p->who);
    w->bub = make_pet_win(1, p->who);
    p->wnd = w->wnd; p->bub = w->bub;
}

static void plat_pet_destroy(Pet *p)
{
    PetWin *w = PW(p);
    if (!w) return;
    if (g_fire_who == p->who) { g_firing = 0; g_fire_who = -1; }
    CwWindow *ww = cw_lookup(w->wnd);
    if (ww) ww->Quit();
    CwWindow *bw = cw_lookup(w->bub);
    if (bw) bw->Quit();
    free(w->bits); free(w->bbits); free(w); p->pdat = NULL;
}

static void plat_quit(void) { g_quit = 1; }

/* ------------------------------------------------------------------ work area (BScreen) */
static void read_workarea(void)
{
    BScreen screen;
    if (!screen.IsValid()) return;
    BRect frame = screen.Frame();
    g_wa[0] = (int)frame.left; g_wa[1] = (int)frame.top;
    g_wa[2] = (int)frame.right + 1; g_wa[3] = (int)frame.bottom + 1;
}

static int plat_mon_at(double, double, int *, int *) { return 0; }                /* there is one screen */
static void plat_pet_monitor(Pet *p)
{
    p->dpi_k = 1;
    p->work_l = g_wa[0]; p->work_t = g_wa[1]; p->work_r = g_wa[2]; p->work_b = g_wa[3];
    BScreen screen;
    if (screen.IsValid()) {
        BRect frame = screen.Frame();
        p->mon_l = (int)frame.left; p->mon_t = (int)frame.top;
        p->mon_r = (int)frame.right + 1; p->mon_b = (int)frame.bottom + 1;
    } else { p->mon_l = 0; p->mon_t = 0; p->mon_r = 1920; p->mon_b = 1080; }
}

/* ------------------------------------------------------------------ other windows */
/* Other applications' windows are identified by their app-server token (an int32),
   stored in our Window handle.  Our own windows are CwWindow pointers. */
static client_window_info *win_info(Window w)
{
    if (!w || cw_lookup(w)) return NULL;
    return get_window_info((int32)(intptr_t)w);
}

static int win_rect(Window w, int *x0, int *yt, int *x1, int *yb)
{
    CwWindow *cw = cw_lookup(w);
    if (cw) {
        if (!cw->Lock()) return 0;
        BRect f = cw->Frame();
        int hidden = cw->IsHidden();
        cw->Unlock();
        if (hidden) return 0;
        *x0 = (int)f.left; *yt = (int)f.top; *x1 = (int)f.right + 1; *yb = (int)f.bottom + 1;
        return 1;
    }
    client_window_info *info = win_info(w);
    if (!info) return 0;
    int ok = info->layer == 3 && !info->is_mini;
    if (ok) {
        *x0 = info->window_left; *yt = info->window_top;
        *x1 = info->window_right + 1; *yb = info->window_bottom + 1;
    }
    free(info);
    return ok;
}

static int win_usable(Window w)
{
    CwWindow *cw = cw_lookup(w);
    if (cw) {
        if (!cw->Lock()) return 0;
        int ok = !cw->IsHidden();
        cw->Unlock();
        return ok;
    }
    client_window_info *info = win_info(w);
    if (!info) return 0;
    int ok = info->layer == 3 && !info->is_mini;
    free(info);
    return ok;
}

static int win_has_title(Window w)
{
    if (cw_lookup(w)) return 0;
    client_window_info *info = win_info(w);
    if (!info) return 0;
    int ok = info->name[0] != 0;
    free(info);
    return ok;
}

static int win_is_desktop(Window w)
{
    if (cw_lookup(w)) return 0;
    client_window_info *info = win_info(w);
    if (!info) return 0;
    int ok = info->layer == 2;
    free(info);
    return ok;
}

static int is_ours(Window w) { return cw_lookup(w) != NULL; }

static void plat_win_nudge(Window w, int dx, int dy, int dw, int dh)
{
    CwWindow *cw = cw_lookup(w);
    if (!cw) return;                      /* other apps' windows cannot be moved through the public Haiku API */
    if (!cw->Lock()) return;
    BRect f = cw->Frame();
    cw->MoveTo(f.left + dx, f.top + dy);
    if (dw || dh) cw->ResizeTo(f.Width() + dw, f.Height() + dh);
    cw->Unlock();
}

static void refresh_plats(void)
{
    plats_begin();
    read_workarea();
    work_l = g_wa[0]; work_t = g_wa[1]; work_r = g_wa[2]; work_b = g_wa[3];
    int32 *tokens = NULL; int32 count = 0;
    int32 workspace = current_workspace();
    if (BPrivate::get_window_order(workspace, &tokens, &count) != B_OK || !tokens) return;
    team_id me = be_app ? be_app->Team() : -1;
    for (int32 i = 0; i < count; i++) {              /* front to back */
        client_window_info *info = get_window_info(tokens[i]);
        if (!info) continue;
        if (info->team == me || info->is_mini || info->layer == 2 || info->name[0] == 0) { free(info); continue; }
        int x0 = info->window_left, yt = info->window_top;
        int x1 = info->window_right + 1, yb = info->window_bottom + 1;
        int is_plat = x1 - x0 >= 120 && yb - yt >= 80 &&
                      x0 < work_r && x1 > work_l && yt < work_b && yb > work_t;
        free(info);
        if (x1 - x0 < 40 || yb - yt < 30) continue;
        plats_window((Window)(intptr_t)tokens[i], x0, yt, x1, yb, is_plat);
    }
    free(tokens);
}

/* ------------------------------------------------------------------ pointer (get_mouse) */
static int pointer_state(int *x, int *y)
{
    BPoint pt; uint32 buttons = 0;
    get_mouse(&pt, &buttons);
    if (x) *x = (int)pt.x;
    if (y) *y = (int)pt.y;
    return (int)buttons;
}

static void pointer_pos(int *x, int *y) { pointer_state(x, y); }

static void cursor_warp(int x, int y)
{
    BMessage msg('warp');
    msg.AddInt32("x", x);
    msg.AddInt32("y", y);
    be_app_messenger.SendMessage(&msg);
}

static int mouse_buttons(void)
{
    return pointer_state(NULL, NULL) & (B_PRIMARY_MOUSE_BUTTON | B_SECONDARY_MOUSE_BUTTON | B_TERTIARY_MOUSE_BUTTON);
}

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
    for (int i = 0; i < WHO_COUNT; i++)
        if (g_pets[i].alive && pet_opaque_at(&g_pets[i], x, y)) return &g_pets[i];
    return NULL;
}

/* ------------------------------------------------------------------ blood layer: one click-through window per work area */
typedef struct { int used, idle, x, y, w, h; Window wnd; uint32_t *bits; Blood *b; int mapped; } Gore;
#define MAX_GORE 4
static Gore g_gore[MAX_GORE];

static void gore_free(Gore *g)
{
    if (!g->used) return;
    CwWindow *cw = cw_lookup(g->wnd);
    if (cw) cw->Close();
    free(g->bits); free(g->b);
    memset(g, 0, sizeof(*g));
}

static Gore *gore_for(Pet *p)
{
    int x = p->work_l, y = p->work_t, w = p->work_r - p->work_l, h = p->work_b - p->work_t;
    for (int i = 0; i < MAX_GORE; i++)
        if (g_gore[i].used && g_gore[i].x == x && g_gore[i].y == y && g_gore[i].w == w && g_gore[i].h == h) { g_gore[i].idle = 0; return &g_gore[i]; }
    for (int i = 0; i < MAX_GORE; i++) {
        Gore *g = &g_gore[i];
        if (g->used || w <= 0 || h <= 0) continue;
        g->bits = (uint32_t *)calloc((size_t)w * h, 4);
        g->b = (Blood *)malloc(sizeof(Blood));
        if (!g->bits || !g->b) { free(g->bits); free(g->b); memset(g, 0, sizeof(*g)); return NULL; }
        bl_init(g->b, w, h, (float)p->s);
        g->b->dirty = 0;
        g->x = x; g->y = y; g->w = w; g->h = h; g->used = 1;
        g->wnd = make_pet_win(2, -1);
        return g;
    }
    return NULL;
}

static Blood *plat_blood(Pet *p, float *ox, float *oy)
{
    Gore *g = gore_for(p);
    if (!g) return NULL;
    *ox = (float)g->x; *oy = (float)g->y;
    return g->b;
}

static void plat_blood_release(Pet *p) { for (int i = 0; i < MAX_GORE; i++) if (g_gore[i].used) bl_release(g_gore[i].b, p); }
static void plat_blood_clear(void) { for (int i = 0; i < MAX_GORE; i++) if (g_gore[i].used) bl_clear(g_gore[i].b); }

static void gore_tick(int refreshed)
{
    (void)refreshed;
    static RPlat rp[MAX_PLATS];
    for (int i = 0; i < MAX_GORE; i++) {
        Gore *g = &g_gore[i];
        if (!g->used) continue;
        int n = 0;
        for (int k = 0; k < g_nplats; k++) {
            Plat *q = &g_plats[k];
            if (q->y <= g->y + 2 || q->y >= g->y + g->h - 2 || q->x1 < g->x || q->x0 > g->x + g->w) continue;
            rp[n].x0 = (float)(q->x0 - g->x); rp[n].x1 = (float)(q->x1 - g->x);
            rp[n].y = (float)(q->y - g->y); rp[n].tag = (void *)q->win;
            n++;
        }
        bl_step(g->b, rp, n);
        int r[4];
        if (bl_draw(g->b, g->bits, r)) {
            /* Keep the overlay window only as big as the blood itself: the window is
               transparent, so redrawing it repaints the real background under it.
               Cropping to the blood bounding box keeps that repaint small. */
            int bx0 = g->w, by0 = g->h, bx1 = 0, by1 = 0;
            for (int di = 0; di < BL_MAXD; di++) {
                const BDrop *dd = &g->b->d[di];
                if (!dd->alive) continue;
                float x0, y0, x1, y1; bl_drop_box(dd, &x0, &y0, &x1, &y1);
                if ((int)x0 < bx0) bx0 = (int)x0; if ((int)y0 < by0) by0 = (int)y0;
                if ((int)x1 + 1 > bx1) bx1 = (int)x1 + 1; if ((int)y1 + 1 > by1) by1 = (int)y1 + 1;
            }
            for (int si = 0; si < BL_MAXS; si++) {
                const BSplat *ss = &g->b->sp[si];
                if (!ss->used || ss->a <= 0) continue;
                float x0, y0, x1, y1; bl_splat_box(ss, &x0, &y0, &x1, &y1);
                if ((int)x0 < bx0) bx0 = (int)x0; if ((int)y0 < by0) by0 = (int)y0;
                if ((int)x1 + 1 > bx1) bx1 = (int)x1 + 1; if ((int)y1 + 1 > by1) by1 = (int)y1 + 1;
            }
            if (bx0 < 0) bx0 = 0; if (by0 < 0) by0 = 0;
            if (bx1 > g->w) bx1 = g->w; if (by1 > g->h) by1 = g->h;
            bx0 -= 2; by0 -= 2; bx1 += 2; by1 += 2;
            if (bx0 < 0) bx0 = 0; if (by0 < 0) by0 = 0;
            if (bx1 > g->w) bx1 = g->w; if (by1 > g->h) by1 = g->h;
            CwWindow *cw = cw_lookup(g->wnd);
            if (!cw) continue;
            if (bx1 <= bx0 || by1 <= by0) { cw->hide_window(); continue; }
            static uint32_t *crop; static int cropcap;
            int cw_ = bx1 - bx0, ch_ = by1 - by0;
            if (cw_ * ch_ > cropcap) { free(crop); cropcap = cw_ * ch_ + 4096; crop = (uint32_t *)malloc((size_t)cropcap * 4); }
            if (!crop) continue;
            for (int yy = 0; yy < ch_; yy++)
                memcpy(crop + (size_t)yy * cw_, g->bits + (size_t)(by0 + yy) * g->w + bx0, (size_t)cw_ * 4);
            cw->present_region(crop, cw_, ch_, g->x + bx0, g->y + by0, 0, 0, cw_, ch_);
            g->mapped = 1;
        }
        if (bl_busy(g->b)) g->idle = 0;
        else if (++g->idle > 400) gore_free(g);
    }
}

/* ------------------------------------------------------------------ custom accessory pictures: PNG, decoded with the inflate we already have */
static size_t u32be(const unsigned char *p) { return ((size_t)p[0] << 24) | ((size_t)p[1] << 16) | ((size_t)p[2] << 8) | p[3]; }
static int paeth(int a, int b, int c) { int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c); return pa <= pb && pa <= pc ? a : pb <= pc ? b : c; }

static uint32_t *decode_png(const unsigned char *d, size_t n, int *ow, int *oh)
{
    static const unsigned char sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    if (n < 33 || memcmp(d, sig, 8)) return NULL;
    size_t pos = 8, idat_n = 0, plt_n = 0;
    unsigned w = 0, h = 0; int depth = 0, ctype = -1, interlace = 0;
    unsigned char pal[256 * 3], trns[256]; memset(trns, 255, sizeof(trns));
    unsigned char *z = (unsigned char *)malloc(n);
    if (!z) return NULL;
    while (pos + 12 <= n) {
        size_t len = u32be(d + pos); const unsigned char *t = d + pos + 4, *c = d + pos + 8;
        if (pos + 12 + len > n) break;
        if (!memcmp(t, "IHDR", 4) && len >= 13) { w = (unsigned)u32be(c); h = (unsigned)u32be(c + 4); depth = c[8]; ctype = c[9]; interlace = c[12]; }
        else if (!memcmp(t, "PLTE", 4)) { plt_n = len / 3 > 256 ? 256 : len / 3; memcpy(pal, c, plt_n * 3); }
        else if (!memcmp(t, "tRNS", 4) && ctype == 3) memcpy(trns, c, len > 256 ? 256 : len);
        else if (!memcmp(t, "IDAT", 4)) { memcpy(z + idat_n, c, len); idat_n += len; }
        else if (!memcmp(t, "IEND", 4)) break;
        pos += 12 + len;
    }
    int chans = ctype == 0 ? 1 : ctype == 2 ? 3 : ctype == 3 ? 1 : ctype == 4 ? 2 : ctype == 6 ? 4 : 0;
    if (!chans || interlace || !w || !h || w > 8192 || h > 8192 || idat_n < 3 || (depth != 1 && depth != 2 && depth != 4 && depth != 8 && depth != 16)) { free(z); return NULL; }
    size_t bpp = (size_t)(chans * depth + 7) / 8, stride = ((size_t)w * chans * depth + 7) / 8;
    unsigned long rawlen = (unsigned long)(stride + 1) * h, slen = (unsigned long)idat_n - 2;
    unsigned char *raw = (unsigned char *)malloc(rawlen);
    if (!raw) { free(z); return NULL; }
    int bad = puff(raw, &rawlen, z + 2, &slen) != 0 || rawlen != (unsigned long)(stride + 1) * h;
    free(z);
    if (bad) { free(raw); return NULL; }
    for (unsigned y = 0; y < h; y++) {
        unsigned char *r = raw + (size_t)y * (stride + 1) + 1, *up = y ? r - (stride + 1) : NULL, f = r[-1];
        for (size_t i = 0; i < stride; i++) {
            int a = i >= bpp ? r[i - bpp] : 0, b = up ? up[i] : 0, c = (up && i >= bpp) ? up[i - bpp] : 0;
            r[i] = (unsigned char)(r[i] + (f == 1 ? a : f == 2 ? b : f == 3 ? (a + b) / 2 : f == 4 ? paeth(a, b, c) : 0));
        }
    }
    uint32_t *out = (uint32_t *)malloc((size_t)w * h * 4);
    if (!out) { free(raw); return NULL; }
    int maxv = (1 << (depth > 8 ? 8 : depth)) - 1;
    for (unsigned y = 0; y < h; y++) {
        const unsigned char *r = raw + (size_t)y * (stride + 1) + 1;
        for (unsigned x = 0; x < w; x++) {
            int v[4] = { 0, 0, 0, 255 };
            if (depth == 8 || depth == 16) { int st = depth / 8; for (int k = 0; k < chans; k++) v[k] = r[((size_t)x * chans + k) * st]; }
            else { size_t bit = (size_t)x * depth; v[0] = (r[bit / 8] >> (8 - depth - (bit % 8))) & maxv; }
            int R, G, B, A = 255;
            if (ctype == 3) { int i = v[0] < (int)plt_n ? v[0] : 0; R = pal[i * 3]; G = pal[i * 3 + 1]; B = pal[i * 3 + 2]; A = trns[v[0] & 255]; }
            else if (ctype == 0) { R = G = B = depth < 8 ? v[0] * 255 / maxv : v[0]; }
            else if (ctype == 4) { R = G = B = v[0]; A = v[1]; }
            else { R = v[0]; G = v[1]; B = v[2]; if (ctype == 6) A = v[3]; }
            out[(size_t)y * w + x] = ((uint32_t)A << 24) | ((uint32_t)(R * A / 255) << 16) | ((uint32_t)(G * A / 255) << 8) | (uint32_t)(B * A / 255);
        }
    }
    free(raw);
    *ow = (int)w; *oh = (int)h;
    return out;
}

static uint32_t *plat_load_image(const wchar_t *path, int *ow, int *oh)
{
    char pc[1024];
    wc2u8(path, pc, sizeof pc);
    FILE *f = fopen(pc, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz < 33 || sz > (64L << 20)) { fclose(f); return NULL; }
    unsigned char *d = (unsigned char *)malloc((size_t)sz);
    if (!d || fread(d, 1, (size_t)sz, f) != (size_t)sz) { free(d); fclose(f); return NULL; }
    fclose(f);
    int W, H;
    uint32_t *img = decode_png(d, (size_t)sz, &W, &H);
    free(d);
    if (!img) return NULL;
    if (W > 512 || H > 512) {
        double kk = 512.0 / (W > H ? W : H);
        int dw = (int)(W * kk + 0.5), dh = (int)(H * kk + 0.5); if (dw < 1) dw = 1; if (dh < 1) dh = 1;
        uint32_t *sm = (uint32_t *)malloc((size_t)dw * dh * 4);
        if (!sm) { free(img); return NULL; }
        for (int y = 0; y < dh; y++) {
            int y0 = (int)((double)y * H / dh), y1 = (int)((double)(y + 1) * H / dh); if (y1 <= y0) y1 = y0 + 1; if (y1 > H) y1 = H;
            for (int x = 0; x < dw; x++) {
                int x0 = (int)((double)x * W / dw), x1 = (int)((double)(x + 1) * W / dw); if (x1 <= x0) x1 = x0 + 1; if (x1 > W) x1 = W;
                unsigned long a = 0, r = 0, g = 0, b = 0, c = 0;
                for (int yy = y0; yy < y1; yy++)
                    for (int xx = x0; xx < x1; xx++) {
                        uint32_t q = img[(size_t)yy * W + xx];
                        a += q >> 24; r += (q >> 16) & 255; g += (q >> 8) & 255; b += q & 255; c++;
                    }
                sm[(size_t)y * dw + x] = ((uint32_t)(a / c) << 24) | ((uint32_t)(r / c) << 16) | ((uint32_t)(g / c) << 8) | (uint32_t)(b / c);
            }
        }
        free(img); img = sm; W = dw; H = dh;
    }
    *ow = W; *oh = H;
    return img;
}

/* ------------------------------------------------------------------ custom image picker (BFilePanel + BPath) */
static int g_pick_who = -1;
static BFilePanel *g_panel;

static void choose_custom_image(Pet *p)
{
    g_pick_who = p ? p->who : -1;
    BMessage *msg = new BMessage('opnf');
    if (g_panel) delete g_panel;
    g_panel = new BFilePanel(B_OPEN_PANEL, new BMessenger(be_app), NULL, B_FILE_NODE, false, msg, NULL, false, true);
    g_panel->Show();
}

static void handle_openf(BMessage *msg)
{
    entry_ref ref;
    if (msg->FindRef("refs", 0, &ref) != B_OK) return;
    BPath path(&ref);
    if (path.InitCheck() != B_OK) return;
    wchar_t wp[300];
    u82wc(path.Path(), wp, 300);
    if (g_pick_who >= 0 && g_pick_who < WHO_COUNT && g_pets[g_pick_who].alive) {
        Pet *p = &g_pets[g_pick_who];
        if (!custom_set(p, wp)) say(p, L"i can only open PNG pictures here, sorry", 90);
    }
}

/* ------------------------------------------------------------------ the right-click menu (built as a BPopUpMenu) */
typedef struct Menu Menu;
typedef struct { wchar_t t[96]; int cmd, chk, kind; Menu *sub; } MItem;     /* kind: 0 item, 1 label, 2 separator, 3 submenu */
struct Menu { MItem it[48]; int n; };
static Menu g_mpool[32]; static int g_mn;

static Menu *mnew(void) { if (g_mn >= 32) g_mn = 31; Menu *m = &g_mpool[g_mn++]; m->n = 0; return m; }
static void madd(Menu *m, int kind, const wchar_t *t, int cmd, int chk, Menu *sub)
{
    if (m->n >= 48) return;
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

static Menu *rope_menu(void)
{
    rope_note_click();
    Menu *m = mnew(); int any = 0;
    for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive && !g_pets[i].dead) { ITEM(m, CHARS[i].name, IDM_ROPE + i, g_pets[i].rope); any = 1; }
    if (!any) LABEL(m, L"Nobody is here");
    SEP(m);
    { Menu *ls = mnew(); for (int k = 0; k < ROPE_LENS; k++) ITEM(ls, ROPE_LEN_NAME[k], IDM_ROPE_LEN + k, k == g_rope_k); SUB(m, L"Rope length", ls); }
    ITEM(m, L"Untie everyone", IDM_ROPE_CLEAR, 0);
    return m;
}

static Menu *physics_menu(void)
{
    Menu *m = mnew();
    for (int g = 0; g < 5; g++) {
        Menu *s = mnew();
        for (int o = 0; o < 5 && SET_OPT[g][o]; o++) ITEM(s, SET_OPT[g][o], IDM_SET + g * 10 + o, o == g_set_sel[g]);
        SUB(m, SET_NAME[g], s);
    }
    SEP(m);
    ITEM(m, L"Friends may grab the cursor", IDM_CGRAB, g_cgrab);
    ITEM(m, L"Friends may mess with your windows", IDM_WINMOVE, g_winmove);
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
    Menu *cm = mnew();
    ITEM(cm, p->cimg ? L"Choose a different image..." : L"Choose an image (PNG)...", IDM_CUSTOM_LOAD, 0);
    if (p->cimg) {
        SEP(cm);
        ITEM(cm, L"Wear it on the head", IDM_CSLOT + SLOT_HEAD, p->cworn && p->cslot == SLOT_HEAD);
        ITEM(cm, L"Wear it on the face", IDM_CSLOT + SLOT_FACE, p->cworn && p->cslot == SLOT_FACE);
        ITEM(cm, L"Wear it on the neck", IDM_CSLOT + SLOT_NECK, p->cworn && p->cslot == SLOT_NECK);
        SEP(cm);
        ITEM(cm, L"Small", IDM_CSIZE + 0, p->csize == 0);
        ITEM(cm, L"Medium", IDM_CSIZE + 1, p->csize == 1);
        ITEM(cm, L"Big", IDM_CSIZE + 2, p->csize == 2);
        SEP(cm);
        ITEM(cm, L"Remove custom image", IDM_CUSTOM_DEL, 0);
    }
    SUB(am, L"Custom image", cm);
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
        ITEM(m, L"Say something", IDM_SAY, 0);
        ITEM(m, L"Wave", IDM_WAVE, 0);
        ITEM(m, L"Sit down", IDM_SIT, 0);
        ITEM(m, L"Follow my cursor", IDM_FOLLOW, 0);
        ITEM(m, L"Jump onto a window", IDM_JUMP, 0);
        ITEM(m, L"Hang from a window", IDM_HANG, 0);
        ITEM(m, L"Sit on a ledge", IDM_EDGE, 0);
        ITEM(m, L"Climb a wall", IDM_CLIMB_UP, 0);
        ITEM(m, L"Climb down and hang underneath", IDM_CLIMB_DOWN, 0);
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
    SUB(m, L"Rope on my cursor", rope_menu());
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
    if (p && p->who == WHO_VERITY) ITEM(m, L"Say his voice line", IDM_HELLO, 0);
    if (p && can_rampage(p)) ITEM(m, L"Go on a rampage (cheese pull)", IDM_RAMPAGE, 0);
    if (p) ITEM(m, L"RKO somebody", IDM_RKO, 0);
    if (p && alter_item(p)) ITEM(m, alter_item(p), IDM_ZANDRO, 0);
    if (p && round_one(p)) ITEM(m, L"Roll super fast", IDM_ROLL, 0);
    if (p && round_one(p)) ITEM(m, L"Bounce all over the screen", IDM_BOUNCE, 0);
    if (p && g_zap && p->who == WHO_BREAD) ITEM(m, L"Zap somebody (toaster)", IDM_ZAPNOW, 0);
    if (p && p->who == WHO_SUNDS) ITEM(m, L"Throw bones at somebody", IDM_BONES, 0);
    if (p && p->who == WHO_SUNDS) ITEM(m, L"Gaster blasters (with green hats)", IDM_GASTER, 0);
    if (p && g_kill && p->who == WHO_CLOCKWISE) ITEM(m, L"Kill somebody (for real)", IDM_KILLNOW, 0);
    if (p) ITEM(m, L"Starts with app", IDM_MAKE_DEFAULT, is_starter(p->who));
    if (p) { swprintf(buf, 128, L"Bye friends (everyone but %ls)", CHARS[p->who].name); ITEM(m, buf, IDM_BYE_OTHERS, 0); }
    ITEM(m, L"Bye everyone (exit)", IDM_BYE_ALL, 0);
    return m;
}

static void menu_to_popup(BMenu *bm, Menu *m)
{
    for (int i = 0; i < m->n; i++) {
        MItem *it = &m->it[i];
        if (it->kind == 2) { bm->AddSeparatorItem(); continue; }
        char u[300]; wc2u8(it->t, u, sizeof u);
        if (it->kind == 1) {
            BMenuItem *mi = new BMenuItem(u, NULL);
            mi->SetEnabled(false);
            bm->AddItem(mi);
        } else if (it->kind == 3 && it->sub) {
            /* labelFromMarked must be off, or the submenu shows the label of its marked item. */
            BPopUpMenu *sub = new BPopUpMenu(u, false, false);
            menu_to_popup(sub, it->sub);
            bm->AddItem(new BMenuItem(sub));
        } else {
            BMessage *msg = new BMessage('cwcm');
            msg->AddInt32("cmd", it->cmd);
            BMenuItem *mi = new BMenuItem(u, msg);
            if (it->chk) mi->SetMarked(true);
            bm->AddItem(mi);
        }
    }
}

static void show_menu(Pet *p);
static void choose_custom_image(Pet *p);

static void stop_firing(void);
static void show_menu(Pet *p)
{
    if (g_gun) stop_firing();        /* the menu comes in gun mode, too */
    static int open;
    if (open || (p && (!p->alive || p->st == ST_BYE))) return;
    open = 1;
    int x, y; pointer_pos(&x, &y);
    Menu *m = build_menu(p);
    int who = p ? p->who : -1;
    BPopUpMenu *menu = new BPopUpMenu("Clockwise", false, false);
    menu_to_popup(menu, m);
    BMenuItem *chosen = menu->Go(BPoint(x, y), true, true, false);
    int cmd = 0;
    if (chosen && chosen->Message()) chosen->Message()->FindInt32("cmd", &cmd);
    delete menu;
    open = 0;
    p = who >= 0 ? &g_pets[who] : NULL;
    if (!cmd || (p && !p->alive)) return;
    if (cmd == IDM_BRING_ALL) { g_bring = 1; g_bring_left = 0; return; }
    if (cmd == IDM_CUSTOM_LOAD) { if (p) choose_custom_image(p); return; }
    handle_cmd(p, cmd);
}

/* ------------------------------------------------------------------ rope overlay: one click-through window sized to the ropes */
static Window g_rope_wnd;
static uint32_t *g_rope_bits;
static int g_rope_cap;

static void plat_rope(int id, const int *xy, int n)
{
    if (id >= 0) { rope_store(id, xy, n); return; }
    int x0, y0, x1, y1;
    if (!rope_bbox(&x0, &y0, &x1, &y1)) {
        if (g_rope_wnd) { CwWindow *cw = cw_lookup(g_rope_wnd); if (cw) cw->hide_window(); }
        return;
    }
    int W = x1 - x0 + 1, H = y1 - y0 + 1;
    if (W < 1 || H < 1 || W > 8000 || H > 8000) return;
    if (!g_rope_wnd) g_rope_wnd = make_pet_win(3, -1);
    if (W * H > g_rope_cap) {
        free(g_rope_bits);
        g_rope_cap = W * H + 20000;
        g_rope_bits = (uint32_t *)malloc((size_t)g_rope_cap * 4);
        if (!g_rope_bits) { g_rope_cap = 0; return; }
    }
    memset(g_rope_bits, 0, (size_t)W * H * 4);
    for (int i = 0; i < ROPE_IDS; i++)
        if (g_rd[i].n > 0) rope_paint(g_rope_bits, W, H, x0, y0, g_rd[i].xy, g_rd[i].n, i);
    CwWindow *cw = cw_lookup(g_rope_wnd);
    if (cw) cw->present_bits(g_rope_bits, W, H, x0, y0, 255);
}

/* ------------------------------------------------------------------ input */
static Pet *pet_of_window(Window h)
{
    CwWindow *w = cw_lookup(h);
    if (!w || w->kind != 0 || w->who < 0 || w->who >= WHO_COUNT) return NULL;
    Pet *p = &g_pets[w->who];
    return p->alive ? p : NULL;
}

static void fire_clk(void)
{
    int x, y; pointer_pos(&x, &y);
    plat_shot_sound(g_weapon);
    Pet *p = pet_at(x, y);
    if (p) shoot_pet(p, x, y);
}

static void stop_firing(void) { g_firing = 0; g_fire_who = -1; }
static void fire(void) { fire_clk(); }

static void handle_press(Pet *p, uint32 buttons, int clicks)
{
    (void)clicks;
    if (!p || p->st == ST_BYE) return;
    if (buttons & B_SECONDARY_MOUSE_BUTTON) { show_menu(p); return; }
    if (!(buttons & B_PRIMARY_MOUSE_BUTTON)) return;
    static bigtime_t last_t; static int last_who = -1;
    bigtime_t now = system_time();
    int dbl = last_who == p->who && now - last_t < 350000;
    last_t = now; last_who = dbl ? -1 : p->who;
    if (g_gun) { g_firing = 1; g_fire_t = 0; g_fire_who = p->who; fire(); return; }
    if (dbl && on_ground(p) && !p->rb_on) { pet_hop(p); return; }
    int x, y; pointer_pos(&x, &y);
    p->pressed = 1; p->down_x = x; p->down_y = y;
    if (p->rb_on && (p->st == ST_FALL || p->st == ST_RAGDOLL || p->st == ST_WHANG || p->st == ST_EDGE)) begin_drag(p);
}

static void pet_mouse_up(Pet *p)
{
    if (p->dragging) end_drag(p);
    else if (p->pressed) poke(p);
    p->pressed = 0;
}

static void poll_pointer(void)
{
    static int lx = -100000, ly = -100000;
    int x, y;
    int down = (pointer_state(&x, &y) & B_PRIMARY_MOUSE_BUTTON) != 0;
    if (!down) {
        if (g_firing) stop_firing();
        for (int i = 0; i < WHO_COUNT; i++)
            if (g_pets[i].alive && (g_pets[i].pressed || (g_pets[i].dragging && g_pets[i].cg != 1))) pet_mouse_up(&g_pets[i]);
    } else {
        for (int i = 0; i < WHO_COUNT; i++) {
            Pet *p = &g_pets[i];
            if (p->alive && p->pressed && !p->dragging && abs(x - p->down_x) + abs(y - p->down_y) > 6) begin_drag(p);
        }
    }
    Pet *over = pet_at(x, y);
    if (over && !down && (x != lx || y != ly)) rub(over, x, y);
    lx = x; ly = y;
}

/* ------------------------------------------------------------------ CwWindow method bodies */
CwView::CwView(BRect frame)
    : BView(frame, "clockwise_view", B_FOLLOW_ALL, B_WILL_DRAW),
      bmp(NULL)
{
    SetViewColor(B_TRANSPARENT_COLOR);
    SetHighColor(0, 0, 0, 0);
}

CwView::~CwView()
{
    delete bmp;
    bmp = NULL;
}

void CwView::Draw(BRect updateRect)
{
    (void)updateRect;
    if (!bmp || !bmp->IsValid()) return;
    /* The window bitmap is opaque: every pixel already has the desktop background with
       the sprite composited over it, so just blit the whole thing. */
    SetDrawingMode(B_OP_COPY);
    DrawBitmap(bmp, BPoint(0, 0));
}

CwWindow::CwWindow(BRect frame, int k, int w)
    : BWindow(frame, "Clockwise", B_NO_BORDER_WINDOW_LOOK, B_NORMAL_WINDOW_FEEL,
              B_NOT_MOVABLE | B_NOT_RESIZABLE | B_NOT_ZOOMABLE | B_NOT_CLOSABLE | B_AVOID_FOCUS),
      view(NULL), kind(k), who(w), bw(0), bh(0), fw(0), fh(0), fx(0), fy(0),
      last_src(NULL), lw(0), lh(0), lx(0), ly(0)
{
    view = new CwView(Bounds());
    AddChild(view);
    cw_register(this);
}

CwWindow::~CwWindow()
{
    if (fw > 0) mark_dirty(fx, fy, fw, fh);
    cw_unregister(this);
    free(last_src);
    last_src = NULL;
    if (view) {
        view->RemoveSelf();
        delete view;
        view = NULL;
    }
}

void CwWindow::hide_window(void)
{
    if (!Lock()) return;
    if (!IsHidden()) {
        if (fw > 0) mark_dirty(fx, fy, fw, fh);
        Hide();
    }
    fw = fh = 0;
    Unlock();
}

void CwWindow::present_bits(const uint32_t *src, int W, int H, int x, int y, int alpha)
{
    (void)alpha;
    if (!src || W <= 0 || H <= 0) return;
    if (!Lock()) return;
    if (W != lw || H != lh || !last_src) {
        free(last_src);
        last_src = (uint32_t *)malloc((size_t)W * H * 4);
        lw = last_src ? W : 0; lh = last_src ? H : 0;
        if (!last_src) { Unlock(); return; }
    }
    if (fw > 0 && (fx != x || fy != y || fw != W || fh != H)) mark_dirty(fx, fy, fw, fh);
    if (src != last_src) memcpy(last_src, src, (size_t)W * H * 4);
    lx = x; ly = y;
    if (W != bw || H != bh) {
        if (view->bmp) { delete view->bmp; view->bmp = NULL; }
        view->bmp = new BBitmap(BRect(0, 0, W - 1, H - 1), B_RGBA32);
        bw = W; bh = H;
        /* Haiku BRect and BWindow::Bounds() are inclusive: a frame of width W has pixels
           0..W-1, and ResizeTo(w, h) makes the frame Right() = left + w, so Bounds()
           is BRect(0, 0, w, h) = w+1 pixels.  Size the window to exactly W x H pixels. */
        ResizeTo(W - 1, H - 1);
        view->ResizeTo(W - 1, H - 1);
        if (!view->bmp || !view->bmp->IsValid()) { bw = bh = 0; Unlock(); return; }
    }
    MoveTo(x, y);
    fx = x; fy = y; fw = W; fh = H;
    compose_locked();
    if (IsHidden()) {
        /* Show() starts the window's message loop. The first Show() leaves the window
           unlocked, so release our lock before Show() and take it again afterwards. */
        Unlock();
        Show();
        if (!Lock()) return;
        compose_locked();
    }
    Unlock();
}

/* The blood window passes a crop; every other caller presents a full bitmap. */
void CwWindow::present_region(const uint32_t *src, int W, int H, int x, int y, int rx, int ry, int rw, int rh)
{
    (void)rx; (void)ry; (void)rw; (void)rh;
    present_bits(src, W, H, x, y, 255);
}

void CwWindow::compose_locked(void)
{
    if (!last_src || !view->bmp || !view->bmp->IsValid()) return;
    int W = lw, H = lh;
    int sx0 = lx, sy0 = ly, sx1 = lx + W - 1, sy1 = ly + H - 1;
    /* Other sprites that overlap this window.  Each window paints all of our sprites that
       lie under it, so overlapping pets, bubbles, blood and rope do not erase each other. */
    struct { CwWindow *o; int x0, y0, x1, y1; } ov[80];
    int nov = 0;
    for (int i = 0; i < g_nallwins && nov < 80; i++) {
        CwWindow *o = g_allwins[i];
        if (o == this || !o->last_src || o->fw <= 0 || o->lw <= 0 || o->lh <= 0) continue;
        int x0 = o->lx, y0 = o->ly, x1 = o->lx + o->lw - 1, y1 = o->ly + o->lh - 1;
        if (x0 < sx0) x0 = sx0;
        if (y0 < sy0) y0 = sy0;
        if (x1 > sx1) x1 = sx1;
        if (y1 > sy1) y1 = sy1;
        if (x0 > x1 || y0 > y1) continue;
        ov[nov].o = o; ov[nov].x0 = x0; ov[nov].y0 = y0; ov[nov].x1 = x1; ov[nov].y1 = y1;
        nov++;
    }
    /* Lower layers first: pets (0), bubbles (1), blood (2), rope (3). */
    for (int i = 0; i < nov; i++) {
        for (int j = i + 1; j < nov; j++) {
            if (ov[j].o->kind < ov[i].o->kind) {
                typeof(ov[0]) t = ov[i]; ov[i] = ov[j]; ov[j] = t;
            }
        }
    }
    uint32_t *d = (uint32_t *)view->bmp->Bits();
    int32_t bpr = view->bmp->BytesPerRow();
    /* 1. the desktop picture */
    for (int row = 0; row < H; row++) {
        uint32_t *o = (uint32_t *)((uint8_t *)d + (size_t)row * bpr);
        int gy = ly + row;
        for (int col = 0; col < W; col++)
            o[col] = 0xFF000000u | (bg_at(lx + col, gy) & 0x00FFFFFFu);
    }
    /* 2. other sprites, each only over its clipped rectangle */
    for (int k = 0; k < nov; k++) {
        CwWindow *ow = ov[k].o;
        for (int gy = ov[k].y0; gy <= ov[k].y1; gy++) {
            uint32_t *o = (uint32_t *)((uint8_t *)d + (size_t)(gy - ly) * bpr);
            const uint32_t *os = ow->last_src + (size_t)(gy - ow->ly) * ow->lw;
            for (int gx = ov[k].x0; gx <= ov[k].x1; gx++) {
                uint32_t sp = os[gx - ow->lx];
                if (sp >> 24) o[gx - lx] = comp_over_bg(sp, o[gx - lx]);
            }
        }
    }
    /* 3. this window's own sprite on top */
    for (int row = 0; row < H; row++) {
        uint32_t *o = (uint32_t *)((uint8_t *)d + (size_t)row * bpr);
        const uint32_t *s = last_src + (size_t)row * W;
        for (int col = 0; col < W; col++) {
            uint32_t sp = s[col];
            if (!(sp >> 24)) continue;
            if ((sp >> 24) == 255) o[col] = 0xFF000000u | (sp & 0x00FFFFFFu);
            else o[col] = comp_over_bg(sp, o[col]);
        }
    }
    /* Match the view color to the background at the window corner, to reduce flicker. */
    uint32_t c = bg_at(lx, ly);
    rgb_color col = { (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c, 255 };
    view->SetViewColor(col);
    view->Invalidate();
}

/* ------------------------------------------------------------------ input queue
 * All game logic (core.h) runs on the main loop thread only.  A window's message thread
 * must not call into it: shooting a pet changes rigid-body state, creates the blood window
 * and touches the window list, and doing that beside the main loop froze the app.  So window
 * threads only put an event in this queue and the main loop handles it. */
typedef struct { int type; int who; int buttons; int clicks; } CwInput;   /* type 0 press, 1 release, 2 menu */
static CwInput g_inq[64];
static volatile int g_inq_n;

static void queue_input(int type, int who, int buttons, int clicks)
{
    int i = __sync_fetch_and_add(&g_inq_n, 1);
    if (i >= 0 && i < 64) {
        g_inq[i].type = type; g_inq[i].who = who; g_inq[i].buttons = buttons; g_inq[i].clicks = clicks;
    }
    __sync_synchronize();
}

void CwWindow::MessageReceived(BMessage *message)
{
    switch (message->what) {
    case B_MOUSE_DOWN: {
        int32 buttons = 0, clicks = 1;
        message->FindInt32("buttons", &buttons);
        message->FindInt32("clicks", &clicks);
        if (kind >= 0 && kind <= 3) {
            int w = (kind == 0 || kind == 1) ? who : -2;   /* -2: overlay window, find the pet under the pointer */
            int menu = (buttons & B_SECONDARY_MOUSE_BUTTON) && !(buttons & B_PRIMARY_MOUSE_BUTTON);
            queue_input(menu ? 2 : 0, w, (int)buttons, (int)clicks);
        }
        break;
    }
    case B_MOUSE_UP:
        if (kind >= 0 && kind <= 3) queue_input(1, (kind == 0 || kind == 1) ? who : -2, 0, 0);
        break;
    default:
        BWindow::MessageReceived(message);
        break;
    }
}

void CwView::MessageReceived(BMessage *message)
{
    /* The server sends mouse messages to the view under the pointer; pass them to the window. */
    if (message->what == B_MOUSE_DOWN || message->what == B_MOUSE_UP) {
        CwWindow *w = dynamic_cast<CwWindow *>(Window());
        if (w) {
            w->MessageReceived(message);
            return;
        }
    }
    BView::MessageReceived(message);
}

/* ------------------------------------------------------------------ timing: physics at a fixed 60 Hz, behaviour every 30 ms */
static double now_s(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

static void process_input(void)
{
    int n = g_inq_n;
    if (n > 64) n = 64;
    CwInput q[64];
    for (int i = 0; i < n; i++) q[i] = g_inq[i];
    __sync_synchronize();
    g_inq_n = 0;
    for (int i = 0; i < n; i++) {
        int who = q[i].who;
        Pet *p = NULL;
        if (who >= 0 && who < WHO_COUNT) p = &g_pets[who];
        else if (who == -2) { int x, y; pointer_pos(&x, &y); p = pet_at(x, y); }
        if (q[i].type == 2) {
            if (p && p->alive && p->st != ST_BYE) show_menu(p);
        } else if (q[i].type == 0) {
            if (p && p->alive) handle_press(p, (uint32)q[i].buttons, q[i].clicks);
        } else if (q[i].type == 1) {
            if (who == -2) {
                for (int k = 0; k < WHO_COUNT; k++)
                    if (g_pets[k].alive && (g_pets[k].pressed || g_pets[k].dragging)) pet_mouse_up(&g_pets[k]);
            } else if (p && p->alive && (p->pressed || p->dragging)) pet_mouse_up(p);
        }
        /* a menu can open and run its own message loop; events queued meanwhile are
           meant for the menu, not for the pets, so drop any that arrived during it */
        int extra = g_inq_n;
        if (extra > 64) extra = 64;
        if (extra > 0) g_inq_n = 0;
    }
}

static int g_booted;

static void run_frames(void)
{
    static int busy;
    if (busy) return;
    busy = 1;
    if (!g_booted) {
        /* Wait for a real desktop snapshot before creating any window.  The first
           BScreen::ReadBitmap before the app loop runs returned black, and the first
           pet window then froze that black patch in g_bg. */
        if (!g_bg_ok) bg_refresh();
        if (!g_bg_ok) { busy = 0; return; }
        g_booted = 1;
        spawn_starters();
    }
    process_input();
    poll_pointer();
    bigtime_t nowt = system_time();
    if (nowt - g_bg_time > 200000) bg_refresh();
    double now = now_s();
    int guard = 0;
    while (now >= g_next && guard++ < catch_up() && !g_quit) {
        g_next += FRAME_REAL;
        g_acc_tick += FRAME_DT * 1000.0;
        int legacy = 0, refreshed = 0;
        if (g_acc_tick >= TICK_MS) { g_acc_tick -= TICK_MS; legacy = 1; }
        if (legacy) { refreshed = (++g_tick % 2) == 0; if (refreshed) refresh_plats(); }
        core_frame(legacy, refreshed);
        if (legacy) {
            gore_tick(refreshed);
            if (g_firing) {
                if (!g_gun) stop_firing();
                else if (WEAPONS[g_weapon].rate && ++g_fire_t % WEAPONS[g_weapon].rate == 0) fire();
            }
        }
    }
    if (now >= g_next) g_next = now + FRAME_REAL;
    busy = 0;
}

/* ------------------------------------------------------------------ application and main loop */
class CwApp : public BApplication {
public:
    CwApp() : BApplication("application/x-vnd.Clockwise") {}
    virtual void ReadyToRun()
    {
        new BMessageRunner(be_app_messenger, new BMessage('tick'), 16000);
    }
    virtual void MessageReceived(BMessage *message)
    {
        switch (message->what) {
        case 'tick':
            if (g_quit) { Quit(); return; }
            run_frames();
            return;
        case 'opnf':
            handle_openf(message);
            return;
        case 'warp':
            return;
        default:
            BApplication::MessageReceived(message);
            return;
        }
    }
    virtual bool QuitRequested()
    {
        g_quit = 1;
        return true;
    }
};

int main(int argc, char **argv)
{
    g_debug = getenv("CLOCKWISE_DEBUG") != NULL;
    double size_arg = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "tiny")) size_arg = SIZE_TINY;
        else if (!strcmp(argv[i], "medium")) size_arg = SIZE_MEDIUM;
        else if (!strcmp(argv[i], "big")) size_arg = SIZE_BIG;
        else if (!strncmp(argv[i], "--scale=", 8)) { double v = atof(argv[i] + 8); if (v > 0.2 && v < 4) size_arg = v; }
        else if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) { printf("usage: %s [tiny|medium|big] [--scale=F]\n", argv[0]); return 0; }
    }

    srand((unsigned)(time(NULL) ^ (getpid() << 8)));
    bl_seed_state ^= (uint32_t)time(NULL) * 2654435761u;
    ini_load();

    /* The application object must exist before BScreen is used. */
    CwApp *app = new CwApp();
    app->SetName("Clockwise & family");
    read_workarea();

    core_init();
    sound_init();
    refresh_plats();
    g_next = now_s();

    app->Run();

    for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
    sound_cleanup();
    return 0;
}
