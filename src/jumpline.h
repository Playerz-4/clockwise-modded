/* Jumpline: she jumps. On the spot and along the floor (UQ_JUMPS), off people's heads (PUP_HOP in tricks.h, jp_off at the end of it),
 * off the sides of the screen (PUP_WALL), and she asks Trey, Burrito and 99aka69 whether they wishlisted (GX_WISH in gangs.h).
 * And RFM, who reviews music. Included by uniques.h. */
static struct { Window w; int bot, kicks, side; double x, y; unsigned next; } g_jp;
static const wchar_t *jp_line(void)
{
    static const wchar_t *const W[] = { L"Jumping on my line", L"Jumping on my line", L"Jumping on my line", L"jump jump jump", L"boing", L"you can do this in jumpline too" };
    return W[rnd(0, 5)];
}
/* one tick of jumping up and down: `every` ticks a jump, `high` grid units. 1: just landed */
static int jp_bounce(Pet *p, int t, int every, double high)
{
    int q = t % every, down = 3; double u = (q - down) / (double)(every - down);
    p->frame = q < down ? F_LAND : u < 0.55 ? F_POP : F_FALL0;
    p->hop = q < down ? 0 : -4 * u * (1 - u) * high * p->s;
    return q == 0;
}
static int jumps_step(Pet *p, int t, double l, double r)
{
    enum { N = 9, EVERY = 17 };
    int k = t / EVERY;
    if (t == 1) p->uq_ph = rnd(0, 99) < 65 ? rnd(1, 4) : 0;                          /* at which jump she says it */
    if (k >= N) { p->hop = 0; p->frame = F_STAND; return 0; }
    if (jp_bounce(p, t, EVERY, 26 + 7 * (k < 5 ? k : N - 1 - k)) && k && k == p->uq_ph) say(p, p->who == WHO_JUMPLINE ? jp_line() : L"boing", 55);
    if (p->hop < 0) {
        double x = p->px + p->facing * 3.2 * p->s;
        if (x < l || x > r) p->facing = -p->facing; else p->px = x;
    }
    return 1;
}
/* flies on from where she is to (x, y) on what is there, and lands on her feet */
static void jp_land_on(Pet *p, double x, double y, Window w, int bot)
{
    if (p->st != ST_BRIDGE) pup_begin(p, PUP_WALL);
    p->pup = PUP_WALL; p->from_x = p->px; p->from_y = p->py; p->pup_t = 0; p->pup_phase = 4;
    p->facing = x < p->px ? -1 : 1; g_jp.x = x; g_jp.y = y; g_jp.w = w; g_jp.bot = bot;
}
static int jp_off(Pet *p, Pet *o)                       /* off somebody's head */
{
    double L = p->work_l + half_w(p), R = p->work_r - half_w(p), d = rnd(130, 230) * p->s;
    if (o->plat) { L = fmax(L, o->plat_x0 + 25 * p->s); R = fmin(R, o->plat_x1 - 25 * p->s); }
    if (R - L < 60 * p->s || !on_ground(o)) return 0;
    double x = o->px + p->facing * d; if (x < L || x > R) x = o->px - p->facing * d;
    g_jp.kicks = 0; jp_land_on(p, clampd(x, L, R), o->py + frame_low(o, o->frame) - frame_low(p, F_STAND), o->plat, o->plat_bot);
    say(p, rnd(0, 1) ? L"Jumping on my line" : L"thanks for the head", 45);
    return 1;
}
static int start_wall(Pet *p)                           /* up the nearer side of the screen and off it again */
{
    if (!sc_free(p) || p->uq || p->st == ST_SIT || p->plat) return 0;
    int side = p->px - p->work_l < p->work_r - p->px ? -1 : 1; double wall = side < 0 ? p->work_l + half_w(p) : p->work_r - half_w(p);
    if (fabs(wall - p->px) > 900 * p->s || p->work_r - p->work_l < 500 * p->s || p->work_b - p->work_t < stand_height(p) * 3) return 0;
    pup_begin(p, PUP_WALL); g_jp.side = side; g_jp.kicks = rnd(1, 3); p->facing = side;
    return 1;
}
static void wall_tick(Pet *p)
{
    int t = ++p->pup_t; double wall = g_jp.side < 0 ? p->work_l + half_w(p) : p->work_r - half_w(p), floor_ = p->work_b - frame_low(p, F_STAND);
    if (p->pup_phase == 0) {                            /* a run-up */
        if (!near_walk(p, wall, 330 * p->s)) { if (t > 9 * TPS) pup_drop(p, 0, 0); return; }
        p->from_x = p->px; p->from_y = p->py; p->pup_t = 0; p->pup_phase = 1; p->facing = g_jp.side;
        g_jp.x = wall; g_jp.y = p->py - fmin((150 + rnd(0, 110)) * p->s, max_rise(p));
        if (g_jp.y < p->work_t + stand_height(p)) g_jp.y = p->work_t + stand_height(p);
        return;
    }
    if (p->pup_phase == 1) {                            /* up against it */
        br_fly(p, g_jp.x, g_jp.y, t / 20.0, 20 * p->s); p->frame = F_POP; p->angle = 0;
        if (t >= 20) { p->pup_phase = 2; p->pup_t = 0; }
        return;
    }
    if (p->pup_phase == 2) {                            /* squashed flat on the wall, and off */
        p->frame = F_LAND;
        if (t < 5) return;
        g_jp.kicks--; say(p, rnd(0, 2) ? L"Jumping on my line" : L"off the wall!", 40);
        jp_land_on(p, wall - g_jp.side * rnd(200, 320) * p->s, floor_, 0, 0);
        return;
    }
    if (p->pup_phase == 4) {
        br_fly(p, g_jp.x, g_jp.y, t / 24.0, 80 * p->s); p->frame = t < 13 ? F_POP : F_FALL0;
        p->angle = -p->facing * 2 * M_PI * clampd(t / 22.0, 0, 1); if (t >= 22) p->angle = 0;        /* head over heels */
        if (t >= 24) { p->pup_phase = 5; p->pup_t = 0; }
        return;
    }
    p->frame = F_LAND; p->angle = 0;
    if (t < 5) return;
    if (g_jp.kicks > 0) { p->pup_phase = 0; p->pup_t = 0; p->facing = g_jp.side; return; }
    p->pup = PUP_NONE; attach_plat(p, g_jp.w, g_jp.bot);
    if (g_jp.w && !p->plat) { pup_drop(p, 0, 0); return; }                              /* the window went away under her */
    p->frame = F_STAND; p->py = ground_y(p) - frame_low(p, F_STAND); set_state(p, ST_STAND, rnd(30, 70));
}
/* somebody she can ask: on the same thing as she is, not too far */
static int jp_jump(Pet *p)
{
    int r = rnd(0, 99);
    if (r < 30 && start_headhop(p)) return 1;
    if (r < 60 && start_wall(p)) return 1;
    if (r < 72 && try_wallbounce(p)) return 1;
    if (!uq_free(p)) return 0;
    uq_begin(p, UQ_JUMPS); return 1;
}
static int jp_wish(Pet *p)
{
    if (!uq_free(p) || wish_target(p) < 0 || !start_gang(GX_WISH, p->who)) return 0;
    say(p, L"hey", 25); return 1;
}
/* RFM hears everything: somebody near plays a song, and gets a review */
static void rfm_tick(void)
{
    static unsigned next; Pet *p = &g_pets[WHO_RFM];
    if (!p->alive || p->dead || g_tick < next || g_tick % 20 || p->b_life > 0 || p->partner >= 0 || p->uq || (p->st != ST_STAND && p->st != ST_WALK && p->st != ST_SIT)) return;
    for (int i = 0; i < WHO_COUNT; i++) {
        Pet *o = &g_pets[i];
        if (o == p || !o->alive || (o->uq != UQ_IPOD && o->uq != UQ_PJSK && o->uq != GX_BAND && o->uq != GX_KARAOKE) || (o->uq == GX_BAND || o->uq == GX_KARAOKE ? g_ga.phase && g_ga.t < 2 * TPS : o->uq_t < 2 * TPS) || fabs(o->px - p->px) > 600 * p->s || fabs(o->py - p->py) > 260 * p->s) continue;
        next = g_tick + 30 * TPS; if (p->st != ST_SIT) p->facing = o->px < p->px ? -1 : 1;
        say(p, horrible(), 75); return;
    }
}
static void jumpline_tick(void)
{
    rfm_tick();
    Pet *p = &g_pets[WHO_JUMPLINE];
    if (!p->alive) { g_jp.next = 0; return; }
    if (p->st == ST_BRIDGE && p->pup == PUP_WALL) { wall_tick(p); return; }
    if (g_uq_hold_random || g_gun || g_tick < g_jp.next) return;
    int first = !g_jp.next; g_jp.next = g_tick + (unsigned)(rnd(4, 10) * TPS);
    if (!first && uq_free(p) && p->b_life <= 0) jp_jump(p);
}
