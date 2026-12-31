/* Everybody draws a house in Paint: is every line finished, and does a pet stand between the pen and the paper? (The front ends keep the pets
 * see-through for the mouse while somebody draws; "covers" says who depends on that.) Flags like ai_stress.c. */
#define STRESS_MAIN stress_main
#define STRESS_PEN
#define CW_NO_BUILTIN_CHAR
#include "ai_stress.c"
static void press_seen(void) { }
static int g_downs, g_ups, g_moves, g_cover, g_over;
static int covered(int x, int y)
{
    Pet *p = ai_pet(); if (!p || !p->alive) return 0; int fi = p->facing > 0, u = (int)(x - p->px + as_x(p)), v = (int)(y - p->py + as_y(p)); const uint32_t *b = dressed(p, fi, p->frame); if (!b) return 0;
    return u >= 0 && v >= 0 && u < p->fw && v < p->fh && (b[(size_t)v * p->fw + u] >> 24) > 20;
}
static int plat_ai_pen(int how, int x, int y) { if (how == PEN_DOWN) { g_downs++; g_cover += covered(x, y); } if (how == PEN_UP) g_ups++; if (how == PEN_MOVE) { g_moves++; g_over += covered(x, y); } g_cx = x; g_cy = y; return 1; }
int main(int c, char **v)
{
    int bad = 0, size = c > 1 ? atoi(v[1]) : 1; srand(1); work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = size == 0 ? SIZE_TINY : size == 1 ? SIZE_MEDIUM : SIZE_BIG; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats();
    ai_load(); strcpy(g_ai.key, "k"); g_ai.sw = 4095 & ~AI_MEMORY & ~AI_CHATTER & ~AI_ASK;
    for (int who = 0; who < WHO_CUSTOM0; who++) {
        for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
        spawn(who, NULL); for (int f = 0; f < 200; f++) frame();
        g_downs = g_ups = g_moves = g_cover = g_over = 0; char q[40], nm[80]; snprintf(q, sizeof q, "aisay %d", who); ai_request(q, "draw a house"); int f = 0;
        for (; f < 60 * 40; f++) {
            frame();
            if (g_look) { g_look = 0; UiStr u = { NULL, 0, 0 }; ui_add(&u, "W\tPaint\nR\t200\t100\t700\t550\nE\tbutton\tPencil\t210\t130\t30\t30\n"); ai_seen(u.s); free(u.s); }
            if (g_shot) { g_shot = 0; static uint32_t px[600 * 400]; ai_shot(px, 600, 400, 0, 0, SW, SH); }
            if (g_yes) { g_yes = 0; ai_confirm(1); }
            if (g_tag >= 0) { int t = g_tag; g_tag = -1; UiStr b = { NULL, 0, 0 }; ui_add(&b, "{\"choices\":[{\"message\":{\"content\":"); ui_u8str(&b, "{\"say\":\"ok\",\"actions\":[{\"do\":\"click\",\"target\":1},{\"do\":\"draw\",\"lines\":[[10,90,10,50,90,50,90,90,10,90],[10,50,50,15,90,50]],\"circles\":[[50,70,8]]}],\"done\":true}"); ui_add(&b, "}}]}"); cw_http_done(t, 200, b.s); free(b.s); }
            if (g_ai.phase == AP_IDLE && f > 20) break;
        }
        snprintf(nm, sizeof nm, "%ls", CHARS[who].name);
        if (g_downs != 3 || g_ups != 3) { bad++; printf("%s: %d lines begun, %d finished. %s\n", nm, g_downs, g_ups, g_ai.note); }
        if (c > 2) printf("%s covers %d of 3 presses and %d of %d moves (%s, %.1f s)\n", nm, g_cover, g_over, g_moves, FS(&g_pets[who])->rigid ? "one piece" : "limbs", f / 60.0);
        ai_request("aistop", "");
    }
    printf("draw: %d bad\n", bad); return bad != 0;
}
