/* Kai's wings and how he flies. The wings are feathered, sit behind his body and are drawn twice as large and then halved, so
 * their edges are smooth. He takes off with a few heavy beats, then flies where he is heading (body along the way, gliding on the
 * way down, beating on the way up, now and then a loop), and lands with his wings spread against the air. Up to four friends can
 * hang on; then he stays upright and beats harder. Included by tricks.h. */
#pragma once
#define UQ_MOD 45              /* what a mod makes him do (mods.h) */
#define UQ_WINGS 41            /* (one past UQ_PARTNER in uniques.h) */
static struct { double phi, beat, open, lift; } g_wing;       /* phase of the beat, how big it is (0 gliding), 0 folded .. 1 spread, tilt of the glide */
static struct { int on, kai, t, n, m[4], phase, loop; double x, y, th, sp, ang, gx, gy, vx, vy, mx[4], my[4], mvx[4], mvy[4]; } g_fly;

typedef struct { uint32_t *px; int w, h; double s, ox, oy; } WCan;
static void wing_capsule(WCan *c, double ax, double ay, double ar, double bx, double by, double br, uint32_t col)      /* a line that gets thinner */
{
    double x0 = c->ox + ax * c->s, y0 = c->oy - ay * c->s, x1 = c->ox + bx * c->s, y1 = c->oy - by * c->s, r0 = ar * c->s, r1 = br * c->s, R = r0 > r1 ? r0 : r1;
    double dx = x1 - x0, dy = y1 - y0, L2 = dx * dx + dy * dy;
    out_of((int)floor((fmin(x0, x1) - R) / 2), (int)floor((fmin(y0, y1) - R) / 2), c->w / 2, c->h / 2); out_of((int)ceil((fmax(x0, x1) + R) / 2), (int)ceil((fmax(y0, y1) + R) / 2), c->w / 2, c->h / 2);
    int ya = (int)fmax(0, fmin(y0, y1) - R), yb = (int)fmin(c->h - 1, fmax(y0, y1) + R + 1), xa = (int)fmax(0, fmin(x0, x1) - R), xb = (int)fmin(c->w - 1, fmax(x0, x1) + R + 1);
    for (int y = ya; y <= yb; y++) for (int x = xa; x <= xb; x++) {
        double u = L2 > 0 ? clampd(((x + 0.5 - x0) * dx + (y + 0.5 - y0) * dy) / L2, 0, 1) : 0, ex = x + 0.5 - x0 - u * dx, ey = y + 0.5 - y0 - u * dy, r = r0 + (r1 - r0) * u;
        if (ex * ex + ey * ey <= r * r) c->px[(size_t)y * c->w + x] = col;
    }
}
/* one feather from (x,y), a: its direction (0 = outwards, -90 degrees = down) */
static void wing_feather(WCan *c, int side, double x, double y, double a, double len, double w, uint32_t col, uint32_t tip)
{
    double P[5][3];
    for (int i = 0; i < 5; i++) {
        static const double W[5] = { 0.55, 0.95, 1.0, 0.8, 0.22 };
        double u = i / 4.0, b = a - 0.22 * u * u;                                     /* bends a little towards the tip */
        P[i][0] = x + side * cos(b) * len * u; P[i][1] = y + sin(b) * len * u; P[i][2] = w * W[i];
    }
    for (int i = 0; i < 4; i++) wing_capsule(c, P[i][0], P[i][1], P[i][2] + 1.25, P[i + 1][0], P[i + 1][1], P[i + 1][2] + 1.25, 0xff26302cu);
    for (int i = 0; i < 4; i++) wing_capsule(c, P[i][0], P[i][1], P[i][2], P[i + 1][0], P[i + 1][1], P[i + 1][2], i == 3 ? tip : col);
    wing_capsule(c, P[0][0], P[0][1], 0.35, P[3][0], P[3][1], 0.3, 0xffc4d8c8u);      /* its quill */
}
static void wing_one(WCan *c, int side, double shift)
{
    double o = g_wing.open, f = sin(g_wing.phi + shift) * g_wing.beat, lag = sin(g_wing.phi - 0.8 + shift) * g_wing.beat, D = M_PI / 180;
    double a1 = (62 - 14 * o + 34 * f + g_wing.lift * 8) * D, a2 = a1 + (-104 + 72 * o + 14 * lag - 10 * f) * D, a3 = a2 + (-60 + 38 * o + 26 * lag) * D;
    double l1 = 21, l2 = 16 + 13 * o, l3 = 11 + 11 * o;
    double sx = side * 4, sy = 78, ex = sx + side * cos(a1) * l1, ey = sy + sin(a1) * l1, wx = ex + side * cos(a2) * l2, wy = ey + sin(a2) * l2, tx = wx + side * cos(a3) * l3, ty = wy + sin(a3) * l3;
    /* the long feathers, tip to body, so each lies over the one further out */
    for (int i = 0; i < 6; i++) {
        double u = i / 5.0, x = tx + (wx - tx) * u, y = ty + (wy - ty) * u, a = a3 + (-8 - 58 * u * (0.45 + 0.55 * o)) * D;
        wing_feather(c, side, x, y, a, (34 + 8 * sin(u * 2.4)) * (0.72 + 0.28 * o), 4.3, 0xfff3f7efu, 0xff8fc6a4u);
    }
    for (int i = 0; i < 6; i++) {
        double u = (i + 0.6) / 6, x, y, a = a3 + (-70 - 26 * u) * D - 0.3 * lag * (1 - u);
        if (u < 0.6) { double q = u / 0.6; x = wx + (ex - wx) * q; y = wy + (ey - wy) * q; } else { double q = (u - 0.6) / 0.4; x = ex + (sx - ex) * q; y = ey + (sy - ey) * q; }
        if (a < -112 * D) a = -112 * D;
        wing_feather(c, side, x, y, a, (35 - 9 * u) * (0.8 + 0.2 * o), 4.6, 0xffe9f2e6u, 0xffa6d2b4u);
    }
    /* short ones over their roots */
    for (int i = 0; i < 9; i++) {
        double u = i / 8.0, x, y, a = a3 + (-26 - 62 * u) * D;
        if (u < 0.34) { double q = u / 0.34; x = tx + (wx - tx) * q; y = ty + (wy - ty) * q; }
        else if (u < 0.72) { double q = (u - 0.34) / 0.38; x = wx + (ex - wx) * q; y = wy + (ey - wy) * q; }
        else { double q = (u - 0.72) / 0.28; x = ex + (sx - ex) * q; y = ey + (sy - ey) * q; }
        if (a < -108 * D) a = -108 * D;
        wing_feather(c, side, x, y, a, 15 + 3 * sin(u * 3), 3.8, 0xffcfe5d4u, 0xffb9d9c2u);
    }
    /* and the fluffy front edge */
    wing_capsule(c, sx, sy, 5.4, ex, ey, 5.2, 0xff26302cu); wing_capsule(c, ex, ey, 5.2, wx, wy, 4.4, 0xff26302cu); wing_capsule(c, wx, wy, 4.4, tx, ty, 2.8, 0xff26302cu);
    wing_capsule(c, sx, sy, 4.1, ex, ey, 3.9, 0xfffbfdf8u); wing_capsule(c, ex, ey, 3.9, wx, wy, 3.1, 0xfffbfdf8u); wing_capsule(c, wx, wy, 3.1, tx, ty, 1.5, 0xfffbfdf8u);
}
static void wings_draw(uint32_t *buf, int w, int h, double s, double ox, double oy)
{
    static uint32_t *big; static int cap;
    if (cap < w * h * 4) { cap = w * h * 4; big = (uint32_t *)realloc(big, (size_t)cap * 4); }
    if (!big) { cap = 0; return; }
    memset(big, 0, (size_t)w * h * 16);
    WCan c = { big, w * 2, h * 2, s * 2, ox * 2, oy * 2 };
    wing_one(&c, -1, 0.12); wing_one(&c, 1, 0);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        const uint32_t *q = big + (size_t)y * 2 * w * 2 + x * 2; uint32_t v[4] = { q[0], q[1], q[w * 2], q[w * 2 + 1] }, *d = &buf[(size_t)y * w + x], o = 0;
        if (!(v[0] | v[1] | v[2] | v[3])) continue;
        unsigned left = 255 - (*d >> 24);                                             /* behind him: only where he is not */
        if (!left) continue;
        for (int k = 0; k < 32; k += 8) { unsigned a = ((v[0] >> k & 255) + (v[1] >> k & 255) + (v[2] >> k & 255) + (v[3] >> k & 255) + 2) / 4; o |= ((*d >> k & 255) + a * left / 255) << k; }
        *d = o;
    }
}
/* one tick of beating: power 0 (glides) .. 1 (climbs hard) */
static void wings_beat(double power, double open)
{
    double was = sin(g_wing.phi);
    g_wing.beat += ((power < 0.08 ? 0.07 : 0.5 + 0.55 * power) - g_wing.beat) * 0.16;
    g_wing.open += (open - g_wing.open) * 0.2;
    g_wing.phi += (was > 0 && cos(g_wing.phi) < 0 ? 0.62 : 0.42) * (0.55 + 0.6 * power);                     /* down is quicker than up */
    if (g_wing.phi > 2 * M_PI) g_wing.phi -= 2 * M_PI;
}

static int g_fly_want[4], g_fly_nwant = -1;             /* special.h: these come along (-1: whoever is around) */
static int start_fly(Pet *p)
{
    if (g_fly.on || !sc_free(p) || p->uq || p->st == ST_SIT) return 0;
    double h = stand_height(p);
    int want = rnd(0, 9) < 5 ? 0 : rnd(1, 4), n = 0, c[WHO_COUNT], nc = 0;
    for (int i = 0; i < WHO_COUNT; i++) if (i != p->who && sc_free(&g_pets[i]) && !g_pets[i].uq && fabs(g_pets[i].px - p->px) < 500 * p->s && fabs(g_pets[i].py - p->py) < 20) c[nc++] = i;
    if (g_fly_nwant >= 0) { for (int i = 0; i < g_fly_nwant; i++) if (g_fly_want[i] != p->who && sc_free(&g_pets[g_fly_want[i]])) g_fly.m[n++] = g_fly_want[i]; want = 0; g_fly_nwant = -1; }
    while (n < want && nc) { int k = rand() % nc; g_fly.m[n++] = c[k]; c[k] = c[--nc]; }
    pup_begin(p, PUP_FLY);
    g_fly.on = 1; g_fly.kai = p->who; g_fly.t = 0; g_fly.n = n; g_fly.phase = 0; g_fly.loop = 0; g_fly.ang = 0; g_fly.vx = g_fly.vy = 0; g_fly.sp = 0;
    g_fly.x = p->px; g_fly.y = p->py - h * 0.5; g_fly.th = -M_PI / 2;
    g_wing.phi = 2; g_wing.beat = 0; g_wing.open = 0; g_wing.lift = 0;
    p->uq = UQ_WINGS; p->uq_t = 0; p->gen++;
    for (int k = 0; k < n; k++) { Pet *o = &g_pets[g_fly.m[k]]; pup_begin(o, PUP_CARRIED); g_fly.mx[k] = o->px; g_fly.my[k] = o->py - stand_height(o) * 0.3; g_fly.mvx[k] = g_fly.mvy[k] = 0; }
    say(p, n ? L"hold on tight!" : L"wings!", 55);
    return 1;
}
static void fly_end(void)
{
    for (int k = 0; k < g_fly.n; k++) if (puppet_of(g_fly.m[k], PUP_CARRIED)) { Pet *o = &g_pets[g_fly.m[k]]; o->angle = 0; pup_drop(o, g_fly.mvx[k] * 0.5, g_fly.mvy[k] * 0.5); }
    Pet *p = &g_pets[g_fly.kai];
    if (puppet_of(g_fly.kai, PUP_FLY)) { p->angle = 0; pup_drop(p, g_fly.vx * 0.4, 0); }
    g_fly.on = 0;
}
static void fly_goal(Pet *p, double h)                  /* somewhere else to fly to */
{
    double L = p->work_l + 130 * p->s, R = p->work_r - 130 * p->s;
    g_fly.gx = p->px < (L + R) / 2 ? R - rnd(0, 100) * (R - L) / 320 : L + rnd(0, 100) * (R - L) / 320;
    double top = p->work_t + h * 0.9, low = p->work_b - h * (g_fly.n > 2 ? 2.4 : g_fly.n ? 1.7 : 1.35);
    if (low < top) low = top;
    g_fly.gy = top + (low - top) * rnd(0, 100) / 100;
}
static void fly_tick(void)
{
    if (!g_fly.on) return;
    if (!puppet_of(g_fly.kai, PUP_FLY)) { fly_end(); return; }
    Pet *p = &g_pets[g_fly.kai];
    double s = p->s, h = stand_height(p), floor = p->work_b - frame_low(p, F_STAND), dt = 1.0 / TPS;
    if (!g_fly.t) {                                     /* spreads his wings while the passengers get to him */
        int here = 1;
        p->frame = F_STAND; wings_beat(0, 1);
        for (int k = 0; k < g_fly.n; k++) {
            if (!puppet_of(g_fly.m[k], PUP_CARRIED)) continue;
            Pet *o = &g_pets[g_fly.m[k]];
            if (near_walk(o, p->px, 110 * s)) o->frame = F_STAND; else here = 0;
            g_fly.mx[k] = o->px; g_fly.my[k] = o->py - stand_height(o) * 0.3;
        }
        ++p->pup_t;
        if ((!here && p->pup_t < 12 * TPS) || p->pup_t < 16) return;
        for (int k = 0; k < g_fly.n; k++) if (puppet_of(g_fly.m[k], PUP_CARRIED)) jump_from_here(&g_pets[g_fly.m[k]]);
        fly_goal(p, h);
    }
    int t = ++g_fly.t, laden = g_fly.n > 0; double turn = 0, tilt;
    if (t > 11 * TPS && g_fly.phase == 1 && !g_fly.loop) { g_fly.phase = 2; g_fly.gx = clampd(g_fly.x + cos(g_fly.th) * 260 * s, p->work_l + 90 * s, p->work_r - 90 * s); }
    if (g_fly.phase == 0) {                             /* takes off: a crouch, then straight up on heavy beats */
        if (t < 7 && !laden) { p->frame = F_LAND; wings_beat(0, 1); g_wing.phi = 1.4; return; }
        wings_beat(1, 1);
        g_fly.vy += (-(laden ? 250 : 420) * s - g_fly.vy) * 0.07; g_fly.vx *= 0.95;
        g_fly.x += g_fly.vx * dt; g_fly.y += (g_fly.vy - cos(g_wing.phi) * 60 * s * g_wing.beat) * dt;
        p->frame = laden ? XF_ANIM(AN_BALANCE, (t / 6) % 2) : XF_LEAP; p->angle = 0;
        if (g_fly.y < g_fly.gy || t > 3 * TPS || g_fly.y < p->work_t + h * 0.8) { g_fly.phase = 1; g_fly.sp = hypot(g_fly.vx, g_fly.vy); g_fly.th = -M_PI / 2 + (g_fly.gx < g_fly.x ? -0.5 : 0.5); if (!laden) say(p, L"woohoo!", 40); }
    } else if (g_fly.phase == 1) {                      /* on his way: heading and speed */
        double dx = g_fly.gx - g_fly.x, dy = g_fly.gy - g_fly.y, want = atan2(dy, dx), d = wrap_pi(want - g_fly.th), top = (laden ? 270 : 520) * s;
        if (hypot(dx, dy) < 90 * s) {
            fly_goal(p, h);
            if (!laden && rnd(0, 2) == 0 && fabs(sin(g_fly.th)) < 0.5 && g_fly.y - p->work_t > 330 * s) { g_fly.loop = (int)(1.15 * TPS); say(p, L"loop!!", 35); }
        }
        if (g_fly.loop) { g_fly.loop--; turn = (cos(g_fly.th) > 0 || g_fly.loop ? 1 : -1); turn = (p->facing > 0 ? -1 : 1) * 2 * M_PI / 1.15; }
        else turn = clampd(d * 3.2, laden ? -1.6 : -2.9, laden ? 1.6 : 2.9);
        g_fly.th = wrap_pi(g_fly.th + turn * dt);
        double climb = -sin(g_fly.th);                  /* faster going down, slower going up */
        g_fly.sp += ((g_fly.loop ? top : top * (1 - 0.3 * climb)) - g_fly.sp) * 0.06;
        g_fly.vx = cos(g_fly.th) * g_fly.sp; g_fly.vy = sin(g_fly.th) * g_fly.sp;
        wings_beat(laden ? 0.75 + 0.25 * climb : g_fly.loop ? 0.6 : clampd(0.45 + climb * 1.3, 0, 1), climb < -0.55 && !laden ? 0.5 : 1);    /* folds them a little in a dive */
        g_wing.lift += (-climb - g_wing.lift) * 0.1;
        g_fly.x += g_fly.vx * dt; g_fly.y += (g_fly.vy - (g_wing.beat > 0.3 ? cos(g_wing.phi) * 40 * s * g_wing.beat : 0)) * dt;
        if (!g_fly.loop && fabs(cos(g_fly.th)) > 0.2) p->facing = cos(g_fly.th) < 0 ? -1 : 1;
        p->frame = laden ? XF_ANIM(AN_BALANCE, (t / 7) % 2) : XF_LEAP;
    } else {                                            /* lands: swings upright, wings wide against the air */
        double dx = g_fly.gx - g_fly.x, low = floor - h * 0.5, dy = low - g_fly.y, near_ = clampd(dy / (260 * s), 0.16, 1);
        g_fly.vx += (clampd(dx * 1.6, -260 * s, 260 * s) * (dy > 20 * s) - g_fly.vx) * 0.09;
        g_fly.vy += (330 * s * near_ - g_fly.vy) * 0.1;
        wings_beat(dy < 260 * s ? 0.8 : 0.05, 1);
        g_fly.x += g_fly.vx * dt; g_fly.y += g_fly.vy * dt;
        if (fabs(g_fly.vx) > 30 * s) p->facing = g_fly.vx < 0 ? -1 : 1;
        p->frame = laden ? XF_ANIM(AN_BALANCE, (t / 7) % 2) : F_FALL0;
    }
    /* the body lies along the way (upright with passengers, on take-off and to land) */
    if (g_fly.loop || (g_fly.phase == 1 && !laden)) {
        double up = wrap_pi(g_fly.th + M_PI / 2);        /* 0: going straight up, + to the right */
        tilt = g_fly.loop ? -up : -clampd(up, -1.95, 1.95) * 0.72;
    } else tilt = -clampd(g_fly.vx / (700 * s), -0.3, 0.3) * (g_fly.phase == 2 ? -0.5 : 0.8);
    g_fly.ang = wrap_pi(g_fly.ang + wrap_pi(tilt - g_fly.ang) * (g_fly.loop ? 0.45 : 0.16));
    g_fly.x = clampd(g_fly.x, p->work_l + 50 * s, p->work_r - 50 * s);
    if (g_fly.y < p->work_t + h * 0.6) { g_fly.y = p->work_t + h * 0.6; if (g_fly.vy < 0) g_fly.vy = 0; }
    p->angle = g_fly.ang; p->px = g_fly.x + h * 0.5 * sin(p->angle); p->py = g_fly.y + h * 0.5 * cos(p->angle);
    if (p->py > floor && g_fly.phase != 2) { p->py = floor; g_fly.y = floor - h * 0.5; }
    for (int k = 0; k < g_fly.n; k++) {
        if (!puppet_of(g_fly.m[k], PUP_CARRIED)) continue;                          /* grabbed or shot off */
        Pet *o = &g_pets[g_fly.m[k]];
        double oh = stand_height(o), L = oh * 0.55, ax, ay, avx = g_fly.vx, avy = g_fly.vy;
        int up = k - 2;                                                             /* the third and fourth hang from the first two */
        if (up >= 0 && puppet_of(g_fly.m[up], PUP_CARRIED)) {
            Pet *u = &g_pets[g_fly.m[up]]; double ux = g_fly.mx[up] - u->sx[0], uy = g_fly.my[up] - u->sy[0], d = hypot(ux, uy); if (d < 1) d = 1;
            ax = u->sx[0] + ux / d * stand_height(u) * 0.86; ay = u->sy[0] + uy / d * stand_height(u) * 0.86; avx = g_fly.mvx[up]; avy = g_fly.mvy[up];
        } else { ax = p->px + (k % 2 ? 22 : -22) * s; ay = p->py - h * 0.04; }
        if (t <= TPS * 3 / 4) {                                                     /* leaps up to grab hold */
            double u = t / (TPS * 0.75), ox, oy; hand_off(o, XF_ANIM(AN_SWING, 0), 0, &ox, &oy);
            br_fly(o, ax - ox, ay - oy, u, 30 * o->s); o->frame = XF_ANIM(AN_SWING, 0);
            g_fly.mx[k] = ax; g_fly.my[k] = ay + L; g_fly.mvx[k] = avx; g_fly.mvy[k] = avy; o->sx[0] = ax; o->sy[0] = ay;
            continue;
        }
        hang_step(&g_fly.mx[k], &g_fly.my[k], &g_fly.mvx[k], &g_fly.mvy[k], ax, ay, avx, avy, L);
        o->sx[0] = ax; o->sy[0] = ay;
        hang_by_hand(o, XF_ANIM(AN_SWING, 0), ax, ay, (g_fly.mx[k] - ax) / L, (g_fly.my[k] - ay) / L);
    }
    if ((g_fly.phase == 2 && p->py >= floor - 2) || t > 17 * TPS) fly_end();
}
