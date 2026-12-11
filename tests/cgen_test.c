/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Phreak-o-Mat */
/* CHORD GEN (firmware/src/cgen.c), each track's chord generator, on the real sequencer, chord and voice code:
 *   off        GEN OFF: nothing; a kit (DRUM) never plays one
 *   rate       RATE 1/4 at 120 BPM: a chord at PLAY, then every 0.5 s; DENS 0: none
 *   chords     the track's CHRD (DIA7: four notes, every one in its scale), OFF: DIA3; MONO: the root alone
 *   spread     SPRD 0: the tonic only; BIAS - lower degrees than BIAS +
 *   deja vu    DJVU 64 (locked): the loop of LEN repeats exactly; DJVU 0: new degrees
 *   jitter     JIT: chords later than the tick, never before
 *   vlead      VLEAD ON: smaller jumps between chords than OFF
 *   stop       PLAY's stop and GEN OFF let the chord go
 *   project    the settings and the loop through a project (PB_CGEN)
 * Run by tests/run_tests.sh. */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int bad_cg;
static void ck(const char *what, int ok)
{
    printf("cgen: %-96s %s\n", what, ok ? "ok" : "FAIL");
    bad_cg += !ok;
}
static uint32_t cg_gated(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++) n += t->v[i].active && t->v[i].gate;
    return n;
}
static void fresh(void)
{
    uint32_t k;
    ui_power_on();
    song.g[G_BPM] = 120;
    for (k = 0; k < NTRK; k++) {
        cgen_defaults(k);
        trk[k].p[P_VOICE] = V_POLY; trk[k].p[P_SCALE] = 1; trk[k].p[P_ROOT] = 0;   /* C major */
        trk[k].p[P_CHRD] = CH_DIA7;
        trk[k].p[P_SUS] = 127;
    }
}
/* run s seconds playing; returns the chords track k played (chord_last.gen steps), their blocks in at[] */
static uint32_t run(uint32_t k, double s, uint32_t *at, uint32_t nmax, uint8_t *roots)
{
    uint32_t b, n = 0, g = chord_last[k].gen, nb = (uint32_t)(s * FS / CTL);
    for (b = 0; b < nb; b++) {
        events_block(CTL);
        if (chord_last[k].gen != g) {
            g = chord_last[k].gen;
            if (n < nmax) {
                if (at) at[n] = b;
                if (roots) roots[n] = chord_last[k].root;
            }
            n++;
        }
    }
    return n;
}
static void play(void) { transport_req = 1; events_block(CTL); }
static void stop(void) { transport_req = 2; events_block(CTL); }

int main(void)
{
    uint32_t at[64], n, i;
    uint8_t roots[64];

    fresh(); play();
    n = run(0, 2.0, 0, 0, 0);
    ck("GEN OFF: no chord", n == 0u && !cg_gated(&trk[0]));
    stop();

    fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_RATE] = 2;      /* 1/4 */
    play();
    n = run(0, 2.02, at, 64, 0) + 1u;                           /* (+ the one at PLAY, in play()'s block) */
    printf("    RATE 1/4: %u chords in 2 s, apart %u %u blocks\n", n, at[1] - at[0], at[2] - at[1]);
    ck("RATE 1/4 at 120 BPM: a chord at PLAY, then every 0.5 s", n == 5u && (at[1] - at[0]) == (uint32_t)(0.5 * FS / CTL + 0.5) &&
       cg_gated(&trk[0]) == 4u);
    {
        int ok = chord_last[0].n == 4u;
        for (i = 0; i < chord_last[0].n; i++)
            ok &= (SCALE_MASK[1] >> (chord_last[0].note[i] % 12u)) & 1u;
        ck("CHRD DIA7: four notes, all in C major", ok);
    }
    stop();
    ck("PLAY's stop: its chord let go", !cg_gated(&trk[0]));

    fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_RATE] = 2; trk[0].p[P_CHRD] = CH_OFF;
    play(); run(0, 0.2, 0, 0, 0);
    ck("CHRD OFF: the scale's triad (DIA3)", chord_last[0].n == 3u && cg_gated(&trk[0]) == 3u);
    cg_set[0][CG_ON] = 0; events_block(CTL);
    ck("GEN OFF while it plays: its chord let go", !cg_gated(&trk[0]));
    stop();

    fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_RATE] = 0; cg_set[0][CG_DENS] = 0;
    play();
    ck("DENS 0: none", run(0, 1.0, 0, 0, 0) == 0u && !cg_gated(&trk[0]));
    stop();

    fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_RATE] = 0; cg_set[0][CG_SPRD] = 0;
    play(); n = run(0, 1.5, 0, 64, roots);
    {
        int ok = n > 8u;
        for (i = 0; i < n && i < 64u; i++) ok &= roots[i] == 60u;
        ck("SPRD 0: the tonic only (C4)", ok);
    }
    stop();

    {   /* BIAS: the mean degree low (-64) and high (+63) */
        double m[2];
        uint32_t s;
        for (s = 0; s < 2u; s++) {
            uint32_t j, sum = 0, cnt = 0;
            fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_RATE] = 0; cg_set[0][CG_SPRD] = 127;
            cg_set[0][CG_BIAS] = s ? 63 : -64; trk[0].p[P_CHRD] = CH_DIA3;
            play(); n = run(0, 8.0, 0, 64, roots);
            for (j = 0; j < 64u && j < n; j++) { sum += roots[j]; cnt++; }
            m[s] = (double)sum / cnt;
            stop();
        }
        printf("    BIAS -64: mean root %.1f, +63: %.1f\n", m[0], m[1]);
        ck("BIAS: - the low degrees, + the high ones", m[1] > m[0] + 6.0);
    }

    {   /* DEJA VU 64 (locked), LEN 4: the loop repeats; 0: it changes */
        int ok = 1, same = 1;
        fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_RATE] = 0; cg_set[0][CG_SPRD] = 127; cg_set[0][CG_LEN] = 4;
        cg_set[0][CG_DJVU] = 64; cg_set[0][CG_VLEAD] = 0;
        play(); n = run(0, 3.0, 0, 64, roots);
        for (i = 4; i < n && i < 64u; i++) ok &= roots[i] == roots[i - 4u];
        stop();
        cg_set[0][CG_DJVU] = 0;
        play(); n = run(0, 3.0, 0, 64, roots);
        for (i = 4; i < n && i < 64u; i++) same &= roots[i] == roots[i - 4u];
        stop();
        ck("DEJA VU 64: the loop of LEN 4 repeats exactly; DEJA VU 0: new degrees", ok && n > 12u && !same);
    }

    {   /* JIT: later than the tick, never earlier */
        uint32_t tick = (uint32_t)(0.5 * FS / CTL + 0.5), late = 0, early = 0;
        fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_RATE] = 2; cg_set[0][CG_JIT] = 127;
        play(); n = run(0, 6.0, at, 64, 0);
        for (i = 0; i < n && i < 64u; i++) {
            uint32_t ph = (at[i] + 1u) % tick;          /* (blocks after the start: + the one in play()) */
            late += ph > 1u;
            early += ph >= tick / 2u + 1u;
        }
        stop();
        printf("    JIT 100 %%: %u of %u chords late, %u past half a tick\n", late, n, early);
        ck("JIT: chords late, at most half a tick", late > n / 2u && !early);
    }

    {   /* VLEAD: the mean pitch moves less */
        double jump[2];
        uint32_t v;
        for (v = 0; v < 2u; v++) {
            double sum = 0, prev = 0;
            uint32_t b, cnt = 0, g;
            fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_RATE] = 0; cg_set[0][CG_SPRD] = 127; cg_set[0][CG_VLEAD] = (int16_t)v;
            play(); g = chord_last[0].gen;
            for (b = 0; b < (uint32_t)(8.0 * FS / CTL); b++) {
                events_block(CTL);
                if (chord_last[0].gen != g) {
                    double m = 0;
                    g = chord_last[0].gen;
                    for (i = 0; i < chord_last[0].n; i++) m += chord_last[0].note[i];
                    m /= chord_last[0].n;
                    if (cnt) sum += fabs(m - prev);
                    prev = m; cnt++;
                }
            }
            jump[v] = sum / (cnt - 1u);
            stop();
        }
        printf("    mean pitch jump: VLEAD OFF %.2f, ON %.2f semitones\n", jump[0], jump[1]);
        ck("VLEAD ON: smaller jumps between chords", jump[1] < jump[0] * 0.7);
    }

    fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_RATE] = 2; trk[0].p[P_VOICE] = V_MONO;
    play(); run(0, 0.2, 0, 0, 0);
    ck("MONO: the root alone", cg_gated(&trk[0]) == 1u);
    stop();

    fresh(); set_engine_of(&trk[1], ENGI_DRUM); events_block(CTL);
    cg_set[1][CG_ON] = 1; cg_set[1][CG_RATE] = 0;
    play(); n = run(1, 1.0, 0, 0, 0);
    ck("a kit (DRUM): no chords", n == 0u);
    stop();

    fresh(); cg_set[2][CG_ON] = 1; cg_set[0][CG_ON] = 1; cg_set[2][CG_RATE] = 2; cg_set[0][CG_RATE] = 5;
    play();
    {
        uint32_t g2 = chord_last[2].gen, g0 = chord_last[0].gen;
        run(2, 2.02, 0, 0, 0);
        ck("two tracks, two generators: each its own RATE (1/4: 4 more, 2BAR: none more in 2 s)",
           chord_last[2].gen - g2 == 4u && chord_last[0].gen == g0 && cg_gated(&trk[2]) && cg_gated(&trk[0]));
    }
    stop();

    {   /* the project: settings and loop */
        static uint8_t buf[PROJ_STORE_MAX];
        static project_t q1, q2;
        uint32_t len;
        fresh(); cg_set[1][CG_ON] = 1; cg_set[1][CG_SPRD] = 99; cg_set[1][CG_OCT] = -1; cg_set[1][CG_BIAS] = -30;
        cgs[1].loop[3] = 7;
        project_capture(&q1);
        len = proj_pack(buf, sizeof buf, &q1);
        ck("a project keeps CHORD GEN's settings and loop (PHR1, PB_CGEN)",
           len && proj_import(&q2, buf, (int)len) && q2.t[1].cg[CG_ON] == 1 && q2.t[1].cg[CG_SPRD] == 99 &&
           q2.t[1].cg[CG_OCT] == -1 && q2.t[1].cg[CG_BIAS] == -30 && q2.t[1].cgloop[3] == 7 && q2.t[0].cg[CG_RATE] == CGP[CG_RATE].def);
    }

    printf(bad_cg ? "cgen tests FAILED\n" : "cgen tests passed\n");
    return bad_cg != 0;
}
