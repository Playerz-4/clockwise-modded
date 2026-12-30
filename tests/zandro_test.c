/* Circuit turns into the Zandronum Demon and back, whatever happens to him meanwhile: his lines go with the look, the shadow never stays, and he
 * is Circuit again after a few minutes.  zandro_test [seeds]   PICS=<folder>: pictures of it */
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
static void picture(int k)
{
    const char *d = getenv("PICS"); if (!d) return; Pet *p = P(WHO_CIRCUIT);
    char fn[600]; snprintf(fn, sizeof fn, "%s/z%02d.ppm", d, k); FILE *f = fopen(fn, "wb"); if (!f) return; compose(); fprintf(f, "P6 420 400 255\n");
    for (int y = SH - 400; y < SH; y++) for (int x = (int)p->px - 210; x < (int)p->px + 210; x++) { uint32_t c = x >= 0 && x < SW ? fb[y][x] : 0; fputc(c >> 16, f); fputc(c >> 8 & 255, f); fputc(c & 255, f); }
    fclose(f);
}
static int his(void) { return CHARS[WHO_CIRCUIT].idle.v == ZD_IDLE; }
int main(int c, char **v)
{
    int n = c > 1 ? atoi(v[1]) : 8, bad = 0; work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = g_cy = 5; g_uq_hold_random = 1;
    for (int s = 0; s < n; s++) {
        srand(s + 1); for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
        spawn(WHO_CIRCUIT, NULL); Pet *p = P(WHO_CIRCUIT); int f = 0, shadow = 0, left = 0, off = 0;
        for (; f < 60 * 60 && !uq_free(p); f++) frame();
        frame(); if (his() || p->set != SET_CIRCUIT) { bad++; printf("%d: starts as somebody else\n", s); }
        p->px = 640; handle_cmd(p, IDM_ZANDRO); for (f = 0; f < 60 * 5 && p->uq != UQ_ZANDRO; f++) frame(); if (p->uq != UQ_ZANDRO) { bad++; printf("%d: does not begin\n", s); continue; }
        for (f = 0; f < 60 * 8; f++) {
            frame(); if (!s && f % 14 == 0) picture(f / 14);
            if (s % 4 == 1 && f == 40 + s * 7) pet_knock(p, 300, -300, 0);          /* knocked over half way */
            if (s % 4 == 2 && f == 40 + s * 7) { g_weapon = 0; shoot_pet(p, p->px, p->py + 60 * p->s); }
            if (s % 4 == 3 && f == 40 + s * 7) uq_end(p);
            off = his() != (zd_on(p) && p->uq != UQ_ZANDRO) ? off + 1 : 0; if (off > 5) { bad++; printf("%d: the lines are not his\n", s); break; }
        }
        if (s % 4 == 0 && !zd_on(p)) { bad++; printf("%d: is not him\n", s); }
        if (s % 4 == 0 && !his()) { bad++; printf("%d: talks like Circuit\n", s); }
        if (p->dead) revive(p);
        for (f = 0; f < 60 * 60 * 9 && zd_on(p); f++) { frame(); if (p->set == SET_ZANDROB) shadow++; if (shadow > left + 60 * 30 && p->set == SET_ZANDROB) { bad++; printf("%d: stays a shadow\n", s); break; } if (p->set == SET_ZANDRO) left = shadow; }
        for (int k = 0; k < 60; k++) frame();
        if (p->alive && (zd_on(p) || his())) { bad++; printf("%d: never turns back\n", s); }
        if (s % 4 == 0 && !shadow) { bad++; printf("%d: the shadow was never there\n", s); }
        printf("%d: back after %d s, shadow for %d s\n", s, f / 60, shadow / 60);
    }
    /* told to be Circuit, he is Circuit: also when he is busy, or knocked over half way; and he does not start again by himself */
    for (int s = 0; s < (n < 4 ? n : 4); s++) {
        srand(s + 77); if (g_pets[WHO_CIRCUIT].alive) despawn(&g_pets[WHO_CIRCUIT]); frame(); spawn(WHO_CIRCUIT, NULL); Pet *p = P(WHO_CIRCUIT); int f; double ac = 0;
        for (f = 0; f < 60 * 60 && !uq_free(p); f++) frame();
        handle_cmd(p, IDM_ZANDRO); for (f = 0; f < 60 * 30 && !(zd_on(p) && p->uq != UQ_ZANDRO); f++) frame(); if (!zd_on(p)) { bad++; printf("told %d: is not him\n", s); }
        if (s & 1) pet_knock(p, 300, -300, 0);
        handle_cmd(p, IDM_ZANDRO); for (f = 0; f < 60 * 60 && !(!zd_on(p) && p->uq != UQ_ZANDRO); f++) { frame(); if (s > 1 && f == 90) pet_knock(p, 300, -300, 0); }
        if (zd_on(p)) { bad++; printf("told %d: does not turn back\n", s); }
        g_uq_hold_random = 0; for (f = 0; f < 60 * 60 * 25; f++) { frame(); if (f % 300 == 0 && uq_free(p)) start_unique(p); if (zd_on(p) || p->uq == UQ_ZANDRO) { bad++; printf("told %d: is him again after %d s\n", s, f / 60); break; } }
        g_uq_hold_random = 1; if (p->dead) revive(p);
    }
    printf("%d bad\n", bad); return bad != 0;
}
