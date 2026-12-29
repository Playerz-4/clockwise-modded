/* Friends swinging on ropes: with CW_BIG_CANVAS (Windows) the picture has to be the same as without it, pixel for pixel, and the window must not move.
 * cc -O2 -w -DCW_CURSOR_GRAB [-DCW_BIG_CANVAS] -Isrc tests/rope_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm -o /tmp/rt && /tmp/rt > a.txt */
#define CW_ROPE 1
#define CW_ROPE_RASTER 1
#define main test_core_main
#include "test_core.c"
#undef main
static void plat_rope(int id, const int *xy, int n) { (void)id; (void)xy; (void)n; }
static double g_ac;
static int mouse_buttons(void) { return 0; }
static void cursor_warp(int x, int y) { g_cx = x; g_cy = y; }
static void frame(void)
{
    int legacy = 0, refreshed = 0;
    g_ac += FRAME_DT * 1000.0;
    if (g_ac >= TICK_MS) { g_ac -= TICK_MS; legacy = 1; }
    if (legacy) { refreshed = (++g_tick % 2) == 0; if (refreshed) refresh_plats(); }
    core_frame(legacy, refreshed);
}
int main(void)
{
    static const int W[] = { WHO_BURRITO, WHO_ROCK, WHO_SARAH }; int moves = 0;
    work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = 640; g_cy = 60; srand(5);
    for (int i = 0; i < 3; i++) { spawn(W[i], NULL); Pet *p = P(W[i]); p->mon_l = p->mon_t = 0; p->mon_r = SW; p->mon_b = SH; }
    for (int f = 0; f < 200; f++) frame();
    for (int i = 0; i < 3; i++) { g_rope_cx = g_cx; g_rope_cy = g_cy; rope_attach(P(W[i]), 170 * P(W[i])->s); }
    if (!P(WHO_BURRITO)->rope) { printf("not on the rope\n"); return 1; }
    int ox = 0, oy = 0;
    for (int f = 0; f < 900; f++) {
        g_cx = 640 + (int)(330 * sin(f * 0.045)); g_cy = 90 + (int)(60 * sin(f * 0.031)); frame();
        Pet *p = P(WHO_BURRITO); if (f > 5 && (p->pv_x != ox || p->pv_y != oy)) moves++; ox = p->pv_x; oy = p->pv_y;
        if (f == 500) rope_detach(P(WHO_ROCK));
        if (f % 5 == 0) { compose(); uint64_t h = 1469598103934665603u; for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) h = (h ^ (fb[y][x] & 0xffffff)) * 1099511628211u; printf("%d %016llx\n", f, (unsigned long long)h); }
    }
    fprintf(stderr, "Burrito's window moved %d times\n", moves);
#ifdef CW_BIG_CANVAS
    return moves != 0;
#endif
    return 0;
}
