/* Pet AI: whoever was asked does the job. The others leave them alone meanwhile, and when they are knocked over the job waits until they are up again.
 * Same build line as ai_stress.c. */
#define STRESS_MAIN stress_main
#include "ai_stress.c"
static int g_presses, g_wrong, g_early;
static void press_seen(void) { Pet *p = &g_pets[WHO_TREY]; g_presses++; if (g_ai.doer >= 0 && g_ai.doer != WHO_TREY) g_wrong++;       /* (-1: a timed press he could not get to) */ if (p->st == ST_RAGDOLL || p->st == ST_GETUP) g_early++; }
int main(int c, char **v)
{
    int bad = 0, targeted = 0, knocked = 0, jobs = 0, unfinished = 0, games = 0, games_all = 0, gang_was = 0; srand(c > 1 ? atoi(v[1]) : 1); work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = 5; g_cy = 5;
    ai_load(); strcpy(g_ai.key, "k"); g_ai.sw = 4095 & ~AI_MEMORY & ~AI_CHATTER & ~AI_ASK;
    static const int OUT[] = { WHO_TREY, WHO_WEBSIM, WHO_CCW, WHO_AADEN, WHO_CIRCUIT };
    for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
    for (int i = 0; i < 5; i++) spawn(OUT[i], NULL);
    for (int f = 0; f < 400; f++) frame();
    for (int k = 0; k < 40; k++) {
        Pet *p = &g_pets[WHO_TREY]; int knock = k & 1, at = rnd(5, 90), asked = 0, was = g_presses, own = 0; if (!p->alive || p->dead) { printf("trey is gone\n"); return 1; }
        for (int f = 0; f < 600 && !ai_free(p); f++) frame();
        char q[24]; snprintf(q, sizeof q, "aisay %d", WHO_TREY); ai_request(q, "press it twice"); jobs++;
        int f = 0; for (; f < 6000 && (g_ai.phase != AP_IDLE || f < 5); f++) {
            int st = p->st; frame();
            if (st != ST_RAGDOLL && p->st == ST_RAGDOLL && !own) targeted++;
            own = 0;
            if (g_ga.kind && !(gang_was)) { for (int i = 0; i < g_ga.n; i++) if (g_ga.m[i] == WHO_TREY && g_ai.phase != AP_IDLE) games++; }
            gang_was = g_ga.kind; games_all += g_ga.kind && g_ga.t == 1; g_ga.next = 0;          /* the others start games all the time */
            if (g_ai.phase == AP_DO && rnd(0, 40) == 0) { Pet *o = &g_pets[OUT[rnd(1, 4)]]; if (uq_free(o)) { uq_begin(o, o->who == WHO_WEBSIM ? UQ_SWIRL : UQ_FAST); } }
            if (g_ai.phase == AP_DO && knock && --at == 0) { pet_knock(p, 500, -500, 0); knocked++; own = 1; }
            if (g_look) { g_look = 0; ai_seen("W\tApp\nR\t0\t0\t900\t600\nE\tbutton\tGo\t300\t200\t200\t60\nE\tbutton\tOn\t600\t300\t200\t60\n"); }
            if (g_shot) { g_shot = 0; static uint32_t px[600 * 400]; ai_shot(px, 600, 400, 0, 0, SW, SH); }
            if (g_tag >= 0) {
                int t = g_tag; g_tag = -1; const char *a = asked++ ? "{\"say\":\"done\",\"actions\":[],\"done\":true}" : k & 2 ? "{\"say\":\"ok\",\"actions\":[{\"do\":\"click\",\"target\":1},{\"do\":\"type\",\"text\":\"mangoes\"},{\"do\":\"click\",\"target\":2}],\"done\":false}"
                    : "{\"say\":\"ok\",\"actions\":[{\"do\":\"click\",\"target\":1,\"after\":0.5},{\"do\":\"click\",\"target\":2,\"after\":1}],\"done\":false}";
                UiStr b = { NULL, 0, 0 }; ui_add(&b, "{\"choices\":[{\"message\":{\"content\":"); ui_u8str(&b, a); ui_add(&b, "}}]}"); cw_http_done(t, 200, b.s); free(b.s);
            }
        }
        if (g_presses - was != 2 || asked != 2) { unfinished++; printf("job %d: %d presses, asked %d times\n", k, g_presses - was, asked); ai_request("aistop", ""); }
    }
    printf("%d jobs: %d presses, %d by somebody else, %d while lying down, knocked over by the others %d times, by the test %d times, %d jobs not finished, pulled into a game %d times (%d games)\n", jobs, g_presses, g_wrong, g_early, targeted, knocked, unfinished, games, games_all);
    bad = g_wrong || g_early || targeted || unfinished || games; return bad;
}
