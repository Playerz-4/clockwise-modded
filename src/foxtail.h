/* Cici's tail is a limb of its own: a chain of joints that hangs from her hips in the world, with weight and drag. While she is well she holds it up
 * and wags it by herself (more when she is happy, all fluffed up when she is scared); limp, thrown or upside down it just goes along. The mouse
 * pushes it, and she notices when somebody touches it. Drawn behind her into her own picture. Included by core.h, after the bodies. */
enum { FT_N = 9 };                                      /* joints after the root */
static struct { int on, wag, rest, held; unsigned shown, cd, touch; double s, x[FT_N + 1], y[FT_N + 1], ox[FT_N + 1], oy[FT_N + 1], rx, ry, ph, amp, puff; int fi; } g_fts[WHO_COUNT];      /* x, y: in the world. There is only one tail */
static int g_ft_i;                                      /* whose: has_tail picks it (there can be a second Cici, see copy_of) */
#define g_ft g_fts[g_ft_i]
static const double FT_REST[FT_N] = { 28, 50, 66, 70, 58, 34, 8, -18, -40 };      /* standing: degrees below straight back, away from the root */
static const wchar_t *const FT_TOUCH[] = { L"eep!! my tail!! >_<", L"hey!! thats my TAIL :<", L"careful its fluffy!! :3", L"nyaa- i mean. HEY", L"tail is for looking not touching!!", L"hehe that tickles :3", L"did you just boop my tail", L"its soft right :3" },
    *const FT_PULL[] = { L"NOT THE TAIL NOT THE TAIL", L"OW OW OW let go of my tail ;-;", L"thats ATTACHED!!", L"my tail is not a handle >_<" }, *const FT_RUB[] = { L"hehehe okay thats nice :3", L"brushies!! :3", L"mmm fluffy tail pets", L"dont stop :3" };
static int has_tail(const Pet *p) { if (who_orig(p->who) != WHO_CICI) return 0; g_ft_i = p->who; return p->alive && p->set == SET_CICI && !p->halved; }
static double ft_wide(double u)                         /* how thick it is, in grid units */
{
    static const double K[8][2] = { { 0, 3.2 }, { 0.12, 5.6 }, { 0.30, 10 }, { 0.48, 12.2 }, { 0.64, 11.6 }, { 0.80, 7.6 }, { 0.92, 3.8 }, { 1, 0.4 } };
    if (u <= 0) return K[0][1]; for (int i = 1; i < 8; i++) if (u <= K[i][0]) { double q = (u - K[i - 1][0]) / (K[i][0] - K[i - 1][0]); q = q * q * (3 - 2 * q) * 0.5 + q * 0.5; return K[i - 1][1] + (K[i][1] - K[i - 1][1]) * q; } return 0.4;
}
/* where it grows, in the world, and her own up (ux, uy) */
static void ft_root(Pet *p, double *x, double *y, double *ux, double *uy, int *fi)
{
    double k = 0.1 * p->s, hx, hy, nx, ny; int limp = p->limbs && p->rb_on; *fi = limp ? p->rb_fi & 1 : p->facing > 0; int fr = limp ? limb_pose_frame(p) : p->rb_on ? p->rb_frame : p->frame;
    const short (*j)[2] = FS(p)->joint[*fi][TBL(fr)]; float a = (float)(j[J_P][0] * k), b = (float)(j[J_P][1] * k), c = (float)(j[J_N][0] * k), d = (float)(j[J_N][1] * k); if (!limp) { posed_pt(p, *fi, fr, 1, &a, &b); posed_pt(p, *fi, fr, 1, &c, &d); }
    double vx = c - a, vy = d - b, l = hypot(vx, vy); if (l < 1e-6) { vx = 0; vy = -1; l = 1; } vx /= l; vy /= l; double back = *fi ? -1 : 1, X = a - vy * back * 5 * p->s + vx * 4 * p->s, Y = b + vx * back * 5 * p->s + vy * 4 * p->s;
    if (limp) { int part = p->cut && p->bidx[L_LEG_NEAR] >= 0 ? L_LEG_NEAR : L_TORSO; body_point(p, part, X, Y, x, y); body_point(p, part, a, b, &hx, &hy); body_point(p, part, c, d, &nx, &ny); }
    else { sprite_to_world(p, X, Y, x, y); sprite_to_world(p, a, b, &hx, &hy); sprite_to_world(p, c, d, &nx, &ny); }
    l = hypot(nx - hx, ny - hy); *ux = l > 1e-6 ? (nx - hx) / l : 0; *uy = l > 1e-6 ? (ny - hy) / l : -1;
}
static int ft_on(Pet *p, double x, double y)            /* is that on her tail? the joint, or 0 */
{
    if (!has_tail(p) || !g_ft.on) return 0; int best = 0; double bd = 1e18;
    for (int i = 2; i <= FT_N; i++) { double d = hypot(x - g_ft.x[i], y - g_ft.y[i]) - ft_wide((double)i / FT_N) * p->s; if (d < bd) { bd = d; best = i; } } if (bd >= 1.5 * p->s) return 0;
    double hx, hy; head_center(p, &hx, &hy); (void)hy; double ux, uy, rx, ry; int fi; ft_root(p, &rx, &ry, &ux, &uy, &fi);      /* the part that is in front of her body belongs to the body */
    double back = fi ? -1 : 1, off = ((x - rx) * -uy + (y - ry) * ux) * back; return off > 5 * p->s || p->limbs ? best : 0;
}
static void ft_flick(Pet *p, double x, double y, double k)      /* it jumps away from there */
{
    for (int i = 2; i <= FT_N; i++) { double dx = g_ft.x[i] - x, dy = g_ft.y[i] - y, d = hypot(dx, dy) + 1; g_ft.ox[i] -= dx / d * k * p->s * i / FT_N; g_ft.oy[i] -= (dy / d - 0.9) * k * p->s * i / FT_N; } g_ft.puff = 1; g_ft.touch = g_tick + TPS;
}
/* clicked there: 1 = that was the tail, and she has said so */
static int tail_poke(Pet *p)
{
    if (!ft_on(p, p->down_x, p->down_y)) return 0;
    ft_flick(p, p->down_x, p->down_y, 7); if (p->st == ST_SIT && p->sit_sleep) p->sit_sleep = 0;
    say(p, FT_TOUCH[rand() % 8], 65); if (p->st == ST_STAND || p->st == ST_WALK || p->st == ST_SIT) { if (!p->uq && p->partner < 0) set_state(p, ST_SURPRISE, 24); } g_ft.cd = g_tick + 4 * TPS; return 1;
}
static void tail_grab(Pet *p) { if (has_tail(p)) g_ft.held = 0; if (has_tail(p) && (g_ft.held = ft_on(p, p->down_x, p->down_y))) { g_ft.puff = 1; say(p, FT_PULL[rand() % 4], 70); g_ft.cd = g_tick + 6 * TPS; } }
/* the mouse goes over it: stroking it is nice */
static int tail_rub(Pet *p, int cx, int cy)
{
    if (!ft_on(p, cx, cy)) return 0; int d = abs(cx - p->rub_x) + abs(cy - p->rub_y); if (p->rub_idle > 12) { p->rub_dist = 0; d = 0; } p->rub_dist += d; p->rub_x = cx; p->rub_y = cy; p->rub_idle = 0;
    if (p->rub_dist > 110 * p->s) { p->rub_dist = 0; g_ft.wag = 3 * TPS; if (g_tick >= g_ft.cd && !p->uq && !p->dead && !(p->st == ST_SIT && p->sit_sleep)) { say(p, FT_RUB[rand() % 4], 60); g_ft.cd = g_tick + 6 * TPS; } } return 1;
}
static void tail_tick(Pet *p)
{
    if (!has_tail(p)) { if (who_orig(p->who) == WHO_CICI) g_ft.on = 0; return; }
    double rx, ry, ux, uy, S = p->s, dt = FRAME_DT / 2, seg = 6.3 * S; int fi; if (dt <= 0) return; ft_root(p, &rx, &ry, &ux, &uy, &fi); double back = fi ? -1 : 1;
    if (!g_ft.on || g_ft.s != p->s) { memset(&g_ft, 0, sizeof g_ft); g_ft.on = 1; g_ft.s = p->s; for (int i = 0; i <= FT_N; i++) { g_ft.x[i] = g_ft.ox[i] = rx + back * i * seg * 0.7; g_ft.y[i] = g_ft.oy[i] = ry + i * seg * 0.5; } g_ft.rx = rx; g_ft.ry = ry; }
    double jx = rx - g_ft.rx, jy = ry - g_ft.ry; if (hypot(jx, jy) > 200 * S) for (int i = 0; i <= FT_N; i++) { g_ft.x[i] += jx; g_ft.ox[i] += jx; g_ft.y[i] += jy; g_ft.oy[i] += jy; }      /* (put somewhere else) */
    /* what she feels like */
    int limp = p->dead || (p->rb_on && p->st != ST_DRAG) || p->cut, sleep = p->st == ST_SIT && p->sit_sleep, sit = p->st == ST_SIT || p->frame == F_SIT, scared = !p->dead && (p->fright > 0 || p->frame == F_SURPRISED || g_tick < g_ft.touch), happy = p->st == ST_PET || p->st == ST_HUG || p->frame == F_PET0 || p->frame == F_PET1;
    if (--g_ft.rest <= 0) { g_ft.rest = rnd(150, 420); if (!limp && !sleep) g_ft.wag = rnd(60, 170); } if (g_ft.wag > 0) g_ft.wag--;
    double want = p->dead ? 0 : happy ? 26 : p->st == ST_DRAG ? 20 : p->b_life > 0 ? 15 : p->st == ST_WALK ? 11 : g_ft.wag > 0 ? 17 : sleep ? 2 : 0, speed = happy ? 17 : p->st == ST_DRAG ? 13 : sleep ? 1.6 : 9;
    g_ft.amp += (want - g_ft.amp) * 0.06; if (g_ft.amp < 0.4 && want == 0) g_ft.amp = 0; g_ft.ph += speed * FRAME_DT; g_ft.puff += ((scared ? 1 : 0) - g_ft.puff) * (scared ? 0.35 : 0.04); if (g_ft.puff < 0.01) g_ft.puff = 0;
    double grip = limp ? 0.004 : sleep ? 0.04 : 0.07, air = limp ? 0.985 : 0.69,      /* (less, and every joint makes the shaking of the one before it bigger) */
         fl = ground_y(p);
    int cx, cy; pointer_pos(&cx, &cy); if (!p->dragging) g_ft.held = 0;
    for (int sub = 0; sub < 2; sub++) {
        double q = (sub + 1) * 0.5, X = g_ft.rx + jx * q, Y = g_ft.ry + jy * q; if (hypot(jx, jy) > 200 * S) { X = rx; Y = ry; }
        g_ft.x[0] = g_ft.ox[0] = X; g_ft.y[0] = g_ft.oy[0] = Y;
        for (int i = 1; i <= FT_N; i++) {
            double vx = (g_ft.x[i] - g_ft.ox[i]) * air, vy = (g_ft.y[i] - g_ft.oy[i]) * air, vm = 26 * S, v = hypot(vx, vy); if (v > vm) { vx *= vm / v; vy *= vm / v; }
            g_ft.ox[i] = g_ft.x[i]; g_ft.oy[i] = g_ft.y[i]; g_ft.x[i] += vx; g_ft.y[i] += vy + (limp ? 1500 : 260) * S * dt * dt;      /* (well, she carries most of its weight) */
            /* where she would like it: "back" and "down" as her body has them */
            double a = sit ? (i < 4 ? 14 : i < 7 ? -8 : -34) : FT_REST[i - 1]; if (sleep) a = 8 - i * 2; if (g_ft.puff > 0) a -= g_ft.puff * (30 + 6 * i); a += g_ft.amp * sin(g_ft.ph - i * 0.55) * (0.35 + 0.9 * i / FT_N); a *= M_PI / 180;
            double bx = -uy * back, by = ux * back, tx = g_ft.x[i - 1] + (bx * cos(a) - ux * sin(a)) * seg, ty = g_ft.y[i - 1] + (by * cos(a) - uy * sin(a)) * seg, k = grip * (1.25 - 0.6 * i / FT_N);
            g_ft.x[i] += (tx - g_ft.x[i]) * k; g_ft.y[i] += (ty - g_ft.y[i]) * k;
            if (!p->pressed && !p->dragging) { double dx = g_ft.x[i] - cx, dy = g_ft.y[i] - cy, d = hypot(dx, dy), r = (ft_wide((double)i / FT_N) * 0.7 + 3) * S; if (d < r && d > 0.01) { double m = (r - d) * 0.12; g_ft.x[i] += dx / d * m; g_ft.y[i] += dy / d * m; } }
            if (g_ft.held && i <= g_ft.held) { double w = (double)i / g_ft.held; g_ft.x[i] += (X + (cx - X) * w - g_ft.x[i]) * 0.5; g_ft.y[i] += (Y + (cy - Y) * w - g_ft.y[i]) * 0.5; }
            /* one after another: as long as it is, and no sharp kinks */
            double dx = g_ft.x[i] - g_ft.x[i - 1], dy = g_ft.y[i] - g_ft.y[i - 1], d = hypot(dx, dy), L = seg; if (d < 1e-6) { dx = back; dy = 0; d = 1; } if (g_ft.held && i <= g_ft.held) L = clampd(hypot(cx - X, cy - Y) / g_ft.held, seg * 0.6, seg * 1.35);
            double px = i > 1 ? g_ft.x[i - 1] - g_ft.x[i - 2] : bx * 0.8 - ux * 0.6, py = i > 1 ? g_ft.y[i - 1] - g_ft.y[i - 2] : by * 0.8 - uy * 0.6, th = wrap_pi(atan2(dy, dx) - atan2(py, px)), lim = i == 1 ? 1.5 : 0.62;
            if (fabs(th) > lim) { double na = atan2(py, px) + (th < 0 ? -lim : lim); dx = cos(na); dy = sin(na); d = 1; }
            double ex = g_ft.x[i], ey = g_ft.y[i], keep = limp ? 0 : 0.85; g_ft.x[i] = g_ft.x[i - 1] + dx / d * L; g_ft.y[i] = g_ft.y[i - 1] + dy / d * L; g_ft.ox[i] += (g_ft.x[i] - ex) * keep; g_ft.oy[i] += (g_ft.y[i] - ey) * keep;      /* (what only keeps it together gives it no speed: that made it tremble) */
            double low = fl - ft_wide((double)i / FT_N) * 0.72 * S; if (g_ft.y[i] > low && Y < fl) { double h = low - g_ft.y[i - 1], side = g_ft.x[i] < g_ft.x[i - 1] ? -1 : 1; if (fabs(h) < L) { g_ft.y[i] = low; g_ft.x[i] = g_ft.x[i - 1] + side * sqrt(L * L - h * h); } g_ft.oy[i] = g_ft.y[i]; g_ft.ox[i] += (g_ft.x[i] - g_ft.ox[i]) * 0.25; }      /* it lies on the floor */
        }
    }
    g_ft.rx = rx; g_ft.ry = ry; g_ft.fi = fi;
    unsigned key = (unsigned)lround(g_ft.puff * 16); for (int i = 2; i <= FT_N; i++) key = key * 31u + (unsigned)(int)lround((g_ft.x[i] - rx) * 1.6) * 7u + (unsigned)(int)lround((g_ft.y[i] - ry) * 1.6); if (key != g_ft.shown) { g_ft.shown = key; p->gen++; }
}
static uint32_t ft_over(uint32_t top, uint32_t D) { unsigned ia = 255 - (top >> 24); uint32_t o = 0; for (int k = 0; k < 32; k += 8) { unsigned v = (top >> k & 255) + ((D >> k & 255) * ia + 127) / 255; o |= (uint32_t)(v > 255 ? 255 : v) << k; } return o; }
/* behind whatever is in the picture. The root is at (x0, y0) there, and the picture is turned by ang against the world. note: what does not fit is reported (out_of) */
static void tail_draw(Pet *p, uint32_t *dst, int W, int H, const int clip[4], double x0, double y0, double ang, int note)
{
    enum { M = 36 }; double px[M + 1], py[M + 1], S = p->s, c = cos(ang), sn = sin(ang), nx[FT_N + 1], ny[FT_N + 1], len = 6.3 * S * FT_N, ol = 1.35 * S, fat = 1 + 0.32 * g_ft.puff; if (ol < 0.9) ol = 0.9;
    for (int i = 0; i <= FT_N; i++) { double dx = g_ft.x[i] - g_ft.x[0], dy = g_ft.y[i] - g_ft.y[0]; nx[i] = x0 + dx * c - dy * sn; ny[i] = y0 + dx * sn + dy * c; }
    double mnx = 1e9, mny = 1e9, mxx = -1e9, mxy = -1e9, fatq[M + 1];
    for (int k = 0; k <= M; k++) {                      /* a smooth line through the joints */
        double f = (double)k / M * FT_N; int i = (int)f; if (i >= FT_N) i = FT_N - 1; double t = f - i; int a = i > 0 ? i - 1 : 0, b = i + 2 > FT_N ? FT_N : i + 2;
        #define FT_CR(v) (0.5 * (2 * v[i] + (v[i + 1] - v[a]) * t + (2 * v[a] - 5 * v[i] + 4 * v[i + 1] - v[b]) * t * t + (3 * v[i] - v[a] - 3 * v[i + 1] + v[b]) * t * t * t))
        px[k] = FT_CR(nx); py[k] = FT_CR(ny); double fw = ft_wide((double)k / M), r = fw * fat * 1.2 * S + ol + 4; fatq[k] = fw * S * 4; mnx = fmin(mnx, px[k] - r); mxx = fmax(mxx, px[k] + r); mny = fmin(mny, py[k] - r); mxy = fmax(mxy, py[k] + r);
    }
    if (note) { out_of((int)mnx, (int)mny, W, H); out_of((int)mxx, (int)mxy, W, H); }
    int xa = (int)fmax(clip[0], mnx), xb = (int)fmin(clip[2] - 1, mxx), ya = (int)fmax(clip[1], mny), yb = (int)fmin(clip[3] - 1, mxy), left = g_ft.fi ? -1 : 1;
    for (int Y = ya; Y <= yb; Y++) for (int X = xa; X <= xb; X++) {
        uint32_t *o = &dst[(size_t)Y * W + X], D = *o; if (D >> 24 > 250) continue; double qx = X + 0.5, qy = Y + 0.5, bd = 1e18; int bi = 0;
        for (int i = 0; i <= M; i += 3) { double d = (qx - px[i]) * (qx - px[i]) + (qy - py[i]) * (qy - py[i]) - fatq[i]; if (d < bd) { bd = d; bi = i; } } if (bd > 420 * S * S * fat * fat) continue;
        for (int i = bi > 2 ? bi - 2 : 0, e = bi + 2 < M ? bi + 2 : M; i <= e; i++) { double d = (qx - px[i]) * (qx - px[i]) + (qy - py[i]) * (qy - py[i]) - fatq[i]; if (d < bd) { bd = d; bi = i; } }      /* (the thick part wins in a bend) */
        int i0 = bi > 0 ? bi - 1 : 0, i1 = bi < M ? bi + 1 : M; double tx = px[i1] - px[i0], ty = py[i1] - py[i0], tl = hypot(tx, ty); if (tl < 1e-6) continue; tx /= tl; ty /= tl;
        double al = (qx - px[bi]) * tx + (qy - py[bi]) * ty, off = (-(qx - px[bi]) * ty + (qy - py[bi]) * tx) * left, u = (double)bi / M + al / len; if (u < -0.04) continue; double uu = clampd(u, 0, 1);
        /* flicks of fur along both edges, pointing to the tip */
        double fl = uu * 5.4 + (off > 0 ? 0.45 : 0), fr = fl - floor(fl), fur = uu > 0.16 && uu < 0.86 ? (fr < 0.8 ? fr / 0.8 : (1 - fr) / 0.2) * 2.5 - 0.7 : 0, w = (ft_wide(uu) * fat + fur * (1 + g_ft.puff * 0.8)) * S, d = fabs(off) - w; if (u > 1) d = hypot(fabs(off), (u - 1) * len) - 0.4 * S; else d *= uu > 0.7 ? 0.86 : 0.94;
        double body = clampd(0.5 - d, 0, 1), edge = clampd(0.5 - (d - ol), 0, 1), glow = clampd((2.4 + ol - d) / 2, 0, 1) * 0.40; if (edge <= 0 && glow <= 0.01) continue;
        double v = off / (w + 0.01), z = fabs(fmod(v * 2.3 + 7.2, 1) * 2 - 1), z2 = fabs(fmod(v * 1.6 + 5.1, 1) * 2 - 1), white = clampd((uu - (0.40 + 0.17 * z)) * len * 0.8 + 0.5, 0, 1), brown = clampd((uu - (0.80 + 0.07 * z2)) * len * 0.8 + 0.5, 0, 1);
        uint32_t org = ear_mix(0xffffca5cu, 0xffe3a63cu, clampd((v - 0.35) * 1.6, 0, 0.75)), wh = ear_mix(0xffffffffu, 0xffd3d0dcu, clampd((v - 0.30) * 1.5, 0, 0.85)), br = ear_mix(0xff7d4524u, 0xff5c3018u, clampd(v * 1.4, 0, 1));
        double st = fabs(v + 0.28 - 0.1 * sin(uu * 9)), s2 = fabs(v - 0.22 - 0.12 * sin(uu * 8 + 1)); double hair = clampd((0.75 * S - fmin(st, s2) * w) / (0.5 * S) , 0, 1) * (sin(uu * 21 + (st < s2 ? 0 : 2)) > 0.15);
        org = ear_mix(org, 0xffd9962fu, hair * 0.7); wh = ear_mix(wh, 0xffc4c0cfu, hair * 0.7); uint32_t col = ear_mix(ear_mix(org, wh, white), br, brown); col = ear_mix(col, 0xff0b0a0cu, 1 - body);
        double A = edge, g = glow * (1 - A); uint32_t t = (uint32_t)((A + g) * 255 + 0.5) << 24; static const int GL[3] = { 206, 222, 236 }; for (int k = 0; k < 24; k += 8) { double q = (col >> k & 255) * A + GL[k / 8] * g; t |= (uint32_t)(q + 0.5) << k; }
        if (t >> 24 > 255) t = 0xffffffffu; *o = D >> 24 < 118 ? (A > 0.02 ? ft_over(t, D) : ft_over(D, t)) : ft_over(D, t);      /* (her pale glow does not lie on the tail) */
    }
}
