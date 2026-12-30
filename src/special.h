/* "Circuit, shoot everyone", "Kai, take Rock and Mina flying": a character's own move, on the ones that were asked for, one after another.
 * The moves themselves are in gangs.h, uniques.h and wings.h; g_sp_at tells them whom. Used by the Pet AI. */
#pragma once
enum { SPK_OWN, SPK_SHOOT, SPK_YAMS, SPK_LAPTOP, SPK_TABLET, SPK_BOOK, SPK_SWIRL, SPK_GRAB, SPK_LASER, SPK_FLY };        /* the ones after OWN need somebody */
static struct { int on, who, n, m[WHO_COUNT], i, t, tries, busy, got, total; } g_sp;
static int sp_kind(Pet *p)
{
    if (p->who == WHO_KAI) return SPK_FLY;
    if (p->who == WHO_TREY) return SPK_LASER;
    if (p->who == WHO_ELENA) return SPK_TABLET;
    int a = p->who >= WHO_CUSTOM0 ? g_cust[p->who - WHO_CUSTOM0].action : p->who == WHO_CIRCUIT ? UQ_SHOTGUN : p->who == WHO_CCW ? UQ_FAST : p->who == WHO_ROCK ? UQ_REBOOT : p->who == WHO_SETH ? UQ_BOOK : p->who == WHO_WEBSIM ? UQ_SWIRL : p->who == WHO_VERITY ? UQ_MONSTER : 0;
    return a == UQ_SHOTGUN ? SPK_SHOOT : a == UQ_FAST ? SPK_YAMS : a == UQ_REBOOT ? SPK_LAPTOP : a == UQ_PJSK ? SPK_TABLET : a == UQ_BOOK ? SPK_BOOK : a == UQ_SWIRL ? SPK_SWIRL : a == UQ_MONSTER ? SPK_GRAB : SPK_OWN;
}
static void sp_stop(void) { g_sp.on = 0; g_sp_at = -1; }
/* m: whom, n of them (none: by himself, or somebody nearby if it takes somebody) */
static int sp_start(Pet *p, const int *m, int n)
{
    if (!p->alive || p->dead) return 0;
    memset(&g_sp, 0, sizeof g_sp); g_sp_at = -1; g_sp.who = p->who; g_sp.on = 1;
    for (int i = 0; i < n && g_sp.n < WHO_COUNT; i++) { int o = m[i], had = o == p->who || o < 0 || o >= WHO_COUNT || !g_pets[o].alive || g_pets[o].dead; for (int k = 0; k < g_sp.n; k++) had |= g_sp.m[k] == o; if (!had) g_sp.m[g_sp.n++] = o; }
    if (n && !g_sp.n) { sp_stop(); return 0; }
    /* the nearest first */
    for (int i = 1; i < g_sp.n; i++) for (int j = i; j > 0 && fabs(g_pets[g_sp.m[j]].px - p->px) < fabs(g_pets[g_sp.m[j - 1]].px - p->px); j--) { int t = g_sp.m[j]; g_sp.m[j] = g_sp.m[j - 1]; g_sp.m[j - 1] = t; }
    return 1;
}
static void sp_up(Pet *o)                               /* leaves whatever he was sitting or talking at */
{
    if (o->st == ST_SIT || ((o->st == ST_TALK || o->st == ST_HUG || o->st == ST_CHASE || o->st == ST_FLEE) && !o->uq)) { end_inter(o); o->sit_sleep = 0; set_state(o, ST_STAND, 80); }
}
static void sp_next(int hit) { g_sp.i++; g_sp.t = g_sp.tries = g_sp.busy = 0; g_sp.got += hit; g_sp_at = -1; }
static void sp_tick(void)                               /* every 30 ms */
{
    if (!g_sp.on) return;
    Pet *p = &g_pets[g_sp.who]; int kind = sp_kind(p), sec = TPS;
    if (!p->alive || p->dead || p->pressed || p->dragging || p->st == ST_BYE || ++g_sp.total > 240 * sec) { sp_stop(); return; }
    g_sp.t++;
    if (g_sp.busy) {                                    /* in the middle of it */
        if (kind == SPK_LASER && g_sp.n) {
            Pet *o = &g_pets[g_sp.m[g_sp.i]];
            if (g_sp.t == 5 && o->alive && !o->dead) { if (o->uq) uq_end(o); pet_knock(o, (o->px < p->px ? -1 : 1) * 1200 * o->s, -760 * o->s, o->plat); }
            if (p->st == ST_STAND && !p->uq) p->st_dur = p->st_t + 30;
            if (g_sp.t > sec) sp_next(1);
            return;
        }
        if (!p->uq && !(g_fly.on && g_fly.kai == p->who)) {
            if (kind == SPK_FLY) { g_sp.i += g_sp.busy - 1; }
            sp_next(1); if (!g_sp.n) sp_stop();
        }
        return;
    }
    if (g_sp.n && g_sp.i >= g_sp.n) {
        if (sc_free(p)) { if (g_sp.n > 1 && kind != SPK_FLY) say(p, g_sp.got >= g_sp.n ? L"and that was everybody" : g_sp.got ? L"that's all i could get" : L"couldn't get to anybody", 60); sp_stop(); }
        else if (g_sp.t > 8 * sec) sp_stop();
        return;
    }
    if (g_sp.t > 15 * sec) { if (g_sp.n) sp_next(0); else sp_stop(); return; }        /* it can't be done now */
    sp_up(p);
    if (!uq_free(p)) return;
    if (g_sp.t < sec / 3) return;                       /* a breath in between */
    if (!g_sp.n) {
        if (kind == SPK_LASER || kind == SPK_OWN ? start_unique(p) : kind == SPK_FLY ? start_fly(p) : start_unique(p)) g_sp.busy = 1;
        else if (g_sp.t > 3 * sec) { if (kind == SPK_SHOOT || kind == SPK_YAMS || kind == SPK_LAPTOP) say(p, L"nobody close enough", 50); sp_stop(); }
        return;
    }
    Pet *o = &g_pets[g_sp.m[g_sp.i]];
    if (!o->alive || o->dead || o->st == ST_BYE) { sp_next(0); return; }
    if (kind == SPK_LASER) {                            /* from anywhere to anywhere */
        if (o->pressed || o->dragging || o->rope || o->st == ST_BRIDGE) return;
        p->facing = o->px < p->px ? -1 : 1; p->gen++; set_state(p, ST_STAND, 60); laser_beams(p, o); g_sp.busy = 1; g_sp.t = 0; return;
    }
    if (kind == SPK_FLY) {                              /* up to four at a time, the rest on the next flight */
        int n = 0, wait = 0; g_fly_nwant = 0;
        for (int k = g_sp.i; k < g_sp.n && k < g_sp.i + 4; k++) {
            Pet *q = &g_pets[g_sp.m[k]]; if (!q->alive || q->dead) continue;
            sp_up(q); if (!sc_free(q) || q->st == ST_SIT) { wait = 1; continue; }
            if (q->plat != p->plat || fabs(q->py - p->py) >= 20) { wait = 1; if (g_sp.t % (3 * sec) == sec / 3) launch_to(q, p->px + (q->px < p->px ? -70 : 70) * p->s, p->py); continue; }
            g_fly_want[g_fly_nwant++] = q->who;
        }
        n = g_fly_nwant;
        if ((wait && g_sp.t < 9 * sec) || !n) return;
        if (start_fly(p)) { int take = g_sp.n - g_sp.i; g_sp.busy = take > 4 ? 4 : take; g_sp.got += n - 1; } else g_fly_nwant = -1;
        return;
    }
    if (kind == SPK_OWN) { if (start_unique(p)) { g_sp.busy = 1; g_sp.i = g_sp.n - 1; } return; }
    sp_up(o);
    if (o->plat != p->plat || o->plat_bot != p->plat_bot) {        /* somewhere else: over there first */
        if (!on_ground(o) || o->rb_on || !on_ground(p)) return;
        if (g_sp.tries++ > 2) { sp_next(0); return; }
        launch_to(p, o->px + (p->px < o->px ? -90 : 90) * p->s, o->py); return;
    }
    if (!uq_free(o)) return;
    g_sp_at = o->who;
    if (kind == SPK_SHOOT || kind == SPK_YAMS || kind == SPK_LAPTOP) {
        if (!start_gang(kind == SPK_SHOOT ? GX_SHOT : kind == SPK_YAMS ? GX_YAMS : GX_LAPTOP, p->who)) { g_sp_at = -1; return; }
        if (kind == SPK_LAPTOP && g_sp.i) g_ga.phase = 1;          /* it did not boot the first time either */
        else if (!g_sp.i) say(p, kind == SPK_SHOOT ? L"free lunch bro" : kind == SPK_YAMS ? L"YAM TIME!!" : L"booting RockOS...", 45);
    } else {
        uq_begin(p, kind == SPK_TABLET ? UQ_PJSK : kind == SPK_BOOK ? UQ_BOOK : kind == SPK_GRAB ? UQ_MONSTER : UQ_SWIRL); p->uq_ph = kind == SPK_GRAB ? 0 : 2; p->uq_with = o->who;
        p->facing = o->px < p->px ? -1 : 1;
        if (!g_sp.i) say(p, kind == SPK_TABLET ? L"ONE GREAT???" : kind == SPK_BOOK ? L"New strategy: throw the book at them." : kind == SPK_GRAB ? L"You asked for help!" : L"hold still lol", 40);
    }
    g_sp.busy = 1;
}
