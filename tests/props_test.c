/* Every action, start to end: is anything a pet draws round itself cut off by the edge of its own picture?
 * cc -O2 -Isrc tests/props_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm -o /tmp/pt && /tmp/pt [folder for pictures] */
#define main test_core_main
#include "test_core.c"
#undef main
static void picture(const char *dir, const char *what, int k)
{
    char fn[600]; snprintf(fn, sizeof fn, "%s/%s%d.ppm", dir, what, k); compose();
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
int main(int argc, char **argv)
{
    int bad = 0, ran = 0;
    srand(7); work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM;
    bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = 5; g_cy = 5;
    for (int kind = UQ_REWIND; kind < GX_END; kind++) {
        if (kind == UQ_HUNT || kind == UQ_PARTNER || kind == UQ_WINGS || (kind > UQ_WINGS && kind < GX_HIGHFIVE) || kind == GX_JUMPLINE || kind == GX_WISH) continue;
        int tries = 0;
    again:
        for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) { if (g_pets[i].uq) uq_end(&g_pets[i]); despawn(&g_pets[i]); }
        g_ga.kind = 0;
        int who[4] = { kind == UQ_ZANDRO ? WHO_GURT : WHO_CLOCKWISE, WHO_CCW, WHO_MINA, WHO_BRANDON }, n = kind >= GX_HIGHFIVE ? g_ga_count(kind) + (kind >= GX_LAPTOP) : kind == UQ_CASTLE ? 2 : 1, ok = 0, peak = 0;
        for (int i = 0; i < n; i++) spawn(who[i], NULL);
        for (int f = 0; f < 240; f++) frame();                                  /* until they have landed */
        for (int i = 0; i < n; i++) { Pet *p = P(who[i]); if (p->uq) uq_end(p); p->rb_on = 0; p->limbs = 0; p->px = 640 + (i - (n - 1) / 2.0) * 150; p->py = WORK_B; p->plat = 0; p->angle = p->angvel = 0; p->vx = p->vy = 0; set_state(p, ST_STAND, 400); }
        if (kind >= GX_HIGHFIVE) ok = start_gang(kind, WHO_CLOCKWISE);
        else if (kind == UQ_CASTLE) { uq_begin(P(who[0]), kind); uq_begin(P(who[1]), kind); P(who[0])->uq_with = who[1]; P(who[1])->uq_with = who[0]; P(who[1])->uq_x = P(who[1])->px; ok = 1; }
        else { uq_begin(P(who[0]), kind); ok = 1; }
        if (!ok && ++tries < 8) goto again;
        if (!ok) { printf("%d: could not start\n", kind); bad++; continue; }
        if (kind >= GX_HIGHFIVE) for (int i = 0; i < g_ga.n; i++) ga_m(i)->py = WORK_B;
        ran++;
        int cut = 0, frames = 0, shots = 0;
        for (; frames < 60 * 25 && P(who[0])->uq == kind; frames++) {
            memset(g_out, 0, sizeof g_out); frame();
            Pet *p = kind >= GX_HIGHFIVE && g_ga.kind == kind ? ga_m(0) : P(who[0]);
            if (p->uq == kind) for (int i = 0; i < 4; i++) {
                if (p->pad[i] > peak) { peak = p->pad[i]; if (argc > 1 && shots < 3) picture(argv[1], "act", kind * 10 + shots++); }
            }
            if (p->uq == kind && p->st == ST_EVENT) { memset(g_out, 0, sizeof g_out); p->wide_gen--; widened(p, p->facing > 0, p->frame, dressed(p, p->facing > 0, p->frame)); for (int i = 0; i < 3; i++) if (g_out[i] > cut) cut = g_out[i]; }
        }
        if (frames < 60 && ++tries < 8) { ran--; goto again; }
        if (frames < 60) cut = 1;
        printf("%2d: %4d frames, canvas grew %3d px (%3.0f units)%s\n", kind, frames, peak, peak / P(who[0])->s, cut > 0 ? "  STILL CUT (or it stopped at once)" : "");
        bad += cut > 0;
    }
    printf("%d actions, %d bad\n", ran, bad);
    return bad != 0;
}
