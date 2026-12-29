/* Updates: asks GitHub for the newest release at start, every hour, and when the app's window gets the focus.
 * Included by ai.h (which has the web requests). Front ends with CW_AI provide:
 *   plat_notify(title, text)     a system notification
 *   plat_open_url(url)           in the browser
 *   plat_update(url)             1 = will replace this program itself and set g_up.st to UP_READY or UP_FAILED later */
#pragma once
#ifndef CW_VERSION
#define CW_VERSION ""            /* release builds: -DCW_VERSION="1.9", from the tag */
#endif
#define UP_REPO "https://github.com/gigachadtrey/clockwise-modded/releases"
#ifndef CW_ASSET
#define CW_ASSET ""
#endif
enum { UP_IDLE, UP_CHECKING, UP_CURRENT, UP_NEW, UP_ERROR, UP_LOADING, UP_READY, UP_FAILED };
static struct { int st; char tag[32]; time_t at, tried, opened; } g_up;
static const char *up_version(void);
static int up_num(const char **s) { int v = 0; while (**s && (**s < '0' || **s > '9')) (*s)++; while (**s >= '0' && **s <= '9') v = v * 10 + *(*s)++ - '0'; return v; }
static int up_newer(const char *a, const char *b)
{
    int a_test = strstr(a, "test") != NULL, b_test = strstr(b, "test") != NULL;
    for (int i = 0; i < 4; i++) { int x = up_num(&a), y = up_num(&b); if (x != y) return x > y; }
    return !a_test && b_test;               /* 3.0 is newer than 3.0-test */
}
static void up_state(UiStr *u)
{
#if defined CW_AI && !defined CW_NO_UPDATES
    ui_add(u, "\"up\":{\"version\":\"%s\",\"latest\":\"%s\",\"st\":%d,\"ago\":%d,\"notify\":%d},", up_version(), g_up.tag, g_up.st,
           g_up.at ? (int)(time(NULL) - g_up.at) : -1, ini_get(L"General", L"update_notify", 1));
#else
    (void)u;
#endif
}
#ifndef CW_AI
static const char *up_request(const char *req) { (void)req; return "not here"; }
#else
static void plat_notify(const char *title, const char *text);
static void plat_open_url(const char *url);
static int plat_update(const char *url);
#ifndef CW_VERSION_FN
static const char *up_version(void) { return CW_VERSION; }
#endif
static void up_check(int gap)                      /* at most once every gap seconds */
{
    time_t now = time(NULL);
    if (g_up.st == UP_CHECKING ? now - g_up.tried < 60 : now - g_up.tried < gap || g_up.st == UP_LOADING || g_up.st == UP_READY) return;
    g_up.tried = now; g_up.st = UP_CHECKING;
    plat_http(HT_UPDATE, "https://api.github.com/repos/gigachadtrey/clockwise-modded/releases/latest", NULL, NULL);
}
static void up_answer(int status, const char *text)
{
    char tag[32]; JsV t = js_get(js_root(text), "tag_name");
    js_str(t, tag, sizeof tag);
    int ok = status == 200 && tag[0];
    for (char *c = tag; *c; c++) if (!((*c >= '0' && *c <= '9') || (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || *c == '.' || *c == '-')) ok = 0;
    if (!ok) { g_up.st = g_up.tag[0] && up_version()[0] && up_newer(g_up.tag, up_version()) ? UP_NEW : UP_ERROR; return; }
    strcpy(g_up.tag, tag); g_up.at = time(NULL);
    if (!up_version()[0] || !up_newer(tag, up_version())) { g_up.st = UP_CURRENT; return; }
    g_up.st = UP_NEW;
    wchar_t seen[32], w[32]; int i = 0; for (; tag[i]; i++) w[i] = (wchar_t)tag[i];
    w[i] = 0;
    ini_gets(L"General", L"last_update_tag", seen, 32);
    if (!wcscmp(seen, w) || !ini_get(L"General", L"update_notify", 1)) return;      /* told once about each */
    ini_puts(L"General", L"last_update_tag", w);
    char m[120]; snprintf(m, sizeof m, "Clockwise %s is out. Open Clockwise and go to Updates to get it.", tag);
    plat_notify("Clockwise update", m);
    for (int k = 0; k < WHO_COUNT; k++) if (g_pets[k].alive && !g_pets[k].dead) { say(&g_pets[k], L"there's a new version of us!", 100); break; }
}
static void up_open(const char *url)               /* a double click opens one page, not two */
{
    time_t now = time(NULL);
    if (now - g_up.opened >= 0 && now - g_up.opened < 3) return;
    g_up.opened = now; plat_open_url(url);
}
static const char *up_request(const char *req)
{
#ifdef CW_NO_UPDATES                 /* a web page is always the newest */
    if (1) return "not here";
#endif
    if (!strncmp(req, "upcheck", 7)) up_check(5);
    else if (!strncmp(req, "upfocus", 7)) up_check(60);          /* GitHub allows 60 questions an hour */
    else if (!strncmp(req, "upnotify", 8)) ini_put(L"General", L"update_notify", !ini_get(L"General", L"update_notify", 1));
    else if (!strncmp(req, "uppage", 6)) up_open(UP_REPO "/latest");
    else if (!strncmp(req, "upget", 5) && g_up.tag[0] && g_up.st != UP_LOADING && g_up.st != UP_READY) {
        char url[256]; snprintf(url, sizeof url, UP_REPO "/download/%s/%s", g_up.tag, CW_ASSET);
        if (plat_update(url)) g_up.st = UP_LOADING;
        else up_open(CW_ASSET[0] ? url : UP_REPO "/latest");
    } else if (!strncmp(req, "uprestart", 9) && g_up.st == UP_READY) { g_up.st = UP_LOADING; plat_update(NULL); }       /* once: the installer would open again for every click */
    return NULL;
}
#endif
