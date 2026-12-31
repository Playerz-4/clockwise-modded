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
static time_t now_s(void) { return time(NULL); }
static struct { int st; char tag[32]; time_t begun, at, tried, opened; char *news; volatile long long got, size; } g_up;       /* news: what is new in tag, one thing on each line; got: bytes of the download so far, counted by plat_update */
static const char *up_version(void);
static int up_num(const char **s) { int v = 0; while (**s && (**s < '0' || **s > '9')) (*s)++; while (**s >= '0' && **s <= '9') v = v * 10 + *(*s)++ - '0'; return v; }
static int up_newer(const char *a, const char *b)
{
    int a_test = strstr(a, "test") != NULL, b_test = strstr(b, "test") != NULL;
    for (int i = 0; i < 4; i++) { int x = up_num(&a), y = up_num(&b); if (x != y) return x > y; }
    return !a_test && b_test;               /* 3.0 is newer than 3.0-test */
}
#ifdef CW_AI
static int up_pct(void)                             /* of the download, -1 while its size is not known */
{
    long long got = g_up.got, size = g_up.size;
    return size <= 0 ? -1 : got <= 0 ? 0 : got >= size ? 100 : (int)(got * 100 / size);
}
#endif
static void up_state(UiStr *u)
{
#if defined CW_AI && !defined CW_NO_UPDATES
#ifdef __ANDROID__
    if (g_up.st == UP_LOADING && g_up.size > 0 && g_up.got >= g_up.size && now_s() - g_up.begun > 90) g_up.st = UP_NEW;       /* Android never said what became of its question: the button comes back */
    if (g_up.st == UP_LOADING && g_up.got < g_up.size) g_up.begun = now_s();
#endif
    int st = g_up.st == UP_CHECKING && g_up.tag[0] && up_version()[0] && up_newer(g_up.tag, up_version()) ? UP_NEW : g_up.st;       /* looking again: the button stays where it is */
    ui_add(u, "\"up\":{\"version\":\"%s\",\"latest\":\"%s\",\"st\":%d,\"ago\":%d,\"notify\":%d,\"pct\":%d,\"news\":[", up_version(), g_up.tag, st,
           g_up.at ? (int)(time(NULL) - g_up.at) : -1, ini_get(L"General", L"update_notify", 1), up_pct());
    for (const char *l = g_up.news; l && *l; ) {
        char one[600]; size_t n = strcspn(l, "\n"); snprintf(one, sizeof one, "%.*s", (int)(n < sizeof one ? n : sizeof one - 1), l);
        if (l != g_up.news) ui_raw(u, ",", 1);
        ui_u8str(u, one); l += n + (l[n] == '\n');
    }
    ui_raw(u, "]},", 3);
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
static long long up_size(const char *text)         /* how big this program's download is, as GitHub says */
{
    JsV all = js_get(js_root(text), "assets"), a; char name[128];
    for (int i = 0; i < 40 && (a = js_at(all, i)); i++)
        if (js_str(js_get(a, "name"), name, sizeof name) && !strcmp(name, CW_ASSET)) { double d = js_str(js_get(a, "size"), name, sizeof name) ? atof(name) : 0; return d > 0 && d < 4e9 ? (long long)d : 0; }
    return 0;
}
static void up_check(int gap)                      /* at most once every gap seconds */
{
    time_t now = time(NULL);
    if (g_up.st == UP_CHECKING ? now - g_up.tried < 60 : now - g_up.tried < gap || g_up.st == UP_LOADING || g_up.st == UP_READY) return;
    g_up.tried = now; g_up.st = UP_CHECKING;
    plat_http(HT_UPDATE, "https://api.github.com/repos/gigachadtrey/clockwise-modded/releases/latest", NULL, NULL);
}
/* the list under "New in this version" in the release's text; the downloads and the rest stay on GitHub */
static void up_news(const char *text)
{
    enum { CAP = 24000, LINE = 500, MOST = 40 };
    char *b = (char *)malloc(CAP), *o = (char *)malloc(CAP); int n = 0, in = 0, k = 0;
    if (!b || !o) { free(b); free(o); return; }
    js_str(js_get(js_root(text), "body"), b, CAP);
    for (char *l = b; *l && k < MOST; ) {
        size_t len = strcspn(l, "\n"); char *next = l + len + (l[len] == '\n'); l[len] = 0;
        char *t = l + strspn(l, " \t");
        if (!strncmp(t, "**", 2) || t[0] == '#') { if (in) break; in = strstr(t, "New in") != NULL; }
        else if (in && (t[0] == '-' || t[0] == '*') && t[1] == ' ') {
            int from = n;
            for (t += 2; *t && n - from < LINE - 4; t++) if (*t != '`' && *t != '*') o[n++] = *t;       /* plain text */
            if (*t) { while (n > from && ((unsigned char)o[n - 1] & 0xC0) == 0x80) n--; if (n > from && (unsigned char)o[n - 1] >= 0xC0) n--; memcpy(o + n, "...", 3); n += 3; }
            if (n > from) { o[n++] = '\n'; k++; }
        }
        l = next;
    }
    o[n] = 0; free(b); free(g_up.news); g_up.news = o;
}
static void up_answer(int status, const char *text)
{
    if (g_up.st != UP_CHECKING) return;              /* the download has begun meanwhile */
    char tag[32]; JsV t = js_get(js_root(text), "tag_name");
    js_str(t, tag, sizeof tag);
    int ok = status == 200 && tag[0];
    for (char *c = tag; *c; c++) if (!((*c >= '0' && *c <= '9') || (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || *c == '.' || *c == '-')) ok = 0;
    if (!ok) { g_up.st = g_up.tag[0] && up_version()[0] && up_newer(g_up.tag, up_version()) ? UP_NEW : UP_ERROR; return; }
    strcpy(g_up.tag, tag); g_up.at = time(NULL); up_news(text); g_up.size = up_size(text);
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
        g_up.got = 0;
        if (plat_update(url)) { g_up.st = UP_LOADING; g_up.begun = now_s(); }
        else up_open(CW_ASSET[0] ? url : UP_REPO "/latest");
    } else if (!strncmp(req, "uprestart", 9) && g_up.st == UP_READY) { g_up.st = UP_LOADING; g_up.begun = now_s(); plat_update(NULL); }       /* once: the installer would open again for every click */
    return NULL;
}
#endif
