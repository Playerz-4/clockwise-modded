/* Two and three monitors ("Friends go through to other monitors"), Clockwise's clock hand, one half of a friend in the hand, and what everybody says when somebody dies.
 * cc -g -O1 -w -fsanitize=address,undefined -fno-sanitize=shift,alignment -DCW_CURSOR_GRAB -Isrc tests/monitors_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm */
#define main test_core_main
#include "test_core.c"
#undef main
static void cursor_warp(int x, int y) { g_cx = x; g_cy = y; }
static int mouse_buttons(void) { return 0; }
static int bad, seen[4];
static double g_ac;
static void frame(void)
{
    int legacy = 0, refreshed = 0; g_ac += FRAME_DT * 1000.0;
    if (g_ac >= TICK_MS) { g_ac -= TICK_MS; legacy = 1; }
    if (legacy) { refreshed = (++g_tick % 2) == 0; if (refreshed) refresh_plats(); }
    g_st.next = g_tick + 1000; core_frame(legacy, refreshed);          /* (nobody goes round the screen by himself) */
}
#define OK(x) do { if (!(x)) { printf("FAIL %s line %d: %s\n", what, __LINE__, #x); bad++; } } while (0)
static const char *what = "";
static int on(Pet *p) { double x = mon_x(p), y = mon_y(p); for (int i = 0; i < g_nmons; i++) if (x >= g_mons[i][0] && x < g_mons[i][2] && y >= g_mons[i][1] && y < g_mons[i][3]) return i; return -1; }
static void mons(int n, const int (*m)[4]) { g_nmons = n; memcpy(g_mons, m, sizeof(int) * 4 * n); work_l = m[0][0]; work_t = m[0][1]; work_r = m[0][2]; work_b = m[0][3] - 40; }
static void put(Pet *q, double x) { if (q->uq) uq_end(q); end_inter(q); q->rb_on = q->limbs = 0; q->px = x; q->py = work_b; q->plat = 0; q->angle = q->vx = q->vy = q->hop = 0; q->mon_go = q->mon_up = 0; plat_pet_monitor(q); set_state(q, ST_STAND, 90); }
static int walk(Pet *p, int dir, int secs)              /* sent that way: the monitors he was on, as bits */
{
    int m = 0; for (int f = 0; f < 60 * secs; f++) { if (on_ground(p) && !p->uq && p->st != ST_WALK) { set_state(p, ST_WALK, 900); p->facing = dir; } frame(); int o = on(p); if (o >= 0) m |= 1 << o; else if (!p->rb_on) { printf("nowhere: %.0f %.0f\n", p->px, p->py); bad++; return m; } }
    return m;
}
static int throw_(Pet *p, double vx, double vy)
{
    int m = 0; for (int f = 0; f < 120 && !on_ground(p); f++) frame(); p->st = ST_STAND; force_ragdoll(p); for (int i = 0; i < p->nrb; i++) { p->rb[i].vx = vx; p->rb[i].vy = vy; }
    for (int f = 0; f < 60 * 4; f++) { frame(); int o = on(p); if (o >= 0) m |= 1 << o; }
    OK(on(p) >= 0 && fabs(p->px) < 1e5 && p->py <= p->work_b + 40 * p->s); return m;
}
int main(int ac, char **av)
{
    int part = ac > 1 ? atoi(av[1]) : -1; srand(5); mons(2, (const int[][4]){ { 0, 0, 1280, 800 }, { 1280, 0, 2560, 800 } }); nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = g_cy = 5; g_uq_hold_random = 1;
    for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
    static const int W[] = { WHO_TREY, WHO_VERITY, WHO_MACE, WHO_JUMPLINE, WHO_BURRITO };
    for (int k = 0; k < 5; k++) if (part < 0 || k == part) {
        spawn(W[k], NULL); Pet *p = &g_pets[W[k]]; mons(2, (const int[][4]){ { 0, 0, 1280, 800 }, { 1280, 0, 2560, 800 } }); for (int f = 0; f < 200; f++) frame();
        what = "off"; g_thru = 0; put(p, 1100); { int m = walk(p, 1, 8); if (m != 1) printf("m %d x %.0f st %d work %d..%d\n", m, p->px, p->st, p->work_l, p->work_r); OK(m == 1); } put(p, 1000); OK(throw_(p, 2500, -900) == 1);
        what = "walk"; handle_cmd(NULL, IDM_THRU); OK(g_thru); put(p, 1100); OK(walk(p, 1, 10) == 3 && on(p) == 1); OK(p->work_l == 1280);
        what = "walk back"; put(p, 1450); OK(walk(p, -1, 10) == 3 && on(p) == 0);
        what = "round"; put(p, 1000); for (int f = 0; f < 60 && !sc_free(p); f++) frame(); if (sc_free(p)) { OK(start_warp(p) && p->st == ST_WALK); int m = 0; for (int f = 0; f < 600; f++) { frame(); int o = on(p); if (o >= 0) m |= 1 << o; } OK(m & 2); }
        what = "throw"; put(p, 1000); OK(throw_(p, 2500, -900) & 2); put(p, 1500); OK(throw_(p, -2500, -900) & 1);
        what = "throw, but not that"; handle_cmd(NULL, IDM_THRUTHROW); OK(!g_thru_throw); put(p, 1000); { int m = throw_(p, 2500, -900); if (m != 1) printf("m %d x %.0f st %d\n", m, p->px, p->st); OK(m == 1); } handle_cmd(NULL, IDM_THRUTHROW); OK(g_thru_throw);
        what = "up"; mons(2, (const int[][4]){ { 0, 0, 1280, 800 }, { 0, -800, 1280, 0 } }); put(p, 600); OK(throw_(p, 60, -2900) == 3); put(p, 600); OK(throw_(p, 40, -900) == 1);
        what = "a lower one"; mons(2, (const int[][4]){ { 0, 0, 1280, 800 }, { 1280, 200, 2560, 1000 } }); put(p, 1100); OK(walk(p, 1, 10) == 3 && on(p) == 1); work_b = 960; put(p, 1450); work_b = 760; OK(walk(p, -1, 12) == 3);
        what = "carried"; mons(2, (const int[][4]){ { 0, 0, 1280, 800 }, { 1280, 0, 2560, 800 } }); put(p, 900); for (int f = 0; f < 60; f++) frame();
        p->down_x = (int)p->px; p->down_y = (int)(p->py - 50); g_cx = p->down_x; g_cy = p->down_y; p->pressed = 1; begin_drag(p); for (int f = 0; f < 90; f++) { g_cx += 10; g_cy = 300; frame(); } OK(on(p) == 1); OK(fabs(p->px - g_cx) < 160 * p->s); p->pressed = 0; end_drag(p); for (int f = 0; f < 300; f++) frame(); OK(on(p) == 1); g_cx = g_cy = 5;
        g_thru = 0; despawn(p);
    }
    g_nmons = 0; work_l = work_t = 0; work_r = SW; work_b = WORK_B;
    /* only the half that is held moves */
    static const int H[] = { WHO_TREY, WHO_VERITY, WHO_CICI, WHO_BREAD, WHO_BURRITO, WHO_RUDOLPH, WHO_JUMPLINE };
    if (part < 0 || part == 5) for (int k = 0; k < 7; k++) for (int half = 0; half < 2; half++) {
        what = CHARS[H[k]].name ? "half" : ""; spawn(H[k], NULL); Pet *p = &g_pets[H[k]]; for (int f = 0; f < 250; f++) frame(); put(p, 300); if (!cut_begin(p, M_PI / 2)) { OK(0); continue; } cut_rip(p, 1); if (!p->dead) go_down(p); for (int f = 0; f < 300; f++) frame(); OK(p->cut == 2);
        int bi = -1; double x0[RB_MAXB]; for (int i = 0; i < p->nrb; i++) { x0[i] = p->rb[i].x; if (cut_low(p, i) == half && bi < 0) bi = i; } if (bi < 0) { OK(0); continue; }
        p->down_x = (int)p->rb[bi].x; p->down_y = (int)p->rb[bi].y; g_cx = p->down_x; g_cy = p->down_y; p->pressed = 1; begin_drag(p); for (int f = 0; f < 150; f++) { if (f < 100) { g_cx += 6; if (g_cy > 300) g_cy -= 6; } frame(); }
        if (p->st != ST_DRAG) { OK(0); continue; } int other = cut_low(p, p->pin.body) != half;
        for (int i = 0; i < p->nrb; i++) if ((cut_low(p, i) == half) != other) { if (p->rb[i].x <= x0[i] + 200) printf("%ls half %d body %d of %d: %.0f to %.0f, cursor %d pin %d\n", CHARS[p->who].name, half, i, p->nrb, x0[i], p->rb[i].x, g_cx, p->pin.body); OK(p->rb[i].x > x0[i] + 200); } else OK(fabs(p->rb[i].x - x0[i]) < 60);
        p->pressed = 0; end_drag(p); for (int f = 0; f < 200; f++) frame(); OK(p->dead && p->cut == 2); handle_cmd(NULL, IDM_REVIVE_ALL); for (int f = 0; f < 300; f++) frame(); OK(!p->dead && !p->cut); g_cx = g_cy = 5; despawn(p);
    }
    /* the clock hand */
    if (part >= 0 && part < 6) { printf("monitors %d: %d bad\n", part, bad); return bad != 0; }
    what = "kill"; spawn(WHO_CLOCKWISE, NULL); spawn(WHO_TREY, NULL); spawn(WHO_VERITY, NULL); Pet *c = &g_pets[WHO_CLOCKWISE], *t = &g_pets[WHO_TREY], *v = &g_pets[WHO_VERITY]; for (int f = 0; f < 250; f++) frame();
    OK(!g_kill && sp_kind(c) != SPK_KILL && !kill_begin(c, -1)); handle_cmd(NULL, IDM_KILL); OK(g_kill && sp_kind(c) == SPK_KILL);
    put(c, 200); put(t, 700); put(v, 1100); handle_cmd(c, IDM_KILLNOW); OK(c->uq == UQ_KILL); for (int f = 0; f < 60 * 14 && !t->dead; f++) { if (t->st == ST_STAND) t->st_dur = 900; frame(); } OK(t->dead && t->nwounds > 0 && !v->dead); OK(g_weapon != GUN_KNIFE); for (int f = 0; f < 60 * 20; f++) frame(); OK(t->dead && !c->uq);
    { int w[2] = { WHO_TREY, WHO_VERITY }; handle_cmd(NULL, IDM_REVIVE_ALL); for (int f = 0; f < 400; f++) frame(); put(c, 200); put(t, 700); put(v, 1000); OK(sp_start(c, w, 2)); for (int f = 0; f < 60 * 90 && g_sp.on; f++) frame(); OK(t->dead && v->dead && !c->dead); }
    /* a line for every death, for everybody, that no other pair has */
    what = "deaths"; static wchar_t all[WHO_CUSTOM0 * WHO_CUSTOM0][200]; int n = 0;
    for (int a = 0; a < WHO_CUSTOM0; a++) for (int b = 0; b < WHO_CUSTOM0; b++) if (a != b) for (int i = 0; i < 12; i++) { Pet x, y; memset(&x, 0, sizeof x); memset(&y, 0, sizeof y); x.who = a; y.who = b; wchar_t s[200]; const wchar_t *l = death_line(&x, &y, s, 200); size_t len = l ? wcslen(l) : 0; if (len < 2 || len > 110 || wcschr(l, '@') || wcschr(l, '#')) { printf("%d %d: %ls\n", a, b, l ? l : L"(none)"); bad++; } if (l == s && !i) { wcscpy(all[n++], s); if (rand() % 90 == 0) printf("  %ls about %ls: %ls\n", CHARS[a].name, CHARS[b].name, s); } }
    for (int i = 0; i < n; i++) for (int j = 0; j < i; j++) if (!wcscmp(all[i], all[j]) && bad < 20) { printf("twice: %ls\n", all[i]); bad++; }
    printf("monitors: %d bad\n", bad); return bad != 0;
}
