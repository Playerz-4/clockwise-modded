/* A sofa for watching something together: up to five who are on the same floor walk over, it pops up, they sit down on it and stay until somebody
 * puts it away. Everybody paints the piece they sit on, behind themselves (and the empty places next to it), so the windows of the pets can lie in
 * any order. Whoever is picked up or knocked off is simply gone; the others go on watching. What they say comes from ai.h. */
#define UQ_SOFA 48
#define SOFA_N 5
#define SOFA_W 62.0                                     /* one place */
#define SOFA_UP 15.0                                    /* how high they sit (the pictures end 16 below the feet) */
static struct { int on, n, m[SOFA_N], phase, t, look; double cx, s; } g_sofa;        /* phase 0 walking there, 1 it is there, 2 getting up. m: who sits where, -1 empty */
static double sofa_x(int i) { return g_sofa.cx + (i - (g_sofa.n - 1) * 0.5) * SOFA_W * g_sofa.s; }
static int sofa_at(Pet *p) { for (int i = 0; g_sofa.on && i < g_sofa.n; i++) if (g_sofa.m[i] == p->who && p->uq == UQ_SOFA) return i; return -1; }
static int sofa_left(void) { int k = 0; for (int i = 0; g_sofa.on && i < g_sofa.n; i++) k += g_sofa.m[i] >= 0; return k; }
static void sofa_away(void) { if (g_sofa.on && g_sofa.phase < 2) { g_sofa.phase = 2; g_sofa.t = 0; } }
static int sofa_start(Pet *lead)
{
    if (g_sofa.on || !uq_free(lead)) return 0;
    double l, r; int el, er; walk_bounds(lead, &l, &r, &el, &er);
    int who[SOFA_N] = { lead->who }, n = 1, room = (int)((r - l) / (SOFA_W * lead->s)) + 1; if (room > SOFA_N) room = SOFA_N;
    while (n < room) {                                  /* the nearest others */
        int best = -1;
        for (int i = 0; i < WHO_COUNT; i++) {
            Pet *o = &g_pets[i]; int used = 0; for (int k = 0; k < n; k++) used |= who[k] == i;
            if (!used && uq_free(o) && !on_task(o) && o->plat == lead->plat && o->plat_bot == lead->plat_bot && fabs(o->py - lead->py) < 4 && o->px >= l - 2 && o->px <= r + 2 && (best < 0 || fabs(o->px - lead->px) < fabs(g_pets[best].px - lead->px))) best = i;
        }
        if (best < 0) break;
        who[n++] = best;
    }
    for (int i = 1; i < n; i++) for (int k = i; k > 0 && g_pets[who[k]].px < g_pets[who[k - 1]].px; k--) { int t = who[k]; who[k] = who[k - 1]; who[k - 1] = t; }
    memset(&g_sofa, 0, sizeof g_sofa); g_sofa.on = 1; g_sofa.n = n; g_sofa.s = lead->s;
    double sum = 0, half = (n - 1) * 0.5 * SOFA_W * lead->s; for (int i = 0; i < n; i++) sum += g_pets[who[i]].px;
    g_sofa.cx = l + half < r - half ? clampd(sum / n, l + half, r - half) : (l + r) / 2;
    for (int i = 0; i < n; i++) { g_sofa.m[i] = who[i]; end_inter(&g_pets[who[i]]); uq_begin(&g_pets[who[i]], UQ_SOFA); }
    return n;
}
static void sofa_tick(void)
{
    if (!g_sofa.on) return;
    int left = 0; Pet *any = NULL;
    for (int i = 0; i < g_sofa.n; i++) if (g_sofa.m[i] >= 0) { Pet *p = &g_pets[g_sofa.m[i]]; if (!p->alive || p->dead || p->uq != UQ_SOFA) g_sofa.m[i] = -1; else { left++; any = p; } }
    if (!left) { g_sofa.on = 0; return; }
    g_sofa.t++;
    if (!g_sofa.phase) {
        int here = 1; for (int i = 0; i < g_sofa.n; i++) if (g_sofa.m[i] >= 0) here &= fabs(g_pets[g_sofa.m[i]].px - sofa_x(i)) < 2;
        if (here || g_sofa.t > 12 * TPS) {
            for (int i = 0; i < g_sofa.n; i++) if (g_sofa.m[i] >= 0 && fabs(g_pets[g_sofa.m[i]].px - sofa_x(i)) >= 2) { uq_end(&g_pets[g_sofa.m[i]]); g_sofa.m[i] = -1; }        /* never got there */
            g_sofa.phase = 1; g_sofa.t = 0;
        }
    }
    if (any) for (int i = 0; i < g_sofa.n; i++) if (g_sofa.m[i] >= 0 && g_pets[g_sofa.m[i]].plat != any->plat) { uq_end(&g_pets[g_sofa.m[i]]); g_sofa.m[i] = -1; }
}
static int sofa_sits(void) { return g_sofa.on && g_sofa.phase == 1 && g_sofa.t > 2 * TPS; }
static int sofa_step(Pet *p)
{
    int i = sofa_at(p); if (i < 0) return 0;
    double s = p->s, mid = (p->work_l + p->work_r) / 2;
    if (!g_sofa.phase) { p->hop = 0; if (ev_walk(p, sofa_x(i), ev_speed(p))) { p->frame = F_STAND; p->facing = p->px > mid ? -1 : 1; } return 1; }
    p->facing = p->px > mid ? -1 : 1;                    /* (so they look towards the middle of the screen) */
    if (g_sofa.phase == 1) {
        double u = (g_sofa.t / (double)TPS - 0.45 - i * 0.09) / 0.4;
        if (u < 0) { p->frame = F_STAND; p->hop = 0; }
        else if (u < 1) { p->frame = F_FALL0; p->hop = -(SOFA_UP * u + 34 * sin(u * M_PI)) * s; }
        else {
            int say_ = p->b_life > 0, k = (int)(g_tick + (unsigned)p->who * 37) % (4 * (int)TPS);
            p->frame = k < 4 ? F_SIT_BLINK : F_SIT; p->hop = -(SOFA_UP + (say_ ? fabs(sin(g_tick * 0.35 + i)) * 3 : 0)) * s;       /* whoever talks bounces a little */
        }
        return 1;
    }
    double u = g_sofa.t / (0.4 * TPS); p->hop = u < 1 ? -(SOFA_UP * (1 - u) + 26 * sin(u * M_PI)) * s : 0; p->frame = u < 1 ? F_FALL0 : F_STAND;
    return g_sofa.t < 0.9 * TPS;
}
static void sofa_draw(Pet *p, Pic *c)
{
    int me = sofa_at(p); if (me < 0 || !g_sofa.phase) return;
    double u = g_sofa.phase == 1 ? g_sofa.t / (0.35 * TPS) : 1 - (g_sofa.t - 0.35 * TPS) / (0.35 * TPS), h;
    u = clampd(u, 0, 1); if (u <= 0) return;
    h = g_sofa.phase == 1 && u < 1 ? u * (1 + 0.5 * sin(u * M_PI)) : u;         /* it pops up */
    size_t n = (size_t)c->w * c->h; uint32_t *top = (uint32_t *)malloc(n * 4); if (!top) return;
    memcpy(top, c->px, n * 4); memset(c->px, 0, n * 4);
    Pic q = *c; q.dir = 1; q.oy -= p->hop;                                       /* the floor stays where it is */
    int a = me, b = me; while (b + 1 < g_sofa.n && g_sofa.m[b + 1] < 0) b++;
    int first = 1; for (int i = 0; i < me; i++) if (g_sofa.m[i] >= 0) first = 0;
    if (first) a = 0;
    const uint32_t DARK = 0xff8c2f3cu, MAIN = 0xffb8434fu, LITE = 0xffd0606au, WOOD = 0xff6b4630u;
    double x0 = (sofa_x(a) - p->px) / p->s - SOFA_W / 2, x1 = (sofa_x(b) - p->px) / p->s + SOFA_W / 2, e0 = a == 0 ? 1.5 : 0, e1 = b == g_sofa.n - 1 ? 1.5 : 0;
    pic_fill(&q, x0 - e0, 12 * h - 1.5, x1 - x0 + e0 + e1, 56 * h + 3, INK); pic_fill(&q, x0, 12 * h, x1 - x0, 56 * h, MAIN); pic_fill(&q, x0, 62 * h, x1 - x0, 6 * h, LITE);                /* the back */
    for (int i = a; i <= b; i++) { double x = (sofa_x(i) - p->px) / p->s; if (i > 0) pic_fill(&q, x - SOFA_W / 2, 20 * h, 1.4, 46 * h, DARK); for (int k = -1; k <= 1; k += 2) pic_blob(&q, x + k * 14, 48 * h, x + k * 14, 48 * h, 1.7, DARK); }
    if (a == 0) pic_box(&q, x0 + 2, 0, 6, 6 * h, WOOD);
    if (b == g_sofa.n - 1) pic_box(&q, x1 - 8, 0, 6, 6 * h, WOOD);
    pic_fill(&q, x0 - e0, 4 * h - 1.5, x1 - x0 + e0 + e1, 17 * h + 3, INK); pic_fill(&q, x0, 4 * h, x1 - x0, 6 * h, DARK);                                                                   /* the front and the cushions */
    for (int i = a; i <= b; i++) { double x = (sofa_x(i) - p->px) / p->s; pic_fill(&q, x - SOFA_W / 2 + 0.7, 11 * h, SOFA_W - 1.4, 10 * h, LITE); }
    for (int k = 0; k < 2; k++) if (k ? b == g_sofa.n - 1 : a == 0) {            /* the arms */
        double x = k ? x1 + 3 : x0 - 3; pic_blob(&q, x, 9 * h, x, 36 * h, 8.5, INK); pic_blob(&q, x, 9 * h, x, 36 * h, 7, MAIN); pic_blob(&q, x, 36 * h, x, 36 * h, 4, LITE);
    }
    for (size_t i = 0; i < n; i++) if (top[i] >> 24) {                           /* and in front of it whoever sits there */
        unsigned al = top[i] >> 24; uint32_t d = c->px[i], o = 0;
        if (al == 255 || !d) { c->px[i] = top[i]; continue; }
        for (int k = 0; k < 32; k += 8) { unsigned v = (top[i] >> k & 255) + ((d >> k & 255) * (255 - al) + 127) / 255; o |= (v > 255 ? 255 : v) << k; }
        c->px[i] = o;
    }
    free(top);
}
