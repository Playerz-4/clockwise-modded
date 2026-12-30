/* The special moves on asked-for targets, one after another, and what a shot or a stab does to somebody.
 * cc -O2 -w -Isrc tests/special_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm -o /tmp/st && /tmp/st [folder for pictures] [first seed] [seeds] [which] */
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
int main(int c, char **v)
{
    g_dir = c > 1 ? v[1] : NULL; int s0 = c > 2 ? atoi(v[2]) : 1, sn = c > 3 ? atoi(v[3]) : 2, only = c > 4 ? atoi(v[4]) : -1, bad = 0;        /* fourth: 0-11 one of the moves, 12 the hits */
    static const int WHO[] = { WHO_CIRCUIT, WHO_CCW, WHO_ROCK, WHO_ELENA, WHO_SETH, WHO_WEBSIM, WHO_TREY, WHO_KAI, WHO_SARAH, WHO_TREY, WHO_VERITY, WHO_JUMPLINE }, T[] = { WHO_MINA, WHO_PINK, WHO_CLOCKWISE, WHO_BRANDON, WHO_DEW };
    work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = g_cy = 5; g_uq_hold_random = 1;
    for (int seed = s0; seed < s0 + sn; seed++) for (int k = 0; k < 12; k++) {
        if (only >= 0 && only != k) continue;
        srand(seed * 100 + k); sp_stop();
        for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
        put(WHO[k], 500); for (int i = 0; i < 5; i++) put(T[i], 120 + i * 190 + (i > 1 ? 120 : 0));
        for (int f = 0; f < 30; f++) frame();
        int hit[5] = { 0 }, n = 0, f = 0, up = 0; char nm[20]; snprintf(nm, sizeof nm, "s%d_", k);
        if (!sp_start(P(WHO[k]), T, k == 9 ? 0 : 5)) { printf("seed %d: %ls did not start\n", seed, CHARS[WHO[k]].name); bad++; continue; }
        for (; f < 60 * 200 && g_sp.on; f++) {
            if (getenv("TRACE") && f % 60 == 0) printf("  %ds i%d t%d busy%d tries%d st%d uq%d | %d st%d uq%d rb%d x%.0f\n", f / 60, g_sp.i, g_sp.t, g_sp.busy, g_sp.tries, P(WHO[k])->st, P(WHO[k])->uq, g_sp.m[g_sp.i], P(g_sp.m[g_sp.i])->st, P(g_sp.m[g_sp.i])->uq, P(g_sp.m[g_sp.i])->rb_on, P(g_sp.m[g_sp.i])->px);
            frame(); for (int i = 0; i < 5; i++) { Pet *o = P(T[i]); if (WHO[k] == WHO_KAI ? (g_fly.on && (g_fly.m[0] == T[i] && g_fly.n > 0 || g_fly.m[1] == T[i] && g_fly.n > 1 || g_fly.m[2] == T[i] && g_fly.n > 2 || g_fly.m[3] == T[i] && g_fly.n > 3)) : o->rb_on) hit[i] = 1; }
            if (seed == s0 && f % 24 == 0 && f < 60 * 14) picture(nm, f / 24);
        }
        for (int i = 0; i < 5; i++) n += hit[i];
        printf("seed %d %-16ls %d of 5 in %d s%s\n", seed, CHARS[WHO[k]].name, n, f / 60, g_sp.on ? "  STILL GOING" : "");
        if (g_sp.on || ((k < 8 || k >= 10) && n < 4)) bad++;
    }
    /* shots and stabs: leg, arm, body, head with everything */
    for (int seed = s0; seed < s0 + sn; seed++) for (int w = 0; w < GUN_COUNT; w++) for (int part = 0; part < 4; part++) {
        if (only >= 0 && only != 12) continue;
        static const int J[] = { 9, 5, 2, 0 }; srand(seed * 77 + w * 10 + part);
        for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
        put(WHO_PINK, 640); put(WHO_MINA, 900); Pet *p = P(WHO_PINK); for (int f = 0; f < 20; f++) frame();
        put(WHO_PINK, 640); g_weapon = w; g_cx = 600; g_cy = 600; float pts[11][2]; world_pts(p, pts); double x0 = p->px;
        shoot_pet(p, pts[J[part]][0], pts[J[part]][1]); int fell = p->rb_on, h = hurt(p), ran = 0; char nm[20]; snprintf(nm, sizeof nm, "w%d%d_", w, part);
        for (int f = 0; f < 60 * 20; f++) { frame(); if (p->st == ST_WALK && p->run_t > 0 && (hurt(p) & 1)) ran = 1; if (seed == s0 && f < 60 * 8 && f % 4 == 0 && (f < 40 || f % 60 == 0)) picture(nm, f / 4); if (!(p->px == p->px) || p->px < -50 || p->px > SW + 50) { bad++; printf("lost\n"); break; } }
        printf("seed %d %-12ls %s: %s, hurt %d, moved %.0f, now state %d%s\n", seed, WEAPONS[w].name, part == 0 ? "leg" : part == 1 ? "arm" : part == 2 ? "body" : "head", fell ? "fell" : "stumbled", h, p->px - x0, p->st, p->dead ? " (down)" : "");
        if (!p->nwounds || (!p->dead && p->rb_on && p->st == ST_RAGDOLL) || ran || (!h && !p->dead)) { printf("   WRONG\n"); bad++; }
    }
    printf("%d bad\n", bad); return bad != 0;
}
