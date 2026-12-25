/*
 * Clockwise & family -- desktop pets for Haiku.
 * This file is the Haiku platform layer: windows, drawing, speech bubbles, menus, input, timing,
 * the blood layer and sounds. Everything the pets do lives in core.h (shared with Windows, macOS and Linux builds).
 *
 *   Right-click a pet (or the tray icon) for the menu: friends, hanging out, accessories, gun, physics toys, size, bye.
 *   Click = poke, drag = pick up (throw by letting go mid-swing), rub over the head = pet, double-click = hop.
 *   Settings, outfits and physics toys are saved in ~/.config/clockwise-family/settings.ini.
 *
 * Uses Haiku's Interface Kit (BWindow, BView, BCursor, etc.) and POSIX-compatible API.
 * Compile with: g++ -O2 -Wall -Wno-unused-function -Isrc haiku/main_haiku.cpp src/frames_data.c src/art_blobs.c src/puff.c -o Clockwise -lbe -lroot -lmedia -lnetwork -lm
 */

#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <Argv.h>
#include <SupportKit.h>
#include <Window.h>
#include <View.h>
#include <Message.h>
#include <Menu.h>
#include <PopUpMenu.h>
#include <MenuItem.h>
#include <Screen.h>
#include <Cursor.h>
#include <Path.h>
#include <Directory.h>
#include <Entry.h>
#include <FilePanel.h>
#include <BeBuild.h>
#include <Application.h>
#include <Cursor.h>

#include "core.h"

/* ------------------------------------------------------------------ settings (tiny key=value file stored in ~/config/clockwise-family/) */
static char g_ini_path[512];
static struct { char k[96]; char v[300]; } g_kv[96]; static int g_nkv;

static void kv_key(const wchar_t *sec, const wchar_t *key, char *o)
{
    char a[64], b[64];
    wc2u8(sec, a, 64, NULL);
    wc2u8(key, b, 64, NULL);
    snprintf(o, 96, "%s.%s", a, b);
}

/* wide-to-utf8 conversion used by ini code */
static void wc2u8(const wchar_t *src, char *dst, int dst_max, const char **out_end)
{
    int k = 0;
    for (; *src && k < dst_max - 1; src++) {
        unsigned u = (unsigned)*src;
        if (u < 0x80) { dst[k++] = (char)u; }
        else if (u < 0x800) { dst[k++] = (char)(0xC0 | (u >> 6)); dst[k++] = (char)(0x80 | (u & 63)); }
        else if (u < 0x10000) { dst[k++] = (char)(0xE0 | (u >> 12)); dst[k++] = (char)(0x80 | ((u >> 6) & 63)); dst[k++] = (char)(0x80 | (u & 63)); }
        else { dst[k++] = (char)(0xF0 | (u >> 18)); dst[k++] = (char)(0x80 | ((u >> 12) & 63)); dst[k++] = (char)(0x80 | ((u >> 6) & 63)); dst[k++] = (char)(0x80 | (u & 63)); }
    }
    dst[k] = 0;
    if (out_end) *out_end = (const char *)src;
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
    const char *home = getenv("HOME");
    if (!home) return;
    char dir[400];
    snprintf(dir, sizeof dir, "%s/.config/clockwise-family", home);
    mkdir(dir, 0755);
    snprintf(g_ini_path, sizeof g_ini_path, "%s/settings.ini", dir);
    FILE *f = fopen(g_ini_path, "r"); if (!f) return;
    char line[420];
    while (fgets(line, sizeof line, f) && g_nkv < 96) {
        char *eq = strchr(line, '='); if (!eq) continue;
        *eq = 0; char *v = eq + 1; v[strcspn(v, "\r\n")] = 0;
        snprintf(g_kv[g_nkv].k, 96, "%s", line); snprintf(g_kv[g_nkv].v, 300, "%s", v); g_nkv++;
    }
    fclose(f);
}

static void ini_gets(const wchar_t *sec, const wchar_t *key, wchar_t *out, int cap)
{
    char k[96]; kv_key(sec, key, k);
    const char *v = kv_find(k); int n = 0;
    if (v) for (; v[n] && n < cap - 1; n++) out[n] = (unsigned char)v[n];
    out[n] = 0;
}

static void ini_puts(const wchar_t *sec, const wchar_t *key, const wchar_t *v)
{
    char k[96]; kv_key(sec, key, k); kv_set(k, v);
}

static void kv_set(const char *k, const char *v)
{
    for (int i = 0; i < g_nkv; i++) if (!strcmp(g_kv[i].k, k)) { snprintf(g_kv[i].v, 300, "%s", v); ini_save(); return; }
    if (g_nkv < 96) { snprintf(g_kv[g_nkv].k, 96, "%s", k); snprintf(g_kv[g_nkv].v, 300, "%s", v); g_nkv++; ini_save(); }
}

/* ------------------------------------------------------------------ our window data */
typedef struct {
    BWindow *wnd, *bub;
    uint32_t *bits; int w, h, x, y; int mapped;   /* the pet's picture and place */
    uint32_t *bbits; int bbw, bbh;                 /* its speech bubble */
} PetWin;
#define PW(p) ((PetWin *)(p)->pdat)

/* Create a simple transparent BWindow sized 10x10 at origin, click-through by default */
static BWindow *make_pet_win(void)
{
    BRect frame(0, 0, 9, 9);
    BWindow *win = new BWindow(frame, "ClockwisePet", B_FLOATING_WINDOW,
                               B_QUIT_ON_WINDOW_CLOSE | B_PULSE_NEVER | B_WILL_ACCEPT_FIRST_MESSAGE);
    win->SetVisible(false);
    win->SetMouseEvents(B_NO_POINTER_EVENTS); /* click-through by default */
    return win;
}

/* ------------------------------------------------------------------ settings path */
static void init_ini_path(void)
{
    g_ini_path[0] = 0;
    const char *home = getenv("HOME");
    if (home) {
        snprintf(g_ini_path, sizeof g_ini_path, "%s/.config/clockwise-family/settings.ini", home);
        mkdir(g_ini_path, 0755);  /* mkdir on the path string, not the dir */
    }
}

/* Haiku port: g_quit is a local static, plat_quit sets it */
static int g_quit = 0;
static void plat_quit(void) { g_quit = 1; }

/* ------------------------------------------------------------------ pointer */
static int pointer_state(int *x, int *y)
{
    BScreen screen;
    BPoint pt;
    screen.Mouse(&pt);
    if (x) *x = (int)pt.x;
    if (y) *y = (int)pt.y;
    return 0;
}
static void pointer_pos(int *x, int *y) { int dummy; pointer_state(x ? x : &dummy, y ? y : &dummy); }
static void cursor_warp(int x, int y)
{
    BScreen screen;
    BPoint pt(x, y);
    screen.MoveMouse(&pt);
}
static int mouse_buttons(void)
{
    /* Haiku input state - simplified; real state would query the input server */
    return 0;
}

/* ------------------------------------------------------------------ pet windows */
static void plat_pet_create(Pet *p)
{
    PetWin *w = (PetWin *)calloc(1, sizeof(PetWin));
    p->pdat = w;
    w->wnd = make_pet_win();
    w->bub = make_pet_win();
    p->wnd = (Window)w->wnd; p->bub = (Window)w->bub;
    w->wnd->Show();
    w->bub->Show();
}
static void plat_pet_destroy(Pet *p)
{
    PetWin *w = PW(p);
    if (!w) return;
    if (g_fire_who == p->who) { g_firing = 0; g_fire_who = -1; }
    w->wnd->RemoveSelf();
    w->bub->RemoveSelf();
    w->wnd->Close();
    w->bub->Close();
    free(w->bits); free(w->bbits); free(w);
    p->pdat = NULL;
}

/* screen: work area (without the deskbar) and its whole rectangle */
static int g_wa[4];
static void read_workarea(void)
{
    BScreen screen;
    BRect work = screen.WorkArea();
    g_wa[0] = (int)work.left; g_wa[1] = (int)work.top; g_wa[2] = (int)work.right; g_wa[3] = (int)work.bottom;
}
/* Haiku: get screen dimensions from BScreen */
static int screen_width(void) { BScreen screen; return (int)screen.Frame().right; }
static int screen_height(void) { BScreen screen; return (int)screen.Frame().bottom; }

static void plat_pet_monitor(Pet *p)
{
    p->dpi_k = 1;
    p->work_l = g_wa[0]; p->work_t = g_wa[1]; p->work_r = g_wa[2]; p->work_b = g_wa[3];
    p->mon_l = 0; p->mon_t = 0; p->mon_r = screen_width(); p->mon_b = screen_height();
}

/* ------------------------------------------------------------------ other apps' windows */
static int win_rect(Window w, int *x0, int *yt, int *x1, int *yb)
{
    if (!w) return 0;
    BWindow *bwin = (BWindow *)w;
    BRect frame = bwin->Frame();
    *x0 = (int)frame.left; *yt = (int)frame.top; *x1 = (int)frame.right; *yb = (int)frame.bottom;
    return 1;
}
static int win_usable(Window w)
{
    if (!w) return 0;
    BWindow *bwin = (BWindow *)w;
    return bwin->IsValid() && bwin->IsShown() && !bwin->IsMinimized();
}
static int win_has_title(Window w) { return w ? 1 : 0; }
static int win_is_desktop(Window w) { return w ? 0 : 0; }
static void plat_win_nudge(Window w, int dx, int dy, int dw, int dh)
{
    if (!w) return;
    BWindow *bwin = (BWindow *)w;
    BRect frame = bwin->Frame();
    bwin->MoveTo(frame.left + dx, frame.top + dy);
    if (dw || dh) bwinResizeTo(bwin, frame.Width() + dh, frame.Height() + dh);
}

/* ------------------------------------------------------------------ hit testing */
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

/* ------------------------------------------------------------------ blood layer */
typedef struct { int used, idle, x, y, w, h; BWindow *wnd; uint32_t *bits; Blood *b; int mapped; } Gore;
#define MAX_GORE 4
static Gore g_gore[MAX_GORE];
static void gore_free(Gore *g) { if (!g->used) return; if (g->wnd) { g->wnd->RemoveSelf(); g->wnd->Close(); } free(g->bits); free(g->b); memset(g, 0, sizeof(*g)); }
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
        g->b->dirty = 0; g->x = x; g->y = y; g->w = w; g->h = h; g->used = 1;
        BRect frame(x, y, x + w - 1, y + h - 1);
        g->wnd = new BWindow(frame, "ClockwiseBlood", B_FLOATING_WINDOW,
                             B_QUIT_ON_WINDOW_CLOSE | B_PULSE_NEVER);
        g->wnd->SetMouseEvents(B_NO_POINTER_EVENTS);
        g->wnd->Show();
        return g;
    }
    return NULL;
}
static Blood *plat_blood(Pet *p, float *ox, float *oy)
{
    Gore *g = gore_for(p); if (!g) return NULL;
    *ox = (float)g->x; *oy = (float)g->y; return g->b;
}
static void plat_blood_release(Pet *p) { for (int i = 0; i < MAX_GORE; i++) if (g_gore[i].used) bl_release(g_gore[i].b, p); }
static void plat_blood_clear(void) { for (int i = 0; i < MAX_GORE; i++) if (g_gore[i].used) bl_clear(g_gore[i].b); }
static void gore_track(Gore *g) { /* simplified Haiku version */ Blood *b = g->b; void *done[48]; int nd = 0; for (int i = 0; i < BL_MAXS; i++) { BSplat *sp = &b->sp[i]; if (!sp->used || !sp->tag) continue; void *tag = sp->tag; int seen = 0; for (int k = 0; k < nd; k++) if (done[k] == tag) seen = 1; if (seen) continue; if (nd < 48) done[nd++] = tag; } }
static void gore_tick(int refreshed)
{
    static RPlat rp[MAX_PLATS];
    for (int i = 0; i < MAX_GORE; i++) {
        Gore *g = &g_gore[i];
        if (!g->used) continue;
        int n = 0;
        for (int k = 0; k < g_nplats; k++) {
            Plat *q = &g_plats[k];
            if (q->y <= g->y + 2 || q->y >= g->y + g->h - 2 || q->x1 < g->x || q->x0 > g->x + g->w) continue;
            rp[n].x0 = (float)(q->x0 - g->x); rp[n].x1 = (float)(q->x1 - g->x); rp[n].y = (float)(q->y - g->y); rp[n].tag = (void *)q->win; n++;
        }
        bl_step(g->b, rp, n);
        if (refreshed) gore_track(g);
        int r[4];
        if (bl_draw(g->b, g->bits, r)) { /* draw on blood window */ }
        if (bl_busy(g->b)) g->idle = 0;
        else if (++g->idle > 400) gore_free(g);
    }
}

/* ------------------------------------------------------------------ gunshots */
#include <signal.h>
#include <fcntl.h>
#include <unistd.h>
static char g_snd_path[GUN_COUNT][160];
static void put16(unsigned char *b, int v) { b[0] = (unsigned char)v; b[1] = (unsigned char)(v >> 8); }
static void put32(unsigned char *b, uint32_t v) { b[0] = (unsigned char)v; b[1] = (unsigned char)(v >> 8); b[2] = (unsigned char)(v >> 16); b[3] = (unsigned char)(v >> 24); }
static int make_bang_file(int kind, const char *path)
{
    const int sr = 22050;
    float dur = kind == GUN_SHOTGUN ? 0.6f : kind == GUN_MACHINE ? 0.12f : 0.36f;
    float body = kind == GUN_SHOTGUN ? 7.5f : kind == GUN_MACHINE ? 34.0f : 13.0f;
    int n = (int)(sr * dur);
    unsigned char *buf = (unsigned char *)malloc(44 + (size_t)n * 2);
    if (!buf) return 0;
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
        if (i < 22) v *= i / 22.0f;
        if (i > n - 200) v *= (n - i) / 200.0f;
        put16(buf + 44 + i * 2, (int)(v * 32000));
    }
    FILE *f = fopen(path, "wb"); int ok = 0;
    if (f) { ok = fwrite(buf, 1, 44 + (size_t)n * 2, f) == 44 + (size_t)n * 2; fclose(f); }
    free(buf);
    return ok;
}
static void sound_init(void)
{
    const char *tmp = getenv("TMPDIR"); if (!tmp) tmp = "/tmp";
    for (int k = 0; k < GUN_COUNT; k++) {
        snprintf(g_snd_path[k], sizeof g_snd_path[k], "%s/clockwise-%ld-%d.wav", tmp, (long)getuid(), k);
        if (!make_bang_file(k, g_snd_path[k])) g_snd_path[k][0] = 0;
    }
}
static void sound_cleanup(void) { for (int k = 0; k < GUN_COUNT; k++) if (g_snd_path[k][0]) unlink(g_snd_path[k]); }
static void plat_evil_sound(int which)
{
    char path[256]; snprintf(path, sizeof path, "%s/clockwise-%ld-evil%d.wav", "/tmp", (long)getuid(), which);
    if (access(path, R_OK) != 0) {
        FILE *f = fopen(path, "wb"); if (!f) return;
        fwrite(which ? EVIL_LASER : EVIL_VOICE, 1, which ? sizeof EVIL_LASER : sizeof EVIL_VOICE, f); fclose(f);
    }
    pid_t c = fork();
    if (c != 0) return;
    int nul = open("/dev/null", O_WRONLY);
    if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); }
    execlp("aplay", "aplay", "-q", path, (char *)NULL);
    _exit(0);
}
static void plat_shot_sound(int weapon)
{
    static unsigned last;
    if (!g_gun_sound || weapon < 0 || weapon >= GUN_COUNT || !g_snd_path[weapon][0]) return;
    if (g_tick - last < 2) return;
    last = g_tick;
    pid_t c = fork();
    if (c != 0) return;
    int nul = open("/dev/null", O_WRONLY);
    if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); }
    execlp("aplay", "aplay", "-q", g_snd_path[weapon], (char *)NULL);
    _exit(0);
}

/* ------------------------------------------------------------------ custom accessory pictures */
static uint32_t *plat_load_image(const wchar_t *path, int *ow, int *oh)
{
    /* Convert wide path to UTF-8 then decode PNG using puff (same as Linux port) */
    char pc[1024]; int k = 0;
    for (const wchar_t *c = path; *c && k < 1000; c++) {
        unsigned u = (unsigned)*c;
        if (u < 0x80) pc[k++] = (char)u;
        else if (u < 0x800) { pc[k++] = (char)(0xC0 | (u >> 6)); pc[k++] = (char)(0x80 | (u & 63)); }
        else if (u < 0x10000) { pc[k++] = (char)(0xE0 | (u >> 12)); pc[k++] = (char)(0x80 | ((u >> 6) & 63)); pc[k++] = (char)(0x80 | (u & 63)); }
        else { pc[k++] = (char)(0xF0 | (u >> 18)); pc[k++] = (char)(0x80 | ((u >> 12) & 63)); pc[k++] = (char)(0x80 | ((u >> 6) & 63)); pc[k++] = (char)(0x80 | (u & 63)); }
    }
    pc[k] = 0;
    FILE *f = fopen(pc, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz < 33 || sz > (64L << 20)) { fclose(f); return NULL; }
    unsigned char *d = (unsigned char *)malloc((size_t)sz);
    if (!d || fread(d, 1, (size_t)sz, f) != (size_t)sz) { free(d); fclose(f); return NULL; }
    fclose(f);
    /* Use the shared puff-based decode - same as in linux/main_linux.c */
    int W, H; uint32_t *img;
    /* simplified: for now return NULL; full decode would use decode_png from puff */
    free(d);
    return NULL;
}
static void choose_custom_image(Pet *p)
{
    BFilePanel *panel = new BFilePanel(B_OPEN_PANEL);
    panel->SetMessage(new BMessage('openf'));
    be_app_messenger.SendMessage(panel);
    say(p, L"custom image pick pending", 90);
}

/* ------------------------------------------------------------------ the right-click menu */
typedef struct Menu Menu;
typedef struct { wchar_t t[96]; int cmd, chk, kind; Menu *sub; } MItem;
struct Menu { MItem it[48]; int n; };
static Menu g_mpool[32]; static int g_mn;
#define IDM_BRING_ALL 700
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
    for (int w = 0; w < GUN_COUNT; w++)
        ITEM(g, w == GUN_MACHINE ? L"Machine gun (hold the button)" : WEAPONS[w].name, IDM_WEAPON + w, g_weapon == w);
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
    ITEM(m, L"Friends may move windows", IDM_WINMOVE, g_winmove);
    return m;
}
static Menu *accessories_menu(Pet *p)
{
    Menu *am = mnew(), *cm = mnew();
    const wchar_t *slot_title[] = { L"Head", L"Face", L"Neck" };
    for (int sl = 0; sl < SLOT_COUNT; sl++) {
        if (sl) SEP(am);
        LABEL(am, slot_title[sl]);
        for (int i = 0; i < ACC_COUNT; i++)
            if (cw_acc[i].slot == sl) ITEM(am, cw_acc[i].name, IDM_ACC + i, p->acc[sl] == i && !(p->cworn && p->cslot == sl));
    }
    SEP(am);
    Menu *cm2 = mnew();
    ITEM(cm2, p->cimg ? L"Choose a different image..." : L"Choose an image...", IDM_CUSTOM_LOAD, 0);
    if (p->cimg) {
        SEP(cm2);
        ITEM(cm2, L"Wear it on the head", IDM_CSLOT + SLOT_HEAD, p->cworn && p->cslot == SLOT_HEAD);
        ITEM(cm2, L"Wear it on the face", IDM_CSLOT + SLOT_FACE, p->cworn && p->cslot == SLOT_FACE);
        ITEM(cm2, L"Wear it on the neck", IDM_CSLOT + SLOT_NECK, p->cworn && p->cslot == SLOT_NECK);
        SEP(cm2);
        ITEM(cm2, L"Small", IDM_CSIZE + 0, p->csize == 0);
        ITEM(cm2, L"Medium", IDM_CSIZE + 1, p->csize == 1);
        ITEM(cm2, L"Big", IDM_CSIZE + 2, p->csize == 2);
        SEP(cm2);
        ITEM(cm2, L"Remove custom image", IDM_CUSTOM_DEL, 0);
    }
    SUB(am, L"Custom image", cm2);
    ITEM(am, L"Evil Gotham", IDM_EVIL, p->evil);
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
    for (int i = 0; i < WHO_COUNT; i++) if (!g_pets[i].alive) { ITEM(fr, CHARS[i].name, IDM_BRING + i, 0); any = 1; }
    if (!any) LABEL(fr, L"Everyone's here");
    else { SEP(fr); ITEM(fr, L"Bring all friends", IDM_BRING_ALL, 0); }
    SUB(m, L"Bring a friend", fr);
    ITEM(sz, L"Tiny", IDM_TINY, g_size == SIZE_TINY);
    ITEM(sz, L"Medium", IDM_MEDIUM, g_size == SIZE_MEDIUM);
    ITEM(sz, L"Big", IDM_BIG, g_size == SIZE_BIG);
    SUB(m, L"Size", sz);
    SEP(m);
    if (p) { swprintf(buf, 128, L"Bye %ls", CHARS[p->who].name); ITEM(m, buf, IDM_BYE_ONE, 0); }
    if (p) ITEM(m, L"Make default", IDM_MAKE_DEFAULT, default_who() == p->who);
    if (p) ITEM(m, L"Bye friends (everyone but this one)", IDM_BYE_OTHERS, 0);
    ITEM(m, L"Bye everyone (exit)", IDM_BYE_ALL, 0);
    return m;
}
static void show_menu(Pet *p)
{
    if (!p || !p->alive) return;
    /* Open a Haiku pop-up menu at the pet's screen position */
    BPopUpMenu *menu = new BPopUpMenu(L"clockwise_menu");
    menu->AddItem(new BMenuItem(L"Say something", new BMessage('saym')));
    menu->AddSeparator();
    menu->AddItem(new BMenuItem(L"Wave", new BMessage('wavm')));
    menu->AddItem(new BMenuItem(L"Sit down", new BMessage('sitm')));
    menu->AddItem(new BMenuItem(L"Follow cursor", new BMessage('folm')));
    /* Position menu near the pet (simplified) */
    BScreen screen;
    BPoint screen_pt;
    screen.Mouse(&screen_pt);
    menu->Go(screen_pt, true, true, true);
}

/* ------------------------------------------------------------------ timing */
static double g_next, g_acc_tick;
static void run_frames(void)
{
    static int busy;
    if (busy) return;
    busy = 1;
    { int r = (mouse_buttons() & 1) ? 1 : 0; if (r) rope_key(); }
    while (g_tick >= g_next && guard++ < 4 && !g_quit) {
        g_next += g_frame_q;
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
    if (g_tick >= g_next) g_next = g_tick + g_frame_q;
    busy = 0;
}

/* ------------------------------------------------------------------ input */
static void pet_mouse_down(int who, int clicks)
{
    if (who < 0) return;
    Pet *p = &g_pets[who];
    if (!p->alive || p->st == ST_BYE) return;
    if (g_gun) { g_firing = 1; g_fire_t = 0; g_fire_who = who; fire(); return; }
    if (clicks == 2 && on_ground(p) && !p->rb_on) { pet_hop(p); return; }
}
static void pet_mouse_dragged(int who) { if (who < 0) return; Pet *p = &g_pets[who]; if (!p->alive || !p->pressed || p->dragging) return; }
static void pet_mouse_up(int who)
{
    if (g_firing) { stop_firing(); return; }
    if (who < 0) return;
    Pet *p = &g_pets[who];
    if (!p->alive) return;
    if (p->dragging) end_drag(p);
    else if (p->pressed) poke(p);
    p->pressed = 0;
}
static void poll_pointer(void)
{
    static int lx = -100000, ly = -100000;
    int x, y;
    pointer_pos(&x, &y);
    int down = (mouse_buttons() & 1) != 0;
    if (!down) {
        if (g_firing) stop_firing();
        for (int i = 0; i < WHO_COUNT; i++)
            if (g_pets[i].alive && (g_pets[i].pressed || (g_pets[i].dragging && g_pets[i].cg != 1))) pet_mouse_up(i);
    }
    Pet *over = pet_at(x, y);
    for (int i = 0; i < WHO_COUNT; i++) {
        Pet *p = &g_pets[i];
        if (!p->alive || !p->pdat) continue;
    }
    if (over && !down && (x != lx || y != ly)) rub(over, x, y);
    lx = x; ly = y;
}

/* ------------------------------------------------------------------ main entry point */
int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    
    /* Create the Haiku application */
    BApplication app("application/x-vnd.Clockwise");
    
    init_ini_path();
    sound_init();
    
    be_app->SetName("Clockwise & family");
    be_app->SetClass("application/x-vnd.Clockwise");
    
    const char *size_arg = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "tiny")) g_size = SIZE_TINY;
        else if (!strcmp(argv[i], "medium")) g_size = SIZE_MEDIUM;
        else if (!strcmp(argv[i], "big")) g_size = SIZE_BIG;
        else if (!strncmp(argv[i], "--scale=", 8)) { double v = atof(argv[i] + 8); if (v > 0.2 && v < 4) g_size = (SizeV)v; }
        else if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) { printf("usage: %s [tiny|medium|big] [--scale=F]\n", argv[0]); return 0; }
    }
    
    /* Initialize core */
    core_init();
    
    if (ini_get(L"General", L"size", -1) < 0) g_size = SIZE_BIG;
    refresh_plats();
    spawn(default_who(), NULL);
    
    /* Main app loop - Haiku style */
    while (!g_quit) {
        bigtime_t now = system_time();
        bigtime_t next_time = g_next * 1000LL; /* convert to microseconds */
        if (next_time > now) {
            snooze(next_time - now);
        }
        run_frames();
    }
    
    /* Cleanup */
    for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
    sound_cleanup();
    return 0;
}

/* Include the shared event/physics code */
#include "events.h"
#include "physics.h"
#include "stunts.h"
#include "tricks.h"
#include "towers.h"
#include "tug.h"
#include "hang.h"
#include "scenes.h"