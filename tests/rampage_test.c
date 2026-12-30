/* Verity's rampage: told to in the menu, he gets nearly everybody (ten at most) in seconds, over windows too, only with the cheese pull switched on;
 * and whatever stops him in the middle of it leaves nobody in pieces who is not dead, and nobody in the air.
 * cc -O2 -w -Isrc tests/rampage_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm; run it with a seed */
#define main test_core_main
#include "test_core.c"
#undef main
static double g_ac;
static void frame(void)
{
    int legacy = 0, refreshed = 0;
    g_ac += FRAME_DT * 1000.0;
    if (g_ac >= TICK_MS) { g_ac -= TICK_MS; legacy = 1; }
    if (legacy) { refreshed = (++g_tick % 2) == 0; if (refreshed) refresh_plats(); }
    core_frame(legacy, refreshed);
    if (legacy) { int rc[4]; bl_step(&g_blood, NULL, 0); bl_draw(&g_blood, g_blood_bits, rc); }
}
static int dead(void) { int n = 0; for (int i = 0; i < WHO_COUNT; i++) n += g_pets[i].alive && g_pets[i].dead; return n; }
int main(int c, char **v)
{
    int seed = c > 1 ? atoi(v[1]) : 1, bad = 0; work_r = SW; work_b = WORK_B; nwins = seed % 2 ? 2 : 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = g_cy = 5; g_uq_hold_random = 1;
    for (int stop = c > 2 ? atoi(v[2]) : 0; stop < (c > 2 ? atoi(v[2]) + 1 : 5); stop++) {              /* 0: nothing stops him; 1 picked up, 2 knocked over, 3 sent home, 4 everybody else sent home */
        srand(seed * 10 + stop); for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
        spawn(WHO_VERITY, NULL); Pet *m = &g_pets[WHO_VERITY]; for (int i = 0, n = 0; n < 12; i++) { int w = (i * 7 + i / WHO_CUSTOM0 + seed) % WHO_CUSTOM0; if (!g_pets[w].alive) { spawn(w, NULL); n++; } }
        for (int f = 0; f < 60 * 15; f++) frame(); for (int k = 0; k < 6000 && !uq_free(m); k++) frame();
        g_cheese = 0; handle_cmd(m, IDM_RAMPAGE); if (g_sp.on) { printf("seed %d: rampage with the cheese pull off\n", seed); bad++; }
        g_cheese = 1; handle_cmd(m, IDM_RAMPAGE); int f = 0, t0 = 0, at = 60 * 3 + rnd(60, 420), leap = 0;
        for (; f < 60 * 120 && (g_sp.on || m->uq == UQ_MONSTER); f++) {
            frame(); leap |= m->uq == UQ_MONSTER && m->uq_ph == RAMP_LEAP; if (!t0 && m->uq == UQ_MONSTER) t0 = f;
            if (f != t0 + at || !t0 || !stop) continue;
            if (stop == 1) { m->down_x = (int)m->px; m->down_y = (int)m->py; begin_drag(m); for (int k = 0; k < 60; k++) frame(); end_drag(m); } else if (stop == 2) force_ragdoll(m); else if (stop == 3) { despawn(m); break; } else for (int i = 0; i < WHO_COUNT; i++) if (i != WHO_VERITY && g_pets[i].alive) despawn(&g_pets[i]);
        }
        int n = dead(); for (int k = 0; k < 60 * 15; k++) frame();
        if (!stop && (n < 7 || f > 60 * 60)) { printf("seed %d: only %d, %d frames\n", seed, n, f); bad++; } if (n > RAMP_MAX) { printf("seed %d: %d of them\n", seed, n); bad++; }
        for (int i = 0; i < WHO_COUNT; i++) { Pet *p = &g_pets[i]; if (p->alive && ((p->cut && !p->dead) || (p->st == ST_BRIDGE && p->pup == PUP_MONSTER))) { printf("seed %d stop %d: %d in pieces or held\n", seed, stop, i); bad++; } }
        if (g_ramp.on >= 0 || (m->alive && !m->dead && !m->rb_on && m->set != SET_VERITY)) { printf("seed %d stop %d: still on it\n", seed, stop); bad++; }
        handle_cmd(NULL, IDM_REVIVE_ALL); for (int k = 0; k < 60 * 10; k++) frame(); for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive && g_pets[i].cut) { printf("seed %d stop %d: %d not whole again\n", seed, stop, i); bad++; }
        printf("rampage %d/%d: %d in %.0f s%s\n", seed, stop, n, (f - t0) / 60.0, leap ? ", over the windows" : "");
    }
    return bad != 0;
}
