/* What the pets remember, each of them for themselves: <name>chat.txt is everything the user and they said to each other (the last MEM_CHATS
 * lines are sent along), <name>memory.txt is their own notebook, which they write in with the "memory" action and always see all of.
 * Plain text next to settings.ini, so the user can read and change it. Included by ai.h. */
#pragma once
#ifndef _WIN32
#include <sys/stat.h>
#endif
#define MEM_CHATS 200
#define MEM_CHAT_BYTES 40000                             /* and never more than this of them */
#define MEM_MAX 8000                                     /* a notebook: all of it goes along every time */
static int mem_path(int who, const char *what, char *path, int cap)       /* what: "memory", "chat" */
{
    who = who_orig(who);                                 /* (a copy remembers what he does) */
    if (!CHARS[who].name || !plat_custom_file(0, path, cap)) return 0;       /* (an empty custom slot has no name) */
    char *cut = strrchr(path, '/'), *back = strrchr(path, '\\'); if (back > cut) cut = back;
    if (!cut || cut - path > cap - 60) return 0;
    char n[32]; int k = 0;
    for (const wchar_t *w = CHARS[who].name; w && *w && k < 24; w++) { int c = *w >= 'A' && *w <= 'Z' ? *w + 32 : *w; if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) n[k++] = (char)c; }
    n[k] = 0;
    if (who >= WHO_CUSTOM0) snprintf(cut + 1, (size_t)(cap - (cut + 1 - path)), "%scustom%d%s.txt", n, who - WHO_CUSTOM0 + 1, what);      /* (two of them can have the same name) */
    else snprintf(cut + 1, (size_t)(cap - (cut + 1 - path)), "%s%s.txt", n, what);
    return 1;
}
#ifdef CW_MEM_STORE
/* no files here (a web page): the front end keeps the texts under these names, and only the end of a long conversation */
static void wc2u8(const wchar_t *s, char *o, int cap);
static char *plat_mem_load(const char *name);                             /* free it; NULL: nothing there */
static int plat_mem_save(const char *name, const char *s, int add);
static int mem_name(int who, const char *what, char *n, int cap) { char nm[80]; who = who_orig(who); if (!CHARS[who].name) return 0; if (who >= WHO_CUSTOM0) snprintf(nm, sizeof nm, "custom%d", who - WHO_CUSTOM0 + 1); else wc2u8(CHARS[who].name, nm, sizeof nm); snprintf(n, (size_t)cap, "%s-%s", nm, what); return 1; }
static char *mem_read(int who, const char *what, long most)
{
    char n[100], *s = mem_name(who, what, n, sizeof n) ? plat_mem_load(n) : NULL;
    if (!s) return (char *)calloc(1, 1);
    size_t l = strlen(s);
    if ((long)l > most) { memmove(s, s + l - (size_t)most, (size_t)most + 1); char *e = strchr(s, '\n'); if (e) memmove(s, e + 1, strlen(e + 1) + 1); }       /* not half a line */
    return s;
}
static int mem_write(int who, const char *what, const char *mode, const char *s) { char n[100]; return mem_name(who, what, n, sizeof n) && plat_mem_save(n, s, mode[0] == 'a'); }
#else
static char *mem_read(int who, const char *what, long most)               /* the end of the file, at most that many bytes; free it */
{
    char path[600]; FILE *f = mem_path(who, what, path, sizeof path) ? plat_fopen(path, "rb") : NULL;
    char *s = (char *)calloc(1, (size_t)most + 1); if (!s) { if (f) fclose(f); return NULL; }
    if (!f) return s;
    fseek(f, 0, SEEK_END); long n = ftell(f), from = n > most ? n - most : 0;
    fseek(f, from, SEEK_SET); size_t got = fread(s, 1, (size_t)(n - from), f); s[got] = 0; fclose(f);
    size_t o = 0; for (size_t i = 0; i < got; i++) if (s[i] && s[i] != '\r') s[o++] = s[i];
    s[o] = 0;
    if (from) { char *e = strchr(s, '\n'); if (e) memmove(s, e + 1, strlen(e + 1) + 1); }       /* not half a line */
    return s;
}
static int mem_write(int who, const char *what, const char *mode, const char *s)
{
    char path[600]; if (!mem_path(who, what, path, sizeof path)) return 0;
    FILE *f = plat_fopen(path, mode); if (!f) return 0;
#ifndef _WIN32
    fchmod(fileno(f), 0600);                             /* nobody else's business */
#endif
    size_t n = strlen(s); int ok = fwrite(s, 1, n, f) == n;
    return !fclose(f) && ok;
}
#endif
static void mem_said(int who, int me, const char *t)     /* one line of the conversation */
{
    char l[1100], d[20]; time_t now = time(NULL); struct tm *tm = localtime(&now);
    if (!tm || !strftime(d, sizeof d, "%Y-%m-%d %H:%M", tm)) d[0] = 0;
    snprintf(l, sizeof l, "[%s] %s: %.1000s", d, me ? "User" : "You", t); hide_private(l, NULL, NULL);
    for (char *c = l; *c; c++) if (*c == '\n' || *c == '\r') *c = ' ';
    strcat(l, "\n"); mem_write(who, "chat", "ab", l);
}
static void mem_chat(UiStr *u, int who, int skip)        /* the last MEM_CHATS lines, without the newest if skip */
{
    char *s = mem_read(who, "chat", MEM_CHAT_BYTES); if (!s) return;
    size_t n = strlen(s); if (n && s[n - 1] == '\n') s[--n] = 0;
    if (skip) { char *e = strrchr(s, '\n'); if (e) *e = 0; else s[0] = 0; n = strlen(s); }
    size_t at = n; for (int k = 0; at; at--) if (s[at - 1] == '\n' && ++k == MEM_CHATS) break;
    if (n > at) { ui_add(u, "<earlier> (what you two said before, oldest first)\n"); ui_raw(u, s + at, n - at); ui_add(u, "\n</earlier>\n"); }
    free(s);
}
static void mem_notes(UiStr *u, int who)
{
    char *s = mem_read(who, "memory", 64000); if (!s) return;
    ui_add(u, "<memory> (your notebook)\n"); ui_raw(u, s, strlen(s)); ui_add(u, "%s</memory>\n", s[0] && s[strlen(s) - 1] != '\n' ? "\n" : "");
    if (strlen(s) > MEM_MAX * 3 / 4) ui_add(u, "Your notebook is nearly full. Write it again, shorter, without losing what matters: {\"do\":\"memory\",\"text\":\"all of it\"}\n");
    free(s);
}
static const char *mem_edit(int who, JsV a)              /* the action; NULL = done, else what is wrong */
{
    static char v[MEM_MAX + 8], w[MEM_MAX + 8]; const char *err = NULL;
    char *s = mem_read(who, "memory", 64000); if (!s) return "no memory";
    UiStr o = { NULL, 0, 0 }; ui_raw(&o, "", 0);
    if (js_get(a, "text")) { if (!js_str(js_get(a, "text"), v, sizeof v)) err = "empty"; else { ui_raw(&o, v, strlen(v)); if (v[strlen(v) - 1] != '\n') ui_raw(&o, "\n", 1); } }
    else if (js_str(js_get(a, "add"), v, sizeof v)) {
        if (strstr(s, v)) err = "that is in there already";
        ui_raw(&o, s, strlen(s)); if (s[0] && s[strlen(s) - 1] != '\n') ui_raw(&o, "\n", 1);
        ui_raw(&o, v, strlen(v)); ui_raw(&o, "\n", 1);
    } else if (js_str(js_get(a, "replace"), v, sizeof v)) {
        char *at = strstr(s, v); js_str(js_get(a, "with"), w, sizeof w);
        if (!at) err = "that is not in there";
        else {
            char *e = at + strlen(v); if (!w[0] && (at == s || at[-1] == '\n') && *e == '\n') e++;       /* a whole line goes with its end */
            ui_raw(&o, s, (size_t)(at - s)); ui_raw(&o, w, strlen(w)); ui_raw(&o, e, strlen(e));
        }
    } else err = "nothing to write";
    if (!err && o.s && hide_private(o.s, s, g_ai.task)) err = "no emails or phone numbers unless the user asks";
    if (!err && o.n > MEM_MAX && o.n > strlen(s)) err = "the notebook is full";
    if (!err && !mem_write(who, "memory", "wb", o.s)) err = "could not write the file";
    free(s); free(o.s);
    return err;
}
#ifdef CW_MEM_STORE
static void mem_forget(void) { for (int i = 0; i < WHO_COUNT; i++) { mem_write(i, "memory", "wb", ""); mem_write(i, "chat", "wb", ""); } }
static void mem_folder(void) {}
#else
static void mem_forget(void) { for (int i = 0; i < WHO_COUNT; i++) { char p[600]; for (int k = 0; k < 2; k++) if (mem_path(i, k ? "chat" : "memory", p, sizeof p)) { FILE *f = plat_fopen(p, "rb"); if (f) { fclose(f); mem_write(i, k ? "chat" : "memory", "wb", ""); } } } }
static void mem_folder(void)
{
    char p[600]; if (!mem_path(0, "memory", p, sizeof p)) return;
    char *cut = strrchr(p, '/'), *back = strrchr(p, '\\'); if (back > cut) cut = back;
    if (cut) *cut = 0;
#ifdef __APPLE__
    UiStr u = { NULL, 0, 0 }; ui_add(&u, "file://");
    for (const unsigned char *c = (const unsigned char *)p; *c; c++) if ((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || strchr("/-_.", *c)) ui_raw(&u, (const char *)c, 1); else ui_add(&u, "%%%02X", *c);
    plat_open_url(u.s); free(u.s);
#else
    plat_open_url(p);
#endif
}
#endif
