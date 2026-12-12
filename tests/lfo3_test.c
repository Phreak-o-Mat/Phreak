/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Phreak-o-Mat */
/* Phreak's three LFOs (firmware/src/voice.c lfo_*, mod.c lfo_slot, params.c LFO_ID), on the real sources:
 *   waves      EXP- falls from +1 to -1, EXP+ rises from -1 to +1 (both monotonic); SRND joins the S&H values without
 *              a step (also over a new cycle); S&H holds over a cycle; POL UNI is 0..1
 *   step       STEP n: a saw takes n values a cycle
 *   mode       ONE: one cycle, then held at its end; a fresh phrase starts it again (TRIG NOTE, and FREE too)
 *   sync       8BAR and 16BAR at 120 BPM: a cycle in 16 s / 32 s; 1/4D 1.5 quarters
 *   trig       BAR: from PHS on each bar's first beat while playing; FREE without SYNC: never
 *   dest       LFO 2 on PAN (per block, back after it), CUTOFF (STAB: the filter's CUTOFF; ANALOG: the voices' cutoff),
 *              RESO (none on ANALOG), LEVEL (the voices' gain), KNOB1 (the engine's HOME knob), RATE2 (LFO 3 on
 *              LFO 2's rate); DEPTH 0 or DEST OFF: nothing
 *   matrix     LFO2 and LFO3 as the matrix's sources
 *   presets    a user preset keeps LFO 3's values (stable ids 128..131 in the record's vx[]); a record from before
 *              them (vx 0) loads them as their defaults
 * LFO 1's defaults keep every factory sound bit for bit: regress's golden renders. Run by tests/run_tests.sh. */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int bad3;
#define bad bad3
static void check3(const char *what, int ok)
{
    printf("lfo3: %-92s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static uint32_t eng_by_name3(const char *n)
{
    uint32_t e;
    for (e = 0; e < NENGINES; e++)
        if (str_eq(ENGINES[e]->name, n))
            return e;
    return 0;
}

static void fresh3(uint32_t e)                         /* track 1: engine e, its first preset */
{
    uint32_t k;
    memset(trk, 0, sizeof trk);
    MOD_W_CLEAR();
    host_tracks_init();
    for (k = 0; k < NPART; k++)
        host_preset(&trk[k], k ? 0u : e, 0);
    song.sel = 0;
}

static int32_t out3[2 * CTL];
static void blocks3(uint32_t n)
{
    while (n--)
        mix_block(out3, CTL);
}

int main(void)
{
    track_t *t = &trk[0];
    uint32_t gi, i;
    for (gi = 0; gi < G_COUNT; gi++) song.g[gi] = GP[gi].def;

    /* ------------------------------------------------------------------------------- waves --- */
    {
        int ok_m = 1, ok_p = 1, ok_e = 1;
        int32_t a = lfo_shape(7, 0, 0, 0), b = lfo_shape(7, 0xFFFFFFFFu, 0, 0), prev = 40000, prev2 = -40000;
        for (i = 0; i <= 256u; i++) {
            uint32_t ph = i == 256u ? 0xFFFFFFFFu : i << 24;
            int32_t m = lfo_shape(7, ph, 0, 0), p = lfo_shape(6, ph, 0, 0);
            ok_m &= m <= prev;
            ok_p &= p >= prev2;
            prev = m;
            prev2 = p;
        }
        ok_e = a > 32000 && b < -32000 && lfo_shape(6, 0, 0, 0) < -32000 && lfo_shape(6, 0xFFFFFFFFu, 0, 0) > 32000;
        printf("    EXP-: %d .. %d, EXP+: %d .. %d\n", a, b, lfo_shape(6, 0, 0, 0), lfo_shape(6, 0xFFFFFFFFu, 0, 0));
        check3("EXP- falls +1 .. -1, EXP+ rises -1 .. +1, both monotonic", ok_m && ok_p && ok_e);
    }
    {   /* SRND and S&H on LFO 2, at a fast rate: S&H constant within a cycle, SRND without a jump */
        int32_t last = 0, jump = 0, sh_changes = 0, wraps = 0;
        fresh3(0);
        t->p[P_L2WAVE] = 5; t->p[P_L2RATE] = 110;
        for (i = 0; i < 4000u; i++) {
            uint32_t ph0 = t->lx[0].ph;
            track_lfo_tick(t);
            wraps += t->lx[0].ph < ph0;
            if (i > 10u && abs(t->lx[0].val - last) > jump)
                jump = abs(t->lx[0].val - last);
            last = t->lx[0].val;
        }
        t->p[P_L2WAVE] = 4;
        for (i = 0; i < 4000u; i++) {
            uint32_t ph0 = t->lx[0].ph;
            int32_t v0 = t->lx[0].val;
            track_lfo_tick(t);
            if (t->lx[0].ph >= ph0 && i)
                sh_changes += t->lx[0].val != v0;
        }
        printf("    SRND: %d cycles, the largest step a block %d; S&H: changes inside a cycle %d\n", wraps, jump, sh_changes);
        check3("SRND glides from one S&H value to the next (no jump); S&H holds over its cycle", wraps > 20 && jump < 6000 &&
              !sh_changes);
    }
    {
        int32_t lo = 99999, hi = -99999;
        fresh3(0);
        t->p[P_L3POL] = 1; t->p[P_L3RATE] = 110;
        for (i = 0; i < 3000u; i++) {
            track_lfo_tick(t);
            lo = t->lx[1].val < lo ? t->lx[1].val : lo;
            hi = t->lx[1].val > hi ? t->lx[1].val : hi;
        }
        printf("    LFO 3 POL UNI: %d .. %d\n", lo, hi);
        check3("POL UNI: 0 .. +1", lo >= 0 && lo < 200 && hi > 32500);
    }

    /* -------------------------------------------------------------------------------- step --- */
    {
        uint32_t st, ok = 1;
        for (st = 1; st < NELEM(LSTEP_N); st++) {
            int32_t seen[64], ns = 0, j, v;
            fresh3(0);
            t->p[P_L2WAVE] = 2; t->p[P_L2STEP] = (int16_t)st;
            for (i = 0; i < 256u; i++) {
                v = lfo_value(t, 1, i << 24, 0, 0);
                for (j = 0; j < ns && seen[j] != v; j++)
                    ;
                if (j == ns && ns < 64)
                    seen[ns++] = v;
            }
            ok &= ns == LSTEP_N[st];
            if (ns != LSTEP_N[st])
                printf("    STEP %u: %d values\n", LSTEP_N[st], ns);
        }
        check3("STEP n: a saw takes n values a cycle (2 .. 32)", ok);
    }

    /* -------------------------------------------------------------------------------- mode --- */
    {
        int32_t v1, v2;
        uint32_t d1, d2, d3;
        fresh3(0);
        t->p[P_L2WAVE] = 7; t->p[P_L2MODE] = 1; t->p[P_L2RATE] = 120;
        trk_note_on(t, 60, 100);
        for (i = 0; i < 2000u; i++)
            track_lfo_tick(t);
        d1 = t->lx[0].done;
        v1 = t->lx[0].val;
        for (i = 0; i < 500u; i++)
            track_lfo_tick(t);
        v2 = t->lx[0].val;
        trk_note_off(t, 60);
        blocks3(2);
        trk_note_on(t, 62, 100);                     /* a fresh phrase */
        d2 = t->lx[0].done;
        t->p[P_L2TRIG] = 1;                          /* FREE + ONE: a fresh phrase restarts it too */
        for (i = 0; i < 2000u; i++)
            track_lfo_tick(t);
        trk_note_off(t, 62);
        blocks3(2);
        trk_note_on(t, 64, 100);
        d3 = t->lx[0].done;
        {   /* ONE finished, then back to LOOP, the note held (no retrigger): it runs on at once (LFO 2 and LFO 1) */
            uint32_t ph0, ph1, n2, n1;
            for (i = 0; i < 2000u; i++)
                track_lfo_tick(t);
            t->p[P_L1MODE] = 1; t->p[P_LRATE] = 120;
            for (i = 0; i < 2000u; i++)
                track_lfo_tick(t);
            n1 = t->lfo_done;
            ph0 = t->lx[0].ph; ph1 = t->lfo_ph;
            t->p[P_L2MODE] = 0; t->p[P_L1MODE] = 0;
            for (i = 0; i < 50u; i++)
                track_lfo_tick(t);
            n2 = t->lx[0].done | t->lfo_done;
            printf("    ONE done (LFO 2 %u, LFO 1 %u), back to LOOP: phases %08x -> %08x, %08x -> %08x\n", d1, n1, ph0,
                   t->lx[0].ph, ph1, t->lfo_ph);
            check3("MODE ONE back to LOOP (no retrigger): the LFO runs on at once (LFO 1, LFO 2)", n1 && !n2 &&
                   t->lx[0].ph != ph0 && t->lfo_ph != ph1);
            t->p[P_L2MODE] = 1; t->p[P_L2TRIG] = 0;
        }
        printf("    ONE: done %u, held %d / %d; after a fresh phrase done %u (NOTE), %u (FREE)\n", d1, v1, v2, d2, d3);
        check3("MODE ONE: one cycle, held at its end; a fresh phrase restarts it (TRIG NOTE and FREE)",
              d1 && v1 == v2 && v1 < -32000 && !d2 && !d3);
    }

    /* -------------------------------------------------------------------------------- sync --- */
    {
        static const struct { uint8_t sync; double quarters; } S[] = {{11, 32}, {12, 64}, {13, 1.5}, {16, 2.0 / 3.0}};
        uint32_t k, ok = 1;
        song.g[G_BPM] = 120;
        for (k = 0; k < NELEM(S); k++) {
            double want = S[k].quarters * 0.5 * FS / CTL, got;   /* blocks a cycle (a quarter: 0.5 s at 120) */
            uint32_t inc;
            fresh3(0);
            t->p[P_L2SYNC] = S[k].sync;
            inc = lfo_inc(t, 1);
            got = 4294967296.0 / inc;
            printf("    SYNC %s: %.1f blocks a cycle (%.1f)\n", N_LSYNC[S[k].sync], got, want);
            ok &= fabs(got / want - 1.0) < 0.001;
        }
        check3("SYNC 8BAR 16BAR 1/4D 4T (a quarter triplet): the cycle the tempo gives", ok);
    }

    /* -------------------------------------------------------------------------------- trig --- */
    {
        uint32_t resets = 0, bars;
        fresh3(0);
        song.g[G_BPM] = 120;
        t->p[P_L2TRIG] = 2; t->p[P_L2RATE] = 20; t->p[P_L2PHASE] = 32;   /* slow: only the bars bring it back */
        seq_start();
        for (i = 0; i < (uint32_t)(5.0 * FS / CTL); i++) {   /* 5 s at 120: bars at 0 (from PHS), 2 s, 4 s */
            uint32_t ph0 = t->lx[0].ph;
            blocks3(1);
            resets += t->lx[0].ph < ph0;
        }
        bars = resets;
        seq_stop();
        printf("    TRIG BAR, 5 s at 120 BPM: %u restarts after the first bar's\n", bars);
        check3("TRIG BAR: from PHS on each bar's first beat while playing", bars == 2u);
    }

    /* -------------------------------------------------------------------------------- dest --- */
    {
        int32_t pan0, pan1, pan2;
        fresh3(0);
        t->lx[0].val = 32767; t->lx[0].fade = 32767;
        pan0 = t->p[P_PAN];
        t->p[P_L2DEST] = 8; t->p[P_L2DEPTH] = 0;                       /* DEPTH 0: nothing */
        check3("DEST with DEPTH 0, or DEST OFF: the matrix stays off", !mod_begin(t));
        t->p[P_L2DEPTH] = 32;
        mod_begin(t); pan1 = t->p[P_PAN]; mod_end(t); pan2 = t->p[P_PAN];
        printf("    LFO 2 at +1, DEPTH 32 on PAN: %d -> %d, after the block %d\n", pan0, pan1, pan2);
        check3("LFO 2 on PAN: half its range at DEPTH 32, back after the block", pan1 - pan0 >= 60 && pan1 - pan0 <= 64 &&
              pan2 == pan0);
    }
    {
        int32_t c0, c1, mc;
        uint32_t st;
        fresh3(eng_by_name3("STAB"));
        t->lx[0].val = 32767; t->lx[0].fade = 32767;
        t->p[P_L2DEST] = 2; t->p[P_L2DEPTH] = 32;
        c0 = t->p[P_E8];
        mod_begin(t); c1 = t->p[P_E8]; mc = MOD(t).cut; mod_end(t);
        fresh3(0);
        t->lx[0].val = 32767; t->lx[0].fade = 32767;
        t->p[P_L2DEST] = 2; t->p[P_L2DEPTH] = 32;
        st = (uint32_t)mod_begin(t);
        printf("    CUTOFF: STAB's filter %d -> %d (the voices' %d); ANALOG the voices' cutoff %d\n", c0, c1, mc, MOD(t).cut);
        check3("CUTOFF: STAB's filter CUTOFF, ANALOG's voices' cutoff", c1 > c0 && !mc && st && MOD(t).cut > 0);
        mod_end(t);
        t->p[P_L2DEST] = 3;                                          /* RESO: none on ANALOG */
        {
            int16_t before[P_COUNT];
            memcpy(before, t->p, sizeof before);
            mod_begin(t);
            check3("RESO on an engine without the filter: nothing", !memcmp(before, t->p, sizeof before) && !MOD(t).amp);
            mod_end(t);
        }
        t->p[P_L2DEST] = 9; t->lx[0].val = -32767;                   /* LEVEL at -1: the voices quieter */
        mod_begin(t);
        printf("    LEVEL, LFO at -1, DEPTH 32: the voices' gain %d\n", MOD(t).gain);
        check3("LEVEL: the voices' gain (a tremolo)", MOD(t).amp && MOD(t).gain < 32767 && MOD(t).gain > 8000);
        mod_end(t);
    }
    {
        int32_t k0, k1, r0, r1;
        uint32_t kid;
        fresh3(eng_by_name3("STAB"));
        kid = ENGINES[t->engine]->knob[0];
        t->lx[0].val = 32767; t->lx[0].fade = 32767;
        t->lx[1].val = 32767; t->lx[1].fade = 32767;
        t->p[P_L2DEST] = 13; t->p[P_L2DEPTH] = 20;                   /* KNOB1 */
        t->p[P_L3DEST] = 18; t->p[P_L3DEPTH] = 20;                   /* RATE2 */
        k0 = t->p[kid]; r0 = t->p[P_L2RATE];
        mod_begin(t); k1 = t->p[kid]; r1 = t->p[P_L2RATE]; mod_end(t);
        printf("    KNOB1 (%s) %d -> %d; LFO 3 on RATE2 %d -> %d\n", track_desc(t, kid)->label, k0, k1, r0, r1);
        check3("KNOB1: the engine's HOME knob 1; RATE2: LFO 3 moves LFO 2's rate", k1 > k0 && r1 > r0 &&
              t->p[kid] == k0 && t->p[P_L2RATE] == r0);
    }

    /* ------------------------------------------------------------------------------ matrix --- */
    {
        int32_t pan0, pan1;
        fresh3(0);
        t->lx[1].val = -32767; t->lx[1].fade = 32767;
        pan0 = t->p[P_PAN];
        t->p[P_M1SRC] = MS_LFO3; t->p[P_M1DST] = MD_PAN; t->p[P_M1AMT] = 32;
        mod_begin(t); pan1 = t->p[P_PAN]; mod_end(t);
        check3("the matrix: LFO3 as a source (PAN at -1: left)", pan1 < pan0 && str_eq(N_MSRC[MS_LFO2], "LFO2") &&
              str_eq(N_MSRC[MS_LFO3], "LFO3"));
    }

    /* ----------------------------------------------------------------------------- presets --- */
    {
        up_rec_t r;
        int16_t v[P_COUNT];
        int ok;
        fresh3(0);
        t->p[P_L3MODE] = 1; t->p[P_L3DEST] = 5; t->p[P_L3DEPTH] = -20; t->p[P_L3STEP] = 3; t->p[P_L2RATE] = 99;
        memset(&r, 0, sizeof r);
        up_set_values(&r, t->p);
        up_values(&r, v);
        ok = v[P_L3MODE] == 1 && v[P_L3DEST] == 5 && v[P_L3DEPTH] == -20 && v[P_L3STEP] == 3 && v[P_L2RATE] == 99;
        for (i = 0; i < UP_NVX; i++)                                   /* a record from before the LFOs */
            r.vx[i] = 0;
        for (i = 0; i < P_COUNT; i++)
            if (param_id(i) >= 106u && param_id(i) < 128u)
                *up_vp(&r, up_vslot(param_id(i))) = UP_NONE;
        up_values(&r, v);
        ok &= v[P_L3MODE] == 0 && v[P_L3DEST] == 0 && v[P_L3DEPTH] == 0 && v[P_L3STEP] == 0 && v[P_L2RATE] == 60;
        check3("a user preset keeps LFO 3's values (ids 128..131: vx[]); an older record loads the defaults", ok &&
              sizeof(up_rec_t) == 640u);
    }

    {   /* (Phreak) S&H / SRND under notes faster than a cycle (TRIG NOTE): each restart a new value; none yet: 0 */
        uint32_t n, w, ok = 1, diff;
        for (n = 0; n < 3u; n++)
            for (w = 4; w <= 5u; w++) {
                int32_t seen[8], j;
                fresh3(0);
                t->p[n == 0 ? P_LWAVE : n == 1 ? P_L2WAVE : P_L3WAVE] = (int16_t)w;
                t->p[n == 0 ? P_LRATE : n == 1 ? P_L2RATE : P_L3RATE] = 5;      /* a slow cycle: no wrap */
                track_lfo_tick(t);
                if (w == 4u && (n ? t->lx[n - 1u].val : t->lfo_val) != 0)
                    ok = 0;                                 /* none drawn yet: 0, not -1 */
                for (j = 0; j < 8; j++) {
                    lfo_retrig(t, LT_NOTE);
                    for (i = 0; i < 40u; i++)
                        track_lfo_tick(t);
                    seen[j] = n ? t->lx[n - 1u].val : t->lfo_val;
                }
                for (j = 1, diff = 0; j < 8; j++)
                    diff += seen[j] != seen[j - 1];
                ok &= diff >= 6u;
            }
        check3("(Phreak) S&H, SRND: notes faster than a cycle draw new values (LFO 1-3); none yet: 0", ok);
    }
    printf(bad ? "lfo3 tests FAILED\n" : "lfo3 tests passed\n");
    return bad != 0;
}
