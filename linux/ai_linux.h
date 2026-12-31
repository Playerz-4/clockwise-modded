/* Pet AI and updates on Linux: web requests through curl, what is on the screen through AT-SPI (the desktop's accessibility service,
 * loaded only when it is wanted), clicks and keys through XTest, and the boxes that ask. Included by main_linux.c.
 * On Wayland another program's windows are out of reach for an X11 program, so there the pets can talk but not see or do. */
#include <dlfcn.h>
#include <sys/mman.h>
#include <locale.h>

static void open_studio(void);
static int open_egui(const char *url);
static double now_s(void);

/* ------------------------------------------------------------------ programs that run beside us and answer on a pipe */
enum { JB_HTTP, JB_LOOK, JB_UPDATE, JB_NOTE };
#define JOBS 10
typedef struct { int fd, kind, tag; char mod[64]; char *buf; size_t n, cap; } Job;
static Job g_job[JOBS];
static char g_new_app[1100], g_relaunch[1100];
static Job *job_new(int kind, int tag, int fd)
{
    for (int i = 0; i < JOBS; i++) if (!g_job[i].buf) {
        Job *j = &g_job[i]; j->kind = kind; j->tag = tag; j->fd = fd; j->n = 0; j->cap = 8192; j->buf = (char *)malloc(j->cap);
        fcntl(fd, F_SETFL, O_NONBLOCK);
        return j;
    }
    return NULL;
}
/* runs a program; its output goes to the job. in: what it reads (never on the command line, which every user can see) */
static int job_run(int kind, int tag, char *const *av, const char *in)
{
    int p[2], m = -1;
    for (int i = 0; ; i++) { if (i == JOBS) return 0; if (!g_job[i].buf) break; }
    if (pipe2(p, O_CLOEXEC)) return 0;
    if (in) { m = memfd_create("clockwise", MFD_CLOEXEC); size_t n = strlen(in); if (m < 0 || write(m, in, n) != (ssize_t)n) { close(p[0]); close(p[1]); if (m >= 0) close(m); return 0; } lseek(m, 0, SEEK_SET); }
    pid_t c = fork();
    if (c == 0) {
        if (m >= 0) dup2(m, 0);
        dup2(p[1], 1);
        int nul = open("/dev/null", O_WRONLY); if (nul >= 0) dup2(nul, 2);
        unsetenv("LD_LIBRARY_PATH");
        execvp(av[0], av);
        _exit(127);
    }
    close(p[1]); if (m >= 0) close(m);
    if (c < 0) { close(p[0]); return 0; }
    return job_new(kind, tag, p[0]) != NULL;
}
static void curl_quote(UiStr *u, const char *s)
{
    ui_raw(u, "\"", 1);
    for (; *s; s++) { if (*s == '"' || *s == '\\') ui_raw(u, "\\", 1); if (*s == '\n') ui_raw(u, "\\n", 2); else ui_raw(u, s, 1); }
    ui_raw(u, "\"\n", 2);
}
static void plat_http(int tag, const char *url, const char *key, const char *body)
{
    UiStr c = { NULL, 0, 0 };
    ui_add(&c, "silent\nmax-time = 70\nconnect-timeout = 12\nuser-agent = \"Clockwise\"\nwrite-out = \"\\n%%{http_code}\"\nurl = "); curl_quote(&c, url);
    if ((tag & 15) == HT_WEB) ui_add(&c, "compressed\nmax-filesize = 3000000\nheader = \"Accept: " WEB_ACCEPT "\"\n");
    if (key && key[0]) { char h[340]; snprintf(h, sizeof h, "Authorization: Bearer %s", key); ui_add(&c, "header = "); curl_quote(&c, h); }
    int m = -1;
    if (body && strlen(body) > 60000) {                  /* a picture: some versions of curl do not take lines that long, so it gets a file of its own, in memory */
        m = memfd_create("clockwise", 0); size_t n = strlen(body), k = 0; ssize_t w;
        while (m >= 0 && k < n && (w = write(m, body + k, n - k)) > 0) k += (size_t)w;
        if (m >= 0) ui_add(&c, "header = \"Content-Type: application/json\"\ndata-binary = \"@/proc/self/fd/%d\"\n", m);
    } else if (body) { ui_add(&c, "header = \"Content-Type: application/json\"\ndata-binary = "); curl_quote(&c, body); }
    char *av[] = { (char *)"curl", (char *)"-q", (char *)"-K", (char *)"-", NULL };
    int ran = job_run(JB_HTTP, tag, av, c.s);
    if (m >= 0) close(m);
    if (!ran) cw_http_done(tag, 0, "");
    free(c.s);
}
static void run_quiet(char *const *av)
{
    if (fork() == 0) { int nul = open("/dev/null", O_RDWR); if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); } unsetenv("LD_LIBRARY_PATH"); execvp(av[0], av); _exit(1); }
}
static void plat_open_url(const char *url) { char *av[] = { (char *)"xdg-open", (char *)url, NULL }; run_quiet(av); }
static void plat_notify(const char *title, const char *text) { char *av[] = { (char *)"notify-send", (char *)"-a", (char *)"Clockwise", (char *)title, (char *)text, NULL }; run_quiet(av); }

#ifdef CW_MODS
/* with a button, where notify-send knows how (libnotify 0.8); it waits for the answer, for two minutes. Otherwise without */
static void plat_mod_notice(const char *title, const char *text, const char *id)
{
    int n = 0; for (int i = 0; i < JOBS; i++) n += g_job[i].buf && g_job[i].kind == JB_NOTE;
    if (n >= 4) { plat_notify(title, text); return; }                /* the other places are for requests */
    char *av[] = { (char *)"sh", (char *)"-c", (char *)"timeout 120 notify-send -a Clockwise -A default='See more' -A more='See more' -- \"$1\" \"$2\" | sed s/default/more/; [ -n \"$(notify-send --help 2>/dev/null | grep -e --action)\" ] || notify-send -a Clockwise -- \"$1\" \"$2\"", (char *)"sh", (char *)title, (char *)text, NULL };
    int was[JOBS]; for (int i = 0; i < JOBS; i++) was[i] = g_job[i].buf != NULL;
    if (job_run(JB_NOTE, 0, av, NULL)) for (int i = 0; i < JOBS; i++) if (!was[i] && g_job[i].buf) snprintf(g_job[i].mod, sizeof g_job[i].mod, "%s", id);
}
static void plat_mod_page(void) { g_ui_front++; open_studio(); }
#endif

/* the AppImage replaces itself; anything else opens the download */
static int plat_update(const char *url)
{
    const char *me = getenv("APPIMAGE");
    if (!url) { if (g_new_app[0]) { snprintf(g_relaunch, sizeof g_relaunch, "%s", g_new_app); g_quit = 1; } return 1; }
    if (!me || !*me || strlen(me) > 1000 || access(me, W_OK)) return 0;
    char dir[1100], out[1110]; snprintf(dir, sizeof dir, "%s", me); char *sl = strrchr(dir, '/'); if (!sl) return 0;
    *sl = 0; if (access(dir[0] ? dir : "/", W_OK)) return 0;
    snprintf(g_new_app, sizeof g_new_app, "%s", me); snprintf(out, sizeof out, "%s.new", me);
    unlink(out);                                         /* what a broken-off download left would count as progress */
    char *av[] = { (char *)"curl", (char *)"-q", (char *)"-sfL", (char *)"--proto", (char *)"=https", (char *)"--max-time", (char *)"900", (char *)"-w", (char *)"%{http_code}", (char *)"-o", out, (char *)url, NULL };
    return job_run(JB_UPDATE, 0, av, NULL);
}
static void update_landed(int ok)
{
    char f[1110]; snprintf(f, sizeof f, "%s.new", g_new_app);
    unsigned char h[4] = { 0 }; struct stat st;
    FILE *fp = fopen(f, "rb");
    ok = ok && fp && fread(h, 1, 4, fp) == 4 && !memcmp(h, "\177ELF", 4) && !fstat(fileno(fp), &st) && st.st_size > 1000000;
    if (fp) fclose(fp);
    ok = ok && !chmod(f, 0755) && !rename(f, g_new_app);
    if (!ok) { unlink(f); g_new_app[0] = 0; }
    g_up.st = ok ? UP_READY : UP_FAILED;
}
static void jobs_poll(void)
{
    for (int i = 0; i < JOBS; i++) {
        Job *j = &g_job[i];
        if (!j->buf) continue;
        if (j->kind == JB_UPDATE) { char f[1110]; struct stat st; snprintf(f, sizeof f, "%s.new", g_new_app); if (!stat(f, &st)) g_up.got = st.st_size; }
        ssize_t k;
        while (j->n < 4000000) {
            if (j->n + 4097 > j->cap) { j->cap *= 2; j->buf = (char *)realloc(j->buf, j->cap); }
            k = read(j->fd, j->buf + j->n, 4096);
            if (k <= 0) break;
            j->n += (size_t)k;
        }
        if (j->n < 4000000 && k < 0 && (errno == EAGAIN || errno == EINTR)) continue;
        close(j->fd); j->buf[j->n] = 0;
        Job d = *j; j->buf = NULL;                       /* (the answer may start the next request) */
        if (d.kind == JB_HTTP) {
            char *nl = strrchr(d.buf, '\n'); int st = nl ? atoi(nl + 1) : 0;
            if (nl) *nl = 0;
            if (!nl && (d.tag & 15) == HT_CHAT && !d.n) ai_fail("curl is needed to reach the API. Install it with your package manager.");
            else cw_http_done(d.tag, st, d.buf);
        } else if (d.kind == JB_LOOK) {
            extern char *g_look_w; UiStr u = { NULL, 0, 0 };
            ui_raw(&u, g_look_w ? g_look_w : "", g_look_w ? strlen(g_look_w) : 0); ui_raw(&u, d.buf, d.n);
            ai_seen(u.s); free(u.s);
        } else if (d.kind == JB_NOTE) {
#ifdef CW_MODS
            if (strstr(d.buf, "more")) mods_see(d.mod);
#endif
        } else update_landed(!strcmp(d.buf, "200"));
        free(d.buf);
    }
}

/* ------------------------------------------------------------------ seeing */
char *g_look_w;
static Window g_target;                                 /* the window they are looking at: what the clicks are for */
static long win_card(Window w, const char *name, Atom type) { int n; long *v = read_cards(w, XInternAtom(dpy, name, False), type, 1, &n); long r = v && n ? v[0] : 0; if (v) XFree(v); return r; }
static void win_title(Window w, char *o, int cap)
{
    Atom act; int fmt; unsigned long n, left; unsigned char *pr = NULL; o[0] = 0;
    if (XGetWindowProperty(dpy, w, a_wm_name_net, 0, 256, False, XInternAtom(dpy, "UTF8_STRING", False), &act, &fmt, &n, &left, &pr) == Success && pr && n) snprintf(o, (size_t)cap, "%s", (char *)pr);
    else { char *nm = NULL; if (XFetchName(dpy, w, &nm) && nm) { int k = 0; for (char *c = nm; *c && k < cap - 1; c++) if (*c > 0) o[k++] = *c; o[k] = 0; XFree(nm); } }
    if (pr) XFree(pr);
    for (char *c = o; *c; c++) if (*c == '\t' || *c == '\n' || *c == '\r') *c = ' ';
}
static int xtest(void);
static int plat_ai_caps(void)
{
    static void *a; static int tried;
    if (g_wayland) return 0;
    if (!tried) { tried = 1; a = dlopen("libatspi.so.0", RTLD_LAZY); if (a) dlclose(a); }
    return AIC_NAMES | AIC_ACT | AIC_SEE | (xtest() ? AIC_HOLD : 0) | (a ? AIC_CONTENT : 0);
}
static void activate(Window w)
{
    XEvent e; memset(&e, 0, sizeof e);
    e.xclient.type = ClientMessage; e.xclient.window = w; e.xclient.format = 32; e.xclient.message_type = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", False);
    e.xclient.data.l[0] = 2; e.xclient.data.l[1] = CurrentTime;
    XSendEvent(dpy, root_win, False, SubstructureRedirectMask | SubstructureNotifyMask, &e);
    XSync(dpy, False);
}
static Window g_wins[AI_WINS]; static int g_nwins;       /* the W and M lines */
static void plat_ai_front(int i, const char *name) { (void)name; if (i >= 0 && i < g_nwins) { XMapWindow(dpy, g_wins[i]); activate(g_target = g_wins[i]); } }
/* the pictures folder, whatever it is called in the user's language */
static int plat_ai_save(const unsigned char *png, size_t n, const char *name, char *where, size_t cap)
{
    const char *home = getenv("HOME"), *cfg = getenv("XDG_CONFIG_HOME"); char f[600], l[600], d[700] = "", p[900]; if (!home) return 0;
    if (cfg && *cfg) snprintf(f, sizeof f, "%s/user-dirs.dirs", cfg); else snprintf(f, sizeof f, "%s/.config/user-dirs.dirs", home);
    FILE *in = fopen(f, "r");
    while (in && fgets(l, sizeof l, in)) if (!strncmp(l, "XDG_PICTURES_DIR=\"", 18)) {
        char *v = l + 18, *e = strchr(v, '"'); if (e) *e = 0;
        if (!strncmp(v, "$HOME", 5)) snprintf(d, sizeof d, "%s%s", home, v + 5); else if (*v == '/') snprintf(d, sizeof d, "%s", v);
    }
    if (in) fclose(in);
    if (!d[0]) snprintf(d, sizeof d, "%s/Pictures", home);
    mkdir(d, 0755); snprintf(p, sizeof p, "%s/Clockwise", d); mkdir(p, 0755); snprintf(where, cap, "%s", p);
    size_t k = strlen(p); snprintf(p + k, sizeof p - k, "/%s", name);
    return png_put(p, png, n);
}
static void plat_ai_shot(void)
{
    Pet *p = ai_pet(); XWindowAttributes ra; uint32_t *px = NULL;
    int x = p ? p->mon_l : 0, y = p ? p->mon_t : 0, w = p ? p->mon_r - x : 0, h = p ? p->mon_b - y : 0;
    XGetWindowAttributes(dpy, root_win, &ra);
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > ra.width) w = ra.width - x;
    if (y + h > ra.height) h = ra.height - y;
    XImage *im = w > 0 && h > 0 ? XGetImage(dpy, root_win, x, y, (unsigned)w, (unsigned)h, AllPlanes, ZPixmap) : NULL;
    if (im && im->bits_per_pixel == 32 && im->red_mask == 0xff0000 && im->blue_mask == 0xff && im->byte_order == LSBFirst) {
        px = (uint32_t *)malloc((size_t)w * h * 4);
        for (int j = 0; j < h; j++) memcpy(px + (size_t)j * w, im->data + (size_t)j * im->bytes_per_line, (size_t)w * 4);
    }
    if (im) XDestroyImage(im);
    ai_shot(px, w, h, x, y, w, h);
    free(px);
}
static void plat_ai_look(int content)
{
    int n, desk = current_desktop(); UiStr u = { NULL, 0, 0 }; ui_raw(&u, "", 0);
    long *ws = read_cards(root_win, a_client_stack, XA_WINDOW, 1024, &n);
    if (!ws) ws = read_cards(root_win, a_client_list, XA_WINDOW, 1024, &n);
    g_target = 0; g_nwins = 0;
    for (int shut = 0; shut < 2; shut++) for (int i = ws ? n : 0; i-- > 0 && g_nwins < AI_WINS;) {                 /* front one first */
        Window w = (Window)ws[i]; char t[300]; long pid = win_card(w, "_NET_WM_PID", XA_CARDINAL);
        if (is_ours(w) || win_is_desktop(w) || win_hidden(w) != shut || (!shut && win_info(w, desk)->skip) || (pid && (pid == getpid() || pid == g_studio_pid))) continue;
        win_title(w, t, sizeof t);
        if (!t[0] || !strncasecmp(t, "Clockwise settings", 18) || !strcmp(t, "Clockwise") || !strncmp(t, "Clockwise - ", 12)) continue;      /* (our settings in a browser) */
        if (!g_target && !shut) g_target = w;
        g_wins[g_nwins++] = w;
        ui_raw(&u, shut ? "M\t" : "W\t", 2); ui_raw(&u, t, strlen(t)); ui_raw(&u, "\n", 1);
    }
    if (ws) XFree(ws);
    int x0, y0, x1, y1, there = g_target && win_rect(g_target, &x0, &y0, &x1, &y1);
    if (there) ui_add(&u, "R\t%d\t%d\t%d\t%d\n", x0, y0, x1 - x0, y1 - y0);
    free(g_look_w); g_look_w = u.s;
    { long pid = there ? win_card(g_target, "_NET_WM_PID", XA_CARDINAL) : 0; g_ai_app = pid ? pid : (long)g_target; }
    if (!content || !there) { ai_seen(u.s); return; }
    if ((g_ai.sw & AI_ACT) && !ai_quiet() && (Window)win_card(root_win, "_NET_ACTIVE_WINDOW", XA_WINDOW) != g_target) activate(g_target);
    char a[6][24], t[300]; win_title(g_target, t, sizeof t);
    snprintf(a[0], 24, "%ld", win_card(g_target, "_NET_WM_PID", XA_CARDINAL));
    snprintf(a[1], 24, "%d", x0); snprintf(a[2], 24, "%d", y0); snprintf(a[3], 24, "%d", x1 - x0); snprintf(a[4], 24, "%d", y1 - y0);
    char *av[] = { (char *)"/proc/self/exe", (char *)"--read-window", a[0], a[1], a[2], a[3], a[4], t, NULL };
    if (!job_run(JB_LOOK, 0, av, NULL)) ai_seen(u.s);
}

/* the other program (we are started again for it, so a slow or broken one cannot hold up the pets): prints what is in a window */
typedef struct { int x, y, width, height; } ARect;
static struct {
    int (*init)(void); void *(*desktop)(int); int (*kids)(void *, void *); void *(*kid)(void *, int, void *); char *(*name)(void *, void *); char *(*role)(void *, void *); char *(*desc)(void *, void *);
    unsigned (*pid)(void *, void *); void *(*states)(void *); int (*has)(void *, int); void *(*comp)(void *); ARect *(*ext)(void *, int, void *); void *(*text)(void *); int (*len)(void *, void *); char *(*get)(void *, int, int, void *);
    void (*unref)(void *); void (*gfree)(void *); void (*timeout)(int, int);
    void *(*attrs)(void *, void *); void *(*look)(void *, const void *); void (*hfree)(void *); void *(*link)(void *); char *(*uri)(void *, int, void *); void *(*doc)(void *); char *(*docval)(void *, const char *, void *);        /* these may be missing */
} A;
static int rd_x, rd_y, rd_w, rd_h, rd_out, rd_seen; static double rd_end;
static void rd_clean(char *s) { for (; *s; s++) if ((unsigned char)*s < 32) *s = ' '; }
static void rd_walk(void *o, int depth, const char *above)
{
    if (!o || depth > 45 || rd_out >= AI_ELS || ++rd_seen > 4000 || now_s() > rd_end) return;
    void *st = A.states(o); int showing = !st || A.has(st, 25), edit = st && A.has(st, 7), on = st && A.has(st, 4), sel = st && A.has(st, 23), off = st && !A.has(st, 8) && !A.has(st, 24); if (st) A.unref(st);
    char *role = A.role(o, NULL), *name = A.name(o, NULL); char nm[200]; snprintf(nm, sizeof nm, "%s", name ? name : "");
    if (name) A.gfree(name);
    if (depth > 1 && !showing) { if (role) A.gfree(role); return; }
    int secret = role && (strstr(role, "password") != NULL);
    static const char *const want[] = { "push button", "button", "toggle button", "check box", "radio button", "menu", "menu item", "check menu item", "radio menu item", "entry", "text", "link", "page tab", "combo box", "list item", "label", "heading", "paragraph",
                                        "static", "spin button", "slider", "tree item", "table cell", "icon", "search box", "terminal", "document web", "editbar", "autocomplete", "push button menu", "switch", "section", "image" };
    int ok = 0; for (size_t i = 0; role && i < sizeof want / sizeof *want; i++) if (!strcmp(role, want[i])) ok = 1;
    if (role && !strcmp(role, "document web") && A.doc && A.docval) { static int told; void *d = told ? NULL : A.doc(o); char *u = d ? A.docval(d, "DocURL", NULL) : NULL, t[200]; if (u) { ai_url(t, sizeof t, u); if (t[0]) { printf("U\t%s\n", t); told = 1; } A.gfree(u); } if (d) A.unref(d); }
    if (ok && !secret) {
        void *c = A.comp(o); ARect *r = c ? A.ext(c, 0, NULL) : NULL;
        if (r && r->width > 3 && r->height > 3) {
            int l = r->x > rd_x ? r->x : rd_x, t = r->y > rd_y ? r->y : rd_y, rr = r->x + r->width < rd_x + rd_w ? r->x + r->width : rd_x + rd_w, b = r->y + r->height < rd_y + rd_h ? r->y + r->height : rd_y + rd_h;
            char tx[200] = "", line[260]; int box = edit || !strcmp(role, "entry") || !strcmp(role, "terminal") || !strcmp(role, "search box");
            if (!nm[0] || box) { void *q = A.text(o); if (q) { int n = A.len(q, NULL); int from = !strcmp(role, "terminal") && n > 160 ? n - 160 : 0; char *g = n > 0 ? A.get(q, from, from + 160 < n ? from + 160 : n, NULL) : NULL; if (g) { snprintf(tx, sizeof tx, "%s", g); A.gfree(g); } A.unref(q); } }
            if (!nm[0] && !tx[0]) { char *d = A.desc(o, NULL); if (d) { snprintf(nm, sizeof nm, "%s", d); A.gfree(d); } }
            if (box) snprintf(line, sizeof line, tx[0] ? "%.60s (contains: %.120s)" : "%.60s (empty)", nm[0] ? nm : "text box", tx); else snprintf(line, sizeof line, "%.150s", nm[0] ? nm : tx);
            char more[130] = ""; int press = strcmp(role, "text") && strcmp(role, "label") && strcmp(role, "paragraph") && strcmp(role, "static") && strcmp(role, "heading");
            if (press && A.attrs && A.look && A.hfree) {   /* what the HTML says about it */
                void *h = A.attrs(o, NULL); const char *cls = h ? (const char *)A.look(h, "class") : NULL, *id = h ? (const char *)A.look(h, "id") : NULL; char *to = NULL;
                if (h && !strcmp(role, "link") && A.link && A.uri) { void *k = A.link(o); if (k) { to = A.uri(k, 0, NULL); A.unref(k); } }
                if (h && A.look(h, "tag")) ai_more(more, sizeof more, id, cls, to, on ? "on" : sel ? "selected" : off && strcmp(role, "section") && strcmp(role, "image") ? "disabled" : "");
                if (to) A.gfree(to);
                if (h) A.hfree(h);
            }
            static int bare; if (!line[0] && more[0] && r->width < 200 && r->height < 200 && !A.kids(o, NULL) && bare++ < 60) snprintf(line, sizeof line, "(no name) %.70s", more);
            rd_clean(line); int blank = 1; for (char *q = line; *q; q++) if (*q != ' ' && (unsigned char)*q != 0xEF && (unsigned char)*q != 0xBF && (unsigned char)*q != 0xBC) blank = 0;
            if (!blank && rr - l > 3 && b - t > 3 && strcmp(line, above)) { printf("E\t%s\t%s\t%d\t%d\t%d\t%d\t%s\n", box ? "text box" : !strcmp(role, "push button") ? "button" : !strncmp(line, "(no name)", 9) && strcmp(role, "link") ? "icon" : !strcmp(role, "section") || !strcmp(role, "paragraph") ? "text" : role, line, l, t, rr - l, b - t, more); rd_out++; snprintf(nm, sizeof nm, "%s", line);
                static int typed; void *q = box && tx[0] && strcmp(role, "terminal") && typed++ < 5 ? A.text(o) : NULL;       /* the end of it: what was typed last */
                if (q) { int n = A.len(q, NULL); char *g = n > 0 ? A.get(q, n > 600 ? n - 600 : 0, n, NULL) : NULL; if (g) { rd_clean(g); printf("T\t%.2400s\n", g); A.gfree(g); } A.unref(q); } }
        }
        if (r) A.gfree(r);
        if (c) A.unref(c);
    }
    if (role) A.gfree(role);
    if (secret) return;
    int n = A.kids(o, NULL); if (n > 400) n = 400;
    for (int i = 0; i < n; i++) { void *k = A.kid(o, i, NULL); if (k) { rd_walk(k, depth + 1, nm); A.unref(k); } }
}
static int read_window(char **v)
{
    void *l = dlopen("libatspi.so.0", RTLD_NOW | RTLD_GLOBAL);
    if (!l) return 1;
#define FN(f, n) if (!(*(void **)&A.f = dlsym(l, n))) return 1
    FN(init, "atspi_init"); FN(desktop, "atspi_get_desktop"); FN(kids, "atspi_accessible_get_child_count"); FN(kid, "atspi_accessible_get_child_at_index"); FN(name, "atspi_accessible_get_name");
    FN(role, "atspi_accessible_get_role_name"); FN(desc, "atspi_accessible_get_description"); FN(pid, "atspi_accessible_get_process_id"); FN(states, "atspi_accessible_get_state_set"); FN(has, "atspi_state_set_contains");
    FN(comp, "atspi_accessible_get_component_iface"); FN(ext, "atspi_component_get_extents"); FN(text, "atspi_accessible_get_text_iface"); FN(len, "atspi_text_get_character_count"); FN(get, "atspi_text_get_text");
#define TRY(f, n) *(void **)&A.f = dlsym(l, n)
    TRY(attrs, "atspi_accessible_get_attributes"); TRY(look, "g_hash_table_lookup"); TRY(hfree, "g_hash_table_unref"); TRY(link, "atspi_accessible_get_hyperlink"); TRY(uri, "atspi_hyperlink_get_uri"); TRY(doc, "atspi_accessible_get_document_iface"); TRY(docval, "atspi_document_get_document_attribute_value");
#undef TRY
    FN(unref, "g_object_unref"); FN(gfree, "g_free"); FN(timeout, "atspi_set_timeout");
#undef FN
    unsigned pid = (unsigned)atoi(v[0]); rd_x = atoi(v[1]); rd_y = atoi(v[2]); rd_w = atoi(v[3]); rd_h = atoi(v[4]);
    if (fork() == 0) {                                   /* browsers only describe their pages when somebody has said they are listening */
        int nul = open("/dev/null", O_RDWR); dup2(nul, 1); dup2(nul, 2);
        execlp("dbus-send", "dbus-send", "--session", "--dest=org.a11y.Bus", "--print-reply", "/org/a11y/bus", "org.freedesktop.DBus.Properties.Set", "string:org.a11y.Status", "string:IsEnabled", "variant:boolean:true", (char *)NULL);
        _exit(1);
    }
    wait(NULL);
    alarm(6);
    if (A.init() > 1) return 1;
    A.timeout(800, 800); rd_end = now_s() + 3.5;
    void *d = A.desktop(0); int n = d ? A.kids(d, NULL) : 0;
    for (int pass = 0; pass < 2 && !rd_out; pass++)      /* the program by its number, then (sandboxed ones have another) by the window's title */
        for (int i = 0; i < n && !rd_out; i++) {
            void *app = A.kid(d, i, NULL); if (!app) continue;
            int hit = pid && A.pid(app, NULL) == pid;
            if (pass == 0 ? hit : !hit) {
                int k = A.kids(app, NULL), only = -1;
                for (int j = 0; j < k; j++) { void *w = A.kid(app, j, NULL); char *t = w ? A.name(w, NULL) : NULL; if (t && t[0] && !strcmp(t, v[5])) only = j; if (t) A.gfree(t); if (w) A.unref(w); }
                for (int j = 0; j < k; j++) if (j == only || (pass == 0 && (only < 0 || k > 1))) {
                    void *w = A.kid(app, j, NULL); if (!w) continue;
                    char *r = A.role(w, NULL); int pop = r && (strstr(r, "menu") || strstr(r, "window") || strstr(r, "dialog") || strstr(r, "tip"));
                    if (j == only || only < 0 || pop) rd_walk(w, 1, "");
                    if (r) A.gfree(r);
                    A.unref(w);
                }
            }
            A.unref(app);
        }
    fflush(stdout);
    _exit(0);
}

/* ------------------------------------------------------------------ doing */
static int (*x_key)(Display *, unsigned, int, unsigned long), (*x_button)(Display *, unsigned, int, unsigned long), (*x_motion)(Display *, int, int, int, unsigned long);
static int xtest(void)
{
    static int tried;
    if (!tried) { tried = 1; void *l = dlopen("libXtst.so.6", RTLD_NOW); if (l) { *(void **)&x_key = dlsym(l, "XTestFakeKeyEvent"); *(void **)&x_button = dlsym(l, "XTestFakeButtonEvent"); *(void **)&x_motion = dlsym(l, "XTestFakeMotionEvent"); } }
    return x_key && x_button && x_motion;
}
static void plat_ai_click(int i, int x, int y)
{
    (void)i;
    if (!xtest()) { snprintf(g_ai.note, sizeof g_ai.note, "libXtst is missing: install it so the pets can click."); return; }
    int ox, oy; if (pointer_state(&ox, &oy) & (Button1Mask | Button3Mask)) return;              /* never while the user is holding a button */
    for (int k = 0; k < WHO_COUNT; k++) if (g_pets[k].alive && g_pets[k].pdat) { XShapeCombineRectangles(dpy, PW(&g_pets[k])->wnd, ShapeInput, 0, 0, NULL, 0, ShapeSet, Unsorted); g_pets[k].pv_valid = 0; }      /* the pet is right on it: let the click through */
    if (g_box.w) XLowerWindow(dpy, g_box.w);
    XSync(dpy, False);
    x_motion(dpy, scr_n, x, y, 0); x_button(dpy, g_ai_right ? 3 : 1, 1, 0); XSync(dpy, False); usleep(25000); x_button(dpy, g_ai_right ? 3 : 1, 0, 0); XSync(dpy, False); usleep(15000);
    x_motion(dpy, scr_n, ox, oy, 0); XSync(dpy, False);
}
static int plat_ai_pen(int how, int x, int y)
{
    int ox, oy;
    if (!xtest()) return 0;
    g_pass_t = g_tick ? g_tick : 1;
    if (how == PEN_DOWN) {
        if ((pointer_state(&ox, &oy) & (Button1Mask | Button3Mask)) || ((Window)win_card(root_win, "_NET_ACTIVE_WINDOW", XA_WINDOW) != g_target)) return 0;
        for (int k = 0; k < WHO_COUNT; k++) if (g_pets[k].alive && g_pets[k].pdat) { XShapeCombineRectangles(dpy, PW(&g_pets[k])->wnd, ShapeInput, 0, 0, NULL, 0, ShapeSet, Unsorted); g_pets[k].pv_valid = 0; }
        if (g_box.w) XLowerWindow(dpy, g_box.w);
        x_motion(dpy, scr_n, x + 1, y, 0); XSync(dpy, False);          /* the server only looks who is under the pointer when it moves */
    }
    x_motion(dpy, scr_n, x, y, 0);
    if (how == PEN_DOWN || how == PEN_UP) { XSync(dpy, False); usleep(6000); x_button(dpy, 1, how == PEN_DOWN, 0); XSync(dpy, False); usleep(12000); }
    XSync(dpy, False);
    return 1;
}
static KeyCode key_spare(void)
{
    static KeyCode k; if (k) return k;
    int lo, hi, per; XDisplayKeycodes(dpy, &lo, &hi); KeySym *m = XGetKeyboardMapping(dpy, (KeyCode)lo, hi - lo + 1, &per);
    for (int c = hi; c >= lo && m; c--) { int e = 1; for (int j = 0; j < per; j++) if (m[(c - lo) * per + j]) e = 0; if (e) { k = (KeyCode)c; break; } }
    if (m) XFree(m);
    return k;
}
static void key_sym(KeySym s)
{
    KeyCode k = XKeysymToKeycode(dpy, s), sh = XKeysymToKeycode(dpy, XK_Shift_L); int shift = 0, spare = 0;
    if (k && XkbKeycodeToKeysym(dpy, k, 0, 0) != s) { if (XkbKeycodeToKeysym(dpy, k, 0, 1) == s) shift = 1; else k = 0; }
    if (!k) { k = key_spare(); if (!k) return; KeySym two[2] = { s, s }; XChangeKeyboardMapping(dpy, k, 2, two, 1); XSync(dpy, False); usleep(12000); spare = 1; }       /* a letter this keyboard does not have */
    if (shift) x_key(dpy, sh, 1, 0);
    x_key(dpy, k, 1, 0); x_key(dpy, k, 0, 0);
    if (shift) x_key(dpy, sh, 0, 0);
    XSync(dpy, False);
    if (spare) { usleep(25000); KeySym none[2] = { NoSymbol, NoSymbol }; XChangeKeyboardMapping(dpy, k, 2, none, 1); XSync(dpy, False); }
}
static int typing_ok(void)                               /* only into the window they were looking at (or one it opened) */
{
    Window a = (Window)win_card(root_win, "_NET_ACTIVE_WINDOW", XA_WINDOW);
    long p = win_card(a, "_NET_WM_PID", XA_CARDINAL);
    return xtest() && a && a != g_box.w && (a == g_target || (p && p == win_card(g_target, "_NET_WM_PID", XA_CARDINAL)));
}
static void plat_ai_type(const char *t)
{
    if (!typing_ok()) { snprintf(g_ai.note, sizeof g_ai.note, "Stopped typing: another window came to the front."); ai_end(); return; }
    wchar_t w[700]; ai_u2w(t, w, 700);
    int lock; { Window r, c; int a, b, d, e; unsigned m; XQueryPointer(dpy, root_win, &r, &c, &a, &b, &d, &e, &m); lock = (m & LockMask) != 0; }
    const char *raw = t;
    for (int i = 0; w[i]; i++) {
        unsigned c = (unsigned)w[i];
        if (c == ' ' && raw && strlen(raw) == wcslen(w) && raw[i] == '\n') { key_sym(XK_Return); continue; }
        if (lock && c < 128 && ((c | 32) >= 'a' && (c | 32) <= 'z')) c ^= 32;
        key_sym(c < 0x100 ? c : 0x01000000 | c);
    }
}
static int plat_ai_hold(const char *k, int down)
{
    if (!k) return typing_ok();
    if (!xtest() || (down && !typing_ok())) return 0;
    static const KeySym S[] = { XK_Return, XK_Tab, XK_Escape, XK_BackSpace, XK_space, XK_Up, XK_Down, XK_Left, XK_Right, XK_Prior, XK_Next, XK_Delete, XK_Shift_L, XK_Control_L };
    KeySym s = k[1] ? 0 : (KeySym)(unsigned char)k[0]; for (size_t i = 0; i < sizeof S / sizeof *S; i++) if (!strcmp(HOLD_NAME[i], k)) s = S[i];
    KeyCode c = s ? XKeysymToKeycode(dpy, s) : 0; if (c) { x_key(dpy, c, down != 0, 0); XSync(dpy, False); }
    return 1;
}
static void plat_ai_key(const char *k)
{
    static const KeySym S[] = { XK_Return, XK_Tab, XK_Escape, XK_BackSpace, XK_space, XK_Up, XK_Down, XK_Left, XK_Right, XK_Prior, XK_Next, XK_Delete };
    if (!typing_ok()) return;
    static const struct { const char *k; KeySym s; } ED[] = { { "copy", XK_c }, { "cut", XK_x }, { "paste", XK_v }, { "selectall", XK_a } };
    for (int i = 0; i < 4; i++) if (!strcmp(ED[i].k, k)) {
        static const char *const TERM[] = { "term", "konsole", "kitty", "tilix", "ptyxis", "console", "ghostty", "warp" };        /* there Ctrl+C would stop the program: they want Shift as well */
        XClassHint h = { NULL, NULL }; int shift = 0;
        if (XGetClassHint(dpy, (Window)win_card(root_win, "_NET_ACTIVE_WINDOW", XA_WINDOW), &h)) {
            for (size_t q = 0; q < sizeof TERM / sizeof *TERM; q++) if ((h.res_class && strcasestr(h.res_class, TERM[q])) || (h.res_name && strcasestr(h.res_name, TERM[q]))) shift = 1;
            if (h.res_name) XFree(h.res_name);
            if (h.res_class) XFree(h.res_class);
        }
        KeyCode c = XKeysymToKeycode(dpy, XK_Control_L), sh = XKeysymToKeycode(dpy, XK_Shift_L); if (!c) return;
        x_key(dpy, c, 1, 0); if (shift) x_key(dpy, sh, 1, 0);
        key_sym(ED[i].s);
        if (shift) x_key(dpy, sh, 0, 0);
        x_key(dpy, c, 0, 0); XSync(dpy, False);
        return;
    }
    for (size_t i = 0; i < sizeof S / sizeof *S; i++) if (!strcmp(AI_KEYS[i], k)) key_sym(S[i]);
}

/* ------------------------------------------------------------------ the box you write to a pet in, and the one that asks */
static int menu_font(void);
static void box_close(void)
{
    if (!g_box.w) return;
    if (g_box.ic) XDestroyIC(g_box.ic);
    XftDrawDestroy(g_box.d); XFreePixmap(dpy, g_box.pm); XDestroyWindow(dpy, g_box.w);
    memset(&g_box, 0, sizeof g_box);
}
static void box_text(const char *s, int x, int y, int color)
{
    XRenderColor c[4] = { { 0x1c1c, 0x1c1c, 0x2020, 0xffff }, { 0x7000, 0x7000, 0x7800, 0xffff }, { 0xffff, 0xffff, 0xffff, 0xffff }, { 0x3535, 0x7474, 0xd4d4, 0xffff } }; XftColor f;
    XftColorAllocValue(dpy, DefaultVisual(dpy, scr_n), DefaultColormap(dpy, scr_n), &c[color], &f);
    XftDrawStringUtf8(g_box.d, &f, g_mfont, x, y, (const FcChar8 *)s, (int)strlen(s));
    XftColorFree(dpy, DefaultVisual(dpy, scr_n), DefaultColormap(dpy, scr_n), &f);
}
static void box_rect(int x, int y, int w, int h, unsigned rgb)
{
    XRenderColor c = { (unsigned short)((rgb >> 16 & 255) * 257), (unsigned short)((rgb >> 8 & 255) * 257), (unsigned short)((rgb & 255) * 257), 0xffff }; XftColor f;
    XftColorAllocValue(dpy, DefaultVisual(dpy, scr_n), DefaultColormap(dpy, scr_n), &c, &f);
    XftDrawRect(g_box.d, &f, x, y, (unsigned)w, (unsigned)h);
    XftColorFree(dpy, DefaultVisual(dpy, scr_n), DefaultColormap(dpy, scr_n), &f);
}
#define BX(v) ((int)((v) * g_dpi))
/* the text box is a speech bubble with its tail on the pet; `in`: that much smaller, for the white inside the border */
static int bub_shape(XPoint *p, int in)
{
    int W = g_box.wd - in, T = BX(9), H = g_box.ht - T - in, r = BX(11) - in, n = 0, c = g_box.wd / 2;
    for (int q = 0; q < 4; q++) {
        int cx = q == 0 || q == 3 ? W - r : in + r, cy = q < 2 ? in + r : H - r;
        for (int i = 0; i <= 6; i++) { double a = -(q + i / 6.0) * M_PI / 2; p[n].x = (short)lround(cx + r * cos(a)); p[n++].y = (short)lround(cy + r * sin(a)); }
        if (q == 2) { p[n].x = (short)(c - BX(7) + in); p[n++].y = (short)H; p[n].x = (short)(c - BX(2)); p[n++].y = (short)(g_box.ht - 2 * in); p[n].x = (short)(c + BX(5) - in); p[n++].y = (short)H; }
    }
    return n;
}
static void bub_draw(void)
{
    XPoint p[40]; GC gc = XCreateGC(dpy, g_box.pm, 0, NULL); int n = bub_shape(p, 0), W = g_box.wd, H = g_box.ht - BX(9), up = g_mfont->ascent - g_mfont->descent, y = (H + up) / 2, room = W - BX(12) - BX(30);
    box_rect(0, 0, W, g_box.ht, 0x2C2838);
    n = bub_shape(p, BX(2)); XSetForeground(dpy, gc, WhitePixel(dpy, scr_n)); XFillPolygon(dpy, g_box.pm, gc, p, n, Nonconvex, CoordModeOrigin); XFreeGC(dpy, gc);
    char t[200]; box_hint(&g_pets[g_box.who], t, sizeof t); for (int l = (int)strlen(t); l > 0 && text_w(g_mfont, t, l) > room; ) { do l--; while (l > 0 && ((unsigned char)t[l] & 0xC0) == 0x80); t[l] = 0; }
    const char *s = g_box.text; int at = g_box.at;
    while (at > 0 && text_w(g_mfont, s, at) > room) { do { s++; at--; } while (((unsigned char)*s & 0xC0) == 0x80); }
    int l = (int)strlen(s); while (l > 0 && text_w(g_mfont, s, l) > room) { do l--; while (l > 0 && ((unsigned char)s[l] & 0xC0) == 0x80); }
    char v[1000]; memcpy(v, s, (size_t)l); v[l] = 0;
    if (g_box.text[0]) box_text(v, BX(12), y, 0); else box_text(t, BX(14), y, 1);
    box_rect(BX(12) + text_w(g_mfont, s, at), (H - BX(18)) / 2, 1 + (g_dpi > 1.4), BX(18), 0x202024);
    box_text("\xC3\x97", W - BX(22), y, 1);
    XCopyArea(dpy, g_box.pm, g_box.w, DefaultGC(dpy, scr_n), 0, 0, (unsigned)W, (unsigned)g_box.ht, 0, 0);
}
static void box_draw(void)
{
    if (!g_box.plan[0]) { bub_draw(); return; }
    int up = g_mfont->ascent - g_mfont->descent, W = g_box.wd, H = g_box.ht, bh = BX(30), by = H - bh - BX(12);
    box_rect(0, 0, W, H, 0xFAFAFC);
    char t[200], nm[100]; wc2u8(CHARS[g_box.who].name, nm, sizeof nm, g_mfont);
    snprintf(t, sizeof t, "%s wants to do this for you:", nm);
    box_text(t, BX(14), BX(26), 0);
    if (g_box.plan[0]) {
        int y = BX(52); char *s = g_box.plan;
        for (int i = 0; i < 12 && *s; i++) {
            char *e = strchr(s, '\n'); int n = e ? (int)(e - s) : (int)strlen(s), k = n > 200 ? 200 : n;
            char l[210]; memcpy(l, s, (size_t)k); l[k] = 0;
            while (k > 4 && text_w(g_mfont, l, k) > W - BX(40)) { do k--; while (k > 0 && ((unsigned char)l[k] & 0xC0) == 0x80); l[k] = 0; }
            box_text(l, BX(24), y, 3); y += BX(21); s = e ? e + 1 : s + n;
        }
    }
    const char *yes = "Do it", *no = "No"; int bw = BX(90);
    box_rect(W - 2 * bw - BX(20), by, bw, bh, 0xE2E2E8); box_text(no, W - 2 * bw - BX(20) + (bw - text_w(g_mfont, no, (int)strlen(no))) / 2, by + (bh + up) / 2, 0);
    box_rect(W - bw - BX(12), by, bw, bh, 0x3584E4); box_text(yes, W - bw - BX(12) + (bw - text_w(g_mfont, yes, (int)strlen(yes))) / 2, by + (bh + up) / 2, 2);
    XCopyArea(dpy, g_box.pm, g_box.w, DefaultGC(dpy, scr_n), 0, 0, (unsigned)W, (unsigned)H, 0, 0);
}
static void box_open(Pet *p, const char *plan)
{
    static XIM im; static int tried;
    if (g_box.w || !menu_font()) { if (!plan && g_box.w) { XRaiseWindow(dpy, g_box.w); return; } box_close(); if (!g_mfont) return; }
    if (!tried) { tried = 1; XSetLocaleModifiers(""); im = XOpenIM(dpy, NULL, NULL, NULL); if (!im) { XSetLocaleModifiers("@im=none"); im = XOpenIM(dpy, NULL, NULL, NULL); } }
    int lines = 0; if (plan) { lines = 1; for (const char *c = plan; *c; c++) lines += *c == '\n'; }
    int W = plan ? BX(400) : BX(290), H = plan ? BX(100) + lines * BX(21) : BX(47);
    const Mon *m = mon_at(p->px, p->py);
    int x = (int)p->px - W / 2, y = (int)(p->py - stand_height(p)) - H - BX(70);
    if (x < m->l + 8) x = m->l + 8;
    if (x + W > m->r - 8) x = m->r - 8 - W;
    if (y < m->t + 40) y = m->t + 40;
    if (!plan && !ai_box_at(p->who, W, H, &x, &y)) return;
    XSetWindowAttributes at; at.background_pixmap = None; at.event_mask = ExposureMask | KeyPressMask | ButtonPressMask | FocusChangeMask | StructureNotifyMask;
    g_box.w = XCreateWindow(dpy, root_win, x, y, (unsigned)W, (unsigned)H, 0, CopyFromParent, InputOutput, CopyFromParent, CWBackPixmap | CWEventMask, &at);
    g_box.wd = W; g_box.ht = H; g_box.x = x; g_box.y = y; g_box.who = p->who; snprintf(g_box.plan, sizeof g_box.plan, "%s", plan ? plan : "");
    char nm[100], t[130]; wc2u8(CHARS[p->who].name, nm, sizeof nm, NULL); snprintf(t, sizeof t, plan ? "%s asks" : g_all.on & 1 ? "Talk to everyone" : "Talk to %s", nm);
    XStoreName(dpy, g_box.w, t); XChangeProperty(dpy, g_box.w, a_wm_name_net, XInternAtom(dpy, "UTF8_STRING", False), 8, PropModeReplace, (unsigned char *)t, (int)strlen(t));
    XClassHint ch = { (char *)"clockwise", (char *)"Clockwise" }; XSetClassHint(dpy, g_box.w, &ch);
    long pid = getpid(); XChangeProperty(dpy, g_box.w, XInternAtom(dpy, "_NET_WM_PID", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1);
    Atom dlg = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DIALOG", False), above = XInternAtom(dpy, "_NET_WM_STATE_ABOVE", False), del = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
    XChangeProperty(dpy, g_box.w, a_net_type, XA_ATOM, 32, PropModeReplace, (unsigned char *)&dlg, 1);
    XChangeProperty(dpy, g_box.w, a_wm_state, XA_ATOM, 32, PropModeReplace, (unsigned char *)&above, 1);
    XSetWMProtocols(dpy, g_box.w, &del, 1);
    XSizeHints sh; memset(&sh, 0, sizeof sh); sh.flags = USPosition | PPosition | PMinSize | PMaxSize; sh.x = x; sh.y = y; sh.min_width = sh.max_width = W; sh.min_height = sh.max_height = H; XSetWMNormalHints(dpy, g_box.w, &sh);
    if (!plan) {                                          /* no title bar: just the bubble */
        long mo[5] = { 2, 0, 0, 0, 0 }; Atom mh = XInternAtom(dpy, "_MOTIF_WM_HINTS", False), skip[2] = { above, XInternAtom(dpy, "_NET_WM_STATE_SKIP_TASKBAR", False) };
        XChangeProperty(dpy, g_box.w, mh, mh, 32, PropModeReplace, (unsigned char *)mo, 5); XChangeProperty(dpy, g_box.w, a_wm_state, XA_ATOM, 32, PropModeReplace, (unsigned char *)skip, 2);
        XPoint pt[40]; int n = bub_shape(pt, 0); Region rg = XPolygonRegion(pt, n, WindingRule); XShapeCombineRegion(dpy, g_box.w, ShapeBounding, 0, 0, rg, ShapeSet); XDestroyRegion(rg);
    }
    g_box.pm = XCreatePixmap(dpy, g_box.w, (unsigned)W, (unsigned)H, (unsigned)DefaultDepth(dpy, scr_n));
    g_box.d = XftDrawCreate(dpy, g_box.pm, DefaultVisual(dpy, scr_n), DefaultColormap(dpy, scr_n));
    if (im) g_box.ic = XCreateIC(im, XNInputStyle, XIMPreeditNothing | XIMStatusNothing, XNClientWindow, g_box.w, XNFocusWindow, g_box.w, NULL);
    XMapRaised(dpy, g_box.w); activate(g_box.w); box_draw();
}
static Window g_was_front;                              /* the menu and the box take the keyboard: the window that had it gets it back */
static void box_done(int yes)
{
    int x0, y0, x1, y1; Window back = g_was_front && win_rect(g_was_front, &x0, &y0, &x1, &y1) ? g_was_front : 0;
    int who = g_box.who, plan = g_box.plan[0]; char t[1000]; snprintf(t, sizeof t, "%s", g_box.text);
    box_close();
    if (plan) { ai_confirm(yes); if (yes && g_target) activate(g_target); }
    else { if (back) activate(back); ai_talk(who, yes ? t : ""); }
}
static void box_add(const char *s, int n)                /* where the caret is */
{
    size_t l = strlen(g_box.text);
    for (int i = 0; i < n && l < 880; i++) {
        char c = s[i] == '\n' || s[i] == '\t' ? ' ' : s[i];
        if ((unsigned char)c < 32 || c == 127) continue;
        memmove(g_box.text + g_box.at + 1, g_box.text + g_box.at, l - (size_t)g_box.at + 1); g_box.text[g_box.at++] = c; l++;
    }
}
static int box_step(int at, int d) { int l = (int)strlen(g_box.text); do at += d; while (at > 0 && at < l && ((unsigned char)g_box.text[at] & 0xC0) == 0x80); return at < 0 ? 0 : at > l ? l : at; }
static void box_cut(int a, int b) { memmove(g_box.text + a, g_box.text + b, strlen(g_box.text + b) + 1); g_box.at = a; }
static void box_paste(const char *from, Time t) { XConvertSelection(dpy, XInternAtom(dpy, from, False), XInternAtom(dpy, "UTF8_STRING", False), XInternAtom(dpy, "CW_PASTE", False), g_box.w, t); }
static void box_tick(void)
{
    static int k; if (!g_box.w && ++k % 6 == 0) { Window f = (Window)win_card(root_win, "_NET_ACTIVE_WINDOW", XA_WINDOW); if (f) g_was_front = f; }
    if (!g_box.w) return;
    if (g_box.plan[0]) { if (g_ai.phase != AP_CONFIRM) box_close(); return; }
    int x, y;                                             /* the box stays above him */
    if (!ai_box_at(g_box.who, g_box.wd, g_box.ht, &x, &y)) box_close();
    else if (abs(x - g_box.x) + abs(y - g_box.y) > 2) XMoveWindow(dpy, g_box.w, g_box.x = x, g_box.y = y);
    static int n;
    if (g_box.w && ++n % 12 == 0) XRaiseWindow(dpy, g_box.w);        /* over what the others say */
}
static int box_event(XEvent *e)
{
    if (!g_box.w || e->xany.window != g_box.w) return 0;
    if (e->type == Expose) box_draw();
    else if (e->type == FocusIn && g_box.ic) XSetICFocus(g_box.ic);
    else if (e->type == ClientMessage) box_done(0);
    else if (e->type == ButtonPress && !g_box.plan[0]) {   /* the right button pastes, the middle one too (what is selected somewhere) */
        if (e->xbutton.button == 1) { if (e->xbutton.x > g_box.wd - BX(30)) { box_done(0); return 1; } activate(g_box.w); }
        else if (e->xbutton.button < 4) box_paste(e->xbutton.button == 3 ? "CLIPBOARD" : "PRIMARY", e->xbutton.time);
    } else if (e->type == ButtonPress && e->xbutton.button == 1) {
        int bw = BX(90), by = g_box.ht - BX(42), x = e->xbutton.x;
        if (e->xbutton.y >= by && e->xbutton.y < by + BX(30)) { if (x >= g_box.wd - bw - BX(12) && x < g_box.wd - BX(12)) box_done(1); else if (x >= g_box.wd - 2 * bw - BX(20) && x < g_box.wd - bw - BX(20)) box_done(0); }
    } else if (e->type == SelectionNotify && e->xselection.property) {
        Atom act; int fmt; unsigned long n, left; unsigned char *pr = NULL;
        if (XGetWindowProperty(dpy, g_box.w, e->xselection.property, 0, 1024, True, AnyPropertyType, &act, &fmt, &n, &left, &pr) == Success && pr) { if (fmt == 8) box_add((char *)pr, (int)n); XFree(pr); }
        box_draw();
    } else if (e->type == KeyPress) {
        char b[128]; KeySym s = 0; int n; Status st;
        if (g_box.ic) { n = Xutf8LookupString(g_box.ic, &e->xkey, b, sizeof b, &s, &st); if (st == XLookupKeySym) n = 0; } else n = XLookupString(&e->xkey, b, sizeof b, &s, NULL);
        if (s == XK_Return || s == XK_KP_Enter) { box_done(1); return 1; }
        if (s == XK_Escape) { box_done(0); return 1; }
        if (g_box.plan[0]) return 1;
        int ctrl = (e->xkey.state & ControlMask) != 0;
        if (s == XK_BackSpace) box_cut(box_step(g_box.at, -1), g_box.at);
        else if (s == XK_Delete) box_cut(g_box.at, box_step(g_box.at, 1));
        else if (s == XK_Left) g_box.at = box_step(g_box.at, -1);
        else if (s == XK_Right) g_box.at = box_step(g_box.at, 1);
        else if (s == XK_Home) g_box.at = 0;
        else if (s == XK_End) g_box.at = (int)strlen(g_box.text);
        else if ((ctrl && (s == XK_v || s == XK_V)) || (s == XK_Insert && (e->xkey.state & ShiftMask))) box_paste("CLIPBOARD", e->xkey.time);
        else if (ctrl && s == XK_u) box_cut(0, g_box.at);
        else if (!ctrl && !(e->xkey.state & Mod1Mask) && n > 0) box_add(b, n);
        box_draw();
    }
    return 1;
}
static void plat_ai_talk(Pet *p) { box_close(); box_open(p, NULL); }
static void plat_ai_confirm(const char *plan) { Pet *p = ai_pet(); if (p) { box_close(); box_open(p, plan); } }
static void plat_ai_settings(void) { g_ui_front++; open_studio(); }
