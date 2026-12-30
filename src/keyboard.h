/* Pet AI on a device with a keyboard on the screen: he types by jumping from key to key. The text itself goes into the text box as always
 * (plat_ai_type), so what stands there is right even where a key is not quite where we think it is. Included by ai.h.
 * The platform finds the keyboard: plat_ai_keys() answers with ai_keys(), and plat_key_flash() lights a key up. */
#pragma once
static void plat_ai_keys(void);
static void plat_key_flash(int x, int y, int w, int h);
static struct {
    int wait, got, numbers, x, y, w, h, n; unsigned t;
    struct { int c, x, y, w, h; } k[96];
    double fx, fy, tx, ty; int d, spin, to, tries, landed, kx, ky, kw, kh; unsigned at;       /* the hop he is in: from, to, how many ticks, and up to which letter it types */
} g_kb;
/* "R x y w h numbers" is where it is (numbers: 1 = it has a row of them, 2 = it is a wide one), "K code x y w h" one of its keys, if it tells. Nothing at all: no keyboard */
static void ai_keys(const char *s)
{
    int x, y, w, h, c; g_kb.n = 0;
    for (; s && *s; s += strcspn(s, "\n"), s += *s == '\n') {
        if (sscanf(s, "R\t%d\t%d\t%d\t%d\t%d", &x, &y, &w, &h, &c) == 5 && w > 60 && h > 40) { g_kb.x = x; g_kb.y = y; g_kb.w = w; g_kb.h = h; g_kb.numbers = c; g_kb.got = 1; }
        else if (g_kb.n < 96 && sscanf(s, "K\t%d\t%d\t%d\t%d\t%d", &c, &x, &y, &w, &h) == 5 && w > 3 && h > 3) { g_kb.k[g_kb.n].c = c; g_kb.k[g_kb.n].x = x; g_kb.k[g_kb.n].y = y; g_kb.k[g_kb.n].w = w; g_kb.k[g_kb.n].h = h; g_kb.n++; }
    }
}
/* the key for a letter: where the keyboard says it is, otherwise where it is on most of them */
static void kb_find(int c)
{
    static const char *const ROW[] = { "1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm" };
    if (c >= 'A' && c <= 'Z') c += 32;
    for (int i = 0; i < g_kb.n; i++) if (g_kb.k[i].c == c) { g_kb.kx = g_kb.k[i].x; g_kb.ky = g_kb.k[i].y; g_kb.kw = g_kb.k[i].w; g_kb.kh = g_kb.k[i].h; return; }
    int col = 0;
    if (g_kb.numbers & 2) {                              /* a wide one, with more keys around the letters */
        static const double IN[] = { 0.103, 0.143, 0.161, 0.2 }; const char *q = NULL; int r = 0, nr = g_kb.numbers & 1;
        for (; r < 4 && !q; r++) q = c > ' ' && c < 128 ? strchr(ROW[r], c) : NULL;
        if (q) { r--; col = (int)(q - ROW[r]); } else { r = 2; col = (c & 0x7fffffff) % 9; }
        double h = g_kb.h * (nr ? 0.145 : 0.175), y = nr ? 0.19 + 0.145 * r : 0.22 + 0.175 * (r ? r - 1 : 0);
        if (c == ' ') { g_kb.kx = (int)(g_kb.x + g_kb.w * 0.3); g_kb.kw = (int)(g_kb.w * 0.4); y = nr ? 0.775 : 0.744; }
        else { g_kb.kw = (int)(g_kb.w * 0.0805); g_kb.kx = (int)(g_kb.x + g_kb.w * (IN[r] + 0.0805 * col) - g_kb.kw / 2.0); }
        g_kb.kh = (int)h; g_kb.ky = (int)(g_kb.y + g_kb.h * y - h / 2); return;
    }
    int rows = g_kb.numbers ? 5 : 4, row = -1; double top = g_kb.h * 0.14, rh = (g_kb.h * (g_kb.numbers ? 0.97 : 0.93) - top) / rows, kw = g_kb.w / 10.0;
    for (int r = 0; r < 4 && c > ' ' && c < 128; r++) { const char *q = strchr(ROW[r], c); if (q) { row = r; col = (int)(q - ROW[r]); } }
    if (c == ' ') { g_kb.kx = (int)(g_kb.x + g_kb.w * 0.3); g_kb.kw = (int)(g_kb.w * 0.4); g_kb.ky = (int)(g_kb.y + top + rh * (rows - 1)); g_kb.kh = (int)rh; return; }
    if (row < 0) { row = 1 + (c & 0x7fffffff) % 3; col = (c & 0x7fffffff) % (row == 1 ? 10 : row == 2 ? 9 : 7); }        /* not on the first page: some other key will do */
    double in = row == 2 ? 0.5 : row == 3 ? 1.5 : 0;
    if (!g_kb.numbers) row = row ? row - 1 : 0;
    g_kb.kx = (int)(g_kb.x + (in + col) * kw); g_kb.kw = (int)kw; g_kb.ky = (int)(g_kb.y + top + row * rh); g_kb.kh = (int)rh;
}
static int kb_letter(const char *s)                      /* the character that starts there */
{
    const unsigned char *u = (const unsigned char *)s; int n = u[0] >= 0xF0 ? 3 : u[0] >= 0xE0 ? 2 : u[0] >= 0xC0 ? 1 : 0, c = n ? u[0] & (0x3F >> n) : u[0];
    for (int i = 1; i <= n && (u[i] & 0xC0) == 0x80; i++) c = c << 6 | (u[i] & 0x3F);
    return c;
}
/* which letters the next hop types, and the key he lands on for them */
static void kb_next(const char *text, int from)
{
    int n = (int)strlen(text), per = (n + 25) / 26, to = from + per; if (to > n) to = n;       /* at most 26 hops, however long it is */
    while (to < n && ((unsigned char)text[to] & 0xC0) == 0x80) to++;
    int last = to - 1; while (last > from && ((unsigned char)text[last] & 0xC0) == 0x80) last--;
    g_kb.to = to; kb_find(kb_letter(text + last));
    g_kb.tx = g_kb.kx + g_kb.kw / 2.0; g_kb.ty = g_kb.ky + g_kb.kh * 0.72;
}
/* 1 = all of it is typed */
static int kb_type(Pet *p, const char *text)
{
    int w = p->who, n = (int)strlen(text), on = g_aim[w].on == 2 && p->st == ST_CARRY; double H = stand_height(p);
    if (g_ai.tpos >= n) {                                /* a moment on the last key, and down */
        if (g_tick - g_kb.at < 14) return 0;
        p->angle = 0; ai_let_go(); return 1;
    }
    if (!on) {                                           /* on his way there, or he fell off */
        if (g_aim[w].on == 1 && p->st == ST_CARRY && g_tick - g_kb.at < 6u * TPS) return 0;
        g_kb.landed = 0;
        if (ai_free(p) && g_kb.tries < 4) { g_kb.tries++; g_kb.at = g_tick; kb_next(text, g_ai.tpos); if (aim_go(p, g_kb.tx, g_kb.ty, 1, g_kb.tries == 1 ? MV_FLIP : MV_LEAP)) return 0; }
        if (g_kb.tries < 4 && g_tick - g_kb.at < 6u * TPS) return 0;
        plat_ai_type(text + g_ai.tpos); g_ai.tpos = n; g_kb.at = g_tick; return 0;               /* he cannot get up there: the rest at once */
    }
    if (g_kb.landed) {                                   /* in the air between two keys */
        double u = (double)(g_tick - g_kb.at) / g_kb.d, far_ = hypot(g_kb.tx - g_kb.fx, g_kb.ty - g_kb.fy), up = 24 * p->s + far_ * 0.22;
        if (u < 1) {
            p->px = g_kb.fx + (g_kb.tx - g_kb.fx) * u; p->py = g_kb.fy + (g_kb.ty - g_kb.fy) * u - 4 * up * u * (1 - u);
            g_aim[w].pose = p->frame = u < 0.15 ? F_LAND : XF_LEAP; p->angle = g_kb.spin && u > 0.1 ? -u * 2 * M_PI * p->facing : 0;
            if (p->angle != 0) { p->px += H / 2 * sin(p->angle); p->py += H / 2 * (cos(p->angle) - 1); }
            return 0;
        }
    }
    p->angle = 0; p->px = g_kb.tx; p->py = g_kb.ty; g_aim[w].pose = p->frame = F_LAND;                /* tap */
    char part[604]; int k = g_kb.to - g_ai.tpos; memcpy(part, text + g_ai.tpos, (size_t)k); part[k] = 0; g_ai.tpos = g_kb.to;
    plat_key_flash(g_kb.kx, g_kb.ky, g_kb.kw, g_kb.kh);
    plat_ai_type(part);
    if (g_ai.phase != AP_DO) return 0;                   /* the text box is gone */
    g_kb.at = g_tick; g_kb.landed = 1; g_kb.tries = 0;
    if (g_ai.tpos >= n) return 0;
    g_kb.fx = g_kb.tx; g_kb.fy = g_kb.ty; kb_next(text, g_ai.tpos);
    double far_ = hypot(g_kb.tx - g_kb.fx, g_kb.ty - g_kb.fy);
    g_kb.d = (int)(clampd(0.17 + far_ / (3200 * p->s), 0.17, 0.4) * TPS + 0.5); g_kb.spin = far_ > 150 * p->s && rnd(0, 2) == 0;
    if (fabs(g_kb.tx - g_kb.fx) > 3) p->facing = g_kb.tx < g_kb.fx ? -1 : 1;
    if (g_kb.spin) say(p, L"parkour!", 30);
    return 0;
}
