/* Cat ears: springy, but they calm down again, never fly off, and cost nothing while nobody moves. With an argument: pictures of it. */
#define main test_core_main
#include "test_core.c"
#undef main
static double g_ac; static int bad;
#define OK(x) do { if (!(x)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
static void frame(void) { int l = 0, r = 0; g_ac += FRAME_DT * 1000.0; if (g_ac >= TICK_MS) { g_ac -= TICK_MS; l = 1; } if (l) { r = (++g_tick % 2) == 0; if (r) refresh_plats(); } core_frame(l, r); }
static FILE *film; static int fx, fy;
static void shot(void)
{
    if (!film) return; enum { A = 200 }; static unsigned char o[A * 4][A * 9][3]; compose();
    Pet *p = P(WHO_CICI); double hx, hy; head_center(p, &hx, &hy);
    for (int y = 0; y < A; y++) for (int x = 0; x < A; x++) { int X = (int)hx - A / 2 + x, Y = (int)hy - A / 2 - 15 + y; uint32_t c = X < 0 || Y < 0 || X >= SW || Y >= SH ? 0 : fb[Y][X]; unsigned char *q = o[fy * A + y][fx * A + x]; q[0] = c >> 16; q[1] = c >> 8; q[2] = c; }
    if (++fx == 9) { fx = 0; if (++fy == 4) { fprintf(film, "P6 %d %d 255\n", A * 9, A * 4); fwrite(o, 1, sizeof o, film); fclose(film); film = NULL; } }
}
static int lim, seen; static double lo, hi, thi, llo, lhi;
static void watch(Pet *p) { for (int e = 0; e < 2; e++) { Ear *q = &g_ears[p->who].e[e]; OK(isfinite(q->bend) && isfinite(q->tip) && isfinite(q->len)); seen++; lim += fabs(q->bend) > 1.24; lo = fmin(lo, q->bend); hi = fmax(hi, q->bend); thi = fmax(thi, fabs(q->tip)); llo = fmin(llo, q->len); lhi = fmax(lhi, q->len); } }
static void zero(void) { lim = seen = 0; lo = hi = thi = 0; llo = lhi = 1; }
int main(int c, char **v)
{
    work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_BIG; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = g_cy = 5; g_uq_hold_random = 1; srand(4);
    if (c > 1) film = fopen(v[1], "wb");
    spawn(WHO_CICI, NULL); Pet *p = P(WHO_CICI); for (int f = 0; f < 500; f++) frame(); handle_cmd(p, IDM_ACC + ACC_EARS); OK(has_ears(p)); for (int f = 0; f < 60 && !(p->st == ST_STAND); f++) frame();
    double hx, hy; head_center(p, &hx, &hy); p->down_x = (int)hx; p->down_y = (int)hy; g_cx = p->down_x; g_cy = p->down_y; p->pressed = 1; begin_drag(p); int x0 = 500; zero();
    for (int f = 0; f < 40; f++) { g_cx += (x0 - g_cx) / 6; g_cy += (320 - g_cy) / 6; frame(); if (f % 5 == 0) shot(); }
    zero(); for (int f = 0; f < 120; f++) { g_cx = x0 + (int)(110 * sin(f * 0.21)); frame(); watch(p); if (f % 5 == 0) shot(); }
    printf("shaken: bend %.2f..%.2f tip %.2f length %.2f..%.2f\n", lo, hi, thi, llo, lhi); OK(lo < -0.35 && hi > 0.35); OK(lim < seen / 6); printf("at the limit: %d of %d\n", lim, seen);
    zero(); for (int f = 0; f < 120; f++) { g_cy = 320 + (int)(100 * sin(f * 0.21)); frame(); watch(p); } printf("up and down: bend %.2f..%.2f length %.2f..%.2f\n", lo, hi, llo, lhi); OK(llo < 0.95 && lhi > 1.05);
    p->pressed = 0; end_drag(p); g_cx = g_cy = 5; zero(); for (int f = 0; f < 400; f++) { frame(); watch(p); if (f < 40 && f % 5 == 0) shot(); } printf("dropped: bend %.2f..%.2f length %.2f..%.2f\n", lo, hi, llo, lhi);
    despawn(p); spawn(WHO_KAI, NULL); p = P(WHO_KAI); for (int f = 0; f < 500; f++) frame(); handle_cmd(p, IDM_ACC + ACC_EARS); OK(has_ears(p));      /* (Cici's tail is never quite still) */
    for (int f = 0; f < 6000 && !(p->st == ST_STAND && !p->uq); f++) frame(); if (p->dead) printf("dead\n");
    /* at rest: only the twitching moves them */
    int still = 0, n = 0, tw = 0, len = 0; for (int f = 0; f < 36000 && n < 900; f++) { int st = p->st, g = p->gen; frame(); if (p->st != ST_STAND || st != ST_STAND || p->uq) { len = 0; continue; } if (++len < 60) continue; n++; still += p->gen == g; tw += g_ears[p->who].e[0].twitch > 0 || g_ears[p->who].e[1].twitch > 0; }
    printf("state %s\n", st_names[p->st]); printf("standing: %d of %d frames nothing to draw again, %d with a twitch\n", still, n, tw); OK(n > 200 && still > n * 3 / 10);
    for (int i = 0; i < WHO_COUNT; i++) { Pet *q = &g_pets[i]; if (i >= WHO_CUSTOM0) break; if (!q->alive) spawn(i, NULL); if (!q->alive) continue; handle_cmd(q, IDM_ACC + ACC_EARS); if (!has_ears(q)) handle_cmd(q, IDM_ACC + ACC_EARS); OK(has_ears(q)); for (int f = 0; f < 60; f++) { frame(); watch(q); } despawn(q); }
    printf("%d bad\n", bad); return bad != 0;
}
