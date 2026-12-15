/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Phreak-o-Mat */
/* Phreak's voice filter (firmware/src/vfilt.c: STAB, CMPLX, EDIT 3 FILTER / EDIT 4 F.ENV), on the real sources:
 *   types      at a low CUTOFF the high end falls the more the steeper the slope (LP6 > LP12 > LP24 left); HP keeps
 *              less low end than LP, BP less high end than HP and less low end than LP; OFF is the engine as it is
 *   envelope   ENV + opens a closed filter at the note's start and closes it over DEC; ENV - the other way round;
 *              a note let go in the attack falls in REL (never back up): STAB's part filter, CMPLX's voice filter
 *   STAB       one filter over the part (paraphonic): a chord through it, SPREAD's both sides filtered
 *   drive      DRIVE brightens (harmonics before the filter)
 *   stability  RESO at the top, every type, CUTOFF swept with the envelope: bounded, never stuck at a rail
 *   pages      STAB and CMPLX show EDIT 3 FILTER / EDIT 4 F.ENV (CUTOFF RESO ENV DRIVE, ATK DEC REL TYPE); ANALOG not
 * The factory sounds are the golden renders' (tests/regress.c): STAB's TONE became CUTOFF, LP12, RESO 56 bit for bit,
 * CMPLX's filter OFF. Run by tests/run_tests.sh. */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int bad;
static void check(const char *what, int ok)
{
    printf("vfilt: %-92s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static uint32_t eng_by_name(const char *n)
{
    uint32_t e;
    for (e = 0; e < NENGINES; e++)
        if (str_eq(ENGINES[e]->name, n))
            return e;
    return 0;
}

static void fresh(uint32_t e)                         /* track 1: engine e, its first preset, dry, held notes */
{
    uint32_t k;
    memset(dly_buf, 0, sizeof dly_buf);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(rev_comb, 0, sizeof rev_comb);
    memset(rev_ap, 0, sizeof rev_ap);
    memset(&fx, 0, sizeof fx);
    memset(&pf, 0, sizeof pf);
    for (k = 0; k < NTRK; k++)
        pf.mg[k] = 32768;
    perf_held = perf_latched = 0;
    lim_env = LIM_T;
    dc_l = dc_r = dce_l = dce_r = 0;
    vage = 0;
    rng_state = 0x1234567u;
    mod_seed = 0x2545F491u;
    memset(trk, 0, sizeof trk);
    MOD_W_CLEAR();
    memset(T_ESYNC(&trk[0]), 0, 3u * sizeof(uint32_t));
    host_tracks_init();
    for (k = 0; k < NPART; k++)
        host_preset(&trk[k], k ? 0u : e, 0);
    for (k = 1; k < NPART; k++)
        trk[k].p[P_LEVEL] = 0;
    trk[0].p[P_DIST] = trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
    trk[0].p[P_ATK] = 0; trk[0].p[P_SUS] = 127;             /* the amplitude held: what changes is the filter */
    trk[0].p[P_ED_FLT] = 0; trk[0].p[P_LD_FLT] = 0;         /* (no host cutoff modulation) */
    song.sel = 0;
}

/* n blocks of track 1's left channel (rch: the right) into buf (up to 4096 samples) */
static int32_t sbuf[8192];
static uint32_t rch;
static uint32_t render(uint32_t nblk)
{
    static int32_t out[2 * CTL];
    uint32_t b, i, n = 0;
    for (b = 0; b < nblk; b++) {
        mix_block(out, CTL);
        for (i = 0; i < CTL && n < NELEM(sbuf); i++)
            sbuf[n++] = out[2u * i + rch];
    }
    return n;
}
/* the high end: the first difference's energy against the signal's, x 100000 */
static uint32_t hf_share(uint32_t from, uint32_t to)
{
    double e = 0, d = 0;
    uint32_t i;
    for (i = from + 1u; i < to; i++) {
        e += (double)sbuf[i] * sbuf[i];
        d += (double)(sbuf[i] - sbuf[i - 1]) * (sbuf[i] - sbuf[i - 1]);
    }
    return e > 0 ? (uint32_t)(1e5 * d / e) : 0;
}
/* the share of the energy below ~200 Hz (a one-pole low-pass of the signal), x 1000 */
static uint32_t lf_share(uint32_t from, uint32_t to)
{
    double e = 0, l = 0, y = 0;
    uint32_t i;
    for (i = from; i < to; i++) {
        y += (sbuf[i] - y) * 0.028;
        if (i >= from + 400u) {
            e += (double)sbuf[i] * sbuf[i];
            l += y * y;
        }
    }
    return e > 0 ? (uint32_t)(1000.0 * l / e) : 0;
}
static int32_t peak(uint32_t from, uint32_t to)
{
    int32_t m = 0;
    uint32_t i;
    for (i = from; i < to; i++)
        if ((sbuf[i] < 0 ? -sbuf[i] : sbuf[i]) > m)
            m = sbuf[i] < 0 ? -sbuf[i] : sbuf[i];
    return m;
}

/* a held note on track 1 with the filter set; the share measures over blocks 20..100 */
static void play(uint32_t e, int32_t type, int32_t cut, int32_t reso, int32_t env, int32_t drv)
{
    track_t *t = &trk[0];
    fresh(e);
    t->p[VF_TYPE] = (int16_t)type; t->p[VF_CUT] = (int16_t)cut; t->p[VF_RESO] = (int16_t)reso;
    t->p[VF_ENVAMT] = (int16_t)env; t->p[VF_DRIVE] = (int16_t)drv;
    t->p[VF_ATK] = 0; t->p[VF_DEC] = 70; t->p[VF_REL] = 40;
    trk_note_on(t, 48, 100);
}

int main(void)
{
    uint32_t stab = eng_by_name("STAB"), cmplx = eng_by_name("CMPLX"), n;
    uint32_t h6, h12, h24, hoff, hhp, hbp, l12, lhp, lbp;
    uint32_t gi;
    for (gi = 0; gi < G_COUNT; gi++) song.g[gi] = GP[gi].def;

    /* ------------------------------------------------------------------------------- types --- */
    play(stab, VF_OFF, 30, 0, 0, 0);  n = render(140); hoff = hf_share(640, n);
    play(stab, VF_LP6, 30, 0, 0, 0);  n = render(140); h6 = hf_share(640, n);
    play(stab, VF_LP12, 30, 0, 0, 0); n = render(140); h12 = hf_share(640, n); l12 = lf_share(640, n);
    play(stab, VF_LP24, 30, 0, 0, 0); n = render(140); h24 = hf_share(640, n);
    printf("    high end at CUTOFF 30: OFF %u  LP6 %u  LP12 %u  LP24 %u\n", hoff, h6, h12, h24);
    check("low-passes at CUTOFF 30: the steeper, the less high end (OFF > LP6 > LP12 > LP24)",
          hoff > h6 && h6 > h12 && h12 > h24);
    play(stab, VF_HP, 70, 0, 0, 0); n = render(140); hhp = hf_share(640, n); lhp = lf_share(640, n);
    play(stab, VF_BP, 70, 0, 0, 0); n = render(140); hbp = hf_share(640, n); lbp = lf_share(640, n);
    play(stab, VF_LP12, 70, 0, 0, 0); n = render(140); l12 = lf_share(640, n);
    printf("    at CUTOFF 70: low end LP12 %u  BP %u  HP %u; high end BP %u  HP %u\n", l12, lbp, lhp, hbp, hhp);
    check("HP keeps less low end than LP12; BP less low end than LP12 and less high end than HP",
          lhp < l12 && lbp < l12 && hbp < hhp);
    {   /* OFF is the engine's sound: the same as a filter wide open?  (OFF: buf untouched) - and CMPLX's presets */
        play(cmplx, VF_OFF, 0, 127, 63, 127); n = render(60);
        uint32_t a = hf_share(320, n);
        int32_t pa = peak(320, n);
        play(cmplx, VF_OFF, 127, 0, 0, 0); n = render(60);
        check("TYPE OFF: CUTOFF RESO ENV DRIVE change nothing (CMPLX)", a == hf_share(320, n) && pa == peak(320, n));
    }

    /* ---------------------------------------------------------------------------- envelope --- */
    {
        uint32_t early, late;
        play(stab, VF_LP24, 10, 20, 63, 0); n = render(140);
        early = hf_share(64, 64u + 640u); late = hf_share(n - 640u, n);
        printf("    ENV +63, CUTOFF 10: high end at the start %u, after ~100 ms %u\n", early, late);
        check("ENV +: the filter opens at the note's start and closes over DEC", early > 2u * late);
        play(stab, VF_LP24, 110, 20, -64, 0); n = render(140);
        early = hf_share(64, 64u + 640u); late = hf_share(n - 640u, n);
        printf("    ENV -64, CUTOFF 110: high end at the start %u, after ~100 ms %u\n", early, late);
        check("ENV -: closed at the start, opening over DEC", late > 2u * early);
    }
    {   /* a note let go in a long attack: the envelope falls from where it is, in REL (STAB: the part's, CMPLX: the
         * voice's) */
        uint32_t ei;
        for (ei = 0; ei < 2; ei++) {
            track_t *t = &trk[0];
            voice_t *v;
            int32_t e0, e1, e2;
            uint32_t k;
            play(ei ? cmplx : stab, VF_LP12, 20, 0, 63, 0);
            t->p[VF_ATK] = 100;
            trk_note_off(t, 48);
            trk_note_on(t, 48, 100);
            render(40);
            v = 0;
            for (k = 0; k < NVOICE; k++)
                if (t->v[k].active && t->v[k].note == 48) v = &t->v[k];
#define FENV() (ei ? (v ? v->s[3] & ~VF_DONE : -1) : stab_part_of(t)->env & ~VF_DONE)
            e0 = FENV();
            trk_note_off(t, 48);
            render(2);
            e1 = FENV();
            render(20);
            e2 = FENV();
#undef FENV
            printf("    %s: F.ENV in a long attack %d, let go %d, later %d\n", ei ? "CMPLX" : "STAB", e0, e1, e2);
            check(ei ? "CMPLX: a note let go in the attack: its filter envelope falls in REL, never back up"
                     : "STAB: a note let go in the attack: the part's filter envelope falls in REL, never back up",
                  v && e0 > 0 && e0 < VF_ENV1 && e1 < e0 && e2 < e1);
        }
    }
    {   /* STAB: one filter over the part. A 4-note chord spread hard left and right: both sides filtered */
        uint32_t side, lo[2], hi[2];
        static const uint8_t ch[4] = {48, 51, 55, 58};
        for (side = 0; side < 2; side++) {
            uint32_t ty, k;
            rch = side;
            for (ty = 0; ty < 2; ty++) {
                play(stab, ty ? VF_LP24 : VF_OFF, 20, 0, 0, 0);
                trk[0].p[P_SPRD] = 127;
                for (k = 1; k < 4; k++)
                    trk_note_on(&trk[0], ch[k], 100);
                n = render(140);
                (ty ? lo : hi)[side] = hf_share(640, n);
            }
        }
        rch = 0;
        printf("    chord, SPREAD 127: high end OFF L %u R %u, LP24 at 20 L %u R %u\n", hi[0], hi[1], lo[0], lo[1]);
        check("STAB: a chord through the part's filter, SPREAD's left and right both filtered",
              lo[0] * 4u < hi[0] && lo[1] * 4u < hi[1]);
    }

    /* ------------------------------------------------------------------------------- drive --- */
    {
        uint32_t d0, d1;
        play(stab, VF_LP12, 127, 0, 0, 0); n = render(100); d0 = hf_share(320, n);
        play(stab, VF_LP12, 127, 0, 0, 127); n = render(100); d1 = hf_share(320, n);
        printf("    DRIVE 0: high end %u, DRIVE 127: %u\n", d0, d1);
        check("DRIVE brightens (harmonics before the filter)", d1 > d0);
    }
    {   /* (Phreak) STAB: a little DRIVE keeps the level (it was x5.5 at any DRIVE: a released, quiet tail came out
         * loud and overdrove the delay) */
        int32_t p0, p1;
        play(stab, VF_LP12, 127, 0, 0, 0); n = render(100); p0 = peak(320, n);
        play(stab, VF_LP12, 127, 0, 0, 4); n = render(100); p1 = peak(320, n);
        printf("    STAB peak, DRIVE 0: %d, DRIVE 4: %d\n", p0, p1);
        check("(Phreak) STAB: DRIVE 4 about the level of DRIVE 0 (no jump in gain)", p1 < p0 * 13 / 10 && p1 > p0 * 8 / 10);
    }

    /* --------------------------------------------------------------------------- stability --- */
    {
        int ok = 1;
        int32_t ty;
        for (ty = VF_LP24; ty < VF_NTYPE; ty++) {
            int32_t p;
            play(stab, ty, 0, 127, 63, 127);
            trk[0].p[VF_DEC] = 30;
            n = render(260);
            p = peak(0, n);
            ok &= p > 0 && p < (1 << 24) && peak(n - 640u, n) < (1 << 24);
            printf("    RESO 127, ENV +63, DRIVE 127: %s peak %d\n", N_VF_TYPE[ty], p);
        }
        check("RESO at the top, every type, CUTOFF swept by the envelope, full DRIVE: bounded", ok);
    }

    /* ------------------------------------------------------------------------------- pages --- */
    {
        const engine_t *s = ENGINES[stab], *c = ENGINES[cmplx], *a = ENGINES[eng_by_name("ANALOG")];
        int ok = str_eq(s->page_title[2], "FILTER") && str_eq(s->page_title[3], "F.ENV") &&
                 str_eq(c->page_title[2], "FILTER") && str_eq(c->page_title[3], "F.ENV") &&
                 str_eq(s->edit[8].label, "CUTOFF") && str_eq(s->edit[9].label, "RESO") && str_eq(s->edit[10].label, "ENV") &&
                 str_eq(s->edit[11].label, "DRIVE") && str_eq(s->edit[12].label, "ATK") && str_eq(s->edit[13].label, "DEC") &&
                 str_eq(s->edit[14].label, "REL") && str_eq(s->edit[15].label, "TYPE") && str_eq(s->edit[7].label, "NOISE") &&
                 str_eq(c->edit[15].label, "TYPE") && c->edit[15].def == VF_OFF && s->edit[15].def == VF_LP12 &&
                 eng_has_edit(s, 8) && eng_has_edit(c, 12) && !eng_has_edit(a, 8);
        uint32_t k;
        for (k = 0; k < s->npresets; k++)
            ok &= s->presets[k].e[15] == VF_LP12 && s->presets[k].e[9] == 56;
        for (k = 0; k < c->npresets; k++)
            ok &= c->presets[k].e[15] == VF_OFF;
        check("STAB / CMPLX: EDIT 3 FILTER (CUTOFF RESO ENV DRIVE), EDIT 4 F.ENV (ATK DEC REL TYPE); ANALOG none", ok);
    }

    {   /* (Phreak) LOFI with the filter: its sounds TYPE OFF (as before); LP24 low takes the high end; HP the low end */
        uint32_t lofi = eng_by_name("LOFI"), h0, h1, k, ok;
        const preset_t *pr = ENGINES[lofi]->presets;
        for (k = 0, ok = ENGINES[lofi]->edit[15].def == VF_OFF; k < ENGINES[lofi]->npresets; k++) ok &= pr[k].e[15] == 0;
        play(lofi, VF_OFF, 0, 0, 0, 0); trk[0].p[P_E1] = RW_SAW; n = render(80); h0 = hf_share(640, n);
        play(lofi, VF_LP24, 30, 60, 0, 0); trk[0].p[P_E1] = RW_SAW; n = render(80); h1 = hf_share(640, n);
        printf("    LOFI SAW high end: TYPE OFF %u, LP24 CUT 30 RESO 60 %u; 4 pages %s %s\n", h0, h1,
               ENGINES[lofi]->page_title[2], ENGINES[lofi]->page_title[3]);
        check("LOFI: its sounds' filter OFF; LP24 takes the high end; pages FILTER and F.ENV",
              ok && h1 * 4u < h0 && str_eq(ENGINES[lofi]->page_title[2], "FILTER"));
    }
    {   /* (Phreak) STAB NOISE (EDIT 2, TONE's old place): NOISE 0 draws none (the factory sounds bit for bit: regress),
         * more NOISE more high end; after the release silent (the noise ends with the voice) */
        uint32_t h0, h1, k, act = 0;
        int32_t pz;
        play(stab, VF_OFF, 0, 0, 0, 0); trk[0].p[P_E7] = 0; n = render(80); h0 = hf_share(640, n);
        play(stab, VF_OFF, 0, 0, 0, 0); trk[0].p[P_E7] = 100; n = render(80); h1 = hf_share(640, n);
        trk_note_off(&trk[0], 48);
        render(600);
        n = render(20); pz = peak(0, n);
        for (k = 0; k < NVOICE; k++) act += trk[0].v[k].active;
        printf("    STAB NOISE: high end NOISE 0 %u, NOISE 100 %u; after the release peak %d, voices %u\n", h0, h1, pz, act);
        check("STAB NOISE: more high end with NOISE, silent after the release", h1 > 4u * h0 + 100u && pz == 0 && !act);
    }

    printf(bad ? "voice filter test FAILED\n" : "voice filter tests passed\n");
    return bad != 0;
}
