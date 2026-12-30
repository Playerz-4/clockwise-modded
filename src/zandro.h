/* Circuit's alter ego: now and then he turns into the Zandronum Demon (Zandro Demonos) for a few minutes. Horns, a tail, other lines, and
 * everything has to run in Zandronum. On the way there, and for a moment every now and then, only his shadow with the one eye is to be seen. */
#pragma once
static const wchar_t *ZD_IDLE[] = { L"Dude you gotta try it on Zandronum to see if it's compatible", L"You already know the time baby..", L"Russian Overkill. BAM! 2.2, 2.4 and 2.5 are successfully ported!",
    L"Project Brutality Legacy? FUCK THAT, i'm porting 3.0 no matter what.", L"Doom.. Ahh.. if only multiplayer had more Beautiful Mods.. FLOPPY DISK MOD BY BR0LEG THOUGH?", L"There's Nuclear Fallout from this weapon..",
    L"Big guns = should work in Zandronum and Doomseeker.", L"If SgtMarkIV made Brutal Doom work on Zandronum. Why can't you?!", L"HAHAHA. GZDOOM? FUCK THAT.", L"Oh so it can't be run on it? Maybe try backporting it, stupid dork.",
    L"just lurking in Doomseeker..", L"incompatible? there's always a way.", L"forking it. again.", L"nobody's too good for Zandronum. nobody.", L"Brutal Doom, 16 players, one server. perfection.",
    L"i'll backport it by midnight. watch me." };
static const wchar_t *ZD_CLICK[] = { L"What.", L"hands off, dork", L"i'm backporting. go away", L"is it compatible? no? then don't touch", L"watch the horns", L"You already know the time baby.." };
static const wchar_t *ZD_DRAG[] = { L"put me down, dork", L"this isn't how you load a wad", L"careful with the tail", L"are you porting me somewhere?" };
static const wchar_t *ZD_THROWN[] = { L"DUDE", L"NOT COMPATIBLE!!", L"you'll regret this", L"BAM!" };
static const wchar_t *ZD_LAND[] = { L"ow. rude", L"even that ran on Zandronum", L"my horns..", L"desync. that was a desync" };
static const wchar_t *ZD_GETUP[] = { L"successfully ported to the floor", L"still compatible", L"nice try, dork" };
static const wchar_t *ZD_WAKE[] = { L"is the server up", L"i dreamt of GZDoom. horrible", L"what. i was backporting" };
static const wchar_t *ZD_PET[] = { L"..fine. keep going", L"tell nobody", L"ok that one's compatible" };
static const wchar_t *ZD_WAVE[] = { L"join my server", L"oh. it's you", L"yo. got Zandronum?" };
static const wchar_t *ZD_BYE[] = { L"back to Doomseeker", L"don't open GZDoom while i'm gone" };
static const wchar_t *ZD_ZZZ[] = { L"zzz.. 3.0.. ported..", L"zzz.. doomseeker..", L"zzz" };
static const wchar_t *ZD_WINDOW[] = { L"does this window run Zandronum", L"nice view. needs a server list" };
static const wchar_t *ZD_STARE[] = { L"What. never seen horns?", L"you want something ported?", L"it's a visor. deal with it" };
static const wchar_t *ZD_COMFORT[] = { L"get up. we'll backport it", L"it's fine. everything can be ported", L"..you good, dork?" };
static const wchar_t *ZD_HUG[] = { L"one hug. don't get used to it", L"come here, dork" };
static const wchar_t *ZD_HUGBACK[] = { L"..ok that's enough", L"careful, tail" };
static const wchar_t *ZD_KNOCK[] = { L"move, dork", L"collision works. good" };
static const wchar_t *ZD_SHOT[] = { L"THAT'S A GZDOOM GUN", L"DUDE", L"Big guns = should work in Zandronum. OW" };
static const wchar_t *ZD_SCARED[] = { L"point that at GZDoom instead", L"whoa. not at me" };
static int zd_on(const Pet *p) { return p->set == SET_ZANDRO || p->set == SET_ZANDROB; }
static unsigned g_zd_rest;                               /* not again by himself before this tick */
static int g_zd_no;                                      /* he was told to be Circuit: he stays Circuit until he is asked, or brought again */
static int g_zd_want;                                    /* 1 / 2: he was asked to be Circuit / the demon, and does it as soon as he can */
static void zandro_ask(Pet *p) { if (p->who != WHO_CIRCUIT) return; g_zd_want = zd_on(p) ? 1 : 2; g_zd_no = g_zd_want == 1; }
static int zandro_random(Pet *p) { return !g_zd_no && !g_zd_want && g_tick >= g_zd_rest && rnd(0, 99) < 20 && zandro_begin(p); }
static int zandro_begin(Pet *p)
{
    if (p->who != WHO_CIRCUIT || !uq_free(p) || p->limbs) return 0;
    static const wchar_t *const w[] = { L"bro i feel weird", L"wait. my head hurts", L"lowkey something's coming out of my head", L"oh no. not him again" }, *const b[] = { L"..ugh. enough for today", L"servers are empty. i'm out" };
    int on = zd_on(p); uq_begin(p, UQ_ZANDRO); p->uq_a = on; say(p, on ? b[rnd(0, 1)] : w[rnd(0, 3)], 45); return 1;
}
/* 0 .. 1.3 s: he shakes and the shadow flickers through; until 2.2 s only the shadow; then whoever it is now */
static int zandro_step(Pet *p, int t)
{
    int sec = TPS;                                       /* (uq_a: he was the demon when it began) */
    int back = p->uq_a > 0.5, from = back ? SET_ZANDRO : SET_CIRCUIT, to = back ? SET_CIRCUIT : SET_ZANDRO;
    if (t < 1.3 * sec) { set_look(p, t > sec / 2 && (t / 3) % 4 == 0 ? SET_ZANDROB : from); p->frame = XF_ANIM(AN_SHIVER, (t / 2) % 2); return 1; }
    if (t < 2.2 * sec) { set_look(p, SET_ZANDROB); p->frame = F_STAND; p->hop = back ? 0 : -14 * p->s * sin(M_PI * (t - 1.3 * sec) / (0.9 * sec)); return 1; }
    p->hop = 0;
    if (p->uq_ph == 0) {
        static const wchar_t *const w[] = { L"HAHAHA. GZDOOM? FUCK THAT.", L"You already know the time baby..", L"Dude you gotta try it on Zandronum to see if it's compatible" }, *const b[] = { L"bro what happened", L"why do i have doomseeker open", L"man i need a nap" };
        p->uq_ph = 1; set_look(p, to); say(p, back ? b[rnd(0, 2)] : w[rnd(0, 2)], 70);
    }
    p->frame = back ? F_STAND : XF_ANIM(AN_FLEX, (t / 8) % 2);
    return t < 4 * sec;
}
/* his lines go with the look, the shadow comes and goes, and after a few minutes he is Circuit again */
static void zandro_tick(void)
{
    static int here; Pet *c = &g_pets[WHO_CIRCUIT];
    if (!c->alive) { here = g_zd_no = g_zd_want = 0; } else if (!here) { here = 1; g_zd_rest = g_tick + 120u * TPS; }
    if (c->alive && c->uq != UQ_ZANDRO) {
        if (g_zd_want && zd_on(c) == (g_zd_want == 2)) g_zd_want = 0;
        if (g_zd_want && !c->dead) { sp_up(c); if (uq_free(c)) zandro_begin(c); }
        if (zd_on(c)) g_zd_rest = g_tick + 600u * TPS;       /* ten minutes of Circuit after each time */
    }
    static CharDef was, is; static int have; static unsigned until, eye; Pet *p = &g_pets[WHO_CIRCUIT];
    if (!have) {
        have = 1; was = is = CHARS[WHO_CIRCUIT];
#define ZL(f, a) do { is.f.v = a; is.f.n = (int)(sizeof a / sizeof a[0]); } while (0)
        ZL(idle, ZD_IDLE); ZL(click, ZD_CLICK); ZL(drag, ZD_DRAG); ZL(thrown, ZD_THROWN); ZL(land, ZD_LAND); ZL(getup, ZD_GETUP); ZL(wake, ZD_WAKE); ZL(pet, ZD_PET); ZL(wave, ZD_WAVE); ZL(hi, ZD_WAVE); ZL(bye, ZD_BYE); ZL(zzz, ZD_ZZZ);
        ZL(window, ZD_WINDOW); ZL(stare, ZD_STARE); ZL(comfort, ZD_COMFORT); ZL(hug, ZD_HUG); ZL(hugback, ZD_HUGBACK); ZL(knock, ZD_KNOCK); ZL(shot, ZD_SHOT); ZL(scared, ZD_SCARED);
#undef ZL
    }
    int on = p->alive && zd_on(p), calm = p->uq != UQ_ZANDRO && !p->dead && !p->rb_on && !p->limbs && on_ground(p) && (p->st == ST_STAND || p->st == ST_WALK || p->st == ST_SIT || p->st == ST_TALK);
    CHARS[WHO_CIRCUIT] = on && p->uq != UQ_ZANDRO ? is : was;
    if (!on) { until = 0; return; }
    if (!until) { until = g_tick + (unsigned)(rnd(150, 300) * TPS); eye = g_tick + (unsigned)((p->set == SET_ZANDROB ? 3 : rnd(25, 60)) * TPS); }        /* (a shadow: somebody knocked him over in the middle of it) */
    if (calm && g_tick > eye) { int sh = p->set == SET_ZANDRO; set_look(p, sh ? SET_ZANDROB : SET_ZANDRO); eye = g_tick + (unsigned)((sh ? rnd(2, 4) : rnd(25, 60)) * TPS); }
    if (g_tick > until && !on_task(p) && zandro_begin(p)) until = 0;
}
static const char ZD_WHO[] = "Circuit's alter ego, the Zandronum Demon (Zandro Demonos): Circuit with green horns, a green demon tail and a black visor. Right now you are him and not Circuit. "
    "You are kind of a jerk in a soft tone, partly still like Circuit, and everything comes back to Zandronum: if something is not compatible you find a way to backport it. You love backporting, lurking in Doomseeker, the Zandronum engine and mods that run on it, like Brutal Doom and Project Brutality. You can't stand GZDoom, incompatibility and people with an ego, and call people dork.";
