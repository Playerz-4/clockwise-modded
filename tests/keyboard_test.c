/* Pet AI on a phone: typing by jumping from key to key. Every letter has to arrive once and in order, with the feet on the key that lights up,
 * also when he is knocked off the keyboard, and it has to work without a keyboard. Same build line as ai_stress.c. */
#define CW_KEYBOARD 1
#define STRESS_MAIN stress_main
#include "ai_stress.c"
static void press_seen(void) { }
static int g_have = 1, g_flashes, g_off, g_ask;
static void plat_ai_keys(void) { g_ask = 1; }
static void plat_key_flash(int x, int y, int w, int h) { Pet *p = &g_pets[g_ai.who]; g_flashes++; if (p->px < x || p->px > x + w || p->py < y || p->py > y + h || p->angle != 0) g_off++; }
int main(int c, char **v)
{
    static const char *const TEXT[] = { "mangoes", "a", "Hi, it's 100% me!", "\xc3\xa9t\xc3\xa9 \xf0\x9f\xa5\xad \xe3\x81\x82",
        "a long text that goes on and on, because somebody asked for a whole letter to their grandmother, with all the news of the week and the weather in it as well" };
    int bad = 0, ticks = 0; srand(c > 1 ? atoi(v[1]) : 1); work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = 5; g_cy = 5;
    ai_load(); strcpy(g_ai.key, "k"); g_ai.sw = 4095 & ~AI_MEMORY & ~AI_CHATTER & ~AI_ASK & ~AI_SEE;
    if (!g_pets[0].alive) spawn(0, NULL);
    for (int f = 0; f < 300; f++) frame();
    for (int k = 0; k < 40; k++) {
        Pet *p = &g_pets[0]; const char *t = TEXT[k % 5]; int asked = 0, knock = k % 3 == 2 ? rnd(40, 160) : 0, f = 0; g_have = k % 8 != 7; int was = g_flashes; g_typed[0] = 0;
        for (int i = 0; i < 900 && !ai_free(p); i++) frame();
        ai_request("aisay 0", "write it");
        for (; f < 9000 && (g_ai.phase != AP_IDLE || f < 5); f++) {
            frame();
            if (g_ai.phase == AP_DO && knock && --knock == 0) pet_knock(p, 400, -400, 0);
            if (g_ask) { g_ask = 0; char r[80]; snprintf(r, sizeof r, "R\t0\t%d\t%d\t%d\t%d\nK\t%d\t%d\t%d\t60\t40\n", WORK_B - 260, SW, 250, k & 1, 'a', 30, WORK_B - 150); ai_keys(g_have ? r : ""); }
            if (g_look) { g_look = 0; ai_seen("W\tApp\nR\t0\t0\t900\t600\nE\ttext box\tSearch\t300\t200\t200\t60\n"); }
            if (g_tag >= 0) {
                int tag = g_tag; g_tag = -1; UiStr a = { NULL, 0, 0 }, b = { NULL, 0, 0 };
                if (asked++) ui_add(&a, "{\"say\":\"done\",\"actions\":[],\"done\":true}"); else { ui_add(&a, "{\"say\":\"ok\",\"actions\":[{\"do\":\"type\",\"text\":"); ui_u8str(&a, t); ui_add(&a, "}],\"done\":false}"); }
                ui_add(&b, "{\"choices\":[{\"message\":{\"content\":"); ui_u8str(&b, a.s); ui_add(&b, "}}]}"); cw_http_done(tag, 200, b.s); free(a.s); free(b.s);
            }
        }
        ticks += f;
        if (strcmp(g_typed, t) || (g_have && g_flashes == was) || (!g_have && g_flashes != was)) { bad++; printf("job %d: typed \"%s\" with %d keys\n", k, g_typed, g_flashes - was); ai_request("aistop", ""); }
    }
    printf("40 texts, %d keys jumped on, %d of them beside the key, %d wrong, %.1f s each\n", g_flashes, g_off, bad, ticks / 40.0 / TPS); return bad || g_off;
}
