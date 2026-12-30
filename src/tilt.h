/* Gravity follows the device (phones and tablets, off until switched on). Tilt it and everybody goes limp and slides to the low
 * side; tilt it far enough, or turn it, and that side is the new floor: they stay where they are on the glass, notice, and fall.
 * Shake it and they are thrown about.
 *
 * The engine itself always has "down" at the bottom. What turns is the whole world: `q` is the edge of the DEVICE that is the floor
 * (0 its natural bottom, then 1 right, 2 top, 3 left), `rot` how the system has turned its own picture (0..3 quarter turns), and
 * the front end draws the world turned by side = q + rot, so that when the system turns the screen a moment later, nothing moves.
 * Included by core.h when the front end defines CW_TILT; it supplies plat_side and plat_tilt. */
#pragma once
static int g_tilt_on;
static struct { int q, rot, side, dw, dh, pend, limp, shakes, have; double x, y, wx, wy, t, pend_t, shake_t, thrown_t, sx, sy; unsigned frame; } g_tl = { 0 };
static void plat_side(int side, int w, int h);      /* draw the world turned like this; it is w x h now */
static void plat_tilt(int on);                      /* start or stop calling tilt_sense */

static const wchar_t *const TILT_TURN[] = { L"WHOA the world turned", L"why is the wall the floor", L"wait which way is down", L"who turned the world??", L"my stomach...", L"AAAA", L"not again", L"gravity moved!!" };
static const wchar_t *const TILT_SHAKE[] = { L"EARTHQUAKE!!", L"stop shaking meee", L"WAAAH", L"im gonna be sick", L"hey!! i live here", L"put me DOWN" };
static const wchar_t *const TILT_SLIDE[] = { L"im slipping", L"whoaaa", L"hold it straight!!", L"we're tipping over" };
static void tilt_say(Pet *p, const wchar_t *const *l, int n) { if (rnd(0, 99) < 55) say(p, l[rand() % n], 55); }

/* whatever he is doing: he is a loose ragdoll now, where he is */
static int tilt_loosen(Pet *p, double vx, double vy)
{
    if (!p->alive || p->st == ST_BYE) return 0;
    if (p->st == ST_RAGDOLL && p->rb_on) return 0;
    if (p->uq) { if (p->uq >= GX_HIGHFIVE) ga_end(); if (p->uq) uq_end(p); }
    if (p->st == ST_DRAG || p->dragging) {
#ifdef CW_ROPE
        if (p->rope) rope_detach(p);
#endif
        if (p->dragging) end_drag(p);
        p->pressed = 0;
        if (p->st == ST_RAGDOLL) return 1;
    }
    end_inter(p);
    p->act = 0; p->pup = PUP_NONE; p->web = 0; p->hang_phase = 0; p->pounce = p->chain = p->job = 0; p->edge_pending = 0;
    p->plat = 0; p->jumping = p->popping = 0; p->flight = FLIGHT_ANY; p->tgt_kind = TGT_NONE; p->walk_to = -1; p->walk_follow = 0; p->sit_sleep = 0;
    memset(p->dec_win, 0, sizeof p->dec_win); memset(p->dec_st, 0, sizeof p->dec_st);
    if (!p->rb_on || !p->limbs) {
        double y = p->py + p->hop;
        p->hop = 0; p->limbs = 0;
        rb_begin_body(p, F_FALL0, p->px, y, p->angle, vx, vy, (rnd(0, 1) ? 1 : -1) * 0.1 * rnd(5, 25));
        rb_sync_pet(p);
    }
    p->rest_t = 0;
    set_state(p, ST_RAGDOLL, 0);
    limbs_begin(p);
    return 1;
}
static void tilt_loosen_all(double vx, double vy, const wchar_t *const *l, int n)
{
    stack_fall();
    for (int i = 0; i < WHO_COUNT; i++) if (tilt_loosen(&g_pets[i], vx + (vx || vy ? rnd(-150, 150) : 0), vy) && l) tilt_say(&g_pets[i], l, n);
}
/* nobody may be left past an edge (the system's bars are not equally wide on all sides) */
static void tilt_inside(Pet *p, int w, int h)
{
    double x0, y0, x1, y1, dx = 0, dy = 0; body_box(p, &x0, &y0, &x1, &y1);
    if (x0 > x1) return;
    if (x1 > w) dx = w - x1; if (x0 + dx < 0) dx = -x0;
    if (y1 > h) dy = h - y1; if (y0 + dy < 0) dy = -y0;
    for (int i = 0; i < p->nrb; i++) { p->rb[i].x += dx; p->rb[i].y += dy; rb_update_world(&p->rb[i]); rb_sync_prev(&p->rb[i]); }
}
/* another edge is the floor: the world turns under them, on the glass they stay put */
static void tilt_turn(int q)
{
    int by = (q - g_tl.q) & 3, ow = work_r, oh = work_b;
    g_tl.q = q; g_tl.side = (q + g_tl.rot) & 3;
    int w = g_tl.side & 1 ? g_tl.dh : g_tl.dw, h = g_tl.side & 1 ? g_tl.dw : g_tl.dh;
    if (by) {
        static const int C[4] = { 1, 0, -1, 0 }, S[4] = { 0, 1, 0, -1 };
        tilt_loosen_all(0, 0, NULL, 0);
        for (int i = 0; i < WHO_COUNT; i++) {
            Pet *p = &g_pets[i];
            if (!p->alive) continue;
            if (!p->rb_on) { p->px = clampd(p->px, 0, w); p->py = h; continue; }        /* (waving goodbye) */
            for (int k = 0; k < p->nrb; k++) {
                RBody *b = &p->rb[k]; double x = b->x - ow * 0.5, y = b->y - oh * 0.5, vx = b->vx, vy = b->vy;
                b->x = w * 0.5 + x * C[by] - y * S[by]; b->y = h * 0.5 + x * S[by] + y * C[by];
                b->vx = vx * C[by] - vy * S[by]; b->vy = vx * S[by] + vy * C[by];
                b->phi += by * M_PI / 2; rb_update_world(b); rb_sync_prev(b);
            }
            tilt_inside(p, w, h);
            rb_sync_pet(p); p->pv_valid = 0; p->rd_valid = 0; p->pt = 0; p->rest_t = 0;
            p->work_l = p->work_t = 0; p->work_r = w; p->work_b = h;
            if (p->st == ST_RAGDOLL && !p->dead) tilt_say(p, TILT_TURN, 8);
        }
        double x = g_tl.wx, y = g_tl.wy; g_tl.wx = x * C[by] - y * S[by]; g_tl.wy = x * S[by] + y * C[by];
    }
    else if (abs(w - ow) + abs(h - oh) > 0) {            /* only the picture's shape changed */
        int much = abs(h - oh) > 100; if (much) stack_fall();
        for (int i = 0; i < WHO_COUNT; i++) {
            Pet *p = &g_pets[i];
            if (!p->alive) continue;
            p->work_l = p->work_t = 0; p->work_r = w; p->work_b = h;
            /* in the middle of something that was measured on the old screen: a game, a stack, getting up */
            if ((much || abs(w - ow) > 100) && (p->uq || p->st == ST_BRIDGE || p->st == ST_GETUP || p->st == ST_WHANG || p->st == ST_EDGE)) tilt_loosen(p, 0, 0);
            if (p->rb_on) { tilt_inside(p, w, h); rb_sync_pet(p); }
            else if (p->st != ST_BYE) { p->px = clampd(p->px, 0, w); if (!p->plat && on_ground(p)) p->py += h - oh; }      /* (the floor is somewhere else at once, not at the next step) */
        }
    }
    work_l = work_t = 0; work_r = w; work_b = h; g_tl.limp = 0;
    plat_side(g_tl.side, w, h);
}
/* the system's picture is w x h now, turned by rot quarter turns */
static void tilt_screen(int w, int h, int rot)
{
    int natural = -rot & 3, first = !g_tl.dw;
    g_tl.dw = w; g_tl.dh = h; g_tl.rot = rot & 3;
    if (first || !g_tilt_on) { g_tl.q = natural; tilt_turn(natural); }
    else tilt_turn(g_tl.have && hypot(g_tl.x, g_tl.y) > 3.2 ? g_tl.q : natural);        /* lying flat: the picture decides */
}
static void tilt_set(int on)
{
    g_tilt_on = on; g_tl.have = 0; g_tl.limp = 0; g_tl.shakes = 0; g_tl.pend = -1; g_tl.wx = 0; g_tl.wy = 1;
    if (!on && g_tl.dw && g_tl.q != (-g_tl.rot & 3)) tilt_turn(-g_tl.rot & 3);
    plat_tilt(on);
}
/* a light tilt pulls like a big one, or nobody would slide before the device is half way round. 45 degrees stay 45, so that the pull is the same
 * before and after another side becomes the floor */
static double tilt_pull(double a) { return a < 24 ? a * 45 / 24 : a < 50 ? 45 : a; }
/* the accelerometer, m/s^2 along the device's own x (right) and y (up); t in seconds */
static void tilt_sense(double ax, double ay, double t)
{
    static const int C[4] = { 1, 0, -1, 0 }, S[4] = { 0, 1, 0, -1 };
    if (!g_tilt_on || !(fabs(ax) < 200) || !(fabs(ay) < 200)) return;
    double rx = -ax, ry = ay, dt = t - g_tl.t;          /* where things would fall, y down */
    if (!g_tl.have || dt > 1 || dt < 0) { g_tl.x = rx; g_tl.y = ry; dt = 0; g_tl.have = 1; g_tl.pend = -1; g_tl.shakes = 0; }
    g_tl.t = t; g_tl.frame = g_frame;
    double k = 1 - exp(-dt / 0.18); g_tl.x += (rx - g_tl.x) * k; g_tl.y += (ry - g_tl.y) * k;
    double m = hypot(g_tl.x, g_tl.y), jx = rx - g_tl.x, jy = ry - g_tl.y, j = hypot(jx, jy);
    int q = g_tl.q; double x = g_tl.x * C[q] - g_tl.y * S[q], y = g_tl.x * S[q] + g_tl.y * C[q], ux = jx * C[q] - jy * S[q], uy = jx * S[q] + jy * C[q];
    /* a shake: hard one way and then hard the other */
    if (t - g_tl.shake_t > 0.7) g_tl.shakes = 0;
    if (j > 10 && (!g_tl.shakes || jx * g_tl.sx + jy * g_tl.sy < 0)) { g_tl.shakes++; g_tl.shake_t = t; g_tl.sx = jx; g_tl.sy = jy; }
    int shaking = g_tl.shakes >= 2;
    if (shaking && t - g_tl.thrown_t > 0.5) { g_tl.thrown_t = t; tilt_loosen_all(ux / j * 700, uy / j * 500 - 350, TILT_SHAKE, 6); }
    if (m > (g_tl.limp ? 1.2 : 1.6)) {                  /* (nearly flat on the table there is no low side) */
        int was = g_tl.limp, turns = m > 2.6; double a = atan2(fabs(x), y) * 180 / M_PI, f = tilt_pull(turns ? a : fmin(a, 80)) * M_PI / 180;
        g_tl.wx = (x < 0 ? -1 : 1) * sin(f); g_tl.wy = cos(f);
        g_tl.limp = a > (was ? 9 : 15) && fabs(x) > (was ? 0.8 : 1.3);
        if (g_tl.limp && !was) tilt_loosen_all(0, 0, TILT_SLIDE, 4);
        int to = a <= 50 || !turns ? -1 : (q + (a > 135 ? 2 : x > 0 ? 1 : 3)) & 3;
        if (to != g_tl.pend) { g_tl.pend = to; g_tl.pend_t = t; }
        if (to >= 0 && !shaking && t - g_tl.pend_t > 0.2) { g_tl.pend = -1; tilt_turn(to); return; }
    } else { g_tl.wx = 0; g_tl.wy = 1; g_tl.limp = 0; g_tl.pend = -1; }
    if (j > 3) { g_tl.wx += ux / 9.81 * 1.5; g_tl.wy += uy / 9.81 * 1.5; }
}
/* which way loose things are pulled */
static void tilt_world(RBWorld *w)
{
    if (!g_tilt_on || !g_tl.have || g_frame - g_tl.frame > 40) return;
    w->gx = w->g * g_tl.wx; w->g *= g_tl.wy;
}
static int tilt_limp(void) { return g_tilt_on && g_tl.limp; }
static void tilt_tick(void)
{
    if (g_tl.limp && g_frame - g_tl.frame > 40) g_tl.limp = 0;        /* the sensor went quiet */
    if (g_tilt_on && g_tl.limp) tilt_loosen_all(0, 0, NULL, 0);      /* who just came in slips too */
}
