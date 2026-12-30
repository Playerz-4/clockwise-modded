/* The list of new things on the Updates page: read a release from GitHub (JSON on stdin) and print the page's state.
 * cc -DCW_AI -Isrc tests/news_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm -o /tmp/news */
#define STRESS_MAIN stress_main
#define CW_ASSET "Clockwise-windows-x64.zip"
#include "ai_stress.c"
static void press_seen(void) { }
int main(void)
{
    char *in = (char *)calloc(1, 1 << 20); size_t n = fread(in, 1, (1 << 20) - 1, stdin); in[n] = 0;
    up_answer(200, in);
    UiStr u = { NULL, 0, 0 }; ui_raw(&u, "{", 1); up_state(&u); u.s[u.n - 1] = '}'; puts(u.s); free(u.s);
    static const char *const ODD[] = { "{\"tag_name\":\"v9\",\"body\":null}", "{\"tag_name\":\"v9\"}", "{\"tag_name\":\"v9\",\"body\":\"**New in this\"}", "{\"tag_name\":\"v9\",\"body\":\"## New in 9\\r\\n- a \\\"b\\\" <i>\\r\\n* c\\r\\n## Files\\r\\n- no\"}" };
    for (int i = 0; i < 4; i++) { u.s = NULL; u.n = u.cap = 0; up_answer(200, ODD[i]); up_state(&u); puts(u.s); free(u.s); }
    return 0;
}
