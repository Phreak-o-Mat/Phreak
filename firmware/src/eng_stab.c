/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Phreak-o-Mat */
/* STAB: phase-modulated sine with a fast index envelope, a sine wavefolder, ring modulation, drive and a
 * resonant low-pass: aggressive techno stabs and dub chords. Written against the Felucca-Engines interface
 * (felucca_engine.h, dsp.c): fixed point only, no allocation, no library calls.
 *
 *   modulator  sine at the note x RATIO (0.5 .. 9.5: the high, unharmonic ones ring like metal)
 *   carrier    sine at the note, its phase pushed by modulator x index; index = INDEX + IENV x envelope x velocity,
 *              the envelope falls from 1 to 0 in IDEC (to -40 dB): the bite at the start of the stab
 *   FOLD       sin(pi/2 x gain), gain 1 .. 8 (FOLD 0: a soft saturation)
 *   RING       crossfade carrier -> carrier x modulator; a DC blocker follows (RATIO 1 with RING has DC)
 *   DRIVE      tanh, gain 1 .. 8 (its own table: up to 8x full scale)
 *   FILTER     the voice filter (vfilt.c, EDIT 3 / EDIT 4): CUTOFF RESO ENV DRIVE, its AD-R envelope, TYPE; the
 *              host's ENV -> FILTER (the preset's fenv), LFO and matrix move CUTOFF too. Up to Phreak's filter STAB had
 *              TONE (EDIT 2): a 12 dB low-pass, resonance 56: TYPE LP12, RESO 56 is that, the same numbers
 *
 * Voice state: ph[0] carrier, ph[1] modulator; s[0] index envelope (Q24, 1 << 24 = 1);
 * s[4], s[5] the DC blocker; s[1], s[2], s[3], s[6], s[7] the voice filter (vfilt.c; kept over a retrigger: .keep). */

static const char *const N_STAB_RATIO[] = {"0.5", "1", "1.5", "2", "2.5", "3", "3.5", "4", "5", "7", "9.5"};
static const uint16_t STAB_RATIO_Q8[] = {128, 256, 384, 512, 640, 768, 896, 1024, 1280, 1792, 2432};


#define STAB_ENV1 (1 << 24)
#define STAB_PM_K 20861          /* 2^32 / (2 pi) / 32768: one radian of PM per full-scale modulator sample */

/* decay time of the index envelope (to -40 dB) in blocks / 4.6 = its time constant in blocks; IDEC 0..127 maps
 * to 5 .. 600 ms on a square curve (fine control of the short, snappy ones) */
static inline int32_t stab_tau(int32_t idec, int32_t mul)
{
    int32_t ms = 5 + (idec * idec * 595) / (127 * 127);
    int32_t tau = FE_T((ms * mul * 2996 + 5000) / 10000);    /* ms x 44.1 / 32 / 4.6 = ms x 0.2996 blocks */
    return tau < 1 ? 1 : tau;
}


static void stab_note_on(track_t *t, voice_t *v)
{
    vf_note_on(t->p, v);
    v->ph[1] = 0;
    v->s[0] = STAB_ENV1;
    v->s[4] = 0;
    v->s[5] = 0;
}

static void stab_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t r = (uint32_t)clamp(p[P_E0], 0, (int32_t)NELEM(STAB_RATIO_Q8) - 1);
    uint32_t inc = m->inc, inc1, ph0 = v->ph[0], ph1 = v->ph[1], i;
    int32_t vel = v->vel ? v->vel : 100;
    int32_t e0 = v->s[0], e1, tau = stab_tau(p[P_E3], 1);
    int32_t ienv = p[P_E2], k0, k1, base, amt;
    int32_t fg = 256 + p[P_E4] * (2048 - 256) / 127;          /* fold gain, Q8: 1x .. 8x */
    int32_t ring = p[P_E5] * 32767 / 127;
    int32_t dg = 16 + p[P_E6] * 112 / 127;                    /* drive gain, Q4: 1x .. 8x */
    int32_t fx1 = v->s[4], fhp = v->s[5];
    int32_t buf[CTL];

    /* the modulator's increment: inc x ratio, held below 2^32 (notes above ~4.6 kHz at 9.5x) */
    if ((inc >> 8) > 0xFFFFFFFFu / STAB_RATIO_Q8[r])
        inc1 = 0xFFFFFFFFu;
    else
        inc1 = (inc >> 8) * STAB_RATIO_Q8[r];

    /* the envelopes over this block */
    e1 = e0 - e0 / tau;
    v->s[0] = e1;

    /* the index at the block's start and end, as a phase step per full-scale modulator sample:
     * INDEX 0..6 rad, IENV 0..8 rad at velocity 127 */
    base = p[P_E1] * 1536 / 127;                              /* Q8 radians */
    amt = ienv * 2048 / 127 * vel / 127;                       /* Q8 radians at the envelope's top, <= 2048 */
    k0 = base + ((amt * (e0 >> 12)) >> 12);                   /* (e >> 12 <= 4096: fits 32 bits) */
    k1 = base + ((amt * (e1 >> 12)) >> 12);
    k0 = (k0 * STAB_PM_K) >> 8;
    k1 = (k1 * STAB_PM_K) >> 8;


    for (i = 0; i < n; i++) {
        int32_t k = k0 + (((k1 - k0) * (int32_t)i) >> CTL_LOG2);
        int32_t mod = sine_i(ph1);
        int32_t s = sine_i(ph0 + (uint32_t)mul_wrap(mod, k));
        /* FOLD: sin(pi/2 x s x gain): s x gain x 2^7 is the phase (a quarter turn at full scale, gain 1) */
        s = sine_i((uint32_t)mul_wrap(s, fg) << 7);
        /* RING */
        if (ring)
            s += mulq15(mulq15(s, mod) - s, ring);
        /* DC blocker (~14 Hz) */
        fhp += s - fx1 - (fhp >> 9);
        fx1 = s;
        /* DRIVE */
        buf[i] = vf_tanh((clamp(fhp, -32767, 32767) * dg) >> 4);
        ph0 += inc;
        ph1 += inc1;
    }
    /* the voice filter: CUTOFF plus the host's cutoff modulation (ENV -> FILTER: the preset's fenv, LFO, the matrix) */
    vf_block(p, v, buf, n, m->cutoff);
    for (i = 0; i < n; i++)
        out[i] += voice_amp(clamp(buf[i], -65535, 65535), m, i);
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[4] = fx1;
    v->s[5] = fhp;
}

static const preset_t STAB_PRESETS[] = {
    /* name, {RATIO, INDEX, IENV, IDEC, FOLD, RING, DRIVE, -, CUTOFF, RESO, ENV, F.DRIVE, F.ATK, F.DEC, F.REL, TYPE},
     * {A D S R}, fenv, mono. (CUTOFF: TONE's value up to the filter; RESO 56, LP12: TONE's own) */
    {"PHREAK", {1, 10, 43, 39, 22, 6, 62, 0, 46, 56, 0, 0, 0, 60, 50, VF_LP12}, {0, 85, 34, 75}, 28, 0, FX(0, 0, 44, 15), PAT(6)},
    {"FACHWERK", {5, 25, 89, 33, 38, 0, 57, 0, 62, 56, 0, 0, 0, 60, 50, VF_LP12}, {0, 82, 20, 78}, 46, 0, FX(0, 0, 51, 15), PAT(6)},
    {"DUB CHRD", {1, 13, 44, 52, 13, 0, 19, 0, 56, 56, 0, 0, 0, 60, 50, VF_LP12}, {0, 88, 30, 79}, 25, 0, FX(0, 25, 75, 35), PAT(6)},
    {"METAL", {9, 55, 114, 21, 70, 57, 76, 0, 76, 56, 0, 0, 0, 60, 50, VF_LP12}, {0, 68, 0, 71}, 42, 0, FX(0, 0, 45, 25), PAT(6)},
    {"KAPUTT", {8, 95, 127, 12, 114, 89, 127, 0, 85, 56, 0, 0, 0, 60, 50, VF_LP12}, {0, 65, 0, 68}, 59, 0, FX(20, 0, 55, 15), PAT(6)},
};

/* the chord and the spread each preset plays with (core.h preset_x_t, + 1): MIN7 CLOSE (PHREAK), MIN7 OPEN, POW */
static const preset_x_t STAB_PRESET_X[] = {
    {7 + 1, 0 + 1, 50 + 1}, {7 + 1, 1 + 1, 40 + 1}, {7 + 1, 1 + 1, 70 + 1}, {9 + 1, 1 + 1, 30 + 1}, {9 + 1, 0 + 1, 20 + 1},
};

static const engine_t ENG_STAB = {
    .name = "STAB",
    .page_title = {"PM", "TONE", "FILTER", "F.ENV"},
    .edit = {
        {"RATIO", F_ENUM, 0, 10, 1, N_STAB_RATIO, 0},
        {"INDEX", F_PCT, 0, 127, 10, 0, 0},
        {"IENV", F_PCT, 0, 127, 43, 0, 0},
        {"IDEC", F_PCT, 0, 127, 39, 0, 0},
        {"FOLD", F_PCT, 0, 127, 22, 0, 0},
        {"RING", F_PCT, 0, 127, 0, 0, 0},
        {"DRIVE", F_PCT, 0, 127, 62, 0, 0},
        {0, 0, 0, 0, 0, 0, 0},                                 /* (TONE up to the filter: free) */
        VF_EDITS(VF_LP12, 46, 56),
    },
    .presets = STAB_PRESETS,
    .npresets = NELEM(STAB_PRESETS),
    .note_on = stab_note_on,
    .render = stab_render,
    .keep = 0xC6,                /* the filter (vfilt.c): a retrigger does not restart it */
    .knob = {P_E1, P_E2, P_E4, P_E8},   /* (CUTOFF: TONE's knob up to the filter) */
};
