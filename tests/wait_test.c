/* Pet AI: waiting for something to load is not the end of a job. The model presses a video's search, then waits (in all the ways it may put that),
 * then has to be asked again to press the video. Same build line as ai_stress.c. */
#define STRESS_MAIN stress_main
#include "ai_stress.c"
static void press_seen(void) { }
static const char *const WAITS[] = {
    "{\"say\":\"loading\",\"actions\":[{\"do\":\"wait\",\"after\":3}],\"done\":false}", "{\"say\":\"loading\",\"actions\":[{\"do\":\"wait\",\"after\":3}],\"done\":true}",
    "{\"say\":\"waiting for the videos\",\"actions\":[],\"done\":false}", "{\"say\":\"waiting\",\"actions\":[{\"do\":\"wait\"}],\"done\":false}",
    "{\"say\":\"let me see\",\"actions\":[{\"do\":\"look\"}],\"done\":false}" };
static const char *const CLICK = "{\"say\":\"ok\",\"actions\":[{\"do\":\"click\",\"target\":1}],\"done\":false}", *const END = "{\"say\":\"it plays!\",\"actions\":[],\"done\":true}";
static int job(const char *const *plan, int n, int forever)
{
    int asks = 0; g_ai.last_el = -1; ai_request("aisay 0", "play a video of mangoes");
    for (int f = 0; f < 60000 && (g_ai.phase != AP_IDLE || f < 20); f++) {
        frame();
        if (g_look) { g_look = 0; ai_seen("W\tYouTube\nR\t0\t0\t900\t600\nE\tbutton\tMangoes\t300\t300\t200\t60\n"); }
        if (g_shot) { g_shot = 0; static uint32_t px[600 * 400]; ai_shot(px, 600, 400, 0, 0, SW, SH); }
        if (g_yes) { g_yes = 0; ai_confirm(1); }
        if (g_tag >= 0) {
            int t = g_tag; g_tag = -1; const char *a = asks < n ? plan[asks] : forever ? plan[n - 1] : END; asks++;
            UiStr b = { NULL, 0, 0 }; ui_add(&b, "{\"choices\":[{\"message\":{\"content\":"); ui_u8str(&b, a); ui_add(&b, "}}]}"); cw_http_done(t, 200, b.s); free(b.s);
        }
    }
    int idle = g_ai.phase == AP_IDLE; ai_request("aistop", ""); return idle ? asks : -1;
}
/* no internet: nobody answers at all, everything fails at once, or only the model is slow or down. How many seconds until they stop thinking? */
static double lost(int how, char *note)
{
    ai_request("aisay 0", "hi"); g_net = g_tag = -1; int f = 0;
    for (; f < 60 * 120 && (g_ai.phase != AP_IDLE || f < 20); f++) {
        frame();
        if (g_look) { g_look = 0; ai_seen("W\tYouTube\nR\t0\t0\t900\t600\n"); }
        if (g_shot) { g_shot = 0; ai_shot(NULL, 0, 0, 0, 0, SW, SH); }
        if (g_net >= 0 && how) { int t = g_net; g_net = -1; cw_http_done(t, how == 1 ? 0 : 401, ""); }
        if (g_tag >= 0 && (how == 1 || how == 3)) { int t = g_tag; g_tag = -1; cw_http_done(t, 0, ""); }
        if (g_tag >= 0 && how == 2 && f > 60 * 20) { int t = g_tag; g_tag = -1; cw_http_done(t, 200, "{\"choices\":[{\"message\":{\"content\":\"{\\\"say\\\":\\\"hi\\\",\\\"done\\\":true}\"}}]}"); }
    }
    strcpy(note, g_ai.note); ai_request("aistop", ""); return f / 60.0;
}
int main(void)
{
    int bad = 0; srand(4); work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = 5; g_cy = 5;
    ai_load(); strcpy(g_ai.key, "k"); g_ai.sw = 4095 & ~AI_MEMORY & ~AI_CHATTER & ~AI_ASK;
    if (!g_pets[0].alive) spawn(0, NULL);
    for (int f = 0; f < 300; f++) frame();
    for (int i = 0; i < 5; i++) {
        const char *plan[] = { "{\"say\":\"look\",\"actions\":[{\"do\":\"look\"}],\"done\":false}", WAITS[i], WAITS[i], CLICK };
        int n = job(plan, 4, 0); printf("wait %d: asked %d times%s\n", i, n, n == 5 ? "" : "  <- should be 5"); bad |= n != 5;
    }
    int n = job(&WAITS[0], 1, 1); printf("never loads: gave up after %d\n", n); bad |= n < 3 || n > 20;
    n = job(&END, 1, 0); printf("just talking: asked %d times\n", n); bad |= n != 1;
    for (int how = 0; how < 4; how++) {
        static const char *const W[] = { "nothing comes back", "no internet", "a slow model", "the model is down" }; char note[400]; double s = lost(how, note); int net = strstr(note, "no internet") != NULL;
        int ok = how == 0 ? net && s < 15 : how == 1 ? net && s < 3 : how == 2 ? !note[0] && s > 19 : !net && note[0] && s < 5;
        printf("%s: %.1f s, \"%s\"%s\n", W[how], s, note, ok ? "" : "  <- wrong"); bad |= !ok;
    }
    return bad;
}
