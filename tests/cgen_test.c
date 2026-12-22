/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Phreak-o-Mat */
/* CHORD GEN (firmware/src/cgen.c), each track's chord generator as the browser prototype, on the real sequencer,
 * chord and voice code:
 *   off        GEN OFF: nothing; a kit (DRUM) never plays one
 *   rate       RATE 1/16 (the default) at 120 BPM: a tick every 125 ms
 *   groove     DENS 45 %: some steps sound, others not, in a pattern; LOCK: that pattern each loop of LEN
 *   density    more DENS: the same steps and more (the dice stay); 0: none
 *   spread     SPRD 0: every chord on BIAS's degree; more: more different degrees; BIAS: low vs high
 *   deja vu    FREE, DJVU 100 %: nearly the same; 0: a new sequence each loop
 *   roll       OCT+ on a CHORD GEN page: new dice, locked; OCT-: LOCK / FREE
 *   root oct   the track's ROOT (the ROOT knob writes it), OCT: an octave
 *   accent     velocities 127 and 89 both
 *   jitter     JIT: chords late, never early
 *   project    the settings and dice through a project (PB_CGEN)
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
        trk[k].p[P_VOICE] = V_POLY; trk[k].p[P_SCALE] = 2; trk[k].p[P_ROOT] = 0;   /* C minor */
        trk[k].p[P_CHRD] = CH_DIA7;
    }
}
static void play(void) { transport_req = 1; events_block(CTL); }
static void stop(void) { transport_req = 2; events_block(CTL); }
static void all_sound(uint32_t k) { uint32_t i; for (i = 0; i < CG_LOOP; i++) cgs[k].mem[i][0] = 0; }

/* track k, ticks 16ths (120 BPM): per tick whether a new chord came, its root and top velocity */
#define NT 256
static uint8_t hit[NT], root_of[NT], vel_of[NT];
static uint32_t run16(uint32_t k, uint32_t ticks)
{
    uint32_t b, n = 0, g = chord_last[k].gen, tick = (uint32_t)(0.125 * FS / CTL + 0.5), nb = ticks * tick, i, t;
    memset(hit, 0, sizeof hit);
    for (b = 0; b < nb; b++) {
        events_block(CTL);
        if (chord_last[k].gen != g) {
            g = chord_last[k].gen;
            t = (b + 1u) / tick;                            /* (+1: play()'s block) */
            if (t < NT) {
                hit[t] = 1; root_of[t] = chord_last[k].root;
                for (i = 0, vel_of[t] = 0; i < NVOICE; i++)
                    if (trk[k].v[i].active && trk[k].v[i].gate && trk[k].v[i].vel > vel_of[t]) vel_of[t] = trk[k].v[i].vel;
            }
            n++;
        }
    }
    return n;
}
static uint32_t count(uint32_t a, uint32_t b) { uint32_t n = 0; for (; a < b; a++) n += hit[a]; return n; }

int main(void)
{
    uint32_t n, i;
    uint8_t h1[NT], r1[NT];

    fresh(); play();
    ck("GEN OFF: no chord", run16(0, 16) == 0u && !cg_gated(&trk[0]));
    stop();

    fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_DENS] = 127; cg_set[0][CG_LOCK] = 1; all_sound(0);
    play();
    n = run16(0, 16);
    printf("    RATE 1/16, every step: %u chords after PLAY's in 2 s\n", n);
    ck("RATE 1/16 (the default) at 120 BPM: a chord every 125 ms", CGP[CG_RATE].def == 0 && (n == 15u || n == 16u));
    stop();
    ck("PLAY's stop: its chord let go", !cg_gated(&trk[0]));

    {   /* (0.9.215) on an external MIDI clock (USB, 120 BPM, 24 pulses a quarter): the same chords on the same 16ths.
         * seq_n counts the clock's units there, not samples: CHORD GEN ran 0.54 x as fast and off the grid */
        uint32_t bl, p = 0, nbk = (uint32_t)(2.0 * FS / CTL), g, ms_at[40], nh = 0, ok = 1;
        double pulse = FS / 48.0;                       /* (120 BPM: a quarter 0.5 s) */
        fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_DENS] = 127; cg_set[0][CG_LOCK] = 1; all_sound(0);
        song.g[G_CLOCK] = 1; fm1_ms = 0;
        events_block(CTL);                              /* (the clock mode taken) */
        midi_enqueue(0xFu | 0xFAu << 8, 1u);
        g = chord_last[0].gen;
        for (bl = 0; bl < nbk; bl++) {
            double now = (double)bl * CTL;
            fm1_ms = (uint32_t)(now * 1000.0 / FS);
            while (p * pulse <= now + CTL - 1) { midi_enqueue(0xFu | 0xF8u << 8, 1u); p++; }
            events_block(CTL);
            if (chord_last[0].gen != g) {
                g = chord_last[0].gen;
                if (nh < 40u) ms_at[nh] = fm1_ms;
                nh++;
            }
        }
        for (i = 2; i < nh && i < 40u; i++) {           /* (from the third: the clock's tempo known) */
            int32_t d = (int32_t)(ms_at[i] - ms_at[i - 1]);
            ok &= d >= 110 && d <= 140;
        }
        printf("    external clock: %u chords in 2 s, %u %u %u ms ..\n", nh, nh > 1 ? ms_at[1] : 0, nh > 2 ? ms_at[2] : 0,
               nh > 3 ? ms_at[3] : 0);
        ck("RATE 1/16 on an external MIDI clock at 120 BPM: a chord every 125 ms, as on the internal one", ok && nh >= 14u && nh <= 17u);
        song.g[G_CLOCK] = 0; events_block(CTL);
    }
    {   /* (0.9.215) 124 BPM on pulses in whole ms (six of them 120 .. 122 ms): the BPM shown stays 124, the tempo still */
        double pulse_ms = 60000.0 / 124 / 24;
        uint32_t p = 0, bl, lo = 999, hi = 0, changes = 0, lastb = 0;
        fresh(); song.g[G_CLOCK] = 1; fm1_ms = 0; events_block(CTL);
        midi_enqueue(0xFu | 0xFAu << 8, 1u);
        for (bl = 0; bl < (uint32_t)(12.0 * FS / CTL); bl++) {
            double now = bl * (double)CTL * 1000 / FS;
            fm1_ms = (uint32_t)now;
            while (p * pulse_ms <= now) { midi_enqueue(0xFu | 0xF8u << 8, 1u); p++; }
            events_block(CTL);
            if (bl > 3u * FS / CTL) {
                lo = song.g[G_BPM] < (int)lo ? (uint32_t)song.g[G_BPM] : lo;
                hi = song.g[G_BPM] > (int)hi ? (uint32_t)song.g[G_BPM] : hi;
                changes += lastb && beat_samples() != lastb;
                lastb = beat_samples();
            }
        }
        printf("    external clock 124 BPM in whole ms: shown %u .. %u, tempo changes %u, a beat %u samples (exact %.0f)\n", lo, hi,
               changes, beat_samples(), FS * 60.0 / 124);
        ck("an external 124 BPM (pulses in whole ms): the BPM shown stays 124, the tempo steady, within 0.1 %",
           lo == 124u && hi == 124u && changes <= 2u && beat_samples() > 21318u && beat_samples() < 21360u);
        song.g[G_CLOCK] = 0; events_block(CTL);
    }

    {   /* the defaults (DENS 45 %, LEN 8): ten throws, each locked and played three loops */
        int same = 1;
        uint32_t c = 0, r;
        fresh(); cg_set[0][CG_ON] = 1;
        for (r = 0; r < 10u; r++) {
            cgen_roll(0);
            play(); run16(0, 32); stop();
            c += count(8, 16);
            for (i = 16; i < 32; i++) same &= hit[i] == hit[i - 8u];
        }
        printf("    DENS 45 %%, LEN 8, locked, ten throws: %u of 80 steps sound\n", c);
        ck("the defaults groove: about four of ten steps sound, the same pattern each loop of 8 (locked)",
           same && c > 18u && c < 46u);
    }

    {   /* DENS: more density keeps the steps that sounded (the dice stay) */
        int sub = 1;
        uint32_t lo, hi;
        fresh(); cg_set[0][CG_ON] = 1; cgen_roll(0); cg_set[0][CG_LEN] = 16; cg_set[0][CG_DENS] = 40;
        play(); run16(0, 32); memcpy(h1, hit, NT); stop();
        lo = count(1, 32);
        cg_set[0][CG_DENS] = 110;
        play(); run16(0, 32); stop();
        hi = count(1, 32);
        for (i = 1; i < 32; i++) sub &= !h1[i] || hit[i];
        printf("    DENS 31 %%: %u steps, 87 %%: %u\n", lo, hi);
        ck("more DENS: the same steps and more (the sequence not thrown again)", sub && hi > lo);
        cg_set[0][CG_DENS] = 0;
        play(); n = run16(0, 32); stop();
        ck("DENS 0: none", n == 0u);
    }

    {   /* SPRD, BIAS */
        uint32_t d0 = 0, d1 = 0, seen[128];
        double m[2];
        fresh(); cg_set[0][CG_ON] = 1; cgen_roll(0); cg_set[0][CG_DENS] = 127; cg_set[0][CG_LEN] = 16; all_sound(0);
        cg_set[0][CG_SPRD] = 0;
        play(); run16(0, 16); stop();
        memset(seen, 0, sizeof seen);
        for (i = 1; i < 16; i++) if (!seen[root_of[i]]++) d0++;
        memset(seen, 0, sizeof seen);
        cg_set[0][CG_SPRD] = 127;
        play(); run16(0, 16); stop();
        for (i = 1; i < 16; i++) if (!seen[root_of[i]]++) d1++;
        printf("    SPRD 0: %u different roots, 100 %%: %u\n", d0, d1);
        ck("SPRD 0: every chord on one degree; 100 %: many", d0 == 1u && d1 >= 4u);
        for (n = 0; n < 2u; n++) {
            uint32_t sum = 0;
            cg_set[0][CG_SPRD] = 57; cg_set[0][CG_BIAS] = n ? 115 : 13;
            play(); run16(0, 16); stop();
            for (i = 1; i < 16; i++) sum += root_of[i];
            m[n] = sum / 15.0;
        }
        printf("    BIAS 10 %%: mean root %.1f, 90 %%: %.1f\n", m[0], m[1]);
        ck("BIAS: low degrees vs high ones", m[1] > m[0] + 5.0);
    }

    {   /* DEJA VU (FREE) */
        uint32_t diff[2];
        for (n = 0; n < 2u; n++) {
            fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_DENS] = 127; cg_set[0][CG_SPRD] = 127; all_sound(0);
            cg_set[0][CG_DJVU] = n ? 127 : 0;
            play(); run16(0, 64); stop();
            diff[n] = 0;
            for (i = 16; i < 64; i++) diff[n] += root_of[i] != root_of[i - 8u];
        }
        printf("    FREE, DJVU 0: %u of 48 steps changed against the loop before, 100 %%: %u\n", diff[0], diff[1]);
        ck("DEJA VU: 0 a new sequence each loop, 100 % nearly the same", diff[0] > 20u && diff[1] < 8u);
    }

    {   /* ROLL and LOCK: OCT+ / OCT- on a CHORD GEN page */
        int same = 1, other = 0;
        fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_DENS] = 127; cg_set[0][CG_SPRD] = 127; cg_set[0][CG_DJVU] = 0;
        go_title("CHORD GEN"); frames(10);
        press(B_OCTUP); frames(10);
        ck("OCT+ on CHORD GEN: a new sequence, locked (the octave as it was)", cg_set[0][CG_LOCK] == 1 && song.octave == 0);
        all_sound(0);
        play(); run16(0, 32); stop();
        memcpy(r1, root_of, NT);
        for (i = 9; i < 32; i++) same &= root_of[i] == root_of[i - 8u];
        play(); run16(0, 16); stop();
        for (i = 1; i < 8; i++) same &= root_of[i] == r1[i];
        press(B_OCTUP); frames(10);
        all_sound(0);
        play(); run16(0, 8); stop();
        for (i = 1; i < 8; i++) other += root_of[i] != r1[i];
        ck("  locked: the same 8 steps each loop and after PLAY again; OCT+ again: another sequence", same && other > 2);
        press(B_OCTDN); frames(10);
        n = cg_set[0][CG_LOCK] == 0;
        press(B_OCTDN); frames(10);
        ck("  OCT-: FREE again; OCT-: LOCKED", n && cg_set[0][CG_LOCK] == 1);
    }

    {   /* (Phreak) ROTATE: OCT- held + OCT+ a step later, OCT+ held + OCT- a step earlier; within LEN; LOCK as it was;
         * the octave as it was; a round of LEN steps back where it began */
        uint8_t m0[CG_LOOP][3];
        int ok, k;
        fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_LEN] = 8; cg_set[0][CG_LOCK] = 1;
        go_title("CHORD GEN"); frames(10);
        memcpy(m0, cgs[0].mem, sizeof m0);
        btn_down(B_OCTDN); frame(); press(B_OCTUP); btn_up(B_OCTDN); frames(30);
        ok = !memcmp(cgs[0].mem[0], m0[7], 3) && !memcmp(cgs[0].mem[1], m0[0], 7u * 3u) && !memcmp(cgs[0].mem[8], m0[8], 8u * 3u) &&
             cg_set[0][CG_LOCK] == 1 && song.octave == 0;
        ck("ROTATE: OCT- held, OCT+: the 8 slots of LEN a step later (the last first), the rest and LOCK as they were", ok);
        btn_down(B_OCTUP); frame(); press(B_OCTDN); press(B_OCTDN); btn_up(B_OCTUP); frames(30);
        ok = !memcmp(cgs[0].mem[7], m0[0], 3) && !memcmp(cgs[0].mem[0], m0[1], 7u * 3u) && cg_set[0][CG_LOCK] == 1 && song.octave == 0;
        ck("  OCT+ held, OCT- twice: a step earlier each (no LOCK change, no octave)", ok);
        for (k = 0; k < 7; k++) { btn_down(B_OCTUP); frame(); press(B_OCTDN); btn_up(B_OCTUP); frames(30); }
        ok = !memcmp(cgs[0].mem, m0, sizeof m0);
        btn_down(B_OCTDN); frame(); press(B_OCTUP); btn_up(B_OCTDN); frames(30);
        ck("  8 steps round: as it began; and the step back", ok && !memcmp(cgs[0].mem[0], m0[7], 3));
    }

    {   /* ROOT, OCT, accents */
        const param_desc_t *d;
        int16_t *vp = 0;
        uint32_t acc = 0, soft = 0;
        fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_DENS] = 127; cg_set[0][CG_SPRD] = 0; cg_set[0][CG_BIAS] = 0;
        cgen_roll(0); all_sound(0);
        go_title("CHORD GEN 2"); frames(10);
        d = page_desc(cur_page(), 3, &vp);   /* (KNOB 4) */
        ck("ROOT on CHORD GEN 2 is the track's ROOT", d && vp == &trk[0].p[P_ROOT]);
        play(); run16(0, 2); stop();
        n = root_of[1];
        trk[0].p[P_ROOT] = 7; cg_set[0][CG_OCT] = 1;
        play(); run16(0, 2); stop();
        printf("    root C: %u, ROOT G OCT +1: %u\n", n, root_of[1]);
        ck("ROOT G, OCT +1: the tonic from C3 to G4", n == 48u && root_of[1] == 67u);
        cg_set[0][CG_OCT] = 0; trk[0].p[P_ROOT] = 0;
        play(); run16(0, 16); stop();
        for (i = 1; i < 16; i++) { acc += vel_of[i] == 127u; soft += vel_of[i] == 89u; }
        printf("    accents: %u at 127, %u at 89\n", acc, soft);
        ck("accents: velocities 127 and 89", acc > 0u && soft > 0u);
    }

    {   /* JIT */
        uint32_t tick = (uint32_t)(0.5 * FS / CTL + 0.5), b, g, late = 0, early = 0, cnt = 0;
        fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_DENS] = 127; cg_set[0][CG_JIT] = 127; cg_set[0][CG_RATE] = 2;
        all_sound(0);
        play(); g = chord_last[0].gen;
        for (b = 0; b < tick * 12u; b++) {
            events_block(CTL);
            if (chord_last[0].gen != g) {
                uint32_t ph = (b + 1u) % tick;
                g = chord_last[0].gen; cnt++;
                late += ph > 1u; early += ph > tick / 2u + 1u;
            }
        }
        stop();
        printf("    JIT 100 %%: %u of %u chords late, %u past half a tick\n", late, cnt, early);
        ck("JIT: chords late, at most half a tick", late > cnt / 2u && !early);
    }

    fresh(); set_engine_of(&trk[1], ENGI_DRUM); events_block(CTL);
    cg_set[1][CG_ON] = 1; cg_set[1][CG_DENS] = 127;
    play();
    ck("a kit (DRUM): no chords", run16(1, 16) == 0u);
    stop();

    {   /* the project: settings and dice */
        static uint8_t buf[PROJ_STORE_MAX];
        static project_t q1, q2;
        uint32_t len;
        fresh(); cg_set[1][CG_ON] = 1; cg_set[1][CG_SPRD] = 99; cg_set[1][CG_OCT] = -1;
        cgen_roll(1);
        project_capture(&q1);
        len = proj_pack(buf, sizeof buf, &q1);
        ck("a project keeps CHORD GEN's settings and its dice (PB_CGEN)",
           len && proj_import(&q2, buf, (int)len) && q2.t[1].cg[CG_ON] == 1 && q2.t[1].cg[CG_SPRD] == 99 &&
           q2.t[1].cg[CG_OCT] == -1 && q2.t[1].cg[CG_LOCK] == 1 && !memcmp(q2.t[1].cgloop, cgs[1].mem, CG_MEM) &&
           q2.t[0].cg[CG_DENS] == CGP[CG_DENS].def);
    }

    {   /* SCL > CHORD 2 DTUNE (CG_CDET): a chord's tones each their own small detune; 0: none (as before) */
        uint8_t out[CHORD_MAX];
        uint32_t nn, j, distinct = 1, maxf = 0, z = 1;
        fresh(); stop();
        nn = chord_build(&trk[0], 60, out);
        for (j = 0; j < nn; j++) trk_note_on(&trk[0], out[j], 100);
        for (j = 0; j < NVOICE; j++) z &= !trk[0].v[j].active || trk[0].v[j].fine == 0;
        for (j = 0; j < nn; j++) trk_note_off(&trk[0], out[j]);
        for (j = 0; j < 400u; j++) events_block(CTL);
        cg_set[0][CG_CDET] = 127;
        for (j = 0; j < nn; j++) trk_note_on(&trk[0], out[j], 100);
        for (j = 0; j < NVOICE; j++) {
            uint32_t k2, f = (uint32_t)abs(trk[0].v[j].fine);
            if (!trk[0].v[j].active || !trk[0].v[j].gate) continue;
            maxf = f > maxf ? f : maxf;
            for (k2 = j + 1u; k2 < NVOICE; k2++)
                distinct &= !(trk[0].v[k2].active && trk[0].v[k2].gate && trk[0].v[k2].fine == trk[0].v[j].fine);
        }
        printf("    DIA7 with DTUNE 100 %%: %u tones, the widest %u / 4096 (~%u cents)\n", nn, maxf, maxf * 100u / 237u);
        ck("CHORD 2 DTUNE: 0 none; 100 %: each tone its own detune, at most ~20 cents", z && nn == 4u && distinct &&
           maxf > 20u && maxf <= 48u);
        for (j = 0; j < nn; j++) trk_note_off(&trk[0], out[j]);
    }

    {   /* (Phreak) SWING: the chords on the odd 16ths as late as the sequencer's odd steps (SWING 50 at 120 BPM: 1102
         * samples); the even ones on the grid. Up to 0.9.164 straight */
        uint32_t per = div_samples(2u), sw = 50u * per / 250u, b, g, at[9], m = 0, ok = 1;
        fresh(); cg_set[0][CG_ON] = 1; cg_set[0][CG_RATE] = 0; all_sound(0); cg_set[0][CG_LOCK] = 1;
        song.g[G_SWING] = 50;
        g = chord_last[0].gen;
        play();                                         /* (its block: the first chord, at 0) */
        if (chord_last[0].gen != g) { g = chord_last[0].gen; at[m++] = 0; }
        for (b = 0; b < 2000u && m < 9u; b++) {
            events_block(CTL);
            if (chord_last[0].gen != g) { g = chord_last[0].gen; at[m++] = (b + 1u) * CTL; }
        }
        for (b = 1; b < m; b++) {
            uint32_t want = (b & 1u) ? b * per + sw : b * per;
            int32_t d = (int32_t)(at[b] - at[0]) - (int32_t)want;
            ok &= d > -(int32_t)CTL * 2 && d < (int32_t)CTL * 2;
        }
        printf("    SWING 50: chord 1 at +%u samples (grid %u, swung %u), chord 2 at +%u (%u)\n", at[1] - at[0], per, per + sw,
               at[2] - at[0], 2u * per);
        ck("SWING: the chords on the odd 16ths as late as the swung steps, the even ones on the grid", m == 9u && ok);
        stop();
        song.g[G_SWING] = 0;
    }

    printf(bad_cg ? "cgen tests FAILED\n" : "cgen tests passed\n");
    return bad_cg != 0;
}
