/* .clockchar files come from strangers: the reader must survive every broken one.
 * cc -g -O1 -fsanitize=address,undefined -Isrc tests/clockchar_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm -o /tmp/cct && /tmp/cct [seconds] [seed] */
#define main test_core_main
#include "test_core.c"
#undef main
#include <time.h>

static unsigned char *good(size_t *len)      /* a small valid character, its pictures stored without compression */
{
    unsigned long pic = CW_CPIX * 4, blocks = (pic + 65534) / 65535;
    unsigned char *f = (unsigned char *)malloc(4096 + 6 * (4 + pic + blocks * 5)), *w = f;
    w += sprintf((char *)w, "CWC1\nname=T\xc3\xa9st \xf0\x9f\x98\x80\naction=1\nsize=100\njoints=120,100,100,130,140,130,110,200,130,200\n");
    for (int i = 0; i < CW_CATS; i++) w += sprintf((char *)w, "%s=hello\tok \xc3\xa9\n", CW_CAT_KEY[i]);
    *w++ = '\n';
    for (int p = 0; p < 6; p++) {
        unsigned long z = pic + blocks * 5, left = pic, at = 0;
        for (int i = 0; i < 4; i++) *w++ = (unsigned char)(z >> (8 * i));
        while (left) {
            unsigned long k = left > 65535 ? 65535 : left; left -= k;
            *w++ = !left; *w++ = (unsigned char)k; *w++ = (unsigned char)(k >> 8); *w++ = (unsigned char)~k; *w++ = (unsigned char)(~k >> 8);
            for (; k; k--, at++) { int x = (int)(at / 4 % CW_CW), y = (int)(at / 4 / CW_CW); *w++ = x > 90 && x < 150 && y > 40 * p && y < 40 * p + 80 ? 255 : 0; }
        }
    }
    *len = (size_t)(w - f);
    return f;
}
static const char *try_it(const unsigned char *d, size_t n)      /* in a block of exactly its size, so a read past the end is caught */
{
    unsigned char *c = (unsigned char *)malloc(n ? n : 1); memcpy(c, d, n);
    const char *e = cw_custom_set(0, c, n);
    free(c);
    return e;
}
int main(int argc, char **argv)
{
    size_t n; unsigned char *g = good(&n), *b = (unsigned char *)malloc(n + 64);
    const char *e = try_it(g, n);
    if (e) { printf("the good one was refused: %s\n", e); return 1; }
    if (g_cust[0].raw_len != n || memcmp(g_cust[0].raw, g, n)) { printf("it is not kept as it was\n"); return 1; }
    size_t head = 0; while (memcmp(g + head, "\n\n", 2)) head++;
    int tries = 0, taken = 0; time_t end = time(NULL) + (argc > 1 ? atoi(argv[1]) : 20);
    srand(argc > 2 ? atoi(argv[2]) : 7);
    for (size_t k = 0; k <= head + 8; k++, tries++) if (!try_it(g, k)) { printf("a file cut at %lu was taken\n", (unsigned long)k); return 1; }
    while (time(NULL) < end) {
        size_t m = n; memcpy(b, g, n);
        for (int c = 1 + rand() % 6; c > 0; c--) {
            size_t at = (size_t)rand() % (rand() % 4 ? head + 12 : n);
            switch (rand() % 5) {
            case 0: b[at] = (unsigned char)rand(); break;
            case 1: b[at] = "\n\t=,-9\0\xff\xf0 "[rand() % 10]; break;
            case 2: { size_t k = 1 + (size_t)rand() % 40; if (at + k < m) { memmove(b + at, b + at + k, m - at - k); m -= k; } break; }
            case 3: m = at + (size_t)rand() % 64; if (m > n) m = n; break;
            default: { const char *v[] = { "action=-7\n", "action=999999999999\n", "size=-1\n", "joints=nan,inf,-inf,1e99,,,,,,\n", "name=\n", "idle=\t\t\t\n", "action=\n" }; const char *s = v[rand() % 7]; if (at + strlen(s) < m) memcpy(b + at, s, strlen(s)); }
            }
            if (!m) break;
        }
        tries++; taken += !try_it(b, m);
    }
    printf("%d files read, %d of the changed ones still were characters\n", tries, taken);
    cw_custom_free(0); free(g); free(b);
    return 0;
}
