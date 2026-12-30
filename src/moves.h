/* Ways to get to a place on the screen, for ai.h: a pet who has to press a button never takes the same road twice in a row.
 * A move is a list of steps (run there, fly there, drift there ...), so a new one is a few lines in aim_go(). Included by core.h. */
#pragma once
enum { MV_LEAP, MV_RUNUP, MV_HOPS, MV_WALLKICK, MV_FLIP, MV_SKYDIVE, MV_ZOOM, MV_BALLOON, MV_GRAPPLE, MV_CANNONBALL, MV_MISS, MV_CLIMB,
       MV_LOOP, MV_POGO, MV_MOONWALK, MV_CREEP, MV_JUMPUP, MV_ROPEUP, MV_SWING, MV_LEDGE, MV_COUNT, MV_FLY /* only Kai: see aim_go */, MV_DOUBLE /* aim_double */ };
enum { SG_ARC, SG_LINE, SG_RUN, SG_DRIFT, SG_WAIT, SG_CIRCLE, SG_CLIMB, SG_ROPE, SG_SWING, SG_PRESS };
typedef struct { int k; double x, y, d, spin; const wchar_t *say; int back; } Seg;
/* on: 1 on his way, 2 arrived. feet: (x,y) is where his feet go, and he stays there (others can stand on him) until on is 0;
   (play: he does not stay, he is there just for fun). ax, ay: what his rope is tied to
   otherwise it is where his fingertip goes: he ends next to it, pulls his arm back and presses (hit), and drops off */
static struct { int on, feet, n, i, rope, wings, dir, rk, stood, hit, pose, play; double x, y, fx, fy, sx, sy, ax, ay; Seg s[15]; } g_aim[WHO_COUNT];

static void aim_wings_out(Pet *p);                       /* uniques.h */
#define PRESS_D 0.6                                      /* one press, and when in it the finger arrives */
#define PRESS_HIT 0.4
/* where his feet have to be, which way he looks and which of the XF_REACH poses, so that his fingertip is on (x,y) */
static void aim_reach(Pet *p, double x, double y, double *fx, double *fy)
{
    int w = p->who, dir = fabs(x - p->px) > 4 ? (x > p->px ? 1 : -1) : p->facing > 0 ? 1 : -1;
    double L = p->work_l + 20 * p->s, R = p->work_r - 20 * p->s;
    for (int turn = 0; ; turn++) {
        int fi = dir > 0, mid = XF_REACH(4, 1), k = 4, stood = 0; need_frame(p, fi, mid);
        double *h = p->xhand[fi][mid - F_COUNT], (*J)[2] = p->jnt[4 + fi], jy = J[limb_joint(L_ARM_FAR)][1], len = hypot(h[0] - J[limb_joint(L_ARM_FAR)][0], h[1] - jy);
        if (!FS(p)->rigid && p->lay[4 + fi][L_TORSO]) {
            double fl = p->work_b - frame_low(p, F_STAND) - as_y(p) + jy, best = 1e9;          /* his shoulder, when he stands on the floor */
            for (int i = 0; i < RC_AIR; i++) { double d = fabs(fl + len * cos(reach_deg(i) * M_PI / 180) - y); if (d < best) { best = d; k = i; } }
            stood = best < 5 * p->s;
            if (!stood) k = y < fl ? RC_AIR + rnd(0, 1) : RC_LOW;
        }
        int fr = XF_REACH(k, 1); need_frame(p, fi, fr); need_frame(p, fi, fr - 1); h = p->xhand[fi][fr - F_COUNT];
        *fx = x - (h[0] - as_x(p)); *fy = y - (h[1] - as_y(p));
        g_aim[w].dir = dir; g_aim[w].rk = k; g_aim[w].stood = stood || k == RC_LOW;
        if (turn || (*fx >= L && *fx <= R)) return;
        dir = -dir;                                      /* no room on this side of it */
    }
}
static void aim_seg(int who, int k, double x, double y, double d, double spin, const wchar_t *say_)
{
    if (g_aim[who].n >= 14 + (k == SG_PRESS)) return;
    Seg *q = &g_aim[who].s[g_aim[who].n++];
    q->k = k; q->x = x; q->y = y; q->d = d < 0.05 ? 0.05 : d; q->spin = spin; q->say = say_; q->back = 0;
}
/* a window (or anything else to stand on) that is a step on the way up from the floor to (x,y) */
static int aim_ledge(Pet *p, double x, double y, double *lx, double *ly)
{
    double floor_ = p->work_b - frame_low(p, F_STAND), best = 1e9, s = p->s;
    for (int i = 0; i < g_nplats; i++) {
        Plat *q = &g_plats[i]; double fy = q->y - frame_low(p, F_STAND);
        if (q->bot || q->x1 - q->x0 < 90 * s || fy > floor_ - 80 * s || fy < y + 60 * s || q->y - stand_height(p) < p->mon_t) continue;
        double a = clampd(x, q->x0 + 35 * s, q->x1 - 35 * s), off = fabs(a - x) + fabs(fy - (floor_ + y) / 2) * 0.5;
        if (a < p->work_l || a > p->work_r || fabs(a - x) > 420 * s || off >= best) continue;
        best = off; *lx = a; *ly = fy;
    }
    return best < 1e9;
}
static struct { int b, made; double a, x, y, run, sg; } g_dj;                    /* the double jump that is being set up: who is below, and where */
static int aim_go(Pet *p, double x, double y, int feet, int mv)
{
    int w = p->who;
    if (!p->alive || p->dead || p->rb_on || p->pressed || p->dragging || (!on_ground(p) && !(p->st == ST_CARRY && g_aim[w].on == 2))) return 0;
    double floor_ = p->work_b - frame_low(p, F_STAND), L = p->work_l + 60 * p->s, R = p->work_r - 60 * p->s, s = p->s;
    int low = p->py > floor_ - 30 * s && p->st != ST_CARRY;                          /* on the floor (and not on a window or a friend) */
    end_inter(p);
    if (fabs(x - p->px) > 4) p->facing = x < p->px ? -1 : 1;
    double tx = x, ty = y, x0 = p->px, y0 = p->py;
    memset(&g_aim[w], 0, sizeof g_aim[w]);
    if (!feet) aim_reach(p, x, y, &tx, &ty); else if (ty > floor_) ty = floor_;
    int stood = !feet && g_aim[w].stood;
    g_aim[w].on = 1; g_aim[w].feet = feet; g_aim[w].x = x; g_aim[w].y = y; g_aim[w].fx = tx; g_aim[w].fy = ty; g_aim[w].sx = x0; g_aim[w].sy = y0; g_aim[w].ax = x; g_aim[w].ay = y;
    double dx = fabs(tx - x0), up = y0 - ty, fly = 0.45 + dx / 1800.0 + (up > 500 ? 0.12 : 0), rs = 620 * s;       /* rs: px a second at a run */
    double H = stand_height(p), side = tx > (L + R) / 2 ? R : L, other = side == R ? L : R, sg = tx < x0 ? -1 : 1;
    if (!low && (mv == MV_RUNUP || mv == MV_HOPS || mv == MV_MISS || mv == MV_CLIMB || mv == MV_POGO || mv == MV_MOONWALK || mv == MV_CREEP || mv == MV_JUMPUP || mv == MV_ROPEUP || mv == MV_SWING || mv == MV_LEDGE || mv == MV_DOUBLE)) mv = MV_FLIP;
    if ((mv == MV_ROPEUP || mv == MV_SWING) && up < 120 * s) mv = MV_RUNUP;
    double lx = 0, ly = 0; if (mv == MV_LEDGE && !aim_ledge(p, tx, ty, &lx, &ly)) mv = MV_JUMPUP;
    if (stood && low && mv != MV_DOUBLE && (mv == MV_LEAP || (mv != MV_MOONWALK && mv != MV_CREEP && rnd(0, 99) < 55))) mv = MV_COUNT;          /* it is right there: he just walks up to it */
    if (w == WHO_KAI && !feet && mv != MV_LEAP && mv != MV_ZOOM && mv != MV_DOUBLE && rnd(0, 99) < 45) mv = MV_FLY;
#define SEG(k, x, y, d, spin, t) aim_seg(w, k, x, y, d, spin, t)
    switch (mv) {
    case MV_RUNUP: {                                                /* takes a run from the far side of it */
        double a = clampd(tx - sg * 330 * s, L, R);
        SEG(SG_RUN, a, floor_, fabs(a - x0) / rs, 0, L"run up...");
        double b = clampd(tx - sg * 110 * s, L, R);
        SEG(SG_RUN, b, floor_, fabs(b - a) / rs, 0, NULL);
        SEG(SG_ARC, tx, ty, 0.5, 0, L"HYAH!"); break; }
    case MV_HOPS: {                                                 /* hop, hop, HOP */
        for (int i = 1; i <= 3; i++) SEG(SG_ARC, x0 + (tx - x0) * i / 4, floor_, 0.26 + 0.05 * i, 0, i == 1 ? L"hop," : i == 2 ? L"hop," : L"and...");
        SEG(SG_ARC, tx, ty, 0.5, 0, L"HOP!"); break; }
    case MV_WALLKICK: {                                             /* off the side of the screen */
        double hy = floor_ - clampd(up * 0.7, 120 * s, 700);
        SEG(SG_ARC, side, hy, 0.4 + fabs(side - x0) / 2000, 0, NULL);
        SEG(SG_WAIT, side, hy, 0.12, 0, L"wall kick!");
        SEG(SG_ARC, tx, ty, 0.45 + fabs(side - tx) / 2200, 1, NULL); break; }
    case MV_FLIP: SEG(SG_WAIT, x0, y0, 0.18, 0, NULL); SEG(SG_ARC, tx, ty, fly + 0.15, up > 500 ? 3 : 2, L"flip!"); break;
    case MV_SKYDIVE: {                                              /* off the top of the screen, and down on it from above */
        double top = p->mon_t - 60 * s;
        SEG(SG_WAIT, x0, y0, 0.2, 0, L"going up!");
        SEG(SG_LINE, x0 + (tx - x0) * 0.3, top, 0.4, 0, NULL);
        SEG(SG_WAIT, tx, top, 0.45, 0, NULL);
        SEG(SG_LINE, tx, ty, 0.3 + (ty - top) / 3500, 0, L"BOMBS AWAY!"); break; }
    case MV_ZOOM: SEG(SG_WAIT, x0, y0, 0.45, 0.04, L"charging..."); SEG(SG_LINE, tx, ty, 0.16 + hypot(dx, up) / 7000, 0, L"ZOOM!"); break;
    case MV_BALLOON: SEG(SG_DRIFT, tx, ty, 1.2 + hypot(dx, up) / 900, 0, L"floating~"); break;
    case MV_GRAPPLE: SEG(SG_ROPE, x0, y0, 0.35, 0, L"grapple!"); SEG(SG_LINE, tx, ty, 0.25 + hypot(dx, up) / 2600, 0, NULL); break;
    case MV_CANNONBALL: {
        double hy = ty - 260 * s; if (hy < p->mon_t + H) hy = p->mon_t + H;
        SEG(SG_ARC, tx, hy, fly + 0.1, 2, L"CANNONBALL!"); SEG(SG_LINE, tx, ty, 0.14, 0, NULL); break; }
    case MV_JUMPUP: {                                               /* gets under it, crouches, and up */
        SEG(SG_RUN, tx, floor_, fabs(tx - x0) / rs, 0, NULL); SEG(SG_WAIT, tx, floor_, 0.16, 0, NULL);
        SEG(SG_ARC, tx, ty, 0.36 + up / 3000, 0, L"hup!"); break; }
    case MV_ROPEUP: {                                               /* a rope up to it, and hand over hand */
        SEG(SG_RUN, tx, floor_, fabs(tx - x0) / rs, 0, NULL); SEG(SG_ROPE, tx, floor_, 0.32, 0, L"got a rope");
        SEG(SG_CLIMB, tx, ty, 0.3 + up / (760 * s), 0, NULL); break; }
    case MV_SWING: {                                                /* swings over on a rope from the top of the screen */
        double a = clampd(tx - sg * clampd(up * 1.1, 160 * s, 420 * s), L, R);
        g_aim[w].ax = (a + tx) / 2; g_aim[w].ay = fmin(p->mon_t, ty - 160 * s);
        SEG(SG_RUN, a, floor_, fabs(a - x0) / rs, 0, NULL); SEG(SG_ROPE, a, floor_, 0.3, 0, NULL);
        SEG(SG_SWING, tx, ty, 0.55 + up / 2600, 0, L"wooooah"); break; }
    case MV_LEDGE: {                                                /* the top of a window is a step on the way */
        SEG(SG_ARC, lx, ly, 0.4 + fabs(lx - x0) / 2200, 0, NULL); SEG(SG_WAIT, lx, ly, 0.16, 0, NULL);
        SEG(SG_ARC, tx, ty, 0.4 + fabs(tx - lx) / 2200, 0, L"hup!"); break; }
    case MV_DOUBLE: {                                               /* together with a friend: aim_double */
        double hb = stand_height(&g_pets[g_dj.b]) * 0.86, a = clampd(tx - sg * 250 * s, L, R), back = clampd(a - sg * 46 * s, L, R), high = clampd(up * 0.45, 110 * s, 300 * s);
        if (up > 200 * s && high + hb > up) high = fmax(40 * s, up - hb);
        g_dj.a = a; g_dj.x = clampd(a + sg * 120 * s, L, R); g_dj.y = floor_ - high; g_dj.run = clampd(fmax(fabs(back - x0), fabs(a - g_pets[g_dj.b].px)) / (rs * 1.25), 0.1, 0.7); g_dj.sg = sg; g_dj.made = 1;
        SEG(SG_RUN, back, floor_, g_dj.run, 0, NULL); SEG(SG_WAIT, back, floor_, 0.16, 0, L"ready? JUMP!");
        SEG(SG_ARC, g_dj.x, g_dj.y - hb, 0.42, 0, NULL); SEG(SG_WAIT, g_dj.x, g_dj.y - hb, 0.07, 0, NULL);
        SEG(SG_ARC, tx, ty, 0.42 + fabs(up) / 4000, 1, L"double jump!"); break; }
    case MV_MISS: {                                                 /* misses it, lands on the floor, tries again */
        double mx = clampd(tx + sg * 110 * s, L, R);
        SEG(SG_ARC, mx, ty + 40 * s, fly, 0, NULL);
        SEG(SG_ARC, mx, floor_, 0.4 + up / 3500, 1, L"missed!!");
        SEG(SG_WAIT, mx, floor_, 0.3, 0, L"again."); SEG(SG_ARC, tx, ty, 0.5, 0, NULL); break; }
    case MV_CLIMB: {                                                /* up the side of the screen, and off it */
        double hy = ty - 60 * s; if (hy < p->mon_t + H) hy = p->mon_t + H;
        SEG(SG_RUN, side, floor_, fabs(side - x0) / rs, 0, NULL);
        SEG(SG_CLIMB, side, hy, 0.3 + fabs(floor_ - hy) / (720 * s), 0, L"climbing...");
        SEG(SG_ARC, tx, ty, 0.35 + fabs(side - tx) / 2000, 0, L"wheee!"); break; }
    case MV_LOOP: {                                                 /* a loop in the air on the way */
        double mx = (x0 + tx) / 2, my = (y0 + ty) / 2;
        SEG(SG_ARC, mx, my, 0.38, 0, L"loop the loop!"); SEG(SG_CIRCLE, mx, my, 0.6, sg * 80 * s, NULL); SEG(SG_ARC, tx, ty, 0.4, 0, NULL); break; }
    case MV_POGO: {                                                 /* bounces under it, higher and higher */
        SEG(SG_RUN, tx, floor_, fabs(tx - x0) / rs, 0, NULL);
        SEG(SG_ARC, tx, floor_, 0.35, 0, L"boing"); SEG(SG_ARC, tx, floor_, 0.5, 0, L"boing"); SEG(SG_ARC, tx, floor_, 0.62, 0, L"BOING");
        SEG(SG_ARC, tx, ty, 0.45, 0, NULL); break; }
    case MV_MOONWALK: {
        double a = clampd(tx - sg * 60 * s, L, R);
        SEG(SG_RUN, a, floor_, fabs(a - x0) / (rs * 0.7), 0, L"check this out"); g_aim[w].s[0].back = 1;
        SEG(SG_ARC, tx, ty, 0.5, 1, L"hee hee!"); break; }
    case MV_CREEP: {                                                /* sneaks up on it */
        double a = x0;
        for (int i = 0; i < 3; i++) { double b = x0 + (tx - x0) * (i + 1) / 3; SEG(SG_RUN, b, floor_, fabs(b - a) / rs, 0, i == 2 ? L"shhh..." : NULL); SEG(SG_WAIT, b, floor_, 0.22, 0, NULL); a = b; }
        SEG(SG_ARC, tx, ty, 0.45, 0, L"GOTCHA!"); break; }
    case MV_FLY: g_aim[w].wings = 1; SEG(SG_WAIT, x0, y0, 0.25, 0, L"wings!"); SEG(SG_DRIFT, tx, ty, 0.9 + hypot(dx, up) / 1100, 0, NULL); break;
    case MV_COUNT: if (fabs(tx - x0) > 4) SEG(SG_RUN, tx, floor_, fabs(tx - x0) / (rs * 0.6), 0, NULL); break;
    default: SEG(SG_WAIT, x0, y0, 0.2, 0, NULL); SEG(SG_ARC, tx, ty, fly, 0, NULL); break;
    }
    if (!feet) SEG(SG_PRESS, tx, ty, PRESS_D, 0, NULL);
#undef SEG
    p->cg = 2; p->cg_mode = 0; p->cg_ph = 4; p->cg_t = 0; p->plat = 0; p->hop = 0;
    p->walk_follow = 0; p->walk_to = -1; p->pending = 0; p->run_t = 0; p->angvel = 0;
    set_state(p, ST_CARRY, 0);
    p->frame = F_LAND;
    if (g_aim[w].wings && !p->uq) aim_wings_out(p);
    return 1;
}
/* two jump the same way, and in the air u jumps once more, off b. Both have to stand on the same floor */
static int aim_double(Pet *u, Pet *b, double x, double y, int feet, int play)
{
    if (u == b || !b->alive || b->dead || b->rb_on || b->pressed || b->dragging || !on_ground(b) || b->plat || u->plat || b->work_b != u->work_b || b->work_l != u->work_l) return 0;
    g_dj.b = b->who; g_dj.made = 0;
    if (!aim_go(u, x, y, feet, MV_DOUBLE)) return 0;
    g_aim[u->who].play = play;
    double floor_ = b->work_b - frame_low(b, F_STAND), gy = g_dj.y + frame_low(u, F_STAND) - frame_low(b, F_STAND), L = b->work_l + 40 * b->s, R = b->work_r - 40 * b->s; int w = b->who;
    if (!g_dj.made || !aim_go(b, g_dj.x, floor_, 1, MV_LEAP)) return 1;
    g_aim[w].n = 0; g_aim[w].play = 1;
    aim_seg(w, SG_RUN, g_dj.a, floor_, g_dj.run, 0, NULL); aim_seg(w, SG_WAIT, g_dj.a, floor_, 0.16, 0, NULL);
    aim_seg(w, SG_ARC, g_dj.x, gy, 0.42, 0, NULL); aim_seg(w, SG_WAIT, g_dj.x, gy, 0.07, 0, NULL);
    aim_seg(w, SG_ARC, clampd(g_dj.x + g_dj.sg * 30 * b->s, L, R), floor_, 0.42, 0, L"oof!");
    return 1;
}
/* and just for fun: onto a window if there is one up there, or further than anybody jumps alone */
static int aim_double_fun(Pet *u, Pet *b)
{
    double mid = (u->work_l + u->work_r) / 2.0, sg = u->px < mid ? 1 : -1, L = u->work_l + 60 * u->s, R = u->work_r - 60 * u->s, floor_ = u->work_b - frame_low(u, F_STAND);
    double x = clampd(u->px + sg * 480 * u->s, L, R), y = floor_;
    for (int i = 0, c = 0; i < g_nplats; i++) {
        Plat *q = &g_plats[i]; double fy = q->y - frame_low(u, F_STAND);
        if (q->bot || q->x1 - q->x0 < 90 * u->s || fy > floor_ - 200 * u->s || fy < floor_ - 700 * u->s || q->y - stand_height(u) < u->mon_t || q->x1 < u->px - 500 * u->s || q->x0 > u->px + 500 * u->s) continue;
        if (rnd(0, c++) == 0) { x = clampd(clampd(u->px + sg * 200 * u->s, q->x0 + 40 * u->s, q->x1 - 40 * u->s), L, R); y = fy; }
    }
    return aim_double(u, b, x, y, 1, 1);
}
static int aim_wings(Pet *p) { return p->st == ST_CARRY && g_aim[p->who].on == 1 && g_aim[p->who].wings; }
static void aim_drop(Pet *p, double vx, double vy)
{
    g_aim[p->who].on = 0; g_aim[p->who].rope = 0;
    p->cg = 0; p->plat = 0; p->hop = 0; p->angle = 0; p->vx = vx; p->vy = vy; p->frame = F_FALL0;
    p->flight = FLIGHT_ANY; p->tgt_kind = TGT_NONE; p->tgt_win = 0; p->hop_soft = 2;       /* (lands on his feet) */
    set_state(p, ST_FALL, 0);
}
static void aim_frame(Pet *p)
{
    int w = p->who;
    if (!g_aim[w].on) { aim_drop(p, rnd(-60, 60), 0); return; }                  /* let go (or called off on the way) */
    if (g_aim[w].on == 2) { p->frame = g_aim[w].pose ? g_aim[w].pose : F_STAND; return; }                        /* part of a stack, or drawing */
    Seg *q = &g_aim[w].s[g_aim[w].i];
    double x0 = g_aim[w].sx, y0 = g_aim[w].sy, g = GRAV * TPS * TPS, X = x0, Y = y0, H = stand_height(p);
    if (p->cg_t == 0) { if (q->say) say(p, q->say, 40); if (q->k != SG_WAIT && q->k != SG_ROPE && fabs(q->x - x0) > 4) p->facing = (q->x < x0) == !q->back ? -1 : 1; }
    p->cg_t += FRAME_DT;
    double t = p->cg_t < q->d ? p->cg_t : q->d, u = t / q->d;
    p->frame = XF_LEAP; p->angle = 0;
    switch (q->k) {
    case SG_ARC: { double vy = (q->y - y0) / q->d - 0.5 * g * q->d; X = x0 + (q->x - x0) * u; Y = y0 + vy * t + 0.5 * g * t * t; break; }
    case SG_LINE: { double e = u * u * (2 - u); X = x0 + (q->x - x0) * e; Y = y0 + (q->y - y0) * e; p->angle = -clampd(atan2(q->x - x0, y0 - q->y), -1, 1) * 0.8 * sin(u * M_PI); break; }      /* leans the way he goes */
    case SG_RUN: X = x0 + (q->x - x0) * u; Y = q->y; p->frame = XF_RUN0 + ((int)(p->cg_t * TPS) / 2) % 6; Y += frame_low(p, F_STAND) - frame_low(p, p->frame); break;
    case SG_DRIFT: { double e = u * u * (3 - 2 * u), a = sin(u * 3 * M_PI); X = x0 + (q->x - x0) * e + a * 34 * p->s * (1 - u); Y = y0 + (q->y - y0) * e; p->angle = a * 0.16 * (1 - u); break; }
    case SG_WAIT: X = q->x; Y = q->y; p->frame = F_LAND; if (q->spin) X += rnd(-3, 3); break;
    case SG_CIRCLE: { double a = u * 2 * M_PI; X = x0 + q->spin * sin(a); Y = y0 - fabs(q->spin) * (1 - cos(a)); p->angle = -a * (q->spin < 0 ? -1 : 1); break; }
    case SG_CLIMB: { double st = floor(u * 9) / 9, in = (u * 9 - floor(u * 9)) * 2; if (in > 1) in = 1;           /* hand over hand */
        X = q->x; Y = y0 + (q->y - y0) * (st + in / 9); p->angle = (((int)(u * 9)) & 1 ? 0.12 : -0.12) * (u < 1); break; }
    case SG_ROPE: p->frame = F_WAVE0; break;
    case SG_SWING: {                                     /* a pendulum: slow, fast, slow */
        double ax = g_aim[w].ax, ay = g_aim[w].ay, a0 = atan2(x0 - ax, y0 - ay), a1 = atan2(q->x - ax, q->y - ay), e = (1 - cos(u * M_PI)) / 2;
        double a = a0 + (a1 - a0) * e, r0 = hypot(x0 - ax, y0 - ay), r1 = hypot(q->x - ax, q->y - ay), rr = r0 + (r1 - r0) * e;
        X = ax + rr * sin(a); Y = ay + rr * cos(a); p->angle = a * 0.8 * sin(u * M_PI); break; }
    case SG_PRESS: {                                     /* arm back, and a poke that lands exactly on it */
        double in = clampd((u - 0.24) / (PRESS_HIT - 0.24), 0, 1); p->facing = g_aim[w].dir;
        X = q->x - p->facing * 7 * p->s * (1 - in * in); Y = q->y; p->frame = XF_REACH(g_aim[w].rk, u >= 0.27);
        if (u >= PRESS_HIT) g_aim[w].hit = 1;
        break; }
    }
    if (q->k == SG_ARC && q->spin) p->angle = -u * 2 * M_PI * q->spin * p->facing;
    if (p->angle != 0) { X += H / 2 * sin(p->angle); Y += H / 2 * (cos(p->angle) - 1); }              /* turns about his middle, not his feet */
    p->px = X; p->py = Y;
    g_aim[w].rope = q->k == SG_ROPE || (g_aim[w].i > 0 && q[-1].k == SG_ROPE);
    if (g_aim[w].rope) {
        double hx = p->px, hy = p->py - H * 0.8, out = q->k == SG_ROPE ? u : 1;                       /* thrown out to the button, then he is pulled along it */
        double ex = hx + (g_aim[w].ax - hx) * out, ey = hy + (g_aim[w].ay - hy) * out;
        for (int i = 0; i < ROPE_N; i++) { double v = i / (double)(ROPE_N - 1); p->rope_x[i] = ex + (hx - ex) * v; p->rope_y[i] = ey + (hy - ey) * v + sin(v * 9 + p->cg_t * 30) * 10 * (1 - out); }
    }
    if (p->cg_t < q->d) return;
    p->angle = 0; p->px = q->x; p->py = q->y;
    if (++g_aim[w].i < g_aim[w].n) { g_aim[w].sx = q->x; g_aim[w].sy = q->y; p->cg_t = 0; return; }
    g_aim[w].rope = 0;
    if (g_aim[w].play) { aim_drop(p, 0, 0); return; }
    if (g_aim[w].feet) { g_aim[w].on = 2; p->frame = F_STAND; return; }
    if (g_aim[w].stood) { g_aim[w].on = 0; p->cg = 0; p->plat = 0; p->hop = 0; p->py = p->work_b - frame_low(p, F_STAND); set_state(p, ST_STAND, 50); p->frame = F_STAND; }
    else aim_drop(p, 0, -90);
}
