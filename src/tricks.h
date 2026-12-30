/* Airborne tricks, as puppets (ST_BRIDGE): Kai flies with wings and can carry up to four; Trey hops from head to head; and
 * anyone may jump at somebody hanging from a window, to hang on them, swing off them or drag them down. Grabbing, hitting
 * or shooting a puppet takes it out of ST_BRIDGE, which ends its part (tricks_tick lets go of anyone depending on it). */
static int g_uq_hold_random;             /* the tests: nothing starts by itself */
static double grav_px(void) { return g_world.g > 100 ? g_world.g : 100; }

/* one tick of a weight (mx,my) on a stiff arm of length L hanging from (ax,ay) */
static void hang_step(double *mx, double *my, double *vx, double *vy, double ax, double ay, double avx, double avy, double L)
{
    for (int k = 0; k < 4; k++) {
        double dt = 1.0 / TPS / 4;
        *vy += grav_px() * dt; *mx += *vx * dt; *my += *vy * dt;
        double rx = *mx - ax, ry = *my - ay, d = hypot(rx, ry); if (d < 1) { rx = 0; ry = d = 1; }
        rx /= d; ry /= d; *mx = ax + rx * L; *my = ay + ry * L;
        double out = (*vx - avx) * rx + (*vy - avy) * ry; *vx -= out * rx; *vy -= out * ry;
    }
    *vx = avx + (*vx - avx) * 0.99; *vy = avy + (*vy - avy) * 0.99;
}
static int puppet_of(int who, int kind) { Pet *p = &g_pets[who]; return p->alive && p->st == ST_BRIDGE && p->pup == kind; }

/* Nobody gets yanked across the screen: anyone too far off walks over first. 1 = close enough. */
static int near_walk(Pet *p, double x, double range)
{
    double d = x - p->px;
    if (fabs(d) <= range) return 1;
    p->facing = d < 0 ? -1 : 1; p->px += p->facing * 4.5 * p->s; p->angle = 0;
    p->frame = F_WALK0 + (g_tick / 2 + p->who) % 6;
    return 0;
}
static void jump_from_here(Pet *p) { p->from_x = p->px; p->from_y = p->py; p->pup_t = 0; p->pup_phase = 1; }

#include "wings.h"

/* ---- Trey: head, to head, to head, until it goes wrong */
static int hop_next(Pet *p, int not_who, double reach)
{
    int best = -1; double bd = 1e18, h = stand_height(p);
    for (int i = 0; i < WHO_COUNT; i++) {
        Pet *o = &g_pets[i];
        if (i == p->who || i == not_who || !sc_free(o) || o->uq || o->plat_bot) continue;
        double head = o->py - stand_height(o) * 0.95, d = hypot(o->px - p->px, head - p->py);
        if (d < bd && fabs(o->px - p->px) < reach * p->s && p->py - head < max_rise(p) && head > p->work_t + h) { bd = d; best = i; }
    }
    return best;
}
static int start_headhop(Pet *p)
{
    if (!sc_free(p) || p->uq || p->st == ST_SIT) return 0;
    int to = hop_next(p, -1, 600);
    if (to < 0) return 0;
    pup_begin(p, PUP_HOP); p->uq_with = to; p->uq_ph = 0; p->uq_v = -1;
    say(p, p->who == WHO_JUMPLINE ? L"stand still pls" : L"parkour bro", 35);
    return 1;
}
static void hop_fall(Pet *p, const wchar_t *what) { say(p, what, 45); p->angle = 0; pup_drop(p, p->facing * 220 * p->s, -180 * p->s); }
static int jp_off(Pet *p, Pet *o);                      /* jumpline.h */
static void hop_tick(Pet *p)
{
    Pet *o = &g_pets[p->uq_with];
    if (!sc_free(o) && !(o->alive && o->st == ST_SURPRISE)) { hop_fall(p, L"WOAH"); return; }
    if (!p->pup_phase) {                                /* gets close enough for the first jump */
        if (!near_walk(p, o->px, 190 * p->s)) { if (++p->pup_t > 10 * TPS) hop_fall(p, L"too far"); return; }
        jump_from_here(p);
    }
    int t = ++p->pup_t;
    double head = o->py - stand_height(o) * 0.95;
    if (t <= 20) {
        p->facing = o->px < p->from_x ? -1 : 1;
        br_fly(p, o->px, head, t / 20.0, 90 * p->s); p->frame = XF_LEAP;
        if (t == 20) { say(o, pick(CHARS[o->who].hop), 30); p->uq_ph++; }
    } else {
        p->px = o->px; p->py = head; p->frame = t < 27 ? F_LAND : XF_ANIM(AN_BALANCE, (t / 4) % 2);
        if (t < 30) return;
        if (p->who == WHO_JUMPLINE && (p->uq_ph >= 4 || rnd(0, 99) < 35 || hop_next(p, p->uq_with, 210) < 0) && jp_off(p, o)) return;        /* she means to, and lands on her feet */
        if (p->who != WHO_JUMPLINE && rnd(0, 99) < 8 * p->uq_ph) { hop_fall(p, L"nah nah NAH"); return; }       /* the longer it goes, the likelier */
        int prev = (int)p->uq_v, to = hop_next(p, prev >= 0 && alive_count() > 2 ? prev : p->uq_with, 210);
        if (to < 0) { hop_fall(p, L"no more heads?"); return; }
        p->uq_v = p->uq_with; p->uq_with = to; p->pup_t = 0; p->from_x = p->px; p->from_y = p->py;
    }
}

/* ---- Yottsu: grab somebody, whirl them round overhead until you both take off */
#define UQ_ROTOR (UQ_WINGS + 1)
static struct { int on, who, v, t, close_by, wait; double th, om, x, y; } g_heli;
static int start_heli(Pet *p)
{
    if (g_heli.on || !sc_free(p) || p->uq || p->st == ST_SIT) return 0;
    int best = -1; double bd = 600 * p->s;
    for (int i = 0; i < WHO_COUNT; i++) { Pet *o = &g_pets[i]; double d = fabs(o->px - p->px); if (i != p->who && sc_free(o) && !o->uq && d < bd && fabs(o->py - p->py) < 20) { bd = d; best = i; } }
    if (best < 0) return 0;
    memset(&g_heli, 0, sizeof g_heli); g_heli.on = 1; g_heli.who = p->who; g_heli.v = best; g_heli.om = 4; g_heli.x = p->px; g_heli.y = p->py;
    pup_begin(p, PUP_HELI); pup_begin(&g_pets[best], PUP_HELI);
    p->uq = UQ_ROTOR; p->uq_t = 0; p->gen++;
    say(p, L"c'mere", 35);
    return 1;
}
static void heli_end(void)
{
    double side = cos(g_heli.th) < 0 ? -1 : 1;
    if (puppet_of(g_heli.v, PUP_HELI)) { Pet *o = &g_pets[g_heli.v]; o->angle = 0; pup_drop(o, side * 620 * o->s, -260 * o->s); say(o, L"AAAAA", 40); }
    if (puppet_of(g_heli.who, PUP_HELI)) { Pet *p = &g_pets[g_heli.who]; p->angle = 0; pup_drop(p, -side * 140 * p->s, -60 * p->s); }
    g_heli.on = 0;
}
static void heli_tick(void)
{
    if (!g_heli.on) return;
    if (!puppet_of(g_heli.who, PUP_HELI) || !puppet_of(g_heli.v, PUP_HELI)) { heli_end(); return; }
    Pet *p = &g_pets[g_heli.who], *o = &g_pets[g_heli.v];
    if (!g_heli.close_by) {                                  /* walks up to them first */
        o->frame = F_STAND;
        if (!near_walk(p, o->px, 90 * p->s)) {
            if (++g_heli.wait > 12 * TPS) { g_heli.on = 0; p->pup = o->pup = PUP_NONE; set_state(p, ST_STAND, 60); set_state(o, ST_STAND, 60); }
            return;
        }
        g_heli.close_by = 1; g_heli.x = p->px; jump_from_here(o); o->facing = p->px < o->px ? -1 : 1;
    }
    int t = ++g_heli.t, spin = t > TPS * 3 / 4;
    double s = p->s, ox, oy, ax, ay;
    p->frame = XF_ANIM(AN_CHEER, 0); p->facing = 1; p->angle = 0;
    if (t > 3 * TPS) {                                   /* lift off */
        double top = p->work_t + stand_height(p) * 1.7, up = fmin(1.0, (t - 3 * TPS) / (2.0 * TPS));
        double aim_y = t > 8 * TPS ? g_heli.y : g_heli.y + (top - g_heli.y) * up;
        p->py += clampd(aim_y - p->py, -5 * s, 4 * s);
        p->px = clampd(g_heli.x + sin((t - 3 * TPS) * 0.035) * 260 * s * up, p->work_l + 130 * s, p->work_r - 130 * s);
        if (t == (int)(3 * TPS) + 1) say(p, L"HELICOPTER!!", 60);
    }
    hand_off(p, p->frame, 0, &ox, &oy); ax = p->px + ox; ay = p->py + oy;
    if (!spin) {                                         /* the grab */
        double vx, vy; hand_off(o, XF_ANIM(AN_SWING, 0), 0, &vx, &vy);
        br_fly(o, ax - vx, ay - vy, t / (TPS * 0.75), 60 * s); o->frame = XF_ANIM(AN_SWING, 0);
        if (t == (int)(TPS / 2)) say(o, L"wait WAIT", 30);
    } else {
        g_heli.om = fmin(34, g_heli.om + 0.22); g_heli.th += g_heli.om / TPS;
        double c = cos(g_heli.th), dx = (c < 0 ? -1 : 1) * (0.55 + 0.45 * fabs(c)), dy = 0.04 + 0.22 * sin(g_heli.th), d = hypot(dx, dy);
        o->facing = c < 0 ? -1 : 1;
        hang_by_hand(o, XF_ANIM(AN_SWING, 0), ax, ay, dx / d, dy / d);
    }
    p->uq_t = t; p->gen++;
    if ((t > 8 * TPS && p->py >= g_heli.y - 3) || t > 14 * TPS) heli_end();
}

/* ---- jumping at somebody who is hanging on a window */
static int hanging(const Pet *v) { return v->alive && !v->dead && (v->st == ST_WHANG || v->st == ST_EDGE); }
static int start_cling(Pet *p, Pet *v, int how)        /* how: 0 hangs on them, 1 swings off them, 2 drags them down */
{
    if (p == v || !sc_free(p) || p->uq || p->st == ST_SIT || !hanging(v)) return 0;
    for (int i = 0; i < WHO_COUNT; i++) if (puppet_of(i, PUP_CLING) && g_pets[i].uq_with == v->who) return 0;     /* one passenger */
    if (fabs(v->px - p->px) > (p->plat ? 150 : 500) * p->s || (p->py - stand_height(p)) - v->py > max_rise(p)) return 0;
    pup_begin(p, PUP_CLING);
    p->uq_with = v->who; p->uq_ph = how; p->uq_v = 0;
    say(p, how == 2 ? L"get down here!" : how == 1 ? L"coming through!" : L"scoot over!", 40);
    return 1;
}
static void cling_tick(Pet *p)
{
    Pet *v = &g_pets[p->uq_with];
    double L = stand_height(p) * 0.55;
    if (!hanging(v)) { p->angle = 0; pup_drop(p, p->uq_v ? p->wvx : 0, p->uq_v ? p->wvy : 0); return; }
    if (!p->pup_phase) {                                /* walks underneath before jumping */
        if (!near_walk(p, v->px, 140 * p->s)) { if (++p->pup_t > 10 * TPS) pup_drop(p, 0, 0); return; }
        jump_from_here(p);
    }
    int t = ++p->pup_t;
    double ax = v->px, ay = v->py;                                       /* their ankles */
    if (!p->uq_v) {
        double u = t / 18.0, ox, oy; hand_off(p, XF_ANIM(AN_SWING, 0), 0, &ox, &oy);
        br_fly(p, ax - ox, ay - oy, u, 50 * p->s); p->frame = XF_ANIM(AN_SWING, 0);
        if (u >= 1) { p->uq_v = 1; p->pup_t = 0; p->sx[0] = ax; p->sy[0] = ay; p->sx[1] = ax; p->sy[1] = ay + L; p->wvx = p->facing * (p->uq_ph == 1 ? 420 : 200) * p->s; p->wvy = 0; say(v, L"HEY!!", 40); }
        return;
    }
    double avx = (ax - p->sx[0]) * TPS, avy = (ay - p->sy[0]) * TPS;
    p->sx[0] = ax; p->sy[0] = ay;
    if (p->uq_ph == 1) { double sp = hypot(p->wvx, p->wvy); if (sp > 1) { p->wvx *= 1 + 0.025; p->wvy *= 1 + 0.025; } }     /* pumps harder */
    hang_step(&p->sx[1], &p->sy[1], &p->wvx, &p->wvy, ax, ay, avx, avy, L);
    hang_by_hand(p, XF_ANIM(AN_SWING, p->wvx * p->facing > 0), ax, ay, (p->sx[1] - ax) / L, (p->sy[1] - ay) / L);
    if (p->uq_ph == 1 && t > TPS && p->wvy < 0 && p->wvx * p->facing > 0) { double vx = p->wvx, vy = p->wvy; p->angle = 0; say(p, L"wheee!", 35); pup_drop(p, vx, vy - 200 * p->s); }
    else if (p->uq_ph == 2 && t > TPS * 3 / 2) { p->angle = 0; pup_drop(p, p->wvx * 0.4, 200 * p->s); release_scripted(v, 1); say(v, L"NOOO", 40); }
    else if (t > 4 * TPS) { p->angle = 0; pup_drop(p, p->wvx, p->wvy); }
}

/* ---- two pick a third one up by the ends, swing, and let fly. From the first touch on he is a limp body with weight: his hands and feet are tied
 * to their hands, gravity and their swinging do the rest, and when they let go he simply keeps the speed he has.
 * (out: somebody a chain has let go of, towers.h: wherever he goes, the sides of the screen wrap) */
enum { HV_AT = 4 };
static struct { int on, a, b, v, t, out, wait, flip, n, dir, body[HV_AT], side[HV_AT]; double x, floor, vx, vy, sec, span, ax, bx, lx[HV_AT], ly[HV_AT], sx[HV_AT], sy[HV_AT], px[HV_AT], py[HV_AT]; unsigned next; } g_hv;
static const double HV_LIFT = 0.6, HV_GO = 2.2, HV_T = 0.3;
static void heave_let(Pet *o)
{
    o->pup = PUP_NONE; o->web = 0; o->plat = 0; o->jumping = o->popping = 0; o->hop = 0; o->flight = FLIGHT_ANY; o->tgt_kind = TGT_NONE; o->tgt_win = 0; o->rest_t = 0; o->was_thrown = 1;
    memset(o->dec_st, 0, sizeof o->dec_st); rb_sync_pet(o); choose_throw_target(o); set_state(o, ST_RAGDOLL, 0);
}
static void stand_again(int who) { if (puppet_of(who, PUP_HEAVE)) { Pet *p = &g_pets[who]; if (p->rb_on) { heave_let(p); return; } p->pup = PUP_NONE; p->angle = 0; set_state(p, ST_STAND, rnd(60, 120)); } }
/* the end of a body farthest from (x,y), both in its own coordinates */
static double heave_tip(const RBody *B, double x, double y, double *lx, double *ly)
{
    double best = -1; *lx = x; *ly = y;
    for (int k = 0; k < B->n; k++) { double d = hypot(B->lx[k] - x, B->ly[k] - y); if (d > best) { best = d; *lx = B->lx[k]; *ly = B->ly[k]; } }
    return best < 0 ? 0 : best * 0.93;
}
static void heave_grab(Pet *o)
{
    o->limbs = 0; o->hop = 0; rb_begin_body(o, F_STAND, o->px, o->py, 0, 0, 0, 0); limbs_begin(o);
    g_hv.n = 0; double len[2] = { 0, 0 };
    if (o->limbs) {
        static const int l[HV_AT] = { L_ARM_FAR, L_ARM_NEAR, L_LEG_FAR, L_LEG_NEAR };
        for (int i = 0; i < HV_AT; i++) {
            int bi = o->bidx[l[i]]; if (bi < 0) continue;
            const double *j = o->jnt[o->rb_fi][limb_joint(l[i])]; int n = g_hv.n++; RBody *B = &o->rb[bi];
            double d = heave_tip(B, j[0] - B->com_sx, j[1] - B->com_sy, &g_hv.lx[n], &g_hv.ly[n]);
            g_hv.lx[n] = (j[0] - B->com_sx) + (g_hv.lx[n] - (j[0] - B->com_sx)) * 0.93; g_hv.ly[n] = (j[1] - B->com_sy) + (g_hv.ly[n] - (j[1] - B->com_sy)) * 0.93;
            g_hv.body[n] = bi; g_hv.side[n] = i > 1; if (d > len[i > 1]) len[i > 1] = d;
        }
        const double (*J)[2] = o->jnt[o->rb_fi]; g_hv.span = len[0] + len[1] + fabs(J[LJ_HIP_NEAR][1] - J[LJ_SH_NEAR][1]);
    }
    int up = 0, down = 0; for (int i = 0; i < g_hv.n; i++) { up += !g_hv.side[i]; down += g_hv.side[i]; }
    if (!up || !down) {                                  /* a ball: by the top and the bottom of it */
        if (o->limbs) { o->limbs = 0; rb_begin_body(o, F_STAND, o->px, o->py, 0, 0, 0, 0); }
        RBody *B = &o->rb[0]; int hi = 0, lo = 0; for (int k = 0; k < B->n; k++) { if (B->ly[k] < B->ly[hi]) hi = k; if (B->ly[k] > B->ly[lo]) lo = k; }
        g_hv.n = B->n ? 2 : 0; for (int i = 0; i < g_hv.n; i++) { int k = i ? lo : hi; g_hv.body[i] = 0; g_hv.side[i] = i; g_hv.lx[i] = B->lx[k] * 0.94; g_hv.ly[i] = B->ly[k] * 0.94; }
        g_hv.span = B->n ? hypot(g_hv.lx[1] - g_hv.lx[0], g_hv.ly[1] - g_hv.ly[0]) : 0;
    }
    for (int i = 0; i < g_hv.n; i++) { rb_local_to_world(&o->rb[g_hv.body[i]], g_hv.lx[i], g_hv.ly[i], &g_hv.sx[i], &g_hv.sy[i]); g_hv.px[i] = g_hv.sx[i]; g_hv.py[i] = g_hv.sy[i]; }
    g_hv.span *= 0.97; g_hv.ax = g_pets[g_hv.a].px; g_hv.bx = g_pets[g_hv.b].px; g_hv.dir = o->px < o->work_l + 700 * o->s ? 1 : o->px > o->work_r - 700 * o->s ? -1 : rnd(0, 1) ? 1 : -1;      /* (not against the wall next to them) */ g_hv.sec = 0;
    g_hv.vx = rnd(95, 180) * o->s; g_hv.vy = -rnd(95, 150) * o->s;
}
/* where the two and their hands are at that moment */
static void heave_hands(double t, double h[2][2])
{
    Pet *c[2] = { &g_pets[g_hv.a], &g_pets[g_hv.b] }; double s = g_pets[g_hv.v].s, w = 2 * M_PI / 0.8, x = 0, y = 0;
    if (t > HV_LIFT && t < HV_GO) { double q = (t - HV_LIFT) / (HV_GO - HV_LIFT); x = g_hv.dir * (8 + 30 * q) * s * sin(w * (t - HV_LIFT)); y = -x * x / (110 * s); }
    else if (t >= HV_GO) { double u = fmin(1, (t - HV_GO) / HV_T); x = g_hv.dir * (38 * s * w * u * HV_T + g_hv.vx * u * u); y = g_hv.vy * u * u; }
    for (int i = 0; i < 2; i++) {
        double u = fmin(1, t / HV_LIFT), ox, oy, k = t >= HV_GO ? 0.45 : 0.6; u = u * u * (3 - 2 * u);
        c[i]->facing = i ? -1 : 1; c[i]->frame = t > HV_GO + HV_T * 0.4 ? XF_ANIM(AN_CHEER, 0) : XF_ANIM(AN_HOLD, 0);
        hand_off(c[i], XF_ANIM(AN_HOLD, 0), 0, &ox, &oy);
        double at = g_hv.x + (i ? 0.5 : -0.5) * g_hv.span - ox, from = i ? g_hv.bx : g_hv.ax;
        c[i]->px = from + (at - from) * u + x * k; h[i][0] = g_hv.x + (i ? 0.5 : -0.5) * g_hv.span + x; h[i][1] = c[i]->py + oy + y;
    }
}
/* one step of him in their hands (every frame) */
static void heave_frame(Pet *o)
{
    if (!g_hv.on || g_hv.v != o->who || g_hv.out || !g_hv.n || !puppet_of(g_hv.a, PUP_HEAVE) || !puppet_of(g_hv.b, PUP_HEAVE)) return;
    double h[2][2], u, t = g_hv.sec += FRAME_DT; heave_hands(t, h); u = fmin(1, t / HV_LIFT); u = u * u * (3 - 2 * u);
    RBody bd[RB_MAXB + HV_AT]; RBJoint jt[RB_MAXJ + HV_AT]; int nb = o->nrb, nj = o->limbs ? o->nrj : 0;
    memcpy(bd, o->rb, nb * sizeof *bd); memcpy(jt, o->rj, nj * sizeof *jt);
    for (int j = 0; j < nj; j++) jt[j].k = 0;
    for (int i = 0; i < g_hv.n; i++) {                   /* their hands: things that cannot be moved, on their way */
        RBody *B = &bd[nb + i]; memset(B, 0, sizeof *B); double x = g_hv.sx[i] + (h[g_hv.side[i]][0] - g_hv.sx[i]) * u, y = g_hv.sy[i] + (h[g_hv.side[i]][1] - g_hv.sy[i]) * u;
        B->x = g_hv.px[i]; B->y = g_hv.py[i]; B->vx = (x - B->x) / FRAME_DT; B->vy = (y - B->y) / FRAME_DT; B->c = 1; g_hv.px[i] = x; g_hv.py[i] = y;
        RBJoint *J = &jt[nj + i]; memset(J, 0, sizeof *J); J->a = nb + i; J->b = g_hv.body[i]; J->lbx = g_hv.lx[i]; J->lby = g_hv.ly[i];
    }
    RBSurf sf[8]; int ns = world_surfaces(o, sf); RBWorld w = g_world; w.nsub = 8; w.iters = 20; w.air_ang = 1.2; w.air_lin = 0.2; w.mu = 0.1;
    rb_step(bd, nb + g_hv.n, jt, nj + g_hv.n, sf, ns, &w, NULL, FRAME_DT, NULL);
    memcpy(o->rb, bd, nb * sizeof *bd); rb_sync_pet(o);
    if (t + FRAME_DT > HV_GO + HV_T) {                             /* and gone */
        g_hv.t = -1; heave_let(o); say(&g_pets[g_hv.b], L"THREE!!", 40); say(o, L"AAAAAA", 45);
    }
}
static int start_heave(void)
{
    if (g_hv.on) return 0;
    int c[WHO_COUNT], n = 0;
    for (int i = 0; i < WHO_COUNT; i++) { Pet *p = &g_pets[i]; if (sc_free(p) && !p->uq && p->st != ST_SIT && !p->plat) c[n++] = i; }
    if (n < 3) return 0;
    int v = c[rand() % n], a = -1, b = -1;
    for (int k = 0; k < n; k++) {                        /* the two nearest to the victim */
        int i = c[k]; if (i == v) continue;
        double d = fabs(g_pets[i].px - g_pets[v].px);
        if (a < 0 || d < fabs(g_pets[a].px - g_pets[v].px)) { b = a; a = i; }
        else if (b < 0 || d < fabs(g_pets[b].px - g_pets[v].px)) b = i;
    }
    if (g_pets[a].px > g_pets[b].px) { int t = a; a = b; b = t; }
    Pet *o = &g_pets[v];
    unsigned keep = g_hv.next; memset(&g_hv, 0, sizeof g_hv); g_hv.next = keep;
    g_hv.on = 1; g_hv.a = a; g_hv.b = b; g_hv.v = v; g_hv.floor = o->py;
    g_hv.x = clampd(o->px, o->work_l + 200 * o->s, o->work_r - 200 * o->s);
    pup_begin(&g_pets[a], PUP_HEAVE); pup_begin(&g_pets[b], PUP_HEAVE); pup_begin(o, PUP_HEAVE);
    say(&g_pets[a], L"grab the legs", 40);
    return 1;
}
static void heave_end(void) { stand_again(g_hv.a); stand_again(g_hv.b); stand_again(g_hv.v); g_hv.on = 0; }
static void heave_tick(void)
{
    if (!g_hv.on) return;
    if (g_hv.t < 0) {                                    /* thrown: they look after him for a moment */
        for (int i = 0; i < 2; i++) { int w = i ? g_hv.b : g_hv.a; if (puppet_of(w, PUP_HEAVE)) g_pets[w].frame = g_hv.t < -6 ? XF_ANIM(AN_CHEER, (-g_hv.t / 5) % 2) : XF_ANIM(AN_CHEER, 0); }
        if (--g_hv.t < -(int)(0.8 * TPS)) heave_end(); return;
    }
    if (!puppet_of(g_hv.v, PUP_HEAVE)) { heave_end(); return; }
    Pet *o = &g_pets[g_hv.v];
    double s = o->s, h = stand_height(o);
    if (g_hv.out) {                                      /* in the air */
        g_hv.vy += grav_px() / TPS; o->px += g_hv.vx / TPS; o->py += g_hv.vy / TPS;
        double out = half_w(o);
        if (o->px < o->work_l - out) o->px = o->work_r + out; else if (o->px > o->work_r + out) o->px = o->work_l - out;
        if (o->py < o->work_t + h && g_hv.vy < 0) { o->py = o->work_t + h; g_hv.vy = 0; }
        o->angle += (g_hv.vx < 0 ? -0.28 : 0.28) * (g_hv.flip ? -1 : 1); o->frame = XF_LEAP;
        if ((g_hv.vy > 0 && o->py >= g_hv.floor && o->px > o->work_l + out && o->px < o->work_r - out) || ++g_hv.t > 6 * TPS) {
            o->angle = 0; if (o->py > g_hv.floor) o->py = g_hv.floor;
            pup_drop(o, g_hv.vx * 0.35, -120 * s); g_hv.on = 0;
        }
        return;
    }
    if (!puppet_of(g_hv.a, PUP_HEAVE) || !puppet_of(g_hv.b, PUP_HEAVE)) { heave_end(); return; }
    Pet *a = &g_pets[g_hv.a], *b = &g_pets[g_hv.b];
    if (!g_hv.t) {                                       /* everyone walks to their spot */
        int here = near_walk(a, g_hv.x - h * 0.45, 5 * s);
        here &= near_walk(b, g_hv.x + h * 0.45, 5 * s);
        here &= near_walk(o, g_hv.x, 5 * s);
        if (!here) { if (++g_hv.wait > 15 * TPS) heave_end(); return; }
        say(o, L"wait what", 30); heave_grab(o); if (!g_hv.n) { heave_end(); return; }
    }
    if (++g_hv.t == (int)(0.9 * TPS)) say(a, L"one... two...", 40);
    if (g_hv.t > 6 * TPS) heave_end();
}

static unsigned g_cling_next;
static void tricks_tick(void)
{
    fly_tick();
    heli_tick();
    heave_tick();
    if (!g_uq_hold_random && !g_gun && g_tick >= g_hv.next) {
        int first = !g_hv.next;
        g_hv.next = g_tick + (unsigned)(rnd(45, 100) * TPS);
        if (!first) start_heave();
    }
    for (int i = 0; i < WHO_COUNT; i++) {
        Pet *p = &g_pets[i];
        if (!p->alive || p->st != ST_BRIDGE) continue;
        if (p->pup == PUP_HOP) hop_tick(p);
        else if (p->pup == PUP_CLING) cling_tick(p);
        else if (p->pup == PUP_CARRIED && !g_fly.on) { p->angle = 0; pup_drop(p, 0, 0); }
    }
    if (g_tick < g_cling_next || g_gun) return;                 /* somebody dangling is an invitation */
    g_cling_next = g_tick + (unsigned)(rnd(2, 5) * TPS);
    for (int i = 0; i < WHO_COUNT; i++) {
        if (!hanging(&g_pets[i]) || rnd(0, 99) >= 55) continue;
        int c[WHO_COUNT], n = 0;
        for (int k = 0; k < WHO_COUNT; k++) if (k != i && sc_free(&g_pets[k]) && !g_pets[k].uq) c[n++] = k;
        while (n) { int k = rand() % n; if (start_cling(&g_pets[c[k]], &g_pets[i], rnd(0, 2))) return; c[k] = c[--n]; }
    }
}
