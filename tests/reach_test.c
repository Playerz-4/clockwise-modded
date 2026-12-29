/* Every action, start to end: is anything a pet draws round itself cut off by the edge of its own picture?
 * cc -O2 -Isrc tests/props_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm -o /tmp/pt && /tmp/pt [folder for pictures] */
#define main test_core_main
#include "test_core.c"
#undef main
static int mouse_buttons(void) { return 0; }
static void cursor_warp(int x, int y) { }
static int gx, gy;
static void picture(const char *dir, const char *what, int k)
{
    char fn[600]; snprintf(fn, sizeof fn, "%s/%s%d.ppm", dir, what, k); compose(); for (int q = -5; q <= 5; q++) { int a = gx + q, b = gy + q; if (gy >= 0 && gy < SH && a >= 0 && a < SW) fb[gy][a] = 0xff3030; if (gx >= 0 && gx < SW && b >= 0 && b < SH) fb[b][gx] = 0xff3030; }
    FILE *f = fopen(fn, "wb"); if (!f) return;
    fprintf(f, "P6 %d %d 255\n", SW, SH);
    for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) { uint32_t c = fb[y][x]; fputc(c >> 16, f); fputc(c >> 8 & 255, f); fputc(c & 255, f); }
    fclose(f);
}
static double g_ac;
static void frame(void)
{
    int legacy = 0, refreshed = 0;
    g_ac += FRAME_DT * 1000.0;
    if (g_ac >= TICK_MS) { g_ac -= TICK_MS; legacy = 1; }
    if (legacy) { refreshed = (++g_tick % 2) == 0; if (refreshed) refresh_plats(); }
    core_frame(legacy, refreshed);
}
int main(int c, char **v){ srand(3); work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = 5; g_cy = 5;
 static const int who[] = { WHO_CLOCKWISE, WHO_TREY, WHO_BRANDON, WHO_SKULL, WHO_BURRITO, WHO_OCTAGON, WHO_ELENA, WHO_KAI }; double worst = 0; int n = 0, bad = 0;
 for (int w = 0; w < 8; w++) for (int h = 0; h < 6; h++) for (int m = 0; m < MV_COUNT; m += (w > 1 ? 5 : 1)) {
  for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) { g_aim[i].on = 0; if (g_pets[i].uq) uq_end(&g_pets[i]); despawn(&g_pets[i]); }
  spawn(who[w], NULL); for (int f = 0; f < 200; f++) frame(); Pet *p = P(who[w]); if (p->uq) uq_end(p); p->rb_on = 0; p->limbs = 0; p->angle = 0; p->hop = 0; p->px = 640; p->plat = 0; p->py = WORK_B - frame_low(p, F_STAND); set_state(p, ST_STAND, 400);
  static const int up[] = { -18, 14, 60, 95, 220, 420 }; gx = (h & 1) ? 300 + 10 * m : 980 - 9 * m; if (h == 4 && m == 1) gx = 8; if (h == 4 && m == 2) gx = SW - 8; gy = WORK_B - up[h];
  if (!aim_go(p, gx, gy, 0, m)) { printf("no go %d %d\n", who[w], m); bad++; continue; }
  int f = 0; for (; f < 900 && g_aim[p->who].on == 1 && !g_aim[p->who].hit; f++) frame();
  double x, y; need_frame(p, p->facing > 0, p->frame); int xf = p->frame - F_COUNT; if (!g_aim[p->who].hit || xf < 0) { printf("never hit who %d h %d mv %d frame %d\n", who[w], h, m, p->frame); bad++; continue; }
  sprite_to_world(p, p->xhand[p->facing > 0][xf][0], p->xhand[p->facing > 0][xf][1], &x, &y); double e = hypot(x - gx, y - gy); n++; if (e > worst) worst = e; if (e > 3) { bad++; printf("off %.1f who %d h %d mv %d\n", e, who[w], h, m); }
  if (m == 0) { char nm[20]; snprintf(nm, 20, "w%dh%d_", w, h); picture(v[1], nm, 0); FILE *q = fopen("/dev/null", "w"); fclose(q); char cm[400]; snprintf(cm, 400, "convert %s/%s0.ppm -crop 260x260+%d+%d +repage %s/%s.png; rm %s/%s0.ppm", v[1], nm, gx - 130 < 0 ? 0 : gx - 130, gy - 120 < 0 ? 0 : gy - 120 > SH - 260 ? SH - 260 : gy - 120, v[1], nm, v[1], nm); system(cm); }
  for (f = 0; f < 400 && g_aim[p->who].on; f++) frame(); if (g_aim[p->who].on) { printf("stuck\n"); bad++; } }
 printf("%d presses, worst %.2f px, bad %d\n", n, worst, bad); return 0; }
