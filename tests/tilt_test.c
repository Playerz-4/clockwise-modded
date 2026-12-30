/* Gravity that follows the device (src/tilt.h), with made-up accelerometer readings.
 * cc -O2 -Isrc tests/tilt_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm -o /tmp/tt && /tmp/tt [seed] */
#define CW_TILT 1
#define main test_core_main
#include "test_core.c"
#undef main
static int g_side, g_ww, g_wh, g_bad;
static double g_now, g_ac;
static void plat_side(int side, int w, int h) { g_side = side; g_ww = mon_w = w; g_wh = mon_h = h; }
static void plat_tilt(int on) { (void)on; }
static double g_ax, g_ay;
static void run(double sec, double ax, double ay, double shake)
{
    g_ax = ax; g_ay = ay;
    for (int i = 0; i < sec * 60; i++) {
        g_now += 1 / 60.0;
        tilt_sense(ax + shake * sin(g_now * 2 * M_PI * 4), ay, g_now);
        int legacy = 0, refreshed = 0; g_ac += FRAME_DT * 1000.0;
        if (g_ac >= TICK_MS) { g_ac -= TICK_MS; legacy = 1; }
        if (legacy) { refreshed = (++g_tick % 2) == 0; if (refreshed) refresh_plats(); }
        work_l = work_t = 0; work_r = g_ww; work_b = g_wh;
        core_frame(legacy, refreshed);
    }
}
static int count(int st) { int n = 0; for (int i = 0; i < WHO_COUNT; i++) n += g_pets[i].alive && (st < 0 || (st == 99 ? on_ground(&g_pets[i]) : (int)g_pets[i].st == st)); return n; }
static int up(void) { return count(-1) - count(ST_RAGDOLL); }       /* (some begin a pyramid as soon as they stand) */
static int out1(void) { int n = 0; for (int i = 0; i < WHO_COUNT; i++) { Pet *p = &g_pets[i]; if (p->alive && (!(p->px > -80 && p->px < g_ww + 80) || !(p->py > -120 && p->py < g_wh + 90))) { printf("   %d out at %.0f,%.0f in %dx%d\n", i, p->px, p->py, g_ww, g_wh); n++; } } return n; }
/* somebody whirled round in a stunt may swing over the edge for a moment: once it is over they have to be back */
static int out(void) { for (int k = 0; k < 12 && count(ST_BRIDGE) && out1(); k++) run(0.5, g_ax, g_ay, 0); return out1(); }
static void why(void) { for (int i = 0; i < 6; i++) { Pet *p = &g_pets[i]; printf("   %d st=%s limbs=%d pt=%.1f rest=%.2f speed=%.0f at %.0f,%.0f uq=%d g=%.2f,%.2f limp=%d thrown=%d\n", i, st_names[p->st], p->limbs, p->pt, p->rest_t, limb_speed(p), p->px, p->py, p->uq, g_tl.wx, g_tl.wy, g_tl.limp, p->was_thrown); } }
static int up3(void) { for (int k = 0; k < 6 && up() < 3; k++) run(2, g_ax, g_ay, 0); return up() >= 3; }        /* (they knock each other over as well) */
static void check(const char *what, int ok) { printf("%s  %-62s side %d, %d limp, %d on their feet\n", ok ? "ok  " : "FAIL", what, g_side, count(ST_RAGDOLL), count(99)); g_bad += !ok; if (!ok) why(); }
static void where(double *x, double *y) { for (int i = 0; i < 6; i++) { double a, b, c, d; Pet *p = &g_pets[i]; if (p->rb_on) body_box(p, &a, &b, &c, &d); else { a = c = p->px; b = d = p->py - 40; } double wx = (a + c) / 2 - g_ww / 2.0, wy = (b + d) / 2 - g_wh / 2.0; for (int s = 0; s < g_side; s++) { double t = wx; wx = wy; wy = -t; } x[i] = wx; y[i] = wy; } }
int main(int argc, char **argv)
{
    int seed = argc > 1 ? atoi(argv[1]) : 5;
    srand(seed); nwins = 0; work_r = 800; work_b = 1200; core_init(); g_size = SIZE_TINY; bl_init(&g_blood, SW, WORK_B, 1.0f); g_cx = g_cy = -9999;
    tilt_screen(800, 1200, 0); refresh_plats();
    for (int i = 0; i < 6; i++) spawn(i, NULL);
    run(6, 0, 9.8, 0); check("off: nothing happens", g_side == 0 && (count(ST_RAGDOLL) <= 2 || up3()));
    run(2, 9.8, 0, 20); check("off: turned and shaken, still nothing", g_side == 0);
    run(5, 0, 9.8, 0);
    tilt_set(1); run(3, 0, 9.8, 0); check("on, held upright: they just walk about", g_side == 0 && up3());
    run(2, 2, 9.6, 0); check("a little crooked: nothing", g_side == 0 && up3());
    { double L[3][2] = { { 3.3, 9.2 }, { -3.3, 9.2 }, { 2, 2.8 } }; const char *N[3] = { "tilted 20 degrees: they slide to the left", "   and to the right", "held almost flat, one side 12 degrees lower: they slide too" };
      for (int k = 0; k < 3; k++) { run(3, L[k][0], L[k][1], 0); int n = 0; for (int i = 0; i < 6; i++) n += L[k][0] > 0 ? g_pets[i].px < 300 : g_pets[i].px > 500; printf("      %d of 6 there\n", n); check(N[k], g_side == 0 && count(ST_RAGDOLL) == 6 && n >= 5 && !out()); } }
    run(6, 0, 9.8, 0); check("straight again: they get up", up3() && !out());
    run(2, 6.5, 7.3, 0); check("tilted 42 degrees: all limp, same floor", g_side == 0 && count(ST_RAGDOLL) == 6 && !out());
    { int left = 0; for (int i = 0; i < 6; i++) left += g_pets[i].px < 400; check("   and they slid to the low (left) side", left == 6); }
    run(6, 0, 9.8, 0); check("straight again: back on their feet", up3() && !out());
    double x0[6], y0[6], x1[6], y1[6]; where(x0, y0);
    double far_ = 0; int turned = 0;
    for (int i = 0; i < 60 && !turned; i++) { where(x0, y0); run(1 / 60.0, 9.8, 0.3, 0); turned = g_side != 0; }
    where(x1, y1); for (int i = 0; i < 6; i++) far_ = fmax(far_, hypot(x1[i] - x0[i], y1[i] - y0[i]));
    printf("      moved %.0f px on the glass at the turn\n", far_);
    check("on its left side: that edge is the floor, nobody jumps", turned && g_side == 3 && g_ww == 1200 && far_ < 70);
    run(8, 9.8, 0.3, 0); check("   they fell there and stand on it", up3() && !out());
    where(x0, y0); tilt_screen(1200, 800, 1); where(x1, y1); check("the system turns its picture: nobody notices", g_side == 0 && g_ww == 1200 && up3());
    run(1, 9.8, 0.3, 0); tilt_screen(800, 1200, 0); run(6, 0, 9.8, 0); check("back upright", g_side == 0 && g_ww == 800 && up3() && !out());
    run(6, 0, -9.8, 0); check("upside down", g_side == 2 && !out()); run(6, -9.8, 0, 0); check("on its right side", g_side == 1 && !out()); run(6, 0, 9.8, 0);
    run(1.5, 0, 9.8, 22); check("shaken: everybody flies", count(ST_RAGDOLL) >= 5 && g_side == 0 && !out());
    run(6, 0, 9.8, 0); check("calm: they get up", up3());
    run(3, 0.5, 0.4, 0); check("flat on the table: they stay as they are", g_side == 0 && (count(ST_RAGDOLL) <= 2 || up3()));
    tilt_screen(1200, 800, 1); run(6, 0.5, 0.4, 0); check("   the picture turns there: its bottom is the floor", g_side == 0 && g_ww == 1200 && !out());
    tilt_screen(800, 1200, 0); run(5, 9.8, 0, 0); tilt_set(0); check("switched off on its side: back to the bottom of the screen", g_side == 0 && g_ww == 800); run(5, 9.8, 0, 0); check("   and they get up", up3() && !out());
    tilt_set(1);
    for (int i = 0; i < 80; i++) { double a = rnd(0, 628) / 100.0, m = rnd(0, 10); run(0.1 * rnd(1, 12), m * cos(a), m * sin(a), rnd(0, 4) ? 0 : 25); if (!rnd(0, 5)) { int r = rnd(0, 3); tilt_screen(r & 1 ? 1200 : 800, r & 1 ? 800 : 1200, r); } if (!rnd(0, 30)) tilt_set(!g_tilt_on); int w = rnd(0, 5); if (!g_pets[w].alive) spawn(w, NULL); else if (!rnd(0, 3) && uq_free(&g_pets[w])) start_unique(&g_pets[w]); else if (!rnd(0, 9)) start_gang(GX_CATCH, -1); run(0.3, 0, 9.8, 0); if (out()) { g_bad++; break; } }
    check("a long time of being thrown about at random", !g_bad);
    /* Trey and Brandon */
    tilt_set(0); run(3, 0, 9.8, 0);
    if (!P(WHO_TREY)->alive) spawn(WHO_TREY, NULL); if (!P(WHO_BRANDON)->alive) spawn(WHO_BRANDON, NULL); run(5, 0, 9.8, 0);
    int flew = 0; for (int i = 0; i < 1600 && !flew; i++) { if (i % 40 == 39) run(8, 0, 9.8, 0); start_unique(P(WHO_TREY)); run(0.5, 0, 9.8, 0); flew = P(WHO_BRANDON)->rb_on && fabs(P(WHO_BRANDON)->vx) > 300; }
    check("Trey lasers Brandon and he flies", flew);
    return g_bad != 0;
}
