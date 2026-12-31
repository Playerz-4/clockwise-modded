/* The cat tail anybody can wear: it hangs on every body, moves by itself, swings along, settles again, puffs up, and notices a touch.
 * 1: everybody, 2: what it does, nothing: both. Then a file for a picture. */
#define main test_core_main
#include "test_core.c"
#undef main
static double g_ac; static int bad;
#define OK(x) do { if (!(x)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
static void frame(void) { int l = 0, r = 0; g_ac += FRAME_DT * 1000.0; if (g_ac >= TICK_MS) { g_ac -= TICK_MS; l = 1; } if (l) { r = (++g_tick % 2) == 0; if (r) refresh_plats(); } core_frame(l, r); }
enum { A = 190, NX = 11, NY = 6 }; static unsigned char o[A * NY][A * NX][3]; static int at;
static void shot(Pet *p)
{
    if (at >= NX * NY) return; compose(); double cx = p->px, cy = p->py - 55 * p->s; if (p->rb_on || p->st == ST_DRAG) { double ux, uy; int fi; has_tail(p); ft_root(p, &cx, &cy, &ux, &uy, &fi); } int fx = at % NX, fy = at / NX; at++;
    for (int y = 0; y < A; y++) for (int x = 0; x < A; x++) { int X = (int)cx - A / 2 + x, Y = (int)cy - A / 2 + y; uint32_t c = X < 0 || Y < 0 || X >= SW || Y >= SH ? 0 : fb[Y][X]; unsigned char *q = o[fy * A + y][fx * A + x]; q[0] = c >> 16; q[1] = c >> 8; q[2] = c; }
}
static void save(const char *f) { FILE *h = f ? fopen(f, "wb") : NULL; if (h) { fprintf(h, "P6 %d %d 255\n", A * NX, A * NY); fwrite(o, 1, sizeof o, h); fclose(h); } memset(o, 0, sizeof o); at = 0; }
static void sound(Pet *p)                               /* in one piece, and where he is */
{
    has_tail(p); if (!g_ft.on) return; for (int i = 1; i <= FT_N; i++) { double d = hypot(g_ft.x[i] - g_ft.x[i - 1], g_ft.y[i] - g_ft.y[i - 1]) / (6.3 * p->s); if (!(d > 0.5 && d < 1.45)) { bad++; printf("FAIL who %d joint %d: %.2f long\n", p->who, i, d); return; } }
}
static void calm(Pet *p) { for (int f = 0; f < 9000 && !(p->st == ST_STAND && !p->uq && p->partner < 0 && p->st_t > 30); f++) frame(); }
static int heard(int who, const wchar_t *const *l, int n) { for (int i = 0; i < n; i++) if (!wcscmp(g_heard[who], l[i])) return 1; return 0; }
int main(int c, char **v)
{
    work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_BIG; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = g_cy = 5; g_uq_hold_random = 1; srand(5);
    int part = c > 1 ? atoi(v[1]) : 0; if (part < 2) for (int i = 0; i < WHO_CUSTOM0; i++) {             /* everybody */
        Pet *p = &g_pets[i]; if (p->alive) despawn(p); spawn(i, NULL); if (!p->alive) continue; handle_cmd(p, IDM_ACC + ACC_TAIL); if (!wears_tail(p)) handle_cmd(p, IDM_ACC + ACC_TAIL); OK(has_tail(p) && g_ft.cat);
        for (int f = 0; f < 1500 && !(f > 60 && p->st == ST_STAND && !p->uq && p->st_t > 10); f++) frame(); p->px = 640; p->facing = 1; set_state(p, ST_STAND, 400); for (int f = 0; f < 70; f++) { frame(); sound(p); } shot(p);
        if (i % 6 == 0) { pet_knock(p, 900, -900, 0); for (int f = 0; f < 200; f++) { frame(); sound(p); } } despawn(p); frame();
    }
    save(part < 2 && c > 2 ? v[2] : NULL); if (part == 1) { printf("%d bad\n", bad); return bad != 0; }
    spawn(WHO_TREY, NULL); Pet *p = P(WHO_TREY); calm(p); if (!wears_tail(p)) handle_cmd(p, IDM_ACC + ACC_TAIL); p->px = 640; p->facing = 1; frame();
    double lo = 1e9, hi = -1e9; int n = 0, still = 0; for (int f = 0; f < 9000 && n < 1200; f++) { int g = p->gen; frame(); sound(p); if (p->st != ST_STAND || p->uq) continue; has_tail(p); n++; still += p->gen == g; double y = g_ft.y[FT_N] - g_ft.y[0]; lo = fmin(lo, y); hi = fmax(hi, y); if (n % 40 == 0 && at < NX) shot(p); }
    printf("standing: the tip goes from %.0f to %.0f, %d of %d frames nothing to draw again\n", lo, hi, still, n); OK(hi - lo > 40); OK(still > n / 25);
    calm(p); p->px = 300; p->facing = 1; set_state(p, ST_WALK, 300); while (at < 2 * NX) { for (int f = 0; f < 7; f++) frame(); shot(p); }
    /* shaken: it swings well past the middle both ways */
    calm(p); double hx, hy, bl = 0, bh = 0; head_center(p, &hx, &hy); g_cx = p->down_x = (int)hx; g_cy = p->down_y = (int)hy; p->pressed = 1; begin_drag(p); for (int f = 0; f < 50; f++) { g_cx += (500 - g_cx) / 6; g_cy += (300 - g_cy) / 6; frame(); }
    for (int f = 0; f < 150; f++) { g_cx = 500 + (int)(110 * sin(f * 0.2)); frame(); sound(p); has_tail(p); bl = fmin(bl, g_ft.b); bh = fmax(bh, g_ft.b); if (f % 6 == 0 && at < 3 * NX) shot(p); } printf("shaken: bends %.2f..%.2f\n", bl, bh); OK(bl < -0.25 && bh > 0.25);
    p->pressed = 0; end_drag(p); g_cx = g_cy = 5; for (int f = 0; f < 400; f++) { frame(); sound(p); if (f % 6 == 0 && at < 4 * NX) shot(p); } calm(p); for (int f = 0; f < 200; f++) frame(); has_tail(p); OK(fabs(g_ft.b) < 0.1);
    /* touched, frightened, stroked, pulled */
    calm(p); has_tail(p); p->down_x = (int)g_ft.x[6]; p->down_y = (int)g_ft.y[6]; OK(ft_on(p, p->down_x, p->down_y)); poke(p); OK(heard(WHO_TREY, CT_TOUCH, 6)); double puff = 0; for (int f = 0; f < 66; f++) { frame(); has_tail(p); puff = fmax(puff, g_ft.puff); if (f % 6 == 0 && at < 5 * NX) shot(p); } OK(puff > 0.8);
    for (int f = 0; f < 500; f++) frame(); calm(p); set_state(p, ST_STAND, 900); for (int f = 0; f < 90; f++) { has_tail(p); g_cx = (int)g_ft.x[6] + (f / 5 % 2 ? 9 : -9); g_cy = (int)g_ft.y[6]; rub(p, g_cx, g_cy); frame(); } OK(heard(WHO_TREY, CT_RUB, 3)); g_cx = g_cy = 5;
    for (int f = 0; f < 500; f++) frame(); calm(p); has_tail(p); p->down_x = g_cx = (int)g_ft.x[6]; p->down_y = g_cy = (int)g_ft.y[6]; p->pressed = 1; begin_drag(p); has_tail(p); OK(g_ft.held); OK(heard(WHO_TREY, CT_PULL, 3)); for (int f = 0; f < 60; f++) { g_cy += (300 - g_cy) / 8; frame(); sound(p); } p->pressed = 0; end_drag(p); g_cx = g_cy = 5;
    calm(p); set_state(p, ST_SIT, 600); while (at < 6 * NX) { for (int f = 0; f < 14; f++) frame(); shot(p); } save(part == 2 && c > 2 ? v[2] : NULL);
    /* off, remembered, and Cici keeps her own underneath */
    calm(p); handle_cmd(p, IDM_ACC_CLEAR); frame(); OK(!has_tail(p) && !g_fts[WHO_TREY].on); spawn(WHO_CICI, NULL); Pet *q = P(WHO_CICI); for (int f = 0; f < 100; f++) frame(); if (wears_tail(q)) handle_cmd(q, IDM_ACC + ACC_TAIL); frame(); OK(has_tail(q) && !g_ft.cat); handle_cmd(q, IDM_ACC + ACC_TAIL); frame(); OK(has_tail(q) && g_ft.cat); handle_cmd(q, IDM_ACC + ACC_TAIL); for (int f = 0; f < 5; f++) frame(); OK(has_tail(q) && !g_ft.cat && g_ft.on);
    printf("%d bad\n", bad); return bad != 0;
}
