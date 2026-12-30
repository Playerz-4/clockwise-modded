/* The round ones (Verity, Burrito, Elite Octagon) roll super fast from one end of the screen to the other, or bounce all over it; and Bread
 * zaps somebody with the toaster (only when that is switched on). Included by uniques.h. */
static int round_one(const Pet *p) { return p->who == WHO_VERITY || p->who == WHO_BURRITO || p->who == WHO_OCTAGON; }
static double roll_r(Pet *p) { return stand_height(p) * 0.5; }
/* uq_x, uq_b: where his middle is; uq_a, uq_v: how fast (px/s); uq_len: how far he has turned */
static int roll_begin(Pet *p, int kind)
{
    if (!round_one(p) || !uq_free(p)) return 0;
    static const wchar_t *const R[] = { L"ROLLING OUT", L"move move MOVE", L"i am speed", L"strike incoming" }, *const B[] = { L"BOING", L"look at me go", L"i am a ball. this is what we do", L"boing boing boing" };
    uq_begin(p, kind); p->uq_x = p->px; p->uq_len = 0; p->uq_with = -1;
    if (kind == UQ_ROLL) p->facing = p->px - p->work_l > p->work_r - p->px ? -1 : 1;
    say(p, kind == UQ_ROLL ? R[rnd(0, 3)] : B[rnd(0, 3)], 50); return 1;
}
static void roll_hits(Pet *p, double r)                 /* like bowling */
{
    for (int i = 0; i < WHO_COUNT; i++) {
        Pet *o = &g_pets[i]; if (o == p || !o->alive || o->dead || o->rb_on || o->pressed || o->dragging || on_task(o) || !sc_free(o)) continue;
        double ox = o->px, oy = o->py - stand_height(o) * 0.15; if (fabs(ox - p->uq_x) > r + half_w(o) * 0.7 || fabs(oy - p->uq_b) > r + stand_height(o) * 0.5) continue;
        double v = p->uq_a; pet_knock(o, (fabs(v) > 300 ? v * 0.55 : ox < p->uq_x ? -400 : 400), -rnd(420, 760) * o->s, o->plat); p->uq_ph |= 16;
    }
}
/* the picture turns round his anchor (the feet), but he turns round his middle */
static int roll_place(Pet *p, double mid, double feet) { p->px = p->uq_x - mid * sin(p->angle); p->hop = p->uq_b - mid * cos(p->angle) - feet; return 1; }
static int roll_step(Pet *p, int t)
{
    int sec = TPS, kind = p->uq, ph = p->uq_ph & 15; double s = p->s, h = stand_height(p), r = roll_r(p) * 0.92, dt = 1.0 / TPS, g = grav_px();
    double feet = ground_y(p) - frame_low(p, F_STAND), mid = frame_low(p, F_STAND) - h * 0.5;       /* from his anchor to his middle, standing */
    p->frame = p->who == WHO_OCTAGON && ph && ph < 3 ? F_FALL0 : F_STAND;      /* (without the shadow under them) */
    if (ph == 0) {                                      /* winds up on the spot */
        double u = t / (0.8 * sec); p->uq_len += (kind == UQ_ROLL ? 0.1 + 0.9 * u * u : 0) * p->facing;
        p->uq_b = feet + mid - (kind == UQ_BOUNCE ? fabs(sin(u * M_PI * 2)) * 14 * s : 0);
        p->angle = -p->uq_len; if (u < 1) return roll_place(p, mid, feet);
        p->uq_ph = 1; p->uq_t = 0; p->uq_b = feet + mid;
        double L = p->work_r - p->work_l, H = p->work_b - p->work_t;
        if (kind == UQ_ROLL) { p->uq_a = p->facing * 1900 * s; p->uq_v = 0; }
        else { p->uq_a = (rnd(0, 1) ? 1 : -1) * clampd(L * rnd(50, 75) / 100.0, 500 * s, 2200 * s); p->uq_v = -sqrt(2 * g * H * rnd(55, 110) / 100.0); }
        if (p->plat) { p->uq_b = p->py + mid; attach_plat(p, 0, 0); p->py = ground_y(p) - frame_low(p, F_STAND); }       /* off the window, and on over the floor */
        return 1;
    }
    if (ph == 1) {
        double fl = feet + mid + h * 0.5 - r, lo = p->work_l + r, hi = p->work_r - r, top = p->work_t + r; int over = t > (kind == UQ_ROLL ? 3.4 : 5.5) * sec;
        for (int k = 0; k < 3; k++) {
            double q = dt / 3; p->uq_v += g * q; p->uq_x += p->uq_a * q; p->uq_b += p->uq_v * q;
            if (p->uq_x < lo && p->uq_a < 0) { p->uq_x = lo; p->uq_a = -p->uq_a * (over ? 0.6 : 1); } if (p->uq_x > hi && p->uq_a > 0) { p->uq_x = hi; p->uq_a = -p->uq_a * (over ? 0.6 : 1); }
            if (p->uq_b < top && p->uq_v < 0) { p->uq_b = top; p->uq_v = -p->uq_v * 0.7; }
            if (p->uq_b > fl && p->uq_v > 0) { p->uq_b = fl; p->uq_v = -p->uq_v * (kind == UQ_ROLL ? 0.35 : over ? 0.55 : 1); if (kind == UQ_BOUNCE && !over) { double full = sqrt(2 * g * (p->work_b - p->work_t) * rnd(45, 105) / 100.0); p->uq_v = -full; } if (fabs(p->uq_v) < 140 * s) p->uq_v = 0; }
            p->uq_len += p->uq_a * q / r;
        }
        if (over) p->uq_a *= pow(0.14, dt);
        p->facing = p->uq_a < 0 ? -1 : 1; roll_hits(p, r);
        p->angle = -p->uq_len;
        if (over && fabs(p->uq_a) < 330 * s && p->uq_v == 0) { p->uq_ph = 2 | (p->uq_ph & 16); p->uq_t = 0; p->uq_v = p->uq_len; }
        return roll_place(p, mid, feet);
    }
    if (ph == 2) {                                      /* round to his feet, and he stands */
        double to = floor(p->uq_v / (2 * M_PI) + (p->uq_a < 0 ? 0 : 1)) * 2 * M_PI, u = fmin(1, t / (0.45 * sec)); p->uq_len = p->uq_v + (to - p->uq_v) * (1 - (1 - u) * (1 - u));
        double fl = feet + mid + h * 0.5 - r; p->uq_x = clampd(p->uq_x + p->uq_a * (1 - u) * dt, p->work_l + r, p->work_r - r); p->uq_b = fl + (feet + mid - fl) * u; p->angle = -p->uq_len;
        if (u < 1) return roll_place(p, mid, feet);
        static const wchar_t *const HIT[] = { L"STRIKE!", L"was that somebody", L"10 points" }, *const NOBODY[] = { L"the room is still spinning", L"again again", L"ok now i feel sick" };
        p->angle = 0; p->hop = 0; p->px = p->uq_x; say(p, p->uq_ph & 16 ? HIT[rnd(0, 2)] : NOBODY[rnd(0, 2)], 55); p->uq_ph = 3; p->uq_t = 0; return 1;
    }
    p->frame = t < sec ? (t % 10 < 5 ? F_SURPRISED : F_STAND) : F_STAND; return t < sec * 3 / 2;
}
/* ---- Clockwise means it: he takes one of his hands, the long one. Whoever is hit is dead until somebody revives them */
static int zap_ok(Pet *p, Pet *o);
static int kill_begin(Pet *p, int who)                  /* who: -1: whoever is nearest */
{
    if (!g_kill || p->who != WHO_CLOCKWISE || !uq_free(p)) return 0;
    if (who < 0) { double best = 900 * p->s; for (int i = 0; i < WHO_COUNT; i++) if (zap_ok(p, &g_pets[i]) && fabs(g_pets[i].px - p->px) < best) { best = fabs(g_pets[i].px - p->px); who = i; } }
    if (who < 0) return 0;
    static const wchar_t *const W[] = { L"y,our t,ime is up", L"t,ick t,ock", L"i,t is l,ater than y,ou think", L"h,old still for a s,econd", L"n,o hard f,eelings" };
    uq_begin(p, UQ_KILL); p->uq_with = who; say(p, W[rnd(0, 4)], 50); return 1;
}
static int kill_step(Pet *p, int t, double l, double r)
{
    int sec = TPS; double s = p->s; Pet *o = p->uq_with >= 0 && p->uq_with < WHO_COUNT ? &g_pets[p->uq_with] : NULL;
    if (p->uq_ph < 2 && (!o || !o->alive || o->dead)) return 0;
    if (p->uq_ph == 0) {                                /* over to them, quickly */
        double d = o->px - p->px, near_ = 62 * s; if (t > 9 * sec) return 0; p->frame = F_STAND; if (d) p->facing = d < 0 ? -1 : 1;
        if (!zap_ok(p, o)) return 1;
        if (o->st == ST_STAND && !o->uq && o->st_dur - o->st_t < 20) o->st_dur = o->st_t + 30;
        if (fabs(d) > near_ + 8 * s) { double to = clampd(p->px + p->facing * fmin(11 * s * 30 / TPS, fabs(d) - near_), l, r); if (fabs(to - p->px) > 0.01) { p->px = to; p->frame = XF_SPRINT0 + (t / 2) % 8; return 1; } }
        end_inter(o); if (o->uq) uq_end(o); set_state(o, ST_SURPRISE, 60); o->facing = -p->facing;
        static const wchar_t *const NO_[] = { L"wait", L"clockwise?", L"what are you holding", L"we can talk about this", L"is that a clock hand" }; say(o, NO_[rnd(0, 4)], 40);
        p->uq_ph = 1; p->uq_t = 0; return 1;
    }
    if (p->uq_ph == 1) {                                /* up, and down */
        p->frame = t < 0.7 * sec ? XF_ANIM(AN_CHEER, 0) : XF_ANIM(AN_POINT, 0); if (t < 0.86 * sec) return 1;
        if (zap_ok(p, o) || (o->alive && !o->dead && fabs(o->px - p->px) < 130 * s && !o->dragging && !o->pressed)) {
            int w = g_weapon; g_weapon = GUN_KNIFE; o->hp = 1; o->stag_t = 0; double x = o->px - p->facing * 5 * o->s, y = o->py - stand_height(o) * 0.52;
            if (g_gun_sound) plat_shot_sound(GUN_KNIFE);
            shoot_pet(o, x, y); if (!o->dead && o->alive && o->rb_on) go_down(o); o->flash_t = 0; g_weapon = w; p->uq_ph = 2;
        } else p->uq_ph = 3;
        p->uq_t = 0; return 1;
    }
    p->frame = t < sec / 2 ? XF_ANIM(AN_POINT, 0) : F_STAND; static const wchar_t *const AFTER[] = { L"t,ime of d,eath: n,ow", L"y,our clock s,topped", L"...t,ick.", L"i s,aid i was s,erious", L"r,est in p,ieces" }, *const MISS[] = { L"h,ey c,ome back", L"m,issed by a s,econd" };
    if (t == sec * 2 / 3) say(p, p->uq_ph == 2 ? AFTER[rnd(0, 4)] : MISS[rnd(0, 1)], 60); return t < 2 * sec;
}
static void kill_draw(Pet *p, Pic *c, int fr)           /* a clock hand: a long blade with the ring at the end he holds */
{
    int t = p->uq_t; if (p->uq_ph >= 2 && t > 1.5 * TPS) return;
    double hx = uq_hx(p, fr), hy = uq_hy(p, fr), a = 1.15; if (p->uq_ph == 1) { double u = t / (double)TPS; a = u < 0.3 ? 1.15 + 1.1 * u / 0.3 : u < 0.7 ? 2.25 + 0.05 * sin(t * 2.0) : 2.3 - 2.75 * fmin(1, (u - 0.7) / 0.12); } else if (p->uq_ph >= 2) a = -0.45;
    double ca = cos(a), sa = sin(a);
    for (int o = 1; o >= 0; o--) {
        double e = o ? 1.5 : 0; uint32_t k = o ? INK : 0xff3a3f4cu;
        for (int i = 0; i <= 10; i++) { double u = i / 10.0, w = (u < 0.7 ? 1.6 + 2.6 * u / 0.7 : 4.2 * (1 - (u - 0.7) / 0.3) + 0.3) + e, d = 4 + 52 * u; pic_disc(c, hx + ca * d, hy + sa * d, w, k); if (i < 10) pic_blob(c, hx + ca * d, hy + sa * d, hx + ca * (d + 5.2), hy + sa * (d + 5.2), w * 0.9, k); }
        pic_disc(c, hx - ca * 3, hy - sa * 3, 5 + e, k);
    }
    pic_disc(c, hx - ca * 3, hy - sa * 3, 2.2, 0xffc8ccd8u); pic_blob(c, hx + ca * 12 - sa, hy + sa * 12 + ca, hx + ca * 46 - sa, hy + sa * 46 + ca, 0.7, 0xff9aa2b4u);
    if (p->uq_ph == 1 && t > 0.7 * TPS) for (int i = 0; i < 9; i++) { double w = a + 0.1 + i * 0.2; if (w > 2.3) break; pic_blob(c, hx + cos(w) * 50, hy + sin(w) * 50, hx + cos(w + 0.16) * 50, hy + sin(w + 0.16) * 50, 1.6, 0xb0ffffffu); }
}
/* ---- Bread's toaster: everybody knows what happens when you put a friend into the circuit */
enum { ZAP_REACH = 330 };
static int zap_ok(Pet *p, Pet *o) { return o != p && o->alive && !o->dead && sc_free(o) && !on_task(o) && o->plat == p->plat && o->plat_bot == p->plat_bot && o->st != ST_BYE; }
static int zap_begin(Pet *p, int who)                   /* who: -1: whoever is near */
{
    if (!g_zap || p->who != WHO_BREAD || !uq_free(p)) return 0;
    if (who < 0) { double best = 900 * p->s; for (int i = 0; i < WHO_COUNT; i++) if (zap_ok(p, &g_pets[i]) && fabs(g_pets[i].px - p->px) < best) { best = fabs(g_pets[i].px - p->px); who = i; } }
    if (who < 0) return 0;
    static const wchar_t *const W[] = { L"my toaster is hungry", L"who wants toast", L"dont try this at home", L"i put the plug in", L"smile for the toaster" };
    uq_begin(p, UQ_ZAP); p->uq_with = who; say(p, W[rnd(0, 4)], 50); return 1;
}
static void zap_free(Pet *o, double vx, double vy) { o->angle = 0; pup_drop(o, vx, vy); }
static int zap_step(Pet *p, int t, double l, double r)
{
    int sec = TPS; double s = p->s; Pet *o = p->uq_with >= 0 && p->uq_with < WHO_COUNT ? &g_pets[p->uq_with] : NULL;
    if (p->uq_ph <= 1 && (!o || !o->alive || o->dead)) return 0;
    if (p->uq_ph == 0) {                                /* near enough first */
        double d = o->px - p->px; p->facing = d < 0 ? -1 : 1; p->frame = XF_ANIM(AN_HOLD, 0);
        if (!zap_ok(p, o)) { if (t > 5 * sec) return 0; p->uq_a = 0; return 1; }
        if (o->st == ST_STAND && !o->uq && o->st_dur - o->st_t < 20) o->st_dur = o->st_t + 40;
        if (fabs(d) > ZAP_REACH * s || fabs(d) < 75 * s) {
            double to = clampd(p->px + (fabs(d) < 75 * s ? -1 : 1) * p->facing * 7 * s * 30 / TPS, l, r); if (t > 8 * sec) return 0;
            if (fabs(to - p->px) > 0.01) { p->px = to; p->frame = F_WALK0 + (t / 3) % 6; p->uq_a = 0; return 1; }
        }
        if (++p->uq_a < 0.7 * sec) return 1;
        end_inter(o); if (o->uq) uq_end(o); pup_begin(o, PUP_ZAP); o->uq_with = p->who; plat_evil_sound(3);
        static const wchar_t *const AA[] = { L"BZZZZZZT", L"AAAAABZZZAAA", L"I CAN TASTE COLORS", L"NOT THE TOASTER", L"brrrrrrrrrrrr" }; say(o, AA[rnd(0, 4)], 60);
        p->uq_ph = 1; p->uq_t = 0; return 1;
    }
    if (p->uq_ph == 1) {
        if (!puppet_of(o->who, PUP_ZAP)) { p->uq_ph = 2; p->uq_t = 0; return 1; }
        p->frame = XF_ANIM(AN_HOLD, (t / 2) % 2); o->frame = (t / 2) % 2 ? XF_ANIM(AN_SHIVER, (t / 4) % 2) : F_SURPRISED;
        o->px = clampd(o->from_x + rnd(-3, 3) * o->s, o->work_l + half_w(o), o->work_r - half_w(o)); o->hop = -fabs(sin(t * 1.3)) * 5 * o->s; o->angle = 0.05 * sin(t * 2.7);
        if (t < 2.7 * sec) return 1;
        zap_free(o, p->facing * rnd(500, 900) * o->s, -rnd(500, 800) * o->s); say(o, rnd(0, 1) ? L"i smell burnt toast. its me" : pick(CHARS[o->who].thrown), 55); p->uq_ph = 2; p->uq_t = 0; return 1;
    }
    p->frame = t < sec ? XF_ANIM(AN_CHEER, (t / 5) % 2) : F_STAND; static const wchar_t *const AFTER[] = { L"golden brown", L"ding", L"toast is ready", L"sorry. it does that", L"extra crispy" };
    if (t == sec / 3) say(p, AFTER[rnd(0, 4)], 55); return t < 2 * sec;
}
static void zap_tick(void)                              /* whoever hangs on a toaster that is gone is let go */
{
    for (int i = 0; i < WHO_COUNT; i++) { Pet *o = &g_pets[i]; if (!puppet_of(i, PUP_ZAP)) continue; Pet *p = &g_pets[o->uq_with]; if (!p->alive || p->uq != UQ_ZAP || p->uq_ph != 1 || p->uq_with != i) zap_free(o, 0, -80 * o->s); }
}
static void zap_draw(Pet *p, Pic *c, int fr)
{
    int t = p->uq_t; if (p->uq_ph == 2 && t > 1.2 * TPS) return;
    double hx = uq_hx(p, fr), hy = p->uq_ph == 2 ? 50 : uq_hy(p, fr), x = hx - 6, y = hy - 8, up = p->uq_ph == 1 ? 1.5 * sin(t * 3) : 0; y += up;
    for (int o = 1; o >= 0; o--) { pic_blob(c, x + 5, y + 5, x + 27, y + 5, 5 + 1.4 * o, o ? INK : 0xffc4ccd8u); pic_blob(c, x + 5, y + 15, x + 27, y + 15, 5 + 1.4 * o, o ? INK : 0xffc4ccd8u); if (!o) pic_fill(c, x, y + 5, 32, 10, 0xffc4ccd8u); else pic_fill(c, x - 1.4, y + 5, 34.8, 10, INK); }
    pic_fill(c, x + 5, y + 16, 22, 2.4, p->uq_ph == 1 ? 0xffff7a30u : 0xff50545eu); pic_disc(c, x + 25, y + 7, 2, p->uq_ph == 1 ? 0xffff5a3cu : 0xff6a6e78u);
    if (p->uq_ph != 1) return;
    Pet *o = &g_pets[p->uq_with]; double ex = (o->from_x - p->px) / p->s * p->facing, ey = 55, sx = x + 34, sy = y + 10; if (ex < sx + 10) return;
    for (int b = 0; b < 3; b++) for (int pass = 0; pass < 2; pass++) {                        /* three bolts, new ones all the time */
        double px = sx, py = sy, w = b ? 0.8 : 1.5; int n = 6 + (int)(ex - sx) / 26;
        for (int i = 1; i <= n; i++) {
            unsigned h = (unsigned)((t / 2) * 911 + i * 131 + b * 577) * 2654435761u; double u = (double)i / n, m = 4 * u * (1 - u), nx = sx + (ex - sx) * u, ny = sy + (ey - sy) * u + ((int)(h >> 10 & 63) - 32) * 0.75 * (0.35 + 0.65 * m) + b * 7 * m * (b & 1 ? 1 : -1);
            pic_blob(c, px, py, nx, ny, pass ? w : w + 2.2, pass ? 0xfffffbe0u : b ? 0xc04cc8ffu : 0xe0ffd84cu); px = nx; py = ny;
        }
    }
    for (int i = 0; i < 9; i++) { double a = i * 0.7 + t * 0.9, q = 22 + (t * 5 + i * 17) % 26; pic_blob(c, ex + cos(a) * q, ey + sin(a) * q * 1.3, ex + cos(a) * (q + 7), ey + sin(a) * (q + 7) * 1.3, 1.3, i & 1 ? 0xffffd84cu : 0xff4cc8ffu); }
}
