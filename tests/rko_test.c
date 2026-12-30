/* Everybody RKOs somebody: both end up on their feet, nobody stays held or tilted, whatever happens half way.  rko_test [part of 4]   PICS=<folder> */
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
int main(int c, char **v)
{
    int part = c > 1 ? atoi(v[1]) : -1, bad = 0, done = 0; const char *only = getenv("WHO"); work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = g_cy = 5; g_uq_hold_random = 1;
    for (int w = 0; w < WHO_CUSTOM0; w++) {
        if ((part >= 0 && w % 4 != part) || (only && atoi(only) != w)) continue;
        for (int how = 0; how < 5; how++) {
            srand(w * 7 + how + 1); for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
            int m = (w + 1 + how * 5) % WHO_CUSTOM0; if (m == w) m = (m + 1) % WHO_CUSTOM0; spawn(w, NULL); spawn(m, NULL); Pet *p = P(w), *o = P(m); int f = 0, flat = 0, hit = 0;
            for (; f < 60 * 60 && !(uq_free(p) && zap_ok(p, o)); f++) frame();
            for (int tries = 0; tries < 4 && !hit; tries++) {          /* (they may walk off before he gets there) */
            for (; f < 60 * 60 && !(uq_free(p) && zap_ok(p, o)); f++) frame();
            p->px = how & 1 ? 900 : 300; o->px = how == 4 ? o->work_r - 30 : how & 1 ? 420 : 760; double mid = o->px; handle_cmd(p, IDM_RKO); if (p->uq != UQ_RKO) { bad++; printf("FAIL %ls does not begin\n", CHARS[w].name); break; }
            for (f = 0; f < 60 * 14; f++) {
                frame(); if (only && how == 0 && p->uq_ph >= 1 && done < 40 && f % 3 == 0) picture(done++, mid);
                if (p->uq == UQ_RKO && p->uq_ph == 2 && fabs(p->angle) > 1.5) flat = 1;
                if (p->uq == UQ_RKO && p->uq_ph == 3) hit = 1;
                if (how == 2 && p->uq_ph == 2 && p->uq == UQ_RKO && p->uq_t == 5) pet_knock(p, 300, -300, 0);
                if (how == 3 && p->uq_ph == 2 && p->uq == UQ_RKO && p->uq_t == 5) despawn(o);
                if (p->px < p->work_l - 60 || p->px > p->work_r + 60) { bad++; printf("FAIL %ls off the screen\n", CHARS[w].name); break; }
                if (hit && !p->uq && f > 60 * 8 && !o->rb_on && on_ground(o)) break;
            }
            if (how == 2 || how == 3) break;
            }
            if (how != 2 && how != 3 && (!flat || !hit)) { bad++; printf("FAIL %ls on %ls (%d): flat %d hit %d\n", CHARS[w].name, CHARS[m].name, how, flat, hit); }
            if (o->alive && o->st == ST_BRIDGE && o->pup == PUP_RKO) { bad++; printf("FAIL %ls stays held\n", CHARS[m].name); }
            if (!p->uq && p->st == ST_STAND && fabs(p->angle) > 0.2) { bad++; printf("FAIL %ls stays tilted (%d)\n", CHARS[w].name, how); }
        }
    }
    printf("%d bad\n", bad); return bad != 0;
}
