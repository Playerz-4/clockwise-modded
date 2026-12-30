/* Aaden and Ketchup. Now and then 99aka69 or Burrito says that Aaden is in love with Ketchup, which he denies; and when nobody is near the two,
 * Aaden wants to tell him something. Then somebody butts in, or there is nobody and he says never mind */
#pragma once
static struct { int kind, t, who; unsigned next; } g_crush;      /* kind: 1 somebody says it, 2 he wants to tell him */
static int cr_free(const Pet *p) { return p->alive && !p->dead && !p->rb_on && !p->uq && !p->limbs && p->partner < 0 && p->b_life <= 0 && on_ground(p) && (p->st == ST_STAND || p->st == ST_WALK) && !on_task(p); }
static int cr_here(const Pet *p) { return p->alive && !p->dead && !p->rb_on && !p->uq && (p->st == ST_STAND || p->st == ST_WALK || p->st == ST_SIT); }
static int crush_busy(const Pet *p) { return g_crush.kind && (p->who == WHO_AADEN || (p->who == WHO_KETCHUP && (g_crush.kind == 2 || g_crush.t > 4 * TPS)) || p->who == g_crush.who); }      /* (no tricks in the middle of it) */
static double cr_far(const Pet *a, const Pet *b) { return hypot(a->px - b->px, a->py - b->py) / a->s; }
static void cr_look(Pet *p, const Pet *o, int ticks) { if (p->st == ST_WALK && !p->uq && p->partner < 0) set_state(p, ST_STAND, ticks); if (p->st == ST_STAND) { if (p->st_dur < ticks) p->st_dur = ticks; p->facing = o->px < p->px ? -1 : 1; } }
static int crush_start(int kind)
{
    Pet *a = &g_pets[WHO_AADEN], *k = &g_pets[WHO_KETCHUP]; if (!cr_free(a)) return 0;
    if (kind == 1) {
        int w[2] = { WHO_AKA, WHO_BURRITO }, i = rnd(0, 1); for (int n = 0; n < 2; n++, i ^= 1) if (cr_free(&g_pets[w[i]]) && cr_far(a, &g_pets[w[i]]) < 700) {
            static const wchar_t *const W[] = { L"aaden is in love with ketchup", L"guys. aaden LOVES ketchup", L"aaden and ketchup sitting in a tree" };
            Pet *o = &g_pets[w[i]]; g_crush.kind = 1; g_crush.who = w[i]; g_crush.t = 0; cr_look(o, a, 120); say(o, W[rnd(0, 2)], 60); return 1; }
        return 0;
    }
    if (!cr_free(k) || cr_far(a, k) > 220) return 0;
    for (int i = 0; i < WHO_COUNT; i++) if (i != WHO_AADEN && i != WHO_KETCHUP && g_pets[i].alive && !g_pets[i].dead && cr_far(a, &g_pets[i]) < 260) return 0;      /* somebody is looking */
    static const wchar_t *const W[] = { L"Hey can i tell you something", L"hey ketchup... can i tell you something" };
    g_crush.kind = 2; g_crush.who = -1; g_crush.t = 0; cr_look(a, k, 200); cr_look(k, a, 200); say(a, W[rnd(0, 1)], 60); return 1;
}
static void crush_tick(void)
{
    Pet *a = &g_pets[WHO_AADEN], *k = &g_pets[WHO_KETCHUP]; int sec = TPS;
    if (!g_crush.next) g_crush.next = g_tick + (unsigned)(rnd(30, 90) * sec);
    if (!g_crush.kind) {
        if (g_tick < g_crush.next || g_uq_hold_random) return;
        g_crush.next = g_tick + (unsigned)(6 * sec); int one = rnd(0, 1) + 1;
        if (a->alive && k->alive && (crush_start(one) || crush_start(3 - one))) g_crush.next = g_tick + (unsigned)(rnd(70, 170) * sec);
        return;
    }
    int t = ++g_crush.t;
    if (!cr_here(a) || (g_crush.kind == 2 && !cr_here(k)) || t > 10 * sec) { g_crush.kind = 0; return; }      /* something came between */
    if (g_crush.kind == 1) {
        Pet *o = &g_pets[g_crush.who]; static const wchar_t *const N[] = { L"No its not like i like him!", L"NO. who told you that. i mean NO", L"i just think his tail is ok!! thats all!!", L"b-baka its not like that!!" }, *const S[] = { L"Should we tell them...", L"Suree", L"suree aaden. suree", L"thats not what you said yesterday lol" };
        if (t == (int)(2.2 * sec)) { cr_look(a, o, 120); say(a, N[rnd(0, 3)], 65); }
        if (t == (int)(4.8 * sec)) { if (cr_here(k) && rnd(0, 99) < 75) { cr_look(k, a, 90); say(k, S[rnd(0, 3)], 60); } g_crush.kind = 0; }
        return;
    }
    if (t == 2 * sec) { static const wchar_t *const Y[] = { L"yeah?", L"sure what is it", L"ooh. is it trash related" }; say(k, Y[rnd(0, 2)], 45); }
    if (t == (int)(3.8 * sec)) say(a, L"i... uh...", 40);
    if (t == (int)(5.4 * sec)) {
        double d = 1e9; for (int i = 0; i < WHO_COUNT; i++) { Pet *o = &g_pets[i]; if (i != WHO_AADEN && i != WHO_KETCHUP && cr_free(o) && cr_far(a, o) < d) { d = cr_far(a, o); g_crush.who = i; } }
        if (g_crush.who < 0) { say(a, L"never mind", 60); return; }
        Pet *o = &g_pets[g_crush.who]; static const wchar_t *const I[] = { L"WHAT ARE YOU GUYS TALKING ABOUT", L"hey guys whats up", L"am i interrupting something" }; cr_look(o, a, 90); say(o, I[rnd(0, 2)], 55);
    }
    if (t == (int)(7.2 * sec)) { if (g_crush.who >= 0) say(a, rnd(0, 1) ? L"NOTHING. nothing" : L"never mind!!", 60); else say(k, rnd(0, 1) ? L"ok. im here if you want to" : L"suree", 55); }
    if (t > 8 * sec) g_crush.kind = 0;
}
