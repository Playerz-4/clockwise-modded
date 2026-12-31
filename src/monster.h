/* Two that have a second look. Verity turns into the tall yellow monster, picks somebody up, throws them, and is a ball again;
 * 99aka69 turns red, and later blue again. A second look is simply another set of pictures (SET_...). Included by uniques.h. */
static void set_look(Pet *p, int set)
{
    if (p->set == set || p->rb_on) return;
    p->set = set; rescale(p); p->gen++;
    if (on_ground(p)) p->py = ground_y(p) - frame_low(p, F_STAND);
}
static int mon_can_have(Pet *p, Pet *o) { return o != p && o->alive && sc_free(o) && !on_task(o) && o->plat == p->plat && o->plat_bot == p->plat_bot && o->st != ST_BYE; }
/* The rampage: with the cheese pull switched on he sometimes does not stop at one. He goes after everybody, over windows too, and has them in two in
 * under a second, ten at most. off: who is left out of it, because nobody asked for them or because they can't be got at */
enum { RAMP_MAX = 10, RAMP_RATE = 4, RAMP_LEAP = 9 };
static struct { int on, got, idle, plat_bot; double x0, y0, x1, y1; Window plat; char off[WHO_COUNT]; } g_ramp = { -1, 0, 0, 0, 0, 0, 0, 0, 0, { 0 } };
static int ramp_wants(Pet *p, Pet *o) { return o != p && !g_ramp.off[o->who] && o->alive && !o->dead && !on_task(o) && o->st != ST_BYE && !o->pressed && !o->dragging && !o->rope; }
static int ramp_target(Pet *p)
{
    int best = -1; double bd = 0;
    for (int i = 0; i < WHO_COUNT; i++) {
        Pet *o = &g_pets[i]; if (!ramp_wants(p, o) || !sc_free(o)) continue;
        double d = fabs(o->px - p->px) + (o->plat != p->plat || o->plat_bot != p->plat_bot ? 500 * p->s : 0); if (best < 0 || d < bd) { best = i; bd = d; }
    }
    return best;
}
static void zap_tick(void), rko_tick(void);
static int sp_pick(Pet *p), sp_more(Pet *p);          /* special.h: whom he was told to get, whoever of them can be had now; and on to the next one */
static struct { double c, side, x0, y0, x1, y1; int slip, book; unsigned bored; } g_duel;      /* Seth against him, below */
static int mon_target(Pet *p)
{
    int best = -1; if (g_ramp.on == p->who) return ramp_target(p);
    if (g_sp_at >= 0) return sp_pick(p);
    for (int i = 0; i < WHO_COUNT; i++) if (mon_can_have(p, &g_pets[i]) && !(i == WHO_SETH && g_tick < g_duel.bored) && fabs(g_pets[i].px - p->px) < 1100 * p->s && (best < 0 || fabs(g_pets[i].px - p->px) < fabs(g_pets[best].px - p->px))) best = i;
    return best;
}
/* who it holds lies across its two hands, a turned: 0 still upright, 1 flat */
static void mon_hold(Pet *p, Pet *o, double u, double shake)
{
    double lo = p->work_l + 190 * p->s, hi = p->work_r - 190 * p->s, wl, wr; int e0, e1;      /* there has to be room for the two pieces: away from the end of the screen */
    walk_bounds(p, &wl, &wr, &e0, &e1); if (hi > lo) { double to = clampd(clampd(p->px, lo, hi), wl, wr); p->px += clampd(to - p->px, -9 * p->s, 9 * p->s); }
    double ox, oy, h = stand_height(o) * 0.5, a = (o->facing > 0 ? 1 : -1) * u * M_PI / 2, x, y;
    hand_off(p, p->frame, 0, &ox, &oy); x = p->px + shake; y = p->py + oy;
    o->angle = a; o->frame = XF_ANIM(AN_SHIVER, (g_tick / 3) % 2);
    double tx = x + h * sin(a), ty = y + h * cos(a) - (1 - u) * h * 0.2, top = p->work_t + 40 * p->s; if (ty < top) ty = top;
    o->px = o->from_x + (tx - o->from_x) * u; o->py = o->from_y + (ty - o->from_y) * u;
}
/* "Verity cheese pull" (off by default): it takes them by both ends and pulls until they are in two. Who has legs of his own comes apart at the
 * hips, everybody else is his picture cut across the middle. The two pieces are real bodies without a joint between them; getting up after
 * being revived puts them together again (getup_frame) */
static void go_down(Pet *p);
static void sp_up(Pet *o);
static void sp_free(Pet *p, Pet *o);
static int g_mon_got;                                   /* it caught somebody this time */
static struct { int o; double x[RB_MAXB], y[RB_MAXB], phi[RB_MAXB]; int t, rate; } g_cheesed = { -1, { 0 }, { 0 }, { 0 }, 0, 1 };
/* what holds the two halves together gives way one after another: when, in seconds of pulling. The last two are the big ones: one hip, and the bone */
enum { CUT_STRINGS = 7, CUT_HIP = 7, CUT_BONE = 8, CUT_SNAPS = 9 };
static const double CUT_AT[CUT_SNAPS] = { 1.75, 1.2, 2.1, 1.45, 2.25, 1.6, 1.95, 2.05, 2.4 };
/* he gets away before it is done: he snaps back and is whole again */
static void cut_undo(Pet *p) { if (p->cut != 1) return; if (g_cheesed.o == p->who) g_cheesed.o = -1; p->rb_on = p->limbs = p->cut = 0; p->nrb = p->nrj = 0; }
static int cut_low(const Pet *p, int body) { return p->halved ? body == 1 : body == p->bidx[L_LEG_FAR] || body == p->bidx[L_LEG_NEAR]; }       /* the piece with the feet */
/* who screams in the other voice */
static int is_her(const Pet *p) { static const int W[] = { WHO_CCW, WHO_MINA, WHO_GABRIELLE, WHO_CICI, WHO_ELIA, WHO_ELENA, WHO_SARAH, WHO_JUMPLINE, WHO_RUDOLPH }; for (int i = 0; i < (int)(sizeof W / sizeof W[0]); i++) if (p->who == W[i]) return 1; return 0; }
static void rip_sound(const Pet *p, int fast) { if (g_gun_sound) plat_evil_sound(4 + 2 * fast + is_her(p)); }
static int cut_begin(Pet *p, double a)
{
    int fi = p->facing > 0, n = 0; double x0 = 0; p->limbs = 0; half_free(p); rb_begin_body(p, F_STAND, p->px, p->py, a, 0, 0, 0); limbs_begin(p);
    if (p->limbs && p->bidx[L_TORSO] >= 0 && p->bidx[L_LEG_FAR] >= 0 && p->bidx[L_LEG_NEAR] >= 0) {
        int f = p->rb_fi; p->cut_x = (p->jnt[f][LJ_HIP_FAR][0] + p->jnt[f][LJ_HIP_NEAR][0]) / 2; p->cut_y = (p->jnt[f][LJ_HIP_FAR][1] + p->jnt[f][LJ_HIP_NEAR][1]) / 2; fi = f;
    } else {
        if (p->limbs) rb_begin_body(p, F_STAND, p->px, p->py, a, 0, 0, 0);
        need_frame(p, fi, F_STAND); const uint32_t *src = p->frm[fi][F_STAND]; int top = p->fh, bot = 0; size_t N = (size_t)p->fw * p->fh; if (!src) return 0;
        for (int y = 0; y < p->fh; y++) for (int x = 0; x < p->fw; x++) if ((src[(size_t)y * p->fw + x] >> 24) > 110) { if (y < top) top = y; if (y > bot) bot = y; }
        if (bot - top < 8) return 0;
        p->cut_y = (top + bot) / 2.0; for (int i = 0; i < 2; i++) if (!(p->half[i] = (uint32_t *)calloc(N, 4))) { half_free(p); return 0; }
        double z = 5 * p->s; for (int y = 0; y < p->fh; y++) for (int x = 0; x < p->fw; x++) { double e = fmod(x, 2 * z) / z; p->half[y > p->cut_y + (e < 1 ? e : 2 - e) * z * 0.7][(size_t)y * p->fw + x] = src[(size_t)y * p->fw + x]; }      /* (a torn edge) */
        for (int i = 0; i < 2; i++) if (!rb_shape_from_alpha(&p->hpart[i], p->half[i], p->fw, p->fh, 110, NULL)) { half_free(p); return 0; }
        double all = p->hpart[0].area + p->hpart[1].area, phi = p->rb[0].phi; for (int l = 0; l < L_COUNT; l++) p->bidx[l] = -1;
        for (int i = 0; i < 2; i++) {
            rb_set_mass(&p->hpart[i], p->hpart[i].area / all); RBody *b = &p->rb[i]; rb_borrow_shape(b, &p->hpart[i]); double rx, ry; rot2(phi, b->com_sx - as_x(p), b->com_sy - as_y(p), &rx, &ry);
            b->x = p->px + rx; b->y = p->py + ry; b->phi = phi; b->vx = b->vy = b->w = 0; rb_update_world(b); rb_sync_prev(b); p->bidx[i ? L_LEG_NEAR : L_TORSO] = i;
        }
        p->nrb = 2; p->nrj = 0; p->limbs = 1; p->halved = 1; p->lpose = 2; p->rb_fi = fi + 4; p->rg_t = 0; p->rd_valid = 0; p->rd_cw = p->rd_ch = 0;
    }
    /* how thick he is there, and what colour */
    const uint32_t *t = p->halved ? p->frm[fi][F_STAND] : p->lay[fi][L_TORSO]; double c[3] = { 0, 0, 0 }; int k = 0, y0 = (int)p->cut_y - (p->halved ? 0 : (int)(3 * p->s));
    for (int y = y0 - (int)(4 * p->s); y <= y0; y++) for (int x = 0; x < p->fw && y >= 0 && y < p->fh; x++) {
        uint32_t q = t[(size_t)y * p->fw + x]; if (q >> 24 < 200) continue;
        n++; if ((q >> 16 & 255) + (q >> 8 & 255) + (q & 255) > 130) { c[0] += q >> 16 & 255; c[1] += q >> 8 & 255; c[2] += q & 255; k++; } x0 += x;
    }
    if (p->halved) p->cut_x = n ? x0 / n : p->fw * 0.5;
    p->cut_r = clampd(n / (4 * p->s + 1) / 2, 4 * p->s, (p->halved ? 26 : 12) * p->s); p->cut_col = k ? 0xff000000u | (uint32_t)(c[0] / k) << 16 | (uint32_t)(c[1] / k) << 8 | (uint32_t)(c[2] / k) : 0xff303038u;
    for (int i = 0; i < p->nrb; i++) { g_cheesed.x[i] = p->rb[i].x; g_cheesed.y[i] = p->rb[i].y; g_cheesed.phi[i] = p->rb[i].phi; }
    g_cheesed.o = p->who; g_cheesed.t = 0; g_cheesed.rate = 1; p->cut = 1; return 1;
}
/* the two pieces this far apart (d on each side), feet towards dir */
static void cut_ends(Pet *p, double top[2], double low[2][2]);
static void cut_pull(Pet *p, int dir, double d, int t)
{
    int hit = -1; g_cheesed.t = t; for (int j = 0; j < CUT_SNAPS; j++) { int a = t - (int)(CUT_AT[j] * TPS); if (a >= 0 && a < g_cheesed.rate) hit = j; if (a >= 0 && a < 5) d += (5 - a) * 0.7 * p->s; }      /* a jerk every time */
    for (int i = 0; i < p->nrb && i < RB_MAXB; i++) {
        RBody *b = &p->rb[i]; int low = cut_low(p, i), arm = !p->halved && (i == p->bidx[L_ARM_FAR] || i == p->bidx[L_ARM_NEAR]);
        b->x = g_cheesed.x[i] + (low ? dir : -dir) * d + sin(t * 1.9 + i) * 0.9 * p->s; b->y = g_cheesed.y[i] + sin(t * 2.3 + i * 2) * 0.7 * p->s; b->phi = g_cheesed.phi[i] + (arm || low ? 0.16 * sin(t * 0.9 + i * 2.1) : 0); b->vx = b->vy = b->w = 0; rb_update_world(b); rb_sync_prev(b);
    }
    double top[2], low[2][2], q = t / TPS; float ox = 0, oy = 0; Blood *bl = q > 0.9 ? pet_blood(p, &ox, &oy) : NULL; if (!bl) return;
    cut_ends(p, top, low); bl->s = (float)p->s; bl->g = 0.62f * (float)p->s; double u = rnd(12, 88) / 100.0, y = 4 * p->s;
    if (t % 2 == 0) bl_drip(bl, (float)(top[0] + (low[0][0] - top[0]) * u) - ox, (float)(top[1] + (low[0][1] - top[1]) * u + y) - oy);
    if (t % 9 == 0) for (int i = 0; i < 2; i++) bl_spray(bl, (float)(i ? low[0][0] : top[0]) - ox, (float)(i ? low[0][1] : top[1]) - oy, (float)(i ? -dir : dir) * 0.7f, -0.5f, 3 + (int)(q * 2), 0.7f);
    if (hit >= 0) for (int i = -1; i <= 1; i += 2) bl_spray(bl, (float)(top[0] + low[0][0]) / 2 - ox, (float)(top[1] + low[0][1]) / 2 - oy, (float)i, -0.8f, hit >= CUT_STRINGS ? 20 : 9, hit >= CUT_STRINGS ? 1.3f : 1.0f);
}
static void cut_ends(Pet *p, double top[2], double low[2][2])          /* where the torn places are now, in the world */
{
    double w[2][2]; int L[2] = { L_LEG_FAR, L_LEG_NEAR };
    body_point(p, L_TORSO, p->cut_x, p->cut_y, &top[0], &top[1]);
    for (int i = 0; i < 2; i++) { const double *j = p->jnt[p->rb_fi][i ? LJ_HIP_NEAR : LJ_HIP_FAR]; body_point(p, p->halved ? L_LEG_NEAR : L[i], p->halved ? p->cut_x : j[0], p->halved ? p->cut_y : j[1], &w[i][0], &w[i][1]); low[i][0] = w[i][0]; low[i][1] = w[i][1]; }
}
static void cut_rip(Pet *p, int dir)
{
    int n = 0; double top[2], low[2][2]; float ox = 0, oy = 0; cut_ends(p, top, low);
    for (int k = 0; k < p->nrj; k++) if (!cut_low(p, p->rj[k].a) && !cut_low(p, p->rj[k].b)) p->rj[n++] = p->rj[k];
    int lf = p->bidx[L_LEG_FAR], ln = p->bidx[L_LEG_NEAR];
    if (!p->halved && lf >= 0 && ln >= 0) {             /* the legs hang together at the hips: they are one half */
        RBJoint *j = &p->rj[n++]; const double (*J)[2] = (const double (*)[2])p->jnt[p->rb_fi]; memset(j, 0, sizeof *j); j->a = lf; j->b = ln;
        j->lax = J[LJ_HIP_FAR][0] - p->rb[lf].com_sx; j->lay = J[LJ_HIP_FAR][1] - p->rb[lf].com_sy; j->lbx = J[LJ_HIP_NEAR][0] - p->rb[ln].com_sx; j->lby = J[LJ_HIP_NEAR][1] - p->rb[ln].com_sy;
        j->limit = 1; j->lo = -0.9; j->hi = 0.9;
    }
    p->nrj = n; p->weld_on = 0; p->pup = PUP_NONE; p->web = 0; p->plat = 0; p->jumping = p->popping = 0; p->hop = 0; p->flight = FLIGHT_ANY; p->tgt_kind = TGT_NONE; p->tgt_win = 0;
    memset(p->dec_st, 0, sizeof p->dec_st); p->was_thrown = 0; p->rest_t = 0; p->cut = 2; p->eaten = 0; g_cheesed.o = -1; set_state(p, ST_RAGDOLL, 0);
    double u = rnd(200, 330) * p->s, v = rnd(180, 330) * p->s, w = rnd(20, 60) / 10.0;
    for (int i = 0; i < p->nrb; i++) { RBody *b = &p->rb[i]; int lo = cut_low(p, i); b->vx = (lo ? dir : -dir) * u; b->vy = -v * (lo ? 0.8 : 1); b->w = (lo ? -dir : dir) * w * (i && p->halved ? 1 : 0.6); }
    p->nwounds = 0; p->bleed_t = 4; p->bleed_left = 1300; p->fright = 1; p->gen++;
    float pts[11][2]; int rigid = world_pts(p, pts), fi = p->rb_fi & 1; float hr = FS(p)->head_r10 * 0.1f * (float)p->s;
    Blood *bl = pet_blood(p, &ox, &oy); if (bl) { bl->s = (float)p->s; bl->g = 0.62f * (float)p->s; }
    for (int i = 0; i < 3; i++) {
        const double *at = i ? low[i - 1] : top; if (!rigid) { Wound q; wound_make(&q, (const float(*)[2])pts, rigid, fi, (float)p->s, (float)at[0], (float)at[1], hr); q.size *= 1.3f; wound_add(p->wounds, &p->nwounds, &q); }
        if (bl) for (int k = 0; k < 2; k++) bl_spray(bl, (float)at[0] - ox, (float)at[1] - oy, (float)((i ? -dir : dir) * (k ? 1 : 0.3)), k ? -0.4f : -1.0f, 26, 1.5f);
    }
    if (rigid) for (int i = 0; i < 3; i++) { Wound q; wound_make(&q, (const float(*)[2])pts, rigid, fi, (float)p->s, (float)(top[0] + (i - 1) * p->cut_r * 0.6), (float)top[1], hr); wound_add(p->wounds, &p->nwounds, &q); }
    go_down(p);
}
static void cut_draw(Pet *p, uint32_t *buf, int W, int H, int ox, int oy)
{
    Pic c = { buf, W, H, 1, 0, 0, 1 }; double top[2], low[2][2], s = p->s, r = p->cut_r; cut_ends(p, top, low); top[0] -= ox; top[1] -= oy; for (int i = 0; i < 2; i++) { low[i][0] -= ox; low[i][1] -= oy; }
    if (p->cut == 2) {                                   /* what is left of it on both sides */
        for (int i = p->eaten ? 1 : 0; i < (p->halved ? 2 : 3); i++) {
            int lay = i ? p->halved || i == 2 ? L_LEG_NEAR : L_LEG_FAR : L_TORSO; const double *at = i ? low[i - 1] : top; RBody *b = &p->rb[p->bidx[lay] >= 0 ? p->bidx[lay] : 0]; double q = i && !p->halved ? r * 0.45 : r * 0.85, tx = cos(b->phi), ty = sin(b->phi);
            pic_blob(&c, at[0] - tx * q * 0.8, -(at[1] - ty * q * 0.8), at[0] + tx * q * 0.8, -(at[1] + ty * q * 0.8), 3.4 * s, 0xff6a0a12u); pic_blob(&c, at[0] - tx * q * 0.6, -(at[1] - ty * q * 0.6), at[0] + tx * q * 0.6, -(at[1] + ty * q * 0.6), 2 * s, 0xffc8202cu); pic_blob(&c, at[0], -at[1], at[0], -at[1], 1.4 * s, 0xfff2e6d8u);
        }
        return;
    }
    double gap = hypot(low[0][0] - top[0], low[0][1] - top[1]), k = clampd(gap / (75 * s), 0, 1); uint32_t col = p->cut_col, dark = 0xff000000u | (col >> 1 & 0x7f7f7fu); if (gap < 2 * s) return;
    for (int pass = 0; pass < 2; pass++) for (int j = 0; j < (p->halved ? 1 : 2); j++) {          /* thick at both ends and thinner and thinner in the middle */
        double r0 = p->halved ? r * 0.68 : r * 0.55, px = 0, py = 0;
        for (int i = 0; i <= 24; i++) {
            double u = i / 24.0, m = 4 * u * (1 - u), x = top[0] + (low[j][0] - top[0]) * u, y = top[1] + (low[j][1] - top[1]) * u + m * k * 5 * s, q = fmax(r0 * (1 - m * (0.25 + 0.72 * k)), 1.2 * s);
            if (i) pic_blob(&c, px, -py, x, -y, q + (pass ? 0 : 1.3 * s), pass ? col : dark); px = x; py = y;
        }
    }
    double now = g_cheesed.o == p->who ? g_cheesed.t / TPS : 0, gx = low[0][0] - top[0], gy = low[0][1] - top[1]; const uint32_t DR = 0xff5a0810u, RED = 0xffc0202eu, PINK = 0xffe8606cu;
    if (k > 0.12) {                                      /* the cloth has torn open: red inside, and the bone that is still holding */
        double a = now - CUT_AT[CUT_BONE], h = clampd((k - 0.12) * 0.8, 0, 0.42), back = a > 0 ? 0.36 * (1 - exp(-7 * a)) : 0, px = 0, py = 0;
        for (int side = 0; side < 2; side++) for (int pass = 0; pass < 3; pass++) for (int i = 0; i <= 10; i++) {
            double u = side ? 1 - (0.5 - h) - (h - 0) * i / 10.0 : 0.5 - h + h * i / 10.0, m = 4 * u * (1 - u), x = top[0] + gx * u, y = top[1] + gy * u + m * k * 5 * s, q = fmax((p->halved ? r * 0.5 : r * 0.42) * (1 - m * (0.2 + 0.7 * k)), 1.4 * s);
            if (i) pic_blob(&c, px, -py, x, -y, q + (pass == 0 ? 1 * s : pass == 2 ? -q * 0.45 : 0), pass == 0 ? DR : pass == 1 ? RED : PINK); px = x; py = y;
        }
        int n = 9; for (int i = 0; i < n && k > 0.2; i++) {
            double u = 0.5 + (i - (n - 1) / 2.0) / n * 1.7 * h; if (a > 0) u += (i * 2 < n ? -1 : 1) * back * (1 - fabs(u - 0.5)); if (a > 0 && i * 2 == n - 1) continue; if (u < 0.02 || u > 0.98) continue;
            double x = top[0] + gx * u, y = top[1] + gy * u + 4 * u * (1 - u) * k * 5 * s, w = 1.7 * s; pic_blob(&c, x, -y + w, x, -y - w, 2.5 * s, INK); pic_blob(&c, x, -y + w, x, -y - w, 1.6 * s, 0xfff6ecd8u);
        }
    }
    for (int j = 0; j < CUT_STRINGS + !p->halved && k > 0.1; j++) {      /* strings of it: tighter and tighter, then each one snaps in the middle and whips back */
        int hip = j == CUT_HIP; double a = now - CUT_AT[j], f = hip ? r * 0.5 : (j - 3) * r * 0.32, sag = (4 + 4 * (j * 7 % 4)) * s * (1.15 - 0.9 * k), w = hip ? 2.4 : 1.1 + 0.35 * (j % 3); uint32_t C1 = j & 1 ? RED : PINK;
        if (a < 0) {
            double px = 0, py = 0, shake = a > -0.25 ? sin(now * 70 + j) * 1.1 * s : 0;
            for (int pass = 0; pass < 2; pass++) for (int i = 0; i <= 16; i++) { double u = i / 16.0, m = 4 * u * (1 - u), x = top[0] + gx * u, y = top[1] + gy * u + f * (1 - 0.35 * m) + m * (sag + shake), q = w * (1 - 0.45 * m * k) * s; if (i) pic_blob(&c, px, -py, x, -y, q + (pass ? 0 : 0.9 * s), pass ? C1 : DR); px = x; py = y; }
            continue;
        }
        double e = exp(-6 * a), len = (0.09 + 0.4 * e) * fmin(hypot(gx, gy), 90 * s);
        for (int side = 0; side < 2; side++) for (int pass = 0; pass < 2; pass++) {
            double bx = side ? low[0][0] : top[0], by = (side ? low[0][1] : top[1]) + f, d = (side ? -1 : 1) * (gx < 0 ? -1 : 1), px = bx, py = by;
            for (int i = 1; i <= 10; i++) { double u = i / 10.0, x = bx + d * len * u * (1 - 0.35 * (1 - e) * u), y = by + u * u * (1 - e) * (7 + j % 3 * 3) * s + sin(u * 5 + a * 34 + j) * 9 * e * (1 - e) * 2 * u * s; pic_blob(&c, px, -py, x, -y, (w * (1 - 0.3 * u) + (pass ? 0 : 0.9)) * s, pass ? C1 : DR); px = x; py = y; }
            if (pass) pic_blob(&c, px, -py, px, -py, (w + 0.7) * s, RED);
        }
        if (a < 0.14) for (int i = 0; i < 6; i++) { double g = i * M_PI / 3 + j, x = top[0] + gx / 2, y = top[1] + gy / 2 + f * 0.6, r0 = (3 + 40 * a) * s, r1 = (hip ? 15 : 9) * s + r0 * 0.6; pic_blob(&c, x + cos(g) * r0, -(y + sin(g) * r0), x + cos(g) * r1, -(y + sin(g) * r1), 1 * s, 0xfffff4e0u); }
    }
}
/* how he turns: 0..1 trembling, arms come out of the ball, legs lift it up, then it is pulled long and is the monster. Seconds */
enum { MON_BALL = 0, MON_GROW = 1, MON_BACK = 6, MON_DUEL = 10, MON_BASH = 11, MON_STOMP = 12, MON_EAT = 13 };
static double mon_ease(double u) { u = clampd(u, 0, 1); return u * u * (3 - 2 * u); }
static double mon_legs(double q) { double u = clampd((q - 1.5) / 0.6, 0, 1); return u <= 0 ? 0 : 54 * (mon_ease(u) + 0.14 * sin(u * M_PI)); }        /* how high they lift it */
/* the picture that is there already, pulled wider or longer from the floor up, and torn sideways in stripes */
static void mon_warp(Pic *c, double kx, double ky, double floor_, double up, double tear, int seed)
{
    size_t n = (size_t)c->w * c->h; uint32_t *o = (uint32_t *)malloc(n * 4); if (!o) return; memcpy(o, c->px, n * 4); memset(c->px, 0, n * 4);
    double gy = c->oy - floor_ * c->s;
    for (int y = 0; y < c->h; y++) {
        double sy = gy + (y + 0.5 + up * c->s - gy) / ky; int iy = (int)floor(sy); if (iy < 0 || iy >= c->h) continue;
        double off = tear > 0 ? tear * c->s * sin(((int)(y / (3 * c->s)) * 37 + seed * 91) * 1.7) : 0;
        for (int x = 0; x < c->w; x++) { int ix = (int)floor(c->ox + (x + 0.5 - off - c->ox) / kx); if (ix >= 0 && ix < c->w) c->px[(size_t)y * c->w + x] = o[(size_t)iy * c->w + ix]; }
    }
    free(o);
}
static void mon_limb(Pic *c, const double (*q)[2], int n, double w)
{
    for (int k = 0; k + 1 < n; k++) pic_blob(c, q[k][0], q[k][1], q[k + 1][0], q[k + 1][1], w + 1.3, INK);
    for (int k = 0; k + 1 < n; k++) pic_blob(c, q[k][0], q[k][1], q[k + 1][0], q[k + 1][1], w, 0xffe8c22cu);
}
static void mon_claw(Pic *c, double x, double y, double a, double k)
{
    for (int pass = 0; pass < 2; pass++) for (int j = -1; j <= 1; j++) { double b = a + j * 0.38; pic_blob(c, x, y, x + cos(b) * 9 * k, y + sin(b) * 9 * k, pass ? 1.2 : 2.3, pass ? 0xffe8c22cu : INK); }
    pic_blob(c, x, y, x, y, 2.4, 0xffe8c22cu);
}
#define MON_FAST (2.5 / 0.9)                             /* the change was drawn for 2.5 seconds; it takes 0.9 */
static void monster_draw(Pet *p, Pic *c)
{
    int t = p->uq_t; double q = t / TPS;
    if (p->uq_ph == MON_BALL && p->who == WHO_VERITY) {
        q *= MON_FAST;
        double u = mon_legs(q), arm = mon_ease((q - 0.95) / 0.35) * (1 + 0.25 * sin(clampd((q - 0.95) / 0.35, 0, 1) * M_PI)), pull = mon_ease((q - 2.15) / 0.35);
        if (q > 0.45) mon_warp(c, 1 - 0.42 * pull + (q > 0.95 ? 0.05 * sin(q * 60) : 0), 1 + 0.4 * pull, 20, u, q > 0.95 ? 1.3 : 0.6, t);
        double cy = 50 + u + pull * 11;
        if (u > 0.5) for (int k = -1; k <= 1; k += 2) {                          /* they push the ball off the floor */
            double fl = 14, kx = k * (9 + 10 * sin(clampd(u / 54, 0, 1) * M_PI)); const double g[4][2] = { { k * 8, cy - 24 }, { kx + k * 3, fl + (cy - 24 - fl) * 0.52 }, { k * 9, fl + 3 }, { k * 9 + 11, fl + 2 } }; mon_limb(c, g, 4, 2.6);
        }
        if (arm > 0.01) for (int k = -1; k <= 1; k += 2) {
            double sw = sin(q * 21 + k) * 3 * (q > 1.3), ex = k * (24 + 26 * arm), ey = cy + 6 + 20 * arm + sw, hx = k * (24 + 38 * arm), hy = cy + 6 - (u * 0.7 + 6) * arm * 0.9 + sw * 2;
            if (q < 1.5) hy = cy + 6 + 42 * arm * sin(clampd((q - 0.95) / 0.4, 0, 1) * M_PI) - 4 * arm;
            const double g[3][2] = { { k * 24, cy }, { ex, ey }, { hx, hy } }; mon_limb(c, g, 3, 2.3); mon_claw(c, hx, hy, atan2(hy - ey, hx - ex), arm);
        }
        return;
    }
    if (p->uq_ph == MON_GROW && p->who == WHO_VERITY) { q *= 2.2; double u = clampd(q / 0.5, 0, 1); if (q < 0.8) mon_warp(c, 1.5 - 0.5 * mon_ease(u), 0.62 + 0.38 * mon_ease(u) + 0.12 * sin(u * M_PI), 0, 0, 2.2 * (1 - q / 0.8), t); return; }
    if (p->uq_ph == 5 && p->who == WHO_VERITY) { double u = mon_ease(q / 0.55); mon_warp(c, 1 + 0.5 * u, 1 - 0.55 * u, 0, 0, 2 * u, t); return; }
    if (p->uq_ph == MON_BACK && p->who == WHO_VERITY && q < 0.4) { mon_warp(c, 1 - 0.3 * cos(q * 16) * (1 - q / 0.4), 1 + 0.4 * cos(q * 16) * (1 - q / 0.4), 20, 0, 0, t); return; }
    if (p->uq_ph == MON_DUEL && g_duel.book) {           /* the book on its way, then falling off him */
        double a = (t - g_duel.book) / (0.24 * TPS), f = p->facing, x0 = (g_duel.x0 - p->px) / p->s * f, x1 = (g_duel.x1 - p->px) / p->s * f, x, y, w = 0;
        if (a < 1) { x = x0 + (x1 - x0) * a; y = 62 + 36 * a + 10 * a * (1 - a); w = a * 7; } else { double b = (t - g_duel.book) - 0.24 * TPS; x = x1 + b * 1.3; y = 98 + b * 1.5 - 0.42 * b * b; w = 7 - b * 0.35; if (y < 6) y = -99; }
        if (y > 0) { double ca = cos(w) * 9, sa = sin(w) * 9; pic_line(c, x - ca, y - sa, x + ca, y + sa, 5, 0xff7a2438u); pic_blob(c, x - ca * 0.9 - sa * 0.1, y - sa * 0.9 + ca * 0.1, x + ca, y + sa, 2.2, 0xfff2ead2u); }
    }
    if ((p->uq_ph == 2 || p->uq_ph == 7 || p->uq_ph == MON_DUEL) && p->uq_a > 10) for (int i = 0; i < 9; i++) {      /* so fast that only stripes are left behind him */
        unsigned h = (unsigned)(t * 7 + i * 131) * 2654435761u; double y = 6 + (int)((h >> 8) % 130), x = -22 - (int)((h >> 16) % 30), L = 34 + (int)((h >> 4) % 50); pic_blob(c, x, y, x - L, y, 1.5, i & 1 ? 0xffe8c22cu : 0xfff2e4a8u);
    }
}
/* everybody who stands where it stands runs, screaming. Whoever comes to the end of the screen cowers there; from a window they jump, but not the
 * one it was told to get. Pets that do something for the user, or are in the middle of a thing with others, stay with it */
static void mon_scare(Pet *m)
{
    static int saw[WHO_COUNT];
    for (int i = 0; i < WHO_COUNT; i++) {
        Pet *o = &g_pets[i]; if (o == m || !o->alive || o->dead || on_task(o) || o->rb_on || o->rope || o->pressed || o->dragging || o->popping || o->jumping || o->plat != m->plat || o->plat_bot != m->plat_bot || !on_ground(o)) continue;
        if (o->uq >= UQ_PARTNER || o->uq == UQ_MONSTER || fabs(o->px - m->px) > 900 * m->s) continue;
        int st = o->st, gone = (int)(g_tick - (unsigned)saw[i]) > 12 * (int)TPS || !saw[i];
        if (!o->uq && st != ST_STAND && st != ST_WALK && st != ST_SIT && st != ST_WAVE && st != ST_LAND && st != ST_SURPRISE && st != ST_TALK && st != ST_HUG && st != ST_CHASE && st != ST_FLEE && st != ST_EVENT) continue;
        if (gone && rnd(0, 5)) continue;                /* not all in the same moment */
        if (st == ST_EVENT && !o->uq) { sp_free(m, o); if (o->st == ST_EVENT || o->rb_on) continue; }
        if (o->uq) uq_end(o);
        if (gone) { sp_up(o); if (rnd(0, 99) < 75) say(o, pick(CHARS[i].scared), 50); }
        saw[i] = (int)g_tick; end_inter(o); o->walk_follow = 0; o->walk_to = -1; o->pending = 0; o->climb_kind = 0; o->edge_pending = 0; o->sit_sleep = 0;
        int el, er, away = o->px < m->px ? -1 : 1; double l, r; walk_bounds(o, &l, &r, &el, &er); int wall = !(away < 0 ? el : er) || g_sp_at == i;
        if (wall && (away < 0 ? o->px < l + 14 * o->s : o->px > r - 14 * o->s)) { o->facing = -away; o->run_t = 0; if (o->st != ST_SURPRISE) set_state(o, ST_SURPRISE, 60); continue; }
        o->facing = away; o->run_t = 30; if (o->st != ST_WALK) set_state(o, ST_WALK, 50); else o->st_dur = o->st_t + 30;
    }
}
static int ramp_crowd(Pet *p) { int n = 0; if (g_ramp.on < 0) memset(g_ramp.off, 0, sizeof g_ramp.off);       /* (who was left out of the last one) */
    for (int i = 0; i < WHO_COUNT; i++) n += ramp_wants(p, &g_pets[i]); return n; }
/* m: only these n (none: everybody) */
static void ramp_set(Pet *p, const int *m, int n)
{
    memset(&g_ramp, 0, sizeof g_ramp); g_ramp.on = p->who; if (!n) return;
    memset(g_ramp.off, 1, sizeof g_ramp.off); for (int i = 0; i < n; i++) if (m[i] >= 0 && m[i] < WHO_COUNT) g_ramp.off[m[i]] = 0;
}
static int ramp_over(Pet *p) { p->uq_ph = 5; p->uq_t = 0; p->hop = 0; p->angle = 0; if (g_ramp.got >= RAMP_MAX) say(p, L"TEN. THAT IS A LOT OF CHEESE", 60); g_ramp.on = -1; return 1; }
static int ramp_step(Pet *p, int t, double l, double r)
{
    int sec = TPS; double s = p->s; Pet *o = p->uq_with >= 0 ? &g_pets[p->uq_with] : NULL;
    if (p->uq_ph == RAMP_LEAP) {                        /* through the air to another window. Till he lands he counts as on the floor, held up by hop */
        double u = fmin(1, t / (0.34 * sec)), gy = ground_y(p) - frame_low(p, F_STAND);
        p->frame = XF_SPRINT0 + t % 8; p->uq_a = 34; p->px = g_ramp.x0 + (g_ramp.x1 - g_ramp.x0) * u;
        p->hop = g_ramp.y0 + (g_ramp.y1 - g_ramp.y0) * u - 150 * s * 4 * u * (1 - u) - gy; if (u < 1) return 1;
        p->hop = 0; attach_plat(p, g_ramp.plat, g_ramp.plat_bot); p->py = ground_y(p) - frame_low(p, F_STAND); p->uq_ph = 2; p->uq_t = 0; return 1;
    }
    if (p->uq_ph == 2) {
        if (g_ramp.got >= RAMP_MAX) return ramp_over(p);
        if (t % 5 == 0 || !o || !ramp_wants(p, o) || !sc_free(o)) { p->uq_with = ramp_target(p); o = p->uq_with >= 0 ? &g_pets[p->uq_with] : NULL; }
        if (!o) {                                       /* nobody right now: some may be in the air, or in the middle of a thing */
            p->frame = t % 8 < 4 ? F_SURPRISED : F_STAND; if (!ramp_crowd(p) || ++g_ramp.idle > 4 * sec) return ramp_over(p);
            if (g_ramp.idle % 15 == 14) for (int i = 0; i < WHO_COUNT; i++) if (ramp_wants(p, &g_pets[i]) && !sc_free(&g_pets[i])) sp_free(p, &g_pets[i]);
            return 1;
        }
        double d = o->px - p->px; p->facing = d < 0 ? -1 : 1;
        if (o->plat != p->plat || o->plat_bot != p->plat_bot) {
            g_ramp.plat = o->plat; g_ramp.plat_bot = o->plat_bot; g_ramp.x0 = p->px; g_ramp.y0 = p->py; g_ramp.x1 = o->px; g_ramp.y1 = o->py + frame_low(o, o->frame) - frame_low(p, F_STAND);
            attach_plat(p, 0, 0); p->py = ground_y(p) - frame_low(p, F_STAND); p->hop = g_ramp.y0 - p->py; p->uq_ph = RAMP_LEAP; p->uq_t = 0; return 1;
        }
        if (fabs(d) > 44 * s) {
            double to = clampd(p->px + p->facing * fmin((p->uq_a = fmin(62, p->uq_a + 8)) * s * 30 / TPS, fabs(d) - 40 * s), l, r);
            if (fabs(to - p->px) > 0.01) { p->px = to; p->frame = XF_SPRINT0 + t % 8; if (t > 6 * sec) { g_ramp.off[o->who] = 1; p->uq_t = 0; } return 1; }
            g_ramp.off[o->who] = 1; p->uq_with = -1; return 1;                  /* cannot get there */
        }
        end_inter(o); pup_begin(o, PUP_MONSTER); o->uq_with = p->who; p->uq_ph = 3; p->uq_t = 0; g_ramp.idle = 0; t = 0;
    }
    if (p->uq_ph == 3) {
        if (!o || !puppet_of(o->who, PUP_MONSTER)) { p->uq_ph = 2; p->uq_t = 0; p->uq_with = -1; return 1; }
        p->frame = XF_ANIM(AN_CHEER, 0); double u = fmin(1, t / (0.16 * sec)); mon_hold(p, o, u * u * (3 - 2 * u), 0);
        if (t < sec / 5) return 1;
        if (cut_begin(o, (o->facing > 0 ? 1 : -1) * M_PI / 2)) { g_cheesed.rate = RAMP_RATE; rip_sound(o, 1); say(o, L"AAAAAAAA", 30); p->uq_ph = 8; p->uq_t = 0; return 1; }
        g_ramp.off[o->who] = 1; pup_drop(o, p->facing * 900 * o->s, -600 * o->s); p->uq_ph = 4; p->uq_t = 0; return 1;
    }
    if (p->uq_ph == 8) {                                /* the same pull, four times as fast */
        if (!o || !puppet_of(o->who, PUP_MONSTER) || !o->cut || !o->limbs) { if (g_cheesed.o == p->uq_with) g_cheesed.o = -1; p->uq_ph = 2; p->uq_t = 0; p->uq_with = -1; return 1; }
        int dir = o->facing > 0 ? 1 : -1; double q = t * RAMP_RATE / TPS; p->frame = XF_ANIM(AN_CHEER, 0);
        cut_pull(o, dir, 46 * s * pow(clampd((q - 0.4) / 2.3, 0, 1), 1.6), t * RAMP_RATE);
        if (q < 2.7) return 1;
        static const wchar_t *const HA[] = { L"CHEESE", L"NEXT", L"MORE CHEESE", L"TWO OF YOU", L"HOLD STILL", L"STRETCHY", L"WHO IS HUNGRY", L"DON'T RUN", L"ANOTHER ONE", L"SO MANY FRIENDS" };
        cut_rip(o, dir); g_ramp.got++; if (g_ramp.got % 2) say(p, HA[rnd(0, 9)], 30); p->uq_v += 1; g_mon_got = 1; p->uq_ph = 4; p->uq_t = 0; return 1;
    }
    p->frame = XF_ANIM(AN_POINT, 0); if (t > sec / 7) { p->uq_ph = 2; p->uq_t = 0; p->uq_a = 20; p->uq_with = -1; } return 1;
}
/* Seth does not simply let himself be picked up: he leaps out of the way, over the monster, and throws books at it. Five seconds of that and it is
 * bored of him. Now and then he is not fast enough. c: the middle of the place, side: where Seth is, slip: the round he gets caught in (5: none) */
enum { DUEL_ROUNDS = 5 };
static int duel_begin(Pet *p, double l, double r)
{
    Pet *o = &g_pets[WHO_SETH]; double d = o->px - p->px, half = 105 * p->s; int ramp = g_ramp.on == p->who;
    if (p->uq_with != WHO_SETH || p->uq_ph != 2 || o->dead || !(ramp ? ramp_wants(p, o) && sc_free(o) && o->plat == p->plat && o->plat_bot == p->plat_bot : mon_can_have(p, o)) || fabs(d) > 230 * p->s || r - l < 2 * half + 20 * p->s) return 0;
    end_inter(o); if (o->uq) uq_end(o); pup_begin(o, PUP_MONSTER); o->uq_with = p->who;
    g_duel.c = clampd((p->px + o->px) / 2, l + half, r - half); g_duel.side = d < 0 ? -1 : 1; g_duel.book = 0; g_duel.slip = DUEL_ROUNDS;
    for (int i = 0; i < DUEL_ROUNDS; i++) if (rnd(0, 99) < 10) { g_duel.slip = i; break; }
    static const wchar_t *const W[] = { L"I read about you. Chapter nine.", L"Predictable. I shall dodge.", L"En garde, ball.", L"I came prepared. With books." }; say(o, W[rnd(0, 3)], 45);
    p->uq_ph = MON_DUEL; p->uq_t = 0; p->angle = 0; p->hop = 0; return 1;
}
static void duel_stand(Pet *p, Pet *o)                  /* back on his own feet */
{
    o->pup = PUP_NONE; o->web = 0; o->angle = 0; o->hop = 0; o->vx = o->vy = 0; attach_plat(o, p->plat, p->plat_bot); o->frame = F_STAND; o->py = ground_y(o) - frame_low(o, F_STAND); o->facing = p->px < o->px ? -1 : 1; set_state(o, ST_STAND, 3 * (int)TPS);
}
static int duel_step(Pet *p, int t)
{
    int R = (int)TPS, i = (t - 1) / R, sec = TPS; double s = p->s, q = (t - 1) % R / (double)R, half = 82 * s, sd = g_duel.side; Pet *o = &g_pets[WHO_SETH];
    if (p->uq_with != WHO_SETH || !puppet_of(WHO_SETH, PUP_MONSTER) || o->uq_with != p->who) { p->uq_ph = g_ramp.on == p->who ? 2 : 5; p->uq_t = 0; p->angle = 0; return 1; }
    double fl = ground_y(p), oy = fl - frame_low(o, F_STAND);
    if (i >= DUEL_ROUNDS) {                             /* that was five seconds */
        static const wchar_t *const B[] = { L"BORING. YOU ONLY READ", L"I'M BORED OF YOU", L"THIS ONE IS NO FUN", L"KEEP YOUR BOOKS" }, *const Y[] = { L"Chapter ten: victory.", L"As I predicted.", L"Knowledge is power. And cardio.", L"You may borrow the books." };
        duel_stand(p, o); say(p, B[rnd(0, 3)], 55); say(o, Y[rnd(0, 3)], 70); g_duel.bored = g_tick + (unsigned)(60 * TPS);
        if (g_ramp.on == p->who) g_ramp.off[WHO_SETH] = 1;
        g_mon_got = 1; p->angle = 0; p->uq_v += 1; p->uq_with = -1; p->uq_ph = 4; p->uq_t = 0; return 1;
    }
    double here = g_duel.c + sd * half, there = g_duel.c - sd * half, k = 16 * s * 30 / TPS;       /* Seth's place, and the monster's */
    p->angle = 0; p->uq_a = 0; o->angle = 0; o->hop = 0; p->facing = (int)sd; o->facing = -(int)sd;
    if (q < 0.55) {                                     /* they face each other; the book flies, and it hurts */
        p->px += clampd(there - p->px, -k, k); o->px += clampd(here - o->px, -k, k); o->py = oy;
        o->frame = q < 0.12 ? XF_ANIM(AN_HOLD, 0) : q < 0.4 ? XF_ANIM(AN_POINT, 0) : F_STAND; p->frame = (t / 3) % 2 ? F_SURPRISED : XF_ANIM(AN_CHEER, 0);
        if (q >= 0.12 && !g_duel.book) {
            g_duel.book = t; g_duel.x0 = o->px - sd * 16 * s; g_duel.y0 = o->py - 0; g_duel.x1 = p->px + sd * 10 * s;
            static const wchar_t *const W[] = { L"REQUIRED READING!", L"PAGE ONE!", L"Hardcover!", L"VOLUME TWO!", L"Here is the index!" }; if (i % 2 == 0) say(o, W[rnd(0, 4)], 30);
        }
        if (q >= 0.36 && q < 0.5) { p->frame = F_SURPRISED; p->angle = -sd * 0.22 * sin((q - 0.36) / 0.14 * M_PI); }
        if (t - 1 == i * R + (int)(0.36 * R)) { for (int n = 0; n < 4; n++) uq_bit(p, 8, 8, 95, 0.3 * rnd(-8, 4), 0.3 * rnd(3, 9)); if (i % 2) { static const wchar_t *const O[] = { L"OW. WORDS", L"STOP READING AT ME", L"NOT THE CORNER", L"I ALREADY KNOW THIS ONE" }; say(p, O[rnd(0, 3)], 30); } }
        return 1;
    }
    double u = (q - 0.55) / 0.42; if (u > 1) u = 1;     /* the monster charges, and he is over it and away */
    p->frame = XF_SPRINT0 + t % 8; p->uq_a = 30; p->px = there + (here - there) * u;
    if (i == g_duel.slip) {
        o->frame = F_SURPRISED; o->px = here; o->py = oy; if (u < 0.6) return 1;
        say(o, L"I did not foresee this.", 40); o->from_x = o->px; o->from_y = o->py; p->uq_ph = 3; p->uq_t = 0; p->uq_a = 0; return 1;
    }
    o->frame = XF_LEAP; o->facing = -(int)sd; o->px = here + (there - here) * u; double top = fmax(p->work_t + 30 * s, oy - 135 * s); o->py = oy + (top - oy) * 4 * u * (1 - u);
    if (t % R == 0) { g_duel.side = -sd; g_duel.book = 0; o->py = oy; }      /* they have changed places */
    (void)sec; return 1;
}
/* sometimes instead of the pull (same switch): their head against the side of a window, or against its tabs if that is where he stands, or the
 * floor; three times, and then he jumps on what is left. All of it is undone by reviving them */
static int g_mon_next = -1;                             /* (the tests: 1 always the stomp and the bite, 0 never. -1: as it comes) */
static int mon_luck(int pc) { return g_mon_next >= 0 ? g_mon_next : rnd(0, 99) < pc; }
static struct { int wall, dir, hits; double wx, x, y; } g_bash;
static void bash_gore(Pet *o, double x, double y, double dx, int n)
{
    float ox = 0, oy = 0, pts[11][2]; Blood *bl = pet_blood(o, &ox, &oy); if (bl) { bl->s = (float)o->s; bl->g = 0.62f * (float)o->s; bl_spray(bl, (float)x - ox, (float)y - oy, (float)dx, -0.8f, n, 1.2f); bl_spray(bl, (float)x - ox, (float)y - oy, (float)(dx * 0.3), -1.0f, n / 2, 0.8f); }
    if (o->nwounds < 4) { int rigid = world_pts(o, pts); Wound q; wound_make(&q, (const float(*)[2])pts, rigid, (o->rb_on ? o->rb_fi : o->frame) & 1, (float)o->s, (float)x, (float)y, FS(o)->head_r10 * 0.1f * (float)o->s); wound_add(o->wounds, &o->nwounds, &q); }
    if (!o->dead && o->hp > 1) o->hp--;
    o->gen++; if (g_gun_sound) plat_shot_sound(GUN_KNIFE);
}
static void bash_begin(Pet *p, Pet *o, double l, double r)
{
    double s = p->s, h = stand_height(o) * 0.5, room = h + 26 * s, fl = ground_y(p), y = fl - 104 * s, best = 620 * s; memset(&g_bash, 0, sizeof g_bash); g_bash.dir = p->facing;
    for (int i = 0; i < g_nplats; i++) {                /* the side of a window that is as high as his hands, with room to stand before it */
        const Plat *q = &g_plats[i]; if (q->bot || q->win == p->plat || q->wt > y - 20 * s) continue; int low = work_b;
        for (int k = 0; k < g_nplats; k++) if (g_plats[k].win == q->win && g_plats[k].bot) low = g_plats[k].y;
        if (low < y + 20 * s) continue;
        for (int side = 0; side < 2; side++) {
            double x = side ? q->x1 : q->x0, at = x + (side ? room : -room), d = fabs(at - p->px); if ((!side && q->x0 != q->wl) || at < l || at > r || d > best) continue;
            best = d; g_bash.wall = 1; g_bash.wx = x; g_bash.dir = side ? -1 : 1;
        }
    }
    g_bash.x = o->px; g_bash.y = o->py; p->uq_ph = MON_BASH; p->uq_t = 0; p->uq_a = 0; (void)h;
}
static int bash_step(Pet *p, int t, double l, double r)
{
    int sec = TPS, T = sec * 11 / 20; double s = p->s, fl = ground_y(p); Pet *o = p->uq_with >= 0 ? &g_pets[p->uq_with] : NULL;
    static const wchar_t *const HIT[] = { L"BONK", L"OPEN SESAME", L"KNOCK KNOCK", L"NEW TAB", L"REFRESH", L"CLOSE TAB", L"ACCEPT COOKIES" }, *const OW[] = { L"ow", L"MY HEAD", L"not the TABS", L"i had homework open", L"OW. ctrl z", L"stop. closing. my. tabs" }, *const END[] = { L"SESSION ENDED", L"AND STAY DOWN", L"FLAT. LIKE A PANCAKE", L"SQUISH", L"ALL TABS CLOSED" };
    if (p->uq_ph == MON_BASH) {
        if (!o || !puppet_of(o->who, PUP_MONSTER)) { p->angle = 0; p->uq_ph = 5; p->uq_t = 0; return 1; }
        double h = stand_height(o) * 0.5, x, y, a; int dir = g_bash.dir, q = t - 1 - g_bash.hits * T, out = 0; p->facing = dir;
        if (!p->uq_a) {                                 /* over to the window first */
            double at = g_bash.wall ? g_bash.wx - dir * (h + 26 * s) : p->px, d = at - p->px, k = 15 * s * 30 / TPS;
            if (fabs(d) > k && t < 4 * sec) { p->facing = d < 0 ? -1 : 1; p->px = clampd(p->px + p->facing * k, l, r); p->frame = XF_SPRINT0 + t % 8; } else { if (g_bash.wall && fabs(d) > k) g_bash.wall = 0; else p->px = clampd(at, l, r); p->uq_a = 1; p->uq_t = 0; g_bash.hits = 0; }
            q = 0;
        } else if (g_bash.hits < 3) { out = q >= T * 6 / 10; p->frame = g_bash.wall ? XF_ANIM(AN_POINT, 0) : out ? XF_ANIM(AN_HOLD, 0) : XF_ANIM(AN_CHEER, 0); }
        if (g_bash.wall) { double hx = 0, hy = 0; hand_off(p, XF_ANIM(AN_POINT, 0), 0, &hx, &hy); x = out ? g_bash.wx - dir * h : g_bash.wx - dir * (h + 40 * s); y = p->py + hy + (out ? 4 : -4) * s; a = -dir * M_PI / 2; if (p->uq_a) p->angle += ((out ? -dir * 0.14 : dir * 0.2) - p->angle) * 0.4; } else { x = p->px + dir * 40 * s; y = fl - h - (out ? 0 : 62 * s); a = -dir * M_PI; }
        double e = out ? 0.75 : 0.35; g_bash.x += (x + h * sin(a) - g_bash.x) * e; g_bash.y += (y + h * cos(a) - g_bash.y) * e;
        o->px = g_bash.x; o->py = g_bash.y; o->angle += (a - o->angle) * 0.45; o->frame = out ? F_FALL1 : XF_ANIM(AN_SHIVER, (g_tick / 3) % 2);
        if (p->uq_a && q == T * 8 / 10) { bash_gore(o, x + (g_bash.wall ? dir * h * 0.8 : 0), g_bash.wall ? y : fl - 6 * s, g_bash.wall ? -dir : rnd(0, 1) ? 1 : -1, 22); if (g_bash.hits != 1) say(p, HIT[rnd(0, 6)], 22); else say(o, OW[rnd(0, 5)], 22); }
        if (p->uq_a && q >= T - 1 && ++g_bash.hits >= 3) {
            p->angle = 0;            pup_drop(o, -dir * (g_bash.wall ? 140 : -60) * o->s, -120 * o->s); if (o->rb_on) go_down(o); o->bleed_t = 4; o->bleed_left = 900; p->uq_t = 0; p->uq_a = 0; g_bash.hits = 0; p->uq_ph = MON_STOMP; if (!(g_sp_at >= 0 && g_sp.toss == 13) && !mon_luck(50)) { p->uq_ph = 4; p->uq_v += 1; g_mon_got = 1; say(p, END[rnd(0, 4)], 50); }
        }
        return 1;
    }
    if (!o || !o->alive || !o->dead || o->pressed || o->dragging || !o->rb_on || fabs(o->py - p->py) > 160 * s || t > 9 * sec) { p->hop = 0; p->uq_v += 1; g_mon_got = 1; p->uq_ph = 4; p->uq_t = 0; return 1; }
    p->uq_b = 0; for (int i = 0; i < o->nrb; i++) p->uq_b += o->rb[i].x / o->nrb;        /* where they lie */
    double d = clampd(p->uq_b, l, r) - p->px;
    if (!p->uq_a) {
        p->frame = F_STAND; if (t < sec * 3 / 4) return 1;
        if (fabs(d) > 8 * s) { p->facing = d < 0 ? -1 : 1; p->px += p->facing * fmin(fabs(d), 9 * s * 30 / TPS); p->frame = F_WALK0 + (t / 2) % 6; if (t < 5 * sec) return 1; }
        p->uq_a = t; if (fabs(d) > 60 * s) { p->uq_t = 9 * sec; }
        return 1;
    }
    int k = t - (int)p->uq_a - 1, i = k / T, q = k % T; double u = q / (double)T;
    if (i >= 3) { p->hop = 0; say(p, END[rnd(0, 4)], 50); p->uq_v += 1; g_mon_got = 1; p->uq_ph = 4; p->uq_t = 0; return 1; }
    p->px += clampd(d, -3 * s, 3 * s); p->hop = -78 * s * 4 * u * (1 - u); p->frame = u < 0.12 ? F_LAND : u < 0.6 ? XF_LEAP : F_FALL0;
    if (q == T - 1) { p->hop = 0; bash_gore(o, p->uq_b + rnd(-10, 10) * s, fl - 8 * s, rnd(0, 1) ? 0.9 : -0.9, 26); for (int n = 0; n < o->nrb; n++) { o->rb[n].vy -= rnd(60, 150) * o->s; o->rb[n].vx += rnd(-70, 70) * o->s; } o->rest_t = 0; }
    return 1;
}
/* and now and then, after a pull, he picks up the half with the head and it is gone in three bites. (Reviving brings all of it back) */
static int eat_wants(Pet *o) { return g_sp_at >= 0 && g_sp.toss == 12 ? 1 : o->cut == 2 && !o->eaten && mon_luck(35); }
static void eaten_tick(Pet *o)                                  /* what is not there any more goes where the rest is */
{
    if (o->cut != 2 || !o->eaten || !o->rb_on) return; int q = -1; for (int i = 0; i < o->nrb; i++) if (cut_low(o, i)) q = i; if (q < 0) return;
    if (o->dragging && !cut_low(o, o->pin.body)) o->pin.body = q;
    for (int i = 0; i < o->nrb; i++) if (!cut_low(o, i)) { o->rb[i].x = o->rb[q].x; o->rb[i].y = o->rb[q].y; o->rb[i].vx = o->rb[q].vx; o->rb[i].vy = o->rb[q].vy; o->rb[i].w = 0; }
}
static int eat_step(Pet *p, int t, double l, double r)
{
    int sec = TPS, a = sec * 6 / 10, B = sec * 45 / 100; double s = p->s; Pet *o = p->uq_with >= 0 ? &g_pets[p->uq_with] : NULL;
    static const wchar_t *const YUM[] = { L"NEEDS SALT", L"MOZZARELLA", L"MMM. CLOCKWORK", L"I KNOW THE CALORIES", L"BEST PART FIRST", L"CRUNCHY" }, *const BURP[] = { L"*burp*", L"I ATE. I AM FULL. HELLO", L"FIVE STARS", L"YOU MAY KEEP THE LEGS", L"COMPLIMENTS TO THE CHEF. ME" };
    if (!o || !o->alive || !o->dead || o->cut != 2 || !o->rb_on || o->pressed || o->dragging || t > 12 * sec) { p->uq_ph = 4; p->uq_t = 0; p->uq_a = 0; return 1; }
    if (o->eaten) { p->frame = t - (int)p->uq_a < sec ? XF_ANIM(AN_SIP, (t / 4) % 2) : F_STAND; if (t - (int)p->uq_a == sec) say(p, BURP[rnd(0, 4)], 50); if (t - (int)p->uq_a < 2 * sec) return 1; p->uq_ph = 4; p->uq_t = 0; p->uq_a = 0; return 1; }
    double x = 0, y = 0; int n = 0; for (int i = 0; i < o->nrb; i++) if (!cut_low(o, i)) { x += o->rb[i].x; y += o->rb[i].y; n++; } if (!n) { p->uq_ph = 4; p->uq_t = 0; return 1; } x /= n; y /= n;
    if (!p->uq_a) {                                     /* over to it, once it has come down */
        double d = clampd(x, l, r) - p->px; p->frame = F_STAND; if (t < sec) return 1; if (d) p->facing = d < 0 ? -1 : 1;
        if (fabs(d) > 34 * s) { p->px += p->facing * fmin(fabs(d) - 30 * s, 12 * s * 30 / TPS); p->frame = XF_SPRINT0 + t % 8; if (t < 6 * sec) return 1; }
        if (fabs(x - p->px) > 90 * s || fabs(y - p->py) > 170 * s) { p->uq_ph = 4; p->uq_t = 0; return 1; }
        p->uq_a = t; return 1;
    }
    int k = t - (int)p->uq_a; double u = fmin(1, k / (double)a), hx = 0, hy = 0; u = u * u * (3 - 2 * u); int bite = k < a ? 0 : (k - a) / B, q = k < a ? 0 : (k - a) % B;
    p->frame = k < a / 3 ? F_LAND : bite < 3 && q < B / 2 ? F_FALL0 : XF_ANIM(AN_SIP, (t / 3) % 2); hand_off(p, XF_ANIM(AN_SIP, 0), 0, &hx, &hy);
    double tx = p->px + p->facing * 20 * s, ty = p->py + hy - 4 * s + (q < B / 2 ? 0 : -5 * s), vx = (tx - x) * (0.15 + 0.6 * u), vy = (ty - y) * (0.15 + 0.6 * u); o->rest_t = 0;
    for (int i = 0; i < o->nrb; i++) if (!cut_low(o, i)) { o->rb[i].x += vx; o->rb[i].y += vy; o->rb[i].vx = o->rb[i].vy = 0; o->rb[i].w *= 0.5; }
    if (k >= a && q == B / 2) { bash_gore(o, tx, ty, p->facing * 0.7, 16); if (bite == 0) say(p, YUM[rnd(0, 5)], 40); if (bite >= 2) { o->eaten = 1; eaten_tick(o); p->uq_a = t; o->gen++; } }
    return 1;
}
static int monster_step(Pet *p, int t, double l, double r)
{
    int sec = TPS; double s = p->s;
    static const wchar_t *const MINE[] = { L"YOU WEREN'T LISTENING", L"WHO IS THIS", L"I'M HELPING", L"YOU COULD'VE STOPPED IT", L"IT WAS JUST US TWO", L"HELLO FRIEND", L"YOU ARE SO LIGHT", L"DO YOU WANT TO FLY", L"I KNOW HOW THIS ENDS", L"DON'T LOOK AWAY", L"SMILE. LIKE ME", L"I LEARNED YOUR NAME" }, *const PULL[] = { L"DO YOU LIKE CHEESE", L"LET ME SEE INSIDE", L"YOU ARE THE CHEESE", L"HOW FAR DO YOU STRETCH", L"THIS IS A CHEESE PULL", L"I AM SHARING YOU", L"MOZZARELLA", L"ONE FOR ME. ONE FOR ME" },
        *const THROW[] = { L"FLY", L"GO AWAY NOW", L"BYE BYE FRIEND", L"CATCH", L"I PREDICTED THAT", L"TOO SLOW", L"YOU ARE DISMISSED" }, *const RIP[] = { L"CHEESE PULL", L"NOW THERE ARE TWO OF YOU", L"SO STRETCHY", L"HALF AND HALF", L"OOPS", L"I CAN FIX THAT. I WON'T", L"EXTRA CHEESE" }, *const AFTER[] = { L"I'm sorry! I'm so sorry! I didn't know it was you!", L"...Are you mad at me?", L"Hello! I'm Verity, your personal helper friend!", L"Why is the floor red?", L"I think I missed something!", L"Everyone is so quiet today!", L"Did I help?" };
    if (p->uq_ph == 0 ? t > (p->who == WHO_VERITY ? 0.4 : 0.2) * sec : p->uq_ph != 5 && p->uq_ph != 6) mon_scare(p);
    if (g_sp_at >= 0 && g_sp_at != p->who && p->uq_ph <= 2) {       /* told to get this one: they do not wander off while he turns */
        Pet *v = &g_pets[g_sp_at]; if (v->alive && !v->dead) { if (v->st == ST_STAND && !v->uq) v->st_dur = v->st_t + 40; else if (t % 10 == 5 && !mon_can_have(p, v)) { sp_up(v); sp_free(p, v); } }
    }
    if (p->uq_ph == 0) {                                /* the smile stays. The rest does not */
        if (t == 1) { p->uq_with = -1; p->uq_v = 0; g_mon_got = 0; if (g_ramp.on != p->who && g_cheese && g_sp_at < 0 && rnd(0, 99) < 25 && ramp_crowd(p) >= 3) ramp_set(p, NULL, 0); }
        p->frame = F_STAND; double q = t / TPS * MON_FAST; int ball = p->who == WHO_VERITY;
        p->angle = q > 0.45 && q < 0.95 ? 0.05 * (q - 0.2) * sin(t * 2.1) : 0;
        if (t < (ball ? 0.9 : 0.6) * sec) return 1;
        p->angle = 0; if (ball) set_look(p, SET_VERITYM);
        p->uq_ph = 1; p->uq_t = 0; say(p, g_ramp.on == p->who ? L"WHO WANTS CHEESE" : L"SOMETHING IS HERE", 45); return 1;
    }
    if (p->uq_ph == 1) {
        p->frame = t % 6 < 3 ? F_SURPRISED : F_FALL0; if (p->frame == F_FALL0) p->frame = XF_ANIM(AN_CHEER, 0);
        if (t < 0.4 * sec) return 1;
        p->uq_ph = g_sp_at < 0 && g_ramp.on != p->who && r - l > 500 * s ? 7 : 2; p->uq_t = 0; p->uq_a = 0; p->uq_with = -1; p->uq_len = p->px - l > r - p->px ? -1 : 1; return 1;
    }
    Pet *o = p->uq_with >= 0 ? &g_pets[p->uq_with] : NULL;
    if (p->uq_ph == 7) {                                /* first from one end to the other and back, far too fast */
        p->uq_a = fmin(36, p->uq_a + 2.4); p->facing = p->uq_len < 0 ? -1 : 1; p->px = clampd(p->px + p->facing * p->uq_a * s * 30 / TPS, l, r); p->frame = XF_SPRINT0 + t % 8;
        if (p->facing < 0 ? p->px <= l : p->px >= r) { p->uq_len = -p->uq_len; p->uq_a = 6; if (++p->uq_b >= 2) { p->uq_ph = 2; p->uq_t = 0; p->uq_with = mon_target(p); } }
        if (t > 9 * sec) { p->uq_ph = 2; p->uq_t = 0; p->uq_with = mon_target(p); }
        return 1;
    }
    if (p->uq_ph == 2 && p->uq_with < 0 && g_ramp.on != p->who) { p->uq_with = mon_target(p); o = p->uq_with >= 0 ? &g_pets[p->uq_with] : NULL; }
    if (p->uq_ph == MON_EAT) return eat_step(p, t, l, r);
    if (p->uq_ph == MON_BASH || p->uq_ph == MON_STOMP) return bash_step(p, t, l, r);
    if (p->uq_ph == 2) duel_begin(p, l, r);
    if (p->uq_ph == MON_DUEL) return duel_step(p, p->uq_t ? t : (p->uq_t = 1));
    if (g_ramp.on == p->who && p->uq_ph < 5) return ramp_step(p, t, l, r);
    if (g_ramp.on == p->who && (p->uq_ph == 8 || p->uq_ph == RAMP_LEAP)) return ramp_step(p, t, l, r);
    if (p->uq_ph == 2) {                                /* after them */
        if (!o || !mon_can_have(p, o)) { p->uq_with = mon_target(p); o = p->uq_with >= 0 ? &g_pets[p->uq_with] : NULL; }
        if (!o || t > 12 * sec) { p->frame = F_STAND; if (t < (g_sp_at >= 0 ? 8 : 2) * sec) return 1; p->uq_ph = 5; p->uq_t = 0; return 1; }
        double d = o->px - p->px; p->facing = d < 0 ? -1 : 1;
        if (fabs(d) > 44 * s) {
            double to = clampd(p->px + p->facing * fmin((p->uq_a = fmin(34, p->uq_a + 2.4)) * s * 30 / TPS, fabs(d) - 40 * s), l, r);
            if (fabs(to - p->px) > 0.01) { p->px = to; p->frame = XF_SPRINT0 + t % 8; return 1; }
            p->uq_ph = 5; p->uq_t = 0; return 1;        /* cannot get there */
        }
        end_inter(o); pup_begin(o, PUP_MONSTER); o->uq_with = p->who; { static const wchar_t *const GOT[] = { L"HEY", L"wait WAIT", L"put me DOWN", L"verity its ME", L"NOT AGAIN", L"why is it always me", L"nice monster. good monster" }; say(o, GOT[rnd(0, 6)], 35); }
        p->uq_ph = 3; p->uq_t = 0; t = 0;
    }
    if (p->uq_ph == 3) {                                /* up, held there, shaken, gone */
        if (!o || !puppet_of(o->who, PUP_MONSTER)) { p->uq_ph = 5; p->uq_t = 0; return 1; }      /* somebody took them away */
        p->frame = XF_ANIM(AN_CHEER, 0); double u = fmin(1, t / (0.6 * sec)); u = u * u * (3 - 2 * u);
        mon_hold(p, o, u, t > sec ? 4 * s * sin(t * 1.7) : 0);
        if (t == sec) say(p, MINE[rnd(0, 11)], 45);
        if (g_cheese && t == sec * 7 / 4 && !g_cheese_now && (g_sp_at < 0 ? rnd(0, 99) < 30 : g_sp.toss == 11 || g_sp.toss == 13)) { bash_begin(p, o, l, r); return 1; }
        if (g_cheese && t == sec * 7 / 4 && g_cheesed.o < 0 && (g_cheese_now || (g_sp_at < 0 && rnd(0, 99) < 60)) && cut_begin(o, (o->facing > 0 ? 1 : -1) * M_PI / 2)) { p->uq_ph = 8; p->uq_t = 0; rip_sound(o, 0); say(p, PULL[rnd(0, 7)], 45); return 1; }
        if (t < 2 * sec + sec / 3) return 1;
        p->facing = p->px - p->work_l > p->work_r - p->px ? -1 : 1; p->frame = XF_ANIM(AN_POINT, 0);       /* to where there is room */
        pup_drop(o, p->facing * rnd(750, 1250) * o->s, -rnd(450, 800) * o->s); { static const wchar_t *const FLY[] = { L"I CAN SEE MY HOUSE", L"NOT THE FACE", L"WHY DID WE INVITE HIM", L"tell cici i said hiiiii", L"HE THREW ME", L"BAD BALL. BAD BALL" }; say(o, rnd(0, 1) ? FLY[rnd(0, 5)] : pick(CHARS[o->who].thrown), 50); } if (rnd(0, 1)) say(p, THROW[rnd(0, 6)], 40);
        p->uq_v += 1; g_mon_got = 1; p->uq_ph = 4; p->uq_t = 0; return 1;
    }
    if (p->uq_ph == 8) {                                /* the cheese pull */
        static const wchar_t *const HELP[] = { L"wait wait WAIT", L"i am NOT cheese", L"i dont bend like that", L"STOP PULLING", L"my SPINE", L"im lactose intolerant", L"ow ow OW OW", L"i can feel my legs leaving", L"this is not in my contract", L"take the other guy" }, *const AAA[] = { L"AAAAAAAA", L"AAAAA MY LEGS", L"NONONONONO", L"I REGRET EVERYTHING", L"TELL MY WINDOW I LOVED IT" }; int dir = o && o->facing > 0 ? 1 : -1;
        if (!o || !puppet_of(o->who, PUP_MONSTER) || !o->cut || !o->limbs) { if (g_cheesed.o == p->uq_with) g_cheesed.o = -1; p->uq_ph = 5; p->uq_t = 0; return 1; }
        double slow = 2.7 / rip_at(is_her(o)), q = t / TPS * slow, u = q < 0.5 ? 0.12 * mon_ease(q / 0.5) : 0.12 + 0.88 * pow(clampd((q - 0.7) / 2.0, 0, 1), 1.6); p->frame = XF_ANIM(AN_CHEER, 0);
        cut_pull(o, dir, 46 * p->s * u, (int)(t * slow));
        if (t == sec / 3) say(o, HELP[rnd(0, 9)], 40); if (t == sec * 7 / 4) say(o, AAA[rnd(0, 4)], 40);
        if (q < 2.7) return 1;
        cut_rip(o, dir); say(p, RIP[rnd(0, 6)], 55); p->uq_v += 1; g_mon_got = 1; p->uq_ph = eat_wants(o) ? MON_EAT : 4; p->uq_t = 0; p->uq_a = 0; return 1;
    }
    if (p->uq_ph == 4) {
        p->frame = t < sec / 2 ? XF_ANIM(AN_POINT, 0) : t % 8 < 4 ? F_SURPRISED : F_STAND;
        if (t < sec * 5 / 4) return 1;
        if (sp_more(p)) { p->uq_with = -1; p->uq_ph = 2; p->uq_t = 0; p->uq_a = 0; return 1; }
        int again = g_sp_at < 0 && p->uq_v < 3 && rnd(0, 99) < 45 ? mon_target(p) : -1;
        p->uq_with = again; p->uq_ph = again >= 0 ? 2 : 5; p->uq_t = 0; return 1;
    }
    if (p->uq_ph == 5 && t < sec * 11 / 20) { p->frame = XF_ANIM(AN_SHIVER, (t / 2) % 2); return 1; }
    if (p->uq_ph == 5) { p->uq_ph = 6; p->uq_t = 0; if (p->who == WHO_VERITY) { set_look(p, SET_VERITY); say(p, AFTER[rnd(0, 6)], 70); } }
    p->frame = t % 20 < 10 ? F_WAVE0 : F_WAVE1;
    return t < 2 * sec;
}
/* what he says while he holds somebody over his head stands above the two of them, not in front of what he does there */
static double bubble_lift(Pet *p) { return p->uq == UQ_MONSTER && (p->uq_ph == 3 || p->uq_ph == 8 || p->uq_ph == 4 || p->uq_ph == MON_BASH) ? 72 * p->s : p->cut == 1 ? 10 * p->s : 0; }
/* 99aka69: blue to red, or back. The red one stays until he has calmed down */
static int red_step(Pet *p, int t)
{
    int sec = TPS; static const wchar_t *const R[] = { L"WORK ON SLIME KILLER", L"gimme your stuff. NOW", L"im the red one today", L"where is aaden" }, *const B[] = { L"im nice again. can i have robux", L"blue is better anyway", L"sorry. not to aaden tho" };
    if (t < sec) { p->frame = XF_ANIM(AN_SHIVER, (t / 2) % 2); p->uq_a = 0; return 1; }
    if (p->uq_ph == 0) {
        p->uq_ph = 1; set_look(p, p->set == SET_AKA99RED ? SET_AKA99 : SET_AKA99RED);
        Pet *a = &g_pets[WHO_AADEN]; int here = a->alive && !a->dead && p->set == SET_AKA99RED; if (here) p->facing = a->px < p->px ? -1 : 1;
        say(p, p->set == SET_AKA99 ? B[rnd(0, 2)] : here && rnd(0, 2) ? L"AADEN. I'm removing miku slime" : R[rnd(0, 3)], 60);
    }
    p->frame = p->set == SET_AKA99RED ? (t / 6) % 2 ? XF_ANIM(AN_POINT, 0) : XF_ANIM(AN_HOLD, 0) : XF_ANIM(AN_CHEER, (t / 5) % 2);
    return t < 4 * sec;
}
/* Aaden is on his nerves: he talks next to him, or bumps into him, or grabs him */
static const wchar_t *slime_line(void)
{
    static const wchar_t *const W[] = { L"I'm removing miku slime", L"one more word and i remove miku slime", L"AADEN. miku slime is GONE", L"keep going. see what happens to miku slime", L"ok thats it. removing miku slime", L"miku slime is getting deleted because of you" };
    return W[rnd(0, 5)];
}
static void slime_threat(Pet *k)
{
    Pet *a = &g_pets[WHO_AADEN]; if (on_ground(k) && !k->uq && k->st == ST_STAND) k->facing = a->px < k->px ? -1 : 1;
    say(k, slime_line(), 60);
}
static void slime_tick(void)
{
    static int was, in; static unsigned next; Pet *k = &g_pets[WHO_AKA], *a = &g_pets[WHO_AADEN];
    if (!k->alive || k->dead || !a->alive || a->dead) { was = in = 0; return; }
    if (a->b_life > was && !in && a->partner < 0 && g_tick > next && fabs(a->px - k->px) < 420 * k->s && rnd(0, 99) < 55) in = (int)(1.6 * TPS);
    was = a->b_life;
    if (in && --in == 0 && k->b_life <= 0 && k->partner < 0 && k->st == ST_STAND) { slime_threat(k); next = g_tick + 25 * TPS; }
}
static int aaden_did_it(Pet *k) { Pet *a = &g_pets[WHO_AADEN]; return k->who == WHO_AKA && a->alive && !a->dead && fabs(a->px - k->px) < 170 * k->s && fabs(a->py - k->py) < 200 * k->s; }
/* every tick: nobody stays in hands that are gone, and nobody stays a monster after being picked up in the middle of it */
static void monster_tick(void)
{
    static unsigned mad; slime_tick(); if (g_ramp.on >= 0 && (!g_pets[g_ramp.on].alive || g_pets[g_ramp.on].uq != UQ_MONSTER)) g_ramp.on = -1;
    zap_tick(); rko_tick();
    if (g_cheesed.o >= 0) { Pet *o = &g_pets[g_cheesed.o]; if (!o->alive || o->cut != 1 || !puppet_of(g_cheesed.o, PUP_MONSTER)) g_cheesed.o = -1; }
    for (int i = 0; i < WHO_COUNT; i++) {
        Pet *p = &g_pets[i]; if (!p->alive) continue; eaten_tick(p);
        if (p->st == ST_BRIDGE && p->pup == PUP_MONSTER) { Pet *m = &g_pets[p->uq_with]; if (!m->alive || m->uq != UQ_MONSTER || (m->uq_ph != 3 && m->uq_ph != 8 && m->uq_ph != MON_DUEL && m->uq_ph != MON_BASH) || m->uq_with != i) { cut_undo(p); p->angle = 0; pup_drop(p, 0, -80); } }
        if (p->set == SET_VERITYM && p->uq != UQ_MONSTER && !p->dead && !p->rb_on && on_ground(p) && (p->st == ST_STAND || p->st == ST_WALK || p->st == ST_SIT)) { set_look(p, SET_VERITY); say(p, L"Hm? Nothing happened!", 50); }
    }
    static unsigned face; Pet *r = &g_pets[WHO_RUDOLPH];                  /* Rudolph makes another face now and then */
    if (r->alive && g_tick > face) { face = g_tick + (unsigned)(rnd(6, 16) * TPS); if (!r->rb_on && !r->uq && !r->dead && !r->limbs && on_ground(r) && (r->st == ST_STAND || r->st == ST_WALK || r->st == ST_SIT || r->st == ST_TALK)) set_look(r, r->set == SET_RUDOLPH ? SET_RUDOLPHB : SET_RUDOLPH); }
    Pet *k = &g_pets[WHO_AKA]; if (!k->alive || k->set != SET_AKA99RED) mad = 0; else if (!mad) mad = g_tick + (unsigned)(rnd(60, 150) * TPS); else if (g_tick > mad && uq_free(k)) { uq_begin(k, UQ_RED); say(k, L"ok ok calming down", 45); mad = 0; }
}
