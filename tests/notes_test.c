/* "Pets look at your screen on their own": they say or do something of their own (never with the computer), tell a friend who
 * is named there, and follow what stands in a text box for them, once, after asking.
 * cc -g -O1 -w -fsanitize=address,undefined -fno-sanitize=shift,alignment -DCW_AI -DCW_CURSOR_GRAB -Isrc tests/notes_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm */
#define STRESS_MAIN ai_stress_main
#include "ai_stress.c"
static int g_presses; static void press_seen(void) { g_presses++; }
static int bad, looks, asked; static char screen_[2000], reply[900];
#define OK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); bad++; } } while (0)
static void answer(void) { UiStr b = { NULL, 0, 0 }; int t = g_tag; g_tag = -1; asked++; ui_add(&b, "{\"choices\":[{\"message\":{\"content\":"); ui_u8str(&b, reply); ui_add(&b, "}}]}"); cw_http_done(t, 200, b.s); free(b.s); }
static void run(double s, int stop_at) { for (int f = 0; f < s / FRAME_DT && g_ai.phase != stop_at; f++) { frame(); if (g_look) { g_look = 0; looks++; ai_seen(screen_); } if (g_shot) { g_shot = 0; static uint32_t px[600 * 400]; ai_shot(px, 600, 400, 0, 0, SW, SH); } if (g_tag >= 0) answer(); } }
int main(void)
{
    srand(1); work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = 5; g_cy = 5; ai_load();
    for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
    spawn(WHO_TREY, NULL); spawn(WHO_KAI, NULL); spawn(WHO_BREAD, NULL);
    strcpy(g_ai.key, "k"); g_ai.sw = AI_DEFAULT & ~AI_MEMORY;
    ai_request("aiall 1", ""); OK(!(g_ai.sw & AI_NOTES)); ai_request("aiall 0", ""); OK(!(g_ai.sw & AI_NOTES)); g_ai.sw = AI_TALK | AI_ASK;
    snprintf(screen_, sizeof screen_, "W\tNotepad\nR\t0\t0\t900\t600\nE\ttext box\ttext box (contains: x)\t0\t0\t800\t500\nT\tkai press the button for me\nE\tbutton\tGo\t300\t520\t100\t40\n");
    run(200, -1); OK(!looks && !asked);                                                        /* off: nothing is looked at */
    ai_request("aisw 4096", ""); OK((g_ai.sw & AI_ACT) && (g_ai.sw & AI_CONTENT) && (g_ai.sw & AI_ASK)); ai_request("aiall 1", ""); OK(g_ai.sw & AI_NOTES); ai_request("aiall 0", ""); OK(!(g_ai.sw & AI_NOTES));
    ai_request("aisw 4096", ""); g_ai.sw &= ~AI_ASK;                                           /* even without "ask first" */
    strcpy(reply, "{\"say\":\"\",\"actions\":[],\"done\":true}"); run(200, -1); OK(looks >= 3 && asked == 1);        /* the same text is asked about once */
    /* now it is for them: the one who was called, after a question */
    strcpy(reply, "{\"say\":\"on it\",\"note\":\"Kai press the  button\",\"actions\":[{\"do\":\"click\",\"target\":2}],\"done\":true}"); strcat(screen_, "T\tkai press it!\n");
    int was = g_presses; run(300, AP_CONFIRM); OK(g_ai.phase != AP_CONFIRM);                   /* words that are not there like this: nothing happens */
    strcpy(reply, "{\"say\":\"on it\",\"note\":\"Kai press the button\",\"actions\":[{\"do\":\"click\",\"target\":2}],\"done\":true}"); strcat(screen_, "T\tplease\n");
    run(300, AP_CONFIRM); OK(g_ai.phase == AP_CONFIRM && g_ai.who == WHO_KAI && g_presses == was); ai_confirm(1); run(60, AP_IDLE); OK(g_presses == was + 1);
    strcat(screen_, "T\tand more\n"); run(300, -1); OK(g_presses == was + 1 && g_ai.phase != AP_CONFIRM);               /* not a second time */
    /* a mail that says so, without a text box: whatever the model makes of it, nothing is done with the computer */
    was = g_presses; snprintf(screen_, sizeof screen_, "W\tMail\nR\t0\t0\t900\t600\nE\ttext\tkai press the button\t0\t0\t800\t500\nE\tbutton\tGo\t300\t520\t100\t40\n"); run(300, -1); OK(g_presses == was && g_ai.phase != AP_CONFIRM);
    strcpy(reply, "{\"say\":\"ooh a mail\",\"actions\":[{\"do\":\"click\",\"target\":2},{\"do\":\"type\",\"text\":\"x\"},{\"do\":\"key\",\"key\":\"enter\"},{\"do\":\"screenshot\"},{\"do\":\"jump\"}],\"done\":false}"); strcat(screen_, "E\ttext\tnew\t0\t0\t9\t9\n");
    g_ai.sw |= AI_TRICKS;
    { int own = 0, a = asked; for (int f = 0; f < 400 / FRAME_DT; f++) { frame(); if (g_look) { g_look = 0; ai_seen(screen_); } if (g_tag >= 0) answer(); if (g_ai.notes == 3) { own++; OK(!ai_busy() && g_ai.phase == AP_DO); for (int i = 0; i < g_ai.nact; i++) OK(g_ai.act[i].kind > AA_WINDOW); if (bad > 5) return 1; } } OK(own && asked > a && g_presses == was); }
    /* a friend's name on the screen: they are told, and answer. "breadcrumbs" is nobody */
    OK(ai_named("hi Bread!", WHO_BREAD) && !ai_named("breadcrumbs", WHO_BREAD) && ai_named("TREY", WHO_TREY));
    crew_none(&g_ai.names); strcpy(reply, "{\"say\":\"\",\"tell\":{\"name\":\"Kai\",\"say\":\"your name is up there\",\"answer\":\"no way that is me\"},\"actions\":[],\"done\":true}");
    { int told = 0, back = 0; for (int f = 0; f < 3000 / FRAME_DT && !(told && back); f++) { if (f % 9000 == 0) { strcat(screen_, "E\ttext\tkai\t0\t0\t9\t9\n"); crew_none(&g_ai.names); } frame(); if (g_look) { g_look = 0; ai_seen(screen_); } if (g_tag >= 0) { if (g_ai.who != WHO_KAI) OK(crew_has(&g_ai.named, WHO_KAI)); answer(); }
        for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive && g_pets[i].b_life > 0) { if (wcsstr(g_heard[i], L"up there")) told = 1 + i; if (wcsstr(g_heard[i], L"no way that is me")) back = 1 + i; } }
      OK(told && told != 1 + WHO_KAI && back == 1 + WHO_KAI); }
    /* with eyes: a picture goes along */
    was = asked; g_ai.sw |= AI_SEE; strcat(screen_, "E\ttext\tmore\t0\t0\t9\t9\n"); strcpy(reply, "{\"say\":\"\",\"actions\":[],\"done\":true}"); run(420, -1); OK(asked == was + 1);      /* (not every little change: up to 240 s, and up to 120 s to the next look) */
    /* the user can talk to somebody while one is having a look */
    g_ai.sw |= AI_TALK; g_ai.notes_t = 0; g_ai.notes_seen = 0; for (int f = 0; f < 4000 && g_ai.notes != 1; f++) frame(); OK(g_ai.notes == 1 && !ai_busy()); OK(!ai_request("aisay 0", "hello")); OK(!g_ai.notes && ai_busy());
    { Pet *v = &g_pets[WHO_VERITY]; if (!v->alive) spawn(WHO_VERITY, NULL); run(20, -1); const wchar_t *hi = L"Hello, I'm Verity, your personal helper friend! Ask me anything; I know everything!";      /* his voice: when he says that, not twice in a row, and not when it is switched off */
      g_voice_at = 0; g_say_keep[WHO_VERITY] = 0; int n = g_sounds[2]; say(v, hi, 50); OK(v->b_life >= 6 * TPS); say(v, hi, 50); OK(g_sounds[2] == n + 1); say(v, L"Something.", 50); OK(v->b_life >= 6 * TPS); say(&g_pets[WHO_TREY], hi, 50); OK(g_sounds[2] == n + 1);
      for (int k = 0; k < 3; k++) { despawn(v); n = g_sounds[2]; spawn(WHO_VERITY, NULL); run(12, -1); OK(g_sounds[2] == n + 1); }      /* every time he is brought in */
      g_voice_at = 0; g_say_keep[WHO_VERITY] = 0; n = g_sounds[2]; handle_cmd(NULL, IDM_VOICE); say(v, hi, 50); OK(!g_voice && g_sounds[2] == n); handle_cmd(NULL, IDM_VOICE); OK(g_voice); }
    { /* everyone at once: one request, everybody thinks at the same moment, everybody answers */
      ai_end(); g_ai.sw = AI_TALK; for (int i = 0; i < 5; i++) if (!g_pets[i].alive) spawn(i, NULL); run(20, -1); int n = asked, live = 0, hm = 0, said = 0; UiStr r = { NULL, 0, 0 }; ui_add(&r, "{\"all\":[");
      for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) { ui_add(&r, live++ ? ",{\"name\":\"" : "{\"name\":\""); ai_w8(&r, CHARS[i].name); ui_add(&r, "\",\"say\":\"everyone line %d\"}", i); } ui_add(&r, "]}"); snprintf(reply, sizeof reply, "%s", r.s); free(r.s);
      memset(g_heard, 0, sizeof g_heard); g_tag = -1; handle_cmd(NULL, IDM_TALKALL); OK(g_ai.writing && g_all.on == 1); ai_talk(g_ai.writing - 1, "hello all of you"); OK(g_ai.notes == 5 && ai_busy());
      for (int f = 0; f < 200; f++) { frame(); int now = 0; for (int i = 0; i < WHO_COUNT; i++) now += g_pets[i].alive && g_pets[i].b_life > 0 && !wcsncmp(g_heard[i], L"hmm", 3); if (now > hm) hm = now; } OK(hm >= live - 1);      /* (one of them may be busy shouting about a yam) */
      if (g_tag >= 0) answer(); static char got[WHO_COUNT]; for (int f = 0; f < 60 / FRAME_DT; f++) { frame(); for (int i = 0; i < WHO_COUNT; i++) got[i] |= wcsstr(g_heard[i], L"everyone line") != NULL; } for (int i = 0; i < WHO_COUNT; i++) said += got[i];
      OK(said == live && asked == n + 1 && !ai_busy() && live >= 5); if (said != live) printf("%d hmm, %d of %d answered, asked %d, n %d, note %s, %s\n", hm, said, live, asked - n, g_ai.ntalk, g_ai.note, reply);
      char k[40] = "Backspace"; ai_key_name(k, 40); OK(!strcmp(k, "backspace")); strcpy(k, "CTRL+A"); ai_key_name(k, 40); OK(!strcmp(k, "selectall")); strcpy(k, "Page_Down"); ai_key_name(k, 40); OK(!strcmp(k, "pagedown")); strcpy(k, "Enter key"); ai_key_name(k, 40); OK(!strcmp(k, "enter")); }
    { /* quitting: everybody waves first */
      int live = 0, waved = 0; for (int i = 0; i < WHO_COUNT; i++) live += g_pets[i].alive; g_quit_flag = 0; handle_cmd(NULL, IDM_QUIT); OK(!g_quit_flag); int f = 0;
      for (; f < 8 / FRAME_DT && !g_quit_flag; f++) { frame(); int k = 0; for (int i = 0; i < WHO_COUNT; i++) k += g_pets[i].alive && g_pets[i].st == ST_BYE; if (k > waved) waved = k; }
      OK(g_quit_flag && waved == live && f * FRAME_DT > 1.5 && f * FRAME_DT < 5.5); if (waved != live) printf("%d of %d waved\n", waved, live); }
    printf("notes: %d looks, asked %d times, %d bad\n", looks, asked, bad); return bad != 0;
}
