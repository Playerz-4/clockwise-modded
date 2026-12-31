/* Verity's rampage: told to in the menu, he gets nearly everybody (ten at most) in seconds, over windows too, only with the cheese pull switched on;
 * and whatever stops him in the middle of it leaves nobody in pieces who is not dead, and nobody in the air.
 * cc -O2 -w -Isrc tests/rampage_test.c src/frames_data.c src/art_blobs.c src/puff.c -lm; run it with a seed (and 5: only the duels with Seth, 0 to 4: only that rampage) */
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
    if (c <= 2 || atoi(v[2]) == 5) {                                       /* Seth against him: caught, or he gets bored; either way both are free afterwards. A second rampage finds the new ones, too */
        int none = 0, won = 0, lost = 0, n = 0; const char *pics = getenv("PICS");
        for (int k = 0; k < 14; k++) {
            srand(seed * 100 + k); for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
            spawn(WHO_VERITY, NULL); spawn(WHO_SETH, NULL); Pet *m = P(WHO_VERITY), *o = P(WHO_SETH); int f = 0, duel = 0, held = 0, ramp = k % 3 == 2; g_cheese = ramp; g_duel.bored = 0;
            for (; f < 6000 && !(uq_free(m) && uq_free(o) && o->plat == m->plat && f > 400); f++) frame();
            int w = WHO_SETH; if (ramp) handle_cmd(m, IDM_RAMPAGE); else { sp_start(m, &w, 1); g_sp.toss = 1; }
            for (f = 0; f < 60 * 60 && (g_sp.on || m->uq == UQ_MONSTER); f++) {
                frame(); int in = m->uq == UQ_MONSTER && m->uq_ph == MON_DUEL; duel += in; held |= m->uq == UQ_MONSTER && m->uq_ph == 3 && duel;
                if (pics && k == atoi(pics) && in && duel % 7 == 0 && n < 45) { char fn[300]; snprintf(fn, sizeof fn, "%s/d%02d.ppm", getenv("OUT"), n++); FILE *g = fopen(fn, "wb"); compose(); fprintf(g, "P6 420 300 255\n"); for (int y = SH - 300; y < SH; y++) for (int x = (int)g_duel.c - 210; x < (int)g_duel.c + 210; x++) { uint32_t q = x >= 0 && x < SW ? fb[y][x] : 0; fputc(q >> 16, g); fputc(q >> 8 & 255, g); fputc(q & 255, g); } fclose(g); }
                if (k == 9 && duel == 100) pet_knock(m, 300, -300, 0);
                if (k == 10 && duel == 100) despawn(o);
            }
            if (k == 9 || k == 10) { for (f = 0; f < 60 * 12; f++) frame(); } else if (duel < 20) { if (!m->plat && !o->plat) { printf("seed %d: no duel (%d) px %.0f %.0f st %d uq %d alive %d dead %d frames %d\n", seed, k, m->px, o->px, o->st, m->uq, o->alive, o->dead, f); none++; } } else if (held) lost++; else if (!g_duel.bored) { printf("seed %d: somebody came between them after %d\n", seed, duel); none++; } else { won++; if (duel < 290 || o->dead) { printf("seed %d: bored after %d\n", seed, duel); bad++; } }
            if (o->alive && o->st == ST_BRIDGE && o->pup == PUP_MONSTER) { printf("seed %d: Seth stays in the duel (%d)\n", seed, k); bad++; }
            for (f = 0; f < 60 * 6; f++) frame(); if (m->alive && !m->rb_on && m->st == ST_STAND && !m->uq && fabs(m->angle) > 0.2) { printf("seed %d: he stays tilted\n", seed); bad++; }
        }
        printf("duels %d: %d won, %d caught\n", seed, won, lost); if (!won || none > 4) bad++;       /* (now and then somebody has thrown Seth off his feet just before) */
        handle_cmd(NULL, IDM_REVIVE_ALL); g_cheese = 1; for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive) despawn(&g_pets[i]);
        memset(g_ramp.off, 1, sizeof g_ramp.off); spawn(WHO_VERITY, NULL); spawn(WHO_TREY, NULL); spawn(WHO_CICI, NULL); for (int f = 0; f < 60 * 12; f++) frame();
        Pet *m = P(WHO_VERITY); for (int f = 0; f < 6000 && !(uq_free(m) && sc_free(P(WHO_TREY)) && sc_free(P(WHO_CICI))); f++) frame(); handle_cmd(m, IDM_RAMPAGE); if (!g_sp.on) { printf("seed %d: nobody here, says he\n", seed); bad++; }
        for (int f = 0; f < 60 * 60 && (g_sp.on || m->uq == UQ_MONSTER); f++) frame();
        for (int q = 0; q < 3 && dead() < 2; q++) {      /* (somebody got in his way: once more. New ones he can't find he never finds) */
            handle_cmd(NULL, IDM_REVIVE_ALL); for (int f = 0; f < 60 * 12; f++) frame(); if (!m->alive) spawn(WHO_VERITY, NULL); if (!P(WHO_TREY)->alive) spawn(WHO_TREY, NULL); if (!P(WHO_CICI)->alive) spawn(WHO_CICI, NULL);
            for (int f = 0; f < 6000 && !(uq_free(m) && sc_free(P(WHO_TREY)) && sc_free(P(WHO_CICI))); f++) frame(); handle_cmd(m, IDM_RAMPAGE); for (int f = 0; f < 60 * 60 && (g_sp.on || m->uq == UQ_MONSTER); f++) frame();
        }
        if (dead() < 2) { printf("seed %d: only %d of the new ones\n", seed, dead()); bad++; }
    }
    for (int stop = c > 2 ? atoi(v[2]) : 0; stop < (c > 2 ? atoi(v[2]) + 1 : 5) && stop < 5; stop++) {              /* 0: nothing stops him; 1 picked up, 2 knocked over, 3 sent home, 4 everybody else sent home */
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
