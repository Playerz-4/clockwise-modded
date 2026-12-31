/* "Circuit, shoot everyone", "Kai, take Rock and Mina flying": a character's own move, on the ones that were asked for, one after another.
 * The moves themselves are in gangs.h, uniques.h and wings.h; g_sp_at tells them whom. Used by the Pet AI. */
#pragma once
enum { SPK_OWN, SPK_SHOOT, SPK_YAMS, SPK_LAPTOP, SPK_TABLET, SPK_BOOK, SPK_SWIRL, SPK_GRAB, SPK_LASER, SPK_FLY, SPK_ZAP, SPK_SUNDS, SPK_KILL, SPK_RKO, SPK_HUNT };        /* the ones after OWN need somebody */
static int sp_kind(Pet *p)
{
    if (p->who == WHO_KAI) return SPK_FLY;
    if (p->who == WHO_GURT && zd_on(p)) return SPK_HUNT;
    if (p->who == WHO_TREY) return SPK_LASER;
    if (p->who == WHO_ELENA) return SPK_TABLET;
    if (p->who == WHO_BREAD && g_zap) return SPK_ZAP;
    if (p->who == WHO_SUNDS) return SPK_SUNDS;
    if (p->who == WHO_CLOCKWISE && g_kill) return SPK_KILL;
    int a = p->who >= WHO_CUSTOM0 ? g_cust[p->who - WHO_CUSTOM0].action : p->who == WHO_CIRCUIT || p->who == WHO_JUMPLINE ? UQ_SHOTGUN : p->who == WHO_CCW ? UQ_FAST : p->who == WHO_ROCK ? UQ_REBOOT : p->who == WHO_SETH ? UQ_BOOK : p->who == WHO_WEBSIM ? UQ_SWIRL : p->who == WHO_VERITY ? UQ_MONSTER : 0;
    return a == UQ_BONES || a == UQ_GASTER ? SPK_SUNDS : a == UQ_SHOTGUN ? SPK_SHOOT : a == UQ_FAST ? SPK_YAMS : a == UQ_REBOOT ? SPK_LAPTOP : a == UQ_PJSK ? SPK_TABLET : a == UQ_BOOK ? SPK_BOOK : a == UQ_SWIRL ? SPK_SWIRL : a == UQ_MONSTER ? SPK_GRAB : SPK_OWN;
}
static void sp_stop(void) { g_sp.on = 0; g_sp_at = -1; g_cheese_now = 0; }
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
#ifdef CW_CURSOR_GRAB                                   /* (moves.h) */
/* over to where a friend stands, whatever that is: a jump that gets there. He comes down on his feet next to them (sp_beside, once he is there) */
static void sp_over(Pet *p, Pet *o)
{
    double x = o->px + (p->px < o->px ? -90 : 90) * p->s;
    if (o->plat && o->plat_x1 - o->plat_x0 > 80 * p->s) x = clampd(x, o->plat_x0 + 25 * p->s, o->plat_x1 - 25 * p->s);
    static const int WAY[] = { MV_LEAP, MV_FLIP, MV_ZOOM, MV_LOOP };
    aim_go(p, clampd(x, p->work_l + 40 * p->s, p->work_r - 40 * p->s), o->py + frame_low(o, o->frame) - frame_low(p, F_STAND), 1, WAY[rnd(0, 3)]);
}
static void sp_beside(Pet *p, Pet *o)
{
    if (!on_ground(o) || (o->plat && (p->px < o->plat_x0 || p->px > o->plat_x1)) || fabs(o->py + frame_low(o, o->frame) - frame_low(p, F_STAND) - p->py) > 40) { aim_drop(p, 0, 0); return; }        /* gone in the meantime */
    Window w = o->plat; int bot = o->plat_bot;
    g_aim[p->who].on = 0; p->cg = 0; p->angle = 0; p->vx = p->vy = 0; p->hop = 0; attach_plat(p, w, bot); if (w && !p->plat) { aim_drop(p, 0, 0); return; } p->frame = F_STAND; p->py = ground_y(p) - frame_low(p, F_STAND); set_state(p, ST_STAND, 80);
}
#else
static void sp_over(Pet *p, Pet *o) { launch_to(p, o->px + (p->px < o->px ? -90 : 90) * p->s, o->py); }
#endif
/* he has waited for them long enough: whatever keeps them busy is over */
static void sp_free(Pet *p, Pet *o)
{
    if (g_ga.kind) { int in = 0; for (int i = 0; i < g_ga.n; i++) in |= g_ga.m[i] == p->who; if (!in) ga_end(); }
    if (o->uq) uq_end(o);
    if (o->rope || o->pressed || o->dragging || o->rb_on) return;
    if (o->st == ST_WHANG || o->st == ST_EDGE) release_scripted(o, 0);
    else if (o->st == ST_BRIDGE && o->pup != PUP_FLY && o->pup != PUP_NONE) pup_drop(o, 0, 0);
    else if (o->st == ST_WALK || o->st == ST_CROUCH || o->st == ST_EVENT) { end_inter(o); o->walk_follow = 0; o->walk_to = -1; set_state(o, ST_STAND, 80); }
    else if (o->st == ST_STAND && o->st_dur - o->st_t < 30) o->st_dur = o->st_t + 60;
}
static void sp_next(int hit) { g_sp.i++; g_sp.t = g_sp.tries = g_sp.busy = g_sp.again = 0; g_sp.got += hit; g_sp_at = -1; }
static int sp_left(int k) { Pet *q = &g_pets[g_sp.m[k]]; return q->alive && !q->dead && q->st != ST_BYE; }
static void sp_swap(int k) { int t = g_sp.m[k]; g_sp.m[k] = g_sp.m[g_sp.i]; g_sp.m[g_sp.i] = t; }
/* for the monster: the nearest one on the list that he can get hold of right now becomes the one whose turn it is */
static int sp_pick(Pet *p)
{
    int best = -1; if (!g_sp.on || g_sp.who != p->who || g_sp.i >= g_sp.n) return mon_can_have(p, &g_pets[g_sp_at]) ? g_sp_at : -1;
    for (int k = g_sp.i; k < g_sp.n; k++) if (sp_left(k) && mon_can_have(p, &g_pets[g_sp.m[k]]) && (best < 0 || fabs(g_pets[g_sp.m[k]].px - p->px) < fabs(g_pets[g_sp.m[best]].px - p->px))) best = k;
    if (best < 0) return -1;
    sp_swap(best); return g_sp_at = g_sp.m[g_sp.i];
}
/* done with this one, and he stays the monster if there are others */
static int sp_more(Pet *p)
{
    if (!g_sp.on || g_sp.who != p->who || g_sp_at < 0 || !g_sp.busy || !g_mon_got) return 0;
    int k = g_sp.i + 1; while (k < g_sp.n && !(sp_left(k) && g_pets[g_sp.m[k]].plat == p->plat)) k++; if (k >= g_sp.n) return 0;
    g_sp.i++; g_sp.got++; g_sp.again = 0; g_mon_got = 0; sp_swap(k); g_sp_at = g_sp.m[g_sp.i]; return 1;
}
/* Loco Sunds: bones (asked for: toss 7), the blasters (toss 8), or whichever */
static int sp_sunds(Pet *p, int who)
{
    int a = p->who >= WHO_CUSTOM0 ? g_cust[p->who - WHO_CUSTOM0].action : 0;
    return sunds_begin(p, who, g_sp.toss == 7 ? UQ_BONES : g_sp.toss == 8 ? UQ_GASTER : a ? a : rnd(0, 1) ? UQ_BONES : UQ_GASTER);
}
static void sp_step(void)
{
    if (!g_sp.on) return;
    Pet *p = &g_pets[g_sp.who]; int kind = g_sp.toss == 6 ? SPK_RKO : sp_kind(p), sec = TPS;      /* (toss 6: an RKO, which everybody can do) */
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
            if (kind == SPK_GRAB && g_sp.n && !g_mon_got && g_sp.again++ < 3 && g_pets[g_sp.m[g_sp.i]].alive && !g_pets[g_sp.m[g_sp.i]].dead) { g_sp.t = g_sp.tries = g_sp.busy = 0; g_sp_at = -1; return; }      /* they got away: after them again */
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
    if (p->st == ST_BRIDGE || p->rb_on) { g_sp.t--; return; }       /* somebody has got hold of him, or he lies there: that does not count */
    if (g_sp.t > 15 * sec) { if (g_sp.n) sp_next(0); else sp_stop(); return; }        /* it can't be done now */
#ifdef CW_CURSOR_GRAB
    if (g_sp.n && p->st == ST_CARRY && g_aim[p->who].on == 2) sp_beside(p, &g_pets[g_sp.m[g_sp.i]]);
#endif
    sp_up(p);
    if (!uq_free(p)) return;
    if (g_sp.t < sec / 3) return;                       /* a breath in between */
    if (!g_sp.n) {
        if (kind == SPK_HUNT ? hunt_begin(p, -1, g_sp.toss == 9 || g_sp.toss == 1 ? 1 : g_sp.toss == 10 ? 2 : 0) : kind == SPK_RKO ? rko_begin(p, -1) : kind == SPK_ZAP ? zap_begin(p, -1) : kind == SPK_SUNDS ? sp_sunds(p, -1) : kind == SPK_KILL ? kill_begin(p, -1) : kind == SPK_LASER || kind == SPK_OWN ? start_unique(p) : kind == SPK_FLY ? start_fly(p) : start_unique(p)) g_sp.busy = 1;
        else if (g_sp.t > 3 * sec) { if (kind == SPK_SHOOT || kind == SPK_YAMS || kind == SPK_LAPTOP) say(p, L"nobody close enough", 50); sp_stop(); }
        return;
    }
    Pet *o = &g_pets[g_sp.m[g_sp.i]];
    if (!o->alive || o->dead || o->st == ST_BYE) { sp_next(0); return; }
    if (g_sp.t > 3 * sec && g_sp.t % 10 == 0) sp_free(p, o);
    if (kind != SPK_FLY && g_sp.t > 2 * sec && !uq_free(o)) for (int k = g_sp.i + 1; k < g_sp.n; k++) if (sp_left(k) && uq_free(&g_pets[g_sp.m[k]])) { sp_swap(k); g_sp.t = g_sp.tries = 0; return; }      /* (somebody else first) */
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
        sp_over(p, o); return;
    }
    if (!uq_free(o)) return;
    g_sp_at = o->who; g_cheese_now = kind == SPK_GRAB && (!g_sp.toss || g_sp.toss == 12);      /* asked for it: no luck involved (if it is switched on) */
    if (kind == SPK_SHOOT || kind == SPK_YAMS || kind == SPK_LAPTOP) {
        if (!start_gang(kind == SPK_SHOOT ? GX_SHOT : kind == SPK_YAMS ? GX_YAMS : GX_LAPTOP, p->who)) { g_sp_at = -1; return; }
        if (kind == SPK_LAPTOP && g_sp.i) g_ga.phase = 1;          /* it did not boot the first time either */
        else if (!g_sp.i) say(p, kind == SPK_SHOOT ? (p->who == WHO_JUMPLINE ? L"you didnt wishlist did you" : L"free lunch bro") : kind == SPK_YAMS ? L"YAM TIME!!" : L"booting RockOS...", 45);
    } else if (kind == SPK_HUNT) { if (!hunt_begin(p, o->who, g_sp.toss == 10 || (g_sp.toss != 9 && g_sp.toss != 1 && rnd(0, 1)) ? 2 : 1)) { g_sp_at = -1; return; } }
    else if (kind == SPK_RKO) { if (!rko_begin(p, o->who)) { g_sp_at = -1; return; } }
    else if (kind == SPK_SUNDS) { if (!sp_sunds(p, o->who)) { g_sp_at = -1; return; } }
    else if (kind == SPK_ZAP || kind == SPK_KILL) { if (!(kind == SPK_ZAP ? zap_begin(p, o->who) : kill_begin(p, o->who))) { g_sp_at = -1; return; } }
    else {
        uq_begin(p, kind == SPK_TABLET ? UQ_PJSK : kind == SPK_BOOK ? UQ_BOOK : kind == SPK_GRAB ? UQ_MONSTER : UQ_SWIRL); p->uq_ph = kind == SPK_GRAB ? 0 : 2; p->uq_with = o->who;
        p->facing = o->px < p->px ? -1 : 1;
        if (!g_sp.i) say(p, kind == SPK_TABLET ? L"ONE GREAT???" : kind == SPK_BOOK ? L"New strategy: throw the book at them." : kind == SPK_GRAB ? L"You asked for help!" : L"hold still lol", 40);
    }
    g_sp.busy = 1;
    if (kind == SPK_GRAB && g_cheese && (g_sp.toss == 2 || (!g_sp.toss && g_sp.n - g_sp.i > 2))) { ramp_set(p, g_sp.m + g_sp.i, g_sp.toss == 2 ? 0 : g_sp.n - g_sp.i); g_sp.i = 0; g_sp.n = 1; g_sp.again = 9; g_sp_at = -1; }      /* so many: a rampage */
}
/* "Go on a rampage" in his menu (only with the cheese pull switched on) */
static int can_rampage(Pet *p) { return p && p->alive && g_cheese && sp_kind(p) == SPK_GRAB; }
static void go_rampage(Pet *p)
{
    int m[WHO_COUNT], n = 0; if (!can_rampage(p) || p->dead || p->uq == UQ_MONSTER || !ramp_crowd(p)) { if (can_rampage(p) && !p->dead && p->uq != UQ_MONSTER) say(p, L"There is nobody here but us!", 60); return; }
    for (int i = 0; i < WHO_COUNT; i++) if (ramp_wants(p, &g_pets[i])) m[n++] = i;
    if (sp_start(p, m, n)) g_sp.toss = 2;
}
/* every 30 ms. It is his own move, so the job he is on does not keep him from it (the others still leave him alone) */
static void sp_tick(void) { int own = g_task_own; g_task_own = 1; sp_step(); g_task_own = own; }
