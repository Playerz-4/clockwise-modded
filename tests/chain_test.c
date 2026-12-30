/* A chain hanging from the top of the screen: everybody, also a ball without arms, has to hold on to the one above.
 * cc -O2 -w -Isrc tests/chain_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm -o /tmp/ct && /tmp/ct [folder for pictures] */
#define main test_core_main
#include "test_core.c"
#undef main
static const char *g_dir;
static void picture(const char *what, int k)
{
    if (!g_dir || !*g_dir) return;
    char fn[600]; snprintf(fn, sizeof fn, "%s/%s%03d.ppm", g_dir, what, k); compose();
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
    if (legacy) { int rc[4]; bl_step(&g_blood, NULL, 0); bl_draw(&g_blood, g_blood_bits, rc); }
}
static void put(int who, double x)
{
    Pet *p = P(who); if (!p->alive) spawn(who, NULL);
    if (p->uq) uq_end(p); end_inter(p); p->uq = 0; p->rb_on = 0; p->limbs = 0; p->px = x; p->plat = 0; p->angle = 0; p->vx = p->vy = p->hop = 0; p->think = 0; p->jumping = p->popping = 0;
    p->dead = 0; p->hp = HP_MAX; p->nwounds = p->bleed_left = p->fright = p->stag_t = 0; set_state(p, ST_STAND, 60); p->py = ground_y(p) - frame_low(p, F_STAND);
}
/* the picture he shows now, on the screen: does it have something solid close to (x, y)? how far off, in px */
static double nearest(Pet *p, double x, double y)
{
    int fi = p->facing > 0; need_frame(p, fi, p->frame); const uint32_t *im = p->frm[fi][p->frame]; double best = 1e9;
    for (int j = 0; j < p->fh; j++) for (int i = 0; i < p->fw; i++) if ((im[(size_t)j * p->fw + i] >> 24) > 110) {
        double u = i - as_x(p), v = j - as_y(p), wx = p->px + u * cos(p->angle) + v * sin(p->angle), wy = p->py - u * sin(p->angle) + v * cos(p->angle), d = hypot(wx - x, wy - y); if (d < best) best = d; }
    return best;
}
int main(int c, char **v)
{
    g_dir = c > 1 ? v[1] : NULL; int bad = 0, seen = 0, balls = 0, tally[WHO_COUNT] = { 0 }, upper[WHO_COUNT] = { 0 }; double worst = 0;
    work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = g_cy = 5; g_uq_hold_random = 1;
    static const int BALL[] = { WHO_BURRITO, WHO_OCTAGON, WHO_SBUTTON, WHO_BREAD, WHO_JUMPLINE }, REST[] = { WHO_CLOCKWISE, WHO_KAI, WHO_CICI };
    for (int seed = 0; seed < 16; seed++) {
        srand(seed); if (g_tw.kind) tw_fall(-1);
        for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
        put(BALL[seed % 4], 500); for (int i = 0; i < 3; i++) put(REST[i], 250 + i * 330);
        for (int f = 0; f < 10; f++) frame();
        put(BALL[seed % 4], 500); for (int i = 0; i < 3; i++) put(REST[i], 250 + i * 330);
        if (!start_tower(TW_HANG)) { printf("%d: no chain\n", seed); bad++; continue; }
        for (int f = 0; f < 60 * 60 && g_tw.kind; f++) {
            frame(); if (!g_tw.kind || g_tw.step < g_tw.n || g_tw.hold < 3) continue;
            if (g_tw.hold == 20) picture("chain", seed);
            for (int i = 0; i < g_tw.nt; i++) {                 /* member 0 is the one who throws them up */
                Pet *p = &g_pets[g_tw.m[i + 1]]; double x = p->sx[0], y = p->sy[0], d = nearest(p, x, y) / p->s;      /* his own hand is where he holds on */
                if (i) { double e = nearest(&g_pets[g_tw.m[i]], x, y) / p->s; if (e > d) d = e; }                     /* and there is somebody to hold (16: one thin leg in each hand) */
                if (p->who == BALL[seed % 4]) balls++;
                seen++; if (d > worst) { worst = d; printf("%d: %ls, link %d: %.1f off, f %d hold %d pup %d frame %d at %.0f,%.0f holding %.0f,%.0f heave %d\n", seed, CHARS[p->who].name, i, d, f, g_tw.hold, p->pup, p->frame, p->px, p->py, x, y, g_hv.on); }
                if (d > 16) { bad++; tally[p->who]++; upper[i ? g_tw.m[i] : 0]++; }
            }
        }
    }
    for (int i = 0; i < WHO_COUNT; i++) if (tally[i] + upper[i]) printf("%ls: %d times off, %d times the one above\n", CHARS[i].name, tally[i], upper[i]);
    printf("%d links looked at (%d of them balls and buttons), %d not holding on, worst %.1f\n", seen, balls, bad, worst);
    return bad > 0 || !balls;
}
