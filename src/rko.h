/* The RKO, out of nowhere: somebody sprints up to a friend, leaps, turns round in the air with an arm over their neck, and both of them
 * go down flat, head to head. Everybody can do it to everybody. Included by uniques.h, after rolling.h (zap_ok). */
static int rko_room(Pet *p, Pet *o)                     /* the two of them have to fit, lying down */
{
    double l, r; int el, er; walk_bounds(p, &l, &r, &el, &er); return r - l > stand_height(p) + stand_height(o);
}
static int rko_begin(Pet *p, int who)                   /* who: -1: whoever is nearest */
{
    if (!uq_free(p)) return 0;
    if (who < 0) { double best = 1200 * p->s; for (int i = 0; i < WHO_COUNT; i++) if (zap_ok(p, &g_pets[i]) && rko_room(p, &g_pets[i]) && fabs(g_pets[i].px - p->px) < best) { best = fabs(g_pets[i].px - p->px); who = i; } }
    if (who < 0 || !zap_ok(p, &g_pets[who]) || !rko_room(p, &g_pets[who])) return 0;
    uq_begin(p, UQ_RKO); p->uq_with = who; return 1;
}
/* turned by a round his middle, which is at (x, y): the picture itself turns round his anchor */
static void rko_put(Pet *p, double x, double y, double a)
{
    double d = frame_low(p, F_STAND) - stand_height(p) * 0.5; p->angle = a; p->px = x - d * sin(a); p->hop = y - d * cos(a) - p->py;
}
static double rko_floor(Pet *p) { return p->py + frame_low(p, F_STAND); }
static void rko_free(Pet *o, double vx, double vy) { pup_drop(o, vx, vy); }
/* uq_b: which way he faced as he leapt; uq_x: where the heads meet; uq_a: where he took off; uq_len: where the other one stood */
static int rko_step(Pet *p, int t, double l, double r)
{
    int sec = TPS; double s = p->s, f = p->uq_b, hp = stand_height(p) * 0.5; Pet *o = p->uq_with >= 0 && p->uq_with < WHO_COUNT ? &g_pets[p->uq_with] : NULL;
    int held = o && puppet_of(o->who, PUP_RKO); double ho = o ? stand_height(o) * 0.5 : 0;
    if (p->uq_ph == 0) {                                /* over there, at a sprint */
        if (!o || !o->alive || o->dead || t > 9 * sec) return 0;
        double d = o->px - p->px, near_ = 105 * s; if (d) p->facing = d < 0 ? -1 : 1; p->frame = F_STAND;
        if (!zap_ok(p, o)) return t < 5 * sec;
        if (o->st == ST_STAND && !o->uq && o->st_dur - o->st_t < 20) o->st_dur = o->st_t + 30;
        if (fabs(d) > near_ + 6 * s) { double to = clampd(p->px + p->facing * fmin(13 * s * 30 / TPS, fabs(d) - near_), l, r); if (fabs(to - p->px) > 0.01) { p->px = to; p->frame = XF_SPRINT0 + (t / 2) % 8; return 1; } }
        if (!rko_room(p, o)) return 0;
        end_inter(o); if (o->uq) uq_end(o); f = p->uq_b = p->facing; p->uq_a = p->px; p->uq_len = o->px;
        pup_begin(o, PUP_RKO); o->uq_with = p->who; o->facing = -p->facing;
        p->uq_x = clampd(o->px - f * 10 * s, f > 0 ? l + 2 * hp : l + 2 * ho, f > 0 ? r - 2 * ho : r - 2 * hp);
        static const wchar_t *const W[] = { L"RKO!!!", L"RKO OUTTA NOWHERE!!!", L"OUTTA NOWHERE!!!", L"WATCH OUT WATCH OUT" }; say(p, W[rnd(0, 3)], 60);
        p->uq_ph = 1; p->uq_t = 0; return 1;
    }
    if (p->uq_ph <= 2 && !held) { p->angle = 0; p->hop = 0; return 0; }      /* somebody took them away: he lands on his feet */
    double fl = rko_floor(p), fo = held ? rko_floor(o) : fl;
    if (p->uq_ph == 1) {                                /* the leap, and round in the air */
        double u = fmin(1, t / (0.34 * sec)); p->frame = u < 0.6 ? XF_LEAP : XF_ANIM(AN_CHEER, 0); p->facing = u < 0.6 ? f : -f;
        rko_put(p, p->uq_a + (p->uq_x - f * 16 * s - p->uq_a) * u, fl - hp - sin(u * M_PI * 0.5) * 34 * s, 0);
        o->frame = F_SURPRISED; o->px = p->uq_len; o->hop = 0; o->angle = 0;
        if (u >= 1) { p->uq_ph = 2; p->uq_t = 0; }
        return 1;
    }
    if (p->uq_ph == 2) {                                /* down they go: he on his back, they on their face, the heads together */
        double u = fmin(1, t / (0.36 * sec)), a = M_PI * 0.5 * u * u * (3 - 2 * u), up = 34 * s * (1 - u * u), lp = fmin(hp, half_w(p) * 0.9), lo = fmin(ho, half_w(o) * 0.9);
        double x0 = p->uq_x - f * 16 * s; p->frame = XF_ANIM(AN_CHEER, 0); p->facing = -f; o->frame = F_FALL0; o->facing = -f;
        rko_put(p, x0 + (p->uq_x - f * hp - x0) * u, fl - hp + (hp - lp) * u * u - up, -f * a);
        rko_put(o, p->uq_len + (p->uq_x + f * (ho - 17 * s) - p->uq_len) * u, fo - ho + (ho - lo) * u * u - up * u * 0.8, f * a);
        if (u < 1) return 1;
        if (t < 0.36 * sec + 4) return 1;               /* (flat for a moment) */
        for (int i = 0; i < 7; i++) uq_bit(p, 8, uq_hx(p, F_STAND) + rnd(-20, 20), rnd(20, 60), 0.3 * rnd(-8, 8), 0.3 * rnd(3, 9));
        rko_free(o, f * rnd(120, 240) * o->s, -rnd(230, 340) * o->s); say(o, rnd(0, 2) ? pick(CHARS[o->who].thrown) : L"i did NOT see that coming", 60);
        p->uq_ph = 3; p->uq_t = 0; return 1;
    }
    if (p->uq_ph == 3) {                                /* lies there, then up with a kick */
        double lp = fmin(hp, half_w(p) * 0.9), u = clampd((t - 0.5 * sec) / (0.4 * sec), 0, 1), e = u * u * (3 - 2 * u); p->facing = -f; p->frame = u > 0 ? XF_LEAP : XF_ANIM(AN_CHEER, 0);
        rko_put(p, p->uq_x - f * hp, fl - lp - (hp - lp) * e - sin(u * M_PI) * 26 * s, -f * M_PI * 0.5 * (1 - e));
        if (u < 1) return 1;
        static const wchar_t *const AFTER[] = { L"OUT OF NOWHERE", L"and THAT is an RKO", L"1! 2! 3!", L"somebody ring the bell", L"nobody saw that coming" };
        p->angle = 0; p->hop = 0; p->uq_ph = 4; p->uq_t = 0; say(p, AFTER[rnd(0, 4)], 55); return 1;
    }
    p->facing = f; p->frame = t < sec * 1.2 ? XF_ANIM(AN_CHEER, (t / 6) % 2) : F_STAND; return t < 1.6 * sec;
}
static void rko_tick(void)                              /* whoever is held by nobody any more is let go */
{
    for (int i = 0; i < WHO_COUNT; i++) { Pet *o = &g_pets[i]; if (!puppet_of(i, PUP_RKO)) continue; Pet *p = &g_pets[o->uq_with]; if (!p->alive || p->uq != UQ_RKO || p->uq_ph < 1 || p->uq_ph > 2 || p->uq_with != i) rko_free(o, 0, -80 * o->s); }
}
/* now and then by themselves (gangs.h): somebody who has a friend in reach */
static int rko_random(void)
{
    for (int tries = 0; tries < 30; tries++) { Pet *p = &g_pets[rnd(0, WHO_COUNT - 1)]; if (p->alive && !on_task(p) && rko_begin(p, -1)) return 1; }
    return 0;
}
