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
 *   NOISE      white noise into the voice after RING (0 .. full scale, a square curve): air and grit; it goes
 *              through DRIVE, the voice's amplitude envelope and the part's filter like the tone (NOISE 0: none drawn)
 *   DRIVE      tanh, gain 1 .. 8 (its own table: up to 8x full scale)
 *   FILTER     the filter (vfilt.c, EDIT 3 / EDIT 4): CUTOFF RESO ENV DRIVE, its AD-R envelope, TYPE; the host's
 *              ENV -> FILTER (the preset's fenv), LFO and matrix move CUTOFF too. Up to Phreak's filter STAB had TONE
 *              (EDIT 2): a 12 dB low-pass, resonance 56: TYPE LP12, RESO 56 is that
 *
 * The filter is the part's, one over the sum of its voices (paraphonic, stab_post), not one a voice: a chord's notes
 * start together, so one envelope sweeps them all, and DRIVE saturates the chord as one sound (its notes
 * intermodulate: the dirtier stab). Its envelope restarts with every note and falls in REL once no note is held. A
 * quarter of a voice filter's cost at 4 notes, a sixth at 6. CUTOFF's modulation: the largest of the voices' this block
 * (a chord's are the same). SPREAD: the left voices (side) through a second state at the same cutoff.
 *
 * Voice state: ph[0] carrier, ph[1] modulator; s[0] index envelope (Q24, 1 << 24 = 1); s[4], s[5] the DC blocker;
 * s[6] NOISE's xorshift (seeded at the note from its age: each voice its own).
 * The part's (its engine memory, engines.c eng_mem): stab_part_t. */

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


typedef struct {
    int32_t env;                 /* the filter's envelope (vfilt.c vf_env) */
    int32_t cut;                 /* the voices' largest cutoff modulation this block, STAB_NOCUT: none rendered */
    int32_t st[2][4];            /* the filter's state: the sum, SPREAD's side */
} stab_part_t;
#define STAB_NOCUT (-0x7FFFFFFF)

static stab_part_t *stab_part_of(const track_t *t)
{
    return t >= &trk[0] && t < &trk[NPART] ? (stab_part_t *)ENG_MEM(t - trk) : 0;
}

static void stab_block(track_t *t)
{
    stab_part_t *sp = stab_part_of(t);
    uint32_t i, any = 0;
    if (!sp)
        return;
    sp->cut = STAB_NOCUT;
    for (i = 0; i < NVOICE; i++)
        any |= t->v[i].active;
    if (!any)                                            /* silent: the next note starts the filter from rest */
        for (i = 0; i < 4; i++)
            sp->st[0][i] = sp->st[1][i] = 0;
}

/* the part's filter over its voices' sum (and SPREAD's side), after them: voice.c track_render. The sum is filtered
 * at a quarter (8 loud voices stay inside the SVF's state range), DRIVE's input gain makes up for it and for
 * VOICE_FS: one voice at full level drives as a voice filter's would (65535 x 0.73 / 4 x 5.46 ~ 65535) */
static uint32_t stab_post(track_t *t, int32_t *out, int32_t *side, uint32_t n)
{
    stab_part_t *sp = stab_part_of(t);
    const int16_t *p = t->p;
    uint32_t i, gate = 0;
    int32_t e, cut;
    if (!sp || (uint32_t)p[VF_TYPE] == VF_OFF || (uint32_t)p[VF_TYPE] >= VF_NTYPE)
        return 0;
    for (i = 0; i < NVOICE; i++)
        gate |= t->v[i].active & t->v[i].gate;
    e = vf_env(p, &sp->env, gate);
    cut = vf_cut(p, e, sp->cut == STAB_NOCUT ? 0 : sp->cut);
    for (i = 0; i < n; i++)
        out[i] >>= 2;
    vf_run(p, cut, sp->st[0], out, n, 1398);
    for (i = 0; i < n; i++)
        out[i] <<= 2;
    if (side) {
        for (i = 0; i < n; i++)
            side[i] >>= 2;
        vf_run(p, cut, sp->st[1], side, n, 1398);
        for (i = 0; i < n; i++)
            side[i] <<= 2;
    }
    return 0;
}

static void stab_note_on(track_t *t, voice_t *v)
{
    stab_part_t *sp = stab_part_of(t);
    if (sp)                                              /* the part's filter envelope: from the start */
        sp->env = t->p[VF_ATK] ? 0 : VF_ENV1 | VF_DONE;
    v->ph[1] = 0;
    v->s[0] = STAB_ENV1;
    v->s[4] = 0;
    v->s[5] = 0;
    v->s[6] = (int32_t)(v->age * 0x9E3779B9u) | 1;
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
    int32_t ng = p[P_E7] * p[P_E7] * 2 + p[P_E7] * 4;        /* NOISE, Q15 of full scale: 0 .. 32766, square curve */
    uint32_t nz = (uint32_t)v->s[6];
    stab_part_t *sp = stab_part_of(t);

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
        /* NOISE */
        if (ng) {
            nz ^= nz << 13;
            nz ^= nz >> 17;
            nz ^= nz << 5;
            s += mulq15((int32_t)nz >> 16, ng);
        }
        /* DC blocker (~14 Hz) */
        fhp += s - fx1 - (fhp >> 9);
        fx1 = s;
        /* DRIVE */
        out[i] += voice_amp(vf_tanh((clamp(fhp, -32767, 32767) * dg) >> 4), m, i);
        ph0 += inc;
        ph1 += inc1;
    }
    /* the host's cutoff modulation (ENV -> FILTER: the preset's fenv, LFO, the matrix) for the part's filter */
    if (sp && m->cutoff > sp->cut)
        sp->cut = m->cutoff;
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[4] = fx1;
    v->s[5] = fhp;
    v->s[6] = (int32_t)nz;
}

static const preset_t STAB_PRESETS[] = {
    /* name, {RATIO, INDEX, IENV, IDEC, FOLD, RING, DRIVE, -, CUTOFF, RESO, ENV, F.DRIVE, F.ATK, F.DEC, F.REL, TYPE},
     * {A D S R}, fenv, mono. (CUTOFF: TONE's value up to the filter; RESO 56, LP12: TONE's own) */
    {"PHREAK", {1, 10, 43, 39, 13, 6, 62, 0, 46, 56, 18, 0, 0, 75, 54, VF_LP12}, {9, 85, 34, 54}, 0, 0, FX(0, 0, 44, 0), PAT(6)},
    {"FACHWERK", {5, 25, 89, 33, 38, 0, 57, 0, 62, 56, 0, 0, 0, 60, 50, VF_LP12}, {0, 82, 20, 78}, 46, 0, FX(0, 0, 51, 15), PAT(6)},
    {"DUB CHRD", {1, 13, 44, 52, 13, 0, 19, 0, 56, 56, 0, 0, 0, 60, 50, VF_LP12}, {0, 88, 30, 79}, 25, 0, FX(0, 25, 75, 35), PAT(6)},
    {"METAL", {9, 55, 114, 21, 70, 57, 76, 0, 76, 56, 0, 0, 0, 60, 50, VF_LP12}, {0, 68, 0, 71}, 42, 0, FX(0, 0, 45, 25), PAT(6)},
    {"KAPUTT", {8, 95, 127, 12, 114, 89, 127, 0, 85, 56, 0, 0, 0, 60, 50, VF_LP12}, {0, 65, 0, 68}, 59, 0, FX(20, 0, 55, 15), PAT(6)},
};

/* the chord and the spread each preset plays with (core.h preset_x_t, + 1): MIN11 CLOSE (PHREAK), MIN7 OPEN, POW */
static const preset_x_t STAB_PRESET_X[] = {
    {13 + 1, 0 + 1, 20 + 1}, {7 + 1, 1 + 1, 40 + 1}, {7 + 1, 1 + 1, 70 + 1}, {9 + 1, 1 + 1, 30 + 1}, {9 + 1, 0 + 1, 20 + 1},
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
        {"NOISE", F_PCT, 0, 127, 0, 0, 0},                     /* (Phreak: TONE's place, up to the filter) */
        VF_EDITS(VF_LP12, 46, 56),
    },
    .presets = STAB_PRESETS,
    .npresets = NELEM(STAB_PRESETS),
    .note_on = stab_note_on,
    .render = stab_render,
    .block = stab_block,
    .post = stab_post,
    .mem = sizeof(stab_part_t),
    .knob = {P_E1, P_E2, P_E4, P_E8},   /* (CUTOFF: TONE's knob up to the filter) */
};
