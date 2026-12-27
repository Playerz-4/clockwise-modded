/* The settings and character creator window (ui/studio.html) talks to the engine through this one function,
 * whatever the front end is. A request is one line ("state", "cmd ID WHO", "bringall", "launch",
 * "save SLOT", "delete SLOT", "get SLOT", "html"), for save followed by the file in base64 on the next line.
 * The answer is JSON (for "html" the page itself); the caller frees it. Include after core.h; call it from
 * the thread that runs the pets. */
#pragma once
#include <stdarg.h>
#include "ui_html.h"

typedef struct { char *s; size_t n, cap; } UiStr;
static void ui_raw(UiStr *u, const char *s, size_t len)
{
    if (u->n + len + 1 > u->cap) { u->cap = (u->n + len + 1) * 2; u->s = (char *)realloc(u->s, u->cap); }
    memcpy(u->s + u->n, s, len); u->n += len; u->s[u->n] = 0;
}
static void ui_add(UiStr *u, const char *fmt, ...)
{
    char b[512]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    ui_raw(u, b, strlen(b));
}
static void ui_wstr(UiStr *u, const wchar_t *w)      /* as a JSON string */
{
    ui_raw(u, "\"", 1);
    for (; w && *w; w++) {
        unsigned c = (unsigned)*w;
        if (c >= 0xD800 && c < 0xDC00 && w[1]) { c = 0x10000 + ((c - 0xD800) << 10) + ((unsigned)w[1] - 0xDC00); w++; }
        if (c == '"' || c == '\\') ui_add(u, "\\%c", (int)c);
        else if (c < 32) ui_add(u, "\\u%04x", c);
        else {
            char o[4]; int n = 0;
            if (c < 0x80) o[n++] = (char)c;
            else if (c < 0x800) { o[n++] = (char)(0xC0 | (c >> 6)); o[n++] = (char)(0x80 | (c & 63)); }
            else if (c < 0x10000) { o[n++] = (char)(0xE0 | (c >> 12)); o[n++] = (char)(0x80 | ((c >> 6) & 63)); o[n++] = (char)(0x80 | (c & 63)); }
            else { o[n++] = (char)(0xF0 | (c >> 18)); o[n++] = (char)(0x80 | ((c >> 12) & 63)); o[n++] = (char)(0x80 | ((c >> 6) & 63)); o[n++] = (char)(0x80 | (c & 63)); }
            ui_raw(u, o, (size_t)n);
        }
    }
    ui_raw(u, "\"", 1);
}
static const char UI_B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static unsigned char *ui_unb64(const char *s, size_t *len)
{
    unsigned char *out = (unsigned char *)malloc(strlen(s) * 3 / 4 + 4);
    size_t n = 0; unsigned acc = 0; int bits = 0;
    for (; *s; s++) {
        const char *p = strchr(UI_B64, *s);
        if (!p) continue;
        acc = (acc << 6) | (unsigned)(p - UI_B64); bits += 6;
        if (bits >= 8) { bits -= 8; out[n++] = (unsigned char)(acc >> bits); }
    }
    *len = n;
    return out;
}

static const struct { int id; const char *name; } UI_ACTIONS[] = {
    { UQ_REWIND, "Rewind time" }, { UQ_FAST, "Yam time (fast forward)" }, { UQ_SWEEP, "Sweep up" }, { UQ_YOYO, "Yo-yo" },
    { UQ_CAN, "Energy drink" }, { UQ_MIRROR, "Check the mirror" }, { UQ_BOX, "Box time" }, { UQ_TEA, "Tea time" },
    { UQ_DIRT, "Disappear and come back" }, { UQ_LAPTOP, "Push code on a laptop" }, { UQ_SHOTGUN, "Free lunch (shotgun)" },
    { UQ_SANDWICH, "Make a sandwich" }, { UQ_REBOOT, "Reboot the laptop" }, { UQ_VISOR, "Visor test" }, { UQ_CAT, "Cat tree" },
    { UQ_CASTLE, "Build a castle (needs a friend)" }, { UQ_TRAIN, "Ride the train" }, { UQ_RAM, "RAM upgrade" } };

static void ui_state(UiStr *u)
{
    ui_add(u, "{\"size\":%d,\"gun\":%d,\"gunSound\":%d,\"weapon\":%d,\"winmove\":%d,\"discord\":%d,\"launch\":%d,",
           g_size == SIZE_TINY ? 0 : g_size == SIZE_MEDIUM ? 1 : 2, g_gun, g_gun_sound, g_weapon, g_winmove,
#ifdef CW_DISCORD
           g_discord_on,
#else
           -1,
#endif
           ini_get(L"General", L"studio_open", 1));
#ifdef CW_CURSOR_GRAB
    ui_add(u, "\"cgrab\":%d,", g_cgrab);
#endif
#ifdef CW_ROPE
    ui_add(u, "\"ropeLen\":%d,\"ropeLens\":[", g_rope_k);
    for (int i = 0; i < ROPE_LENS; i++) { if (i) ui_raw(u, ",", 1); ui_wstr(u, ROPE_LEN_NAME[i]); }
    ui_add(u, "],");
#endif
    ui_add(u, "\"weapons\":[");
    for (int i = 0; i < GUN_COUNT; i++) { if (i) ui_raw(u, ",", 1); ui_wstr(u, WEAPONS[i].name); }
    ui_add(u, "],\"physics\":[");
    for (int g = 0; g < 5; g++) {
        ui_add(u, "%s{\"name\":", g ? "," : ""); ui_wstr(u, SET_NAME[g]); ui_add(u, ",\"sel\":%d,\"opts\":[", g_set_sel[g]);
        for (int o = 0; o < 5 && SET_OPT[g][o]; o++) { if (o) ui_raw(u, ",", 1); ui_wstr(u, SET_OPT[g][o]); }
        ui_add(u, "]}");
    }
    ui_add(u, "],\"actions\":[");
    for (int i = 0; i < (int)(sizeof UI_ACTIONS / sizeof UI_ACTIONS[0]); i++) ui_add(u, "%s{\"id\":%d,\"name\":\"%s\"}", i ? "," : "", UI_ACTIONS[i].id, UI_ACTIONS[i].name);
    ui_add(u, "],\"cats\":[");
    for (int i = 0; i < CW_CATS; i++) ui_add(u, "%s\"%s\"", i ? "," : "", CW_CAT_KEY[i]);
    ui_add(u, "],\"ids\":{\"tiny\":%d,\"medium\":%d,\"big\":%d,\"bring\":%d,\"bye\":%d,\"byeAll\":%d,\"def\":%d,\"say\":%d,\"wave\":%d,\"sit\":%d,\"follow\":%d,\"trick\":%d,",
           IDM_TINY, IDM_MEDIUM, IDM_BIG, IDM_BRING, IDM_BYE_ONE, IDM_BYE_ALL, IDM_MAKE_DEFAULT, IDM_SAY, IDM_WAVE, IDM_SIT, IDM_FOLLOW, IDM_TRICK);
    ui_add(u, "\"gun\":%d,\"gunSound\":%d,\"weapon\":%d,\"clean\":%d,\"revive\":%d,\"winmove\":%d,\"set\":%d,\"discord\":%d",
           IDM_GUN, IDM_GUNSND, IDM_WEAPON, IDM_CLEAN, IDM_REVIVE_ALL, IDM_WINMOVE, IDM_SET, IDM_DISCORD);
#ifdef CW_CURSOR_GRAB
    ui_add(u, ",\"cgrab\":%d", IDM_CGRAB);
#endif
#ifdef CW_ROPE
    ui_add(u, ",\"rope\":%d,\"ropeLen\":%d,\"ropeClear\":%d", IDM_ROPE, IDM_ROPE_LEN, IDM_ROPE_CLEAR);
#endif
    ui_add(u, "},\"friends\":[");
    int first = 1, def = default_who();
    for (int i = 0; i < WHO_COUNT; i++) {
        if (!who_exists(i)) continue;
        ui_add(u, "%s{\"who\":%d,\"out\":%d,\"def\":%d,\"slot\":%d,\"rope\":%d,\"name\":", first ? "" : ",", i,
               g_pets[i].alive && g_pets[i].st != ST_BYE, i == def, i >= WHO_CUSTOM0 ? i - WHO_CUSTOM0 : -1,
#ifdef CW_ROPE
               g_pets[i].alive && g_pets[i].rope != 0
#else
               0
#endif
               );
        ui_wstr(u, CHARS[i].name); ui_add(u, "}");
        first = 0;
    }
    ui_add(u, "],\"slots\":[");
    for (int i = 0; i < CW_CUSTOM; i++) ui_add(u, "%s%d", i ? "," : "", g_cust[i].used);
    ui_add(u, "]}");
}

static char *cw_ui_call(const char *req)
{
    UiStr u = { NULL, 0, 0 };
    const char *body = strchr(req, '\n');
    body = body ? body + 1 : "";
    int a = 0, b = -1;
    if (!strncmp(req, "html", 4)) { ui_raw(&u, (const char *)UI_HTML, sizeof UI_HTML); return u.s; }
    if (sscanf(req, "cmd %d %d", &a, &b) >= 1) {
        Pet *p = b >= 0 && b < WHO_COUNT && g_pets[b].alive ? &g_pets[b] : NULL;
        if (a >= IDM_BRING && a < IDM_BRING + WHO_COUNT) handle_cmd(NULL, a);
        else if (b < 0 || p) handle_cmd(p, a);
    } else if (!strncmp(req, "bringall", 8)) g_bring = 1;
    else if (!strncmp(req, "launch", 6)) ini_put(L"General", L"studio_open", !ini_get(L"General", L"studio_open", 1));
    else if (sscanf(req, "save %d", &a) == 1 && a >= 0 && a < CW_CUSTOM) {
        size_t n; unsigned char *d = ui_unb64(body, &n);
        const char *err = cw_custom_set(a, d, n);
        free(d);
        if (err) { ui_add(&u, "{\"error\":\"%s\"}", err); return u.s; }
    } else if (sscanf(req, "delete %d", &a) == 1 && a >= 0 && a < CW_CUSTOM) cw_custom_set(a, NULL, 0);
    else if (sscanf(req, "get %d", &a) == 1 && a >= 0 && a < CW_CUSTOM && g_cust[a].used) {
        ui_add(&u, "{\"data\":\"");
        const unsigned char *d = g_cust[a].raw; size_t n = g_cust[a].raw_len;
        for (size_t i = 0; i < n; i += 3) {
            unsigned v = d[i] << 16 | (i + 1 < n ? d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
            char o[4] = { UI_B64[v >> 18], UI_B64[v >> 12 & 63], i + 1 < n ? UI_B64[v >> 6 & 63] : '=', i + 2 < n ? UI_B64[v & 63] : '=' };
            ui_raw(&u, o, 4);
        }
        ui_add(&u, "\"}");
        return u.s;
    }
    ui_state(&u);
    return u.s;
}
