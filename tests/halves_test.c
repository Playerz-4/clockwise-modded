/* Pulled in half: the piece you pick up comes along, the other one stays where it lies, whoever it is and whatever you do with it.
 * cc -g -O2 -w -Isrc tests/halves_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm */
#define main test_core_main
#include "test_core.c"
#undef main
static double g_ac; static int bad, hidden;
static void frame(void) { int l = 0, r = 0; g_ac += FRAME_DT * 1000.0; if (g_ac >= TICK_MS) { g_ac -= TICK_MS; l = 1; } if (l) { r = (++g_tick % 2) == 0; if (r) refresh_plats(); } core_frame(l, r); }
static void mid(Pet *p, int low, double *x, double *y) { double m = 0; *x = *y = 0; for (int i = 0; i < p->nrb; i++) if (cut_low(p, i) == low) { double a = p->rb[i].area; *x += p->rb[i].x * a; *y += p->rb[i].y * a; m += a; } if (m > 0) { *x /= m; *y /= m; } }
int main(int c, char **v)
{
    work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = g_cy = 5; g_uq_hold_random = 1; srand(4);
    for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
    for (int who = 0; who < WHO_CUSTOM0; who++) for (int low = 0; low < 2; low++) for (int near_ = 0; near_ < 2; near_++) {
        Pet *p = &g_pets[who]; spawn(who, NULL); for (int f = 0; f < 200; f++) frame(); if (p->uq) uq_end(p); end_inter(p); p->rb_on = p->limbs = 0; p->px = 640; p->py = WORK_B; p->plat = 0; p->angle = p->hop = 0; set_state(p, ST_STAND, 900);
        if (!cut_begin(p, 0)) { printf("%d cannot be cut\n", who); despawn(p); continue; } for (int t = 0; t < 40; t++) cut_pull(p, 1, near_ ? 4 : 30, t); cut_rip(p, 1); if (near_) for (int i = 0; i < p->nrb; i++) p->rb[i].vx = p->rb[i].vy = p->rb[i].w = 0;
        for (int f = 0; f < 60 * 7; f++) frame();
        double hx, hy, ox, oy, x, y, most = 0; mid(p, low, &hx, &hy); mid(p, !low, &ox, &oy); int b = -1; for (int i = 0; i < p->nrb; i++) if (cut_low(p, i) == low && (b < 0 || p->rb[i].area > p->rb[b].area)) b = i;
        g_cx = (int)p->rb[b].x; g_cy = (int)p->rb[b].y; for (int k = 0; k < p->rb[b].n && cut_low(p, body_at(p, g_cx, g_cy)) != low; k++) { g_cx = (int)(p->rb[b].x + (p->rb[b].wx[k] - p->rb[b].x) * 0.9); g_cy = (int)(p->rb[b].y + (p->rb[b].wy[k] - p->rb[b].y) * 0.9); }
        if (cut_low(p, body_at(p, g_cx, g_cy)) != low) { hidden++; despawn(p); continue; } p->down_x = g_cx; p->down_y = g_cy; p->pressed = 1; begin_drag(p); int took = cut_low(p, p->pin.body) == low;
        for (int f = 0; f < 240; f++) { double q = f < 60 ? f / 60.0 : 1; g_cx = (int)(p->down_x + (320 - p->down_x) * q + (f > 60 ? 200 * sin((f - 60) * 0.12) : 0)); g_cy = (int)(p->down_y + (250 - p->down_y) * q); frame(); mid(p, !low, &x, &y); if (hypot(x - ox, y - oy) > most) most = hypot(x - ox, y - oy); }
        double up; mid(p, low, &x, &up); int cx = g_cx; p->pressed = 0; end_drag(p); g_cx = g_cy = 5; double after = 0; for (int f = 0; f < 200; f++) { frame(); mid(p, !low, &x, &y); if (hypot(x - ox, y - oy) > after) after = hypot(x - ox, y - oy); }
        if (!took || most > 25 || after > 25 || up > WORK_B - 120 || (c > 1 && who < 8)) printf("%s %ls %s%s: held right %d, came up to %.0f, the other one moved %.0f, after letting go %.0f\n", most > 25 || after > 25 || !took ? "FAIL" : "    ", CHARS[who].name, low ? "legs" : "top", near_ ? " (close together)" : "", took, up, most, after), bad += most > 25 || after > 25 || !took;
        despawn(p); for (int f = 0; f < 30; f++) frame();
    }
    printf("halves: %d under the other piece, %d bad\n", hidden, bad); return bad != 0;
}
