/* hold.h - keys and the mouse button held down, several at once, each by a pet of its own; and jobs that go on until somebody is picked up. Part of ai.h */
#define HOLD_MOST 24
static const char *const HOLD_NAME[] = { "enter", "tab", "escape", "backspace", "space", "up", "down", "left", "right", "pageup", "pagedown", "delete", "shift", "ctrl" };
static struct { int n; struct { char k[12]; int from, len, st, who; } c[AI_ACTS][HOLD_MOST]; int cn[AI_ACTS]; int mouse; } g_hold;      /* st: 0 not yet, 1 down, 2 let go; from, len: ms */
static void ai_unhold(void)                              /* nothing stays pressed, whatever happened */
{
    for (int i = 0; i < g_hold.n; i++) for (int k = 0; k < g_hold.cn[i]; k++) if (g_hold.c[i][k].st == 1) { plat_ai_hold(g_hold.c[i][k].k, 0); g_hold.c[i][k].st = 2; }
    if (g_hold.mouse) { g_hold.mouse = 0; plat_ai_pen(PEN_UP, g_ai.at_x, g_ai.at_y); }
}
static int hold_key(const char *s, size_t n, char *o)    /* a key that can be held: a letter, a digit, or one of the names */
{
    static const struct { const char *a, *b; } ALSO[] = { { "return", "enter" }, { "esc", "escape" }, { "spacebar", "space" }, { "arrowup", "up" }, { "arrowdown", "down" }, { "arrowleft", "left" }, { "arrowright", "right" }, { "control", "ctrl" } };
    char t[16]; size_t m = 0; for (size_t i = 0; i < n; i++) { char c = s[i]; if (c == ' ' && n > 1) continue; if (c >= 'A' && c <= 'Z') c += 32; if (m < 11) t[m++] = c; else return 0; }
    t[m] = 0; if (!strcmp(t, " ")) strcpy(t, "space");
    for (size_t i = 0; i < sizeof ALSO / sizeof *ALSO; i++) if (!strcmp(t, ALSO[i].a)) strcpy(t, ALSO[i].b);
    int ok = m == 1 && ((t[0] >= 'a' && t[0] <= 'z') || (t[0] >= '0' && t[0] <= '9'));
    for (size_t i = 0; i < sizeof HOLD_NAME / sizeof *HOLD_NAME; i++) if (!strcmp(t, HOLD_NAME[i])) ok = 1;
    if (ok) strcpy(o, t);
    return ok;
}
static void hold_add(int i, const char *s, double from, double len)      /* "w" or "w+space" */
{
    while (*s) {
        size_t n = strcspn(s, "+"); char k[12];
        if (n && g_hold.cn[i] < HOLD_MOST && hold_key(s, n, k)) { int c = g_hold.cn[i]++; strcpy(g_hold.c[i][c].k, k); g_hold.c[i][c].from = (int)(clampd(from, 0, 30) * 1000); g_hold.c[i][c].len = (int)(clampd(len, 0.05, 30) * 1000); g_hold.c[i][c].st = 0; g_hold.c[i][c].who = -1; }
        s += n + (s[n] == '+');
    }
}
static int hold_read(JsV a, int i)                       /* {"keys":["w",["space",1,0.2]],"for":3}: how many keys */
{
    char t[64]; double len = js_num(js_get(a, "for"), 0.5); JsV l = js_get(a, "keys"), e; if (!l) l = js_get(a, "key");
    g_hold.cn[i] = 0; if (i >= g_hold.n) g_hold.n = i + 1;
    l = js_ws(l); if (!l) return 0;
    if (*l != '[') { if (js_str(l, t, sizeof t)) hold_add(i, t, 0, len); }
    else for (int q = 0; q < HOLD_MOST && (e = js_at(l, q)) != NULL; q++) {
        e = js_ws(e);
        if (e && *e == '[') { if (js_str(js_at(e, 0), t, sizeof t)) hold_add(i, t, js_num(js_at(e, 1), 0), js_num(js_at(e, 2), len)); }
        else if (js_str(e, t, sizeof t)) hold_add(i, t, 0, len);
    }
    /* ctrl is for crouching: together with a letter it would close, save or copy something */
    int plain = 0, n = 0; for (int k = 0; k < g_hold.cn[i]; k++) { const char *k_ = g_hold.c[i][k].k; if (strlen(k_) == 1 || !strcmp(k_, "tab") || !strcmp(k_, "escape") || !strcmp(k_, "enter") || !strcmp(k_, "delete") || !strcmp(k_, "backspace") || !strncmp(k_, "page", 4)) plain = 1; }
    for (int k = 0; k < g_hold.cn[i]; k++) if (!plain || strcmp(g_hold.c[i][k].k, "ctrl")) g_hold.c[i][n++] = g_hold.c[i][k];
    return g_hold.cn[i] = n;
}
static void hold_words(UiStr *u, int a)
{
    for (int k = 0; k < g_hold.cn[a]; k++) {
        ui_add(u, "%s%s for %.3g s", k ? ", " : "Hold ", g_hold.c[a][k].k, g_hold.c[a][k].len / 1000.0);
        if (g_hold.c[a][k].from) ui_add(u, " after %.3g s", g_hold.c[a][k].from / 1000.0);
    }
    if (g_ai.act[a].w) { ui_add(u, g_hold.cn[a] ? ", and the mouse button " : "Hold the mouse button "); if (g_ai.act[a].t[0]) { ui_add(u, "on "); ui_u8str(u, g_ai.act[a].t); } else ui_add(u, "at %d, %d", g_ai.act[a].x, g_ai.act[a].y); ui_add(u, " for %.3g s", g_ai.act[a].times / 1000.0); }
}
/* ---- a job that goes on */
static unsigned ai_place(void)                           /* which program, and which web site, is in front */
{
    unsigned h = 2166136261u ^ (unsigned)g_ai_app; const char *c = g_ai.page[0] ? g_ai.page : g_ai_app ? "" : g_ai.nwin ? g_ai.win[0] : "";
    for (; *c && !(g_ai.page[0] && *c == '/'); c++) h = (h ^ (unsigned char)*c) * 16777619u;
    return h | 1;
}
static void ai_pause(int ticks) { ai_unhold(); ai_let_go(); g_ai.phase = AP_DO; g_ai.nact = g_ai.at = g_ai.sub = g_ai.screened = 0; g_ai.t0 = g_tick; g_ai.wake = g_tick + (unsigned)ticks; }
static void ai_lost(Pet *p)                              /* the user went to another window: nothing is pressed there. They wait */
{
    ai_unhold();
    if (!g_ai.keep) { snprintf(g_ai.note, sizeof g_ai.note, "Let go of the keys: another window came to the front."); ai_end(); return; }
    if (!g_ai.away) { g_ai.away = 1; ai_say(p, "i'll wait till you're back in there"); }
    ai_pause(4 * TPS);
}
static int ai_elsewhere(void)                            /* before asking: still not back? */
{
    unsigned now = ai_place();
    if (g_ai.keep && g_ai.away && now != g_ai.home) { ai_pause(4 * TPS); return 1; }
    g_ai.away = 0; g_ai.home = now; return 0;
}
static int ai_granted(void)                              /* allowed once for as long as it goes on: keys and clicks, in the same program. Everything else is asked about again */
{
    if (!g_ai.keep || !g_ai.grant || g_ai.grant != g_ai.home) return 0;
    for (int i = 0; i < g_ai.nact; i++) { int k = g_ai.act[i].kind; if (k > AA_WINDOW || k == AA_CLICK || k == AA_HOLD) continue;
        if (k != AA_KEY) return 0;
        for (int e = 1; e <= AI_EDITS; e++) if (!strcmp(g_ai.act[i].t, AI_KEYS[sizeof AI_KEYS / sizeof *AI_KEYS - e])) return 0; }
    return 1;
}
static int ai_stopped(void)                              /* somebody of them was picked up: that is the end of it, at once */
{
    if (!g_ai.keep) return 0;
    for (int i = 0; i < WHO_COUNT; i++) if ((i == g_ai.who || crew_has(&g_ai.crew, i)) && g_pets[i].alive && (g_pets[i].pressed || g_pets[i].dragging)) {
        ai_logged(0, g_ai.who, "(stopped: you picked them up)"); ai_end(); g_ai.ntalk = g_ai.talki = 0; ai_say(&g_pets[i], "okay okay, stopping!"); return 1;
    }
    return 0;
}
