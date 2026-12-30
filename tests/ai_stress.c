/* Pet AI without a screen or an AI: thousands of random plans (drawing, clicking, typing, everything a pet can do), with random friends out, in random
 * states, called off in the middle. Is meant for a build with the sanitizers:
 * cc -g -O1 -w -fsanitize=address,undefined -fno-sanitize=shift,alignment -DCW_AI -DCW_CURSOR_GRAB -Isrc tests/ai_stress.c src/frames_data.c src/art_blobs.c src/puff.c -lm -o /tmp/as && /tmp/as SEED SECONDS */
#define main test_core_main
#include "test_core.c"
#undef main
#include "ui.h"
#include <time.h>
static int mouse_buttons(void) { return 0; }
static void cursor_warp(int x, int y) { g_cx = x; g_cy = y; }
static int g_net = -1, g_tag = -1, g_look = 0, g_shot = 0, g_yes = 0, g_talkto = -1; static int g_caps = 63;
static char *g_body; static struct { int tag; char u[900]; } g_webq[8]; static int g_webn;          /* the last request, and what the web search waits for */
static void plat_http(int tag, const char *u, const char *k, const char *b) { if (b) { free(g_body); g_body = strdup(b); } if ((tag & 15) == HT_WEB) { if (k || strncmp(u, "https://", 8)) abort(); if (g_webn < 8) { snprintf(g_webq[g_webn].u, 900, "%s", u); g_webq[g_webn++].tag = tag; } } if ((tag & 15) == HT_CHAT && b) { if (js_get(js_root(b), "messages") == NULL) { fprintf(stderr, "not JSON\n"); abort(); } g_tag = tag; } if ((tag & 15) == HT_NET) { if (!strstr(u, "/models") || k) abort(); g_net = tag; } }
static int plat_ai_caps(void) { return g_caps; }
static void plat_ai_look(int c) { (void)c; g_look = 1; }
static void plat_ai_shot(void) { g_shot = 1; }
static int g_saved; static unsigned char *g_png; static size_t g_pngn; static char g_key[20];
static int plat_ai_save(const unsigned char *d, size_t n, const char *name, char *where, size_t cap) { (void)name; free(g_png); g_png = (unsigned char *)malloc(n); memcpy(g_png, d, n); g_pngn = n; snprintf(where, cap, "Pictures"); g_saved++; return 1; }
static void press_seen(void);
static int g_rights;
static void plat_ai_click(int i, int x, int y) { g_rights += g_ai_right; (void)i; (void)x; (void)y; press_seen(); }
static char g_typed[2000];
static void plat_ai_type(const char *t) { if (strlen(g_typed) + strlen(t) < sizeof g_typed) strcat(g_typed, t); }
#ifndef STRESS_PEN
static int plat_ai_pen(int how, int x, int y) { if (how == PEN_DOWN && rnd(0, 60) == 0) return 0; g_cx = x; g_cy = y; return 1; }
#endif
static void plat_ai_front(int i, const char *n) { (void)i; (void)n; }
static int g_front = 1, g_keysdown, g_mostdown; static char g_held[400];
static int plat_ai_hold(const char *k, int down) { if (!k) return g_front; if (down && !g_front) return 0; g_keysdown += down ? 1 : -1; if (g_keysdown > g_mostdown) g_mostdown = g_keysdown; if (g_keysdown < 0) abort(); size_t n = strlen(g_held); if (n < 370) sprintf(g_held + n, "%c%s ", down ? '+' : '-', k); return 1; }
static void plat_ai_key(const char *k) { snprintf(g_key, sizeof g_key, "%s", k); }
static void plat_ai_talk(Pet *p) { (void)p; }
static void plat_ai_confirm(const char *plan) { (void)plan; g_yes = 1; }
static void plat_ai_settings(void) { }
static int g_opened, g_updates, g_restarts, g_replaces = 1;
static void plat_open_url(const char *u) { (void)u; g_opened++; }
static void plat_notify(const char *a, const char *b) { (void)a; (void)b; }
static int g_notes, g_pages; static char g_note[3][300];
static void plat_mod_notice(const char *a, const char *b, const char *c) { g_notes++; snprintf(g_note[0], 300, "%s", a); snprintf(g_note[1], 300, "%s", b); snprintf(g_note[2], 300, "%s", c); if (getenv("V")) printf("   [%s] %s\n", a, b); }
static void plat_mod_page(void) { g_pages++; }
static int plat_update(const char *u) { if (!u) { g_restarts++; return 1; } g_updates++; return g_replaces; }
#define TWICE(what, n) do { up_request(what); up_request(what); if ((n) != 1) { printf("a double click on %s did it %d times\n", what, n); bad = 1; } } while (0)
static int updates_once(void)          /* every button of the Updates page, clicked twice */
{
    int bad = 0; strcpy(g_up.tag, "v99.0");
    g_up.st = UP_NEW; TWICE("upget", g_updates); g_up.st = UP_READY; TWICE("uprestart", g_restarts);
    TWICE("uppage", g_opened); g_opened = 0; g_up.opened = 0; g_replaces = 0; g_up.st = UP_NEW; TWICE("upget", g_opened);
    g_up.st = UP_IDLE; return bad;
}
static double g_ac; static int g_specials, g_reached;
static void frame(void)
{
    int legacy = 0, refreshed = 0;
    g_ac += FRAME_DT * 1000.0;
    if (g_ac >= TICK_MS) { g_ac -= TICK_MS; legacy = 1; }
    if (legacy) { refreshed = (++g_tick % 2) == 0; if (refreshed) refresh_plats(); }
    core_frame(legacy, refreshed);
    { static int was, got; if (g_sp.on && !was) g_specials++; if (g_sp.on && g_sp.got > got) g_reached += g_sp.got - got; was = g_sp.on; got = g_sp.on ? g_sp.got : 0; }
}
static double R(double a, double b) { return a + (b - a) * rand() / RAND_MAX; }
static void one(UiStr *u)
{
    static const char *const SIMPLE[] = { "wave", "sit", "jump", "trick", "follow", "stack", "hug", "tag", "look" };
    static const char *const TO[] = { "", ",\"to\":\"everyone\"", ",\"to\":\"rock\"", ",\"to\":[\"Kai\",\"s-button\",\"Nobody\",\"CIRCUIT\"]", ",\"to\":[]", ",\"to\":[1,null]", ",\"to\":[\"all\"]" };
    switch (rnd(0, 9)) {
    case 9: { static const char *const K[] = { "w", "Space", "shift+d", "ctrl", "f13", "", "Left", "ctrl+w" }; ui_add(u, "{\"do\":\"hold\",\"for\":%.2f,\"keys\":[", R(-1, 3)); for (int i = 0, n = rnd(0, 30); i < n; i++) { if (i) ui_add(u, ","); if (rnd(0, 1)) ui_add(u, "\"%s\"", K[rnd(0, 7)]); else ui_add(u, "[\"%s\",%.2f,%.2f]", K[rnd(0, 7)], R(-1, 3), R(-1, 2)); } ui_add(u, rnd(0, 1) ? "]}" : "],\"x\":300,\"y\":200}"); break; }
    case 0: case 1: { ui_add(u, "{\"do\":\"draw\",\"lines\":["); int n = rnd(0, 6) ? rnd(1, 12) : 200;
        for (int i = 0; i < n; i++) { ui_add(u, i ? ",[" : "["); int m = 2 * (rnd(0, 20) ? rnd(0, 9) : 400); for (int k = 0; k < m; k++) ui_add(u, k ? ",%.1f" : "%.1f", R(-20, 130)); ui_add(u, "]"); }
        ui_add(u, "],\"circles\":["); n = rnd(0, 3); for (int i = 0; i < n; i++) ui_add(u, i ? ",[%.1f,%.1f,%.1f]" : "[%.1f,%.1f,%.1f]", R(0, 100), R(0, 100), R(0, 50)); ui_add(u, "]}"); break; }
    case 2: ui_add(u, "{\"do\":\"click\",\"target\":%d}", rnd(0, 9)); break;
    case 3: ui_add(u, "{\"do\":\"click\",\"x\":%d,\"y\":%d,\"after\":%.2f,\"times\":%d}", rnd(-50, SW + 50), rnd(-50, SH + 50), R(0, 1.5), rnd(1, 6)); break;
    case 4: ui_add(u, "{\"do\":\"click\",\"pixel\":[%d,%d],\"name\":\"the thing\"}", rnd(-5, 1300), rnd(-5, 900)); break;
    case 5: ui_add(u, "{\"do\":\"type\",\"text\":\"%s\"},{\"do\":\"key\",\"key\":\"enter\"}", rnd(0, 1) ? "hi" : "a longer text with \\ud83d\\ude00 and \\n some more of it"); break;
    case 6: ui_add(u, "{\"do\":\"%s\",\"times\":%d}", SIMPLE[rnd(0, 8)], rnd(1, 4)); break;
    case 7: ui_add(u, "{\"do\":\"special\"%s}", TO[rnd(0, 6)]); break;
    default: ui_add(u, rnd(0, 1) ? "{\"do\":\"walk\",\"to\":\"left\"}" : "{\"do\":\"wait\",\"after\":0.3}"); break;
    }
}
#ifndef STRESS_MAIN
static void press_seen(void) { }
#define STRESS_MAIN main
#endif
int STRESS_MAIN(int c, char **v)
{
    int seed = c > 1 ? atoi(v[1]) : 1, secs = c > 2 ? atoi(v[2]) : 30, jobs = 0; time_t end = time(NULL) + secs;
    srand(seed); work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = 5; g_cy = 5;
    ai_load(); strcpy(g_ai.key, "k"); g_ai.sw = 4095 & ~AI_MEMORY & ~AI_CHATTER;
    if (updates_once()) return 1;
    while (time(NULL) < end) {
        if (rnd(0, 3) == 0) for (int i = 0; i < WHO_CUSTOM0; i++) if (g_pets[i].alive && rnd(0, 1)) despawn(&g_pets[i]);
        int who = rnd(0, 2) ? rnd(0, WHO_CUSTOM0 - 1) : WHO_CCW; int busy = 0; for (int i = 0; i < WHO_COUNT; i++) busy += g_pets[i].alive;
        if (!g_pets[who].alive && busy < 7) spawn(who, NULL);
        for (int f = rnd(0, 200); f > 0; f--) frame();
        if (rnd(0, 3) == 0 && g_pets[who].alive) uq_begin(&g_pets[who], rnd(1, UQ_WINGS - 1));
        g_ai.sw = (4095 & ~AI_MEMORY & ~AI_CHATTER) ^ (rnd(0, 1) ? AI_ASK : 0) ^ (rnd(0, 5) ? 0 : AI_FANCY);
        char q[40]; snprintf(q, sizeof q, "aisay %d", who); ai_request(q, "draw a house"); jobs++;
        for (int f = 0, max = rnd(0, 4) ? 2500 : rnd(1, 300); f < max; f++) {
            frame();
            if (rnd(0, 1500) == 0) g_pets[rnd(0, WHO_CUSTOM0 - 1)].alive && rnd(0, 1) ? (void)0 : (void)0;
            if (g_look) { g_look = 0; UiStr u = { NULL, 0, 0 }; ui_add(&u, "W\tPaint\nW\tOther\nR\t%d\t%d\t%d\t%d\n", rnd(0, 200), rnd(0, 200), rnd(50, 900), rnd(50, 600)); for (int i = rnd(0, 9); i > 0; i--) ui_add(&u, "E\tbutton\tB%d\t%d\t%d\t%d\t%d\n", i, rnd(0, 900), rnd(0, 500), rnd(1, 300), rnd(1, 80)); ai_seen(u.s); free(u.s); }
            if (g_shot) { g_shot = 0; static uint32_t px[600 * 400]; ai_shot(rnd(0, 4) ? px : NULL, 600, 400, 0, 0, SW, SH); }
            if (g_yes) { g_yes = 0; ai_confirm(rnd(0, 9) != 0); }
            if (g_tag >= 0) {
                int t = g_tag; g_tag = -1; UiStr a = { NULL, 0, 0 }, b = { NULL, 0, 0 };
                ui_add(&a, "{\"say\":\"yams yams\",\"actions\":["); for (int i = 0, n = rnd(1, 5); i < n; i++) { if (i) ui_add(&a, ","); one(&a); } ui_add(&a, "],\"done\":%s%s}", rnd(0, 2) ? "true" : "false", rnd(0, 3) ? "" : rnd(0, 2) ? ",\"keep\":true" : rnd(0, 1) ? ",\"keep\":false" : ",\"keep\":0.3");
                ui_add(&b, "{\"choices\":[{\"message\":{\"content\":"); ui_u8str(&b, a.s); ui_add(&b, "}}]}"); cw_http_done(t, 200, b.s); free(a.s); free(b.s);
            }
            g_front = rnd(0, 40) != 0; if (rnd(0, 900) == 0) g_pets[who].pressed ^= 1;
            if (g_ai.phase == AP_IDLE && g_keysdown) { printf("a key stayed down: %s\n", g_held); return 1; }
            if (!g_keysdown) g_held[0] = 0;
            if (rnd(0, 4000) == 0) { Pet *o = &g_pets[who]; if (o->alive) despawn(o); }
            if (g_ai.phase == AP_IDLE && f > 20) break;
        }
        g_pets[who].pressed = 0; ai_request("aistop", ""); if (g_keysdown) { printf("a key stayed down\n"); return 1; }
    }
    printf("seed %d: %d jobs, %d special moves (%d friends got one), still fine\n", seed, jobs, g_specials, g_reached); return 0;
}
