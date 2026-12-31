/* Anybody who has a tail can be picked up by it: the ones drawn with one, Cici, and whoever wears the cat tail. He hangs from it, and no arm or leg is taken instead.
 * cc -g -O2 -w -Isrc tests/tailgrab_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm */
#define main test_core_main
#include "test_core.c"
#undef main
static double g_ac; static int bad;
static void frame(void) { int l = 0, r = 0; g_ac += FRAME_DT * 1000.0; if (g_ac >= TICK_MS) { g_ac -= TICK_MS; l = 1; } if (l) { r = (++g_tick % 2) == 0; if (r) refresh_plats(); } core_frame(l, r); }
static void ready(Pet *p, int side) { if (p->uq) uq_end(p); end_inter(p); p->rb_on = p->limbs = 0; p->px = 640; p->py = WORK_B; p->plat = 0; p->angle = p->hop = 0; p->facing = side; set_state(p, ST_STAND, 4000); p->frame = F_STAND; }
int main(int c, char **v)       /* n: only every fourth of them, from n on */
{
    work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = g_cy = 5; g_uq_hold_random = 1; srand(4); int seen = 0, none = 0;
    for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
    static const int own[] = { WHO_YOTTSU, WHO_KAI, WHO_GURT, WHO_KETCHUP, WHO_EMOTICON, WHO_CRYOGEN };
    for (int who = c > 1 ? atoi(v[1]) : 0; who < WHO_CUSTOM0; who += c > 1 ? 4 : 1) for (int worn = 0; worn < 2; worn++) for (int side = -1; side < 2; side += 2) for (int limp = 0; limp < 2; limp++) {
        Pet *p = &g_pets[who]; int drawn = 0; for (int i = 0; i < 6; i++) drawn |= own[i] == who; spawn(who, NULL); if (worn) { p->acc[SLOT_BACK] = ACC_TAIL; rescale(p); }
        for (int f = 0; f < 90; f++) frame(); ready(p, side); for (int f = 0; f < 60; f++) { p->st_t = 0; frame(); } ready(p, side);
        int moving = has_tail(p), n = 0; double x = 0, y = 0, far_ = -1;
        if (moving) for (int t = 0; t < 600 && !n; t++) { if (t) frame(); p->st_t = 0; has_tail(p); for (int j = FT_N; j > 2 && !n; j--) { g_cx = (int)g_ft.x[j]; g_cy = (int)g_ft.y[j]; n = ft_on(p, g_cx, g_cy) > 0; } if (!n) g_cx = g_cy = 5; }
        else for (int sy = 0; sy < p->fh; sy++) for (int sx = 0; sx < p->fw; sx++) if (p->frm[side > 0][F_STAND][(size_t)sy * p->fw + sx] >> 24 > 220 && tail_spot(p, side > 0, F_STAND, sx, sy)) { double d = fabs(sx - as_x(p)); n++; if (d > far_) { far_ = d; sprite_to_world(p, sx, sy, &x, &y); g_cx = (int)x; g_cy = (int)y; } }
        if (!moving && !drawn) { none++; if (n) { bad++; printf("FAIL %ls has no tail, and yet\n", CHARS[who].name); } despawn(p); frame(); continue; }
        if (n < (moving ? 1 : 15)) { bad++; printf("FAIL %ls: no tail to be found (%d)\n", CHARS[who].name, n); despawn(p); frame(); continue; }
        if (limp) { if (!moving) { despawn(p); frame(); continue; } pet_knock(p, 0, -60, 0); for (int f = 0; f < 6; f++) frame(); has_tail(p); g_cx = (int)g_ft.x[6]; g_cy = (int)g_ft.y[6]; if (!ft_on(p, g_cx, g_cy)) { despawn(p); frame(); continue; } }
        double jump = p->px, jy = p->py; p->down_x = g_cx; p->down_y = g_cy; p->pressed = 1; begin_drag(p); int took = p->st == ST_DRAG && (p->grab_kind == 1 || limp) && !(p->grab_kind == 2 && !limp); double off = 0, low = 0; int late = 0;
        for (int f = 0; f < 3; f++) frame(); RBody *b = &p->rb[p->pin.body]; double sx = b->x, sy = b->y; for (int f = 0; f < 240; f++) { double q = f < 80 ? f / 80.0 : 1; g_cx = (int)(p->down_x + (500 - p->down_x) * q); g_cy = (int)(p->down_y + (240 - p->down_y) * q); frame(); if (p->rb_on) { b = &p->rb[p->pin.body]; double c = cos(b->phi), s = sin(b->phi), hx = b->x + p->pin.lx * c - p->pin.ly * s, hy = b->y + p->pin.lx * s + p->pin.ly * c; double o = hypot(hx - g_cx, hy - g_cy); if (o > 12) { late++; if (getenv("TG")) printf("  %ls f %d off %.0f limbs %d body %d st %d\n", CHARS[who].name, f, o, p->limbs, p->pin.body, p->st); } off = fmax(off, o); } }
        for (int i = 0; i < p->nrb; i++) low = fmax(low, p->rb[i].y); (void)jump; (void)jy; int up = p->rb_on && low < WORK_B - 60, kept = !moving || (has_tail(p) && g_ft.held);
        p->pressed = 0; end_drag(p); g_cx = g_cy = 5; for (int f = 0; f < 60 * 6; f++) frame(); int well = p->alive && !p->dragging && p->py > WORK_B - 5;
        seen++; if (!took || off > 12 || !up || !kept || !well) { bad++; printf("FAIL %ls%s side %d limp %d: taken %d (kind %d), %.0f px beside the pointer (%d frames), up %d (%.0f), held %d, well after %d\n", CHARS[who].name, worn ? " (worn)" : "", side, limp, took, p->grab_kind, off, late, up, low, kept, well); }
        despawn(p); for (int f = 0; f < 5; f++) frame();
    }
    printf("tails: %d pulled, %d without one, %d bad\n", seen, none, bad); return bad != 0;
}
