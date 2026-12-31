/* Monster Verity bashes somebody's head against a window (or the floor), and stomps on them: they are dead after it, whole again when revived,
 * and whatever comes in between leaves nobody hanging in the air. Only with "Verity cheese pull" switched on.
 * bash_test [part 0..7] [picture.ppm] */
#define main test_core_main
#include "test_core.c"
#undef main
static double g_ac; static int bad, who, walls, floors, jumped, all;
#define OK(x) do { if (!(x)) { bad++; printf("FAIL who %d line %d: %s\n", who, __LINE__, #x); } } while (0)
static FILE *film, *film2; static int fx, fy; enum { AW = 420, AH = 330, NX = 5, NY = 4 };
static void frame(void)
{
    int l = 0, r = 0; g_ac += FRAME_DT * 1000.0; if (g_ac >= TICK_MS) { g_ac -= TICK_MS; l = 1; } if (l) { r = (++g_tick % 2) == 0; if (r) refresh_plats(); } core_frame(l, r);
    if (l) { int rc[4]; bl_step(&g_blood, NULL, 0); if (film || film2 || g_tick % 8 == 0) bl_draw(&g_blood, g_blood_bits, rc); }
}
static void shot(Pet *p)
{
    if (!film || fy >= NY) return; static unsigned char o[AH * NY][AW * NX][3]; compose();
    for (int y = 0; y < AH; y++) for (int x = 0; x < AW; x++) { int X = (int)p->px - AW / 2 + x, Y = SH - AH - 20 + y; uint32_t c = X < 0 || Y < 0 || X >= SW || Y >= SH ? 0 : fb[Y][X]; unsigned char *q = o[fy * AH + y][fx * AW + x]; q[0] = c >> 16; q[1] = c >> 8; q[2] = c; }
    if (++fx == NX) { fx = 0; if (++fy == NY) { fprintf(film, "P6 %d %d 255\n", AW * NX, AH * NY); fwrite(o, 1, sizeof o, film); fclose(film); film = NULL; } }
}
static void put(Pet *q, double x) { if (q->uq) uq_end(q); end_inter(q); q->rb_on = q->limbs = 0; q->px = x; q->py = WORK_B; q->plat = 0; q->angle = q->vx = q->vy = q->hop = 0; q->facing = rnd(0, 1) ? 1 : -1; set_state(q, ST_STAND, 900); }
/* until he has them by the head */
static int until(Pet *m, Pet *p)
{
    for (int k = 0; k < 20; k++) {
        g_duel.bored = g_tick + 99999; put(m, 520); put(p, 640); if (!sp_start(m, &who, 1)) { for (int f = 0; f < 120; f++) frame(); continue; } g_sp.toss = 11;
        for (int f = 0; f < 60 * 25 && g_sp.on; f++) { frame(); if (m->uq == UQ_MONSTER && m->uq_ph == MON_BASH && m->uq_a && m->uq_with == who) { if (g_bash.wall) walls++; else floors++; return 1; } }
    }
    return 0;
}
static int x2, y2, eaten;
#define shot2 shot
int main(int c, char **v)
{
    int part = c > 1 ? atoi(v[1]) : 0; if (c > 2) film = fopen(v[2], "wb"); if (c > 3) film2 = fopen(v[3], "wb"); srand(11 + part); work_r = SW; work_b = WORK_B; core_init(); bl_init(&g_blood, SW, WORK_B, 1.0f); g_cx = g_cy = 5; g_uq_hold_random = 1; g_winmove = 0; g_mon_next = 1;
    wins[0].x0 = 800; wins[0].x1 = 1250; wins[0].y0 = 380; wins[0].y1 = WORK_B - 10; wins[1].alive = 0; refresh_plats(); g_cheese = 1; Pet *m = &g_pets[WHO_VERITY];
    for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
    for (who = part; who < WHO_CUSTOM0 && bad < 10; who += getenv("FEW") ? 24 : 8) {
        if (who == WHO_VERITY) continue; Pet *p = &g_pets[who]; g_size = who / 4 % 3 == 1 ? SIZE_TINY : who / 4 % 3 == 2 ? SIZE_BIG : SIZE_MEDIUM; wins[0].alive = who / 4 % 4 != 3;
        if (m->alive) despawn(m); spawn(WHO_VERITY, NULL); spawn(who, NULL); for (int f = 0; f < 250; f++) frame();
        OK(until(m, p)); int f, st = 0, up = 0; double low = 0;
        for (f = 0; f < 60 * 15 && m->uq == UQ_MONSTER && (m->uq_ph == MON_BASH || m->uq_ph == MON_STOMP); f++) { frame(); if (m->uq_ph == MON_STOMP) { st |= p->dead; up |= m->hop < -30 * m->s; } if (f % 12 == 3) shot(m); }
        jumped += up; all++; OK(st && p->dead && !p->cut && p->nwounds > 0 && m->hop == 0); for (f = 0; f < 200; f++) frame(); OK(p->dead); for (int i = 0; i < p->nrb; i++) { OK(p->rb[i].x > -60 && p->rb[i].x < SW + 60 && p->rb[i].y < WORK_B + 40); }
        handle_cmd(NULL, IDM_REVIVE_ALL); for (f = 0; f < 60 * 8 && (p->rb_on || p->st != ST_STAND); f++) frame(); OK(!p->dead && !p->rb_on && !p->nwounds && p->st != ST_BRIDGE);
        /* pulled in two, and the upper half is eaten. All of it is back when revived */
        int ate = 0; for (int tr = 0; tr < 20 && !ate; tr++) {
            if (p->dead) handle_cmd(NULL, IDM_REVIVE_ALL); for (f = 0; f < 60 * 8 && (p->rb_on || m->uq); f++) frame(); g_duel.bored = g_tick + 99999; put(m, 520); put(p, 640); if (!sp_start(m, &who, 1)) continue; g_sp.toss = 12;
            for (f = 0; f < 60 * 40 && g_sp.on; f++) { frame(); if (film2 && m->uq_ph == MON_EAT && f % 9 == 0) { FILE *a = film; int x = fx, y = fy; film = film2; fx = x2; fy = y2; shot2(m); film2 = film; x2 = fx; y2 = fy; film = a; fx = x; fy = y; } if (p->dead && p->cut == 2 && p->eaten) ate = 1; }
        }
        OK(ate && p->dead); eaten += ate; for (f = 0; f < 120; f++) frame(); if (p->rb_on && p->nrb) { p->down_x = (int)p->rb[p->nrb - 1].x; p->down_y = (int)p->rb[p->nrb - 1].y; begin_drag(p); for (f = 0; f < 60; f++) frame(); OK(cut_low(p, p->pin.body)); end_drag(p); for (f = 0; f < 60; f++) frame(); } for (int i = 0; i < p->nrb; i++) { OK(p->rb[i].x > -90 && p->rb[i].x < SW + 90 && p->rb[i].y == p->rb[i].y); }
        handle_cmd(NULL, IDM_REVIVE_ALL); for (f = 0; f < 60 * 8 && (p->rb_on || p->st != ST_STAND); f++) frame(); OK(!p->dead && !p->cut && !p->rb_on);
        OK(until(m, p)); int k = who / 4 % 7; for (f = rnd(3, 230); f > 0; f--) frame();       /* in the middle of it */
        if (k == 0) { p->down_x = (int)p->px; p->down_y = (int)p->py; begin_drag(p); for (f = 0; f < 60; f++) frame(); end_drag(p); } else if (k == 1) despawn(p); else if (k == 2) despawn(m); else if (k == 3) handle_cmd(NULL, IDM_BIG); else if (k == 4) shoot_pet(p, p->px, p->py); else if (k == 5) { wins[0].alive = 0; } else { m->down_x = (int)m->px; m->down_y = (int)m->py; begin_drag(m); for (f = 0; f < 60; f++) frame(); end_drag(m); }
        for (f = 0; f < 60 * 12; f++) frame(); OK(!p->alive || p->st != ST_BRIDGE || p->pup != PUP_MONSTER || m->uq == UQ_MONSTER); 
        if (p->alive) { if (p->dead) handle_cmd(NULL, IDM_REVIVE_ALL); for (f = 0; f < 60 * 12 && (p->rb_on || p->uq); f++) frame(); OK(!p->dead && !p->cut); OK(!p->nwounds || p->hp < HP_MAX); despawn(p); }
    }
    OK(jumped >= all - 2);         /* (now and then somebody slides away too far) */
    printf("bash: %d walls, %d floors, %d eaten, %d bad\n", walls, floors, eaten, bad); return bad != 0;
}
