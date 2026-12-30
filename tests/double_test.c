/* Double jumps (two together, one off the other's back), the ways to a button, and pets thrown at ones that hang.
 * cc -O2 -Isrc tests/double_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm -o /tmp/dt && /tmp/dt [folder for pictures] */
#define main test_core_main
#include "test_core.c"
#undef main
static int mouse_buttons(void) { return 0; }
static void cursor_warp(int x, int y) { }
static int bad;
static void picture(const char *dir, const char *what, int k)
{
    char fn[600]; snprintf(fn, sizeof fn, "%s/%s%02d.ppm", dir, what, k); compose();
    FILE *f = fopen(fn, "wb"); if (!f) return;
    fprintf(f, "P6 %d %d 255\n", SW, SH);
    for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) { uint32_t c = fb[y][x]; fputc(c >> 16, f); fputc(c >> 8 & 255, f); fputc(c & 255, f); }
    fclose(f);
}
static void frame(void)
{
    static double ac; int legacy = 0, refreshed = 0;
    ac += FRAME_DT * 1000.0;
    if (ac >= TICK_MS) { ac -= TICK_MS; legacy = 1; }
    if (legacy) { refreshed = (++g_tick % 2) == 0; if (refreshed) refresh_plats(); }
    core_frame(legacy, refreshed);
}
static void clear(void) { for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) { g_aim[i].on = 0; if (g_pets[i].uq) uq_end(&g_pets[i]); despawn(&g_pets[i]); } }
static Pet *put(int who, double x)
{
    spawn(who, NULL); for (int f = 0; f < 200; f++) frame();
    Pet *p = P(who); if (p->uq) uq_end(p);
    p->rb_on = 0; p->limbs = 0; p->angle = 0; p->hop = 0; p->px = x; p->plat = 0; p->py = WORK_B - frame_low(p, F_STAND); set_state(p, ST_STAND, 4000);
    return p;
}
static void stay(Pet *p, double x) { p->px = x; p->plat = 0; p->py = WORK_B - frame_low(p, F_STAND); p->rb_on = 0; p->limbs = 0; p->angle = 0; set_state(p, ST_STAND, 4000); }
int main(int c, char **v)
{
    const char *dir = c > 1 ? v[1] : "/nonexistent";
    srand(5); work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = 5; g_cy = 5; g_uq_hold_random = 1;
    /* 1: every pet as the one who jumps twice, with every sort of friend below, to low and high buttons on both sides */
    static const int FR[] = { WHO_CLOCKWISE, WHO_BRANDON, WHO_BURRITO, WHO_OCTAGON };
    int n = 0; double worst = 0, apart = 0;
    for (int w = 0; w < WHO_COUNT; w++) for (int k = 0; k < 4; k++) {
        int fr = FR[(k + w) % 4]; if (!who_exists(w) || fr == w) continue;
        clear(); Pet *a = put(w, 600), *b = put(fr, 680); stay(a, 600); stay(b, 680);
        double x = k & 1 ? 240 : 1040, y = WORK_B - (k & 2 ? 480 : 250);
        if (!aim_double(a, b, x, y, 0, 0)) { printf("no double %d %d\n", w, fr); bad++; continue; }
        int f = 0, touched = 0;
        for (; f < 600 && !g_aim[w].hit; f++) {
            frame();
            if (w == WHO_TREY && f % 12 == 0) picture(dir, k ? k == 1 ? "b" : k == 2 ? "c" : "d" : "a", f / 12);
            if (g_aim[w].on && g_aim[w].i == 3) { touched++; apart = fmax(apart, fabs((a->py + frame_low(a, F_STAND)) - (b->py + frame_low(b, F_STAND) - stand_height(b) * 0.86))); if (b->st != ST_CARRY) { printf("nobody below %d %d\n", w, fr); bad++; break; } }
        }
        double hx, hy; int xf = a->frame - F_COUNT;
        if (!g_aim[w].hit || !touched || xf < 0) { printf("never there %d %d\n", w, fr); bad++; continue; }
        need_frame(a, a->facing > 0, a->frame); sprite_to_world(a, a->xhand[a->facing > 0][xf][0], a->xhand[a->facing > 0][xf][1], &hx, &hy);
        n++; worst = fmax(worst, hypot(hx - x, hy - y));
        for (f = 0; f < 900 && (g_aim[w].on || g_aim[fr].on); f++) frame();
        if (g_aim[w].on || g_aim[fr].on) { printf("stuck %d %d\n", w, fr); bad++; }
        for (f = 0; f < 400 && b->st == ST_CARRY; f++) frame();
        if (b->st == ST_CARRY || a->st == ST_CARRY) { printf("does not stop %d %d\n", w, fr); bad++; }
    }
    if (worst > 3 || apart > 6) bad++;
    printf("%d double jumps, the finger %.1f px off at most, feet and head %.1f px apart\n", n, worst, apart);
    /* 2: just for fun; the friend and he are themselves again after it */
    for (int k = 0; k < 6; k++) {
        clear(); Pet *a = put(WHO_TREY, 300 + 130 * k), *b = put(WHO_RFM, 380 + 130 * k); stay(a, 300 + 130 * k); stay(b, 380 + 130 * k);
        if (!aim_double_fun(a, b)) { printf("no fun %d\n", k); bad++; continue; }
        int f = 0; for (; f < 1200 && (g_aim[a->who].on || g_aim[b->who].on || a->st == ST_CARRY || b->st == ST_CARRY); f++) frame();
        if (f >= 1200) { printf("fun never ends %d\n", k); bad++; }
    }
    /* 3: nobody shoots across the screen on the way to a button */
    { double quick = 0; int qm = 0;
      for (int m = 0; m < MV_COUNT; m++) { if (m == MV_ZOOM || m == MV_SKYDIVE) continue;      /* (the first is that, and only when asked for; the second leaves at the top and comes in again somewhere else) */
        clear(); Pet *a = put(WHO_TREY, 200); stay(a, 200); a->work_r = SW; double px = a->px, py = a->py;
        aim_go(a, SW - 90, 120, 0, m); for (int f = 0; f < 900 && g_aim[a->who].on && !g_aim[a->who].hit; f++) { frame(); double d = hypot(a->px - px, a->py - py) / FRAME_DT; if (d > quick) { quick = d; qm = m; } px = a->px; py = a->py; } }
      printf("the fastest way: %.0f px/s (move %d)\n", quick, qm); if (quick > 6000) bad++; }
    /* 4: thrown at somebody who hangs from a window, or from a friend at the top of the screen */
    for (int kind = 0; kind < 3; kind++) {                /* the top of the screen, a window, a chain of friends */
        int fell = 0, tried = 0; nwins = kind == 1 ? 2 : 0; refresh_plats();
        for (int k = 0; k < 10; k++) {
            clear(); Pet *a = put(WHO_TREY, 640), *b = put(WHO_BRANDON, 200), *e = NULL, *g = NULL;
            if (kind == 2) {
                e = put(WHO_RFM, 700); g = put(WHO_KAI, 560); stay(e, 700); stay(g, 560); stay(a, 640); b->uq = 1;
                memset(&g_tw, 0, sizeof g_tw); g_tw.next = 1u << 30; if (!start_tower(TW_HANG)) { printf("no chain\n"); bad++; b->uq = 0; continue; }
                b->uq = 0; for (int f = 0; f < 3000 && g_tw.kind && g_tw.step < g_tw.n; f++) { stay(b, 60); frame(); }
                a = P(g_tw.m[g_tw.n - 1]); if (!puppet_of(a->who, PUP_TOWER)) { printf("chain not up\n"); continue; }
            } else {
                double x = kind ? 1000 : 640, y = kind ? wins[1].y1 : 0;
                rb_begin_body(a, F_FALL0, x, y + stand_height(a) * 1.3, 0, 0, 0, 0); limbs_begin(a); set_state(a, ST_FALL, 0);
                if (!scripted_grab(a, kind ? wins[1].id : CEIL_WIN, 0, x, y)) { printf("no grab\n"); continue; }
                a->wh_dur = 60; for (int f = 0; f < 50; f++) { stay(b, 60); frame(); }
                if (a->st != ST_WHANG) { printf("does not hang (%d)\n", a->st); continue; }
            }
            if (k > 7) b->was_thrown = 0;
            tried++; int was = a->st;
            double tx = kind == 2 ? a->px : a->rb[0].x, ty = kind == 2 ? a->py - stand_height(a) * 0.3 : a->rb[0].y + stand_height(b) * 0.4, sg = k & 1 ? 1 : -1;
            rb_begin_body(b, F_FALL0, tx + sg * 190, ty, 0, -sg * (800 + 120 * k), -80, 3); limbs_begin(b); set_state(b, ST_RAGDOLL, 0); b->was_thrown = 1; b->plat = 0;
            int f = 0; for (; f < 80 && a->st == was; f++) { if (k == 3 && f % 4 == 0) picture(dir, kind == 0 ? "h" : kind == 1 ? "i" : "j", f / 4); frame(); }
            if (a->st != was) { fell++; if (k == 3) for (int q = 0; q < 6; q++) { for (int z = 0; z < 8; z++) frame(); picture(dir, kind == 0 ? "h" : kind == 1 ? "i" : "j", 20 + q); } }
            for (f = 0; f < 1300 && a->rb_on; f++) frame();        /* (somebody who lies on top of somebody may take 20 s) */
            if (a->rb_on && !hangs(a)) { printf("does not get up (%d)\n", a->st); bad++; }
        }
        printf("%s: %d of %d knocked down\n", kind == 0 ? "top of the screen" : kind == 1 ? "window" : "chain", fell, tried); if (tried < 6 || fell < tried - 2) bad++;        /* (one who swings aside is missed) */
    }
    printf("%d bad\n", bad); return bad != 0;
}
