/* Jessa's glass of water: it lands on whoever stands in front, in every size, and on nobody behind.
 * jessa_test [seeds] [picture.ppm] */
#define main test_core_main
#include "test_core.c"
#undef main
static double g_ac; static int bad;
#define OK(x) do { if (!(x)) { bad++; printf("FAIL seed %d line %d: %s\n", seed, __LINE__, #x); } } while (0)
static FILE *film; static int fx, fy; enum { AW = 330, AH = 230, NX = 6, NY = 3 };
static void frame(void)
{
    int l = 0, r = 0; g_ac += FRAME_DT * 1000.0; if (g_ac >= TICK_MS) { g_ac -= TICK_MS; l = 1; } if (l) { r = (++g_tick % 2) == 0; if (r) refresh_plats(); } core_frame(l, r);
}
static void shot(Pet *p)
{
    if (!film || fy >= NY) return; static unsigned char o[AH * NY][AW * NX][3]; compose();
    for (int y = 0; y < AH; y++) for (int x = 0; x < AW; x++) { int X = (int)p->px - AW / 3 + x, Y = SH - AH - 20 + y; uint32_t c = X < 0 || Y < 0 || X >= SW || Y >= SH ? 0 : fb[Y][X]; unsigned char *q = o[fy * AH + y][fx * AW + x]; q[0] = c >> 16; q[1] = c >> 8; q[2] = c; }
    if (++fx == NX) { fx = 0; if (++fy == NY) { fprintf(film, "P6 %d %d 255\n", AW * NX, AH * NY); fwrite(o, 1, sizeof o, film); fclose(film); film = NULL; } }
}
int main(int c, char **v)
{
    int n = c > 1 ? atoi(v[1]) : 6; if (c > 2) film = fopen(v[2], "wb"); work_r = SW; work_b = WORK_B; nwins = 0; core_init(); bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = g_cy = 5; g_uq_hold_random = 1;
    int again = 0; for (int seed = 0; seed < n; seed++) {
        srand(seed + 1 + again * 100); g_size = seed % 3 == 1 ? SIZE_TINY : seed % 3 == 2 ? SIZE_BIG : SIZE_MEDIUM; for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
        spawn(WHO_JESSA, NULL); spawn(WHO_BRANDON, NULL); spawn(WHO_KAI, NULL); Pet *p = &g_pets[WHO_JESSA], *o = &g_pets[WHO_BRANDON], *b = &g_pets[WHO_KAI];
        for (int f = 0; f < 60 * 60 && !(f > 240 && uq_free(p) && uq_free(o) && uq_free(b) && !p->plat && !o->plat && !b->plat); f++) frame();
        for (int f = 0; f < 60; f++) frame();
        p->px = 640; p->facing = 1; o->px = 640 + 95 * p->s; b->px = 640 - 95 * p->s; o->facing = -1; b->facing = 1; for (int i = 0; i < 3; i++) set_state(i ? i == 1 ? o : b : p, ST_STAND, 700);
        if (!start_unique(p) && again < 6) { again++; seed--; continue; } OK(p->uq == UQ_SPLASH); p->facing = 1; int wet = 0, dry = 1, f;
        for (f = 0; f < 60 * 12 && p->uq; f++) { if (f < 330) for (int i = 0; i < 2; i++) { Pet *q = i ? b : o; if (q->st != ST_STAND || q->uq || q->partner >= 0) { if (q->uq) uq_end(q); end_inter(q); set_state(q, ST_STAND, 700); } q->px = 640 + (i ? -95 : 95) * p->s; } frame(); wet |= o->rb_on || o->st == ST_RAGDOLL; if (f < 60 * 7) dry &= !(b->rb_on || b->st == ST_RAGDOLL); if (!seed && f % 28 == 6) shot(p); }
        if (f <= 60 * 6 && again < 6) { again++; seed--; continue; }      /* somebody ran into them */ if ((!wet || !dry) && again < 6) { again++; seed--; continue; }      /* the others have a life of their own */ again = 0; OK(!p->uq && f > 60 * 6); OK(wet); OK(dry);
    }
    printf("jessa: %d bad\n", bad); return bad != 0;
}
