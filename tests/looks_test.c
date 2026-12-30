/* The two with a second look: Verity is a ball again whatever happens to the monster, nobody stays in its hands, 99aka69 turns red and blue again,
 * and he threatens to remove miku slime when Aaden is near. looks_test [first seed] [seeds] [1: only the jumps] */
static int g_slimes, g_said_slime;
static int g_reviews;
#define SAY_HOOK(t) if (wcsstr(t, L"horrible") || wcsstr(t, L"dude. turn") || wcsstr(t, L"mixed") || wcsstr(t, L"nah this") || wcsstr(t, L"sounds better")) g_reviews++; if (wcsstr(t, L"miku slime")) { g_slimes++; g_said_slime = 1; }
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
    if (p->uq) uq_end(p); end_inter(p); p->uq = 0; p->pup = PUP_NONE; p->rb_on = 0; p->limbs = 0; p->px = x; p->plat = 0; p->angle = 0; p->vx = p->vy = p->hop = 0; p->think = 0; p->jumping = p->popping = 0;
    p->dead = 0; p->hp = HP_MAX; p->nwounds = p->bleed_left = p->fright = p->stag_t = 0; set_state(p, ST_STAND, 60); p->py = ground_y(p) - frame_low(p, F_STAND);
}
static int stuck(void) { for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive && g_pets[i].st == ST_BRIDGE && g_pets[i].pup == PUP_MONSTER) return 1; return 0; }
int main(int c, char **v)
{
    g_dir = getenv("PICS"); int only = c > 3 ? atoi(v[3]) : 0, s0 = c > 1 ? atoi(v[1]) : 1, sn = c > 2 ? atoi(v[2]) : 8, bad = 0, held = 0, slime = 0;
    work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = g_cy = 5;
    for (int seed = s0; seed < s0 + sn && !only; seed++) for (int cut = 0; cut < 8; cut++) {          /* taken away after cut seconds: 7 = never */
        srand(seed * 50 + cut); for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
        put(WHO_VERITY, 500); put(WHO_CLOCKWISE, 620); put(WHO_BURRITO, 380); Pet *p = P(WHO_VERITY); uq_begin(p, UQ_MONSTER); int f = 0, was = 0;
        for (; f < 60 * 45; f++) {
            frame(); was |= stuck();
            if (cut < 7 && f == 60 + cut * 60) { if (seed % 3 == 0) pet_knock(p, 300, -300, 0); else if (seed % 3 == 1) { g_weapon = 0; shoot_pet(p, p->px, p->py + 60 * p->s); } else despawn(&g_pets[WHO_CLOCKWISE]); }
            if (cut == 7 && !p->uq) break;
        }
        for (int k = 0; k < 60 * 60 && p->alive && !p->dead && p->set == SET_VERITYM; k++) frame();
        held += was;
        if (stuck() || (p->alive && !p->dead && p->set != SET_VERITY)) { printf("seed %d cut %d: %s\n", seed, cut, stuck() ? "somebody still held" : "still a monster"); bad++; }
    }
    for (int seed = s0; seed < s0 + sn && !only; seed++) {
        srand(seed); for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
        put(WHO_AKA, 500); put(WHO_AADEN, 600); Pet *k = P(WHO_AKA); uq_begin(k, UQ_RED); int red = 0, blue = 0;
        for (int f = 0; f < 60 * 240; f++) { frame(); if (k->set == SET_AKA99RED) red = 1; else if (red) blue = 1; }
        if (!red || !blue) { printf("seed %d: red %d, blue again %d\n", seed, red, blue); bad++; }
        put(WHO_AADEN, k->px + 40); g_said_slime = 0; pet_knock(k, 200, -200, 0); if (!g_said_slime) { printf("seed %d: Aaden got away with it\n", seed); bad++; }
    }
    int air[4] = { 0 }, slip = 0, shot = 0, joy = 0;                                       /* Jumpline: every kind of jump ends on her feet, yes and no both end well */
    for (int seed = s0; seed < s0 + sn; seed++) for (int what = 0; what < 7; what++) {
        srand(seed * 9 + what); g_uq_hold_random = 1; for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
        static const int W[3] = { WHO_TREY, WHO_BURRITO, WHO_AKA }; Pet *p, *o; put(WHO_JUMPLINE, what == 1 ? 250 : 500); p = P(WHO_JUMPLINE); int ow = W[(seed + what) % 3]; o = P(ow);
        for (int f = 0; f < 20; f++) frame();
        int ok = 0; double ox_ = 0, far_ = 0, up = 0, gx = ground_y(p); g_wish_say = what == 4;
        if (what == 0) { uq_begin(p, UQ_JUMPS); ok = 1; }
        else if (what == 1) for (int k = 0; k < 600 && !(ok = start_wall(p)); k++) frame();        /* (she may be busy at first) */
        else if (what == 2) { put(WHO_JUMPLINE, 500); put(ow, 620); put(WHO_MINA, 760); for (int k = 0; k < 600 && !(ok = start_headhop(p)); k++) frame(); }
        else if (what < 5) { put(ow, 700); for (int k = 0; k < 600 && !(ok = jp_wish(p)); k++) frame(); ox_ = o->px; }
        else { put(ow, 700); for (int k = 0; k < 900 && !(ok = what == 5 ? jp_wish(p) : start_wall(p)); k++) frame(); }       /* 5, 6: taken away in the middle of it */
        double ox = ox_ ? ox_ : o->px; int f = 0;
        for (; f < 60 * 40 && ok && (f < 10 || p->uq || p->st == ST_BRIDGE); f++) {
            frame(); up = fmax(up, gx - p->py - p->hop); if (o->alive) far_ = fmax(far_, fabs(o->px - ox));
            if (f % 6 == 0) { char nm[20]; snprintf(nm, sizeof nm, "j%d_", what); if (seed == s0 && what < 5) picture(nm, f / 6); }
            if (what > 4 && f == 60 + seed * 23) pet_knock(what == 5 && seed % 2 ? o : p, 300, -300, 0);
            if (what < 5 && (p->rb_on || p->st == ST_RAGDOLL)) { if (what != 2 || ++slip > 1 + sn / 3) { printf("seed %d jump %d: she fell over\n", seed, what); bad++; } break; }        /* (off a head that walks away: now and then) */
            if (p->px < 0 || p->px > SW) { printf("seed %d jump %d: off the screen\n", seed, what); bad++; break; }
        }
        if (!ok || f >= 60 * 40 || (what < 3 && up < 30 * p->s)) { printf("seed %d jump %d: started %d, %d frames, %.0f high\n", seed, what, ok, f, up); bad++; }
        else if (what < 3) air[what]++;
        if (what == 3) for (f = 0; f < 60 * 3; f++) { frame(); if (o->alive) far_ = fmax(far_, fabs(o->px - ox)); }
        if (what == 3) { if (far_ < 100) { printf("seed %d: the shotgun moved them %.0f\n", seed, far_); bad++; } else shot++; }
        if (what == 4) { if (far_ > 60) { printf("seed %d: shot after a yes (%.0f)\n", seed, far_); bad++; } else joy++; }
        g_wish_say = -1; g_uq_hold_random = 0;
    }
    for (int seed = s0; seed < s0 + 2; seed++) for (int i = 0; i < 2; i++) {                /* RFM listens to one of his own, and to a friend's */
        srand(seed); g_uq_hold_random = 1; for (int k = 0; k < WHO_COUNT; k++) if (g_pets[k].alive) despawn(&g_pets[k]);
        put(WHO_RFM, 500); Pet *p = P(WHO_RFM); g_reviews = 0; if (i) { set_state(p, ST_STAND, 900); put(WHO_PINK, 650); uq_begin(P(WHO_PINK), UQ_IPOD); } else uq_begin(p, UQ_LISTEN);
        for (int f = 0; f < 60 * 9; f++) { frame(); if (i) p->b_life = p->b_life > 0 && !g_reviews ? 0 : p->b_life; if (!i && seed == s0 && f % 20 == 0) picture("rfm_", f / 20); }
        if (!g_reviews || p->uq) { printf("seed %d: RFM had nothing to say about %s\n", seed, i ? "the mango song" : "it"); bad++; }
        if (i) { for (int k = 0; k < WHO_COUNT; k++) if (g_pets[k].alive) despawn(&g_pets[k]); for (int f = 0; f < 60 * 32; f++) frame(); }        /* one review in half a minute */
        g_uq_hold_random = 0;
    }
    printf("jumps %d %d %d, shot %d, happy %d\n", air[0], air[1], air[2], shot, joy);
    printf("held in %d of %d, miku slime %d times, %d bad\n", held, sn * 8, g_slimes, bad); return bad || (!only && (!held || !g_slimes)) || !shot || !joy;
}
