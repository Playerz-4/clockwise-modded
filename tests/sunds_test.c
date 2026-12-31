/* Loco Sunds throws bones and fires the blasters: both end up on their feet, nobody stays held or tilted, whatever happens half way.  sunds_test   PICS=<folder> */
#define main test_core_main
#include "test_core.c"
#undef main
static double g_ac;
static void frame(void)
{
    int legacy = 0, refreshed = 0; g_ac += FRAME_DT * 1000.0;
    if (g_ac >= TICK_MS) { g_ac -= TICK_MS; legacy = 1; }
    if (legacy) { refreshed = (++g_tick % 2) == 0; if (refreshed) refresh_plats(); }
    core_frame(legacy, refreshed);
}
static void picture(int k, double x)
{
    const char *d = getenv("PICS"); if (!d) return;
    char fn[600]; snprintf(fn, sizeof fn, "%s/r%02d.ppm", d, k); FILE *f = fopen(fn, "wb"); if (!f) return; compose(); fprintf(f, "P6 420 260 255\n");
    for (int y = SH - 260; y < SH; y++) for (int i = (int)x - 210; i < (int)x + 210; i++) { uint32_t c = i >= 0 && i < SW ? fb[y][i] : 0; fputc(c >> 16, f); fputc(c >> 8 & 255, f); fputc(c & 255, f); }
    fclose(f);
}
int main(void)
{
    int bad = 0; work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = g_cy = 5; g_uq_hold_random = 1;
    for (int k = 0; k < 24; k++) {
        srand(k + 1); for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
        int m = (k * 5) % WHO_CUSTOM0, uq = k & 1 ? UQ_GASTER : UQ_BONES, hit = 0, n = 0, f = 0, way = k / 2 % 6; if (m == WHO_SUNDS) m = WHO_TREY;
        spawn(WHO_SUNDS, NULL); spawn(m, NULL); Pet *p = P(WHO_SUNDS), *o = P(m);
        for (int tries = 0; tries < 4 && !hit; tries++) {
            for (f = 0; f < 60 * 60 && !(uq_free(p) && zap_ok(p, o)); f++) frame();
            p->px = way & 1 ? 900 : 300; o->px = way == 2 ? 330 : way == 4 ? o->work_r - 30 : way & 1 ? 420 : 560; double mid = (p->px + o->px) / 2; handle_cmd(p, uq == UQ_BONES ? IDM_BONES : IDM_GASTER);
            if (p->uq != uq) { bad++; printf("FAIL %d does not begin\n", k); break; }
            for (f = 0; f < 60 * 14 && p->uq; f++) {
                frame(); if (k < 2 && !tries && p->uq_ph && f % 7 == 0 && n < 20) picture(k * 20 + n++, mid);
                if (p->uq == uq && p->uq_a) hit = 1;
                if (way == 3 && p->uq_ph == 1 && p->uq_t == 20) pet_knock(p, 300, -300, 0);
                if (way == 5 && p->uq_ph == 1 && p->uq_t == 10) despawn(o);
            }
            if (p->uq) { bad++; printf("FAIL %d never ends\n", k); break; }
            if (way == 3 || way == 5) break;
        }
        if (way != 3 && way != 5 && !hit) { bad++; printf("FAIL %d nobody was hit\n", k); }
    }
    /* told to do it to everybody */
    for (int k = 7, go = 0; k < 9; k++) {      /* (they wander about, one in twenty times two of them are out of reach: then once more) */
        int m[4] = { WHO_TREY, WHO_CICI, WHO_BURRITO, WHO_OCTAGON }, down[4] = { 0 }; for (int i = 0; i < 4; i++) spawn(m[i], NULL);
        Pet *p = P(WHO_SUNDS); for (int f = 0; f < 60 * 60 && !uq_free(p); f++) frame();
        sp_start(p, m, 4); g_sp.toss = k; int ph0 = 0, w0 = -1; for (int f = 0; f < 60 * 100 && g_sp.on; f++) { frame(); if (getenv("LOOK") && (ph0 != p->uq_ph * 100 + p->uq || w0 != p->uq_with)) { ph0 = p->uq_ph * 100 + p->uq; w0 = p->uq_with; Pet *q = w0 >= 0 ? P(w0) : p; fprintf(stderr, "LOOK %d uq %d ph %d with %d a %.0f d %.0f st %s plat %d zap %d\n", f, p->uq, p->uq_ph, w0, p->uq_a, (q->px - p->px) / p->s, st_names[q->st], q->plat == p->plat, zap_ok(p, q)); } for (int i = 0; i < 4; i++) if (p->uq == (k == 7 ? UQ_BONES : UQ_GASTER) && p->uq_a && p->uq_with == m[i]) down[i] = 1; }
        if (down[0] + down[1] + down[2] + down[3] < 3 && go < 2) { go++; k--; } else go = 0;
        if (go == 0 && down[0] + down[1] + down[2] + down[3] < 3) { bad++; printf("FAIL everybody (%d): only %d\n", k, down[0] + down[1] + down[2] + down[3]); }
    }
    printf("%d bad\n", bad); return bad != 0;
}
