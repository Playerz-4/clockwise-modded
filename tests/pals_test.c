/* The pet bee and the pet cat: everybody walks about, is thrown and gets up with both; neither may get lost.
   cc -g -O1 -w -fsanitize=address,undefined -fno-sanitize=shift,alignment -Isrc tests/pals_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm -o pals && ./pals */
#define main core_main
#include "test_core.c"
#undef main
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
    int bad = 0, n = 0, from = argc > 1 ? atoi(argv[1]) : 0, step_ = argc > 2 ? atoi(argv[2]) : 1;
    work_r = SW; work_b = WORK_B; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats();
    for (int w = from; w < WHO_COUNT; w += step_) {
        if (!who_exists(w)) continue;
        for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
        srand(w); spawn(w, NULL); Pet *p = &g_pets[w]; n++;
        handle_cmd(p, IDM_BEE); handle_cmd(p, IDM_CAT);
        double far_ = 0; unsigned looked = 0, frames = 0; int flew = 0, jumped = -1000;
        for (int f = 0; f < 60 * 40; f++) {
            frame();
            if (!p->alive) break;
            if (f == 600) pet_knock(p, 500, -900, 0);
            flew |= p->rb_on; looked |= 1u << p->bee_view; frames |= 1u << p->cat_fr;
            if (p->uq) jumped = f;                    /* a move of its own may jump it across the screen: they get 2 s to catch up */
            if (f < 120 || (f > 590 && f < 1200) || !on_ground(p) || f - jumped < 120) continue;
            double b = hypot(p->bee_x - p->px, p->bee_y - p->py) / p->s, c = hypot(p->cat_x - p->px, p->cat_y - p->py) / p->s;
            if (b > far_) far_ = b; if (c > far_) far_ = c;
        }
        int ok = p->alive && p->bee_on && p->cat_on && flew && far_ < 800 && (frames >> CAT_SCREAM & 1);
        printf("%s %d %ls: far %.0f looked %x cat %x flew %d\n", ok ? "ok  " : "FAIL", w, CHARS[w].name, far_, looked, frames, flew);
        bad += !ok;
        if (p->alive) { handle_cmd(p, IDM_BEE); handle_cmd(p, IDM_CAT); frame(); if (p->bee_on || p->cat_on) { printf("FAIL %d: did not leave\n", w); bad++; } }
    }
    printf("%d pets, %d bad\n", n, bad); return bad != 0;
}
