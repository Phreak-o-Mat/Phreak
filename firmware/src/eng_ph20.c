/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Phreak-o-Mat */
/* PH-20 (Phreak 2): a mono synth after the layout of a late-70s semi-modular: two oscillators, a mixer, a high-pass and
 * a low-pass in a row, each 12 dB with a peak that sings and, all the way up, oscillates. Its own code, no samples.
 *
 *   OSC 1   WAVE (TRI SAW PLS NOISE), PW (PLS: 50 % .. 5 %), SCALE (32' 16' 8' 4'), TUNE (+-50 cents)
 *   OSC 2   WAVE (SAW SQR PLS RING: OSC 1 x a square of OSC 2), PITCH (-12 .. +12 semitones), SCALE (16' 8' 4' 2'),
 *           PORTA (the glide from note to note, 0 .. 1.5 s; 0 none)
 *   MIXER   VCO 1, VCO 2, NOISE (their levels), DRIVE (how hard they hit the low-pass: tanh, 1x .. 8x; the levels
 *           themselves drive it too, as on the original)
 *   FILTER  HIGHPASS, PEAK, LOWPASS, PEAK
 *
 * The amplitude: the track's ENV. The low-pass moves with the host's modulation (ENV DEST FLT, the LFOs on CUTOFF, the
 * matrix: vmod_t.cutoff), the high-pass stays where it is set; an accent (velocity over 110) opens the low-pass with the
 * envelope. A bend into the note: ENV DEST PIT, or an LFO in ONE mode on PITCH.
 *
 * The filters: trapezoidal SVFs (dsp.c's tsvf, A. Simper), the damping down to 0 at PEAK 127; their band state goes
 * through a tanh each sample, so a high peak saturates (it sings, it gnarls) instead of growing without end.
 * One voice whatever VOICE says (LEGATO, MONO if set). Fixed point; no 64-bit multiply (bsp/docs/CPU.md), no divide in
 * the sample loop. The state: the part's (engine memory). */

typedef struct {
    int32_t h1, h2, l1, l2;      /* the high-pass's, the low-pass's state */
    int32_t pcur;                /* the pitch the glide is at, 1/16 semitone << 8 (0: none yet) */
    int32_t ns;                  /* the noise's */
    int32_t lpo;                 /* a DC blocker on the output */
} ph20_part_t;

static ph20_part_t *ph20_part_of(const track_t *t)
{
    return t >= &trk[0] && t < &trk[NPART] ? (ph20_part_t *)ENG_MEM(t - trk) : 0;
}

/* one filter step: in, the coefficients, the damping k (Q12), a, b the state; *hp the high-pass out, returns the
 * low-pass. The band state saturates: tanh of a quarter, x 4 (2 % less at full scale, a peak held near 4x) */
static inline int32_t ph20_svf(const tsvf_t *c, int32_t k, int32_t in, int32_t *a, int32_t *b, int32_t *hp)
{
    int32_t v3 = in - *b;
    int32_t v1 = (c->a1 * *a + c->a2 * v3) >> 13;
    int32_t v2 = *b + ((c->a2 * *a + c->a3 * v3) >> 13);
    *a = vf_tanh(clamp(2 * v1 - *a, -150000, 150000) >> 2) << 2;
    *b = clamp(2 * v2 - *b, -150000, 150000);
    *hp = in - ((k * v1) >> 12) - v2;
    return v2;
}

static void ph20_note_on(track_t *t, voice_t *v)       /* (nothing to restart: the filters ring on, as on the original) */
{
    (void)t;
    (void)v;
}

static void ph20_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    static const int8_t SC1[4] = {-24, -12, 0, 12}, SC2[4] = {-12, 0, 12, 24};
    const int16_t *p = t->p;
    ph20_part_t *a = ph20_part_of(t);
    uint32_t w1 = (uint32_t)p[P_E0] & 3u, w2 = (uint32_t)p[P_E4] & 3u, j;
    uint32_t ph1 = v->ph[0], ph2 = v->ph[1], inc1, inc2, pw;
    int32_t target, p1, p2, frac, l1, l2, ln, dg, kh, kl, hcut, lcut;
    int32_t h1, h2, z1, z2, lpo, ns;
    tsvf_t ch, cl;
    if (!a)
        return;

    /* the pitch: PORTA glides the played note (with its modulation: m->pitch16) */
    target = m->pitch16 << 8;
    if (!p[P_E7] || !a->pcur)
        a->pcur = target;
    else {
        int32_t tau = 1 + p[P_E7] * p[P_E7] * 2067 / (127 * 127);   /* blocks: up to 1.5 s */
        a->pcur += (target - a->pcur) / tau;
    }
    frac = ((a->pcur & 255) * 15) >> 8;                       /* below 1/16 semitone: 1/4096 steps of inc */
    p1 = (a->pcur >> 8) + SC1[p[P_E2] & 3] * 16;
    p2 = (a->pcur >> 8) + SC2[p[P_E6] & 3] * 16 + clamp(p[P_E5], -12, 12) * 16;
    inc1 = cents_inc(clamp(p1, 0, 2047), p[P_E3] * 50 / 64, frac + m->fine);
    inc2 = cents_inc(clamp(p2, 0, 2047), 0, frac + m->fine);
    pw = 0x80000000u - (uint32_t)p[P_E1] * 15218388u;            /* 50 % .. 5 % */

    /* the mixer and the filters, set once a block */
    l1 = p[P_E8] * 258 >> 8;                                  /* (0 .. 128) */
    l2 = p[P_E9] * 258 >> 8;
    ln = p[P_E10] * 200 >> 8;
    dg = 16 + p[P_E11] * 112 / 127;                           /* Q4: 1x .. 8x */
    kh = 8192 - p[P_E13] * 8192 / 127;                        /* PEAK: damping 2 .. 0 */
    kl = 8192 - p[P_E15] * 8192 / 127;
    hcut = p[P_E12] << 8;
    lcut = (p[P_E14] << 8) + clamp(m->cutoff, -(127 << 8), 127 << 8);
    tsvf_coef_k(&ch, hcut, kh);
    tsvf_coef_k(&cl, lcut, kl);

    h1 = a->h1, h2 = a->h2, z1 = a->l1, z2 = a->l2, lpo = a->lpo, ns = a->ns ? a->ns : 0x2545F491;
    for (j = 0; j < n; j++) {
        int32_t o1, o2, nz, x, hp, y, dummy;
        nz = (int32_t)noise32(&ns) >> 16;
        switch (w1) {
        case 0:  o1 = osc_tri(ph1); break;
        case 1:  o1 = osc_saw(ph1, inc1); break;
        case 2:  o1 = osc_pulse(ph1, inc1, pw); break;
        default: o1 = nz; break;
        }
        switch (w2) {
        case 0:  o2 = osc_saw(ph2, inc2); break;
        case 1:  o2 = osc_pulse(ph2, inc2, 0x80000000u); break;
        case 2:  o2 = osc_pulse(ph2, inc2, 0x20000000u); break;
        default: o2 = (o1 * (ph2 < 0x80000000u ? 1 : -1)); break;   /* RING: OSC 1 x a square of OSC 2 */
        }
        ph1 += inc1;
        ph2 += inc2;
        x = (o1 * l1 + o2 * l2 + nz * ln) >> 7;               /* +-98000 at most */
        (void)ph20_svf(&ch, kh, x, &h1, &h2, &hp);            /* the high-pass first */
        y = vf_tanh((clamp(hp, -150000, 150000) * dg) >> 5);  /* into the low-pass: DRIVE (and the levels) */
        y = ph20_svf(&cl, kl, y, &z1, &z2, &dummy);
        lpo += (y - lpo) >> 9;                                /* (14 Hz) */
        y = clamp(y - lpo, -120000, 120000);
        y = (y * 5) >> 2;
        out[j] += voice_amp(soft_knee(clamp(y, -80000, 80000), 49000), m, j);
    }
    a->h1 = h1, a->h2 = h2, a->l1 = z1, a->l2 = z2, a->lpo = lpo, a->ns = ns;
    v->ph[0] = ph1;
    v->ph[1] = ph2;
}

static const char *const N_PH20_W1[] = {"TRI", "SAW", "PLS", "NOISE"};
static const char *const N_PH20_W2[] = {"SAW", "SQR", "PLS", "RING"};
static const char *const N_PH20_S1[] = {"32'", "16'", "8'", "4'"};
static const char *const N_PH20_S2[] = {"16'", "8'", "4'", "2'"};
static const preset_t PH20_PRESETS[] = {
    /* name, {WAVE PW SCALE TUNE, WAVE PITCH SCALE PORTA, VCO1 VCO2 NOISE DRIVE, HP PEAK LP PEAK}, {A D S R}, fenv */
    {"FLAT BASS", {2, 0, 1, 0, 0, 12, 0, 6, 110, 70, 0, 90, 0, 0, 44, 70}, {0, 70, 100, 10}, 20, 1, FX(0, 0, 0, 0), PAT(1)},
    {"RUBBER", {1, 0, 1, 0, 1, 0, 0, 0, 100, 90, 0, 70, 0, 0, 38, 80}, {0, 60, 60, 12}, 30, 1, FX(0, 0, 0, 0), PAT(1)},
    {"FUZZ", {1, 0, 1, 4, 0, 0, 0, 0, 110, 110, 6, 127, 6, 0, 56, 40}, {0, 80, 100, 8}, 14, 1, FX(0, 0, 0, 0), PAT(1)},
    {"WAH", {2, 20, 1, 0, 1, -12, 1, 10, 110, 90, 0, 80, 0, 0, 48, 92}, {0, 70, 100, 10}, 24, 1, FX(0, 0, 0, 0), PAT(1)},
    {"KNARZ", {1, 0, 1, 0, 0, 0, 0, 0, 120, 0, 0, 100, 0, 0, 34, 112}, {0, 50, 40, 10}, 34, 1, FX(0, 0, 0, 0), PAT(1)},
    {"NASAL", {1, 0, 1, 6, 0, 0, 0, 0, 100, 100, 0, 60, 40, 90, 70, 90}, {0, 70, 90, 10}, 10, 1, FX(0, 0, 24, 0), PAT(1)},
    {"SCREAM", {2, 40, 2, 0, 3, 0, 1, 0, 90, 80, 0, 60, 52, 120, 80, 60}, {4, 80, 100, 20}, 0, 1, FX(0, 0, 40, 10), PAT(1)},
    {"SUB GROWL", {2, 0, 1, 0, 1, 0, 0, 0, 110, 120, 4, 110, 0, 0, 40, 60}, {0, 90, 100, 14}, 16, 1, FX(0, 0, 0, 0), PAT(1)},
};

static const engine_t ENG_PH20 = {
    .name = "PH-20",
    .page_title = {"OSC 1", "OSC 2", "MIXER", "FILTER"},
    .edit = {
        {"WAVE", F_ENUM, 0, 3, 1, N_PH20_W1, 0},
        {"PW", F_PCT, 0, 127, 0, 0, 0},
        {"SCALE", F_ENUM, 0, 3, 1, N_PH20_S1, 0},
        {"TUNE", F_BIPCT, -64, 63, 0, 0, 0},
        {"WAVE", F_ENUM, 0, 3, 1, N_PH20_W2, 0},
        {"PITCH", F_INT, -12, 12, 0, 0, 0},
        {"SCALE", F_ENUM, 0, 3, 0, N_PH20_S2, 0},
        {"PORTA", F_PCT, 0, 127, 0, 0, 0},
        {"VCO 1", F_PCT, 0, 127, 110, 0, 0},
        {"VCO 2", F_PCT, 0, 127, 0, 0, 0},
        {"NOISE", F_PCT, 0, 127, 0, 0, 0},
        {"DRIVE", F_PCT, 0, 127, 60, 0, 0},
        {"HP", F_CUTOFF, 0, 127, 0, 0, 0},
        {"PEAK", F_PCT, 0, 127, 0, 0, 0},
        {"LP", F_CUTOFF, 0, 127, 50, 0, 0},
        {"PEAK", F_PCT, 0, 127, 60, 0, 0},
    },
    .presets = PH20_PRESETS,
    .npresets = NELEM(PH20_PRESETS),
    .note_on = ph20_note_on,
    .render = ph20_render,
    .mem = sizeof(ph20_part_t),
    .poly = 1,
    .knob = {P_E14, P_E15, P_E11, P_E12},
};
