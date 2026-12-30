/* "Verity cheese pull": every friend is pulled in two, stays down until revived, and is whole again after it; and whatever comes in between
 * (picked up, shot, sent home, made bigger, the monster sent home) leaves nobody in pieces who is not dead.
 * cc -g -O1 -w -fsanitize=address,undefined -fno-sanitize=shift,alignment -Isrc tests/cheese_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm; run it with a part (0..7) */
#define main test_core_main
#include "test_core.c"
#undef main
static int bad;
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
#define OK(x) do { if (!(x)) { printf("FAIL who %d line %d: %s\n", who, __LINE__, #x); bad++; } } while (0)
static void put(Pet *q, double x) { if (q->uq) uq_end(q); end_inter(q); q->rb_on = q->limbs = 0; q->px = x; q->py = WORK_B; q->plat = 0; q->angle = q->vx = q->vy = q->hop = 0; q->facing = rnd(0, 1); if (!q->facing) q->facing = -1; set_state(q, ST_STAND, 900); }
/* the monster gets hold of p and starts to pull (p may be busy or gone when it comes: again then) */
static int until(Pet *m, Pet *p)
{
    for (int k = 0; k < (g_cheese ? 20 : 2); k++) {
        g_duel.bored = 0;                               /* (Seth may have talked his way out of the last one) */
        put(m, 600); put(p, 720); uq_begin(m, UQ_MONSTER);
        for (int f = 0; f < 60 * 25 && m->uq == UQ_MONSTER; f++) { frame(); if (p->st == ST_STAND) set_state(p, ST_STAND, 900); if (m->uq_ph == 8 && m->uq_with == p->who) return 1; }
    }
    return 0;
}
int main(int c, char **v)
{
    int part = c > 1 ? atoi(v[1]) : 0; srand(7 + part); work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = 5; g_cy = 5; g_uq_hold_random = 1; int who = -1;
    OK(!g_cheese); handle_cmd(NULL, IDM_CHEESE); OK(g_cheese == 1);
    for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
    for (who = part; who < WHO_CUSTOM0; who += 8) {
        if (who == WHO_VERITY) continue;
        Pet *m = &g_pets[WHO_VERITY], *p = &g_pets[who]; if (!m->alive) spawn(WHO_VERITY, NULL); if (!p->alive) spawn(who, NULL); for (int f = 0; f < 250; f++) frame();
        if (who < 8) { g_cheese = 0; OK(!until(m, p) && !p->dead); g_cheese = 1; for (int f = 0; f < 200; f++) frame(); } g_cheese_now = 1;
        OK(until(m, p)); int n = 0; while (!p->dead && n++ < 400) frame();
        OK(p->dead && p->cut == 2 && p->limbs && p->st == ST_RAGDOLL && m->uq == UQ_MONSTER); for (int f = 0; f < 60 * 8; f++) frame(); OK(p->dead && p->cut == 2);
        for (int i = 0; i < p->nrb; i++) OK(p->rb[i].x > -60 && p->rb[i].x < SW + 60 && p->rb[i].y < WORK_B + 40 && p->rb[i].y == p->rb[i].y);
        handle_cmd(NULL, IDM_REVIVE_ALL); OK(!p->dead); for (int f = 0; f < 60 * 4 && p->st != ST_STAND; f++) frame(); OK(!p->cut && !p->limbs && !p->rb_on && p->alive);
        /* told to do it (Pet AI): every time, no luck involved; and only thrown if that was asked for */
        g_cheese_now = 0; for (int toss = 0; toss < (who < 8 ? 2 : who < 16); toss++) {
            put(m, 600); put(p, 720); OK(sp_start(m, &who, 1)); g_sp.toss = toss; int cut = 0;
            for (int f = 0; f < 60 * 60 && g_sp.on; f++) { frame(); cut |= p->dead && p->cut == 2; }
            OK(cut == !toss); OK(!g_sp.on && !g_cheese_now); if (p->dead) handle_cmd(NULL, IDM_REVIVE_ALL); for (int f = 0; f < 60 * 6 && (p->st != ST_STAND || p->uq); f++) frame();
        } g_cheese_now = 1;
        /* in the middle of it */
        int k = (who + who / 8) % 6; OK(until(m, p)); for (int f = rnd(5, 140); f > 0; f--) frame();
        if (k == 0) { p->down_x = (int)p->px; p->down_y = (int)p->py; begin_drag(p); for (int f = 0; f < 60; f++) frame(); end_drag(p); } else if (k == 1) despawn(p); else if (k == 2) despawn(m); else if (k == 3) { handle_cmd(NULL, IDM_BIG); } else if (k == 4) shoot_pet(p, p->px, p->py); else pet_knock(m, 700, -500, 0);
        for (int f = 0; f < 60 * 6; f++) { frame(); OK(!p->alive || !p->cut || (p->cut == 1 ? p->st == ST_BRIDGE && m->uq_ph == 8 : p->dead || p->st == ST_GETUP)); if (bad > 9) return 1; }
        /* two pieces, and then all sorts of things with them */
        if (p->alive && p->dead) handle_cmd(NULL, IDM_REVIVE_ALL); if (!m->alive) spawn(WHO_VERITY, NULL); if (!p->alive) spawn(who, NULL); handle_cmd(NULL, IDM_MEDIUM); for (int f = 0; f < 300; f++) frame();
        OK(until(m, p)); n = 0; while (!p->dead && n++ < 400) frame(); for (int f = rnd(0, 200); f > 0; f--) frame();
        shoot_pet(p, p->rb[0].x, p->rb[0].y); for (int f = 0; f < 40; f++) frame(); OK(p->dead && p->cut == 2);
        if (!p->dead || p->nrb < 1) return 1; p->down_x = (int)p->rb[p->nrb - 1].x; p->down_y = (int)p->rb[p->nrb - 1].y; begin_drag(p); for (int f = 0; f < 240; f++) frame(); end_drag(p); for (int f = 0; f < 120; f++) frame(); OK(p->dead);
        if (who & 4) { handle_cmd(NULL, IDM_BIG); for (int f = 0; f < 60; f++) frame(); handle_cmd(NULL, IDM_MEDIUM); }
        for (int f = 0; f < 60; f++) frame(); handle_cmd(NULL, IDM_REVIVE_ALL); for (int f = 0; f < 60 * 8 && (p->rb_on || p->cut); f++) frame(); OK(!p->dead && !p->cut);
        despawn(p);
    }
    printf("cheese %d: %d bad\n", part, bad); return bad != 0;
}
