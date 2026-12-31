/* Trey comes with cat ears and the cat tail on. Taken off they stay off, and whoever dressed him before this keeps that.
 * cc -O1 -w -Isrc tests/trey_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm */
#include <wchar.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static struct { wchar_t s[60], k[40], v[260]; } T[4000]; static int NT;        /* the settings file */
static wchar_t *at_(const wchar_t *s, const wchar_t *k, int make) { for (int i = 0; i < NT; i++) if (!wcscmp(T[i].s, s) && !wcscmp(T[i].k, k)) return T[i].v; if (!make) return NULL; wcsncpy(T[NT].s, s, 59); wcsncpy(T[NT].k, k, 39); return T[NT++].v; }
static int ini_get(const wchar_t *s, const wchar_t *k, int d) { wchar_t *v = at_(s, k, 0); return v ? (int)wcstol(v, NULL, 10) : d; }
static void ini_put(const wchar_t *s, const wchar_t *k, int v) { swprintf(at_(s, k, 1), 260, L"%d", v); }
static void ini_gets(const wchar_t *s, const wchar_t *k, wchar_t *o, int cap) { wchar_t *v = at_(s, k, 0); wcsncpy(o, v ? v : L"", (size_t)cap - 1); o[cap - 1] = 0; }
static void ini_puts(const wchar_t *s, const wchar_t *k, const wchar_t *v) { wcsncpy(at_(s, k, 1), v, 259); }
#define OWN_INI
#define OWN_TEXTS
#define main test_core_main
#include "test_core.c"
#undef main
static int bad;
#define OK(x) do { if (!(x)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
static Pet *again(int who) { Pet *p = &g_pets[who]; if (p->alive) despawn(p); spawn(who, NULL); return p; }        /* as if the program was started again */
int main(int c, char **v)
{
    work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = g_cy = 5;
    Pet *p = again(WHO_TREY); OK(p->acc[SLOT_HEAD] == ACC_EARS && p->acc[SLOT_BACK] == ACC_TAIL && has_ears(p) && has_tail(p)); OK(p->acc[SLOT_FACE] < 0 && p->acc[SLOT_NECK] < 0);
    p = again(WHO_TREY); OK(p->acc[SLOT_HEAD] == ACC_EARS && p->acc[SLOT_BACK] == ACC_TAIL);
    handle_cmd(p, IDM_ACC + ACC_EARS); OK(!has_ears(p) && has_tail(p)); p = again(WHO_TREY); OK(!has_ears(p) && has_tail(p));             /* one of them off */
    handle_cmd(p, IDM_ACC + ACC_TAIL); OK(!has_tail(p)); p = again(WHO_TREY); OK(p->acc[SLOT_HEAD] < 0 && p->acc[SLOT_BACK] < 0);          /* both */
    handle_cmd(p, IDM_ACC + ACC_EARS); p = again(WHO_TREY); OK(has_ears(p) && !has_tail(p));                                                /* and on again */
    NT = 0; p = again(WHO_TREY); handle_cmd(p, IDM_ACC_CLEAR); p = again(WHO_TREY); OK(p->acc[SLOT_HEAD] < 0 && p->acc[SLOT_BACK] < 0);
    NT = 0; ini_puts(CHARS[WHO_TREY].name, L"head", cw_acc[ACC_HALO].name); p = again(WHO_TREY); OK(p->acc[SLOT_HEAD] == ACC_HALO && has_tail(p));      /* from an older version, with something on his head */
    NT = 0; for (int i = 0; i < WHO_CUSTOM0; i++) if (i != WHO_TREY) { p = again(i); for (int k = 0; k < SLOT_COUNT; k++) OK(p->acc[k] < 0); despawn(p); }      /* nobody else */
    printf("trey: %d bad\n", bad); return bad != 0;
}
