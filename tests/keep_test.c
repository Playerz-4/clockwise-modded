/* Keys held down together, each by a pet of its own, and jobs that go on until somebody is picked up.
 * cc -O1 -g -w -fsanitize=address,undefined -fno-sanitize=shift,alignment -DCW_AI -DCW_CURSOR_GRAB -Isrc tests/keep_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm -o /tmp/k && /tmp/k */
#define STRESS_MAIN stress_main
static void press_seen(void);
#include "ai_stress.c"
static int g_clicks, g_bad; static void press_seen(void) { g_clicks++; }
#define CHECK(c, ...) do { if (!(c)) { printf("BAD: " __VA_ARGS__); printf("\n"); g_bad = 1; } } while (0)
static const char *g_title = "Game", *g_page = "game.example/play"; static int g_asked, g_confirms; static char g_plan[4000];
static void run(double secs, const char *answer)         /* answer: what the model says every time. NULL: it is silent */
{
    for (int f = 0; f < secs / FRAME_DT; f++) {
        frame();
        if (g_look) { g_look = 0; char b[600]; snprintf(b, sizeof b, "W\t%s\nU\t%s\nR\t100\t100\t800\t500\nE\tbutton\tJump\t300\t300\t60\t30\n", g_title, g_page); ai_seen(b); }
        if (g_shot) { g_shot = 0; static uint32_t px[60 * 40]; ai_shot(px, 60, 40, 0, 0, SW, SH); }
        if (g_yes) { g_yes = 0; g_confirms++; g_plan[0] = 0; UiStr q = { NULL, 0, 0 }; ai_plan(&q); snprintf(g_plan, sizeof g_plan, "%s", q.s ? q.s : ""); free(q.s); ai_confirm(1); }
        if (g_tag >= 0 && answer) {
            int t = g_tag; g_tag = -1; if ((t & 15) != HT_CHAT) continue;
            g_asked++; if (answer[0] == '!') { cw_http_done(t, 429, "{}"); continue; }
            UiStr b = { NULL, 0, 0 }; ui_add(&b, "{\"choices\":[{\"message\":{\"content\":"); ui_u8str(&b, answer); ui_add(&b, "}}]}"); cw_http_done(t, 200, b.s); free(b.s);
        }
    }
}
static void ask(const char *t) { char q[30]; ai_request("aistop", ""); g_tag = -1; g_held[0] = 0; g_asked = g_confirms = g_clicks = g_mostdown = 0; g_front = 1; for (int i = 0; i < WHO_COUNT; i++) g_pets[i].pressed = g_pets[i].dragging = 0; run(3, NULL); snprintf(q, sizeof q, "aisay %d", WHO_TREY); const char *e = ai_request(q, t); CHECK(!e, "could not ask: %s", e); }
int main(int c, char **v)
{
    srand(c > 1 ? atoi(v[1]) : 1); work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = 5; g_cy = 5;
    ai_load(); strcpy(g_ai.key, "k"); strcpy(g_ai.url, "https://x.example/v1"); g_ai.sw = AI_TALK | AI_NAMES | AI_CONTENT | AI_ACT | AI_ASK | AI_STACK | AI_TRICKS | AI_FANCY | AI_SEE | AI_PETS;
    for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
    run(2, NULL); spawn(WHO_TREY, NULL); spawn(WHO_BRANDON, NULL); spawn(WHO_ROCK, NULL); run(4, NULL);

    /* three keys at once, and one of them twice */
    ask("jump forward"); run(9, "{\"say\":\"go\",\"actions\":[{\"do\":\"hold\",\"keys\":[\"W\",\"shift\",[\"space\",0.5,0.2],[\"space\",1.2,0.2]],\"for\":2}],\"done\":true}");
    CHECK(!strcmp(g_held, "+w +shift +space -space +space -space -w -shift "), "held: %s", g_held); CHECK(g_mostdown == 3, "%d keys at once", g_mostdown);
    CHECK(g_hold.c[0][0].who == WHO_TREY && g_hold.c[0][1].who != WHO_TREY && g_hold.c[0][2].who != g_hold.c[0][1].who && g_hold.c[0][2].who == g_hold.c[0][3].who, "not one pet for each key");
    CHECK(g_confirms == 1 && strstr(g_plan, "Hold w for 2 s"), "asked as: %s", g_plan); CHECK(g_ai.phase == AP_IDLE, "did not end");
    /* no shortcuts that close or save something */
    ask("x"); run(14, "{\"say\":\"\",\"actions\":[{\"do\":\"key\",\"key\":\"ctrl+w\"},{\"do\":\"hold\",\"keys\":[\"ctrl\",\"up\"]}],\"done\":true}");
    CHECK(!strcmp(g_held, "+w -w +ctrl +up -ctrl -up "), "ctrl: %s", g_held);
    /* the mouse and a key */
    ask("charge"); run(16, "{\"say\":\"\",\"actions\":[{\"do\":\"hold\",\"keys\":[\"d\"],\"target\":1,\"for\":1}],\"done\":true}"); CHECK(!strcmp(g_held, "+d -d ") && strstr(g_plan, "mouse button on \"Jump\""), "mouse: %s / %s", g_held, g_plan);

    /* held keys need a yes, also with "ask first" off; and the right mouse button */
    g_ai.sw &= ~AI_ASK; ask("jump"); run(9, "{\"say\":\"\",\"actions\":[{\"do\":\"hold\",\"keys\":[\"w\"],\"for\":1}],\"done\":true}"); CHECK(g_confirms == 1 && !strcmp(g_held, "+w -w "), "held without a yes: %d %s", g_confirms, g_held);
    ask("menu"); run(9, "{\"say\":\"\",\"actions\":[{\"do\":\"click\",\"button\":\"right\",\"target\":1}],\"done\":true}"); CHECK(!g_confirms && g_clicks == 1 && g_rights == 1, "right button: %d asked, %d clicks, %d right", g_confirms, g_clicks, g_rights);
    ask("press"); run(9, "{\"say\":\"\",\"actions\":[{\"do\":\"click\",\"target\":1}],\"done\":true}"); CHECK(g_clicks == 1 && g_rights == 1, "a left one was a right one"); g_ai.sw |= AI_ASK;

    /* playing for a long time: far more often than 14 times, asked about once */
#define PLAY "{\"say\":\"wee\",\"keep\":true,\"actions\":[{\"do\":\"hold\",\"keys\":[\"d\",\"space\"],\"for\":1},{\"do\":\"click\",\"target\":1}],\"done\":true}"
    ask("play this"); run(180, PLAY); printf("%d rounds in 3 minutes, asked %d time(s)\n", g_asked, g_confirms);
    CHECK(g_asked > 25 && g_confirms == 1 && g_ai.keep, "%d rounds, %d questions", g_asked, g_confirms); CHECK(strstr(g_body, "last things you did") && strstr(g_body, "You said: wee"), "does not remember");
    /* typing something is asked about again, and so is another web site */
    run(20, "{\"say\":\"\",\"keep\":true,\"actions\":[{\"do\":\"type\",\"text\":\"gg\"}]}"); CHECK(g_confirms >= 2, "typed without asking");
    { int was = g_confirms; g_page = "bank.example/x"; run(12, PLAY); CHECK(g_confirms > was, "went on somewhere else without asking"); g_page = "game.example/play"; }
    /* the user goes to another program: nothing is pressed, nobody asks the model */
    run(6, PLAY); { g_front = 0; run(2, PLAY); g_ai_app = 7; g_title = "Chat"; g_page = "chat.example"; run(6, PLAY); int was = g_asked; CHECK(!g_keysdown, "keys down in the wrong window"); g_front = 1; g_held[0] = 0; run(30, PLAY); CHECK(g_asked == was && !g_held[0] && g_ai.keep, "did something in the wrong window: %d %s", g_asked - was, g_held);
      g_ai_app = 0; g_title = "Game"; g_page = "game.example/play"; run(20, PLAY); CHECK(g_asked > was && g_held[0], "did not go on afterwards"); }
    /* a few bad answers do not end it */
    run(15, "!"); CHECK(g_ai.keep, "gave up"); { int was = g_asked; run(60, PLAY); CHECK(g_asked > was + 3 && g_ai.keep, "did not recover"); }
    /* picked up while a key is down */
    for (int i = 0; i < 4000 && !g_keysdown; i++) run(FRAME_DT * 1.5, PLAY);
    CHECK(g_keysdown, "no key down"); g_pets[WHO_TREY].pressed = 1; run(0.1, PLAY); CHECK(!g_keysdown && g_ai.phase == AP_IDLE, "did not stop at once"); g_pets[WHO_TREY].pressed = g_pets[WHO_TREY].dragging = 0;
    { int was = g_asked; run(20, PLAY); CHECK(g_asked == was, "went on after it was stopped"); }
    /* reacting to a video: only words. Picking up a helper while they think stops it as well */
#define REACT "{\"say\":\"lol\",\"keep\":true,\"actions\":[],\"done\":true,\"friends\":[{\"name\":\"Brandon\",\"say\":\"nice\"}]}"
    ask("react to this"); run(180, REACT); printf("%d reactions in 3 minutes\n", g_asked); CHECK(g_asked > 6 && g_asked < 40 && !g_confirms, "%d reactions", g_asked);
    for (int i = 0; i < 4000 && g_ai.phase != AP_WAIT; i++) run(FRAME_DT * 1.5, NULL);
    CHECK(g_ai.phase == AP_WAIT, "never thinks"); g_pets[WHO_BRANDON].dragging = 1; run(0.1, NULL); g_pets[WHO_BRANDON].dragging = 0; CHECK(!g_ai.keep, "Brandon was picked up and it went on");
    /* for a while only; and over when the model says so */
    ask("for a minute"); run(100, "{\"say\":\"lol\",\"keep\":1,\"actions\":[]}"); CHECK(g_ai.phase == AP_IDLE && g_asked > 2, "does not look at the clock");
    ask("until it ends"); run(20, REACT); run(20, "{\"say\":\"the end\",\"keep\":false,\"actions\":[]}"); CHECK(g_ai.phase == AP_IDLE, "does not know when it is over");
    /* somebody can say something else in the middle of it */
    ask("react"); run(20, REACT); { char q[30]; snprintf(q, sizeof q, "aisay %d", WHO_ROCK); CHECK(!ai_request(q, "hi"), "too busy to listen"); CHECK(!g_ai.keep && g_ai.who == WHO_ROCK, "still at the old job"); }
    puts(g_bad ? "FAILED" : "all good"); return g_bad;
}
