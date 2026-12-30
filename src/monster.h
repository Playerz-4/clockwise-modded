/* Two that have a second look. Verity turns into the tall yellow monster, picks somebody up, throws them, and is a ball again;
 * 99aka69 turns red, and later blue again. A second look is simply another set of pictures (SET_...). Included by uniques.h. */
static void set_look(Pet *p, int set)
{
    if (p->set == set || p->rb_on) return;
    p->set = set; rescale(p); p->gen++;
    if (on_ground(p)) p->py = ground_y(p) - frame_low(p, F_STAND);
}
static int mon_can_have(Pet *p, Pet *o) { return o != p && o->alive && sc_free(o) && !on_task(o) && o->plat == p->plat && o->plat_bot == p->plat_bot && o->st != ST_BYE; }
static int mon_target(Pet *p)
{
    int best = -1; if (g_sp_at >= 0) return mon_can_have(p, &g_pets[g_sp_at]) ? g_sp_at : -1;
    for (int i = 0; i < WHO_COUNT; i++) if (mon_can_have(p, &g_pets[i]) && fabs(g_pets[i].px - p->px) < 1100 * p->s && (best < 0 || fabs(g_pets[i].px - p->px) < fabs(g_pets[best].px - p->px))) best = i;
    return best;
}
/* who it holds lies across its two hands, a turned: 0 still upright, 1 flat */
static void mon_hold(Pet *p, Pet *o, double u, double shake)
{
    double ox, oy, h = stand_height(o) * 0.5, a = (o->facing > 0 ? 1 : -1) * u * M_PI / 2, x, y;
    hand_off(p, p->frame, 0, &ox, &oy); x = p->px + shake; y = p->py + oy;
    o->angle = a; o->frame = XF_ANIM(AN_SHIVER, (g_tick / 3) % 2);
    double tx = x + h * sin(a), ty = y + h * cos(a) - (1 - u) * h * 0.2;
    o->px = o->from_x + (tx - o->from_x) * u; o->py = o->from_y + (ty - o->from_y) * u;
}
/* "Verity cheese pull" (off by default): it takes them by both ends and pulls until they are in two. Who has legs of his own comes apart at the
 * hips, everybody else is his picture cut across the middle. The two pieces are real bodies without a joint between them; getting up after
 * being revived puts them together again (getup_frame) */
static void go_down(Pet *p);
static struct { int o; double x[RB_MAXB], y[RB_MAXB], phi[RB_MAXB]; } g_cheesed = { -1, { 0 }, { 0 }, { 0 } };
/* he gets away before it is done: he snaps back and is whole again */
static void cut_undo(Pet *p) { if (p->cut != 1) return; if (g_cheesed.o == p->who) g_cheesed.o = -1; p->rb_on = p->limbs = p->cut = 0; p->nrb = p->nrj = 0; }
static int cut_low(const Pet *p, int body) { return p->halved ? body == 1 : body == p->bidx[L_LEG_FAR] || body == p->bidx[L_LEG_NEAR]; }       /* the piece with the feet */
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
    g_cheesed.o = p->who; p->cut = 1; return 1;
}
/* the two pieces this far apart (d on each side), feet towards dir */
static void cut_pull(Pet *p, int dir, double d, int t)
{
    for (int i = 0; i < p->nrb && i < RB_MAXB; i++) {
        RBody *b = &p->rb[i]; int low = cut_low(p, i), arm = !p->halved && (i == p->bidx[L_ARM_FAR] || i == p->bidx[L_ARM_NEAR]);
        b->x = g_cheesed.x[i] + (low ? dir : -dir) * d + sin(t * 1.9 + i) * 0.9 * p->s; b->y = g_cheesed.y[i] + sin(t * 2.3 + i * 2) * 0.7 * p->s; b->phi = g_cheesed.phi[i] + (arm || low ? 0.16 * sin(t * 0.9 + i * 2.1) : 0); b->vx = b->vy = b->w = 0; rb_update_world(b); rb_sync_prev(b);
    }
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
    p->nrj = n; p->weld_on = 0; p->pup = PUP_NONE; p->web = 0; p->plat = 0; p->jumping = p->popping = 0; p->hop = 0; p->flight = FLIGHT_ANY; p->tgt_kind = TGT_NONE; p->tgt_win = 0;
    memset(p->dec_st, 0, sizeof p->dec_st); p->was_thrown = 0; p->rest_t = 0; p->cut = 2; g_cheesed.o = -1; set_state(p, ST_RAGDOLL, 0);
    double u = rnd(200, 330) * p->s, v = rnd(180, 330) * p->s, w = rnd(20, 60) / 10.0;
    for (int i = 0; i < p->nrb; i++) { RBody *b = &p->rb[i]; int lo = cut_low(p, i); b->vx = (lo ? dir : -dir) * u; b->vy = -v * (lo ? 0.8 : 1); b->w = (lo ? -dir : dir) * w * (i && p->halved ? 1 : 0.6); }
    p->nwounds = 0; p->bleed_t = 4; p->bleed_left = 1300; p->fright = 1; p->gen++;
    float pts[11][2]; int rigid = world_pts(p, pts), fi = p->rb_fi & 1; float hr = FS(p)->head_r10 * 0.1f * (float)p->s;
    Blood *bl = plat_blood(p, &ox, &oy); if (bl) { bl->s = (float)p->s; bl->g = 0.62f * (float)p->s; }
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
        for (int i = 0; i < (p->halved ? 2 : 3); i++) {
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
    for (int j = 0; j < 5 && k > 0.25; j++) {            /* strings of it hang down */
        double f = (j - 2) * r * 0.42, sag = (7 + 5 * (j * 7 % 4)) * s * (1.2 - 0.6 * k), px = 0, py = 0;
        for (int i = 0; i <= 16; i++) { double u = i / 16.0, m = 4 * u * (1 - u), x = top[0] + (low[0][0] - top[0]) * (0.04 + 0.92 * u), y = top[1] + (low[0][1] - top[1]) * u + f * (1 - 0.7 * m) + m * sag; if (i) { pic_blob(&c, px, -py, x, -y, 1.9 * s, dark); pic_blob(&c, px, -py, x, -y, 1.0 * s, col); } px = x; py = y; }
    }
    if (k > 0.6) for (int j = 0; j < 4; j++) { double u = 0.38 + 0.08 * j; pic_blob(&c, top[0] + (low[0][0] - top[0]) * u, -(top[1] + 5 * s), top[0] + (low[0][0] - top[0]) * (u + 0.03), -(top[1] + 6 * s), 1.1 * s, 0xffb0141eu); }
}
/* how he turns: 0..1 trembling, arms come out of the ball, legs lift it up, then it is pulled long and is the monster. Seconds */
enum { MON_BALL = 0, MON_GROW = 1, MON_BACK = 6 };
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
    for (int k = 0; k + 1 < n; k++) pic_blob(c, q[k][0], q[k][1], q[k + 1][0], q[k + 1][1], w, 0xffb8a052u);
}
static void mon_claw(Pic *c, double x, double y, double a, double k)
{
    for (int pass = 0; pass < 2; pass++) for (int j = -1; j <= 1; j++) { double b = a + j * 0.38; pic_blob(c, x, y, x + cos(b) * 9 * k, y + sin(b) * 9 * k, pass ? 1.2 : 2.3, pass ? 0xffb8a052u : INK); }
    pic_blob(c, x, y, x, y, 2.4, 0xffb8a052u);
}
static void monster_draw(Pet *p, Pic *c)
{
    int t = p->uq_t; double q = t / TPS;
    if (p->uq_ph == MON_BALL && p->who == WHO_VERITY) {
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
    if (p->uq_ph == MON_GROW && p->who == WHO_VERITY) { double u = clampd(q / 0.5, 0, 1); if (q < 0.8) mon_warp(c, 1.5 - 0.5 * mon_ease(u), 0.62 + 0.38 * mon_ease(u) + 0.12 * sin(u * M_PI), 0, 0, 2.2 * (1 - q / 0.8), t); return; }
    if (p->uq_ph == 5 && p->who == WHO_VERITY) { double u = mon_ease(q / 0.55); mon_warp(c, 1 + 0.5 * u, 1 - 0.55 * u, 0, 0, 2 * u, t); return; }
    if (p->uq_ph == MON_BACK && p->who == WHO_VERITY && q < 0.4) { mon_warp(c, 1 - 0.3 * cos(q * 16) * (1 - q / 0.4), 1 + 0.4 * cos(q * 16) * (1 - q / 0.4), 20, 0, 0, t); return; }
    if ((p->uq_ph == 2 || p->uq_ph == 7) && p->uq_a > 10) for (int i = 0; i < 9; i++) {      /* so fast that only stripes are left behind him */
        unsigned h = (unsigned)(t * 7 + i * 131) * 2654435761u; double y = 6 + (int)((h >> 8) % 130), x = -22 - (int)((h >> 16) % 30), L = 34 + (int)((h >> 4) % 50); pic_blob(c, x, y, x - L, y, 1.5, i & 1 ? 0xffb8a052u : 0xfff2e4a8u);
    }
}
static int monster_step(Pet *p, int t, double l, double r)
{
    int sec = TPS; double s = p->s;
    static const wchar_t *const MINE[] = { L"YOU WEREN'T LISTENING", L"WHO IS THIS", L"I'M HELPING", L"YOU COULD'VE STOPPED IT", L"IT WAS JUST US TWO" }, *const AFTER[] = { L"I'm sorry! I'm so sorry! I didn't know it was you!", L"...Are you mad at me?", L"Hello! I'm Verity, your personal helper friend!" };
    if (p->uq_ph == 0) {                                /* the smile stays. The rest does not */
        if (t == 1) { p->uq_with = -1; p->uq_v = 0; }
        p->frame = F_STAND; double q = t / TPS; int ball = p->who == WHO_VERITY;
        p->angle = q > 0.45 && q < 0.95 ? 0.05 * (q - 0.2) * sin(t * 2.1) : 0;
        if (t < (ball ? 5 : 2.5) * sec / 2) return 1;
        p->angle = 0; if (ball) set_look(p, SET_VERITYM);
        p->uq_ph = 1; p->uq_t = 0; say(p, L"SOMETHING IS HERE", 45); return 1;
    }
    if (p->uq_ph == 1) {
        p->frame = t % 6 < 3 ? F_SURPRISED : F_FALL0; if (p->frame == F_FALL0) p->frame = XF_ANIM(AN_CHEER, 0);
        if (t < sec) return 1;
        p->uq_ph = g_sp_at < 0 && r - l > 500 * s ? 7 : 2; p->uq_t = 0; p->uq_a = 0; p->uq_with = -1; p->uq_len = p->px - l > r - p->px ? -1 : 1; return 1;
    }
    Pet *o = p->uq_with >= 0 ? &g_pets[p->uq_with] : NULL;
    if (p->uq_ph == 7) {                                /* first from one end to the other and back, far too fast */
        p->uq_a = fmin(36, p->uq_a + 2.4); p->facing = p->uq_len < 0 ? -1 : 1; p->px = clampd(p->px + p->facing * p->uq_a * s * 30 / TPS, l, r); p->frame = XF_SPRINT0 + t % 8;
        if (p->facing < 0 ? p->px <= l : p->px >= r) { p->uq_len = -p->uq_len; p->uq_a = 6; if (++p->uq_b >= 2) { p->uq_ph = 2; p->uq_t = 0; p->uq_with = mon_target(p); } }
        if (t > 9 * sec) { p->uq_ph = 2; p->uq_t = 0; p->uq_with = mon_target(p); }
        return 1;
    }
    if (p->uq_ph == 2) {                                /* after them */
        if (!o || !mon_can_have(p, o)) { p->uq_with = mon_target(p); o = p->uq_with >= 0 ? &g_pets[p->uq_with] : NULL; }
        if (!o || t > 12 * sec) { p->frame = F_STAND; if (t < (g_sp_at >= 0 ? 8 : 2) * sec) return 1; p->uq_ph = 5; p->uq_t = 0; return 1; }
        double d = o->px - p->px; p->facing = d < 0 ? -1 : 1;
        if (fabs(d) > 44 * s) {
            double to = clampd(p->px + p->facing * fmin((p->uq_a = fmin(34, p->uq_a + 2.4)) * s * 30 / TPS, fabs(d) - 40 * s), l, r);
            if (fabs(to - p->px) > 0.01) { p->px = to; p->frame = XF_SPRINT0 + t % 8; return 1; }
            p->uq_ph = 5; p->uq_t = 0; return 1;        /* cannot get there */
        }
        end_inter(o); pup_begin(o, PUP_MONSTER); o->uq_with = p->who; say(o, rnd(0, 1) ? L"HEY" : L"wait WAIT", 35);
        p->uq_ph = 3; p->uq_t = 0; t = 0;
    }
    if (p->uq_ph == 3) {                                /* up, held there, shaken, gone */
        if (!o || !puppet_of(o->who, PUP_MONSTER)) { p->uq_ph = 5; p->uq_t = 0; return 1; }      /* somebody took them away */
        p->frame = XF_ANIM(AN_CHEER, 0); double u = fmin(1, t / (0.6 * sec)); u = u * u * (3 - 2 * u);
        mon_hold(p, o, u, t > sec ? 4 * s * sin(t * 1.7) : 0);
        if (t == sec) say(p, MINE[rnd(0, 4)], 45);
        if (g_cheese && t == sec * 7 / 4 && g_cheesed.o < 0 && (g_cheese_now || (g_sp_at < 0 && rnd(0, 99) < 60)) && cut_begin(o, (o->facing > 0 ? 1 : -1) * M_PI / 2)) { p->uq_ph = 8; p->uq_t = 0; say(p, L"DO YOU LIKE CHEESE", 45); return 1; }
        if (t < 2 * sec + sec / 3) return 1;
        p->facing = p->px - p->work_l > p->work_r - p->px ? -1 : 1; p->frame = XF_ANIM(AN_POINT, 0);       /* to where there is room */
        pup_drop(o, p->facing * rnd(750, 1250) * o->s, -rnd(450, 800) * o->s); say(o, pick(CHARS[o->who].thrown), 50);
        p->uq_v += 1; p->uq_ph = 4; p->uq_t = 0; return 1;
    }
    if (p->uq_ph == 8) {                                /* the cheese pull */
        static const wchar_t *const HELP[] = { L"wait wait WAIT", L"i am NOT cheese", L"i dont bend like that", L"STOP PULLING" }; int dir = o && o->facing > 0 ? 1 : -1;
        if (!o || !puppet_of(o->who, PUP_MONSTER) || !o->cut || !o->limbs) { if (g_cheesed.o == p->uq_with) g_cheesed.o = -1; p->uq_ph = 5; p->uq_t = 0; return 1; }
        double q = t / TPS, u = q < 0.5 ? 0.12 * mon_ease(q / 0.5) : 0.12 + 0.88 * pow(clampd((q - 0.7) / 2.0, 0, 1), 1.6); p->frame = XF_ANIM(AN_CHEER, 0);
        cut_pull(o, dir, 46 * p->s * u, t);
        if (t == sec / 3) say(o, HELP[rnd(0, 3)], 40); if (t == sec * 7 / 4) say(o, L"AAAAAAAA", 40);
        if (q < 2.7) return 1;
        cut_rip(o, dir); say(p, rnd(0, 1) ? L"CHEESE PULL" : L"NOW THERE ARE TWO OF YOU", 55); p->uq_v += 1; p->uq_ph = 4; p->uq_t = 0; return 1;
    }
    if (p->uq_ph == 4) {
        p->frame = t < sec / 2 ? XF_ANIM(AN_POINT, 0) : t % 8 < 4 ? F_SURPRISED : F_STAND;
        if (t < sec * 5 / 4) return 1;
        int again = g_sp_at < 0 && p->uq_v < 3 && rnd(0, 99) < 45 ? mon_target(p) : -1;
        p->uq_with = again; p->uq_ph = again >= 0 ? 2 : 5; p->uq_t = 0; return 1;
    }
    if (p->uq_ph == 5 && t < sec * 11 / 20) { p->frame = XF_ANIM(AN_SHIVER, (t / 2) % 2); return 1; }
    if (p->uq_ph == 5) { p->uq_ph = 6; p->uq_t = 0; if (p->who == WHO_VERITY) { set_look(p, SET_VERITY); say(p, AFTER[rnd(0, 2)], 70); } }
    p->frame = t % 20 < 10 ? F_WAVE0 : F_WAVE1;
    return t < 2 * sec;
}
/* what he says while he holds somebody over his head stands above the two of them, not in front of what he does there */
static double bubble_lift(Pet *p) { return p->uq == UQ_MONSTER && (p->uq_ph == 3 || p->uq_ph == 8 || p->uq_ph == 4) ? 72 * p->s : p->cut == 1 ? 10 * p->s : 0; }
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
    static unsigned mad; slime_tick();
    if (g_cheesed.o >= 0) { Pet *o = &g_pets[g_cheesed.o]; if (!o->alive || o->cut != 1 || !puppet_of(g_cheesed.o, PUP_MONSTER)) g_cheesed.o = -1; }
    for (int i = 0; i < WHO_COUNT; i++) {
        Pet *p = &g_pets[i]; if (!p->alive) continue;
        if (p->st == ST_BRIDGE && p->pup == PUP_MONSTER) { Pet *m = &g_pets[p->uq_with]; if (!m->alive || m->uq != UQ_MONSTER || (m->uq_ph != 3 && m->uq_ph != 8) || m->uq_with != i) { cut_undo(p); p->angle = 0; pup_drop(p, 0, -80); } }
        if (p->set == SET_VERITYM && p->uq != UQ_MONSTER && !p->dead && !p->rb_on && on_ground(p) && (p->st == ST_STAND || p->st == ST_WALK || p->st == ST_SIT)) { set_look(p, SET_VERITY); say(p, L"Hm? Nothing happened!", 50); }
    }
    static unsigned face; Pet *r = &g_pets[WHO_RUDOLPH];                  /* Rudolph makes another face now and then */
    if (r->alive && g_tick > face) { face = g_tick + (unsigned)(rnd(6, 16) * TPS); if (!r->rb_on && !r->uq && !r->dead && !r->limbs && on_ground(r) && (r->st == ST_STAND || r->st == ST_WALK || r->st == ST_SIT || r->st == ST_TALK)) set_look(r, r->set == SET_RUDOLPH ? SET_RUDOLPHB : SET_RUDOLPH); }
    Pet *k = &g_pets[WHO_AKA]; if (!k->alive || k->set != SET_AKA99RED) mad = 0; else if (!mad) mad = g_tick + (unsigned)(rnd(60, 150) * TPS); else if (g_tick > mad && uq_free(k)) { uq_begin(k, UQ_RED); say(k, L"ok ok calming down", 45); mad = 0; }
}
