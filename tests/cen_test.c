/* Cen: the helmet comes off and goes back on, stays that way after a restart, the scan, and a lot of time with Cici.
 * cc -O1 -w -Isrc tests/cen_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm */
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
static double g_ac;
static void frame(void) { int l = 0, r = 0; g_ac += FRAME_DT * 1000.0; if (g_ac >= TICK_MS) { g_ac -= TICK_MS; l = 1; } if (l) { r = (++g_tick % 2) == 0; if (r) refresh_plats(); } core_frame(l, r); }
static void wait_(double sec) { for (int f = 0; f < sec / FRAME_DT; f++) frame(); }
int main(int c, char **v)
{
    srand(c > 1 ? atoi(v[1]) : 1); work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = g_cy = 5;
    Pet *p = again(WHO_CEN); wait_(4); OK(p->set == SET_CEN); OK(!wcscmp(alter_item(p), L"Take the helmet off"));
    handle_cmd(p, IDM_ZANDRO); wait_(3); OK(p->set == SET_CENB); OK(!wcscmp(alter_item(p), L"Put the helmet back on"));
    p = again(WHO_CEN); wait_(3); OK(p->set == SET_CENB);                    /* after a restart */
    pet_knock(p, 700, -500, 0); OK(p->rb_on); handle_cmd(p, IDM_ZANDRO); wait_(25); OK(p->set == SET_CEN);        /* told while they fly about: as soon as they stand */
    p = again(WHO_CEN); wait_(3); OK(p->set == SET_CEN);
    for (int q = 0; q < 2; q++) { int did = 0; for (int f = 0; f < 60 / FRAME_DT && !did; f++) { if (uq_free(p) && p->st == ST_STAND) did = start_unique(p) && p->uq == UQ_SCAN; frame(); } OK(did); int n = 0; while (p->uq == UQ_SCAN && n++ < 2000) frame(); OK(p->uq != UQ_SCAN && n > 60); handle_cmd(p, IDM_ZANDRO); wait_(3); }
    Pet *o = again(WHO_CICI), *k = again(WHO_KAI); int with = 0, other = 0, was = 0;
    for (int f = 0; f < 1500 / FRAME_DT; f++) { frame(); int now = p->partner >= 0 ? p->partner + 1 : 0; if (now && now != was) { if (now == WHO_CICI + 1) with++; else other++; } was = now; if (!p->alive) p = again(WHO_CEN); if (!o->alive) o = again(WHO_CICI); if (!k->alive) k = again(WHO_KAI); }
    printf("cen: with Cici %d times, with Kai %d times in 25 minutes, %d bad\n", with, other, bad); OK(with > other && with > 8); { int did = 0; for (int f = 0; f < 300 / FRAME_DT && !did; f++) { if (uq_free(p) && p->st == ST_STAND && o->alive && o->plat == p->plat && fabs(o->px - p->px) < 300) did = start_unique(p) && p->uq == UQ_SCAN; frame(); } frame(); frame(); frame(); if (did) OK(p->uq_a == WHO_CICI); } printf("%d bad\n", bad); return bad != 0;
}
