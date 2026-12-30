/* Loco Sunds: bones thrown one after another, and two gaster blasters in green hats. Both on somebody else, who gets up again.
 * Included by uniques.h, after rolling.h (zap_ok). uq_ph 0: getting to the right distance, 3: a few words first (sometimes), 1: at it, 2: done. uq_b: how far off they stand (canvas units, forwards) */
#define SUNDS_BONES 5
static int sunds_begin(Pet *p, int who, int kind)       /* who: -1: whoever is nearest; kind: UQ_BONES or UQ_GASTER */
{
    if (!uq_free(p)) return 0;
    if (who < 0) { double best = 1200 * p->s; for (int i = 0; i < WHO_COUNT; i++) if (zap_ok(p, &g_pets[i]) && fabs(g_pets[i].px - p->px) < best) { best = fabs(g_pets[i].px - p->px); who = i; } }
    if (who < 0 || !zap_ok(p, &g_pets[who])) return 0;
    static const wchar_t *const W[] = { L"do you wanna have an interesting time", L"do you wanna have an interesting time", L"on days like these, kids like you, should be eating mangos", L"heh. catch", L"i have a bone to pick with you" };
    uq_begin(p, kind); p->uq_with = who; say(p, W[rnd(0, 4)], 70); return 1;
}
static double sunds_at(int i) { return (0.7 + i * 0.2) * TPS; }        /* when bone i leaves */
#define SUNDS_FLY (0.2 * TPS)
#define SUNDS_FIRE (1.0 * TPS)
#define SUNDS_OUT (1.75 * TPS)
static int sunds_step(Pet *p, int t, double l, double r)
{
    int sec = TPS, bones = p->uq == UQ_BONES; double s = p->s; Pet *o = p->uq_with >= 0 && p->uq_with < WHO_COUNT ? &g_pets[p->uq_with] : NULL;
    if (o && (!o->alive || o->dead)) { o = NULL; if (!p->uq_ph) return 0; }
    if (p->uq_ph == 0) {
        if (!o || t > 9 * sec) return 0;
        double d = o->px - p->px; if (d) p->facing = d < 0 ? -1 : 1;
        if (!zap_ok(p, o)) return t < 5 * sec;
        if (o->st == ST_STAND && !o->uq && o->st_dur - o->st_t < 20) o->st_dur = o->st_t + 30;
        if (fabs(d) > 290 * s || fabs(d) < 130 * s) {
            double to = clampd(p->px + (fabs(d) < 130 * s ? -1 : 1) * p->facing * 9 * s * 30 / TPS, l, r);
            if (fabs(to - p->px) > 0.01) { p->px = to; p->frame = F_WALK0 + (t / 2) % 6; return 1; }
        }
        end_inter(o); if (o->uq) uq_end(o); set_state(o, ST_STAND, 3 * sec); o->facing = -p->facing;
        p->uq_b = fabs(d) / s; p->uq_ph = g_sp.n < 2 && rnd(0, 99) < 35 ? 3 : 1; p->uq_t = 0; p->uq_a = 0; return 1;
    }
    if (p->uq_ph == 3) {                                /* the speech */
        p->frame = t < 2 * sec ? XF_ANIM(AN_SHRUG, 0) : F_STAND; if (!o || !zap_ok(p, o)) return t < sec;
        if (o->st == ST_STAND && o->st_dur - o->st_t < 20) o->st_dur = o->st_t + 30;
        if (t == 1) say(p, L"birds are tweeting, flowers are flowery, jarona jarona jarona mango magno mango", 3 * sec);
        if (t == 3 * sec) say(p, L"on days like these, kids like you, should be eating mangos", 3 * sec);
        if (t < 5.6 * sec) return 1;
        p->uq_b = clampd(fabs(o->px - p->px) / s, 60, 320); p->facing = o->px < p->px ? -1 : 1; p->uq_ph = 1; p->uq_t = 0; return 1;
    }
    if (p->uq_ph == 1) {
        int there = o && zap_ok(p, o) && fabs(fabs(o->px - p->px) / s - p->uq_b) < 60; double f = p->facing;
        if (there && !p->uq_a) { if (o->st != ST_STAND) { end_inter(o); set_state(o, ST_STAND, 60); } o->frame = F_SURPRISED; if (o->st_dur - o->st_t < 20) o->st_dur = o->st_t + 30; }
        if (bones) {
            p->frame = t < sunds_at(0) ? XF_ANIM(AN_CHEER, 0) : XF_ANIM(AN_POINT, 0);
            for (int i = 0; i < SUNDS_BONES; i++) if (t == (int)(sunds_at(i) + SUNDS_FLY)) {
                if (i == 0 && there) { static const wchar_t *const AU[] = { L"OW", L"HEY", L"is that a BONE", L"WHO THROWS BONES" }; say(o, AU[rnd(0, 3)], 30); }
                if (i < 2 && there) o->px = clampd(o->px + f * 6 * o->s, o->work_l + half_w(o), o->work_r - half_w(o));
                if (i == 2 && there) { pet_knock(o, f * rnd(420, 620) * o->s, -rnd(320, 440) * o->s, o->plat); p->uq_a = 1; }
            }
            if (t < sunds_at(SUNDS_BONES - 1) + SUNDS_FLY + 0.8 * sec) return 1;
        } else {
            p->frame = t < SUNDS_FIRE ? XF_ANIM(AN_CHEER, 0) : XF_ANIM(AN_POINT, 0);
            if (t == (int)(0.6 * sec) && there) { static const wchar_t *const AU[] = { L"why do they have hats", L"nice hat", L"oh no", L"what is THAT" }; say(o, AU[rnd(0, 3)], 35); }
            if (t == (int)SUNDS_FIRE + 2) {             /* whoever is where it goes down */
                plat_evil_sound(1);
                for (int i = 0; i < WHO_COUNT; i++) {
                    Pet *q = &g_pets[i]; if (!zap_ok(p, q) || fabs((q->px - p->px) / s * f - p->uq_b) > 48) continue;
                    if (q->uq) uq_end(q); pet_knock(q, f * rnd(800, 1100) * q->s, -rnd(520, 700) * q->s, q->plat); p->uq_a = 1;
                }
            }
            if (t < SUNDS_OUT + 0.35 * sec) return 1;
        }
        p->uq_ph = 2; p->uq_t = 0; return 1;
    }
    p->frame = t < 1.4 * sec ? XF_ANIM(AN_SHRUG, 0) : F_STAND;
    static const wchar_t *const HIT[] = { L"get dunked on", L"heh. sundacious", L"that was humerus", L"you feel that? thats loco", L"tibia honest you had it coming" }, *const MISS[] = { L"heh. bone voyage i guess", L"missed. how embonerassing. wait no", L"i was aiming for the floor" };
    if (t == sec / 4) say(p, p->uq_a ? HIT[rnd(0, 4)] : MISS[rnd(0, 1) * 2], 55);
    return t < 2 * sec;
}
static void sunds_bone(Pic *c, double x, double y, double a, double k)
{
    double ux = cos(a), uy = sin(a), L = 8 * k, r = 2.2 * k, e = 2.7 * k;
    for (int pass = 0; pass < 2; pass++) {
        double g = pass ? 0 : 1.3; uint32_t w = pass ? 0xfff6f6f2u : INK;
        pic_blob(c, x - ux * L, y - uy * L, x + ux * L, y + uy * L, r + g, w);
        for (int j = 0; j < 4; j++) { double q = j & 1 ? 1 : -1, z = j & 2 ? 1 : -1, bx = x + ux * (L + 0.8 * k) * q - uy * 2.4 * k * z, by = y + uy * (L + 0.8 * k) * q + ux * 2.4 * k * z; pic_blob(c, bx, by, bx, by, e + g, w); }
    }
}
/* a floating skull with a long snout, looking along a; open: the mouth, 0 to 1; k: size; glow: the eye */
static void sunds_skull(Pic *c, double x, double y, double a, double open, double k, double glow)
{
    if (k < 0.08) return;
    double ca = cos(a), sa = sin(a);
#define U(u, v) x + ((u) * ca - (v) * sa) * k, y + ((u) * sa + (v) * ca) * k
    double j = -0.15 - 0.55 * open, cj = cos(j), sj = sin(j); uint32_t W = 0xfff4f4f0u, S = 0xffc9ccd2u;
#define JU(u, v) U(-8 + (u) * cj - (v) * sj, -7 + (u) * sj + (v) * cj)
    for (int pass = 0; pass < 2; pass++) {
        double g = (pass ? 0 : 1.6) / k; uint32_t w = pass ? W : INK;
        pic_blob(c, JU(2, -2), JU(30, -1), (3.6 + g) * k, pass ? S : INK);              /* the jaw */
        pic_blob(c, U(-20, 8), U(-30, 16), (2.4 + g) * k, pass ? S : INK);              /* a horn, back and up */
        pic_blob(c, U(-17, 0), U(-28, 0), (2.2 + g) * k, pass ? S : INK);
        pic_blob(c, U(-9, 4), U(-3, 4), (12 + g) * k, w);                               /* the head */
        pic_blob(c, U(4, 2), U(24, -1), (6 + g) * k, w);                                /* the snout */
    }
    for (int i = 0; i < 4; i++) { pic_blob(c, U(9 + i * 5, -6.5), U(9 + i * 5, -9.5), 1.5 * k, W); pic_blob(c, JU(16 + i * 4.4, 2), JU(16 + i * 4.4, 4.6), 1.3 * k, W); }
    pic_blob(c, U(-4, 5), U(0, 3.4), 4.8 * k, INK); pic_blob(c, U(-1, 4), U(-1, 4), (1.4 + 1.2 * glow) * k, 0xff7dffb0u); pic_blob(c, U(27, 2), U(26, 1), 1.3 * k, INK);
    /* and the green hat */
    for (int pass = 0; pass < 2; pass++) {
        double g = (pass ? 0 : 1.5) / k;
        pic_blob(c, U(-24, 15.5), U(10, 15.5), (2 + g) * k, pass ? 0xff2f9a3eu : INK);
        for (int i = 0; i < 4; i++) pic_blob(c, U(-14.5, 19 + i * 4), U(1, 19 + i * 4), (3.4 + g) * k, pass ? i ? 0xff3fbf50u : 0xff1d5e2au : INK);
    }
#undef U
#undef JU
}
static void sunds_draw(Pet *p, Pic *c, int fr)
{
    int t = p->uq_t, sec = TPS; if (!p->uq_ph || p->uq_ph == 3) return;
    double top = uq_heady(p, fr) + uq_headr(p), d = p->uq_b, g = uq_grav(p);
    if (p->uq == UQ_BONES) {
        for (int i = 0; i < SUNDS_BONES; i++) {
            double hx = (i - 2) * 17, hy = top + 20 + 7 * cos((i - 2) * 0.7), at = sunds_at(i), T = p->uq_ph == 1 ? t : 1e4;
            double tx = i < 3 ? d - 6 : d + (i - 3) * 26 - 8, ty = i < 3 ? 62 - i * 9 : 5, dir = atan2(ty - hy, tx - hx);
            if (T < at) { double k = clampd((T - i * 0.06 * sec) / (0.25 * sec), 0, 1); if (k > 0.05) sunds_bone(c, hx, hy + 2 * sin(T * 0.25 + i), dir * clampd((T - 0.3 * sec) / (0.25 * sec), 0, 1), k); continue; }
            double u = (T - at) / SUNDS_FLY;
            if (u < 1) { sunds_bone(c, hx + (tx - hx) * u, hy + (ty - hy) * u, dir, 1); continue; }
            double q = T - at - SUNDS_FLY, gone = p->uq_ph == 2 ? 1 - (t - 0.8 * sec) / (0.4 * sec) : 1; if (gone < 0.1) continue; if (gone > 1) gone = 1;
            if (i >= 3) { sunds_bone(c, tx, ty + 7, dir, gone); continue; }         /* these stick in the floor */
            double vx = -1.4 - 0.5 * i, vy = 2.2 + 0.7 * i, land = (vy + sqrt(vy * vy + 2 * g * (ty - 4))) / g, w = q < land ? q : land;
            sunds_bone(c, tx + vx * w, fmax(4, ty + vy * w - 0.5 * g * w * w), q < land ? dir + 0.4 * w : 0, gone);
        }
        return;
    }
    if (p->uq_ph != 1) return;
    double in = clampd(t / (0.3 * sec), 0, 1), out = clampd((t - SUNDS_OUT) / (0.3 * sec), 0, 1), k = in * (2 - in) * (1 - out) * 1.15, on = t - SUNDS_FIRE;
    for (int i = 0; i < 2; i++) {
        double x = i ? 22 : -46, y = top + (i ? 42 : 26) + 2 * sin(t * 0.2 + i * 2) + 30 * (1 - in), a = atan2(4 - y, d + (i ? 14 : -14) - x), kick = on > 0 && on < 5 ? 5 - on : 0;
        x -= cos(a) * kick; y -= sin(a) * kick;
        double open = clampd((t - 0.35 * sec) / (0.4 * sec), 0, 1), mx = x + cos(a) * 24 * k + sin(a) * 9 * k, my = y + sin(a) * 24 * k - cos(a) * 9 * k;
        double b = on > 0 && t < SUNDS_OUT ? fmin(1, on / 3.0) * fmin(1, (SUNDS_OUT - t) / 5.0) * (1 + 0.12 * sin(t * 1.9)) : 0, len = (my - 3) / -sin(a), ex = mx + cos(a) * len, ey = my + sin(a) * len;
        if (b > 0) { pic_blob(c, mx, my, ex, ey, 10.5 * b, 0xff2f9a3eu); pic_blob(c, mx, my, ex, ey, 8.4 * b, 0xff9dffbcu); pic_blob(c, mx, my, ex, ey, 5.6 * b, 0xffffffffu); }
        sunds_skull(c, x, y, a, open, k, open);
        if (b > 0) { pic_blob(c, mx, my, mx, my, 9 * b, 0xff9dffbcu); pic_blob(c, mx, my, mx, my, 6.5 * b, 0xffffffffu); for (int n = 0; n < 5; n++) { double q = (t * 3 + n * 7) % 15; pic_blob(c, ex + (n - 2) * (5 + q), 5 + q * (1 - q / 15) * 4, ex + (n - 2) * (5 + q), 5 + q * (1 - q / 15) * 4, 2.6 - q * 0.13, n & 1 ? 0xff9dffbcu : 0xffffffffu); } }
        else if (on <= 0 && open > 0.2) { double z = 6 * open; pic_blob(c, mx, my, mx, my, z, 0xff9dffbcu); pic_blob(c, mx, my, mx, my, z * 0.6, 0xffffffffu); }
    }
}
